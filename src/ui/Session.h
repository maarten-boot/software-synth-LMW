// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.19 (Phase 92): the session recorder's files, independent of JUCE so they can be unit-tested. A session file
// is text, one event per line; the first line is the header:
//   LMW-Session 1 <YYYY-MM-DDTHH:MM:SS> <version> [after <previous file name>]
// then lines "<ms> <kind> ...", ms since the file's start with one decimal:
//   C <YYYY-MM-DDTHH:MM:SS>        the clock, every minute (replay shows the time of day)
//   D / E                          a full dump begins / ends (the S lines between hold every key)
//   S <key> [<text>]               a key of the sound (the undo keys, S6.14: p:<id>, c:<input>, layer, ...) or
//                                  run:seq / run:drums; no text = empty (a cable removed)
//   V <line>                       a view line, as /view takes it (tab, edit, scroll)
//   m <hex> [<hex> [<hex>]]        a MIDI message played (keys, QWERTY, wheels, MIDI in)
//   q <part> on|off|cv <note> <velocity> <pitch> <gate> <accent>   a SEQ (part 0) / SEQ 2 (part 1) / STEPS track (4 ..
//   7) step h <track> <velocity>           a DRUMS pattern hit U <name> / R <name>            undo / redo of the step
//   named
// Texts escape backslash, new line and carriage return (\\, \n, \r). A last line without its new line (a crash
// while writing) is ignored, so is any line that cannot be read.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lmw::ui::session
{

inline constexpr const char* magic = "LMW-Session";
inline constexpr const char* extension = ".lmwsession";
inline constexpr double defaultMinutes = 60.0;  // K a: per file (10 minutes .. 24 hours)
inline constexpr std::uint64_t defaultMaxFileBytes = 100ull * 1024 * 1024;
inline constexpr std::uint64_t defaultKeepBytes = 2048ull * 1024 * 1024;  // L a: 2 GB
inline constexpr double defaultKeepDays = 90.0;
inline constexpr double thinMs = 10.0;  // D a: at most one change per key per 10 ms

inline std::string escape(std::string_view s)
{
    std::string o;
    o.reserve(s.size());
    for (const char c : s)
    {
        if (c == '\\')
        {
            o += "\\\\";
        }
        else if (c == '\n')
        {
            o += "\\n";
        }
        else if (c == '\r')
        {
            o += "\\r";
        }
        else
        {
            o += c;
        }
    }
    return o;
}

inline std::string unescape(std::string_view s)
{
    std::string o;
    o.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] != '\\' || i + 1 >= s.size())
        {
            o += s[i];
            continue;
        }
        const char n = s[++i];
        o += n == 'n' ? '\n' : n == 'r' ? '\r' : n;
    }
    return o;
}

struct Event
{
    enum class Kind : char
    {
        Clock = 'C',
        DumpBegin = 'D',
        DumpEnd = 'E',
        State = 'S',
        View = 'V',
        Midi = 'm',
        Seq = 'q',
        Hit = 'h',
        Undo = 'U',
        Redo = 'R'
    };
    double ms = 0.0;
    Kind kind = Kind::State;
    std::string key, text;               // State: key + text; View, Clock, Undo, Redo: text
    std::array<std::uint8_t, 3> midi{};  // Midi
    int size = 0;                        // Midi: 1 .. 3 bytes
    enum class Step : char
    {
        On,
        Off,
        Cv
    } step = Step::On;       // Seq
    int part = 0, note = 0;  // Seq; Hit: part = the track
    float velocity = 0.0f, pitch = 0.0f, gate = 0.0f, accent = 0.0f;
    bool operator==(const Event&) const = default;
};

inline std::string formatMs(double ms)
{
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", std::max(0.0, ms));
    return b;
}

inline std::string formatFloat(float v)
{
    char b[32];
    std::snprintf(b, sizeof b, "%.6g", static_cast<double>(v));
    return b;
}

// One line, with its new line.
inline std::string format(const Event& e)
{
    using K = Event::Kind;
    std::string s = formatMs(e.ms) + " " + static_cast<char>(e.kind);
    switch (e.kind)
    {
        case K::DumpBegin:
        case K::DumpEnd: break;
        case K::State:
            s += " " + e.key;
            if (!e.text.empty())
            {
                s += " " + escape(e.text);
            }
            break;
        case K::Clock:
        case K::View:
        case K::Undo:
        case K::Redo: s += " " + escape(e.text); break;
        case K::Midi:
            for (int i = 0; i < std::clamp(e.size, 1, 3); ++i)
            {
                char b[8];
                std::snprintf(b, sizeof b, " %02x", e.midi[static_cast<std::size_t>(i)]);
                s += b;
            }
            break;
        case K::Seq:
            s += " " + std::to_string(e.part) +
                 (e.step == Event::Step::On    ? " on "
                  : e.step == Event::Step::Off ? " off "
                                               : " cv ") +
                 std::to_string(e.note) + " " + formatFloat(e.velocity) + " " + formatFloat(e.pitch) + " " +
                 formatFloat(e.gate) + " " + formatFloat(e.accent);
            break;
        case K::Hit: s += " " + std::to_string(e.part) + " " + formatFloat(e.velocity); break;
    }
    return s + "\n";
}

namespace detail
{
inline std::string_view word(std::string_view& rest)
{  // the next word; rest after its space
    const auto sp = rest.find(' ');
    const auto w = rest.substr(0, sp);
    rest = sp == std::string_view::npos ? std::string_view{} : rest.substr(sp + 1);
    return w;
}

inline std::optional<double> number(std::string_view w)
{
    if (w.empty() || w.size() > 40)
    {
        return std::nullopt;
    }
    const std::string s(w);
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str() || *end != '\0')
    {
        return std::nullopt;
    }
    return v;
}
}  // namespace detail

// One line (without its new line); nothing if it cannot be read.
inline std::optional<Event> parse(std::string_view line)
{
    using K = Event::Kind;
    if (!line.empty() && line.back() == '\r')
    {
        line.remove_suffix(1);
    }
    auto rest = line;
    const auto ms = detail::number(detail::word(rest));
    const auto k = detail::word(rest);
    if (!ms || k.size() != 1)
    {
        return std::nullopt;
    }
    Event e;
    e.ms = *ms;
    e.kind = static_cast<K>(k[0]);
    switch (e.kind)
    {
        case K::DumpBegin:
        case K::DumpEnd: return e;
        case K::State:
        {
            e.key = std::string(detail::word(rest));
            if (e.key.empty())
            {
                return std::nullopt;
            }
            e.text = unescape(rest);
            return e;
        }
        case K::Clock:
        case K::View:
        case K::Undo:
        case K::Redo: e.text = unescape(rest); return e;
        case K::Midi:
        {
            while (!rest.empty() && e.size < 3)
            {
                const std::string w(detail::word(rest));
                char* end = nullptr;
                const long v = std::strtol(w.c_str(), &end, 16);
                if (w.empty() || *end != '\0' || v < 0 || v > 255)
                {
                    return std::nullopt;
                }
                e.midi[static_cast<std::size_t>(e.size++)] = static_cast<std::uint8_t>(v);
            }
            if (e.size == 0 || (e.midi[0] & 0x80) == 0)
            {
                return std::nullopt;
            }
            return e;
        }
        case K::Seq:
        {
            const auto part = detail::number(detail::word(rest));
            const auto st = detail::word(rest);
            const auto note = detail::number(detail::word(rest)), vel = detail::number(detail::word(rest)),
                       pitch = detail::number(detail::word(rest)), gate = detail::number(detail::word(rest)),
                       acc = detail::number(detail::word(rest));
            if (!part || !note || !vel || !pitch || !gate || !acc ||
                (*part != 0 && *part != 1 && (*part < 4 || *part > 7)))
            {
                return std::nullopt;  // S5.49: 4 .. 7 STEPS
            }
            if (st == "on")
            {
                e.step = Event::Step::On;
            }
            else if (st == "off")
            {
                e.step = Event::Step::Off;
            }
            else if (st == "cv")
            {
                e.step = Event::Step::Cv;
            }
            else
            {
                return std::nullopt;
            }
            e.part = static_cast<int>(*part);
            e.note = std::clamp(static_cast<int>(*note), 0, 127);
            e.velocity = static_cast<float>(*vel);
            e.pitch = static_cast<float>(*pitch);
            e.gate = static_cast<float>(*gate);
            e.accent = static_cast<float>(*acc);
            return e;
        }
        case K::Hit:
        {
            const auto t = detail::number(detail::word(rest)), v = detail::number(detail::word(rest));
            if (!t || !v || *t < 0 || *t > 63)
            {
                return std::nullopt;
            }
            e.part = static_cast<int>(*t);
            e.velocity = static_cast<float>(*v);
            return e;
        }
    }
    return std::nullopt;
}

struct Header
{
    std::string started;  // YYYY-MM-DDTHH:MM:SS
    std::string version;
    std::string after;  // the file this one continues ("" = a new session)
    bool operator==(const Header&) const = default;
};

inline std::string format(const Header& h)
{
    std::string s = std::string(magic) + " 1 " + h.started + " " + (h.version.empty() ? "?" : h.version);
    if (!h.after.empty())
    {
        s += " after " + h.after;
    }
    return s + "\n";
}

struct File
{
    Header header;
    std::vector<Event> events;
};

// A whole file's text: the header, then every whole line that can be read (a cut-off last line is left out).
inline std::optional<File> read(std::string_view text)
{
    const auto nl = text.find('\n');
    if (nl == std::string_view::npos)
    {
        return std::nullopt;
    }
    auto head = text.substr(0, nl);
    if (!head.empty() && head.back() == '\r')
    {
        head.remove_suffix(1);
    }
    File f;
    if (detail::word(head) != magic || detail::word(head) != "1")
    {
        return std::nullopt;
    }
    f.header.started = std::string(detail::word(head));
    f.header.version = std::string(detail::word(head));
    if (detail::word(head) == "after")
    {
        f.header.after = std::string(head);
    }
    text.remove_prefix(nl + 1);
    while (true)
    {
        const auto end = text.find('\n');
        if (end == std::string_view::npos)
        {
            break;  // no new line: cut off (or the end)
        }
        if (auto e = parse(text.substr(0, end)))
        {
            f.events.push_back(std::move(*e));
        }
        text.remove_prefix(end + 1);
    }
    return f;
}

// J a: session-YYYY-MM-DD_HH-MM-SS.lmwsession (sorts by date-time); .gz is added when compressed.
inline std::string fileName(int y, int mo, int d, int h, int mi, int s)
{
    char b[64];
    std::snprintf(b, sizeof b, "session-%04d-%02d-%02d_%02d-%02d-%02d%s", y, mo, d, h, mi, s, extension);
    return b;
}

inline bool isSessionFile(std::string_view name)
{
    if (name.rfind("session-", 0) != 0)
    {
        return false;
    }
    if (name.size() > 3 && name.substr(name.size() - 3) == ".gz")
    {
        name.remove_suffix(3);
    }
    return name.size() > 11 && name.substr(name.size() - 11) == extension;
}

inline std::string baseName(std::string_view name)
{  // without .gz
    if (name.size() > 3 && name.substr(name.size() - 3) == ".gz")
    {
        name.remove_suffix(3);
    }
    return std::string(name);
}

// K a: the next file once the time limit or the size limit is reached.
inline bool needsNewFile(double elapsedMs, std::uint64_t bytes, double limitMinutes, std::uint64_t limitBytes)
{
    return elapsedMs >= std::clamp(limitMinutes, 10.0, 24.0 * 60.0) * 60000.0 || bytes >= limitBytes;
}

// L a: the files to delete so at most keepBytes and keepDays are kept; the oldest go first (by name = date-time),
// never `current`.
struct Stored
{
    std::string name;
    std::uint64_t bytes = 0;
    double ageDays = 0.0;
};

inline std::vector<std::string> toDelete(std::vector<Stored> files, std::uint64_t keepBytes, double keepDays,
                                         std::string_view current)
{
    std::sort(files.begin(), files.end(),
              [](const Stored& a, const Stored& b)
              {
                  return baseName(a.name) < baseName(b.name);
              });
    std::uint64_t total = 0;
    for (const auto& f : files)
    {
        total += f.bytes;
    }
    std::vector<std::string> out;
    for (const auto& f : files)
    {
        if (baseName(f.name) == baseName(current))
        {
            continue;
        }
        if (f.ageDays > keepDays || total > keepBytes)
        {
            out.push_back(f.name);
            total -= std::min(total, f.bytes);
        }
    }
    return out;
}

using State = std::map<std::string, std::string>;

// The keys whose text changed from `before` to `now` (a key gone: its text ""), in key order.
inline std::vector<std::pair<std::string, std::string>> diff(const State& before, const State& now)
{
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& [k, v] : now)
    {
        const auto it = before.find(k);
        if (it == before.end() ? !v.empty() : it->second != v)
        {
            out.emplace_back(k, v);
        }
    }
    for (const auto& [k, v] : before)
    {
        if (!now.contains(k) && !v.empty())
        {
            out.emplace_back(k, std::string());
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// D a: the sound polled at most once per thinMs; each poll writes the keys changed since the last one written, so a
// fader moved fast gives at most one line per 10 ms and its last value is never lost.
class Changes
{
public:
    // The changes to write at `ms` (nothing before thinMs since the last poll that was let through).
    std::vector<std::pair<std::string, std::string>> poll(const State& now, double ms)
    {
        if (polled && ms - lastMs < thinMs)
        {
            return {};
        }
        polled = true;
        lastMs = ms;
        auto d = diff(written, now);
        written = now;
        return d;
    }

    void reset(const State& now, double ms)
    {
        written = now;
        polled = true;
        lastMs = ms;
    }  // after a dump

    const State& last() const noexcept
    {
        return written;
    }

private:
    State written;
    double lastMs = 0.0;
    bool polled = false;
};

// The index of the last dump that begins before event `index` (0 if none: the file always starts with one).
inline std::size_t dumpBefore(const std::vector<Event>& ev, std::size_t index)
{
    for (std::size_t i = std::min(index, ev.size()); i-- > 0;)
    {
        if (ev[i].kind == Event::Kind::DumpBegin)
        {
            return i;
        }
    }
    return 0;
}

// The sound (S keys) and the view lines after the events before `index`: from the last dump before it (P a: jump).
struct Snapshot
{
    State state;
    std::map<std::string, std::string> view;
};

inline Snapshot stateAt(const std::vector<Event>& ev, std::size_t index)
{
    Snapshot s;
    const std::size_t from = dumpBefore(ev, index);
    // The view lines come from before the dump too (a dump holds the sound only).
    for (std::size_t i = 0; i < std::min(index, ev.size()); ++i)
    {
        const auto& e = ev[i];
        if (e.kind == Event::Kind::View)
        {
            s.view[e.text.substr(0, e.text.find(' '))] = e.text;
        }
        if (i < from)
        {
            continue;
        }
        if (e.kind == Event::Kind::DumpBegin)
        {
            s.state.clear();
        }
        else if (e.kind == Event::Kind::State)
        {
            if (e.text.empty())
            {
                s.state.erase(e.key);
            }
            else
            {
                s.state[e.key] = e.text;
            }
        }
    }
    return s;
}

// The first event at or after `ms`.
inline std::size_t indexAt(const std::vector<Event>& ev, double ms)
{
    return static_cast<std::size_t>(std::lower_bound(ev.begin(), ev.end(), ms,
                                                     [](const Event& e, double t)
                                                     {
                                                         return e.ms < t;
                                                     }) -
                                    ev.begin());
}

// "m:ss" (or "h:mm:ss" from an hour).
inline std::string clockText(double ms)
{
    const long s = static_cast<long>(std::max(0.0, ms) / 1000.0);
    char b[32];
    if (s >= 3600)
    {
        std::snprintf(b, sizeof b, "%ld:%02ld:%02ld", s / 3600, (s / 60) % 60, s % 60);
    }
    else
    {
        std::snprintf(b, sizeof b, "%ld:%02ld", s / 60, s % 60);
    }
    return b;
}

// ---- Replay transport (Phase 94, S7.19 W–AD) ----

// Z a: a "change" is a sound change, a dump (a load) or an undo / redo step; notes, clock and view lines are not.
inline bool isChange(const Event& e)
{
    using K = Event::Kind;
    return e.kind == K::State || e.kind == K::DumpBegin || e.kind == K::Undo || e.kind == K::Redo;
}

// The starts of the changes: changes less than changeGapMs apart are one (a fader drag); a dump is one of its own
// (its lines with it), and the change after it starts a new one however soon.
inline constexpr double changeGapMs = 1000.0;

inline std::vector<double> changeStarts(const std::vector<Event>& ev)
{
    std::vector<double> out;
    double last = -1e300;
    bool inDump = false;
    for (const auto& e : ev)
    {
        if (e.kind == Event::Kind::DumpEnd)
        {
            inDump = false;
            last = -1e300;
            continue;
        }
        if (inDump || !isChange(e))
        {
            continue;
        }
        if (e.kind == Event::Kind::DumpBegin)
        {
            out.push_back(e.ms);
            inDump = true;
            continue;
        }
        if (e.ms - last >= changeGapMs)
        {
            out.push_back(e.ms);
        }
        last = e.ms;
    }
    return out;
}

// The next change after `ms`; the previous one before it (backTolerance earlier, so a second press while it plays
// goes further back, as a player's "previous" does).
inline std::optional<double> nextChange(const std::vector<Event>& ev, double ms)
{
    for (const double t : changeStarts(ev))
    {
        if (t > ms + 1.0)
        {
            return t;
        }
    }
    return std::nullopt;
}

inline std::optional<double> prevChange(const std::vector<Event>& ev, double ms, double backTolerance = 500.0)
{
    std::optional<double> found;
    for (const double t : changeStarts(ev))
    {
        if (t < ms - backTolerance)
        {
            found = t;
        }
    }
    return found;
}

// "YYYY-MM-DDTHH:MM:SS" as seconds since 1970-01-01 (the civil calendar, no time zone).
inline std::optional<double> civilSeconds(std::string_view t)
{
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
    const std::string str(t);
    if (std::sscanf(str.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6)
    {
        return std::nullopt;
    }
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 60)
    {
        return std::nullopt;
    }
    y -= mo <= 2;  // days from civil (H. Hinnant)
    const long era = (y >= 0 ? y : y - 399) / 400;
    const long yoe = y - era * 400;
    const long doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const double days = static_cast<double>(era * 146097 + doe - 719468);
    return days * 86400.0 + h * 3600.0 + mi * 60.0 + s;
}

// AA a: the position (ms) of a time of day hh:mm in a file: the first such moment from the file's start (the header),
// measured from the last clock line before it; nothing when the file does not reach it.
inline std::optional<double> msAtClock(const File& f, int hh, int mm)
{
    if (hh < 0 || hh > 23 || mm < 0 || mm > 59)
    {
        return std::nullopt;
    }
    const auto start = civilSeconds(f.header.started);
    if (!start)
    {
        return std::nullopt;
    }
    double target = std::floor(*start / 86400.0) * 86400.0 + hh * 3600.0 + mm * 60.0;
    if (target < *start - 60.0)
    {
        target += 86400.0;  // after midnight (within the minute of the start: that one)
    }
    double refMs = 0.0, refSec = *start;
    for (const auto& e : f.events)
    {
        if (e.kind != Event::Kind::Clock)
        {
            continue;
        }
        const auto c = civilSeconds(e.text);
        if (!c || *c > target)
        {
            continue;
        }
        if (*c >= refSec)
        {
            refSec = *c;
            refMs = e.ms;
        }
    }
    const double ms = std::max(0.0, refMs + (target - refSec) * 1000.0);
    const double end = f.events.empty() ? 0.0 : f.events.back().ms;
    if (ms > end)
    {
        return std::nullopt;
    }
    return ms;
}

// AA a: a Go to text: "m:ss" or "h:mm:ss" = a position; "@hh:mm" (or "at hh:mm") = a time of day.
struct GoTo
{
    bool clock = false;
    double ms = 0.0;
    int hh = 0, mm = 0;
};

inline std::optional<GoTo> parseGoTo(std::string_view t)
{
    while (!t.empty() && t.front() == ' ')
    {
        t.remove_prefix(1);
    }
    while (!t.empty() && t.back() == ' ')
    {
        t.remove_suffix(1);
    }
    GoTo g;
    if (!t.empty() && t.front() == '@')
    {
        g.clock = true;
        t.remove_prefix(1);
    }
    else if (t.rfind("at ", 0) == 0)
    {
        g.clock = true;
        t.remove_prefix(3);
    }
    std::vector<int> parts;
    std::string cur;
    for (const char c : std::string(t) + ":")
    {
        if (c == ':')
        {
            if (cur.empty() || cur.size() > 4)
            {
                return std::nullopt;
            }
            parts.push_back(std::atoi(cur.c_str()));
            cur.clear();
        }
        else if (c >= '0' && c <= '9')
        {
            cur += c;
        }
        else
        {
            return std::nullopt;
        }
    }
    if (g.clock)
    {
        if (parts.size() != 2 || parts[0] > 23 || parts[1] > 59)
        {
            return std::nullopt;
        }
        g.hh = parts[0];
        g.mm = parts[1];
        return g;
    }
    if (parts.size() == 2 && parts[1] < 60)
    {
        g.ms = (parts[0] * 60.0 + parts[1]) * 1000.0;
    }
    else if (parts.size() == 3 && parts[1] < 60 && parts[2] < 60)
    {
        g.ms = (parts[0] * 3600.0 + parts[1] * 60.0 + parts[2]) * 1000.0;
    }
    else
    {
        return std::nullopt;
    }
    return g;
}

// AA a: the Events menu: every dump (the file start, a load: with the sound's name), a name change, undo / redo.
struct Mark
{
    double ms = 0.0;
    std::string text;
    bool dump = false;
};

inline std::vector<Mark> marks(const std::vector<Event>& ev)
{
    std::vector<Mark> out;
    for (std::size_t i = 0; i < ev.size(); ++i)
    {
        const auto& e = ev[i];
        if (e.kind == Event::Kind::DumpBegin)
        {
            std::string name;
            for (std::size_t j = i + 1; j < ev.size() && ev[j].kind == Event::Kind::State; ++j)
            {
                if (ev[j].key == "name")
                {
                    name = ev[j].text;
                }
            }
            out.push_back(
                {e.ms, std::string(out.empty() && e.ms < 1.0 ? "Start" : "Load") + (name.empty() ? "" : ": " + name),
                 true});
            while (i + 1 < ev.size() && ev[i + 1].kind == Event::Kind::State)
            {
                ++i;
            }
        }
        else if (e.kind == Event::Kind::State && e.key == "name")
        {
            out.push_back({e.ms, "Name: " + e.text, false});
        }
        else if (e.kind == Event::Kind::Undo || e.kind == Event::Kind::Redo)
        {
            out.push_back({e.ms, std::string(e.kind == Event::Kind::Undo ? "Undo " : "Redo ") + e.text, false});
        }
    }
    return out;
}

}  // namespace lmw::ui::session
