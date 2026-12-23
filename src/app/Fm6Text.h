// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.50 (Phase 109): what FM 6's settings beside its panel do, in plain words — one text for the tooltips of the
// FM 6 tab (Phase 110), /modules and docs/Modules.md. "#" stands for the operator, 1 to 6.
#pragma once
#include <array>

namespace lmw::app
{
struct Fm6Text
{
    const char* id;
    const char* label;
    const char* tip;
};

inline constexpr std::array<Fm6Text, 15> fm6Texts{
    {{"fm6.attackcurve", "Attack curve",
      "Attack curve for all six operators: 0 straight; + fast at first, then slow; - slow at first, then fast"},
     {"fm6.decaycurve", "Decay curve",
      "Decay curve for all six operators: 0 straight; + fast at first, then slow; - slow at first, then fast"},
     {"fm6.releasecurve", "Release curve",
      "Release curve for all six operators: 0 straight; + fast at first, then slow; - slow at first, then fast"},
     {"fm6.ratio#", "Ratio",
      "The operator's pitch as a multiple of the key's. Whole numbers sound harmonic, 3.5 or Fine away from 0 like bells and metal"},
     {"fm6.fine#", "Fine",
      "Added to Ratio: a little (0.002) beats slowly against the others, more makes the sound inharmonic"},
     {"fm6.fixed#", "Fixed",
      "On: the operator stays at its Frequency whatever key is played (drums, breath, clicks). Off: it follows the key at its Ratio"},
     {"fm6.freq#", "Frequency", "The operator's pitch while Fixed is On"},
     {"fm6.level#", "Level",
      "On a carrier how loud it is; on a modulator how strongly it bends the operators it feeds: the brightness (100 % = index 10; high keys get less, against aliasing)"},
     {"fm6.delay#", "Delay", "The wait from the key to the start of the operator's envelope"},
     {"fm6.attack#", "Attack", "The time from the operator's start to its full level"},
     {"fm6.decay#", "Decay", "The time from full level down to Sustain; on a modulator the sound mellows in this time"},
     {"fm6.sustain#", "Sustain", "The part of its level the operator holds while the key stays down"},
     {"fm6.release#", "Release",
      "The time from the key let go to silence. ENV 1 closes the VCA, so set its Release at least as long"},
     {"fm6.velocity#", "Velocity",
      "How much soft notes lower the operator's level: on a carrier softer, on a modulator darker"},
     {"fm6.keyscale#", "Key scale",
      "Its level per octave from C4: at -100 % half an octave up and double an octave down, + the other way. A little - on modulators keeps high notes from getting harsh"}}};
}  // namespace lmw::app
