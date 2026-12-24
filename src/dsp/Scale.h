// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.55 (Phase 117): scales per patch. A scale is a Scala file (.scl: the pitches of one octave above 1/1), with
// a Scala key mapping (.kbm) or without; the built-in ones are written the same way. From it and the Root a table
// with the pitch of each of the 128 keys, in semitones from C4: the only thing the voices see.
// Pure C++, no JUCE. Everything but reading a table is for the message thread (it allocates).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lmw::dsp
{

using KeyTable = std::array<double, 128>;     // semitones from C4 (keys.pitch x 12)
using RootTables = std::array<KeyTable, 12>;  // for Root C .. B (keys.root)

inline constexpr std::array<const char*, 12> rootNames{"C",  "C#", "D",  "Eb", "E",  "F",
                                                       "F#", "G",  "Ab", "A",  "Bb", "B"};  // keys.root

constexpr KeyTable equalKeys() noexcept
{
    KeyTable t{};
    for (std::size_t n = 0; n < t.size(); ++n)
    {
        t[n] = static_cast<double>(static_cast<int>(n) - 60);
    }
    return t;
}

// keys.a4 as an offset for every key; exactly 0 at 440 Hz.
inline double a4Offset(double hz) noexcept
{
    return hz > 0.0 && std::fabs(hz - 440.0) > 1e-9 ? 12.0 * std::log2(hz / 440.0) : 0.0;
}

struct Scale
{
    std::string name;    // one line
    std::string scl;     // the .scl text; "" = no scale
    std::string kbm;     // the .kbm text; "" = none
    bool inRow = false;  // key after key (Scala's own way), also with 5 or 7 notes

    bool empty() const noexcept
    {
        return scl.empty();
    }

    bool operator==(const Scale&) const = default;
};

namespace scaledetail
{
inline constexpr std::size_t maxText = 256 * 1024, maxNotes = 1024;

// Lines without their line ends, comments ("!") left out.
inline std::vector<std::string_view> lines(std::string_view t)
{
    std::vector<std::string_view> v;
    if (t.substr(0, 3) == "\xEF\xBB\xBF")
    {
        t.remove_prefix(3);
    }
    while (!t.empty())
    {
        const auto nl = t.find('\n');
        auto line = t.substr(0, nl);
        t = nl == std::string_view::npos ? std::string_view{} : t.substr(nl + 1);
        if (!line.empty() && line.back() == '\r')
        {
            line.remove_suffix(1);
        }
        if (line.empty() || line.front() != '!')
        {
            v.push_back(line);
        }
    }
    return v;
}

inline std::string_view trim(std::string_view s)
{
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
    {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
    {
        s.remove_suffix(1);
    }
    return s;
}

struct Number
{
    double value = 0.0;
    bool period = false;    // it has a '.'
    std::string_view rest;  // what follows it
};

// "-12.5", "81": independent of the locale; nothing when it does not start with a number.
inline std::optional<Number> number(std::string_view s)
{
    s = trim(s);
    Number n;
    double sign = 1.0, scale = 1.0;
    if (!s.empty() && (s.front() == '-' || s.front() == '+'))
    {
        sign = s.front() == '-' ? -1.0 : 1.0;
        s.remove_prefix(1);
    }
    int digits = 0;
    while (!s.empty())
    {
        const char c = s.front();
        if (c >= '0' && c <= '9')
        {
            n.value = n.value * 10.0 + (c - '0');
            scale *= n.period ? 10.0 : 1.0;
            if (++digits > 40)
            {
                return std::nullopt;
            }
        }
        else if (c == '.' && !n.period)
        {
            n.period = true;
        }
        else
        {
            break;
        }
        s.remove_prefix(1);
    }
    if (digits == 0)
    {
        return std::nullopt;
    }
    n.value = sign * n.value / scale;
    n.rest = s;
    return n;
}

// A whole number alone at the start of a line (.kbm and the note count).
inline std::optional<int> whole(std::string_view s)
{
    const auto n = number(s);
    if (!n || n->period || std::fabs(n->value) > 100000.0)
    {
        return std::nullopt;
    }
    return static_cast<int>(n->value);
}

inline bool fail(std::string* why, const std::string& text)
{
    if (why != nullptr)
    {
        *why = text;
    }
    return false;
}

constexpr int floorDiv(int a, int b) noexcept
{
    return a / b - (a % b != 0 && (a < 0) != (b < 0) ? 1 : 0);
}

// The pitches of a .scl as cents above 1/1 (which is not in the file); the last one is the scale's octave.
inline bool readScl(std::string_view text, std::vector<double>& cents, std::string& description, std::string* why)
{
    if (text.size() > maxText)
    {
        return fail(why, "the scale file is too large");
    }
    const auto l = lines(text);
    if (l.size() < 2)
    {
        return fail(why, "not a Scala scale: a description line and the number of notes are missing");
    }
    description = std::string(trim(l[0]));
    const auto count = whole(l[1]);
    if (!count || *count < 0)
    {
        return fail(why, "not a Scala scale: \"" + std::string(trim(l[1]).substr(0, 40)) + "\" is no number of notes");
    }
    if (*count == 0 || static_cast<std::size_t>(*count) > maxNotes)
    {
        return fail(why, "a scale needs 1 to " + std::to_string(maxNotes) + " notes");
    }
    cents.clear();
    for (std::size_t i = 2; i < l.size() && cents.size() < static_cast<std::size_t>(*count); ++i)
    {
        const auto line = trim(l[i]);
        if (line.empty())
        {
            continue;
        }
        const auto bad = [&]
        {
            return fail(why, "note " + std::to_string(cents.size() + 1) + " of the scale is no pitch: \"" +
                                 std::string(line.substr(0, 40)) + "\"");
        };
        const auto n = number(line);
        if (!n)
        {
            return bad();
        }
        double c = n->value;
        if (!n->period)
        {  // a ratio: "3/2", "2"
            double under = 1.0;
            if (!n->rest.empty() && n->rest.front() == '/')
            {
                const auto d = number(n->rest.substr(1));
                if (!d || d->period)
                {
                    return bad();
                }
                under = d->value;
            }
            if (!(n->value > 0.0) || !(under > 0.0))
            {
                return bad();
            }
            c = 1200.0 * std::log2(n->value / under);
        }
        if (std::fabs(c) > 12000.0)
        {
            return bad();
        }
        cents.push_back(c);
    }
    if (cents.size() != static_cast<std::size_t>(*count))
    {
        return fail(why,
                    "the scale has " + std::to_string(cents.size()) + " of its " + std::to_string(*count) + " notes");
    }
    if (!(cents.back() > 0.0))
    {
        return fail(why, "the scale's last note (its octave) must lie above the first");
    }
    return true;
}

struct Mapping
{
    int size = 0, first = 0, last = 127, middle = 60, reference = 69, octave = 0;
    double hz = 440.0;
    std::vector<std::optional<int>> degree;  // per key of the pattern; none = not used
};

inline bool readKbm(std::string_view text, Mapping& m, std::string* why)
{
    if (text.size() > maxText)
    {
        return fail(why, "the key mapping file is too large");
    }
    std::vector<std::string_view> l;
    for (const auto line : lines(text))
    {
        if (!trim(line).empty())
        {
            l.push_back(trim(line));
        }
    }
    if (l.size() < 7)
    {
        return fail(why, "not a Scala key mapping: it needs seven numbers and the keys");
    }
    std::array<int, 7> v{};
    for (std::size_t i = 0; i < 7; ++i)
    {
        if (i == 5)
        {
            continue;
        }
        const auto n = whole(l[i]);
        if (!n)
        {
            return fail(why, "not a Scala key mapping: \"" + std::string(l[i].substr(0, 40)) + "\" is no whole number");
        }
        v[i] = *n;
    }
    const auto hz = number(l[5]);
    const auto key = [](int k)
    {
        return k >= 0 && k <= 127;
    };
    if (!hz || !(hz->value >= 1.0) || hz->value > 20000.0 || v[0] < 0 || v[0] > 1024 || !key(v[1]) || !key(v[2]) ||
        !key(v[3]) || !key(v[4]))
    {
        return fail(why, "the key mapping has a size, key or frequency out of range");
    }
    m = {v[0], v[1], v[2], v[3], v[4], v[6], hz->value, {}};
    m.degree.assign(static_cast<std::size_t>(m.size), std::nullopt);  // entries left out: not used
    bool any = m.size == 0;
    for (std::size_t i = 0; i < m.degree.size() && i + 7 < l.size(); ++i)
    {
        const auto e = l[i + 7];
        if (e.front() == 'x' || e.front() == 'X')
        {
            continue;
        }
        const auto d = whole(e);
        if (!d)
        {
            return fail(why,
                        "the key mapping has an entry that is no degree: \"" + std::string(e.substr(0, 40)) + "\"");
        }
        m.degree[i] = *d;
        any = true;
    }
    if (!any)
    {
        return fail(why, "the key mapping uses no key");
    }
    if (m.size > 0 && !m.degree[static_cast<std::size_t>((m.reference - m.middle) -
                                                         floorDiv(m.reference - m.middle, m.size) * m.size)])
    {
        return fail(why, "the key mapping's reference key is not used by it");
    }
    return true;
}

// The pitch of any degree (cents above 1/1), octave after octave.
inline double degreeCents(const std::vector<double>& cents, int degree)
{
    const int n = static_cast<int>(cents.size()), o = floorDiv(degree, n), r = degree - o * n;
    return o * cents.back() + (r > 0 ? cents[static_cast<std::size_t>(r - 1)] : 0.0);
}

// Choice D a: which degree a key plays; `root` = the Root's key next to C4 (degree 0).
// 5 notes: the black keys from a black Root, else the keys of the major pentatonic on the Root (C: C D E G A); 7 notes:
// the white keys from a white Root, else those of the major scale on it. A key between two plays the lower one.
inline int keyDegree(int key, int root, int notes, bool inRow)
{
    constexpr std::array<int, 12> white{0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};   // C C# D D# E F F# G G# A A# B
    constexpr std::array<int, 12> black{-1, 0, 0, 1, 1, 1, 2, 2, 3, 3, 4, 4};  // C plays the A# below
    constexpr std::array<int, 12> penta{0, 0, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4};   // on the Root: C D E G A
    const auto pattern = [](const std::array<int, 12>& p, int perOctave, int k)
    {
        const int o = floorDiv(k, 12);
        return o * perOctave + p[static_cast<std::size_t>(k - o * 12)];
    };
    const int pc = root - floorDiv(root, 12) * 12;
    const bool blackRoot = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
    if (!inRow && notes == 7)
    {
        return blackRoot ? pattern(white, 7, key - root) : pattern(white, 7, key) - pattern(white, 7, root);
    }
    if (!inRow && notes == 5)
    {
        return blackRoot ? pattern(black, 5, key) - pattern(black, 5, root) : pattern(penta, 5, key - root);
    }
    return key - root;
}
}  // namespace scaledetail

// The tables of a scale; nothing (and why) for an unreadable one.
inline std::optional<RootTables> scaleTables(const Scale& s, std::string* why = nullptr)
{
    using namespace scaledetail;
    std::vector<double> cents;
    std::string description;
    if (!readScl(s.scl, cents, description, why))
    {
        return std::nullopt;
    }
    RootTables t;
    constexpr double limit = 96.0;  // eight octaves around C4
    if (!s.kbm.empty())
    {  // the mapping sets every key and the pitch: Root has no effect
        Mapping m;
        if (!readKbm(s.kbm, m, why))
        {
            return std::nullopt;
        }
        const auto at = [&](int key)
        {
            int k = key - m.middle;
            if (m.size == 0)
            {
                return degreeCents(cents, k);
            }
            while (!m.degree[static_cast<std::size_t>(k - floorDiv(k, m.size) * m.size)])
            {
                --k;  // a key not used plays the next lower one
            }
            const int o = floorDiv(k, m.size);
            const int octave = m.octave != 0 ? m.octave : static_cast<int>(cents.size());
            return o * degreeCents(cents, octave) +
                   degreeCents(cents, *m.degree[static_cast<std::size_t>(k - o * m.size)]);
        };
        const double base = 12.0 * std::log2(m.hz / 440.0) + 9.0 - at(m.reference) / 100.0;
        for (int key = 0; key < 128; ++key)
        {
            const double p = key < m.first || key > m.last ? key - 60.0 : base + at(key) / 100.0;
            t[0][static_cast<std::size_t>(key)] = std::clamp(p, -limit, limit);
        }
        t.fill(KeyTable(t[0]));
        return t;
    }
    for (int root = 0; root < 12; ++root)
    {
        for (int key = 0; key < 128; ++key)
        {
            const int d = keyDegree(key, 60 + root, static_cast<int>(cents.size()), s.inRow);
            t[static_cast<std::size_t>(root)][static_cast<std::size_t>(key)] =
                std::clamp(root + degreeCents(cents, d) / 100.0, -limit, limit);
        }
    }
    return t;
}

// The name in a .scl: its description line (as UTF-8; the files are ASCII or ISO 8859-1).
inline std::string sclToUtf8(std::string_view s)
{
    std::size_t i = 0;
    bool ok = true;
    while (i < s.size() && ok)
    {
        const auto c = static_cast<unsigned char>(s[i]);
        const std::size_t more = c < 0x80                ? 0
                                 : c >= 0xC2 && c < 0xE0 ? 1
                                 : c >= 0xE0 && c < 0xF0 ? 2
                                 : c >= 0xF0 && c < 0xF5 ? 3
                                                         : 9;
        ok = more != 9 && i + more < s.size();
        for (std::size_t k = 1; ok && k <= more; ++k)
        {
            ok = (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80;
        }
        i += more + 1;
    }
    std::string out;
    for (const char ch : s)
    {
        const auto c = static_cast<unsigned char>(ch);
        if (c == 0 || c == '\r')
        {
            continue;
        }
        if (ok || c < 0x80)
        {
            out += ch;
        }
        else
        {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

inline std::string sclDescription(std::string_view scl)
{
    const auto l = scaledetail::lines(scl);
    return l.empty() ? std::string() : std::string(scaledetail::trim(l[0]));
}

// The scale as text, for the saved state, the patch file's [scale] (S7.1), undo and 9P /scale: "name = ", "keys = by
// scale | in a row", then every line of the files after "scl = " / "kbm = ". "" = no scale.
inline std::string scaleText(const Scale& s)
{
    if (s.empty())
    {
        return {};
    }
    std::string out = "name = " + s.name + "\nkeys = " + (s.inRow ? "in a row" : "by scale") + "\n";
    const auto put = [&out](const char* key, std::string_view t)
    {
        while (!t.empty())
        {
            const auto nl = t.find('\n');
            out += key;
            out += std::string(t.substr(0, nl)) + "\n";
            t = nl == std::string_view::npos ? std::string_view{} : t.substr(nl + 1);
        }
    };
    put("scl = ", s.scl);
    put("kbm = ", s.kbm);
    return out;
}

// Reads scaleText(); the scale must be readable. An empty text is the empty scale.
inline std::optional<Scale> parseScaleText(std::string_view text, std::string* why = nullptr)
{
    Scale s;
    bool any = false;
    while (!text.empty())
    {
        const auto nl = text.find('\n');
        auto line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        if (!line.empty() && line.back() == '\r')
        {
            line.remove_suffix(1);
        }
        if (scaledetail::trim(line).empty())
        {
            continue;
        }
        any = true;
        const auto eq = line.find('=');
        const auto key = scaledetail::trim(line.substr(0, eq));
        auto value = eq == std::string_view::npos ? std::string_view{} : line.substr(eq + 1);
        if (!value.empty() && value.front() == ' ')
        {
            value.remove_prefix(1);
        }
        if (key == "scl")
        {
            s.scl += std::string(value) + "\n";
        }
        else if (key == "kbm")
        {
            s.kbm += std::string(value) + "\n";
        }
        else if (key == "name")
        {
            s.name = std::string(scaledetail::trim(value));
        }
        else if (key == "keys")
        {
            s.inRow = scaledetail::trim(value) == "in a row";
        }
        else
        {
            scaledetail::fail(why, "unknown line: \"" + std::string(line.substr(0, 40)) + "\"");
            return std::nullopt;
        }
    }
    if (any && !scaleTables(s, why))
    {
        return std::nullopt;
    }
    return s;
}

// ---- The built-in scales (choices A a, B a) ----

struct BuiltInScale
{
    std::string_view name, group;
    int root;                // the Root it is chosen with (0 = C)
    std::string_view about;  // where the figures come from; in the .scl as a comment
    std::vector<std::string_view> notes;
};

inline const std::vector<BuiltInScale>& builtInScales()
{
    // Maqam, Persian and gamelan tunings differ per region, ensemble and player: each is one example.
    static const std::vector<BuiltInScale> v{
        {"Just intonation",
         "Western",
         0,
         "5-limit ratios",
         {"16/15", "9/8", "6/5", "5/4", "4/3", "45/32", "3/2", "8/5", "5/3", "9/5", "15/8", "2/1"}},
        {"Pythagorean",
         "Western",
         0,
         "pure fifths from D flat to F sharp",
         {"256/243", "9/8", "32/27", "81/64", "4/3", "729/512", "3/2", "128/81", "27/16", "16/9", "243/128", "2/1"}},
        {"Meantone",
         "Western",
         0,
         "quarter-comma meantone, E flat to G sharp; pure thirds",
         {"76.049", "193.157", "310.265", "5/4", "503.422", "579.471", "696.578", "25/16", "889.735", "1006.843",
          "1082.892", "2/1"}},
        {"Werckmeister III",
         "Western",
         0,
         "Werckmeister I (III), 1691",
         {"90.225", "192.180", "294.135", "390.225", "498.045", "588.270", "696.090", "792.180", "888.270", "996.090",
          "1092.180", "2/1"}},
        {"Vallotti",
         "Western",
         0,
         "modern form: F to B by fifths 1/6 Pythagorean comma narrow, the others pure",
         {"94.135", "196.090", "298.045", "392.180", "501.955", "592.180", "698.045", "796.090", "894.135", "1000.000",
          "1090.225", "2/1"}},
        {"Maqam Rast",
         "Maqam & Persian",
         0,
         "E and B half-flat about 351 and 1056; after Ableton's Egyptian Rast presets",
         {"128.", "204.", "291.", "351.", "498.", "590.", "702.", "825.", "906.", "996.", "1056.", "2/1"}},
        {"Maqam Bayati",
         "Maqam & Persian",
         2,
         "E half-flat 145 above D (Egypt 135-145, Marcus), lower than in Rast",
         {"90.", "145.", "294.", "400.", "498.", "600.", "702.", "792.", "853.", "996.", "1092.", "2/1"}},
        {"Maqam Hijaz",
         "Maqam & Persian",
         2,
         "augmented second about 267 (A flat 825 to B 1092 on G, Ableton)",
         {"123.", "204.", "294.", "390.", "498.", "600.", "702.", "792.", "853.", "996.", "1092.", "2/1"}},
        {"Maqam Saba",
         "Maqam & Persian",
         2,
         "as Bayati below; the fourth note low (less than a fourth), C to D flat wide",
         {"90.", "145.", "294.", "390.", "498.", "600.", "702.", "792.", "853.", "996.", "1119.", "2/1"}},
        {"Maqam Sikah",
         "Maqam & Persian",
         4,
         "the notes of Rast from its third, E half-flat",
         {"147.", "239.", "351.", "474.", "555.", "645.", "705.", "849.", "977.", "1053.", "1140.", "2/1"}},
        {"Dastgah Shur",
         "Maqam & Persian",
         2,
         "after Farhat, The Dastgah Concept in Persian Music (17 pitches)",
         {"90.", "135.", "295.", "425.", "495.", "630.", "700.", "790.", "905.", "995.", "1085.", "2/1"}},
        {"Slendro",
         "Gamelan",
         6,
         "average of the slendro gamelans of Surjodiningrat et al., in Sethares 2005, p. 72",
         {"231.", "474.", "717.", "955.", "1208."}},
        {"Pelog",
         "Gamelan",
         0,
         "average of thirty pelog gamelans of Surjodiningrat et al., in Sethares 2005, p. 72",
         {"120.", "258.", "539.", "675.", "785.", "943.", "1206."}},
        {"Indian just",
         "Other",
         0,
         "just swaras: Dha 27/16, komal Ni 16/9",
         {"16/15", "9/8", "6/5", "5/4", "4/3", "45/32", "3/2", "8/5", "27/16", "16/9", "15/8", "2/1"}},
        {"Equal 7-tone",
         "Other",
         0,
         "seven equal steps of 171.4 cents, as many West African balafons",
         {"171.429", "342.857", "514.286", "685.714", "857.143", "1028.571", "2/1"}},
        {"Quarter-tone keys",
         "Other",
         0,
         "equal temperament with E and B a quarter tone lower",
         {"100.", "200.", "300.", "350.", "500.", "600.", "700.", "800.", "900.", "1000.", "1050.", "2/1"}},
    };
    return v;
}

inline Scale makeScale(const BuiltInScale& b)
{
    Scale s;
    s.name = std::string(b.name);
    s.scl = "! " + std::string(b.about) + "\n" + s.name + "\n" + std::to_string(b.notes.size()) + "\n";
    for (const auto n : b.notes)
    {
        s.scl += std::string(n) + "\n";
    }
    return s;
}

inline const BuiltInScale* findBuiltInScale(std::string_view name)
{
    for (const auto& b : builtInScales())
    {
        if (b.name == name)
        {
            return &b;
        }
    }
    return nullptr;
}

}  // namespace lmw::dsp
