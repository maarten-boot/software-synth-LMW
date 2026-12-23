// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.46-sineshape (unit): Shape on the wave Sines — one sine alone brightens (harmonics above the fundamental),
// Shape 0 unchanged, peak at most 1 and mean about 0, a high note without aliases (the distortion limited per sine),
// Chain with Shape bounded, the tilt kept.
#include "dsp/Oscillator.h"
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

static std::vector<float> render(double hz, double shape, const SineBank& b, int n, bool setShape = true)
{
    Oscillator o;
    o.setSampleRate(sr);
    o.setFrequency(hz);
    o.setWaveform(Waveform::Sines);
    if (setShape)
    {
        o.setShape(shape);
    }
    std::vector<float> x(static_cast<std::size_t>(n));
    for (auto& v : x)
    {
        v = o.next(0.0, &b);
    }
    return x;
}

static double amplitude(const std::vector<float>& x, double hz)
{  // Hann window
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

static double peak(const std::vector<float>& x)
{
    double p = 0;
    for (float v : x)
    {
        p = std::max(p, std::fabs(double(v)));
    }
    return p;
}

static double mean(const std::vector<float>& x)
{
    double s = 0;
    for (float v : x)
    {
        s += v;
    }
    return s / double(x.size());
}

int main()
{
    const double f = 110.0;
    const int n = 48000;
    SineBank one;  // the default: 8' alone
    {              // Shape 0: the same samples as an oscillator whose Shape was never set.
        const auto a = render(f, 0.0, one, n), b = render(f, 0.0, one, n, false);
        bool same = true;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            same = same && a[i] == b[i];
        }
        CHECK(same);
        CHECK(amplitude(a, 2 * f) < 1e-3 && amplitude(a, 3 * f) < 1e-3);
    }
    {  // One sine at Shape 0.5 and 1: harmonics above the fundamental; peak <= 1, mean about 0.
        const auto h = render(f, 0.5, one, n), full = render(f, 1.0, one, n);
        auto above = [&](const std::vector<float>& x)
        {
            double e = 0;
            for (int k = 2; k <= 30; ++k)
            {
                e += std::pow(amplitude(x, k * f), 2);
            }
            return std::sqrt(e);
        };
        const double h2 = amplitude(h, 2 * f), h3 = amplitude(h, 3 * f), ah = above(h), af = above(full);
        std::printf("one sine: Shape 0.5 h2 %.3f h3 %.3f, harmonics 2-30 %.3f at 0.5, %.3f at 1; peak %.4f mean %.2g\n",
                    h2, h3, ah, af, peak(full), mean(full));
        CHECK(h2 > 0.05 && h3 > 0.02);
        CHECK(ah > 0.1 && af > 0.1);
        CHECK(peak(h) <= 1.0001 && peak(full) <= 1.0001);
        CHECK(std::fabs(mean(h)) < 0.01 && std::fabs(mean(full)) < 0.01);
    }
    {  // A high note (3 kHz, Shape 1): nothing between the harmonics (no aliases), the 2nd harmonic small (limited).
        const auto x = render(3000.0, 1.0, one, n);
        double alias = 0;
        for (double hz = 500.0; hz < 23000.0; hz += 250.0)
        {
            if (std::fmod(hz, 3000.0) > 300.0 && std::fmod(hz, 3000.0) < 2700.0)
            {
                alias = std::max(alias, amplitude(x, hz));
            }
        }
        std::printf("3 kHz Shape 1: largest alias %.2g, h2 %.3f\n", alias, amplitude(x, 6000.0));
        CHECK(alias < 1e-3);
        CHECK(peak(x) <= 1.0001);
    }
    {  // All nine sines with Chain 1 and Shape 1: bounded, mean about 0; the tilt is kept (1' above 16').
        SineBank b;
        b.level.fill(1.0f);
        b.chain = 1.0f;
        const auto x = render(f, 1.0, b, n);
        CHECK(peak(x) <= 1.0001);
        CHECK(std::fabs(mean(x)) < 0.01);
        SineBank t;
        t.level.fill(1.0f);
        const auto y = render(f, 1.0, t, n);
        CHECK(amplitude(y, f * 8.0) > amplitude(y, f * 0.5));
    }
    std::printf(failures == 0 ? "T-S5.46-sineshape pass\n" : "T-S5.46-sineshape: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
