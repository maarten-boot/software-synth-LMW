// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.34-sines (unit): the wave Sines — the partials of each set at their ratios, the levels summed as set, one
// sine at 100 % as loud as the Sine wave and as pure (Chain 0), Shape tilting towards the high sines, sines above
// 0.45 x the sample rate left out, Chain adding overtones; the cost per voice with three Sines VCOs.
// T-S5.42: each VCO its own registration.
#include "dsp/Engine.h"
#include "dsp/Oscillator.h"
#include <chrono>
#include <cmath>
#include <cstdio>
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

static std::vector<float> render(Oscillator& o, const SineBank* b, int n)
{
    std::vector<float> x(static_cast<std::size_t>(n));
    for (auto& v : x)
    {
        v = o.next(0.0, b);
    }
    return x;
}

// Amplitude of the component at hz (a whole number of cycles in the window is not needed: Hann window).
static double amplitude(const std::vector<float>& x, double hz)
{
    double re = 0, im = 0, w = 0;
    const auto n = x.size();
    for (std::size_t i = 0; i < n; ++i)
    {
        const double h =
            0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n - 1));
        const double a = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / sr;
        re += x[i] * h * std::cos(a);
        im += x[i] * h * std::sin(a);
        w += h;
    }
    return 2.0 * std::sqrt(re * re + im * im) / w;
}

static double rms(const std::vector<float>& x)
{
    double s = 0;
    for (float v : x)
    {
        s += double(v) * v;
    }
    return std::sqrt(s / double(x.size()));
}

int main()
{
    const double f = 110.0;
    const int n = 48000;
    auto osc = [&]
    {
        Oscillator o;
        o.setSampleRate(sr);
        o.setFrequency(f);
        o.setWaveform(Waveform::Sines);
        return o;
    };
    {  // Each set: every sine at 100 % -> 9 partials at the set's ratios, each 1/9.
        for (std::size_t s = 0; s < 4; ++s)
        {
            SineBank b;
            b.level.fill(1.0f);
            b.set = static_cast<SinesSet>(s);
            auto o = osc();
            const auto x = render(o, &b, n);
            for (const double r : sinesRatios[s])
            {
                const double a = amplitude(x, f * r);
                if (std::fabs(a - 1.0 / 9.0) > 0.01)
                {
                    std::printf("  set %zu ratio %.2f: %.4f\n", s, r, a);
                }
                CHECK(std::fabs(a - 1.0 / 9.0) < 0.01);
            }
            CHECK(amplitude(x, f * 0.75) < 0.003);  // nothing between
        }
    }
    {                // One sine at 100 %: as loud as the Sine wave and as pure (Chain 0).
        SineBank b;  // the default: 8' only
        auto o = osc();
        const auto x = render(o, &b, n);
        Oscillator sine;
        sine.setSampleRate(sr);
        sine.setFrequency(f);
        sine.setWaveform(Waveform::Sine);
        const auto y = render(sine, nullptr, n);
        double maxDiff = 0;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            maxDiff = std::max(maxDiff, std::fabs(double(x[i]) - y[i]));
        }
        std::printf("8' alone against Sine: max difference %.2g\n", maxDiff);
        CHECK(maxDiff < 1e-5);
        CHECK(std::fabs(rms(x) - rms(y)) < 1e-4);
    }
    {  // Levels below a sum of 1 are not scaled; above, the sum is 1.
        SineBank b;
        b.level = {0, 0, 0.5f, 0.25f, 0, 0, 0, 0, 0};
        auto o = osc();
        const auto x = render(o, &b, n);
        CHECK(std::fabs(amplitude(x, f) - 0.5) < 0.01 && std::fabs(amplitude(x, 2 * f) - 0.25) < 0.01);
        b.level = {0, 0, 1, 1, 0, 0, 0, 0, 0};
        auto o2 = osc();
        const auto y = render(o2, &b, n);
        CHECK(std::fabs(amplitude(y, f) - 0.5) < 0.01 && std::fabs(amplitude(y, 2 * f) - 0.5) < 0.01);
        float peak = 0;
        for (float v : y)
        {
            peak = std::max(peak, std::fabs(v));
        }
        CHECK(peak <= 1.0001f);
    }
    {  // Shape tilts: with equal levels, at Shape 1 the 1' sine is louder than the 16'.
        SineBank b;
        b.level.fill(1.0f);
        auto o = osc();
        o.setShape(1.0);
        const auto x = render(o, &b, n);
        CHECK(amplitude(x, f * 8.0) > 2.0 * amplitude(x, f * 0.5));
    }
    {  // A sine at or above 0.45 x the sample rate is left out: a 3 kHz VCO, Harmonic 9 (27 kHz) alone is silent.
        SineBank b;
        b.level = {0, 0, 0, 0, 0, 0, 0, 0, 1};
        b.set = SinesSet::Harmonic;
        Oscillator o;
        o.setSampleRate(sr);
        o.setFrequency(3000.0);
        o.setWaveform(Waveform::Sines);
        CHECK(rms(render(o, &b, 4800)) < 1e-6);
    }
    {  // Chain adds overtones (two sines 8' and 4': energy appears at 3 x).
        SineBank b;
        b.level = {0, 0, 1, 1, 0, 0, 0, 0, 0};
        auto o = osc();
        const double pure = amplitude(render(o, &b, n), 3 * f);
        b.chain = 1.0f;
        auto o2 = osc();
        const double chained = amplitude(render(o2, &b, n), 3 * f);
        std::printf("Chain 1: 3x partial %.4f (Chain 0: %.4f)\n", chained, pure);
        CHECK(pure < 0.002 && chained > 0.02);
    }
    {  // T-S5.42-sinespervco: each VCO plays its own registration (ModParams::sines[i]); VCO 2 alone in the mix.
        // VCO 1: 8' (1x); VCO 2: Harmonic, only the 3rd (3x). VCO 2 sounds at 3x, not at 1x; with VCO 1's bank, at 1x.
        auto play = [&](bool own)
        {
            Engine e;
            e.prepare(sr);
            VoiceParams vp;
            vp.waves = {Waveform::Sines, Waveform::Sines, Waveform::Sines};
            e.setParams(vp);
            ModParams m;
            m.mixVco = {0.0f, 0.5f, 0.0f};
            m.sines[1] = m.sines[0];  // the default: 8' only
            if (own)
            {
                m.sines[1].set = SinesSet::Harmonic;
                m.sines[1].level = {0, 0, 1, 0, 0, 0, 0, 0, 0};
            }
            e.setModParams(m);
            e.noteOn(45, 0.8f);  // A2, 110 Hz
            std::vector<float> l(48000), r(48000);
            for (int i = 0; i < 48000; i += 512)
            {
                e.render(l.data() + i, r.data() + i, std::min(512, 48000 - i));
            }
            return std::vector<float>(l.begin() + 12000, l.end());
        };
        const auto shared = play(false), own = play(true);
        const double s1 = amplitude(shared, f), s3 = amplitude(shared, 3 * f), o1 = amplitude(own, f),
                     o3 = amplitude(own, 3 * f);
        std::printf("VCO 2 with VCO 1's sines: 1x %.4f 3x %.4f; its own (3rd harmonic): 1x %.4f 3x %.4f\n", s1, s3, o1,
                    o3);
        CHECK(s1 > 10.0 * s3 && o3 > 10.0 * o1);
    }
    {  // Cost: 8 voices, VCO 1-3 all Sines with all 9 sines, 1 s of sound, against the same with Saw.
        auto timeFor = [](Waveform w)
        {
            Engine e;
            e.prepare(sr);
            VoiceParams vp;
            vp.waves = {w, w, w};
            e.setParams(vp);
            ModParams m;
            m.mixVco = {0.3f, 0.3f, 0.3f};
            for (auto& b : m.sines)
            {
                b.level.fill(1.0f);
            }
            e.setModParams(m);
            e.setVoiceCount(8);
            for (int k = 0; k < 8; ++k)
            {
                e.noteOn(48 + 3 * k, 0.8f);
            }
            std::vector<float> l(512), r(512);
            const auto t0 = std::chrono::steady_clock::now();
            for (int blk = 0; blk < 94; ++blk)
            {
                e.render(l.data(), r.data(), 512);
            }
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        };
        double saw = 1e9, sines = 1e9;
        for (int k = 0; k < 5; ++k)
        {
            saw = std::min(saw, timeFor(Waveform::Saw));
            sines = std::min(sines, timeFor(Waveform::Sines));
        }
        std::printf("1 s, 8 voices x 3 VCOs: Saw %.1f ms, Sines (9 each) %.1f ms (%.1f %% of real time)\n",
                    saw * 1000.0, sines * 1000.0, sines * 100.0);
        CHECK(sines < 8.0 * saw);  // about 3.5 x Saw alone (a ratio, best of 5: under load)
    }
    if (failures == 0)
    {
        std::printf("T-S5.34-sines: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
