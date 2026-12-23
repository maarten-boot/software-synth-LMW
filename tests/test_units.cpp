// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.53-units (unit): MVCA 4 plays exactly as MVCA 1, ENV 3 / ENV 4 exactly as ENV 2 (times, curves, Delay, the gate
// from the keys or another signal); while nothing reads them their settings change nothing; one patched in while a key
// is held starts then; their Gate is normalled to the keys, and the modular switch leaves the unused ones out.
#include "dsp/Engine.h"
#include "dsp/Modular.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <tuple>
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
static constexpr double SR = 48000.0;
using Pins = std::vector<std::tuple<In, Out, float>>;

static VoiceParams voice()
{
    VoiceParams v;
    v.attack = 0.0f;
    v.decay = 0.0f;
    v.sustain = 1.0f;
    v.release = 0.5f;
    return v;
}

// 0.6 s: the key down for 0.4 s, then its release.
static std::vector<float> render(const VoiceParams& v, const Pins& pins, float mvca1 = 1.0f, float mvca4 = 1.0f)
{
    Engine e;
    e.prepare(SR);
    e.setGain(1.0f);
    e.setParams(v);
    ModParams m;
    m.mvcaLevel = {mvca1, 1.0f, 1.0f, mvca4};
    m.lfoRate = 9.0f;
    m.lfoWave = LfoWave::Square;
    e.setModParams(m);
    e.setVoiceCount(2);
    for (const auto& [in, out, level] : pins)
    {
        e.addPin(in, out, level);
    }
    std::vector<float> l(28800);
    e.noteOn(57, 0.8f);
    e.render(l.data(), nullptr, 19200);
    e.noteOff(57);
    e.render(l.data() + 19200, nullptr, 9600);
    return l;
}

static double energy(const std::vector<float>& a, std::size_t from, std::size_t to)
{
    double d = 0;
    for (std::size_t i = from; i < to; ++i)
    {
        d += std::fabs(a[i]);
    }
    return d;
}

int main()
{
    // MVCA 4 = MVCA 1, with and without a CV, at several levels.
    for (const float level : {0.0f, 0.4f, 1.0f})
    {
        const auto one = render(voice(), {{In::Mvca1In, Out::Vco1, 1.0f}, {In::VcaIn, Out::Mvca1, 1.0f}}, level, 0.7f);
        const auto four = render(voice(), {{In::Mvca4In, Out::Vco1, 1.0f}, {In::VcaIn, Out::Mvca4, 1.0f}}, 0.7f, level);
        CHECK(one == four && (energy(one, 0, one.size()) > 10.0) == (level > 0.0f));
        const auto oneCv = render(
            voice(), {{In::Mvca1In, Out::Vco1, 1.0f}, {In::Mvca1Cv, Out::Env2, 1.0f}, {In::VcaIn, Out::Mvca1, 1.0f}},
            level, 0.7f);
        const auto fourCv = render(
            voice(), {{In::Mvca4In, Out::Vco1, 1.0f}, {In::Mvca4Cv, Out::Env2, 1.0f}, {In::VcaIn, Out::Mvca4, 1.0f}},
            0.7f, level);
        CHECK(oneCv == fourCv && (level == 0.0f || oneCv != one));
    }

    // ENV 3 and ENV 4 = ENV 2: the VCO through MVCA 1 opened by the envelope.
    const auto through = [](const VoiceParams& v, Out env, In gateIn, Out gate)
    {
        Pins p{{In::Mvca1In, Out::Vco1, 1.0f}, {In::Mvca1Cv, env, 1.0f}, {In::VcaIn, Out::Mvca1, 1.0f}};
        if (gate != noSource)
        {
            p.push_back({gateIn, gate, 1.0f});
        }
        return render(v, p);
    };

    struct Case
    {
        VoiceParams::EnvTimes t;
        VoiceParams::EnvShape s;
    };

    const Case cases[]{{{}, {}},
                       {{0.05f, 0.1f, 0.4f, 0.1f}, {}},
                       {{0.05f, 0.1f, 0.4f, 0.1f}, {0.0f, 0.0f, 0.8f, -0.6f, 0.5f}},
                       {{0.02f, 0.1f, 0.6f, 0.05f}, {0.15f, 0.0f, 0.0f, 0.0f, 0.0f}}};
    for (const auto& c : cases)
    {
        for (const Out gate : {noSource, Out::KeysGate, Out::Lfo1})
        {
            auto v = voice();
            v.env2Attack = c.t.attack;
            v.env2Decay = c.t.decay;
            v.env2Sustain = c.t.sustain;
            v.env2Release = c.t.release;
            v.envShape[1] = c.s;
            const auto two = through(v, Out::Env2, In::Env2Gate, gate);
            // LFO 1's gate (9 Hz, 56 ms) is shorter than a Delay of 0.15 s: nothing plays then.
            CHECK((energy(two, 0, two.size()) > 10.0) == !(gate == Out::Lfo1 && c.s.delay > 0.1f));
            for (std::size_t k = 0; k < 2; ++k)
            {
                auto w = voice();  // ENV 2 and the other one at their start values
                w.env34[k] = c.t;
                w.envShape[k + 2] = c.s;
                CHECK(through(w, k == 0 ? Out::Env3 : Out::Env4, k == 0 ? In::Env3Gate : In::Env4Gate, gate) == two);
            }
        }
    }

    // Unread, their settings (Vary too) change nothing: bit-identical.
    {
        const auto plain = render(voice(), {});
        auto v = voice();
        for (std::size_t k = 0; k < 2; ++k)
        {
            v.env34[k] = {0.3f, 1.0f, 0.9f, 2.0f};
            v.envShape[k + 2] = {0.2f, 1.0f, 0.5f, 0.5f, 0.5f};
        }
        CHECK(render(v, {}) == plain && render(v, {}, 1.0f, 0.2f) == plain);
        // A cable at Gate alone does not make it run.
        CHECK(render(v, {{In::Env3Gate, Out::Lfo1, 1.0f}}) == plain);
    }

    // The voice ends with ENV 1 and the VCA: a long ENV 3 release does not hold it.
    {
        auto v = voice();
        v.release = 0.02f;
        v.env34[0] = {0.0f, 0.0f, 1.0f, 5.0f};
        const auto x = render(v, {{In::Vcf1Cutoff, Out::Env3, 0.0f}});
        CHECK(energy(x, 24000, x.size()) < 1e-3);
    }

    // Patched in while the key is held: it starts then.
    {
        Engine e;
        e.prepare(SR);
        e.setGain(1.0f);
        auto v = voice();
        v.env34[1] = {0.0f, 0.1f, 0.0f, 0.1f};
        e.setParams(v);
        e.setModParams(ModParams{});
        e.addPin(In::VcaIn, Out::Mvca4, 1.0f);
        e.addPin(In::Mvca4In, Out::Vco1, 1.0f);
        std::vector<float> l(9600);
        e.noteOn(57, 0.8f);
        e.render(l.data(), nullptr, 9600);
        e.addPin(In::Mvca4Cv, Out::Env4, 1.0f);
        e.render(l.data(), nullptr, 9600);
        const double start = energy(l, 0, 1200), end = energy(l, 8400, 9600);
        std::printf("patched in while held: first 25 ms %.2f, last 25 ms %.5f\n", start, end);
        CHECK(start > 5.0 && end < 0.01 * start);
    }

    // The ports, the use test and the modular switch.
    {
        CHECK(inputNames[static_cast<std::size_t>(In::Env3Gate)] == "env3.gate" &&
              inputNames[static_cast<std::size_t>(In::Env4Gate)] == "env4.gate" &&
              inputNames[static_cast<std::size_t>(In::Mvca4In)] == "mvca4.in" &&
              inputNames[static_cast<std::size_t>(In::Mvca4Cv)] == "mvca4.cv" &&
              outputNames[static_cast<std::size_t>(Out::Env3)] == "env3.out" &&
              outputNames[static_cast<std::size_t>(Out::Env4)] == "env4.out" &&
              outputNames[static_cast<std::size_t>(Out::Mvca4)] == "mvca4.out");
        CHECK(normalled[static_cast<std::size_t>(In::Env3Gate)] == Out::KeysGate &&
              normalled[static_cast<std::size_t>(In::Env4Gate)] == Out::KeysGate &&
              normalled[static_cast<std::size_t>(In::Mvca4In)] == noSource &&
              std::count(normalled.begin(), normalled.end(), Out::Env3) == 0 &&
              std::count(normalled.begin(), normalled.end(), Out::Env4) == 0);
        const auto gates = [](const Patch& p)
        {
            int n = 0;
            for (const auto& c : modularCables(p, UseLevels{}))
            {
                n += c.in == In::Env3Gate ? 1 : c.in == In::Env4Gate ? 10 : 0;
            }
            return n;
        };
        Patch p;
        CHECK(!moduleUse(p, UseLevels{}).env34[0] && !moduleUse(p, UseLevels{}).env34[1] && gates(p) == 0);
        CHECK(p.connect(In::Vcf1Res, Out::Env4) && moduleUse(p, UseLevels{}).env34[1] && gates(p) == 10);
    }

    std::printf(failures ? "%d FAILED\n" : "T-S5.53-units: all passed\n", failures);
    return failures ? 1 : 0;
}
