// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.38-resonator (unit): RESONATOR — each model's modes at their ratios (DFT), the decay time (T60), key tracking,
// the three strikes, velocity, res.in excitation; in the engine: unused = the default sound bit-identical, used =
// it sounds through MIX 2 In 2; the cost per voice.
#include "dsp/Resonator.h"
#include "dsp/Engine.h"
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

static std::vector<float> ring(const ResParams& p, int note, float vel, int n)
{
    Resonator r;
    r.prepare(sr);
    r.tune(p, note - 60);
    r.strike(p, vel);
    std::vector<float> x(static_cast<std::size_t>(n));
    for (auto& v : x)
    {
        v = r.process(0.0f, false);
    }
    return x;
}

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

int main()
{
    {  // Each model: its 8 modes ring at tune x ratio; between two modes little.
        for (int m = 0; m < 5; ++m)
        {
            ResParams p;
            p.model = static_cast<ResModel>(m);
            p.tune = 110.0;
            p.decay = 2.0;
            p.damping = 0.0;
            p.strike = ResStrike::Click;
            const auto x = ring(p, 60, 1.0f, 48000);
            int found = 0;
            for (int k = 0; k < resModes; ++k)
            {
                const double f = 110.0 * resRatios[static_cast<std::size_t>(m)][static_cast<std::size_t>(k)];
                if (f > 20000.0)
                {
                    ++found;
                    continue;
                }
                if (amplitude(x, f, 0, 48000) > 3.0 * amplitude(x, f * 1.06, 0, 48000))
                {
                    ++found;
                }
                else
                {
                    std::printf("  model %d mode %d (%.0f Hz) weak\n", m, k, f);
                }
            }
            CHECK(found == resModes);
        }
    }
    {  // Decay: the lowest mode falls 60 dB in Decay seconds (Damping 0): after 0.5 s about -30 dB at Decay 1 s.
        ResParams p;
        p.model = ResModel::String;
        p.tune = 220.0;
        p.decay = 1.0;
        p.damping = 0.0;
        p.strike = ResStrike::Click;
        const auto x = ring(p, 60, 1.0f, 48000);
        const double a0 = amplitude(x, 220.0, 0, 4800), a1 = amplitude(x, 220.0, 24000, 4800);
        const double db = 20.0 * std::log10(a1 / a0);
        std::printf("decay 1 s: %.1f dB after 0.5 s\n", db);
        CHECK(db < -26.0 && db > -34.0);
    }
    {  // Key 100 %: an octave up at C5; Key 0: the same pitch.
        ResParams p;
        p.model = ResModel::String;
        p.tune = 220.0;
        p.decay = 1.5;
        p.key = 1.0;
        p.strike = ResStrike::Click;
        const auto up = ring(p, 72, 1.0f, 12000);
        CHECK(amplitude(up, 440.0) > 5.0 * amplitude(up, 220.0));
        p.key = 0.0;
        const auto same = ring(p, 72, 1.0f, 12000);
        CHECK(amplitude(same, 220.0) > 5.0 * amplitude(same, 440.0 * 1.03));
    }
    {  // Strikes: all sound; a Mallet is softer on the high modes than a Click; velocity halves the level.
        ResParams p;
        p.model = ResModel::Bar;
        p.tune = 200.0;
        p.decay = 1.0;
        p.strike = ResStrike::Click;
        const auto click = ring(p, 60, 1.0f, 9600);
        p.strike = ResStrike::Mallet;
        p.hardness = 0.0;
        const auto mallet = ring(p, 60, 1.0f, 9600);
        p.strike = ResStrike::Noise;
        const auto noise = ring(p, 60, 1.0f, 9600);
        const double hiClick = amplitude(click, 200.0 * 5.404) / amplitude(click, 200.0);
        const double hiMallet = amplitude(mallet, 200.0 * 5.404) / amplitude(mallet, 200.0);
        std::printf("high / low mode: click %.3f, soft mallet %.3f\n", hiClick, hiMallet);
        CHECK(rms(click, 0, 9600) > 0.01 && rms(mallet, 0, 9600) > 0.005 && rms(noise, 0, 9600) > 0.005);
        CHECK(hiMallet < 0.5 * hiClick);
        p.strike = ResStrike::Click;
        const auto half = ring(p, 60, 0.5f, 9600);
        CHECK(std::fabs(rms(half, 0, 9600) - 0.5 * rms(click, 0, 9600)) < 1e-6);
    }
    {  // res.in: a short pulse at the input excites it just as well (no strike).
        ResParams p;
        p.strike = ResStrike::Click;
        Resonator r;
        r.prepare(sr);
        r.tune(p, 0.0);
        std::vector<float> x(9600);
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            x[i] = r.process(i == 0 ? 1.0f : 0.0f, true);
        }
        CHECK(rms(x, 0, 9600) > 0.005);
    }
    {  // Engine: unused (MIX 2 Level 2 = 0, nothing patched) the default sound is bit-identical; at Level 2 = 1 it
       // sounds.
        auto render = [](bool use, float level2)
        {
            Engine e;
            e.prepare(sr);
            ModParams m;
            if (use)
            {
                m.mix2Level = {0.0f, level2, 0.0f};
                m.res.strike = ResStrike::Mallet;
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
        Engine a;
        a.prepare(sr);
        const auto plain = render(false, 0.0f);
        ModParams m0;
        m0.res.tune = 999.0;  // RESONATOR settings changed but unused
        Engine e;
        e.prepare(sr);
        e.setModParams(m0);
        VoiceParams vp;
        vp.sustain = 1.0f;
        e.setParams(vp);
        e.noteOn(60, 0.8f);
        std::vector<float> l(9600), r(9600);
        e.render(l.data(), r.data(), 9600);
        CHECK(l == plain);
        const auto res = render(true, 1.0f);
        std::printf("engine: resonator through MIX 2 rms %.4f\n", rms(res, 0, 9600));
        CHECK(rms(res, 0, 9600) > 0.005);
    }
    {  // Cost: 32 voices ringing, 1 s, against the same without RESONATOR.
        auto timeFor = [](bool use)
        {
            Engine e;
            e.prepare(sr);
            ModParams m;
            if (use)
            {
                m.mix2Level = {1.0f, 1.0f, 0.0f};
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
        double without = 1e9, with = 1e9;
        for (int k = 0; k < 3; ++k)
        {
            without = std::min(without, timeFor(false));
            with = std::min(with, timeFor(true));
        }
        std::printf("32 voices, 1 s: %.1f ms, with RESONATOR %.1f ms\n", without * 1000, with * 1000);
        CHECK(with < 2.0 * without);
    }
    if (failures == 0)
    {
        std::printf("T-S5.38-resonator: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
