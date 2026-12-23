// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.49 (Phase 101): STEPS — a multitrack step sequencer. 4 tracks of up to 64 steps; each step up to 4 notes
// (a chord) or a rest, its own duration (1/32 .. 1, dotted or triplet), gate (% of the duration, or Tie into the next
// step), velocity 1..127 and a CV value 0..1. Each track loops on its own total length (polymeter). The pattern as
// text: "t1 = C4/8@100 E4+G4/16 -/16 …" (StepsPattern ↔ text, for the patch file's [steps] and 9P /steps).
// Pure C++, no JUCE; the player runs on the audio thread without allocation.
#pragma once
#include "Sequencer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>

namespace lmw::dsp
{

inline constexpr int stepsTracks = 4, stepsMaxSteps = 64, stepsMaxNotes = 4;
inline constexpr int stepsNoteLowest = 12, stepsNoteHighest = 108;  // C0 .. C8
inline constexpr int stepsPartFirst = 4;  // SeqEvent part of track 1 (0/1 SEQ, 2 PLAYER, 3 replay)
// Durations: 1/32, 1/16, 1/8, 1/4, 1/2, 1 (beats = quarter notes), each plain, dotted (x 1.5) or triplet (x 2/3).
inline constexpr std::array<double, 6> stepsBaseBeats{0.125, 0.25, 0.5, 1.0, 2.0, 4.0};
inline constexpr std::array<const char*, 6> stepsBaseNames{"32", "16", "8", "4", "2", "1"};
enum class StepsDurKind : std::uint8_t
{
    Plain = 0,
    Dotted,
    Triplet
};

struct StepsStep
{
    std::array<std::int8_t, stepsMaxNotes> notes{-1, -1, -1, -1};  // MIDI notes, -1 = none; all none = a rest
    std::uint8_t base = 1;                                         // index in stepsBaseBeats: 1/16
    StepsDurKind kind = StepsDurKind::Plain;
    std::uint8_t gate = 50;       // % of the duration, 1 .. 100
    bool tie = false;             // held into the next step
    std::uint8_t velocity = 100;  // 1 .. 127
    float cv = 0.0f;              // 0 .. 1
    bool operator==(const StepsStep&) const = default;

    double beats() const noexcept
    {
        const double b = stepsBaseBeats[std::min<std::size_t>(base, stepsBaseBeats.size() - 1)];
        return kind == StepsDurKind::Dotted ? b * 1.5 : kind == StepsDurKind::Triplet ? b * 2.0 / 3.0 : b;
    }

    bool rest() const noexcept
    {
        return std::all_of(notes.begin(), notes.end(),
                           [](auto n)
                           {
                               return n < 0;
                           });
    }
};

struct StepsTrack
{
    std::array<StepsStep, stepsMaxSteps> steps{};
    int length = 0;  // 0 .. 64 steps

    bool operator==(const StepsTrack& o) const
    {
        if (length != o.length)
        {
            return false;
        }
        for (int i = 0; i < length; ++i)
        {
            if (!(steps[static_cast<std::size_t>(i)] == o.steps[static_cast<std::size_t>(i)]))
            {
                return false;
            }
        }
        return true;
    }

    double totalBeats() const noexcept
    {
        double t = 0.0;
        for (int i = 0; i < length; ++i)
        {
            t += steps[static_cast<std::size_t>(i)].beats();
        }
        return t;
    }
};

struct StepsPattern
{
    std::array<StepsTrack, stepsTracks> tracks{};
    bool operator==(const StepsPattern&) const = default;

    bool empty() const noexcept
    {
        return std::all_of(tracks.begin(), tracks.end(),
                           [](const auto& t)
                           {
                               return t.length == 0;
                           });
    }
};

// --- text ----------------------------------------------------------------------------------------------------------

inline std::string stepsNoteName(int n)
{
    static constexpr const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return std::string(names[n % 12]) + std::to_string(n / 12 - 1);
}

// "C4", "c#4", "Eb3", "B-1" … within C0 .. C8.
inline std::optional<int> stepsParseNote(std::string_view s)
{
    if (s.empty())
    {
        return std::nullopt;
    }
    static constexpr int base[] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
    const char c = static_cast<char>(s[0] | 0x20);
    if (c < 'a' || c > 'g')
    {
        return std::nullopt;
    }
    int n = base[c - 'a'];
    std::size_t i = 1;
    if (i < s.size() && s[i] == '#')
    {
        ++n;
        ++i;
    }
    else if (i < s.size() && (s[i] == 'b' || s[i] == 'B') && i + 1 < s.size())
    {
        --n;
        ++i;
    }
    const auto rest = s.substr(i);
    if (rest.empty() || rest.size() > 2)
    {
        return std::nullopt;
    }
    int oct = 0;
    bool neg = false;
    std::size_t k = 0;
    if (rest[0] == '-')
    {
        neg = true;
        k = 1;
    }
    if (k >= rest.size())
    {
        return std::nullopt;
    }
    for (; k < rest.size(); ++k)
    {
        if (rest[k] < '0' || rest[k] > '9')
        {
            return std::nullopt;
        }
        oct = oct * 10 + (rest[k] - '0');
    }
    const int note = (neg ? -oct : oct) * 12 + 12 + n;
    if (note < stepsNoteLowest || note > stepsNoteHighest)
    {
        return std::nullopt;
    }
    return note;
}

inline std::string stepsStepText(const StepsStep& st)
{
    std::string s;
    for (const auto n : st.notes)
    {
        if (n >= 0)
        {
            s += (s.empty() ? "" : "+") + stepsNoteName(n);
        }
    }
    if (s.empty())
    {
        s = "-";
    }
    s += "/";
    s += stepsBaseNames[std::min<std::size_t>(st.base, stepsBaseNames.size() - 1)];
    if (st.kind == StepsDurKind::Dotted)
    {
        s += ".";
    }
    if (st.kind == StepsDurKind::Triplet)
    {
        s += "t";
    }
    if (st.velocity != 100)
    {
        s += "@" + std::to_string(st.velocity);
    }
    if (st.tie)
    {
        s += "~";
    }
    else if (st.gate != 50)
    {
        s += "%" + std::to_string(st.gate);
    }
    if (st.cv != 0.0f)
    {
        char b[16];
        std::snprintf(b, sizeof b, "^%g", static_cast<double>(std::round(st.cv * 1000.0f) / 1000.0f));
        s += b;
    }
    return s;
}

// One step: notes "/" duration ["@" velocity] ["~" | "%" gate] ["^" cv]; notes "-" (a rest) or up to 4 joined by "+".
inline std::optional<StepsStep> stepsParseStep(std::string_view t, std::string* why = nullptr)
{
    const auto fail = [&](const std::string& w) -> std::optional<StepsStep>
    {
        if (why)
        {
            *why = w + ": " + std::string(t);
        }
        return std::nullopt;
    };
    StepsStep st;
    const auto slash = t.find('/');
    if (slash == std::string_view::npos)
    {
        return fail("no duration (note/16)");
    }
    const auto notes = t.substr(0, slash);
    if (notes != "-")
    {
        int count = 0;
        std::size_t at = 0;
        while (at <= notes.size())
        {
            const auto plus = notes.find('+', at);
            const auto one = notes.substr(at, plus == std::string_view::npos ? std::string_view::npos : plus - at);
            const auto n = stepsParseNote(one);
            if (!n)
            {
                return fail("bad note (C0 .. C8)");
            }
            if (count >= stepsMaxNotes)
            {
                return fail("more than 4 notes");
            }
            st.notes[static_cast<std::size_t>(count++)] = static_cast<std::int8_t>(*n);
            if (plus == std::string_view::npos)
            {
                break;
            }
            at = plus + 1;
        }
    }
    auto rest = t.substr(slash + 1);
    std::size_t i = 0;
    while (i < rest.size() && rest[i] >= '0' && rest[i] <= '9')
    {
        ++i;
    }
    const auto base = rest.substr(0, i);
    int bi = -1;
    for (std::size_t k = 0; k < stepsBaseNames.size(); ++k)
    {
        if (base == stepsBaseNames[k])
        {
            bi = static_cast<int>(k);
        }
    }
    if (bi < 0)
    {
        return fail("bad duration (32, 16, 8, 4, 2, 1)");
    }
    st.base = static_cast<std::uint8_t>(bi);
    if (i < rest.size() && rest[i] == '.')
    {
        st.kind = StepsDurKind::Dotted;
        ++i;
    }
    else if (i < rest.size() && (rest[i] == 't' || rest[i] == 'T'))
    {
        st.kind = StepsDurKind::Triplet;
        ++i;
    }
    const auto number = [&](double lo, double hi) -> std::optional<double>
    {
        std::size_t j = i;
        while (j < rest.size() && ((rest[j] >= '0' && rest[j] <= '9') || rest[j] == '.'))
        {
            ++j;
        }
        if (j == i)
        {
            return std::nullopt;
        }
        const std::string w(rest.substr(i, j - i));
        char* end = nullptr;
        const double v = std::strtod(w.c_str(), &end);
        if (end == w.c_str() || *end != 0 || v < lo || v > hi)
        {
            return std::nullopt;
        }
        i = j;
        return v;
    };
    while (i < rest.size())
    {
        const char c = rest[i++];
        if (c == '@')
        {
            const auto v = number(1, 127);
            if (!v || *v != std::floor(*v))
            {
                return fail("bad velocity (1 .. 127)");
            }
            st.velocity = static_cast<std::uint8_t>(*v);
        }
        else if (c == '%')
        {
            const auto v = number(1, 100);
            if (!v || *v != std::floor(*v))
            {
                return fail("bad gate (1 .. 100 %)");
            }
            st.gate = static_cast<std::uint8_t>(*v);
        }
        else if (c == '~')
        {
            st.tie = true;
        }
        else if (c == '^')
        {
            const auto v = number(0, 1);
            if (!v)
            {
                return fail("bad cv (0 .. 1)");
            }
            st.cv = static_cast<float>(*v);
        }
        else
        {
            return fail("unknown mark (@ velocity, % gate, ~ tie, ^ cv)");
        }
    }
    return st;
}

inline std::string stepsTrackText(const StepsTrack& tr)
{
    std::string s;
    for (int i = 0; i < tr.length; ++i)
    {
        s += " " + stepsStepText(tr.steps[static_cast<std::size_t>(i)]);
    }
    return s;
}

// Every track as "tN = steps" (also an empty one: "t3 =").
inline std::string stepsPatternText(const StepsPattern& p)
{
    std::string s;
    for (int t = 0; t < stepsTracks; ++t)
    {
        s += "t" + std::to_string(t + 1) + " =" + stepsTrackText(p.tracks[static_cast<std::size_t>(t)]) + "\n";
    }
    return s;
}

// Lines "tN = steps" replace those tracks of `base`; other tracks stay. Empty lines and "#" comments are skipped.
// nullopt (with why) on any bad line: nothing applied.
inline std::optional<StepsPattern> stepsParsePattern(std::string_view text, const StepsPattern& base,
                                                     std::string* why = nullptr)
{
    StepsPattern p = base;
    while (!text.empty())
    {
        const auto nl = text.find('\n');
        auto line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
        {
            line.remove_suffix(1);
        }
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
        {
            line.remove_prefix(1);
        }
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        const auto eq = line.find('=');
        auto name = line.substr(0, eq == std::string_view::npos ? line.size() : eq);
        while (!name.empty() && name.back() == ' ')
        {
            name.remove_suffix(1);
        }
        if (eq == std::string_view::npos || name.size() != 2 || (name[0] != 't' && name[0] != 'T') || name[1] < '1' ||
            name[1] > static_cast<char>('0' + stepsTracks))
        {
            if (why)
            {
                *why = "steps: lines t1 = C4/8@100 E4+G4/16 -/16 … (t1 to t4): " + std::string(line);
            }
            return std::nullopt;
        }
        StepsTrack tr;
        auto rest = line.substr(eq + 1);
        while (!rest.empty())
        {
            const auto start = rest.find_first_not_of(" \t");
            if (start == std::string_view::npos)
            {
                break;
            }
            rest = rest.substr(start);
            const auto end = rest.find_first_of(" \t");
            const auto tok = rest.substr(0, end);
            rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end);
            if (tr.length >= stepsMaxSteps)
            {
                if (why)
                {
                    *why = "steps: more than 64 steps in " + std::string(name);
                }
                return std::nullopt;
            }
            const auto st = stepsParseStep(tok, why);
            if (!st)
            {
                return std::nullopt;
            }
            tr.steps[static_cast<std::size_t>(tr.length++)] = *st;
        }
        p.tracks[static_cast<std::size_t>(name[1] - '1')] = tr;
    }
    return p;
}

// --- editing, step record (Phase 103) ------------------------------------------------------------------------------

// A step put in at index `at` (0 .. length); false when the track is full.
inline bool stepsInsert(StepsTrack& tr, int at, const StepsStep& st) noexcept
{
    if (tr.length >= stepsMaxSteps || at < 0 || at > tr.length)
    {
        return false;
    }
    for (int k = tr.length; k > at; --k)
    {
        tr.steps[static_cast<std::size_t>(k)] = tr.steps[static_cast<std::size_t>(k - 1)];
    }
    tr.steps[static_cast<std::size_t>(at)] = st;
    ++tr.length;
    return true;
}

inline bool stepsErase(StepsTrack& tr, int at) noexcept
{
    if (at < 0 || at >= tr.length)
    {
        return false;
    }
    for (int k = at; k + 1 < tr.length; ++k)
    {
        tr.steps[static_cast<std::size_t>(k)] = tr.steps[static_cast<std::size_t>(k + 1)];
    }
    tr.steps[static_cast<std::size_t>(tr.length - 1)] = {};
    --tr.length;
    return true;
}

// 103-C: the keys played while a track is armed. A step is every key pressed while at least one is held (the first
// 4, in played order), its velocity the loudest; it is done when all keys are up. Keys outside C0 .. C8 are ignored.
class StepsRecorder
{
public:
    void on(int note, int velocity) noexcept
    {
        if (note < stepsNoteLowest || note > stepsNoteHighest)
        {
            return;
        }
        auto& h = held[static_cast<std::size_t>(note)];
        if (!h)
        {
            h = true;
            ++heldCount;
        }
        if (std::find(notes.begin(), notes.end(), note) == notes.end() && count < stepsMaxNotes)
        {
            notes[static_cast<std::size_t>(count++)] = static_cast<std::int8_t>(note);
        }
        loudest = std::max(loudest, std::clamp(velocity, 1, 127));
    }

    // The finished step when this was the last key held.
    std::optional<StepsStep> off(int note) noexcept
    {
        if (note < stepsNoteLowest || note > stepsNoteHighest || !held[static_cast<std::size_t>(note)])
        {
            return std::nullopt;
        }
        held[static_cast<std::size_t>(note)] = false;
        if (--heldCount > 0 || count == 0)
        {
            return std::nullopt;
        }
        StepsStep st;
        st.notes = notes;
        st.velocity = static_cast<std::uint8_t>(loudest);
        reset();
        return st;
    }

    void reset() noexcept
    {
        held = {};
        heldCount = 0;
        notes = {-1, -1, -1, -1};
        count = 0;
        loudest = 0;
    }

    bool busy() const noexcept
    {
        return heldCount > 0;
    }

private:
    std::array<bool, 128> held{};
    int heldCount = 0, count = 0, loudest = 0;
    std::array<std::int8_t, stepsMaxNotes> notes{-1, -1, -1, -1};
};

// --- live record (Phase 104) ----------------------------------------------------------------------------------------

// 104-B / F: where a key played while STEPS runs goes — the nearest step start of the track (first half of a step:
// that step; second half: the next, past the last: step 1 of the next loop). `id` = loop * stepsMaxSteps + step, as
// the player's (a pass of the loop); step -1 when the track is empty or the beat is before the start.
struct StepsStamp
{
    int step = -1;
    long long id = -1;
};

inline StepsStamp stepsNearestStep(const StepsTrack& tr, double beat) noexcept
{
    const int len = std::clamp(tr.length, 0, stepsMaxSteps);
    const double total = tr.totalBeats();
    if (len == 0 || total <= 0.0 || beat < 0.0)
    {
        return {};
    }
    const double loop = std::floor(beat / total);
    double pos = beat - loop * total, start = 0.0;
    int idx = 0;
    for (; idx < len; ++idx)
    {
        const double b = tr.steps[static_cast<std::size_t>(idx)].beats();
        if (pos < start + b)
        {
            break;
        }
        start += b;
    }
    idx = std::min(idx, len - 1);
    long long l = static_cast<long long>(loop);
    if (pos >= start + 0.5 * tr.steps[static_cast<std::size_t>(idx)].beats() && ++idx == len)
    {
        idx = 0;
        ++l;
    }
    return {idx, l * stepsMaxSteps + idx};
}

// 104-C / D: the live recorder (message thread). The first key in a step on a pass replaces its notes (a rest becomes
// a note step), more keys in the same step on the same pass join as a chord (at most 4), the velocity the loudest;
// duration, gate and tie stay. erase() makes a step a rest. Each returns true when the track changed.
class StepsLiveRecorder
{
public:
    void reset() noexcept
    {
        written.fill(-1);
    }

    bool on(StepsTrack& tr, const StepsStamp& at, int note, int velocity) noexcept
    {
        if (note < stepsNoteLowest || note > stepsNoteHighest || at.step < 0 || at.step >= tr.length)
        {
            return false;
        }
        auto& st = tr.steps[static_cast<std::size_t>(at.step)];
        auto& w = written[static_cast<std::size_t>(at.step)];
        const auto vel = static_cast<std::uint8_t>(std::clamp(velocity, 1, 127));
        if (w != at.id)
        {  // the first key here on this pass: replace
            w = at.id;
            const StepsStep before = st;
            st.notes = {static_cast<std::int8_t>(note), -1, -1, -1};
            st.velocity = vel;
            return !(st == before);
        }
        const StepsStep before = st;
        if (std::find(st.notes.begin(), st.notes.end(), note) == st.notes.end())
        {
            for (auto& n : st.notes)
            {
                if (n < 0)
                {
                    n = static_cast<std::int8_t>(note);
                    break;
                }
            }
        }
        st.velocity = std::max(st.velocity, vel);
        return !(st == before);
    }

    bool erase(StepsTrack& tr, int step) noexcept
    {
        if (step < 0 || step >= tr.length)
        {
            return false;
        }
        written[static_cast<std::size_t>(step)] = -1;
        auto& st = tr.steps[static_cast<std::size_t>(step)];
        if (st.rest() && !st.tie)
        {
            return false;
        }
        st.notes = {-1, -1, -1, -1};
        st.tie = false;
        return true;
    }

private:
    std::array<long long, stepsMaxSteps> written = []
    {
        std::array<long long, stepsMaxSteps> a{};
        a.fill(-1);
        return a;
    }();
};

// --- player --------------------------------------------------------------------------------------------------------

struct StepsTrackSettings
{
    int transpose = 0;       // semitones (the track's + Key mode)
    double gateScale = 1.0;  // 0.1 .. 1 x each step's gate
    double swing = 0.0;      // 0 .. 0.75: steps on the second 1/16 of each 1/8 later
};

// One track's player. The clock (beats) comes from outside: process() gets the beat of the block's first sample and
// the beats per sample. Events: SeqEvent with part = stepsPartFirst + track; pitch = the chord's lowest note (1.0 per
// octave from C4), gate, accent = velocity 0..1 (stepsN.velocity), cv.
class StepsTrackPlayer
{
public:
    void setTrack(int t) noexcept
    {
        part = stepsPartFirst + t;
    }

    bool running() const noexcept
    {
        return run;
    }

    int step() const noexcept
    {
        return run ? shownStep : -1;
    }

    float pitchOut() const noexcept
    {
        return pitch;
    }

    float gateOut() const noexcept
    {
        return count > 0 ? 1.0f : 0.0f;
    }

    void start() noexcept
    {
        run = true;
        lastId = -1;
        pendingAt = -1.0;
        shownStep = -1;
        skipId = -1;
        erasedCount = 0;
    }

    // Phase 104 (104-D / E): the pass `id` of a step is played as a rest (a key just recorded into it sounds already);
    // while erasing every step entered is played as a rest and listed (erased(), then clearErased()).
    void skip(long long id) noexcept
    {
        skipId = id;
    }

    long long currentId() const noexcept
    {
        return lastId;
    }

    void setErasing(bool on) noexcept
    {
        erasing = on;
    }

    int erasedCount = 0;
    std::array<int, 16> erased{};

    template <typename Emit>
    void stop(int offset, Emit&& emit) noexcept
    {
        releaseAll(offset, emit);
        run = false;
        lastId = -1;
        pendingAt = -1.0;
        shownStep = -1;
    }

    template <typename Emit>
    void process(int n, double beatStart, double beatsPerSample, const StepsTrack& tr, const StepsTrackSettings& s,
                 Emit&& emit) noexcept
    {
        if (!run)
        {
            return;
        }
        const int len = std::clamp(tr.length, 0, stepsMaxSteps);
        std::array<double, stepsMaxSteps + 1> starts{};
        for (int i = 0; i < len; ++i)
        {
            starts[static_cast<std::size_t>(i + 1)] =
                starts[static_cast<std::size_t>(i)] + tr.steps[static_cast<std::size_t>(i)].beats();
        }
        const double total = starts[static_cast<std::size_t>(len)];
        if (len == 0 || total <= 0.0)
        {
            releaseAll(0, emit);
            shownStep = -1;
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            const double b = beatStart + i * beatsPerSample + 1e-9;
            if (b < 0.0)
            {
                continue;
            }
            const double loop = std::floor(b / total);
            const double pos = b - loop * total;
            int idx = static_cast<int>(std::upper_bound(starts.begin() + 1, starts.begin() + len + 1, pos) -
                                       (starts.begin() + 1));
            idx = std::clamp(idx, 0, len - 1);
            const long long id = static_cast<long long>(loop) * stepsMaxSteps + idx;
            if (id != lastId)
            {  // a new step: its start (late by swing)
                lastId = id;
                const auto& st = tr.steps[static_cast<std::size_t>(idx)];
                const double start = loop * total + starts[static_cast<std::size_t>(idx)];
                double delay = 0.0;
                const double inPair = std::fmod(start, 0.5);
                if (s.swing > 0.0 && std::fabs(inPair - 0.25) < 1e-6)
                {
                    delay = std::min(std::clamp(s.swing, 0.0, 0.75) / 6.0, 0.5 * st.beats());
                }
                pending = st;
                if (id == skipId || erasing)
                {  // 104-D / E: silent on this pass
                    pending.notes = {-1, -1, -1, -1};
                    pending.tie = false;
                    if (erasing && erasedCount < static_cast<int>(erased.size()))
                    {
                        erased[static_cast<std::size_t>(erasedCount++)] = idx;
                    }
                }
                pendingAt = start + delay;
                const double gate = std::clamp(s.gateScale, 0.1, 1.0) * st.gate / 100.0;
                offAt = pendingAt + gate * (st.beats() - delay);
                shownStep = idx;
            }
            if (pendingAt >= 0.0 && b >= pendingAt)
            {
                pendingAt = -1.0;
                enter(i, pending, s.transpose, emit);
            }
            else if (pendingAt < 0.0 && count > 0 && !tied && b >= offAt)
            {
                releaseAll(i, emit);  // the gate is over
            }
        }
    }

private:
    template <typename Emit>
    void enter(int offset, const StepsStep& st, int transpose, Emit&& emit) noexcept
    {
        cv = st.cv;
        std::array<int, stepsMaxNotes> next{};
        int nextCount = 0;
        for (const auto n : st.notes)
        {
            if (n >= 0)
            {
                const int note = std::clamp(n + transpose, 0, 127);
                if (std::find(next.begin(), next.begin() + nextCount, note) == next.begin() + nextCount)
                {
                    next[static_cast<std::size_t>(nextCount++)] = note;
                }
            }
        }
        if (nextCount == 0)
        {  // a rest: a tied chord ends here; the CV moves
            releaseAll(offset, emit);
            emit(event(SeqEvent::Kind::Cv, offset, 0, 0.0f));
            tied = false;
            return;
        }
        std::sort(next.begin(), next.begin() + nextCount);
        pitch = static_cast<float>(next[0] - seqKeyCentre) / 12.0f;
        velocity = static_cast<float>(st.velocity) / 127.0f;
        const auto has = [](const std::array<int, stepsMaxNotes>& a, int c, int note)
        {
            return std::find(a.begin(), a.begin() + c, note) != a.begin() + c;
        };
        // 1. old notes struck again without a tie: off first (the same key again)
        for (int k = 0; k < count;)
        {
            const int note = sounding[static_cast<std::size_t>(k)];
            if (!tied && has(next, nextCount, note))
            {
                removeAt(k);
                emit(event(SeqEvent::Kind::Off, offset, note, 0.0f, 1.0f));
            }
            else
            {
                ++k;
            }
        }
        // 2. the new notes (a tied note that stays is not played again)
        std::array<int, stepsMaxNotes> old = sounding;
        const int oldCount = count;
        for (int k = 0; k < nextCount; ++k)
        {
            const int note = next[static_cast<std::size_t>(k)];
            if (!has(old, oldCount, note))
            {
                emit(event(SeqEvent::Kind::On, offset, note, velocity, 1.0f));
            }
        }
        // 3. old notes not in the new chord: off after the new ones (legato, glide)
        for (int k = 0; k < oldCount; ++k)
        {
            const int note = old[static_cast<std::size_t>(k)];
            if (!has(next, nextCount, note))
            {
                emit(event(SeqEvent::Kind::Off, offset, note, 0.0f, 1.0f));
            }
        }
        sounding = next;
        count = nextCount;
        tied = st.tie;
    }

    template <typename Emit>
    void releaseAll(int offset, Emit&& emit) noexcept
    {
        const int c = count;
        count = 0;
        tied = false;
        for (int k = 0; k < c; ++k)
        {
            emit(event(SeqEvent::Kind::Off, offset, sounding[static_cast<std::size_t>(k)], 0.0f, 0.0f));
        }
    }

    void removeAt(int k) noexcept
    {
        for (int j = k; j + 1 < count; ++j)
        {
            sounding[static_cast<std::size_t>(j)] = sounding[static_cast<std::size_t>(j + 1)];
        }
        --count;
    }

    SeqEvent event(SeqEvent::Kind kind, int offset, int note, float vel, float gate = -1.0f) const noexcept
    {
        SeqEvent e;
        e.kind = kind;
        e.offset = offset;
        e.note = note;
        e.velocity = vel;
        e.pitch = pitch;
        e.gate = gate >= 0.0f ? gate : (count > 0 ? 1.0f : 0.0f);
        e.accent = velocity;  // stepsN.velocity holds the last step's
        e.cv = cv;
        e.part = part;
        return e;
    }

    StepsStep pending{};
    double pendingAt = -1.0, offAt = 0.0;
    long long lastId = -1, skipId = -1;
    bool erasing = false;
    std::array<int, stepsMaxNotes> sounding{};
    int count = 0, shownStep = -1, part = stepsPartFirst;
    bool run = false, tied = false;
    float pitch = 0.0f, velocity = 100.0f / 127.0f, cv = 0.0f;
};

}  // namespace lmw::dsp
