// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.37 (Phase 63): PLAYER — Standard MIDI files (type 0 and 1) read into one list of notes in seconds (the tempo
// map applied, all tracks merged, channel 10 — drums — left out), and played back in time: tempo %, transpose, loop,
// a jump, every note released at Stop or a jump. Pure C++, no JUCE. MidiPlayer runs on the audio thread (no
// allocation); readMidiFile on the message thread.
// Spec S5.45 (Phase 87): controllers and pitch bend kept as events (kind), played as Record Normal (sustain) or All
// (also bend and mod wheel); a song written back as a type 0 file; takes built from recorded events, merged
// (Overdub) and quantised; TakeClock times a recording (count-in, armed, recording) and Click ticks it.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lmw::dsp
{

struct MidiNote
{
    enum : std::uint8_t
    {
        Note = 0,
        Control = 1,
        Bend = 2
    };

    double time = 0.0;                    // seconds from the start (at 100 % tempo)
    bool on = true;                       // Note: on / off (Control, Bend: false)
    std::uint8_t note = 60, channel = 1;  // channel 1..16; Control: the controller number
    float velocity = 0.0f;                // Note: 0..1 (note-on); Control: value / 127; Bend: -1..+1
    std::uint8_t kind = Note;             // Spec S5.45
};

struct MidiSong
{
    std::vector<MidiNote> events;  // in time order; a note-off before a note-on at the same time
    double length = 0.0;           // seconds (the last event)
    int tracks = 0, notes = 0, maxAtOnce = 0, format = 0;
    int drumHits = 0;  // Spec S5.39: channel 10 note-ons (played on DRUMS)
};

namespace midifile_detail
{
struct Reader
{
    std::string_view d;
    std::size_t p = 0;
    bool ok = true;

    std::uint8_t byte()
    {
        if (p >= d.size())
        {
            ok = false;
            return 0;
        }
        return static_cast<std::uint8_t>(d[p++]);
    }

    std::uint32_t be(int n)
    {
        std::uint32_t v = 0;
        for (int i = 0; i < n; ++i)
        {
            v = (v << 8) | byte();
        }
        return v;
    }

    std::uint32_t vlq()
    {
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i)
        {
            const auto b = byte();
            v = (v << 7) | (b & 0x7Fu);
            if ((b & 0x80u) == 0)
            {
                return v;
            }
        }
        ok = false;
        return v;
    }
};
}  // namespace midifile_detail

// Reads a Standard MIDI file; nothing (and `error` set) when it is not one or uses SMPTE time.
inline std::optional<MidiSong> readMidiFile(std::string_view data, std::string* error = nullptr)
{
    using midifile_detail::Reader;
    const auto fail = [error](const char* why)
    {
        if (error != nullptr)
        {
            *error = why;
        }
        return std::optional<MidiSong>();
    };
    Reader r{data};
    if (data.substr(0, 4) != "MThd")
    {
        return fail("Not a MIDI file (no MThd header).");
    }
    r.p = 4;
    const auto headerLength = r.be(4);
    const int format = static_cast<int>(r.be(2)), tracks = static_cast<int>(r.be(2));
    const auto division = r.be(2);
    r.p = 8 + headerLength;
    if (!r.ok || format > 2)
    {
        return fail("This MIDI file has an unknown format.");
    }
    if ((division & 0x8000u) != 0 || division == 0)
    {
        return fail("MIDI files timed in SMPTE frames are not supported.");
    }

    struct Raw
    {
        std::uint64_t tick;
        int order;
        bool on;
        std::uint8_t note, channel, velocity;
        std::uint8_t kind = MidiNote::Note;
        int bend = 0;
    };

    std::vector<Raw> raw;
    std::vector<std::pair<std::uint64_t, std::uint32_t>> tempos{{0, 500000}};  // tick, microseconds per quarter
    int order = 0;
    for (int t = 0; t < tracks && r.ok && r.p + 8 <= data.size(); ++t)
    {
        if (data.substr(r.p, 4) != "MTrk")
        {
            r.p += 4;
            r.p += r.be(4);
            --t;
            continue;
        }  // an unknown chunk: skipped
        r.p += 4;
        const auto length = r.be(4);
        const auto end = std::min<std::size_t>(data.size(), r.p + length);
        std::uint64_t tick = 0;
        std::uint8_t status = 0;
        while (r.ok && r.p < end)
        {
            tick += r.vlq();
            auto b = r.byte();
            if (b == 0xFF)
            {  // meta: tempo, end of track, the rest skipped
                const auto type = r.byte();
                const auto len = r.vlq();
                if (type == 0x51 && len == 3)
                {
                    tempos.emplace_back(tick, r.be(3));
                }
                else
                {
                    r.p += len;
                }
                if (type == 0x2F)
                {
                    break;
                }
                continue;
            }
            if (b == 0xF0 || b == 0xF7)
            {
                r.p += r.vlq();
                continue;
            }  // SysEx
            if ((b & 0x80u) != 0)
            {
                status = b;
            }
            else
            {
                --r.p;  // running status: b was data
            }
            const std::uint8_t kind = status & 0xF0u, channel = static_cast<std::uint8_t>((status & 0x0Fu) + 1);
            if (kind == 0x80 || kind == 0x90)
            {
                const auto note = r.byte(), velocity = r.byte();
                const bool on = kind == 0x90 && velocity > 0;
                if (channel != 10 || on)
                {
                    raw.push_back({tick, order++, on, note, channel, velocity});  // S5.39: drum hits kept (no offs)
                }
            }
            else if (kind == 0xB0 || kind == 0xE0)
            {  // S5.45: controllers and bend kept (not channel 10)
                const auto a = r.byte(), b = r.byte();
                if (channel != 10)
                {
                    Raw c{tick, order++, false, a, channel, b, kind == 0xB0 ? MidiNote::Control : MidiNote::Bend};
                    if (kind == 0xE0)
                    {
                        c.bend = ((b & 0x7F) << 7 | (a & 0x7F)) - 8192;
                    }
                    raw.push_back(c);
                }
            }
            else if (kind == 0xA0)
            {
                r.byte();
                r.byte();
            }
            else if (kind == 0xC0 || kind == 0xD0)
            {
                r.byte();
            }
            else
            {
                r.ok = false;
            }
        }
        r.p = end;
    }
    if (!r.ok && raw.empty())
    {
        return fail("The MIDI file is damaged.");
    }
    std::stable_sort(tempos.begin(), tempos.end(),
                     [](const auto& a, const auto& b)
                     {
                         return a.first < b.first;
                     });
    std::stable_sort(raw.begin(), raw.end(),
                     [](const Raw& a, const Raw& b)
                     {
                         if (a.tick != b.tick)
                         {
                             return a.tick < b.tick;
                         }
                         const auto rank = [](const Raw& x)
                         {
                             return x.kind != MidiNote::Note ? 1 : x.on ? 2 : 0;
                         };
                         if (rank(a) != rank(b))
                         {
                             return rank(a) < rank(b);  // offs, then controllers, then ons at one tick
                         }
                         return a.order < b.order;
                     });
    // Ticks to seconds over the tempo map.
    const auto seconds = [&](std::uint64_t tick)
    {
        double s = 0.0;
        std::uint64_t at = 0;
        std::uint32_t us = 500000;
        for (const auto& [t, tempo] : tempos)
        {
            if (t >= tick)
            {
                break;
            }
            s += static_cast<double>(t - at) * us / 1e6 / division;
            at = t;
            us = tempo;
        }
        return s + static_cast<double>(tick - at) * us / 1e6 / division;
    };
    MidiSong song;
    song.format = format;
    song.tracks = tracks;
    std::array<int, 16 * 128> held{};
    int sounding = 0;
    for (const auto& e : raw)
    {
        if (e.kind == MidiNote::Control)
        {  // S5.45
            song.events.push_back({seconds(e.tick), false, e.note, e.channel, static_cast<float>(e.velocity) / 127.0f,
                                   MidiNote::Control});
            continue;
        }
        if (e.kind == MidiNote::Bend)
        {
            song.events.push_back(
                {seconds(e.tick), false, 0, e.channel, static_cast<float>(e.bend) / 8192.0f, MidiNote::Bend});
            continue;
        }
        if (e.channel == 10)
        {  // S5.39: a drum hit (for DRUMS), not counted as a note
            song.events.push_back({seconds(e.tick), true, e.note, e.channel, static_cast<float>(e.velocity) / 127.0f});
            ++song.drumHits;
            continue;
        }
        auto& h = held[static_cast<std::size_t>((e.channel - 1) * 128 + e.note)];
        if (e.on)
        {
            ++h;
            ++sounding;
            ++song.notes;
            song.maxAtOnce = std::max(song.maxAtOnce, sounding);
        }
        else if (h > 0)
        {
            --h;
            --sounding;
        }
        else
        {
            continue;  // an off without an on
        }
        song.events.push_back(
            {seconds(e.tick), e.on, e.note, e.channel, e.on ? static_cast<float>(e.velocity) / 127.0f : 0.0f});
    }
    song.length = song.events.empty() ? 0.0 : song.events.back().time;
    return song;
}

// A note the player sends at `offset` samples into the block.
struct PlayerEvent
{
    int offset = 0;
    bool on = true;
    int note = 60, channel = 1;
    float velocity = 0.0f;
    int kind = MidiNote::Note;  // S5.45: Control (note = controller, velocity = value 0..1), Bend (velocity -1..+1)
};

class MidiPlayer
{
public:
    void prepare(double sr) noexcept
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
    }

    double position() const noexcept
    {
        return pos;
    }

    bool playing() const noexcept
    {
        return run;
    }

    void play() noexcept
    {
        run = true;
    }

    // Spec S5.45: Record Normal plays the sustain pedal (controller 64); All also the mod wheel (1) and pitch bend.
    void setAllEvents(bool all) noexcept
    {
        allEvents = all;
    }

    // Stops (or pauses at the position) and releases every sounding note at `offset`.
    template <typename Emit>
    void stop(const MidiSong* song, int offset, Emit&& emit) noexcept
    {
        releaseAll(offset, emit);
        run = false;
        (void)song;
    }

    // Jumps to `seconds` (also back to 0): the sounding notes end there.
    template <typename Emit>
    void seek(const MidiSong* song, double seconds, int offset, Emit&& emit) noexcept
    {
        releaseAll(offset, emit);
        pos = std::max(0.0, seconds);
        next = 0;
        if (song != nullptr)
        {
            while (next < song->events.size() && song->events[next].time < pos)
            {
                ++next;
            }
        }
    }

    // Plays `n` samples: tempo 0.25..2 (x the file's), transpose semitones; at the end, loops or stops.
    template <typename Emit>
    void process(const MidiSong* song, int n, double tempo, int transpose, bool loop, Emit&& emit) noexcept
    {
        if (!run || song == nullptr || song->events.empty())
        {
            return;
        }
        const double step = std::clamp(tempo, 0.25, 2.0) / sampleRate;
        for (int i = 0; i < n; ++i)
        {
            while (next < song->events.size() && song->events[next].time <= pos)
            {
                const auto& e = song->events[next++];
                if (e.kind == MidiNote::Bend)
                {
                    if (allEvents)
                    {
                        bendSent = e.velocity != 0.0f;
                        emit(PlayerEvent{i, false, 0, e.channel, e.velocity, MidiNote::Bend});
                    }
                    continue;
                }
                if (e.kind == MidiNote::Control)
                {
                    if (e.note == 64 || (allEvents && e.note == 1))
                    {
                        if (e.note == 64)
                        {
                            sustainSent = e.velocity >= 0.5f;
                        }
                        emit(PlayerEvent{i, false, e.note, e.channel, e.velocity, MidiNote::Control});
                    }
                    continue;
                }
                if (e.channel == 10)
                {
                    emit(PlayerEvent{i, true, e.note, 10, e.velocity});
                    continue;
                }  // S5.39: a drum hit
                const auto k = static_cast<std::size_t>((e.channel - 1) * 128 + e.note);  // by the file's note: the off
                if (e.on)
                {  // ends what its on played
                    const int note = std::clamp(static_cast<int>(e.note) + transpose, 0, 127);
                    ++sounding[k];
                    playedAs[k] = static_cast<std::uint8_t>(note);
                    emit(PlayerEvent{i, true, note, e.channel, e.velocity});
                }
                else if (sounding[k] > 0)
                {
                    --sounding[k];
                    emit(PlayerEvent{i, false, playedAs[k], e.channel, 0.0f});
                }
            }
            if (next >= song->events.size())
            {  // the end
                releaseAll(i, emit);
                if (loop)
                {
                    pos = 0.0;
                    next = 0;
                    continue;
                }
                run = false;
                pos = 0.0;
                next = 0;
                return;
            }
            pos += step;
        }
    }

private:
    template <typename Emit>
    void releaseAll(int offset, Emit&& emit) noexcept
    {
        for (std::size_t k = 0; k < sounding.size(); ++k)
        {
            while (sounding[k] > 0)
            {
                --sounding[k];
                emit(PlayerEvent{offset, false, playedAs[k], static_cast<int>(k / 128) + 1, 0.0f});
            }
        }
        if (sustainSent)
        {
            sustainSent = false;
            emit(PlayerEvent{offset, false, 64, 1, 0.0f, MidiNote::Control});
        }  // S5.45
        if (bendSent)
        {
            bendSent = false;
            emit(PlayerEvent{offset, false, 0, 1, 0.0f, MidiNote::Bend});
        }
    }

    double sampleRate = 48000.0, pos = 0.0;
    std::size_t next = 0;
    bool run = false, allEvents = false, sustainSent = false, bendSent = false;
    std::array<std::uint8_t, 16 * 128> sounding{}, playedAs{};
};

// ---- Spec S5.45: takes ----

// Recorded (or merged) events into a song, one track: in time order (offs, then controllers, then ons at one time),
// an off without an on dropped, a note still held at `end` ended there; the counts as readMidiFile gives them.
inline MidiSong songFromEvents(std::vector<MidiNote> events, double end)
{
    const auto rank = [](const MidiNote& x)
    {
        return x.kind != MidiNote::Note ? 1 : x.on ? 2 : 0;
    };
    std::stable_sort(events.begin(), events.end(),
                     [&](const MidiNote& a, const MidiNote& b)
                     {
                         if (a.time != b.time)
                         {
                             return a.time < b.time;
                         }
                         return rank(a) < rank(b);
                     });
    MidiSong song;
    song.tracks = 1;
    std::array<int, 16 * 128> held{};
    int sounding = 0;
    for (auto e : events)
    {
        e.time = std::max(0.0, e.time);
        if (e.kind == MidiNote::Note && e.channel == 10)
        {
            if (e.on)
            {
                song.events.push_back(e);
                ++song.drumHits;
            }
            continue;
        }
        if (e.kind == MidiNote::Note)
        {
            auto& h = held[static_cast<std::size_t>((std::clamp<int>(e.channel, 1, 16) - 1) * 128 + (e.note & 0x7F))];
            if (e.on)
            {
                ++h;
                ++sounding;
                ++song.notes;
                song.maxAtOnce = std::max(song.maxAtOnce, sounding);
            }
            else if (h > 0)
            {
                --h;
                --sounding;
            }
            else
            {
                continue;
            }
        }
        song.events.push_back(e);
    }
    const double last = song.events.empty() ? 0.0 : song.events.back().time;
    const double stop = std::max(end, last);
    for (std::size_t k = 0; k < held.size(); ++k)
    {
        for (; held[k] > 0; --held[k])
        {
            song.events.push_back(
                {stop, false, static_cast<std::uint8_t>(k % 128), static_cast<std::uint8_t>(k / 128 + 1), 0.0f});
        }
    }
    song.length = song.events.empty() ? 0.0 : std::max(stop, song.events.back().time);
    return song;
}

// Overdub: the events of `base` and the new ones together.
inline MidiSong mergeTake(const MidiSong& base, const std::vector<MidiNote>& added, double end)
{
    std::vector<MidiNote> all(base.events);
    all.insert(all.end(), added.begin(), added.end());
    return songFromEvents(std::move(all), std::max(end, base.length));
}

// Quantise: each note-on to the nearest step of 1/`division` note at `bpm` (division 8, 16, 32), its off moved as
// far (the length kept); controllers stay where they are.
inline MidiSong quantise(const MidiSong& song, double bpm, int division)
{
    const double grid = 240.0 / (std::clamp(bpm, 20.0, 400.0) * std::max(1, division));
    std::vector<MidiNote> out;
    out.reserve(song.events.size());
    std::array<std::vector<double>, 16 * 128> shift{};  // per note: the moves of its sounding ons, oldest first
    for (auto e : song.events)
    {
        if (e.kind == MidiNote::Note)
        {
            const auto k = static_cast<std::size_t>((std::clamp<int>(e.channel, 1, 16) - 1) * 128 + (e.note & 0x7F));
            if (e.on)
            {
                const double to = std::round(e.time / grid) * grid;
                if (e.channel != 10)
                {
                    shift[k].push_back(to - e.time);
                }
                e.time = to;
            }
            else if (!shift[k].empty())
            {
                e.time = std::max(0.0, e.time + shift[k].front());
                shift[k].erase(shift[k].begin());
            }
        }
        out.push_back(e);
    }
    return songFromEvents(std::move(out), song.length);
}

// A song as a Standard MIDI file: type 0, 480 ticks a quarter, one tempo (bpm); notes, controllers and bend; a drum
// hit (channel 10, no off) gets an off 1/16 later.
inline std::string writeMidiFile(const MidiSong& song, double bpm)
{
    constexpr int division = 480;
    bpm = std::clamp(bpm, 20.0, 400.0);

    struct Ev
    {
        std::uint64_t tick;
        int rank, order;
        std::uint8_t b0, b1, b2;
    };

    std::vector<Ev> evs;
    const auto tick = [&](double t)
    {
        return static_cast<std::uint64_t>(std::llround(std::max(0.0, t) * bpm / 60.0 * division));
    };
    int order = 0;
    for (const auto& e : song.events)
    {
        const auto ch = static_cast<std::uint8_t>(std::clamp<int>(e.channel, 1, 16) - 1);
        const auto t = tick(e.time);
        if (e.kind == MidiNote::Control)
        {
            evs.push_back({t, 1, order++, static_cast<std::uint8_t>(0xB0 | ch),
                           static_cast<std::uint8_t>(e.note & 0x7F),
                           static_cast<std::uint8_t>(std::clamp(std::lround(e.velocity * 127.0f), 0L, 127L))});
        }
        else if (e.kind == MidiNote::Bend)
        {
            const auto v = static_cast<int>(std::clamp(std::lround(e.velocity * 8192.0f) + 8192L, 0L, 16383L));
            evs.push_back({t, 1, order++, static_cast<std::uint8_t>(0xE0 | ch), static_cast<std::uint8_t>(v & 0x7F),
                           static_cast<std::uint8_t>(v >> 7)});
        }
        else if (e.on)
        {
            const auto vel = static_cast<std::uint8_t>(std::clamp(std::lround(e.velocity * 127.0f), 1L, 127L));
            evs.push_back(
                {t, 2, order++, static_cast<std::uint8_t>(0x90 | ch), static_cast<std::uint8_t>(e.note & 0x7F), vel});
            if (e.channel == 10)
            {
                evs.push_back({t + division / 4, 0, order++, static_cast<std::uint8_t>(0x80 | ch),
                               static_cast<std::uint8_t>(e.note & 0x7F), 0});
            }
        }
        else
        {
            evs.push_back(
                {t, 0, order++, static_cast<std::uint8_t>(0x80 | ch), static_cast<std::uint8_t>(e.note & 0x7F), 0});
        }
    }
    std::stable_sort(evs.begin(), evs.end(),
                     [](const Ev& a, const Ev& b)
                     {
                         if (a.tick != b.tick)
                         {
                             return a.tick < b.tick;
                         }
                         if (a.rank != b.rank)
                         {
                             return a.rank < b.rank;
                         }
                         return a.order < b.order;
                     });
    const auto be = [](std::string& out, std::uint32_t v, int n)
    {
        for (int i = n - 1; i >= 0; --i)
        {
            out += static_cast<char>((v >> (8 * i)) & 0xFF);
        }
    };
    const auto vlq = [](std::string& out, std::uint64_t v)
    {
        char buf[10];
        int n = 0;
        buf[n++] = static_cast<char>(v & 0x7F);
        while ((v >>= 7) != 0 && n < 10)
        {
            buf[n++] = static_cast<char>(0x80 | (v & 0x7F));
        }
        while (n > 0)
        {
            out += buf[--n];
        }
    };
    std::string body;
    vlq(body, 0);  // the tempo at 0
    body += "\xFF\x51\x03";
    be(body, static_cast<std::uint32_t>(std::lround(60000000.0 / bpm)), 3);
    std::uint64_t at = 0;
    for (const auto& e : evs)
    {
        vlq(body, e.tick - at);
        at = e.tick;
        body += static_cast<char>(e.b0);
        body += static_cast<char>(e.b1);
        body += static_cast<char>(e.b2);
    }
    vlq(body, 0);
    body += std::string("\xFF\x2F\x00", 3);
    std::string out = "MThd";
    be(out, 6, 4);
    be(out, 0, 2);
    be(out, 1, 2);
    be(out, division, 2);
    out += "MTrk";
    be(out, static_cast<std::uint32_t>(body.size()), 4);
    return out + body;
}

// Times a recording (audio thread, no allocation). Count-in: a bar of 4 beats before the take (time runs from
// -bar to 0, then Recording); Armed: the first event starts the take (its time 0); Recording: the time runs while
// the clock runs (in a DAW while the host plays). time(offset): seconds into the take of a sample in this block.
class TakeClock
{
public:
    enum class State
    {
        Off,
        CountIn,
        Armed,
        Recording
    };

    void prepare(double sr) noexcept
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
    }

    State state() const noexcept
    {
        return st;
    }

    // countIn: a bar first; now: the take starts at once (Overdub: at `at` seconds, the player's position).
    void arm(bool countIn, double bpm, bool now, double at = 0.0) noexcept
    {
        if (countIn)
        {
            st = State::CountIn;
            blockTime = -4.0 * 60.0 / std::clamp(bpm, 20.0, 400.0);
        }
        else if (now)
        {
            st = State::Recording;
            blockTime = at;
        }
        else
        {
            st = State::Armed;
            blockTime = 0.0;
        }
    }

    void stop() noexcept
    {
        st = State::Off;
    }

    // At the start of a block of n samples: a count-in that ends in it turns to Recording.
    void beginBlock(int n) noexcept
    {
        if (st == State::CountIn && blockTime + n / sampleRate > 0.0)
        {
            st = State::Recording;
        }
    }

    void sync(double at) noexcept
    {
        blockTime = at;
    }  // Overdub: follow the player

    // The take time of an event at `offset` (Recording; Armed starts there); nothing while Off or counting in.
    bool eventTime(int offset, double& t) noexcept
    {
        if (st == State::Armed)
        {
            st = State::Recording;
            blockTime = -offset / sampleRate;
        }
        if (st != State::Recording)
        {
            return false;
        }
        t = std::max(0.0, blockTime + offset / sampleRate);
        return true;
    }

    void endBlock(int n, bool runs) noexcept
    {
        if (st == State::CountIn || (st == State::Recording && runs))
        {
            blockTime += n / sampleRate;
        }
    }

    double time() const noexcept
    {
        return blockTime;
    }  // at the next block's start

    double sampleRateHz() const noexcept
    {
        return sampleRate;
    }

private:
    double sampleRate = 48000.0, blockTime = 0.0;
    State st = State::Off;
};

// The click: a short tick on every beat of the take's time (beat 1 of each bar higher), added to the output.
class Click
{
public:
    void prepare(double sr) noexcept
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        decay = static_cast<float>(std::exp(-1.0 / (0.015 * sampleRate)));
    }

    // t0: the take time at the block start (may be below 0 in the count-in); one sample = 1 / sampleRate.
    void render(float* left, float* right, int n, double t0, double bpm) noexcept
    {
        const double beat = 60.0 / std::clamp(bpm, 20.0, 400.0);
        for (int i = 0; i < n; ++i)
        {
            const double t = t0 + i / sampleRate;
            const auto k = static_cast<long long>(std::floor(t / beat + 1e-9));
            if (k != lastBeat)
            {
                lastBeat = k;
                env = 0.3f;
                phase = 0.0;
                freq = ((k % 4) + 4) % 4 == 0 ? 1500.0 : 1000.0;
            }
            if (env > 1e-4f)
            {
                const auto v = env * static_cast<float>(std::sin(phase));
                phase += 2.0 * 3.141592653589793 * freq / sampleRate;
                env *= decay;
                left[i] += v;
                if (right != nullptr)
                {
                    right[i] += v;
                }
            }
        }
    }

    void reset() noexcept
    {
        lastBeat = -1000000;
        env = 0.0f;
    }

private:
    double sampleRate = 48000.0, phase = 0.0, freq = 1000.0;
    float env = 0.0f, decay = 0.999f;
    long long lastBeat = -1000000;
};

}  // namespace lmw::dsp
