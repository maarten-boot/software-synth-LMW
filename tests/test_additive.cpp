// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.44-additive (unit): ADDITIVE — On off: nothing computed and the default sound bit-identical; partial levels per
// Set (DFT); a Delay per sine starts that sine at its sample; LFO depth and delay per sine; the shared curves;
// additive.pitch / fm / gate; a sine at Level 0 or above 0.45 x the sample rate is left out; the cost of 32 voices.
// T-S5.44-macros (unit, Phase 78): Spread, Chiff, Key tilt, Velocity, Vary, Vibrato; all at 0 change nothing.
// T-S5.44-breath (unit, Phase 79): Breath band follows the pitch, its own envelope; Fill harmonics above sine 9 at
// 9/n on sine 9's envelope (Bell none); additive.bright and additive.mix; all at 0 / unpatched change nothing.
// T-S5.44-custom (unit, Phase 83): Custom ratios — Off (any ratios) and On with 1..9 bit-identical to Harmonic; a sine
// at its own ratio (2.76); a ratio change on a held note; out of range clamped, at / above 0.45 x the sample rate left
// out; Fill adds nothing with Custom.
#include <cstdlib>
#include "dsp/Additive.h"
#include "dsp/Engine.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <numbers>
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
constexpr double sr = 48000.0;
constexpr double c4 = 261.6255653005986;

static double amplitude(const std::vector<float>& x, double hz, std::size_t from = 0, std::size_t len = 9600)
{
    double re = 0, im = 0, w = 0;
    for (std::size_t i = 0; i < len; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos(2 * std::numbers::pi * i / (len - 1));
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

static float& cell(AdditiveParams& p, AddRow r, int k)
{
    return p.table[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)];
}

// One AdditiveVoice: a note at `semis` from C4, held `held` samples of `n`.
static std::vector<float> play(const AdditiveParams& p, int n, int held, double semis = 0.0, float vel = 1.0f)
{
    AdditiveVoice v;
    v.prepare(sr);
    v.set(p);
    v.noteOn(vel);
    v.set(p);  // set first: the Delay is taken at the note-on; again for the velocity
    std::vector<float> x(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
    {
        if (i == held)
        {
            v.noteOff();
        }
        x[static_cast<std::size_t>(i)] = v.next(p, semis);
    }
    return x;
}

static AdditiveParams flat()
{  // instant envelope, sustain 1
    AdditiveParams p;
    p.on = true;
    for (int k = 0; k < numSines; ++k)
    {
        cell(p, AddRow::Attack, k) = 0.0f;
        cell(p, AddRow::Decay, k) = 0.0f;
    }
    return p;
}

int main()
{
    {  // Partial levels per Set: Harmonic, levels 1, 0.5, 0.25 on sines 1-3 at 1x, 2x, 3x C4 (weights 1.75 -> /1.75).
        auto p = flat();
        cell(p, AddRow::Level, 1) = 0.5f;
        cell(p, AddRow::Level, 2) = 0.25f;
        const auto x = play(p, 19200, 19200);
        const double a1 = amplitude(x, c4, 9600), a2 = amplitude(x, 2 * c4, 9600), a3 = amplitude(x, 3 * c4, 9600),
                     a4 = amplitude(x, 4 * c4, 9600);
        std::printf("harmonic: %.3f %.3f %.3f (4th %.4f)\n", a1, a2, a3, a4);
        CHECK(std::fabs(a1 - 1.0 / 1.75) < 0.01 && std::fabs(a2 - 0.5 / 1.75) < 0.01 &&
              std::fabs(a3 - 0.25 / 1.75) < 0.01 && a4 < 0.002);
        p.set = SinesSet::Odd;  // Odd: 1x, 3x, 5x
        const auto y = play(p, 19200, 19200);
        CHECK(amplitude(y, 3 * c4, 9600) > 0.25 && amplitude(y, 5 * c4, 9600) > 0.12 &&
              amplitude(y, 2 * c4, 9600) < 0.002);
    }
    {  // Delay per sine: sine 2 (2x) delayed 0.1 s is silent before and sounds after.
        auto p = flat();
        cell(p, AddRow::Level, 1) = 1.0f;
        cell(p, AddRow::Delay, 1) = 0.1f;
        const auto x = play(p, 14400, 14400);
        const double before = amplitude(x, 2 * c4, 0, 4000), after = amplitude(x, 2 * c4, 4800, 9600);
        std::printf("delay: 2nd sine before %.4f, after %.4f\n", before, after);
        CHECK(before < 0.002 && after > 0.4);
    }
    {  // LFO depth 1 on sine 1: its level swings between 0 and 1; depth 0: steady. LFO delay 1 s: steady in the first
       // 0.5 s.
        auto p = flat();
        p.lfoRate = 4.0f;
        cell(p, AddRow::LfoDepth, 0) = 1.0f;
        const auto x = play(p, 48000, 48000);
        float lo = 1e9f, hi = 0.0f;
        for (std::size_t b = 0; b + 480 <= x.size(); b += 480)
        {
            float m = 0.0f;
            for (std::size_t i = b; i < b + 480; ++i)
            {
                m = std::fmax(m, std::fabs(x[i]));
            }
            lo = std::fmin(lo, m);
            hi = std::fmax(hi, m);
        }
        std::printf("lfo depth 1: block peaks %.3f .. %.3f\n", lo, hi);
        CHECK(lo < 0.1f && hi > 0.95f);
        cell(p, AddRow::LfoDelay, 0) = 1.0f;
        const auto y = play(p, 24000, 24000);
        float lo2 = 1e9f;
        for (std::size_t b = 480; b + 480 <= y.size(); b += 480)
        {
            float m = 0.0f;
            for (std::size_t i = b; i < b + 480; ++i)
            {
                m = std::fmax(m, std::fabs(y[i]));
            }
            lo2 = std::fmin(lo2, m);
        }
        CHECK(lo2 > 0.99f);
    }
    {  // Envelope per sine: attack 0.1 s on sine 1 only; release 0.05 s after the key: silent soon after.
        auto p = flat();
        cell(p, AddRow::Attack, 0) = 0.1f;
        cell(p, AddRow::Release, 0) = 0.05f;
        const auto x = play(p, 19200, 9600);
        CHECK(rms(x, 0, 480) < rms(x, 4800, 5280) && rms(x, 14400, 19200) < 1e-4);
        auto q = p;
        q.attackCurve = 1.0f;  // a curve: faster at first
        const auto y = play(q, 9600, 9600);
        CHECK(rms(y, 960, 1440) > 1.2 * rms(x, 960, 1440));
    }
    {  // Above 0.45 x sample rate: left out (C8 x 9 = 37.6 kHz): no aliasing below.
        auto p = flat();
        cell(p, AddRow::Level, 0) = 0.0f;
        cell(p, AddRow::Level, 8) = 1.0f;
        const auto x = play(p, 4800, 4800, 48.0);
        CHECK(rms(x, 0, 4800) == 0.0);
    }

    {  // T-S5.44-macros: the macros at 0 (any Vibrato rate) change nothing.
        auto p = flat();
        p.lfoRate = 3.0f;
        for (int k = 0; k < numSines; ++k)
        {
            cell(p, AddRow::Level, k) = 0.3f;
            cell(p, AddRow::LfoDepth, k) = 0.4f;
        }
        auto q = p;
        q.vibRate = 9.0f;
        q.vibDelay = 1.0f;
        CHECK(play(p, 9600, 4800) == play(q, 9600, 4800));
    }
    {  // Spread 100 %: sine 9 starts 0.25 s after sine 1.
        auto p = flat();
        cell(p, AddRow::Level, 8) = 1.0f;
        p.spread = 1.0f;
        const auto x = play(p, 24000, 24000);
        const double before = amplitude(x, 9 * c4, 0, 9600), after = amplitude(x, 9 * c4, 14400, 9600);
        std::printf("spread: sine 9 before %.4f, after %.4f; sine 1 at once %.4f\n", before, after,
                    amplitude(x, c4, 0, 9600));
        CHECK(before < 0.01 && after > 0.4 && amplitude(x, c4, 0, 9600) > 0.4);
    }
    {  // Chiff: sine 1 only; the upper sines (here the 4th) sound for a moment at the start, gone after 0.2 s.
        auto p = flat();
        p.chiff = 1.0f;
        const auto x = play(p, 19200, 19200);
        const double early = amplitude(x, 4 * c4, 0, 1440), late = amplitude(x, 4 * c4, 9600, 9600);
        std::printf("chiff: 4th harmonic first 30 ms %.4f, later %.5f\n", early, late);
        CHECK(early > 0.05 && late < 0.001);
        p.chiff = 0.0f;
        CHECK(amplitude(play(p, 1440, 1440), 4 * c4, 0, 1440) < 0.001);
    }
    {  // Key tilt +100 %: one octave up, sine 9 twice as loud against sine 1; -100 %: half.
        auto p = flat();
        cell(p, AddRow::Level, 8) = 1.0f;
        const auto ratioAt = [&](float tilt, double semis)
        {
            auto q = p;
            q.keyTilt = tilt;
            const auto x = play(q, 19200, 19200, semis);
            const double f0 = c4 * std::exp2(semis / 12.0);
            return amplitude(x, 9 * f0, 9600) / amplitude(x, f0, 9600);
        };
        const double flatR = ratioAt(0.0f, -12.0), up = ratioAt(1.0f, 12.0), down = ratioAt(-1.0f, 12.0),
                     low = ratioAt(1.0f, -12.0);
        std::printf("key tilt: 0 %.3f, +1 at C5 %.3f, -1 at C5 %.3f, +1 at C3 %.3f\n", flatR, up, down, low);
        CHECK(std::fabs(flatR - 1.0) < 0.02 && std::fabs(up - 2.0) < 0.05 && std::fabs(down - 0.5) < 0.02 &&
              std::fabs(low - 0.5) < 0.02);
    }
    {  // Velocity 100 %: a soft note darker (sine 9 against sine 1) and slower to start than a hard one.
        auto p = flat();
        cell(p, AddRow::Level, 8) = 1.0f;
        p.velocity = 1.0f;
        for (int k = 0; k < numSines; ++k)
        {
            cell(p, AddRow::Attack, k) = 0.05f;
        }
        const auto soft = play(p, 19200, 19200, 0.0, 0.2f), hard = play(p, 19200, 19200, 0.0, 1.0f);
        const double rs = amplitude(soft, 9 * c4, 9600) / amplitude(soft, c4, 9600),
                     rh = amplitude(hard, 9 * c4, 9600) / amplitude(hard, c4, 9600);
        std::printf("velocity: sine 9 / sine 1 soft %.3f, hard %.3f; first 10 ms rms soft %.4f, hard %.4f\n", rs, rh,
                    rms(soft, 0, 480), rms(hard, 0, 480));
        CHECK(rs < 0.3 && std::fabs(rh - 1.0) < 0.02 && rms(soft, 0, 480) < 0.5 * rms(hard, 0, 480));
    }
    {  // Vary: five notes on one voice differ (attack +-25 %: the first 10 ms); Vary 0: all the same.
        const auto notes = [](float vary)
        {  // one sine (the level offsets are weighed out with one)
            auto p = flat();
            p.vary = vary;
            cell(p, AddRow::Attack, 0) = 0.05f;
            cell(p, AddRow::Release, 0) = 0.01f;
            AdditiveVoice v;
            v.prepare(sr);
            std::array<std::vector<float>, 5> x;
            for (auto& n : x)
            {
                v.set(p);
                v.noteOn(1.0f);
                for (int i = 0; i < 9600; ++i)
                {
                    if (i == 4800)
                    {
                        v.noteOff();
                    }
                    n.push_back(v.next(p, 0.0));
                }
                for (int i = 0; i < 24000; ++i)
                {
                    v.next(p, 0.0);  // let all nine end (Init release 0.3 s), so the next note starts fresh
                }
            }
            return x;
        };
        const auto same = notes(0.0f), varied = notes(1.0f);
        bool equal = true;
        double lo = 1e9, hi = 0.0;
        for (std::size_t k = 0; k < 5; ++k)
        {
            equal = equal && same[k] == same[0];
            lo = std::min(lo, rms(varied[k], 0, 480));
            hi = std::max(hi, rms(varied[k], 0, 480));
        }
        std::printf("vary: first 10 ms rms over 5 notes %.5f .. %.5f\n", lo, hi);
        CHECK(equal && hi / lo > 1.05);
    }
    {  // Vibrato depth 100 % (+-50 cents) at 5 Hz: the pitch swings; Delay 1 s: steady for the first 0.4 s.
        const auto swing = [](const std::vector<float>& x, std::size_t from, std::size_t to)
        {
            double lo = 1e9, hi = 0;
            std::size_t last = 0;
            bool have = false;
            for (std::size_t i = from + 1; i < to; ++i)
            {
                if (x[i - 1] < 0.0f && x[i] >= 0.0f)
                {
                    if (have)
                    {
                        const double f = sr / double(i - last);
                        lo = std::min(lo, f);
                        hi = std::max(hi, f);
                    }
                    last = i;
                    have = true;
                }
            }
            return hi / lo;
        };
        auto p = flat();
        p.vibDepth = 1.0f;
        p.vibRate = 5.0f;
        const auto x = play(p, 48000, 48000);
        const double r = swing(x, 0, 48000);
        std::printf("vibrato: period ratio %.4f (1 semitone = %.4f)\n", r, std::exp2(1.0 / 12.0));
        CHECK(r > std::exp2(0.8 / 12.0) && r < std::exp2(1.2 / 12.0));
        p.vibDelay = 1.0f;
        const auto y = play(p, 48000, 48000);
        std::printf("vibrato delay 1 s: first 0.4 s %.5f, last 0.2 s %.4f\n", swing(y, 0, 19200),
                    swing(y, 38400, 48000));
        CHECK(swing(y, 0, 19200) < 1.01 &&  // 1.0055: the zero crossings fall on whole samples (183 / 184)
              swing(y, 38400, 48000) > std::exp2(0.5 / 12.0));
    }
    const auto renderEngine = [](bool on, float level3, const std::function<void(Engine&)>& patch)
    {
        Engine e;
        e.prepare(sr);
        ModParams m;
        m.mix2Level = {1.0f, 0.0f, level3, 0.0f};
        m.additive = flat();
        m.additive.on = on;
        cell(m.additive, AddRow::Level, 0) = 0.0f;
        cell(m.additive, AddRow::Level, 2) = 1.0f;
        if (patch)
        {
            patch(e);
        }
        e.setModParams(m);
        VoiceParams vp;
        vp.sustain = 1.0f;
        e.setParams(vp);
        e.noteOn(60, 0.8f);
        std::vector<float> l(9600), r(9600);
        e.render(l.data(), r.data(), 9600);
        return l;
    };
    // T-S5.44-breath (Phase 79).
    const auto band = [](const std::vector<float>& x, double hz, std::size_t from)
    {  // mean power over 9 bins around hz
        double s = 0.0;
        for (int d = -4; d <= 4; ++d)
        {
            const double a = amplitude(x, hz * (1.0 + 0.01 * d), from, 19200);
            s += a * a;
        }
        return s / 9.0;
    };
    {  // Breath, Fill at 0 (any Tone, Width, envelope): bit-identical.
        auto p = flat();
        p.lfoRate = 3.0f;
        for (int k = 0; k < numSines; ++k)
        {
            cell(p, AddRow::Level, k) = 0.3f;
            cell(p, AddRow::LfoDepth, k) = 0.4f;
        }
        auto q = p;
        q.breathTone = 5.0f;
        q.breathWidth = 12.0f;
        q.breathAttack = 0.0f;
        q.breathSustain = 1.0f;
        q.breathRelease = 2.0f;
        CHECK(play(p, 9600, 4800) == play(q, 9600, 4800));
        q.fill = 0.7f;
        q.set = SinesSet::Bell;  // Bell: Fill has nothing to add
        auto pb = p;
        pb.set = SinesSet::Bell;
        CHECK(play(pb, 9600, 4800) == play(q, 9600, 4800));
    }
    {  // Breath alone (no sine): the band at pitch x Tone, an octave up with the note.
        auto p = flat();
        cell(p, AddRow::Level, 0) = 0.0f;
        p.breath = 1.0f;
        p.breathTone = 2.0f;
        p.breathWidth = 10.0f;
        p.breathAttack = 0.0f;
        p.breathDecay = 0.0f;
        p.breathSustain = 1.0f;
        const auto x = play(p, 28800, 28800), y = play(p, 28800, 28800, 12.0);
        const double inC4 = band(x, 2 * c4, 4800), offC4 = band(x, 6 * c4, 4800), inC5 = band(y, 4 * c4, 4800),
                     oldC5 = band(y, 2 * c4, 4800);
        std::printf("breath: C4 at 2x %.2e, at 6x %.2e; C5 at 4x %.2e, at 2x %.2e; rms %.3f\n", inC4, offC4, inC5,
                    oldC5, rms(x, 4800, 28800));
        CHECK(inC4 > 10 * offC4 && inC5 > 10 * oldC5 && rms(x, 4800, 28800) > 0.02);
        p.breathRelease = 0.05f;
        p.breathAttack = 0.1f;  // its own envelope: soft at first, silent after the release
        const auto z = play(p, 24000, 9600);
        CHECK(rms(z, 0, 240) < 0.3 * rms(z, 4800, 9600) && rms(z, 9600 + 4800, 24000) == 0.0);
    }
    {  // Fill 100 %, sine 1 only: harmonic 10 at 9/10, 20 at 9/20 (half of it), nothing at 25; weight 1 + sum 9/n.
        auto p = flat();
        cell(p, AddRow::Level, 8) = 0.0f;
        p.fill = 1.0f;
        const auto x = play(p, 19200, 19200, -12.0);  // C3: harmonic 24 at 3.1 kHz
        const double c3 = c4 / 2, a1 = amplitude(x, c3, 9600), a10 = amplitude(x, 10 * c3, 9600),
                     a20 = amplitude(x, 20 * c3, 9600), a25 = amplitude(x, 25 * c3, 9600);
        double w = 1.0;
        for (int n = 10; n <= 24; ++n)
        {
            w += 9.0 / n;
        }
        std::printf("fill: 1st %.4f, 10th %.4f, 20th %.4f, 25th %.5f (weight %.2f)\n", a1, a10, a20, a25, w);
        CHECK(std::fabs(a1 - 1.0 / w) < 0.01 && std::fabs(a10 - 0.9 / w) < 0.01 && std::fabs(a10 / a20 - 2.0) < 0.1 &&
              a25 < 0.002);
        p.set = SinesSet::Odd;  // Odd: 19, 21 ... 47 at 17 / n; no even ones
        const auto y = play(p, 19200, 19200, -24.0);
        const double c2 = c4 / 4;
        CHECK(amplitude(y, 19 * c2, 9600) > 0.04 && amplitude(y, 20 * c2, 9600) < 0.002 &&
              amplitude(y, 47 * c2, 9600) > 0.02);
        p.set = SinesSet::Harmonic;
        cell(p, AddRow::Delay, 8) = 0.1f;  // on sine 9's envelope: not before its Delay
        const auto z = play(p, 14400, 14400, -12.0);
        CHECK(amplitude(z, 10 * c3, 0, 4000) < 0.002 && amplitude(z, 10 * c3, 4800, 9600) > 0.05);
    }
    {  // additive.bright +1: sine 9 x 4 against sine 1, Fill x 2; additive.mix -1: sine 9 silent, sine 1 x 2.
        auto p = flat();
        cell(p, AddRow::Level, 8) = 0.25f;
        const auto run = [&](float bright, float mix)
        {
            AdditiveVoice v;
            v.prepare(sr);
            v.set(p);
            v.noteOn(1.0f);
            std::vector<float> x(19200);
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                x[i] = v.next(p, -12.0, bright, mix);
            }
            return x;
        };
        const double c3 = c4 / 2;
        const auto n = run(0.0f, 0.0f), b = run(1.0f, 0.0f), m = run(0.0f, -1.0f);
        const double rn = amplitude(n, 9 * c3, 9600) / amplitude(n, c3, 9600),
                     rb = amplitude(b, 9 * c3, 9600) / amplitude(b, c3, 9600);
        std::printf("bright: 9th / 1st %.3f -> %.3f; mix -1: 9th %.5f\n", rn, rb, amplitude(m, 9 * c3, 9600));
        CHECK(std::fabs(rb / rn - 4.0) < 0.1 && amplitude(m, 9 * c3, 9600) < 0.001 && amplitude(m, c3, 9600) > 0.9);
        CHECK(play(p, 19200, 19200, -12.0) == n);  // unpatched (0, 0): as before
        p.fill = 0.5f;
        const auto f0 = run(0.0f, 0.0f), f1 = run(1.0f, 0.0f);
        const double r0 = amplitude(f0, 12 * c3, 9600) / amplitude(f0, 9 * c3, 9600),
                     r1 = amplitude(f1, 12 * c3, 9600) / amplitude(f1, 9 * c3, 9600);
        CHECK(std::fabs(r1 / r0 - 0.5) < 0.05);  // Fill x 2 (1 + v), sine 9 x 4 (the tilt): half against sine 9
    }
    {  // Engine: additive.bright from ENV 1 (sustain 1, so +1): the 3rd sine x 2^(2 x 2/8) = 1.414 against the 1st.
        ModParams m;
        m.mix2Level = {0.0f, 0.0f, 1.0f, 0.0f};
        m.additive = flat();
        cell(m.additive, AddRow::Level, 2) = 0.5f;
        VoiceParams vp;
        vp.sustain = 1.0f;
        vp.attack = 0.0f;
        const auto run = [&](bool patched)
        {
            Engine e;
            e.prepare(sr);
            if (patched)
            {
                e.addPin(In::AdditiveBright, Out::Env1, 1.0f);
            }
            e.setModParams(m);
            e.setParams(vp);
            e.noteOn(60, 0.8f);
            std::vector<float> l(19200), r(19200);
            e.render(l.data(), r.data(), 19200);
            return amplitude(l, 3 * c4, 9600) / amplitude(l, c4, 9600);
        };
        const double plainRatio = run(false), brightRatio = run(true);
        std::printf("engine bright: 3rd / 1st %.3f -> %.3f\n", plainRatio, brightRatio);
        CHECK(std::fabs(brightRatio / plainRatio - std::sqrt(2.0)) < 0.05);
    }
    {  // Engine: Off (or On at Level 3 = 0) the default sound bit-identical; On at MIX 2 Level 3 = 1 it adds the sines.
        Engine e;
        e.prepare(sr);
        e.setModParams(ModParams{});
        VoiceParams vp;
        vp.sustain = 1.0f;
        e.setParams(vp);
        e.noteOn(60, 0.8f);
        std::vector<float> plain(9600), r(9600);
        e.render(plain.data(), r.data(), 9600);
        CHECK(renderEngine(false, 1.0f, {}) == plain);
        CHECK(renderEngine(true, 0.0f, {}) == plain);
        // Only the additive (MIX 2 Level 1 = 0): 3rd harmonic of C4 present.
        Engine a;
        a.prepare(sr);
        ModParams m;
        m.mix2Level = {0.0f, 0.0f, 1.0f, 0.0f};
        m.additive = flat();
        cell(m.additive, AddRow::Level, 0) = 0.0f;
        cell(m.additive, AddRow::Level, 2) = 1.0f;
        a.setModParams(m);
        a.setParams(vp);
        a.noteOn(60, 0.8f);
        std::vector<float> l(9600);
        a.render(l.data(), r.data(), 9600);
        std::printf("engine additive: 1st %.4f 3rd %.4f\n", amplitude(l, c4, 0), amplitude(l, 3 * c4, 0));
        CHECK(amplitude(l, 3 * c4, 0) > 0.01 && amplitude(l, 3 * c4, 0) > 20 * amplitude(l, c4, 0));
        // additive.fm from ENV 1 (sustain 1) at level 1/12: one semitone up.
        Engine b;
        b.prepare(sr);
        b.addPin(In::AdditiveFm, Out::Env1, 1.0f / 12.0f);
        b.setModParams(m);
        b.setParams(vp);
        b.noteOn(60, 0.8f);
        std::vector<float> f(9600);
        b.render(f.data(), r.data(), 9600);
        const double up = 3 * c4 * std::exp2(1.0 / 12.0);
        CHECK(amplitude(f, up, 4800, 4800) > 3 * amplitude(f, 3 * c4, 4800, 4800));
        // additive.gate from SEQ gate (0 here): the sines never start while the keys gate the VCA.
        Engine g;
        g.prepare(sr);
        g.addPin(In::AdditiveGate, Out::SeqGate, 1.0f);
        g.setModParams(m);
        g.setParams(vp);
        g.noteOn(60, 0.8f);
        std::vector<float> s(9600);
        g.render(s.data(), r.data(), 9600);
        CHECK(rms(s, 0, 9600) == 0.0);
    }
    // T-S5.44-custom (Phase 83).
    {  // Custom Off with other ratios: as the Set; Custom On with the Init ratios 1..9: as Harmonic (bit-identical).
        auto p = flat();
        p.lfoRate = 3.0f;
        p.vibDepth = 0.2f;
        for (int k = 0; k < numSines; ++k)
        {
            cell(p, AddRow::Level, k) = 0.3f;
            cell(p, AddRow::LfoDepth, k) = 0.4f;
        }
        auto q = p;
        q.ratio = {0.5f, 1.3f, 2.76f, 4.1f, 5.4f, 7.0f, 8.93f, 11.0f, 15.0f};
        CHECK(play(p, 9600, 4800) == play(q, 9600, 4800));
        auto c = p;
        c.custom = true;
        c.set = SinesSet::Bell;  // the Set no longer counts
        CHECK(play(p, 9600, 4800) == play(c, 9600, 4800));
    }
    {  // Custom On: sine 2 at 2.76 x C4 (a free bar's 2nd mode); nothing at 2 x (the Set's).
        auto p = flat();
        cell(p, AddRow::Level, 1) = 1.0f;
        p.custom = true;
        p.ratio[1] = 2.76f;
        const auto x = play(p, 19200, 19200);
        const double at276 = amplitude(x, 2.76 * c4, 9600), at2 = amplitude(x, 2 * c4, 9600),
                     at1 = amplitude(x, c4, 9600);
        std::printf("custom: 1x %.3f, 2.76x %.3f, 2x %.4f\n", at1, at276, at2);
        CHECK(std::fabs(at1 - 0.5) < 0.01 && std::fabs(at276 - 0.5) < 0.01 && at2 < 0.01);
    }
    {  // A ratio change on a held note: the next block's set() moves the sine (as the engine calls it each block).
        auto p = flat();
        cell(p, AddRow::Level, 0) = 0.0f;
        cell(p, AddRow::Level, 1) = 1.0f;
        p.custom = true;
        p.ratio[1] = 3.0f;
        AdditiveVoice v;
        v.prepare(sr);
        v.set(p);
        v.noteOn();
        v.set(p);
        std::vector<float> x(19200);
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            if (i == 9600)
            {
                p.ratio[1] = 5.4f;
                v.set(p);
            }
            x[i] = v.next(p, 0.0);
        }
        CHECK(amplitude(x, 3 * c4, 0) > 0.9 && amplitude(x, 5.4 * c4, 9600) > 0.9 && amplitude(x, 3 * c4, 9600) < 0.01);
    }
    {  // Out of range: 40 -> 16, 0.01 -> 0.25, NaN -> 1; at C7 16 x (33 kHz) is left out (its level still weighs).
        auto p = flat();
        cell(p, AddRow::Level, 0) = 0.0f;
        cell(p, AddRow::Level, 1) = 1.0f;
        p.custom = true;
        p.ratio[1] = 40.0f;
        CHECK(amplitude(play(p, 19200, 19200, -24.0), 16 * c4 / 4, 9600) > 0.9);
        p.ratio[1] = 0.01f;
        CHECK(amplitude(play(p, 19200, 19200, 12.0), 0.25 * c4 * 2, 9600) > 0.9);
        p.ratio[1] = std::nanf("");
        CHECK(amplitude(play(p, 19200, 19200), c4, 9600) > 0.9);
        p.ratio[1] = 16.0f;
        const auto hi = play(p, 4800, 4800, 36.0);
        CHECK(rms(hi, 0, 4800) == 0.0);
    }
    {  // Fill with Custom: nothing added (the ratios are not harmonics), bit-identical to Fill 0.
        auto p = flat();
        p.custom = true;
        p.ratio = {1.0f, 2.76f, 5.4f, 8.93f, 13.3f, 4.0f, 6.0f, 7.0f, 9.0f};
        for (int k = 0; k < numSines; ++k)
        {
            cell(p, AddRow::Level, k) = 0.3f;
        }
        auto q = p;
        q.fill = 1.0f;
        CHECK(play(p, 9600, 4800, -12.0) == play(q, 9600, 4800, -12.0));
    }
    {  // Cost: 32 voices, 9 sines each with LFO and all macros, 1 s of audio: at most 75 % of the plain 32 voices in
       // the
        // same run (2026-12-18: relative, so a slower or busier machine moves the limit; was 200 ms, 15 % until Phase
        // 78).
        auto timeFor = [](bool use, bool breathFill = false)
        {
            Engine e;
            e.prepare(sr);
            ModParams m;
            m.mix2Level = {1.0f, 0.0f, use ? 1.0f : 0.0f, 0.0f};
            m.additive = flat();
            for (int k = 0; k < numSines; ++k)
            {
                cell(m.additive, AddRow::Level, k) = 0.5f;
                cell(m.additive, AddRow::LfoDepth, k) = 0.3f;
            }
            m.additive.chiff = 0.5f;
            m.additive.keyTilt = 0.3f;
            m.additive.velocity = 0.5f;
            m.additive.vary = 0.3f;  // S5.44 H: all macros
            m.additive.spread = 0.5f;
            m.additive.vibDepth = 0.2f;
            if (breathFill)
            {
                m.additive.breath = 0.3f;
                m.additive.fill = 0.3f;
            }  // S5.44 I: 9 + 15 sines and the band noise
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
        double without = 1e9, with = 1e9, full = 1e9;
        for (int k = 0; k < 5; ++k)
        {
            without = std::min(without, timeFor(false));
            with = std::min(with, timeFor(true));
            full = std::min(full, timeFor(true, true));
        }
        std::printf(
            "32 voices, 1 s: %.1f ms, with ADDITIVE %.1f ms (+%.1f ms, %.0f %%), with Breath and Fill %.1f ms (+%.1f ms, %.0f %%); limit 75 %%\n",
            without * 1000, with * 1000, (with - without) * 1000, 100 * (with - without) / without, full * 1000,
            (full - without) * 1000, 100 * (full - without) / without);
        if (std::getenv("LMW_SKIP_SPEED") != nullptr)
        {
            std::printf("speed check skipped (LMW_SKIP_SPEED: container build)\n");
        }
        else
        {
            CHECK(with - without < 0.75 * without &&
                  full - without < 0.75 * without);  // S5.44 I: Breath and Fill within the same limit
        }
    }
    if (failures == 0)
    {
        std::printf("T-S5.44-additive, T-S5.44-macros, T-S5.44-breath, T-S5.44-custom: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
