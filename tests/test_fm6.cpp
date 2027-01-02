// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.50-fm6 (unit): FM 6 — Off changes nothing (bit-identical); the 32 plans are valid (a carrier, no loop but the
// feedback, every operator reaches a carrier); one carrier is a pure sine; a chain of two equals the wave Op FM (Ratio,
// Index, Feedback); envelope per operator, Velocity, Key scale, Fixed, fm6.index; the aliases on C7; peak at most 1;
// cost.
#include "app/Fm6Presets.h"
#include "dsp/Engine.h"
#include "dsp/Fm6.h"
#include "ui/Fm6Drawing.h"
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <numbers>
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
constexpr double sr = 48000.0, c4 = 261.6255653005986;

static double amplitude(const std::vector<float>& x, double hz, std::size_t from, std::size_t len)
{
    double re = 0, im = 0, w = 0;
    for (std::size_t i = 0; i < len; ++i)
    {
        const double h =
            0.5 - 0.5 * std::cos(2 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(len - 1));
        const double a = 2 * std::numbers::pi * hz * static_cast<double>(i) / sr;
        re += x[from + i] * h * std::cos(a);
        im += x[from + i] * h * std::sin(a);
        w += h;
    }
    return 2 * std::sqrt(re * re + im * im) / w;
}

static double rms(const std::vector<float>& x, std::size_t a, std::size_t b)
{
    double s = 0;
    for (auto i = a; i < b; ++i)
    {
        s += double(x[i]) * x[i];
    }
    return std::sqrt(s / double(b - a));
}

static float peak(const std::vector<float>& x)
{
    float m = 0;
    for (const float v : x)
    {
        m = std::max(m, std::isfinite(v) ? std::fabs(v) : 1e9f);
    }
    return m;
}

// How far (dB) the strongest line that is not a multiple of f lies below the strongest that is: 16384-point FFT with a
// 4-term Blackman-Harris window (side lobes -92 dB, main lobe +-4 bins).
static double aliasDb(const std::vector<float>& x, std::size_t from, double f)
{
    constexpr std::size_t n = 16384;
    std::vector<std::complex<double>> a(n);
    for (std::size_t i = 0, j = 0; i < n; ++i)
    {  // windowed, bit-reversed
        const double t = 2 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n);
        a[j] = static_cast<double>(x[from + i]) *
               (0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t));
        std::size_t bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1)
        {
            j ^= bit;
        }
        j ^= bit;
    }
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        const auto w = std::polar(1.0, -2 * std::numbers::pi / static_cast<double>(len));
        for (std::size_t i = 0; i < n; i += len)
        {
            std::complex<double> c = 1.0;
            for (std::size_t k = 0; k < len / 2; ++k, c *= w)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * c;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
            }
        }
    }
    double tone = 0.0, alias = 0.0;
    for (std::size_t k = 8; k < n / 2; ++k)
    {
        const double hz = static_cast<double>(k) * sr / static_cast<double>(n),
                     off = std::fabs(hz - f * std::round(hz / f));
        (off < 15.0 ? tone : alias) = std::max(off < 15.0 ? tone : alias, std::abs(a[k]));
    }
    return 20.0 * std::log10(tone / std::max(alias, 1e-12));
}

static std::vector<float> play(const Fm6Params& p, int n, int held, double semis = 0.0, float vel = 1.0f,
                               float index = 0.0f)
{
    Fm6Voice v;
    v.prepare(sr);
    v.set(p);
    v.noteOn(vel);
    std::vector<float> x(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
    {
        if (i == held)
        {
            v.noteOff();
        }
        x[static_cast<std::size_t>(i)] = v.next(p, semis, index);
    }
    return x;
}

// All levels 0, instant envelopes that hold.
static Fm6Params flat(int algorithm)
{
    Fm6Params p;
    p.on = true;
    p.algorithm = algorithm - 1;
    for (auto& o : p.op)
    {
        o.level = 0.0f;
        o.attack = 0.0f;
        o.decay = 0.0f;
        o.release = 0.0f;
    }
    return p;
}

// A module preset (Phase 111) as the engine's settings; every id must be known, every value in its range.
static Fm6Params ofPreset(const lmw::fm6presets::Preset& preset)
{
    Fm6Params p;
    p.on = true;
    std::set<std::string> seen;
    for (const auto& [id, text] : preset.values)
    {
        CHECK(seen.insert(id).second && id.rfind("fm6.", 0) == 0);
        std::string key = id.substr(4);
        const double x = text == "On" ? 1.0 : std::atof(text.c_str());
        const auto v = static_cast<float>(x);
        const auto in = [&](double lo, double hi)
        {
            CHECK(x >= lo && x <= hi);
            return v;
        };
        if (key == "algorithm")
        {
            p.algorithm = static_cast<int>(in(1, 32)) - 1;
        }
        else if (key == "feedback")
        {
            p.feedback = in(0, 1);
        }
        else if (key == "attackcurve")
        {
            p.attackCurve = in(-1, 1);
        }
        else if (key == "decaycurve")
        {
            p.decayCurve = in(-1, 1);
        }
        else if (key == "releasecurve")
        {
            p.releaseCurve = in(-1, 1);
        }
        else
        {
            const int n = key.back() - '0';
            CHECK(n >= 1 && n <= 6);
            key.pop_back();
            auto& o = p.op[static_cast<std::size_t>(std::clamp(n, 1, 6) - 1)];
            const std::map<std::string, std::function<void()>> set{
                {"ratio",
                 [&]
                 {
                     CHECK(std::find(opFmRatios.begin(), opFmRatios.end(), v) != opFmRatios.end());
                     o.ratio = v;
                 }},
                {"fine",
                 [&]
                 {
                     o.fine = in(-0.5, 0.5);
                 }},
                {"fixed",
                 [&]
                 {
                     o.fixed = text == "On";
                 }},
                {"freq",
                 [&]
                 {
                     o.freq = in(1, 8000);
                 }},
                {"level",
                 [&]
                 {
                     o.level = in(0, 1);
                 }},
                {"attack",
                 [&]
                 {
                     o.attack = in(0, 5);
                 }},
                {"decay",
                 [&]
                 {
                     o.decay = in(0, 10);
                 }},
                {"sustain",
                 [&]
                 {
                     o.sustain = in(0, 1);
                 }},
                {"release",
                 [&]
                 {
                     o.release = in(0, 10);
                 }},
                {"velocity",
                 [&]
                 {
                     o.velocity = in(0, 1);
                 }},
                {"keyscale", [&]
                 {
                     o.keyScale = in(-1, 1);
                 }}};
            CHECK(set.count(key) == 1);
            if (set.count(key) == 1)
            {
                set.at(key)();
            }
        }
    }
    return p;
}

// The centre of a sound's harmonics of f (Hz) in the 8192 samples at `from`: how bright it is.
static double brightness(const std::vector<float>& x, std::size_t from, double f)
{
    double sum = 0, weighted = 0;
    for (int h = 1; h <= 40 && f * h < 20000; ++h)
    {
        const double a = amplitude(x, f * h, from, 8192);
        sum += a;
        weighted += a * f * h;
    }
    return weighted / std::max(sum, 1e-12);
}

int main()
{
    {  // T-S5.51-sounds: the partials of the FM 6 alone sounds, within 2 %, in the order of loudness meant; the bowl's
       // beat. (The combined ones: tests/host/HostTest.cpp.)
        const auto soundOf = [](const std::string& name, double seconds, double semis)
        {
            Fm6Params p;
            for (const auto& preset : lmw::fm6presets::presets())
            {
                if (name == preset.name)
                {
                    p = ofPreset(preset);
                }
            }
            return play(p, static_cast<int>(seconds * sr), static_cast<int>(seconds * sr), semis);
        };
        // The strongest frequency within 4 % of f x ratio, as a ratio, and its level.
        const auto partial = [](const std::vector<float>& x, std::size_t from, double f, double ratio)
        {
            std::pair<double, double> best{0, 0};
            for (double r = ratio * 0.96; r <= ratio * 1.04; r += ratio * 0.001)
            {
                const double a = amplitude(x, f * r, from, 8192);
                best = a > best.second ? std::pair{r, a} : best;
            }
            return best;
        };
        const std::vector<std::pair<std::string, std::vector<double>>> want{{"Celesta", {1.0, 2.8, 5.4}},
                                                                            {"Singing bowl", {1.0, 2.7, 5.2}},
                                                                            {"Balafon", {1.0, 3.2}},
                                                                            {"Timpani", {1.0, 1.5, 2.0, 2.44}}};
        for (const auto& [name, ratios] : want)
        {
            const auto x = soundOf(name, 1.0, 0);
            double before = 1e9;
            for (const double r : ratios)
            {
                const auto [at, level] = partial(x, 480, c4, r);
                std::printf("%s: partial %.3f (%.2f) %.4f\n", name.c_str(), at, r, level);
                CHECK(std::fabs(at / r - 1.0) < 0.02 && level > 0.001 && level < before);
                before = level;
            }
        }
        const auto bowl = soundOf("Singing bowl", 4.0, 0);
        double low = 1e9, high = 0;
        for (double t = 0.2; t < 2.0; t += 0.05)
        {
            const double a = amplitude(bowl, c4 * 1.002, static_cast<std::size_t>(t * sr), 4096);
            low = std::min(low, a);
            high = std::max(high, a);
        }
        std::printf("Singing bowl: the first partial beats between %.3f and %.3f\n", low, high);
        CHECK(low < 0.7 * high && low > 0.05 * high);
    }
    {  // Phase 111: the module presets — heard, never above 1, gone after the release; the struck and plucked ones fade
       // while held, the others hold; a hard note at least as bright as a soft one.
        const std::set<std::string> held{
            "Init",     "Brass",     "Bass",     "Organ",     "Glass pad",  "Harmonium", "Ney",      "Cor anglais",
            "Flute",    "Piccolo",   "Recorder", "Pan flute", "Shakuhachi", "Bansuri",   "Clarinet", "Bass clarinet",
            "Alto sax", "Tenor sax", "Oboe",     "Bassoon",   "Duduk"};  // + the woodwinds (S5.56)
        CHECK(lmw::fm6presets::presets().size() == 33);  // + Classical guitar (S5.57), + 13 woodwinds (S5.56)
        for (const auto& preset : lmw::fm6presets::presets())
        {
            const std::string name = preset.name;
            const auto p = ofPreset(preset);
            const double semis = name == "Bass" ? -24.0 : name == "Log drum" ? -12.0 : 0.0;
            const double f = c4 * std::exp2(semis / 12.0) * (name == "Bass" ? 0.5 : 1.0);
            const int second = static_cast<int>(sr);
            const auto x = play(p, 11 * second, 7 * second, semis);
            const auto soft = play(p, second, second, semis, 0.3f);
            const auto at = [&](double t)
            {
                return static_cast<std::size_t>(t * sr);
            };
            const double early =
                std::max(rms(x, 0, at(0.05)), std::max(rms(x, at(0.1), at(0.3)), rms(x, at(2), at(3))));
            const double late = rms(x, at(6), at(7)), tail = rms(x, at(10.5), at(11));
            const double hard = brightness(x, 0, f), low = brightness(soft, 0, f);
            std::printf("%-14s rms 0-50 ms %.3f, 0.1-0.3 s %.3f, 1 s %.3f, 3 s %.3f, 6 s %.4f, tail %.6f; peak %.2f; "
                        "brightness %4.0f Hz (soft %4.0f), at 1 s %4.0f; +24: peak %.2f\n",
                        preset.name, rms(x, 0, at(0.05)), rms(x, at(0.1), at(0.3)), rms(x, at(1), at(1.2)),
                        rms(x, at(3), at(3.2)), late, tail, peak(x), hard, low, brightness(x, at(1), f),
                        peak(play(p, second, second, semis + 24)));
            CHECK(early > 0.05 && peak(x) <= 1.0f);
            float longest = 0;  // (the release of the last operator to fade)
            for (const auto& o : p.op)
            {
                longest = std::max(longest, o.level > 0 ? o.release : 0.0f);
            }
            CHECK(longest < 3.4f ? tail < 1e-4 : tail < 0.3 * early);  // Singing bowl, Santur ring on
            CHECK(held.count(name) == 1 ? late > 0.1 * early : late < (name == "Singing bowl" ? 0.5 : 0.2) * early);
            CHECK(low <= hard * 1.001);
            // in tune: the fundamental is there, and a minor third beside it is not
            const std::size_t from = name == "Glass pad" ? at(2) : at(0.02), len = name == "Log drum" ? 8192 : 16384;
            CHECK(amplitude(x, f, from, len) > 3 * amplitude(x, f * std::exp2(3.0 / 12.0), from, len));
        }
    }
    {  // Phase 110: the drawing of each algorithm — carriers at the bottom, a modulator above what it feeds, no two
       // boxes on one spot, inside 6 columns and 4 rows; the role texts.
        namespace ui = lmw::ui::fm6;
        for (int a = 0; a < lmw::dsp::fm6Algorithms; ++a)
        {
            const auto& plan = lmw::dsp::fm6PlanOf(a);
            const auto d = ui::draw(plan);
            CHECK(d.rows <= 4 && d.columns <= 6.0f);
            for (std::size_t i = 0; i < d.place.size(); ++i)
            {
                CHECK((d.place[i].row == 0) == lmw::dsp::fm6Carrier(plan, static_cast<int>(i)));
                CHECK(d.place[i].column >= 0.5f && d.place[i].column <= d.columns - 0.5f);
                for (std::size_t k = 0; k < d.place.size(); ++k)
                {
                    CHECK(((plan.feeds[i] >> k) & 1u) == 0 || d.place[i].row > d.place[k].row);
                    CHECK(i == k || d.place[i].row != d.place[k].row ||
                          std::abs(d.place[i].column - d.place[k].column) >= 0.99f);
                }
            }
        }
        CHECK(ui::role(lmw::dsp::fm6PlanOf(0), 0) == "carrier");
        CHECK(ui::role(lmw::dsp::fm6PlanOf(0), 5) == "modulates 5, feedback");
        CHECK(ui::role(lmw::dsp::fm6PlanOf(21), 5) == "modulates 3, 4, 5, feedback");
        CHECK(ui::role(lmw::dsp::fm6PlanOf(3), 5) == "modulates 5, feedback from 4");
    }
    {  // The plans: modulators only feed lower operators (so no loop but the feedback), a carrier, all reach one.
        int carriers = 0;
        for (const auto& plan : fm6Plans)
        {
            int n = 0;
            for (int k = 0; k < fm6Ops; ++k)
            {
                n += fm6Carrier(plan, k) ? 1 : 0;
                CHECK((plan.feeds[static_cast<std::size_t>(k)] >> k) == 0);
            }
            CHECK(n >= 1 && plan.fbTo >= 1 && plan.fbTo <= 6 && plan.fbFrom >= 1 && plan.fbFrom <= plan.fbTo);
            carriers += n;
        }
        const auto count = [](int a)
        {
            int n = 0;
            for (int k = 0; k < fm6Ops; ++k)
            {
                n += fm6Carrier(fm6PlanOf(a - 1), k) ? 1 : 0;
            }
            return n;
        };
        CHECK(count(1) == 2 && count(5) == 3 && count(16) == 1 && count(18) == 1 && count(22) == 4 && count(31) == 5 &&
              count(32) == 6);
        std::printf("plans: %d carriers in 32\n", carriers);
    }
    {  // Init: operator 1 alone, a pure sine.
        auto p = flat(1);
        p.op[0].level = 1.0f;
        const auto x = play(p, 48000, 48000);
        std::printf("sine: %.4f, 2nd %.6f, 3rd %.6f\n", amplitude(x, c4, 9600, 38400),
                    amplitude(x, 2 * c4, 9600, 38400), amplitude(x, 3 * c4, 9600, 38400));
        CHECK(std::fabs(amplitude(x, c4, 9600, 38400) - 1.0) < 0.002 && amplitude(x, 2 * c4, 9600, 38400) < 1e-4 &&
              amplitude(x, 3 * c4, 9600, 38400) < 1e-4);
    }
    for (const auto& [ratioIndex, index, feedback, semis] :
         {std::tuple{3, 3.0f, 0.0f, 0.0}, {1, 5.0f, 0.6f, 7.0}, {5, 10.0f, 0.3f, -12.0}})
    {
        // A chain of two (plan 2: feedback on operator 2) is the wave Op FM (on high keys FM 6 limits the index more).
        auto p = flat(2);
        p.op[0].level = 1.0f;
        p.op[1].level = index / 10.0f;
        p.feedback = feedback;
        p.op[1].ratio = opFmRatios[static_cast<std::size_t>(ratioIndex)];
        const auto x = play(p, 9600, 9600, semis);
        Oscillator o;
        o.setSampleRate(sr);
        o.setFrequency(c4 * std::exp2(semis / 12.0));
        o.setWaveform(Waveform::OpFm);
        const OpFm op{p.op[1].ratio, 0.0f, index, feedback};
        double worst = 0.0;
        for (const float v : x)
        {
            worst = std::max(worst, std::fabs(static_cast<double>(v) - o.next(0.0, nullptr, &op)));
        }
        std::printf("as Op FM (ratio %.1f index %.0f): worst difference %.6f\n", static_cast<double>(op.ratio),
                    static_cast<double>(index), worst);
        CHECK(worst < 2e-3);
    }
    {  // An envelope per operator: the modulator decays, the sound darkens; a delay keeps carrier 3 silent at first.
        auto p = flat(5);
        p.op[0].level = 1.0f;
        p.op[1].level = 0.3f;
        p.op[1].decay = 0.2f;
        p.op[1].sustain = 0.0f;
        const auto x = play(p, 48000, 48000);
        const double early = amplitude(x, 3 * c4, 0, 4800), late = amplitude(x, 3 * c4, 24000, 24000);
        CHECK(early > 0.05 && late < 1e-3);
        auto q = flat(5);
        q.op[2].level = 1.0f;
        q.op[2].delay = 0.1f;
        const auto y = play(q, 9600, 9600);
        CHECK(rms(y, 0, 4700) == 0.0 && rms(y, 5000, 9600) > 0.5);
        auto r = flat(5);
        r.op[0].level = 1.0f;
        r.op[0].release = 0.1f;
        const auto z = play(r, 14400, 4800);
        CHECK(rms(z, 4800, 7000) > 0.1 && rms(z, 9800, 14400) == 0.0);
    }
    {  // Velocity: on a carrier softer, on a modulator darker; 0 % ignores it.
        auto p = flat(5);
        p.op[0].level = 1.0f;
        p.op[0].velocity = 0.5f;
        CHECK(std::fabs(rms(play(p, 9600, 9600, 0.0, 0.2f), 0, 9600) / rms(play(p, 9600, 9600, 0.0, 1.0f), 0, 9600) -
                        0.6) < 0.01);
        auto q = flat(5);
        q.op[0].level = 1.0f;
        q.op[1].level = 0.2f;
        q.op[1].velocity = 1.0f;
        CHECK(amplitude(play(q, 9600, 9600, 0.0, 0.1f), 3 * c4, 0, 9600) <
              0.3 * amplitude(play(q, 9600, 9600, 0.0, 1.0f), 3 * c4, 0, 9600));
        q.op[1].velocity = 0.0f;
        CHECK(play(q, 4800, 4800, 0.0, 0.1f) == play(q, 4800, 4800, 0.0, 1.0f));
    }
    {  // Key scale -100 %: half the level an octave up, unchanged at C4.
        auto p = flat(5);
        p.op[0].level = 0.8f;
        p.op[0].keyScale = -1.0f;
        CHECK(std::fabs(rms(play(p, 9600, 9600, 12.0), 0, 9600) / rms(play(p, 9600, 9600, 0.0), 0, 9600) - 0.5) < 0.01);
    }
    {  // Fixed: 1 kHz at every key; Ratio 2 + Fine 0.5 = 2.5 x the key.
        auto p = flat(32);
        p.op[0].level = 1.0f;
        p.op[0].fixed = true;
        p.op[0].freq = 1000.0f;
        CHECK(amplitude(play(p, 19200, 19200, -7.0), 1000.0, 0, 19200) > 0.99 &&
              amplitude(play(p, 19200, 19200, 24.0), 1000.0, 0, 19200) > 0.99);
        p.op[0].fixed = false;
        p.op[0].ratio = 2.0f;
        p.op[0].fine = 0.5f;
        CHECK(amplitude(play(p, 19200, 19200), 2.5 * c4, 0, 19200) > 0.99);
    }
    {  // fm6.index: -1 takes the modulation away (the plain carrier), +1 doubles it, NaN is ignored.
        auto p = flat(5);
        p.op[0].level = 1.0f;
        p.op[1].level = 0.2f;
        auto doubled = p;
        doubled.op[1].level = 0.4f;
        auto none = p;
        none.op[1].level = 0.0f;
        CHECK(play(p, 4800, 4800, 0.0, 1.0f, -1.0f) == play(none, 4800, 4800));
        CHECK(play(p, 4800, 4800, 0.0, 1.0f, 1.0f) == play(doubled, 4800, 4800));
        CHECK(play(p, 4800, 4800, 0.0, 1.0f, std::nanf("")) == play(p, 4800, 4800));
    }
    {  // Peak at most 1 and finite, on every plan, all levels 100 %, full feedback, low and high keys.
        float top = 0.0f;
        for (int a = 1; a <= fm6Algorithms; ++a)
        {
            for (const double s : {-24.0, 0.0, 36.0})
            {
                auto p = flat(a);
                p.feedback = 1.0f;
                for (auto& o : p.op)
                {
                    o.level = 1.0f;
                }
                top = std::max(top, peak(play(p, 4800, 4800, s)));
            }
        }
        std::printf("peak over all plans %.5f\n", static_cast<double>(top));
        CHECK(top <= 1.0001f);
    }
    {  // Aliases on C7 (2093 Hz, choice K: at most -60 dB): every plan, all operators at 100 %, whole ratios, so each
       // true
        // partial is a multiple of C7 and what lies between them is folded back. Also C6 and a high modulator ratio.
        double worst = 1e9;
        for (int a = 1; a <= fm6Algorithms; ++a)
        {
            for (const auto& [semis, ratio] : {std::pair{36.0, 1.0f}, {36.0, 3.0f}, {24.0, 2.0f}})
            {
                auto p = flat(a);
                for (int k = 0; k < fm6Ops; ++k)
                {
                    p.op[static_cast<std::size_t>(k)].level = 1.0f;
                    if (!fm6Carrier(fm6PlanOf(a - 1), k))
                    {
                        p.op[static_cast<std::size_t>(k)].ratio = ratio;
                    }
                }
                const auto db = aliasDb(play(p, 4800 + 16384, 100000, semis), 4800, c4 * std::exp2(semis / 12.0));
                if (db < worst)
                {
                    worst = db;
                    std::printf("aliases: plan %d, %+.0f semitones, ratio %.0f: %.1f dB below the strongest partial\n",
                                a, semis, static_cast<double>(ratio), db);
                }
            }
        }
        CHECK(worst >= 60.0);
    }
    {  // The limit leaves low and middle keys alone: C4, ratio 1, index 10 as set.
        auto p = flat(5);
        p.op[0].level = 1.0f;
        p.op[1].level = 1.0f;
        Fm6Voice v;
        v.prepare(sr);
        v.set(p);
        v.noteOn();
        v.next(p, 0.0);
        CHECK(v.amplitude(1) == 1.0f);
        Fm6Voice w;
        w.prepare(sr);
        w.set(p);
        w.noteOn();
        w.next(p, 36.0);
        std::printf("C7: index 10 lowered to %.1f\n", 10.0 * static_cast<double>(w.amplitude(1)));
        CHECK(w.amplitude(1) > 0.4f);
    }
    {  // Off, or On without being heard: the engine's output is bit-identical; On and heard: not silent.
        const auto run = [](const std::function<void(ModParams&)>& f)
        {
            Engine e;
            e.prepare(sr);
            ModParams m;
            m.mixVco = {0.5f, 0.0f, 0.0f};
            f(m);
            e.setModParams(m);
            e.noteOn(60, 0.8f);
            std::vector<float> l(9600), r(9600);
            for (std::size_t i = 0; i < l.size(); i += 480)
            {
                if (i == 4800)
                {
                    e.noteOff(60);
                }
                e.render(l.data() + i, r.data() + i, 480);
            }
            return l;
        };
        const auto plain = run(
            [](ModParams&)
            {
            });
        CHECK(run(
                  [](ModParams& m)
                  {
                      m.fm6 = flat(5);
                      m.fm6.on = false;
                      m.mix2Level[3] = 1.0f;
                  }) == plain);
        CHECK(run(
                  [](ModParams& m)
                  {
                      m.fm6.on = true;
                  }) == plain);  // MIX 2 Level 4 at 0
        CHECK(run(
                  [](ModParams& m)
                  {
                      m.fm6.on = true;
                      m.mix2Level[3] = 1.0f;
                  }) != plain);
        const auto alone = run(
            [](ModParams& m)
            {
                m.fm6.on = true;
                m.mix2Level = {0.0f, 0.0f, 0.0f, 1.0f};
            });
        CHECK(rms(alone, 1000, 4800) > 0.05);
    }
    {  // Cost: 32 voices with six operators, 1 s of audio: at most 75 % of the plain 32 voices in the same run.
        const auto timeFor = [](bool use, bool allWired = false)
        {
            Engine e;
            e.prepare(sr);
            ModParams m;
            m.mix2Level[3] = use ? 1.0f : 0.0f;
            m.fm6 = flat(1);
            m.fm6.on = true;
            m.fm6.feedback = 0.5f;
            if (allWired)
            {  // S5.52: Custom with all 15 connections, every operator heard
                m.fm6.algorithm = fm6Custom;
                m.fm6.custom = fm6CustomPlan({1, 3, 7, 15, 31, 63}, 6, 6);
            }
            for (auto& o : m.fm6.op)
            {
                o.level = 0.5f;
                o.velocity = 0.5f;
                o.keyScale = -0.3f;
            }
            e.setModParams(m);
            e.setVoiceCount(32);
            for (int k = 0; k < 32; ++k)
            {
                e.noteOn(36 + k, 0.8f);
            }
            std::vector<float> l(512), r(512);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < 94; ++b)
            {
                e.render(l.data(), r.data(), 512);
            }
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        };
        double without = 1e9, with = 1e9, wired = 1e9;
        for (int k = 0; k < 5; ++k)
        {
            without = std::min(without, timeFor(false));
            with = std::min(with, timeFor(true));
            wired = std::min(wired, timeFor(true, true));
        }
        std::printf("32 voices, 1 s: %.1f ms, with FM 6 %.1f ms (+%.0f %%); limit 75 %%\n", without * 1000, with * 1000,
                    100 * (with - without) / without);
        std::printf("Custom, everything connected and heard: +%.0f %%\n", 100 * (wired - without) / without);
        if (std::getenv("LMW_SKIP_SPEED") != nullptr)
        {
            std::printf("speed check skipped (LMW_SKIP_SPEED: container build)\n");
        }
        else
        {
            CHECK(with - without < 0.75 * without);
            CHECK(wired - without < 0.75 * without);
        }
    }
    if (failures == 0)
    {
        std::printf("T-S5.50-fm6: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
