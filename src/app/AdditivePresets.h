// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.44 (choice K a): ADDITIVE module presets — the values they set, as the parameters' texts (times in seconds,
// levels 0..1); anything left out goes to its Init value. Used by the Additive tab's Presets and the instruments
// (S7.7). Pure C++ (no JUCE).
#pragma once
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lmw::additive
{

struct Preset
{
    const char* name;
    std::vector<std::pair<std::string, std::string>> values;
};

// Spec S5.44 (K): Init, Recorder, Flute (Phase 77); Pan flute, Ocarina, Organ-like, Bell-like with the macros (Phase
// 78); Clarinet (user 2026-12-13); Trumpet, French horn, Trombone, Oboe, Shakuhachi, Bansuri, Duduk (L61, Phase 81);
// Koto, Kalimba, Erhu (L61, Phase 82); Gamelan bar, Steel pan, Vibraphone with Custom ratios, Kalimba retuned (Phase
// 84). Values as the parameters' texts (times in seconds, levels 0..1).
inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = []
    {
        using V = std::vector<std::pair<std::string, std::string>>;
        const auto rowOf = [](const char* key, std::initializer_list<const char*> values)
        {
            V v;
            int k = 1;
            for (const auto* x : values)
            {
                v.emplace_back(std::string("additive.") + key + std::to_string(k++), x);
            }
            return v;
        };
        const auto join = [](std::initializer_list<V> parts)
        {
            V v;
            for (const auto& p : parts)
            {
                v.insert(v.end(), p.begin(), p.end());
            }
            return v;
        };
        std::vector<Preset> l;
        l.push_back({"Init", {}});
        // Recorder: strong fundamental, weak even harmonics, a quick attack, the upper sines a little later and
        // shorter.
        l.push_back({"Recorder",
                     join({{{"additive.set", "Harmonic"},
                            {"additive.lforate", "5"},
                            {"additive.attackcurve", "0.4"},
                            {"additive.decaycurve", "0"},
                            {"additive.releasecurve", "-0.3"},
                            {"additive.breath", "0.15"},
                            {"additive.breathtone", "2"},
                            {"additive.breathwidth", "2"},
                            {"additive.breathattack", "0.01"},
                            {"additive.breathdecay", "0.08"},
                            {"additive.breathsustain", "0.25"},
                            {"additive.breathrelease", "0.05"}},  // Phase 80: the air in Breath
                           rowOf("level", {"1", "0.12", "0.3", "0.05", "0.1", "0.03", "0.04", "0", "0"}),
                           rowOf("delay", {"0", "0.005", "0.01", "0.015", "0.02", "0.025", "0.03", "0", "0"}),
                           rowOf("attack", {"0.03", "0.025", "0.02", "0.02", "0.02", "0.02", "0.02", "0.01", "0.01"}),
                           rowOf("decay", {"0.1", "0.08", "0.06", "0.05", "0.05", "0.05", "0.05", "0.3", "0.3"}),
                           rowOf("sustain", {"1", "0.6", "0.7", "0.5", "0.5", "0.4", "0.4", "1", "1"}),
                           rowOf("release", {"0.08", "0.06", "0.05", "0.05", "0.04", "0.04", "0.04", "0.3", "0.3"}),
                           rowOf("lfodepth", {"0", "0", "0.1", "0", "0.15", "0", "0.2", "0", "0"}),
                           rowOf("lfodelay", {"0", "0", "0.4", "0", "0.4", "0", "0.4", "0", "0"})})});
        // Flute: softer attack, more 2nd harmonic, the overtones swell in later and breathe with the LFO.
        l.push_back(
            {"Flute", join({{{"additive.set", "Harmonic"},
                             {"additive.lforate", "4.5"},
                             {"additive.attackcurve", "0.6"},
                             {"additive.decaycurve", "0"},
                             {"additive.releasecurve", "-0.4"},
                             {"additive.breath", "0.22"},
                             {"additive.breathtone", "1.5"},
                             {"additive.breathwidth", "1.5"},
                             {"additive.breathattack", "0.03"},
                             {"additive.breathdecay", "0.2"},
                             {"additive.breathsustain", "0.35"},
                             {"additive.breathrelease", "0.1"}},  // Phase 80: airier than the recorder
                            rowOf("level", {"1", "0.45", "0.2", "0.12", "0.06", "0.04", "0.02", "0.01", "0"}),
                            rowOf("delay", {"0", "0.01", "0.02", "0.03", "0.04", "0.05", "0.06", "0.07", "0"}),
                            rowOf("attack", {"0.08", "0.1", "0.12", "0.14", "0.16", "0.18", "0.2", "0.2", "0.01"}),
                            rowOf("decay", {"0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.3"}),
                            rowOf("sustain", {"1", "0.8", "0.7", "0.6", "0.5", "0.5", "0.4", "0.4", "1"}),
                            rowOf("release", {"0.15", "0.12", "0.1", "0.1", "0.08", "0.08", "0.06", "0.06", "0.3"}),
                            rowOf("lfodepth", {"0", "0.15", "0.2", "0.25", "0.3", "0.3", "0.3", "0.3", "0"}),
                            rowOf("lfodelay", {"0", "0.6", "0.6", "0.6", "0.6", "0.6", "0.6", "0.6", "0"})})});
        // Pan flute: a stopped pipe, so the odd harmonics (Odd set), a strong chiff at each note, a slow delayed
        // vibrato.
        l.push_back({"Pan flute",
                     join({{{"additive.set", "Odd"},
                            {"additive.lforate", "4"},
                            {"additive.attackcurve", "0.5"},
                            {"additive.releasecurve", "-0.4"},
                            {"additive.spread", "0.2"},
                            {"additive.chiff", "0.6"},
                            {"additive.keytilt", "-0.2"},
                            {"additive.velocity", "0.4"},
                            {"additive.vary", "0.2"},
                            {"additive.vibdepth", "0.12"},
                            {"additive.vibdelay", "0.5"},
                            {"additive.vibrate", "5"},
                            {"additive.breath", "0.28"},
                            {"additive.breathtone", "1"},
                            {"additive.breathwidth", "1.2"},
                            {"additive.breathattack", "0.01"},
                            {"additive.breathdecay", "0.15"},
                            {"additive.breathsustain", "0.3"},
                            {"additive.breathrelease", "0.1"}},  // Phase 80: much air
                           rowOf("level", {"1", "0.22", "0.08", "0.03", "0", "0", "0", "0", "0"}),
                           rowOf("attack", {"0.05", "0.04", "0.03", "0.03", "0.01", "0.01", "0.01", "0.01", "0.01"}),
                           rowOf("decay", {"0.2", "0.15", "0.1", "0.1", "0.3", "0.3", "0.3", "0.3", "0.3"}),
                           rowOf("sustain", {"1", "0.6", "0.5", "0.4", "1", "1", "1", "1", "1"}),
                           rowOf("release", {"0.2", "0.12", "0.08", "0.06", "0.3", "0.3", "0.3", "0.3", "0.3"}),
                           rowOf("lfodepth", {"0", "0.2", "0.25", "0.3", "0", "0", "0", "0", "0"}),
                           rowOf("lfodelay", {"0", "0.5", "0.5", "0.5", "0", "0", "0", "0", "0"})})});
        // Ocarina: almost a pure sine (a vessel), faint 2nd and 3rd; a soft chiff, a gentle vibrato; darker higher up.
        l.push_back(
            {"Ocarina", join({{{"additive.set", "Harmonic"},
                               {"additive.lforate", "5"},
                               {"additive.attackcurve", "0.5"},
                               {"additive.releasecurve", "-0.3"},
                               {"additive.chiff", "0.25"},
                               {"additive.keytilt", "-0.3"},
                               {"additive.velocity", "0.3"},
                               {"additive.vary", "0.15"},
                               {"additive.vibdepth", "0.15"},
                               {"additive.vibdelay", "0.4"},
                               {"additive.vibrate", "5.5"},
                               {"additive.breath", "0.08"},
                               {"additive.breathtone", "1"},
                               {"additive.breathwidth", "3"},
                               {"additive.breathattack", "0.01"},
                               {"additive.breathdecay", "0.1"},
                               {"additive.breathsustain", "0.2"},
                               {"additive.breathrelease", "0.08"}},  // Phase 80: a little air
                              rowOf("level", {"1", "0.06", "0.04", "0.01", "0", "0", "0", "0", "0"}),
                              rowOf("attack", {"0.04", "0.03", "0.03", "0.03", "0.01", "0.01", "0.01", "0.01", "0.01"}),
                              rowOf("decay", {"0.1", "0.1", "0.1", "0.1", "0.3", "0.3", "0.3", "0.3", "0.3"}),
                              rowOf("sustain", {"1", "0.8", "0.7", "0.6", "1", "1", "1", "1", "1"}),
                              rowOf("release", {"0.1", "0.08", "0.06", "0.06", "0.3", "0.3", "0.3", "0.3", "0.3"})})});
        // Clarinet (user 2026-12-13): a cylindrical bore, so the odd harmonics (Odd set: 1, 3, 5 ...), the upper ones
        // a little later and quicker to fade; a small chiff (tongue), soft notes darker, higher notes purer; no
        // vibrato.
        l.push_back({"Clarinet",
                     join({{{"additive.set", "Odd"},
                            {"additive.lforate", "4"},
                            {"additive.attackcurve", "0.3"},
                            {"additive.releasecurve", "-0.3"},
                            {"additive.spread", "0.15"},
                            {"additive.chiff", "0.15"},
                            {"additive.keytilt", "-0.3"},
                            {"additive.velocity", "0.5"},
                            {"additive.vary", "0.15"},
                            {"additive.fill", "0.25"}},  // Phase 80: Fill, the reed's upper odd harmonics
                           rowOf("level", {"1", "0.6", "0.35", "0.22", "0.14", "0.09", "0.06", "0.04", "0.025"}),
                           rowOf("attack", {"0.03", "0.035", "0.04", "0.04", "0.045", "0.05", "0.05", "0.05", "0.05"}),
                           rowOf("decay", {"0.15", "0.15", "0.15", "0.15", "0.15", "0.15", "0.15", "0.15", "0.15"}),
                           rowOf("sustain", {"1", "0.85", "0.8", "0.75", "0.7", "0.65", "0.6", "0.55", "0.5"}),
                           rowOf("release", {"0.1", "0.08", "0.07", "0.06", "0.05", "0.05", "0.04", "0.04", "0.04"}),
                           rowOf("lfodepth", {"0", "0", "0.08", "0", "0.1", "0", "0.12", "0", "0"}),
                           rowOf("lfodelay", {"0", "0", "0.5", "0", "0.5", "0", "0.5", "0", "0"})})});
        // Organ-like: the Organ set's drawbars 16', 8', 4', 2 2/3', 2' (a "full" registration), instant on and off, a
        // short key click (Chiff), no LFO.
        l.push_back(
            {"Organ-like",
             join({{{"additive.set", "Organ"},
                    {"additive.chiff", "0.15"},
                    {"additive.fill", "0.2"}},  // Phase 80: Fill, the pipes' brightness
                   rowOf("level", {"0.8", "0", "1", "0.8", "0.5", "0.5", "0", "0", "0.3"}),
                   rowOf("attack", {"0.005", "0.005", "0.005", "0.005", "0.005", "0.005", "0.005", "0.005", "0.005"}),
                   rowOf("decay", {"0.1", "0.1", "0.1", "0.1", "0.1", "0.1", "0.1", "0.1", "0.1"}),
                   rowOf("release", {"0.04", "0.04", "0.04", "0.04", "0.04", "0.04", "0.04", "0.04", "0.04"})})});
        // Bell-like: the Bell set, struck (no sustain), the higher partials die sooner; velocity brightens.
        l.push_back(
            {"Bell-like",
             join({{{"additive.set", "Bell"},
                    {"additive.decaycurve", "0.7"},
                    {"additive.releasecurve", "0.5"},
                    {"additive.velocity", "0.6"},
                    {"additive.vary", "0.2"}},
                   rowOf("level", {"0.6", "1", "0.5", "0.35", "0.6", "0.3", "0.25", "0.2", "0.15"}),
                   rowOf("attack", {"0.002", "0.002", "0.002", "0.002", "0.001", "0.001", "0.001", "0.001", "0.001"}),
                   rowOf("decay", {"4.5", "3.5", "2.5", "2", "1.6", "1.2", "1", "0.8", "0.5"}),
                   rowOf("sustain", {"0", "0", "0", "0", "0", "0", "0", "0", "0"}),
                   rowOf("release", {"3", "2.5", "2", "1.5", "1.2", "1", "0.8", "0.6", "0.4"})})});
        // Spec S5.44 (L61, Phase 81): brass — all harmonics, the upper ones come in later (Spread, longer attacks up
        // the row), hard notes brighter and quicker (Velocity), Fill for the brassy top; a short tongue (Chiff), a late
        // gentle vibrato.
        l.push_back(
            {"Trumpet",
             join({{{"additive.set", "Harmonic"},
                    {"additive.lforate", "5"},
                    {"additive.attackcurve", "0.4"},
                    {"additive.releasecurve", "-0.3"},
                    {"additive.spread", "0.35"},
                    {"additive.chiff", "0.12"},
                    {"additive.keytilt", "-0.1"},
                    {"additive.velocity", "0.8"},
                    {"additive.vary", "0.12"},
                    {"additive.vibdepth", "0.08"},
                    {"additive.vibdelay", "0.6"},
                    {"additive.vibrate", "5.5"},
                    {"additive.fill", "0.6"}},
                   rowOf("level", {"0.8", "1", "0.9", "0.75", "0.6", "0.5", "0.4", "0.32", "0.25"}),
                   rowOf("attack", {"0.03", "0.035", "0.04", "0.045", "0.05", "0.055", "0.06", "0.065", "0.07"}),
                   rowOf("decay", {"0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2"}),
                   rowOf("sustain", {"1", "0.95", "0.9", "0.85", "0.8", "0.75", "0.7", "0.65", "0.6"}),
                   rowOf("release", {"0.1", "0.09", "0.08", "0.07", "0.06", "0.06", "0.05", "0.05", "0.05"})})});
        // French horn: darker and rounder (the hand in the bell), a softer and slower attack, little Fill.
        l.push_back({"French horn",
                     join({{{"additive.set", "Harmonic"},
                            {"additive.lforate", "5"},
                            {"additive.attackcurve", "0.5"},
                            {"additive.releasecurve", "-0.3"},
                            {"additive.spread", "0.3"},
                            {"additive.chiff", "0.06"},
                            {"additive.keytilt", "-0.2"},
                            {"additive.velocity", "0.7"},
                            {"additive.vary", "0.1"},
                            {"additive.vibdepth", "0.05"},
                            {"additive.vibdelay", "0.7"},
                            {"additive.vibrate", "5"},
                            {"additive.fill", "0.1"}},
                           rowOf("level", {"1", "0.7", "0.45", "0.3", "0.2", "0.13", "0.08", "0.05", "0.03"}),
                           rowOf("attack", {"0.06", "0.065", "0.07", "0.08", "0.09", "0.1", "0.1", "0.1", "0.1"}),
                           rowOf("decay", {"0.3", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3"}),
                           rowOf("sustain", {"1", "0.95", "0.9", "0.85", "0.8", "0.75", "0.7", "0.65", "0.6"}),
                           rowOf("release", {"0.15", "0.13", "0.12", "0.1", "0.1", "0.09", "0.08", "0.08", "0.08"})})});
        // Trombone: between the two — rich, brassy when hard (Velocity, Fill), a slower vibrato.
        l.push_back(
            {"Trombone",
             join({{{"additive.set", "Harmonic"},
                    {"additive.lforate", "5"},
                    {"additive.attackcurve", "0.4"},
                    {"additive.releasecurve", "-0.3"},
                    {"additive.spread", "0.4"},
                    {"additive.chiff", "0.1"},
                    {"additive.keytilt", "-0.15"},
                    {"additive.velocity", "0.8"},
                    {"additive.vary", "0.12"},
                    {"additive.vibdepth", "0.06"},
                    {"additive.vibdelay", "0.7"},
                    {"additive.vibrate", "4.5"},
                    {"additive.fill", "0.35"}},
                   rowOf("level", {"1", "0.85", "0.7", "0.55", "0.42", "0.32", "0.24", "0.17", "0.12"}),
                   rowOf("attack", {"0.04", "0.045", "0.05", "0.055", "0.06", "0.07", "0.075", "0.08", "0.085"}),
                   rowOf("decay", {"0.25", "0.25", "0.25", "0.25", "0.25", "0.25", "0.25", "0.25", "0.25"}),
                   rowOf("sustain", {"1", "0.95", "0.9", "0.85", "0.8", "0.75", "0.7", "0.65", "0.6"}),
                   rowOf("release", {"0.12", "0.11", "0.1", "0.09", "0.08", "0.07", "0.07", "0.06", "0.06"})})});
        // Oboe: a double reed in a conical bore — the 2nd to 4th harmonics stronger than the fundamental (nasal), Fill
        // for the reed's top, a small chiff, a delayed vibrato.
        l.push_back(
            {"Oboe",
             join({{{"additive.set", "Harmonic"},
                    {"additive.lforate", "5"},
                    {"additive.attackcurve", "0.3"},
                    {"additive.releasecurve", "-0.3"},
                    {"additive.spread", "0.1"},
                    {"additive.chiff", "0.15"},
                    {"additive.keytilt", "-0.2"},
                    {"additive.velocity", "0.5"},
                    {"additive.vary", "0.12"},
                    {"additive.vibdepth", "0.1"},
                    {"additive.vibdelay", "0.4"},
                    {"additive.vibrate", "5"},
                    {"additive.fill", "0.4"}},
                   rowOf("level", {"0.55", "1", "0.9", "0.7", "0.5", "0.38", "0.3", "0.2", "0.15"}),
                   rowOf("attack", {"0.03", "0.03", "0.03", "0.035", "0.035", "0.04", "0.04", "0.04", "0.04"}),
                   rowOf("decay", {"0.15", "0.15", "0.15", "0.15", "0.15", "0.15", "0.15", "0.15", "0.15"}),
                   rowOf("sustain", {"1", "0.9", "0.85", "0.8", "0.75", "0.7", "0.65", "0.6", "0.55"}),
                   rowOf("release", {"0.08", "0.07", "0.06", "0.06", "0.05", "0.05", "0.04", "0.04", "0.04"})})});
        // Shakuhachi: an end-blown bamboo flute — strong fundamental, few overtones, much breath, a hard chiff, a wide
        // delayed vibrato, notes differ (Vary).
        l.push_back({"Shakuhachi",
                     join({{{"additive.set", "Harmonic"},
                            {"additive.lforate", "4"},
                            {"additive.attackcurve", "0.5"},
                            {"additive.releasecurve", "-0.4"},
                            {"additive.spread", "0.15"},
                            {"additive.chiff", "0.35"},
                            {"additive.keytilt", "-0.2"},
                            {"additive.velocity", "0.5"},
                            {"additive.vary", "0.25"},
                            {"additive.vibdepth", "0.18"},
                            {"additive.vibdelay", "0.5"},
                            {"additive.vibrate", "5"},
                            {"additive.breath", "0.35"},
                            {"additive.breathtone", "1.5"},
                            {"additive.breathwidth", "1"},
                            {"additive.breathattack", "0.02"},
                            {"additive.breathdecay", "0.25"},
                            {"additive.breathsustain", "0.4"},
                            {"additive.breathrelease", "0.15"}},
                           rowOf("level", {"1", "0.3", "0.14", "0.06", "0.03", "0", "0", "0", "0"}),
                           rowOf("attack", {"0.1", "0.1", "0.12", "0.14", "0.15", "0.01", "0.01", "0.01", "0.01"}),
                           rowOf("decay", {"0.3", "0.25", "0.2", "0.2", "0.2", "0.3", "0.3", "0.3", "0.3"}),
                           rowOf("sustain", {"1", "0.7", "0.6", "0.5", "0.4", "1", "1", "1", "1"}),
                           rowOf("release", {"0.25", "0.2", "0.15", "0.12", "0.1", "0.3", "0.3", "0.3", "0.3"}),
                           rowOf("lfodepth", {"0", "0.15", "0.2", "0.25", "0.25", "0", "0", "0", "0"}),
                           rowOf("lfodelay", {"0", "0.5", "0.5", "0.5", "0.5", "0", "0", "0", "0"})})});
        // Bansuri: a side-blown bamboo flute — purer and sweeter than the shakuhachi, less breath, a quicker vibrato.
        l.push_back(
            {"Bansuri", join({{{"additive.set", "Harmonic"},
                               {"additive.lforate", "5"},
                               {"additive.attackcurve", "0.5"},
                               {"additive.releasecurve", "-0.4"},
                               {"additive.spread", "0.1"},
                               {"additive.chiff", "0.2"},
                               {"additive.keytilt", "-0.2"},
                               {"additive.velocity", "0.4"},
                               {"additive.vary", "0.15"},
                               {"additive.vibdepth", "0.14"},
                               {"additive.vibdelay", "0.3"},
                               {"additive.vibrate", "6"},
                               {"additive.breath", "0.2"},
                               {"additive.breathtone", "1.5"},
                               {"additive.breathwidth", "1.5"},
                               {"additive.breathattack", "0.02"},
                               {"additive.breathdecay", "0.2"},
                               {"additive.breathsustain", "0.3"},
                               {"additive.breathrelease", "0.1"}},
                              rowOf("level", {"1", "0.25", "0.1", "0.04", "0.02", "0", "0", "0", "0"}),
                              rowOf("attack", {"0.06", "0.07", "0.08", "0.09", "0.1", "0.01", "0.01", "0.01", "0.01"}),
                              rowOf("decay", {"0.2", "0.2", "0.2", "0.2", "0.2", "0.3", "0.3", "0.3", "0.3"}),
                              rowOf("sustain", {"1", "0.75", "0.65", "0.55", "0.5", "1", "1", "1", "1"}),
                              rowOf("release", {"0.2", "0.15", "0.12", "0.1", "0.1", "0.3", "0.3", "0.3", "0.3"}),
                              rowOf("lfodepth", {"0", "0.1", "0.15", "0.2", "0.2", "0", "0", "0", "0"}),
                              rowOf("lfodelay", {"0", "0.4", "0.4", "0.4", "0.4", "0", "0", "0", "0"})})});
        // Duduk: an apricot-wood double reed with a wide reed — warm and dark, soft upper harmonics, a slow swell, a
        // little air, a slow late vibrato.
        l.push_back(
            {"Duduk", join({{{"additive.set", "Harmonic"},      {"additive.lforate", "4.5"},
                             {"additive.attackcurve", "0.6"},   {"additive.releasecurve", "-0.3"},
                             {"additive.spread", "0.2"},        {"additive.chiff", "0.05"},
                             {"additive.keytilt", "-0.3"},      {"additive.velocity", "0.4"},
                             {"additive.vary", "0.15"},         {"additive.vibdepth", "0.1"},
                             {"additive.vibdelay", "0.6"},      {"additive.vibrate", "4.5"},
                             {"additive.fill", "0.1"},          {"additive.breath", "0.06"},
                             {"additive.breathtone", "2"},      {"additive.breathwidth", "2"},
                             {"additive.breathattack", "0.05"}, {"additive.breathdecay", "0.3"},
                             {"additive.breathsustain", "0.3"}, {"additive.breathrelease", "0.15"}},
                            rowOf("level", {"1", "0.75", "0.55", "0.35", "0.22", "0.14", "0.09", "0.06", "0.04"}),
                            rowOf("attack", {"0.12", "0.13", "0.14", "0.15", "0.16", "0.17", "0.18", "0.19", "0.2"}),
                            rowOf("decay", {"0.3", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3"}),
                            rowOf("sustain", {"1", "0.9", "0.85", "0.8", "0.75", "0.7", "0.65", "0.6", "0.55"}),
                            rowOf("release", {"0.2", "0.18", "0.16", "0.14", "0.12", "0.1", "0.1", "0.1", "0.1"})})});
        // Spec S5.44 (L61, Phase 82): plucked — sustain 0, the upper sines shorter. Koto: a silk string plucked with
        // a pick, all harmonics, bright and quick at the start (Chiff, Velocity), the top dies first; notes ring on
        // after the key (release near the decay).
        l.push_back(
            {"Koto",
             join({{{"additive.set", "Harmonic"},
                    {"additive.attackcurve", "0"},
                    {"additive.decaycurve", "0.6"},
                    {"additive.releasecurve", "0.4"},
                    {"additive.chiff", "0.3"},
                    {"additive.keytilt", "-0.2"},
                    {"additive.velocity", "0.7"},
                    {"additive.vary", "0.1"},
                    {"additive.fill", "0.3"}},
                   rowOf("level", {"1", "0.7", "0.55", "0.4", "0.3", "0.22", "0.16", "0.12", "0.08"}),
                   rowOf("attack", {"0.002", "0.002", "0.002", "0.002", "0.002", "0.002", "0.002", "0.002", "0.002"}),
                   rowOf("decay", {"2.2", "1.6", "1.2", "0.9", "0.7", "0.55", "0.45", "0.35", "0.25"}),
                   rowOf("sustain", {"0", "0", "0", "0", "0", "0", "0", "0", "0"}),
                   rowOf("release", {"1.5", "1.1", "0.8", "0.6", "0.5", "0.4", "0.3", "0.25", "0.2"})})});
        // Kalimba: a metal tine on a box — nearly a sine; the tine's first bending mode (Custom ratio 6.27, Phase 84)
        // only in the first moments, a faint 2nd from the box; a soft thumb (no Chiff), a short ring.
        l.push_back({"Kalimba",
                     join({{{"additive.set", "Harmonic"},
                            {"additive.custom", "On"},
                            {"additive.attackcurve", "0"},
                            {"additive.decaycurve", "0.7"},
                            {"additive.releasecurve", "0.5"},
                            {"additive.keytilt", "-0.2"},
                            {"additive.velocity", "0.5"},
                            {"additive.vary", "0.1"}},
                           rowOf("ratio", {"1", "2", "6.27", "4", "5", "6", "7", "8", "9"}),
                           rowOf("level", {"1", "0.08", "0.35", "0", "0", "0", "0", "0", "0"}),
                           rowOf("attack", {"0.002", "0.002", "0.001", "0.01", "0.01", "0.01", "0.01", "0.01", "0.01"}),
                           rowOf("decay", {"1.4", "0.5", "0.1", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3"}),
                           rowOf("sustain", {"0", "0", "0", "0", "0", "0", "0", "0", "0"}),
                           rowOf("release", {"0.8", "0.3", "0.08", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3"})})});
        // Bowed — Erhu: two strings over a python-skin drum — all harmonics, the 2nd and 3rd strong (nasal), the bow
        // in Breath (a bright band), a slower attack and Spread, a wide expressive vibrato soon after the start.
        l.push_back(
            {"Erhu",
             join({{{"additive.set", "Harmonic"},      {"additive.lforate", "5"},
                    {"additive.attackcurve", "0.4"},   {"additive.releasecurve", "-0.3"},
                    {"additive.spread", "0.25"},       {"additive.chiff", "0.05"},
                    {"additive.keytilt", "-0.15"},     {"additive.velocity", "0.6"},
                    {"additive.vary", "0.15"},         {"additive.vibdepth", "0.22"},
                    {"additive.vibdelay", "0.25"},     {"additive.vibrate", "6.5"},
                    {"additive.fill", "0.3"},          {"additive.breath", "0.1"},
                    {"additive.breathtone", "3"},      {"additive.breathwidth", "1.5"},
                    {"additive.breathattack", "0.03"}, {"additive.breathdecay", "0.15"},
                    {"additive.breathsustain", "0.5"}, {"additive.breathrelease", "0.1"}},
                   rowOf("level", {"0.8", "1", "0.85", "0.6", "0.45", "0.35", "0.25", "0.18", "0.12"}),
                   rowOf("attack", {"0.08", "0.085", "0.09", "0.1", "0.1", "0.11", "0.12", "0.12", "0.12"}),
                   rowOf("decay", {"0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2"}),
                   rowOf("sustain", {"1", "0.95", "0.9", "0.85", "0.8", "0.75", "0.7", "0.65", "0.6"}),
                   rowOf("release", {"0.15", "0.14", "0.12", "0.11", "0.1", "0.09", "0.08", "0.08", "0.08"})})});
        // Spec S5.44 (L61, Phase 84): struck metal at the Custom ratios (O); sustain 0, the upper modes die first.
        // Gamelan bar: a free bar's modes (1, 2.76, 5.40, 8.93, 13.34); sines 1 / 2 and 3 / 4 in pairs a few cents
        // apart, the paired tuning's beating (ombak); a hard mallet (a little Chiff), a long ring.
        l.push_back(
            {"Gamelan bar",
             join({{{"additive.set", "Harmonic"},
                    {"additive.custom", "On"},
                    {"additive.attackcurve", "0"},
                    {"additive.decaycurve", "0.7"},
                    {"additive.releasecurve", "0.5"},
                    {"additive.chiff", "0.1"},
                    {"additive.keytilt", "-0.2"},
                    {"additive.velocity", "0.6"},
                    {"additive.vary", "0.1"}},
                   rowOf("ratio", {"1", "1.007", "2.76", "2.775", "5.4", "8.93", "13.34", "8", "9"}),
                   rowOf("level", {"1", "0.8", "0.4", "0.3", "0.2", "0.1", "0.05", "0", "0"}),
                   rowOf("attack", {"0.002", "0.002", "0.001", "0.001", "0.001", "0.001", "0.001", "0.01", "0.01"}),
                   rowOf("decay", {"4", "4", "2", "2", "1", "0.5", "0.25", "0.3", "0.3"}),
                   rowOf("sustain", {"0", "0", "0", "0", "0", "0", "0", "0", "0"}),
                   rowOf("release", {"2", "2", "1.2", "1.2", "0.6", "0.3", "0.2", "0.3", "0.3"})})});
        // Steel pan: the tuner sets the 2nd and 3rd modes on the octave and the twelfth (strong 2nd), the higher ones a
        // little off; a rubber stick (no Chiff), hard notes brighter, a medium ring.
        l.push_back(
            {"Steel pan",
             join({{{"additive.set", "Harmonic"},
                    {"additive.custom", "On"},
                    {"additive.attackcurve", "0"},
                    {"additive.decaycurve", "0.6"},
                    {"additive.releasecurve", "0.4"},
                    {"additive.keytilt", "-0.2"},
                    {"additive.velocity", "0.8"},
                    {"additive.vary", "0.1"}},
                   rowOf("ratio", {"1", "2", "3", "4.05", "5.2", "6.4", "7", "8", "9"}),
                   rowOf("level", {"1", "0.8", "0.35", "0.15", "0.1", "0.06", "0", "0", "0"}),
                   rowOf("attack", {"0.004", "0.004", "0.003", "0.002", "0.002", "0.002", "0.01", "0.01", "0.01"}),
                   rowOf("decay", {"1.6", "1.2", "0.7", "0.4", "0.25", "0.15", "0.3", "0.3", "0.3"}),
                   rowOf("sustain", {"0", "0", "0", "0", "0", "0", "0", "0", "0"}),
                   rowOf("release", {"0.8", "0.6", "0.4", "0.25", "0.15", "0.1", "0.3", "0.3", "0.3"})})});
        // Vibraphone: an aluminium bar tuned 1 : 4 : 10, a soft mallet, a long ring; the motor's tremolo on the
        // fundamental (LFO 5 Hz); the damper stops a note at the key's release.
        l.push_back({"Vibraphone",
                     join({{{"additive.set", "Harmonic"},
                            {"additive.custom", "On"},
                            {"additive.lforate", "5"},
                            {"additive.attackcurve", "0"},
                            {"additive.decaycurve", "0.6"},
                            {"additive.releasecurve", "0.3"},
                            {"additive.keytilt", "-0.2"},
                            {"additive.velocity", "0.6"},
                            {"additive.vary", "0.1"}},
                           rowOf("ratio", {"1", "4", "10", "4", "5", "6", "7", "8", "9"}),
                           rowOf("level", {"1", "0.2", "0.06", "0", "0", "0", "0", "0", "0"}),
                           rowOf("attack", {"0.003", "0.002", "0.001", "0.01", "0.01", "0.01", "0.01", "0.01", "0.01"}),
                           rowOf("decay", {"5", "1.5", "0.4", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3"}),
                           rowOf("sustain", {"0", "0", "0", "0", "0", "0", "0", "0", "0"}),
                           rowOf("release", {"0.4", "0.3", "0.2", "0.3", "0.3", "0.3", "0.3", "0.3", "0.3"}),
                           rowOf("lfodepth", {"0.5", "0.3", "0", "0", "0", "0", "0", "0", "0"})})});
        return l;
    }();
    return list;
}

// The values of the preset of that name (none: unknown).
inline std::vector<std::pair<std::string, std::string>> valuesOf(std::string_view name)
{
    for (const auto& p : presets())
    {
        if (name == p.name)
        {
            return p.values;
        }
    }
    return {};
}

}  // namespace lmw::additive
