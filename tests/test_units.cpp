// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.54-vca2 (unit): VCA 2 has the gain law of VCA (Initial, CV, Tremolo, Velocity), ENV 3 opens it unpatched, it
// runs only between two cables. T-S5.53-units: ENV 3 / ENV 4 exactly as ENV 2 (times, curves, Delay, the gate from the
// keys or another signal); while nothing reads them their settings change nothing; one patched in while a key is held
// starts then; their Gate is normalled to the keys, and the modular switch leaves the unused ones out.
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
static std::vector<float> render(const VoiceParams& v, const Pins& pins, const ModParams& mod = {})
{
    Engine e;
    e.prepare(SR);
    e.setGain(1.0f);
    e.setParams(v);
    ModParams m = mod;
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
    // VCA 2 = VCA. The voice's own VCA is held open (Initial 1, Velocity 0); VCA 2 takes MVCA 1 (VCO 1 unscaled), so
    // both see VCO 1 equally late, and gets VCA's signals.
    {
        const Pins one{{In::VcaIn, Out::Vca2, 1.0f}, {In::Vca2In, Out::Mvca1, 1.0f}, {In::Mvca1In, Out::Vco1, 1.0f}};
        const auto open = [](float initial, float tremolo, float velocity)
        {
            ModParams m;
            m.vcaInitial = 1.0f;
            m.vcaVelocity = 0.0f;
            m.vca2Initial = initial;
            m.vca2Tremolo = tremolo;
            m.vca2Velocity = velocity;
            m.lfo2Rate = 7.0f;
            return m;
        };
        const auto law = [](float initial, float tremolo, float velocity)
        {
            ModParams m;
            m.vcaInitial = initial;
            m.tremolo = tremolo;
            m.vcaVelocity = velocity;
            m.lfo2Rate = 7.0f;
            return m;
        };
        auto v = voice();
        v.env34[0] = {0.05f, 0.1f, 0.4f, 0.1f};
        for (const auto& [initial, tremolo, velocity] : {std::tuple{0.0f, 0.0f, 0.0f},
                                                         {0.3f, 0.0f, 0.0f},
                                                         {0.0f, 0.8f, 0.0f},
                                                         {0.0f, 0.0f, 1.0f},
                                                         {0.2f, 0.5f, 0.5f}})
        {
            const auto two = render(v, one, open(initial, tremolo, velocity));
            const auto main =
                render(v, {{In::VcaIn, Out::Mvca1, 1.0f}, {In::Mvca1In, Out::Vco1, 1.0f}, {In::VcaCv, Out::Env3, 1.0f}},
                       law(initial, tremolo, velocity));
            float far = 0.0f;
            for (std::size_t i = 0; i < 19200; ++i)
            {  // while the key is held (the voices end differently)
                far = std::max(far, std::fabs(two[i] - main[i]));
            }
            CHECK(energy(two, 0, 19200) > 10.0 && far < 1e-5f);
        }
        // In without a cable: silence. Out read by nothing: not a bit changes.
        CHECK(energy(render(v, {{In::VcaIn, Out::Vca2, 1.0f}}, open(1.0f, 0.0f, 0.0f)), 0, 28800) == 0.0);
        CHECK(render(v, {{In::Vca2In, Out::Vco1, 1.0f}}, open(0.5f, 0.5f, 0.5f)) ==
              render(v, {}, open(0.0f, 0.0f, 0.0f)));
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
        CHECK(render(v, {}) == plain);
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
        e.addPin(In::VcaIn, Out::Mvca3, 1.0f);
        e.addPin(In::Mvca3In, Out::Vco1, 1.0f);
        std::vector<float> l(9600);
        e.noteOn(57, 0.8f);
        e.render(l.data(), nullptr, 9600);
        e.addPin(In::Mvca3Cv, Out::Env4, 1.0f);
        e.render(l.data(), nullptr, 9600);
        const double start = energy(l, 0, 1200), end = energy(l, 8400, 9600);
        std::printf("patched in while held: first 25 ms %.2f, last 25 ms %.5f\n", start, end);
        CHECK(start > 5.0 && end < 0.01 * start);
    }

    // The ports, the use test and the modular switch.
    {
        CHECK(inputNames[static_cast<std::size_t>(In::Env3Gate)] == "env3.gate" &&
              inputNames[static_cast<std::size_t>(In::Env4Gate)] == "env4.gate" &&
              inputNames[static_cast<std::size_t>(In::Vca2In)] == "vca2.in" &&
              inputNames[static_cast<std::size_t>(In::Vca2Vel)] == "vca2.vel" &&
              outputNames[static_cast<std::size_t>(Out::Env3)] == "env3.out" &&
              outputNames[static_cast<std::size_t>(Out::Env4)] == "env4.out" &&
              outputNames[static_cast<std::size_t>(Out::Vca2)] == "vca2.out");
        CHECK(normalled[static_cast<std::size_t>(In::Env3Gate)] == Out::KeysGate &&
              normalled[static_cast<std::size_t>(In::Env4Gate)] == Out::KeysGate &&
              normalled[static_cast<std::size_t>(In::Vca2In)] == noSource &&
              normalled[static_cast<std::size_t>(In::Vca2Cv)] == Out::Env3 &&
              normalled[static_cast<std::size_t>(In::Vca2Mod)] == Out::Lfo2 &&
              normalled[static_cast<std::size_t>(In::Vca2Vel)] == Out::KeysVel &&
              std::count(normalled.begin(), normalled.end(), Out::Vca2) == 0 &&
              std::count(normalled.begin(), normalled.end(), Out::Env3) == 1 &&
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
        // VCA 2 runs, and ENV 3 with it, once a cable is at its In and one from its Out.
        Patch q;
        CHECK(q.connect(In::Vca2In, Out::Vco1) && !moduleUse(q, UseLevels{}).vca2 && gates(q) == 0);
        CHECK(q.connect(In::Mix2In2, Out::Vca2) && moduleUse(q, UseLevels{}).vca2 &&
              moduleUse(q, UseLevels{}).env34[0] && gates(q) == 1);
        int cables = 0;
        for (const auto& c : modularCables(q, UseLevels{}))
        {
            cables += c.in >= In::Vca2In && c.in <= In::Vca2Vel ? 1 : 0;
        }
        CHECK(cables == 3);  // CV, Mod, Vel; In has its cable
        CHECK(q.connect(In::Vca2Cv, Out::Env2) && !moduleUse(q, UseLevels{}).env34[0] && gates(q) == 0);
    }

    std::printf(failures ? "%d FAILED\n" : "T-S5.53-units: all passed\n", failures);
    return failures ? 1 : 0;
}
