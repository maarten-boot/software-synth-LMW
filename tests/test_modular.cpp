// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.47-modular (unit): modular mode. Switching on turns the default paths that carry sound now into cables and
// leaves the sound bit-identical; a synth input without a cable then reads 0; switching off removes the cables that
// are exactly a default path, giving the patch from before; unused VCOs, mixer inputs at 0, RESONATOR and ADDITIVE
// get no cable; the effect chain keeps its default paths.
#include "dsp/Engine.h"
#include "dsp/Modular.h"
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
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

static std::vector<float> render(Engine& e, int n)
{
    std::vector<float> l(static_cast<size_t>(n));
    e.render(l.data(), nullptr, n);
    return l;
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

static UseLevels levels(const ModParams& m)
{
    UseLevels l;
    l.mix = {m.mixVco[0], m.mixVco[1], m.mixVco[2], m.mixNoise};
    l.mix2 = m.mix2Level;
    l.additiveOn = m.additive.on;
    l.fm6On = m.fm6.on;
    return l;
}

static std::unique_ptr<Engine> make(const ModParams& m, const VoiceParams& p,
                                    const std::function<void(Engine&)>& cables)
{
    auto e = std::make_unique<Engine>();
    e->prepare(SR);
    e->setGain(1.0f);
    e->setParams(p);
    e->setModParams(m);
    if (cables)
    {
        cables(*e);
    }
    return e;
}

static void switchOn(Engine& e, ModParams m)
{
    for (const auto& c : modularCables(e.getPatch(), levels(m)))
    {
        e.addPin(c.in, c.from, c.level);
    }
    m.modular = true;
    e.setModParams(m);
}

static void switchOff(Engine& e, ModParams m)
{
    m.modular = false;
    e.setModParams(m);
    for (const auto in : defaultPathInputs(e.getPatch()))
    {
        e.disconnect(in);
    }
}

static std::vector<float> play(Engine& e)
{
    std::vector<float> all;
    e.noteOn(57, 0.8f);
    for (int b = 0; b < 20; ++b)
    {
        auto x = render(e, 480);
        all.insert(all.end(), x.begin(), x.end());
    }
    e.noteOn(64, 0.5f);
    for (int b = 0; b < 20; ++b)
    {
        auto x = render(e, 480);
        all.insert(all.end(), x.begin(), x.end());
    }
    e.noteOff(57);
    e.noteOff(64);
    for (int b = 0; b < 30; ++b)
    {
        auto x = render(e, 480);
        all.insert(all.end(), x.begin(), x.end());
    }
    return all;
}

static bool samePatch(const Patch& a, const Patch& b)
{
    for (int i = 0; i < numInputs; ++i)
    {
        if (!a.samePins(b, static_cast<In>(i)))
        {
            return false;
        }
    }
    return true;
}

int main()
{
    VoiceParams vp;
    vp.attack = 0.01f;
    vp.decay = 0.1f;
    vp.sustain = 0.7f;
    vp.release = 0.05f;
    vp.waves = {Waveform::Saw, Waveform::Square, Waveform::Triangle};

    struct Case
    {
        const char* name;
        ModParams m;
        std::function<void(Engine&)> cables;
    };

    std::vector<Case> cases;
    cases.push_back({"default", ModParams{}, {}});
    {
        ModParams m;
        m.mixVco = {0.7f, 0.5f, 0.0f};
        m.mixNoise = 0.1f;
        m.fmSemitones = {0.3f, 0.3f, 0.0f};
        m.tremolo = 0.4f;
        m.lfoRate = 5.0f;
        m.lfo2Rate = 3.0f;
        m.envOctaves = 2.0f;
        cases.push_back({"vco2, noise, vibrato, tremolo", m, {}});
    }
    {
        ModParams m;
        m.vcfRouting = VcfRouting::Parallel;
        m.formantMix = 0.5f;
        m.envOctaves = 1.0f;
        m.vcf2EnvOctaves = 1.5f;
        cases.push_back({"parallel, formant", m, {}});
    }
    {
        ModParams m;
        m.mixVco = {1.0f, 0.0f, 0.0f};
        cases.push_back({"a cable already (lfo1 -> vcf1.cutoff)", m, [](Engine& e)
                         {
                             e.addPin(In::Vcf1Cutoff, Out::Lfo1, 0.4f);
                         }});
    }

    for (const auto& c : cases)
    {
        auto a = make(c.m, vp, c.cables), b = make(c.m, vp, c.cables);
        const Patch before = b->getPatch();
        switchOn(*b, c.m);
        CHECK(b->getPatch().modular());
        const auto xa = play(*a), xb = play(*b);
        bool same = xa.size() == xb.size();
        for (std::size_t i = 0; same && i < xa.size(); ++i)
        {
            same = xa[i] == xb[i];
        }
        if (!same)
        {
            std::printf("not bit-identical: %s\n", c.name);
        }
        CHECK(same);
        CHECK(rms(xa) > 0.01);
        switchOff(*b, c.m);
        CHECK(!b->getPatch().modular());
        CHECK(samePatch(before, b->getPatch()));
        const auto xa2 = play(*a), xb2 = play(*b);
        bool same2 = xa2.size() == xb2.size();
        for (std::size_t i = 0; same2 && i < xa2.size(); ++i)
        {
            same2 = xa2[i] == xb2[i];
        }
        CHECK(same2);
    }

    // Choice B b: which paths become cables in the default patch.
    {
        auto e = make(ModParams{}, vp, {});
        const auto v = modularCables(e->getPatch(), levels(ModParams{}));
        const auto has = [&v](In in)
        {
            for (const auto& c : v)
            {
                if (c.in == in)
                {
                    return true;
                }
            }
            return false;
        };
        std::printf("default patch: %zu cables\n", v.size());
        CHECK(has(In::Vco1Pitch) && has(In::Vco1Fm) && has(In::MixIn1) && has(In::Vcf1In) && has(In::VcaIn) &&
              has(In::OutIn));
        CHECK(!has(In::Vco2Pitch) && !has(In::Vco3Fm));  // VCO 2 / 3 not used
        CHECK(!has(In::MixIn2) && !has(In::MixIn4));     // mixer levels at 0
        CHECK(!has(In::Mix2In2) && !has(In::Mix2In3));   // RESONATOR, ADDITIVE not heard
        CHECK(!has(In::AdditivePitch) && !has(In::AdditiveGate));
        CHECK(!has(In::Mix2In4) && !has(In::Fm6Pitch) && !has(In::Fm6Gate));  // S5.50: FM 6 off
        {  // FM 6 on and heard: its three paths become cables
            ModParams f;
            f.fm6.on = true;
            f.mix2Level[3] = 1.0f;
            CHECK(modularCables(e->getPatch(), levels(f)).size() == v.size() + 3);
        }
        for (const auto& c : v)
        {
            CHECK(!isEffectIn(c.in));  // choice F b
        }
        CHECK(v.size() == 16);
    }
    // Parallel: formant.in gets two cables at 50 %.
    {
        ModParams m;
        m.vcfRouting = VcfRouting::Parallel;
        auto e = make(m, vp, {});
        int n = 0;
        for (const auto& c : modularCables(e->getPatch(), levels(m)))
        {
            if (c.in == In::FormantIn)
            {
                ++n;
                CHECK(c.level == 0.5f);
            }
        }
        CHECK(n == 2);
    }
    // Choice C: while on, an input without a cable reads 0 (vca.in removed: silence; no default path comes back).
    {
        ModParams m;
        auto e = make(m, vp, {});
        switchOn(*e, m);
        e->disconnect(In::VcaIn);
        CHECK(!e->getPatch().isPatched(In::VcaIn));
        CHECK(e->getPatch().normals(In::VcaIn).n == 0);
        const auto x = play(*e);
        CHECK(rms(x) == 0.0);
        // The effect chain keeps its default paths (choice F b).
        CHECK(e->getPatch().normals(In::CombIn).n == 1 && e->getPatch().normals(In::CombIn).s[0].source == Out::OutOut);
        CHECK(e->getPatch().normals(In::MainIn).n == 1);
    }
    // Choice D: a cable that differs from the default path stays when switched off.
    {
        ModParams m;
        auto e = make(m, vp, {});
        switchOn(*e, m);
        e->addPin(In::Vcf1Cutoff, Out::Lfo2, 0.3f);  // env2 -> vcf1.cutoff plus lfo2: not the default
        switchOff(*e, m);
        CHECK(e->getPatch().pinCount(In::Vcf1Cutoff) == 2);
        CHECK(!e->getPatch().isPatched(In::VcaIn));  // back on its default path
    }

    if (failures == 0)
    {
        std::printf("test_modular: all passed\n");
    }
    return failures == 0 ? 0 : 1;
}
