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

namespace lmw::additive {

struct Preset { const char* name; std::vector<std::pair<std::string, std::string>> values; };

// Spec S5.44 (K, Phase 77 part): Init, Recorder, Flute; the others come with Phase 78. Values as the parameters'
// texts (times in seconds, levels 0..1).
inline const std::vector<Preset>& presets() {
    static const std::vector<Preset> list = [] {
        using V = std::vector<std::pair<std::string, std::string>>;
        const auto rowOf = [](const char* key, std::initializer_list<const char*> values) {
            V v;
            int k = 1;
            for (const auto* x : values) v.emplace_back(std::string("additive.") + key + std::to_string(k++), x);
            return v;
        };
        const auto join = [](std::initializer_list<V> parts) { V v; for (const auto& p : parts) v.insert(v.end(), p.begin(), p.end()); return v; };
        std::vector<Preset> l;
        l.push_back({"Init", {}});
        // Recorder: strong fundamental, weak even harmonics, a quick attack, the upper sines a little later and shorter.
        l.push_back({"Recorder", join({
            {{"additive.set", "Harmonic"}, {"additive.lforate", "5"}, {"additive.attackcurve", "0.4"}, {"additive.decaycurve", "0"}, {"additive.releasecurve", "-0.3"}},
            rowOf("level", {"1", "0.12", "0.3", "0.05", "0.1", "0.03", "0.04", "0", "0"}),
            rowOf("delay", {"0", "0.005", "0.01", "0.015", "0.02", "0.025", "0.03", "0", "0"}),
            rowOf("attack", {"0.03", "0.025", "0.02", "0.02", "0.02", "0.02", "0.02", "0.01", "0.01"}),
            rowOf("decay", {"0.1", "0.08", "0.06", "0.05", "0.05", "0.05", "0.05", "0.3", "0.3"}),
            rowOf("sustain", {"1", "0.6", "0.7", "0.5", "0.5", "0.4", "0.4", "1", "1"}),
            rowOf("release", {"0.08", "0.06", "0.05", "0.05", "0.04", "0.04", "0.04", "0.3", "0.3"}),
            rowOf("lfodepth", {"0", "0", "0.1", "0", "0.15", "0", "0.2", "0", "0"}),
            rowOf("lfodelay", {"0", "0", "0.4", "0", "0.4", "0", "0.4", "0", "0"})})});
        // Flute: softer attack, more 2nd harmonic, the overtones swell in later and breathe with the LFO.
        l.push_back({"Flute", join({
            {{"additive.set", "Harmonic"}, {"additive.lforate", "4.5"}, {"additive.attackcurve", "0.6"}, {"additive.decaycurve", "0"}, {"additive.releasecurve", "-0.4"}},
            rowOf("level", {"1", "0.45", "0.2", "0.12", "0.06", "0.04", "0.02", "0.01", "0"}),
            rowOf("delay", {"0", "0.01", "0.02", "0.03", "0.04", "0.05", "0.06", "0.07", "0"}),
            rowOf("attack", {"0.08", "0.1", "0.12", "0.14", "0.16", "0.18", "0.2", "0.2", "0.01"}),
            rowOf("decay", {"0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.2", "0.3"}),
            rowOf("sustain", {"1", "0.8", "0.7", "0.6", "0.5", "0.5", "0.4", "0.4", "1"}),
            rowOf("release", {"0.15", "0.12", "0.1", "0.1", "0.08", "0.08", "0.06", "0.06", "0.3"}),
            rowOf("lfodepth", {"0", "0.15", "0.2", "0.25", "0.3", "0.3", "0.3", "0.3", "0"}),
            rowOf("lfodelay", {"0", "0.6", "0.6", "0.6", "0.6", "0.6", "0.6", "0.6", "0"})})});
        return l;
    }();
    return list;
}

// The values of the preset of that name (none: unknown).
inline std::vector<std::pair<std::string, std::string>> valuesOf(std::string_view name) {
    for (const auto& p : presets()) if (name == p.name) return p.values;
    return {};
}

} // namespace lmw::additive
