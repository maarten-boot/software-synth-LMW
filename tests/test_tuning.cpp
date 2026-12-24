// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.55-scale (unit): Scala files (.scl, .kbm: comments, ratios, cents, bad ones refused), the pitch of every key per
// Root and mapping, the built-in scales, the text form; in the engine: equal temperament bit-identical, notes at the
// scale's pitch, held notes keep theirs, glide between tuned notes, the RESONATOR follows.
#include "dsp/Engine.h"
#include "dsp/Scale.h"
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

using namespace lmw::dsp;
static int failures = 0;
#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static bool near(double a, double b, double eps = 1e-6)
{
    return std::fabs(a - b) < eps;
}

static std::vector<double> cents(const std::string& scl)
{
    std::vector<double> c;
    std::string d, why;
    return scaledetail::readScl(scl, c, d, &why) ? c : std::vector<double>{};
}

static std::string whyNot(const Scale& s)
{
    std::string why;
    return scaleTables(s, &why) ? std::string() : why;
}

static Scale builtIn(const char* name)
{
    const auto* b = findBuiltInScale(name);
    return b != nullptr ? makeScale(*b) : Scale{};
}

static double at(const KeyTable& t, int key)
{
    return t[static_cast<std::size_t>(key)];
}

static std::vector<float> render(const KeyTable* t, int first, int second, float glide, double* pitch = nullptr)
{
    Engine e;
    e.prepare(48000.0);
    e.setGain(1.0f);
    VoiceParams v;
    v.release = 0.5f;
    e.setParams(v);
    ModParams m;
    m.glide = glide;
    e.setModParams(m);
    e.setVoiceCount(4);
    if (t != nullptr)
    {
        e.setKeyTable(*t);
    }
    std::vector<float> l(14400);
    e.noteOn(first, 0.8f);
    e.render(l.data(), nullptr, 7200);
    e.noteOn(second, 0.7f);
    e.render(l.data() + 7200, nullptr, 7200);
    if (pitch != nullptr)
    {
        *pitch = 12.0 * static_cast<double>(e.newestKeyOctaves());
    }
    return l;
}

int main()
{
    {  // .scl: comments, ratios, whole numbers, cents, text behind a value, CR LF, a BOM
        const auto c = cents(
            "\xEF\xBB\xBF! a.scl\r\n!\r\nMy scale\r\n 5 \r\n! note\r\n 9/8 E\\\r\n386.3 cents\r\n408.\r\n-5.0\r\n2\r\n");
        CHECK(c.size() == 5);
        if (c.size() == 5)
        {
            CHECK(near(c[0], 203.910, 1e-3) && near(c[1], 386.3) && near(c[2], 408.0) && near(c[3], -5.0) &&
                  near(c[4], 1200.0));
        }
        CHECK(cents("\n1\n1208.\n").size() == 1);                             // an empty description line
        CHECK(near(cents("big\n1\n2147483647/2147483646\n")[0], 0.0, 1e-5));  // large ratios
        CHECK(cents("a\n2\n1/1\n10/5 rest\n").size() == 2);
        CHECK(sclDescription("! x\nMy scale \n1\n2/1\n") == "My scale");
        for (const char* bad : {"", "only a line\n", "a\nx\n2/1\n", "a\n0\n", "a\n-1\n", "a\n2\n3/2\n", "a\n1\n-3/2\n",
                                "a\n1\n3/0\n", "a\n1\n3/\n", "a\n1\nabc\n", "a\n1\n0.0\n", "a\n1\n1/1\n",
                                "a\n1\n99999.0\n", "a\n5000\n2/1\n", "a\n1\n3/2.5\n"})
        {
            CHECK(cents(bad).empty());
            CHECK(!whyNot({"x", bad, "", false}).empty() || std::string(bad).empty());
        }
        CHECK(sclToUtf8("Pel\xF3g") == "Pel\xC3\xB3g" && sclToUtf8("Pel\xC3\xB3g") == "Pel\xC3\xB3g");
    }
    {  // equal temperament written as a scale is the plain table, at every Root
        const Scale s{"12", "12\n12\n100.\n200.\n300.\n400.\n500.\n600.\n700.\n800.\n900.\n1000.\n1100.\n2/1\n", "",
                      false};
        const auto t = scaleTables(s);
        CHECK(t.has_value());
        for (int r = 0; t && r < 12; ++r)
        {
            for (int k = 0; k < 128; ++k)
            {
                CHECK(near(at((*t)[static_cast<std::size_t>(r)], k), k - 60.0, 1e-9));
            }
        }
    }
    {  // every built-in: readable, the Root key at its normal pitch in every octave of a pure one, rising
        std::set<std::string> names;
        for (const auto& b : builtInScales())
        {
            const auto s = makeScale(b);
            std::string why;
            const auto t = scaleTables(s, &why);
            CHECK(t.has_value());
            if (!t)
            {
                std::printf("%s: %s\n", s.name.c_str(), why.c_str());
                continue;
            }
            names.insert(s.name);
            for (int r = 0; r < 12; ++r)
            {
                const auto& k = (*t)[static_cast<std::size_t>(r)];
                CHECK(near(at(k, 60 + r), r));
                for (int n = 36; n < 96; ++n)
                {
                    CHECK(at(k, n + 1) >= at(k, n));
                    if (b.notes.back() == "2/1")
                    {
                        CHECK(near(at(k, n + 12), at(k, n) + 12.0, 1e-4));
                    }
                    if (b.notes.size() == 12)
                    {
                        CHECK(std::fabs(at(k, n) - (n - 60.0)) < 0.8);  // each key near its own note
                    }
                }
            }
            const auto back = parseScaleText(scaleText(s), &why);
            CHECK(back && *back == s);
        }
        CHECK(names.size() == 16);
    }
    {  // the figures, from the Root each is chosen with
        const auto key = [](const char* name, int k)
        {
            const auto t = scaleTables(builtIn(name));
            return t ? 100.0 * at((*t)[static_cast<std::size_t>(findBuiltInScale(name)->root)], k) : -1.0;
        };
        CHECK(near(key("Just intonation", 64), 386.314, 1e-3) && near(key("Just intonation", 67), 701.955, 1e-3));
        CHECK(near(key("Meantone", 68), 772.627, 1e-3));
        CHECK(near(key("Maqam Rast", 64), 351.0) && near(key("Maqam Rast", 71), 1056.0));
        CHECK(near(key("Maqam Bayati", 62), 200.0) && near(key("Maqam Bayati", 64), 345.0));  // lower than Rast's
        CHECK(near(key("Maqam Hijaz", 66) - key("Maqam Hijaz", 63), 267.0));
        CHECK(near(key("Dastgah Shur", 64), 335.0));
        // Sikah is Rast from its third: the same steps between the keys.
        for (int k = 64; k < 88; ++k)
        {
            CHECK(near(key("Maqam Sikah", k) - key("Maqam Sikah", 64), key("Maqam Rast", k) - key("Maqam Rast", 64),
                       1e-6));
        }
        // slendro on the black keys from F sharp, a stretched octave; a white key plays the black one below
        CHECK(near(key("Slendro", 66), 600.0) && near(key("Slendro", 68), 831.0) && near(key("Slendro", 70), 1074.0) &&
              near(key("Slendro", 73), 1317.0) && near(key("Slendro", 75), 1555.0) && near(key("Slendro", 78), 1808.0));
        CHECK(near(key("Slendro", 67), 600.0) && near(key("Slendro", 72), 1074.0) &&
              near(key("Slendro", 65), 600.0 - 253.0));
        // pelog on the white keys
        const double pelog[]{0.0, 120.0, 258.0, 539.0, 675.0, 785.0, 943.0, 1206.0};
        const int white[]{60, 62, 64, 65, 67, 69, 71, 72};
        for (int i = 0; i < 8; ++i)
        {
            CHECK(near(key("Pelog", white[i]), pelog[i]));
        }
        CHECK(near(key("Pelog", 61), 0.0) && near(key("Pelog", 70), 785.0));
    }
    {  // choice D a at other Roots; in a row
        const auto t = *scaleTables(builtIn("Pelog"));
        CHECK(near(at(t[2], 62), 2.0) && near(at(t[2], 64), 3.2) && near(at(t[2], 65), 4.58));  // D: white keys on
        CHECK(near(at(t[1], 61), 1.0) && near(at(t[1], 63), 2.2) &&
              near(at(t[1], 65), 3.58));  // C sharp: its major keys
        const auto s = *scaleTables(builtIn("Slendro"));
        CHECK(near(at(s[0], 60), 0.0) && near(at(s[0], 62), 2.31) && near(at(s[0], 64), 4.74) &&
              near(at(s[0], 67), 7.17) && near(at(s[0], 69), 9.55) && near(at(s[0], 72), 12.08));
        auto row = builtIn("Slendro");
        row.inRow = true;
        const auto r = *scaleTables(row);
        CHECK(near(at(r[0], 61), 2.31) && near(at(r[0], 65), 12.08) && near(at(r[0], 59), 9.55 - 12.08));
        CHECK(parseScaleText(scaleText(row)) == row);
        // 19 notes: key after key
        std::string scl = "19 equal\n19\n";
        for (int i = 1; i <= 19; ++i)
        {
            scl += std::to_string(i * 1200.0 / 19.0) + "\n";
        }
        const auto n = scaleTables({"19", scl, "", false});
        CHECK(n && near(at((*n)[0], 79), 12.0, 1e-4) && near(at((*n)[0], 61), 12.0 / 19.0, 1e-4));
    }
    {  // .kbm
        const auto twelve = builtIn("Just intonation");
        auto s = twelve;
        s.kbm = "! map\n12\n0\n127\n60\n69\n440.0\n12\n0\n1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n";
        auto t = scaleTables(s);
        CHECK(t && near(at((*t)[0], 69), 9.0) && near(at((*t)[5], 60), 9.0 - 8.84359, 1e-4));  // A4 440; any Root
        s.kbm = "7\n60\n72\n60\n60\n261.6255653\n12\n0\n2\n4\nx\n7\n9\n11\n";
        t = scaleTables(s);
        CHECK(t && near(at((*t)[0], 60), 0.0) && near(at((*t)[0], 63), 3.86314, 1e-4) && near(at((*t)[0], 67), 12.0) &&
              near(at((*t)[0], 59), -1.0) && near(at((*t)[0], 73), 13.0));
        s.kbm = "0\n0\n127\n60\n60\n261.6255653\n12\n";  // size 0: in a row
        t = scaleTables(s);
        CHECK(t && near(at((*t)[0], 72), 12.0) && near(at((*t)[0], 67), 7.01955, 1e-4));
        for (const char* bad : {"12\n0\n", "a\n0\n127\n60\n69\n440.0\n12\n", "2\n0\n127\n60\n60\n440.0\n12\nx\nx\n",
                                "2\n0\n127\n60\n61\n440.0\n12\n0\nx\n", "2\n0\n127\n60\n60\n440.0\n12\n0\nq\n",
                                "2\n0\n200\n60\n60\n440.0\n12\n0\n1\n", "2\n0\n127\n60\n60\n0.0\n12\n0\n1\n"})
        {
            s.kbm = bad;
            CHECK(!whyNot(s).empty());
        }
        CHECK(parseScaleText("") == Scale{} && !parseScaleText("name = x\n") && !parseScaleText("hello\n"));
    }
    CHECK(a4Offset(440.0) == 0.0 && near(a4Offset(415.0), -1.01265, 1e-4) && near(a4Offset(880.0), 12.0));
    {  // the engine
        const auto plain = render(nullptr, 60, 64, 0.0f);
        const auto equal = equalKeys();
        CHECK(plain == render(&equal, 60, 64, 0.0f));  // bit-identical
        const auto rast = (*scaleTables(builtIn("Maqam Rast")))[0];
        double p = 0.0;
        CHECK(plain != render(&rast, 60, 64, 0.0f, &p) && near(p, 3.51, 1e-5));
        render(&rast, 60, 64, 0.3f, &p);  // 0.15 s of a 0.3 s glide: half way
        CHECK(near(p, 1.755, 0.01));
        Engine e;
        e.prepare(48000.0);
        e.setVoiceCount(4);
        std::vector<float> l(480);
        e.noteOn(64, 0.8f);
        e.render(l.data(), nullptr, 480);
        e.setKeyTable(rast);
        e.render(l.data(), nullptr, 480);
        CHECK(near(12.0 * static_cast<double>(e.newestKeyOctaves()), 4.0, 1e-5));  // held: as it was
        e.noteOn(64, 0.8f);
        e.render(l.data(), nullptr, 480);
        CHECK(near(12.0 * static_cast<double>(e.newestKeyOctaves()), 3.51, 1e-5));
    }
    if (failures == 0)
    {
        std::printf("T-S5.55-scale: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
