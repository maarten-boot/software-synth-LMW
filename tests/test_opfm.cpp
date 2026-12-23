// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.48-opfm: the wave Op FM (src/dsp/Oscillator.h): a sine carrier with its own sine modulator (Ratio, Fine,
// Index, Feedback; Shape bends the modulator), the Index lowered against aliasing; the engine's vcoN.index input.
#include "dsp/Oscillator.h"
#include "dsp/Engine.h"
#include <cmath>
#include <cstdio>
#include <vector>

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

using namespace lmw::dsp;

namespace
{
constexpr double sr = 48000.0;

std::vector<double> render(double hz, OpFm op, double shape = 0.0, int n = 48000)
{
    Oscillator o;
    o.setSampleRate(sr);
    o.setFrequency(hz);
    o.setWaveform(Waveform::OpFm);
    o.setShape(shape);
    std::vector<double> y(static_cast<std::size_t>(n));
    for (auto& v : y)
    {
        v = o.next(0.0, nullptr, &op);
    }
    return y;
}

// The amplitude of `hz` in x (Goertzel over the whole buffer; 1 s at 48 kHz: 1 Hz bins).
double level(const std::vector<double>& x, double hz)
{
    const double w = 2.0 * std::numbers::pi * hz / sr, c = 2.0 * std::cos(w);
    double s1 = 0.0, s2 = 0.0;
    for (const double v : x)
    {
        const double s = v + c * s1 - s2;
        s2 = s1;
        s1 = s;
    }
    return 2.0 * std::sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / static_cast<double>(x.size());
}
}  // namespace

int main()
{
    {  // Index 0: the plain sine (only the carrier).
        const auto y = render(1000.0, {2.0f, 0.0f, 0.0f, 0.5f});
        std::printf("index 0: 1 kHz %.4f, 3 kHz %.6f\n", level(y, 1000.0), level(y, 3000.0));
        CHECK(std::fabs(level(y, 1000.0) - 1.0) < 0.01 && level(y, 3000.0) < 1e-4);
    }
    {  // Ratio 2, Index 1: carrier 1 kHz, sidebands at 1 kHz +- 2 kHz: odd multiples only; levels as Bessel J0, J1.
        const auto y = render(1000.0, {2.0f, 0.0f, 1.0f, 0.0f});
        const double a1 = level(y, 1000.0), a2 = level(y, 2000.0), a3 = level(y, 3000.0), a4 = level(y, 4000.0);
        std::printf("ratio 2 index 1: 1k %.3f 2k %.5f 3k %.3f 4k %.5f\n", a1, a2, a3, a4);
        // sin(c + I sin m) = sum Jn(I) sin(c + n m); the -1 kHz sideband (n = -1) folds onto 1 kHz in phase:
        // 1 kHz J0(1) + J1(1) = 0.765 + 0.440 = 1.205; 3 kHz J1(1) - J2(1) (n = -2 folded) = 0.440 - 0.115 = 0.325
        CHECK(std::fabs(a1 - 1.205) < 0.01 && std::fabs(a3 - 0.325) < 0.01 && a2 < 1e-3 && a4 < 1e-3);
    }
    {  // Fine 0.5 on Ratio 1: a 1.5 kHz modulator, sidebands at |1 kHz + k 1.5 kHz| (500, 2000, 2500 ...), none at 3
       // kHz.
        const auto y = render(1000.0, {1.0f, 0.5f, 2.0f, 0.0f});
        CHECK(level(y, 2500.0) > 0.05 && level(y, 500.0) > 0.05 && level(y, 3000.0) < 1e-3);
    }
    {  // Feedback brightens: more in the upper harmonics (ratio 1, index 2).
        const auto plain = render(500.0, {1.0f, 0.0f, 2.0f, 0.0f}), fed = render(500.0, {1.0f, 0.0f, 2.0f, 1.0f});
        double hp = 0.0, hf = 0.0;
        for (int k = 5; k <= 12; ++k)
        {
            hp += level(plain, 500.0 * k);
            hf += level(fed, 500.0 * k);
        }
        std::printf("feedback: harmonics 5-12 %.4f -> %.4f\n", hp, hf);
        CHECK(hf > 1.5 * hp);
        for (const double v : fed)
        {
            CHECK(std::isfinite(v) && std::fabs(v) <= 1.0001);
        }
    }
    {  // Shape bends the modulator towards a half-sine: its own harmonics change the sidebands (1 kHz no longer J0 +
       // J1).
        const auto y = render(1000.0, {2.0f, 0.0f, 1.0f, 0.0f}, 1.0);
        CHECK(std::fabs(level(y, 1000.0) - 1.205) > 0.02);
    }
    {  // Near Nyquist the Index is lowered: 8 kHz with ratio 2 (16 kHz modulator) at Index 10 stays a plain sine.
        const auto y = render(8000.0, {2.0f, 0.0f, 10.0f, 0.0f});
        CHECK(std::fabs(level(y, 8000.0) - 1.0) < 0.01 && level(y, 24000.0 - 8000.0) < 1e-3);
        const auto low = render(200.0, {2.0f, 0.0f, 10.0f, 0.0f});  // low down the full Index stays
        CHECK(level(low, 200.0) < 0.5);
    }
    {  // The engine: Op FM and the vcoN.index input (1.0 = +10); another wave ignores the OPERATOR settings.
        auto run = [](Waveform w, float index, bool cable)
        {
            Engine e;
            e.prepare(sr);
            VoiceParams vp;
            vp.waves = {w, Waveform::Saw, Waveform::Saw};
            vp.sustain = 1.0f;
            e.setParams(vp);
            ModParams m;
            m.opfm[0] = {1.0f, 0.0f, index, 0.0f};
            e.setModParams(m);
            if (cable)
            {
                e.addPin(In::Vco1Index, Out::Env1, 0.2f);  // ENV 1 at sustain 1: +2
            }
            e.noteOn(69, 1.0f);
            std::vector<float> l(4800), r(4800);
            for (int b = 0; b < 4; ++b)
            {
                e.render(l.data(), r.data(), 4800);
            }
            return l;
        };
        const auto viaCable = run(Waveform::OpFm, 0.0f, true), viaFader = run(Waveform::OpFm, 2.0f, false);
        double d = 0.0;
        for (std::size_t i = 0; i < viaCable.size(); ++i)
        {
            d = std::max(d, static_cast<double>(std::fabs(viaCable[i] - viaFader[i])));
        }
        std::printf("index by cable vs fader: max difference %.2e\n", d);
        CHECK(d < 1e-3);
        CHECK(run(Waveform::Saw, 5.0f, false) == run(Waveform::Saw, 0.0f, false));  // unused: bit-identical
    }
    CHECK(inputNames[static_cast<std::size_t>(In::Vco2Index)] == "vco2.index" && vcoIndexIn(2) == In::Vco3Index);
    if (failures == 0)
    {
        std::printf("T-S5.48-opfm: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
