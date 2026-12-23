// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.47 (Phase 90): modular mode. Which modules run now (shared with the engine), the default paths that
// become cables when it is switched on (only those that carry sound now, choice B b), and the inputs whose cables
// are exactly their default path (removed again when it is switched off). Pure C++, no JUCE, no allocation in
// moduleUse (the engine calls it on the audio thread).
#pragma once
#include "dsp/Patch.h"
#include <array>
#include <vector>

namespace lmw::dsp
{

// The levels that decide whether a module runs: mix.vco1..3 and mix.noise, mix2.level1..4, additive.on, fm6.on.
struct UseLevels
{
    std::array<float, 4> mix{1.0f, 0.0f, 0.0f, 0.0f};
    std::array<float, 4> mix2{1.0f, 0.0f, 0.0f, 0.0f};
    bool additiveOn = false, fm6On = false;
};

struct ModuleUse
{
    std::array<bool, numVcos> vco{true, false, false};
    bool res = false, additive = false, fm6 = false;
    std::array<bool, 2> env34{};  // Spec S5.53: ENV 3, ENV 4
    bool vca2 = false;            // Spec S5.54
};

namespace detail
{
inline bool feedsAnyInput(const Patch& p, Out o) noexcept
{
    for (int i = 0; i < numInputs; ++i)
    {
        for (int k = 0; k < p.pinCount(static_cast<In>(i)); ++k)
        {
            if (p.pin(static_cast<In>(i), k).source == static_cast<std::int8_t>(o))
            {
                return true;
            }
        }
    }
    return false;
}
}

// Spec S5.10, S5.38, S5.44: a VCO runs when a mixer input with its level above 0, or any other input, reads it;
// RESONATOR when MIX 2 Level 2 is above 0 and in 2 reads only it, or res.out is patched; ADDITIVE likewise (in 3),
// and only while On; FM 6 (S5.50) as ADDITIVE, at in 4. ENV 3 / 4 (S5.53) while a cable reads them;
// VCA 2 (S5.54) while a cable reads it and one is at its In, ENV 3 then too while it is the CV's normal connection.
inline ModuleUse moduleUse(const Patch& patch, const UseLevels& l) noexcept
{
    ModuleUse u;
    u.res = (l.mix2[1] > 0.0f && patch.onlySource(In::Mix2In2, Out::Res)) || detail::feedsAnyInput(patch, Out::Res);
    u.additive = l.additiveOn && ((l.mix2[2] > 0.0f && patch.onlySource(In::Mix2In3, Out::Additive)) ||
                                  detail::feedsAnyInput(patch, Out::Additive));
    u.fm6 = l.fm6On &&
            ((l.mix2[3] > 0.0f && patch.onlySource(In::Mix2In4, Out::Fm6)) || detail::feedsAnyInput(patch, Out::Fm6));
    u.vca2 = patch.isPatched(In::Vca2In) && detail::feedsAnyInput(patch, Out::Vca2);
    u.env34 = {detail::feedsAnyInput(patch, Out::Env3) || (u.vca2 && patch.onlySource(In::Vca2Cv, Out::Env3)),
               detail::feedsAnyInput(patch, Out::Env4)};
    u.vco.fill(false);
    for (int i = 0; i < numInputs; ++i)
    {
        const auto in = static_cast<In>(i);
        const int mixIndex = i - static_cast<int>(In::MixIn1);
        if (mixIndex >= 0 && mixIndex < 4 && !(l.mix[static_cast<std::size_t>(mixIndex)] > 0.0f))
        {
            continue;
        }
        const int n = patch.pinCount(in);
        for (int k = 0; k < (n == 0 ? 1 : n); ++k)
        {  // every source the input reads
            const Out src = n == 0 ? patch.normalSource(in) : static_cast<Out>(patch.pin(in, k).source);
            const int vco = static_cast<int>(src) - static_cast<int>(Out::Vco1);
            if (vco >= 0 && vco < numVcos)
            {
                u.vco[static_cast<std::size_t>(vco)] = true;
            }
        }
    }
    return u;
}

struct ModularCable
{
    In in;
    Out from;
    float level;
};

// Switching on (choice B b): the default paths of the synth inputs without a cable that carry sound now. Left out:
// a path into a MIX / MIX 2 input whose level is 0, and a path from or to a module that does not run (VCO, RESONATOR,
// ADDITIVE, FM 6). `p` is the patch as it plays now (not modular).
inline std::vector<ModularCable> modularCables(const Patch& p, const UseLevels& l)
{
    std::vector<ModularCable> v;
    if (p.modular())
    {
        return v;
    }
    const auto use = moduleUse(p, l);
    const auto vcoRuns = [&use](int n)
    {
        return use.vco[static_cast<std::size_t>(n)];
    };
    for (int i = 0; i < numInputs; ++i)
    {
        const auto in = static_cast<In>(i);
        if (isEffectIn(in) || p.isPatched(in))
        {
            continue;
        }
        const int mixIndex = i - static_cast<int>(In::MixIn1), mix2Index = i - static_cast<int>(In::Mix2In1);
        if (mixIndex >= 0 && mixIndex < 4 && !(l.mix[static_cast<std::size_t>(mixIndex)] > 0.0f))
        {
            continue;
        }
        if (mix2Index >= 0 && mix2Index < 4 && !(l.mix2[static_cast<std::size_t>(mix2Index)] > 0.0f))
        {
            continue;
        }
        bool targetRuns = true;
        for (int n = 0; n < numVcos; ++n)
        {
            if ((in == vcoPitchIn(n) || in == vcoFmIn(n) || in == vcoPmIn(n) || in == vcoShapeIn(n)) && !vcoRuns(n))
            {
                targetRuns = false;
            }
        }
        if ((in == In::AdditivePitch || in == In::AdditiveFm || in == In::AdditiveGate) && !use.additive)
        {
            targetRuns = false;
        }
        if (in >= In::Fm6Pitch && in <= In::Fm6Index && !use.fm6)
        {
            targetRuns = false;
        }
        if ((in == In::Env3Gate && !use.env34[0]) || (in == In::Env4Gate && !use.env34[1]))
        {
            targetRuns = false;  // S5.53
        }
        if (in >= In::Vca2In && in <= In::Vca2Vel && !use.vca2)
        {
            targetRuns = false;  // S5.54
        }
        if (in == In::ResIn && !use.res)
        {
            targetRuns = false;
        }
        if (!targetRuns)
        {
            continue;
        }
        const auto ns = p.normals(in);
        for (int k = 0; k < ns.n; ++k)
        {
            const auto& nm = ns.s[static_cast<std::size_t>(k)];
            if (nm.source == noSource)
            {
                continue;
            }
            const int vco = static_cast<int>(nm.source) - static_cast<int>(Out::Vco1);
            if (vco >= 0 && vco < numVcos && !vcoRuns(vco))
            {
                continue;
            }
            if ((nm.source == Out::Res && !use.res) || (nm.source == Out::Additive && !use.additive) ||
                (nm.source == Out::Fm6 && !use.fm6))
            {
                continue;
            }
            v.push_back({in, nm.source, nm.level});
        }
    }
    return v;
}

// Switching off (choice D a): the synth inputs whose cables are exactly their default path (the same sources at the
// same levels, nothing else); removing them gives the default path back, so the sound stays the same.
inline std::vector<In> defaultPathInputs(const Patch& p)
{
    std::vector<In> v;
    for (int i = 0; i < numInputs; ++i)
    {
        const auto in = static_cast<In>(i);
        if (isEffectIn(in) || !p.isPatched(in))
        {
            continue;
        }
        const auto ns = normals(in, p.routing(), p.effectOrderIndex(), false);
        if (ns.n == 0 || ns.n != p.pinCount(in))
        {
            continue;
        }
        bool same = true;
        for (int k = 0; k < ns.n; ++k)
        {
            const auto& nm = ns.s[static_cast<std::size_t>(k)];
            same = same && p.hasPin(in, nm.source) && p.level(in, nm.source) == nm.level;
        }
        if (same)
        {
            v.push_back(in);
        }
    }
    return v;
}

}  // namespace lmw::dsp
