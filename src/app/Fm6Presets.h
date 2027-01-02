// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.50 (choice O a, Phase 111): FM 6 module presets — the values they set, as the parameters' texts (times in
// seconds, levels 0..1); anything left out goes to its Init value. Used by the FM 6 tab's Presets, 9P /preset "fm6
// <name>" and the instruments "... (FM 6)" (S7.7) and the eight of S5.51. Made for this synth by measuring; none copied
// from the classics' sound banks. The main carriers have no Velocity: the VCA has it (S5.22). Pure C++ (no JUCE).
#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lmw::fm6presets
{

using Values = std::vector<std::pair<std::string, std::string>>;

struct Preset
{
    const char* name;
    Values values;
};

namespace detail
{
// One operator (1-based): pitch, level and its envelope; `more` = its other settings by key ("velocity", "fixed" ...).
struct Op
{
    int number;
    const char *ratio, *fine, *level, *attack, *decay, *sustain, *release;
    std::vector<std::pair<const char*, const char*>> more = {};
};

inline Preset make(const char* name, const char* algorithm, const char* feedback, const std::vector<Op>& ops,
                   Values more = {})
{
    Preset p{name, {{"fm6.algorithm", algorithm}, {"fm6.feedback", feedback}}};
    p.values.insert(p.values.end(), more.begin(), more.end());
    for (const auto& o : ops)
    {
        const auto n = std::to_string(o.number);
        const auto set = [&](const char* key, const char* value)
        {
            p.values.emplace_back(std::string("fm6.") + key + n, value);
        };
        set("ratio", o.ratio);
        set("fine", o.fine);
        set("level", o.level);
        set("attack", o.attack);
        set("decay", o.decay);
        set("sustain", o.sustain);
        set("release", o.release);
        for (const auto& [key, value] : o.more)
        {
            set(key, value);
        }
    }
    return p;
}
}  // namespace detail

inline const std::vector<Preset>& presets()
{
    using detail::make;
    static const std::vector<Preset> list{
        {"Init", {}},
        // Three pairs: the body, the tine (ratio 14, gone in a moment) and a second body that beats slowly.
        make("E-piano", "5", "0.1",
             {{1, "1", "0", "1", "0.002", "3.5", "0", "0.4"},
              {2, "1", "0", "0.16", "0.001", "1.6", "0.1", "0.4", {{"velocity", "0.7"}, {"keyscale", "-0.3"}}},
              {3, "1", "0", "0.6", "0.001", "1.4", "0", "0.3", {{"velocity", "0.5"}}},
              {4, "14", "0", "0.1", "0.001", "0.3", "0", "0.1", {{"velocity", "0.8"}, {"keyscale", "-0.5"}}},
              {5, "1", "0.003", "0.4", "0.002", "4", "0", "0.4"},
              {6, "1", "0", "0.07", "0.001", "2", "0", "0.4", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}}},
             {{"fm6.decaycurve", "0.5"}, {"fm6.releasecurve", "0.5"}}),
        // Two pairs at 1 : 3.5 a little apart, and the strike above them.
        make("Tubular bells", "5", "0",
             {{1, "1", "0", "1", "0.001", "7", "0", "3"},
              {2, "3.5", "0", "0.22", "0.001", "5", "0", "3", {{"velocity", "0.4"}, {"keyscale", "-0.2"}}},
              {3, "1", "0.004", "0.45", "0.001", "6", "0", "3"},
              {4, "3.5", "0.012", "0.16", "0.001", "3.5", "0", "3", {{"velocity", "0.4"}, {"keyscale", "-0.2"}}},
              {5, "2", "-0.03", "0.4", "0.001", "1.2", "0", "0.8", {{"velocity", "0.5"}}},
              {6, "7", "0.1", "0.12", "0.001", "0.5", "0", "0.3", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}}},
             {{"fm6.decaycurve", "0.6"}, {"fm6.releasecurve", "0.5"}}),
        // One modulator with feedback opens three carriers after the attack: the swell of the lips.
        make("Brass", "22", "0.45",
             {{1, "1", "0", "0.8", "0.05", "0.4", "0.85", "0.15"},
              {2, "1", "0", "0.16", "0.08", "0.5", "0.6", "0.15", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}},
              {3, "1", "0", "0.7", "0.05", "0.4", "0.85", "0.15"},
              {4, "1", "0.003", "0.35", "0.06", "0.4", "0.85", "0.15"},
              {5, "2", "0", "0.3", "0.07", "0.4", "0.75", "0.12", {{"velocity", "0.4"}}},
              {6, "1", "0", "0.24", "0.09", "0.6", "0.6", "0.15", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}}}),
        // One carrier an octave down; three branches: the body, the pluck and a short knock.
        make("Bass", "16", "0.3",
             {{1, "0.5", "0", "1", "0.001", "2.5", "0.5", "0.1"},
              {2, "0.5", "0", "0.28", "0.001", "0.8", "0.3", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.2"}}},
              {3, "1", "0", "0.18", "0.001", "0.35", "0.1", "0.1", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}},
              {4, "1", "0", "0.1", "0.001", "0.2", "0", "0.1", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}},
              {5, "5", "0", "0.05", "0.001", "0.06", "0", "0.05", {{"velocity", "0.8"}, {"keyscale", "-0.4"}}},
              {6, "3", "0", "0.1", "0.001", "0.05", "0", "0.05", {{"velocity", "0.8"}, {"keyscale", "-0.4"}}}},
             {{"fm6.decaycurve", "0.4"}}),
        // A wooden bar: the note, its partial at 4 times (shorter) and the mallet.
        make("Marimba", "5", "0",
             {{1, "1", "0", "1", "0.001", "1.1", "0", "0.6", {{"keyscale", "-0.1"}}},
              {2, "3.5", "0", "0.06", "0.001", "0.05", "0", "0.05", {{"velocity", "0.8"}, {"keyscale", "-0.4"}}},
              {3, "4", "0", "0.35", "0.001", "0.25", "0", "0.2", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {4, "1", "0", "0.03", "0.001", "0.05", "0", "0.05", {{"velocity", "0.8"}}},
              {5, "10", "0", "0.1", "0.001", "0.07", "0", "0.05", {{"velocity", "0.7"}, {"keyscale", "-0.5"}}},
              {6, "1.5", "0", "0.12", "0.001", "0.03", "0", "0.03", {{"velocity", "0.8"}, {"keyscale", "-0.4"}}}},
             {{"fm6.decaycurve", "0.6"}, {"fm6.releasecurve", "0.5"}}),
        // Two strings and an octave string; every key as loud, however it is struck (no Velocity).
        make("Harpsichord", "5", "0.2",
             {{1, "1", "0", "0.8", "0.001", "3", "0", "0.12"},
              {2, "3", "0", "0.24", "0.001", "2.5", "0.2", "0.12", {{"keyscale", "-0.3"}}},
              {3, "1", "0.002", "0.4", "0.001", "2.5", "0", "0.12"},
              {4, "5", "0", "0.22", "0.001", "1.8", "0.2", "0.12", {{"keyscale", "-0.4"}}},
              {5, "2", "0", "0.5", "0.001", "2", "0", "0.1"},
              {6, "3", "0", "0.18", "0.001", "1.2", "0.2", "0.1", {{"keyscale", "-0.4"}}}},
             {{"fm6.decaycurve", "0.5"}}),
        // Two chains of three: a nasal string struck by a rubber hammer and damped at once.
        make("Clavinet", "3", "0.35",
             {{1, "1", "0", "1", "0.001", "1.8", "0", "0.06"},
              {2, "2", "0", "0.3", "0.001", "1.4", "0.2", "0.06", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {3, "4", "0", "0.12", "0.001", "0.4", "0.1", "0.06", {{"velocity", "0.7"}, {"keyscale", "-0.4"}}},
              {4, "1", "0.001", "0.5", "0.001", "1.4", "0", "0.06"},
              {5, "3", "0", "0.25", "0.001", "0.9", "0.2", "0.06", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {6, "1", "0", "0.12", "0.001", "0.3", "0.1", "0.06", {{"velocity", "0.7"}, {"keyscale", "-0.4"}}}},
             {{"fm6.decaycurve", "0.4"}}),
        // Six carriers as drawbars; operator 6 is the percussion that fades.
        make("Organ", "32", "0",
             {{1, "0.5", "0", "0.6", "0.004", "0.1", "1", "0.05"},
              {2, "1", "0", "1", "0.004", "0.1", "1", "0.05"},
              {3, "1.5", "0", "0.4", "0.004", "0.1", "1", "0.05"},
              {4, "2", "0.001", "0.5", "0.004", "0.1", "1", "0.05"},
              {5, "4", "0.002", "0.2", "0.004", "0.1", "1", "0.05", {{"keyscale", "-0.3"}}},
              {6, "3", "0", "0.6", "0.001", "0.35", "0", "0.05", {{"keyscale", "-0.3"}}}},
             {{"fm6.decaycurve", "0.4"}}),
        // Slow pairs that beat against each other; high ratios at a small depth give the glassy edge.
        make("Glass pad", "5", "0",
             {{1, "1", "0.002", "1", "0.9", "2", "0.8", "2"},
              {2, "3", "0", "0.12", "1.6", "3", "0.5", "2", {{"velocity", "0.4"}, {"keyscale", "-0.3"}}},
              {3, "1", "-0.002", "0.45", "1.1", "2", "0.8", "2"},
              {4, "7", "0.003", "0.08", "0.6", "4", "0.4", "2", {{"velocity", "0.4"}, {"keyscale", "-0.4"}}},
              {5, "2", "0.003", "0.35", "1.5", "3", "0.7", "2", {{"velocity", "0.3"}}},
              {6, "5", "0", "0.05", "0.3", "2.5", "0.3", "2", {{"velocity", "0.4"}, {"keyscale", "-0.4"}}}},
             {{"fm6.attackcurve", "-0.3"}, {"fm6.releasecurve", "0.4"}}),
        // A wooden tongue: the note, an inharmonic partial, and a knock that stays at 180 Hz on every key.
        make("Log drum", "5", "0",
             {{1, "1", "0", "1", "0.001", "0.6", "0", "0.4"},
              {2, "1.5", "0", "0.14", "0.001", "0.07", "0", "0.07", {{"velocity", "0.7"}, {"keyscale", "-0.3"}}},
              {3, "3", "-0.25", "0.3", "0.001", "0.18", "0", "0.15", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {4, "2", "0", "0.08", "0.001", "0.05", "0", "0.05", {{"velocity", "0.7"}}},
              {5,
               "1",
               "0",
               "0.35",
               "0.001",
               "0.06",
               "0",
               "0.05",
               {{"velocity", "0.5"}, {"fixed", "On"}, {"freq", "180"}}},
              {6,
               "1",
               "0",
               "0.15",
               "0.001",
               "0.03",
               "0",
               "0.03",
               {{"velocity", "0.7"}, {"fixed", "On"}, {"freq", "310"}}}},
             {{"fm6.decaycurve", "0.6"}, {"fm6.releasecurve", "0.5"}}),
        // S5.51: Steel plates over wooden boxes: nearly a sine, a felt hammer and one inharmonic partial, gone at once.
        make("Celesta", "5", "0",
             {{1, "1", "0", "1", "0.001", "2.8", "0", "0.3"},
              {2, "4", "0", "0.05", "0.001", "0.08", "0", "0.05", {{"velocity", "0.7"}, {"keyscale", "-0.4"}}},
              {3, "3", "-0.2", "0.16", "0.001", "0.22", "0", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {5, "5", "0.4", "0.12", "0.001", "0.1", "0", "0.05", {{"velocity", "0.6"}, {"keyscale", "-0.5"}}}},
             {{"fm6.decaycurve", "0.5"}, {"fm6.releasecurve", "0.5"}}),
        // S5.51: Three partials (1, 2.7, 5.2), each a pair a little apart: the slow beat; the high ones fade first.
        make("Singing bowl", "32", "0",
             {{1, "1", "0", "1", "0.008", "10", "0", "9"},
              {2, "1", "0.006", "0.5", "0.012", "9", "0", "8"},
              {3, "3", "-0.3", "0.5", "0.004", "7", "0", "6", {{"velocity", "0.4"}}},
              {4, "3", "-0.292", "0.3", "0.004", "6.5", "0", "6", {{"velocity", "0.4"}}},
              {5, "5", "0.2", "0.22", "0.002", "3.5", "0", "3", {{"velocity", "0.6"}}},
              {6, "5", "0.21", "0.14", "0.002", "3", "0", "3", {{"velocity", "0.6"}}}},
             {{"fm6.decaycurve", "0.5"}, {"fm6.releasecurve", "0.5"}}),
        // S5.51: Wooden bars, a hard beater, and the buzz of the gourds' membranes (operator 6 with Feedback into 5).
        make("Balafon", "5", "0.7",
             {{1, "1", "0", "1", "0.001", "0.5", "0", "0.35"},
              {2, "7", "0", "0.08", "0.001", "0.02", "0", "0.02", {{"velocity", "0.8"}, {"keyscale", "-0.3"}}},
              {3, "3", "0.2", "0.4", "0.001", "0.12", "0", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {5, "2", "0", "0.4", "0.002", "0.4", "0", "0.25", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {6, "3", "0", "0.3", "0.001", "0.35", "0", "0.25", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}}},
             {{"fm6.decaycurve", "0.6"}, {"fm6.releasecurve", "0.5"}}),
        // S5.51: Three free reeds: two a little apart and one an octave lower.
        make("Harmonium", "5", "0.4",
             {{1, "1", "0", "0.9", "0.05", "0.3", "1", "0.08"},
              {2, "1", "0", "0.12", "0.07", "0.3", "1", "0.08", {{"keyscale", "-0.3"}}},
              {3, "1", "0.003", "0.4", "0.06", "0.3", "1", "0.08"},
              {4, "2", "0", "0.2", "0.08", "0.3", "1", "0.08", {{"keyscale", "-0.3"}}},
              {5, "0.5", "0", "0.5", "0.06", "0.3", "1", "0.08"},
              {6, "0.5", "0", "0.3", "0.08", "0.3", "1", "0.08", {{"keyscale", "-0.3"}}}}),
        // S5.51: The hammer (operators 1, 2: also the exciter of the RESONATOR's string) and the strings' bright start.
        make("Santur", "5", "0",
             {{1, "1", "0", "1", "0", "0.02", "0", "0.02"},
              {2, "1", "0", "0.45", "0", "0.02", "0", "0.02", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}},
              {3, "2", "0.012", "0.25", "0.001", "1.6", "0", "1.6", {{"velocity", "0.3"}, {"keyscale", "-0.2"}}},
              {4, "3", "0", "0.16", "0.001", "1.2", "0", "1.2", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}},
              {5, "1", "0.008", "0.4", "0.001", "3.5", "0", "3.5"},
              {6, "2", "0", "0.17", "0.001", "2.2", "0", "2.2", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}}},
             {{"fm6.decaycurve", "0.6"}, {"fm6.releasecurve", "0.6"}}),
        // S5.51: The kettle's nearly harmonic partials 1 : 1.5 : 2 : 2.44, the upper ones shorter and by touch.
        make("Timpani", "32", "0",
             {{1, "1", "0", "1", "0.002", "1.8", "0", "1.2"},
              {2, "1.5", "0", "0.6", "0.002", "2", "0", "1.2"},
              {3, "2", "0", "0.4", "0.001", "1.2", "0", "0.8", {{"velocity", "0.4"}}},
              {4, "2", "0.44", "0.25", "0.001", "0.8", "0", "0.6", {{"velocity", "0.5"}}},
              {5, "3", "-0.1", "0.16", "0.001", "0.4", "0", "0.3", {{"velocity", "0.7"}}},
              {6, "3", "0.4", "0.1", "0.001", "0.25", "0", "0.2", {{"velocity", "0.8"}}}},
             {{"fm6.decaycurve", "0.5"}, {"fm6.releasecurve", "0.4"}}),
        // S5.51: A soft tone with a strong second harmonic; its air comes from ADDITIVE Breath in the instrument.
        make("Ney", "5", "0",
             {{1, "1", "0", "0.8", "0.07", "0.2", "0.9", "0.1", {{"velocity", "0.3"}}},
              {2, "1", "0", "0.08", "0.09", "0.3", "0.8", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {3, "2", "0", "0.5", "0.05", "0.3", "0.8", "0.09", {{"velocity", "0.4"}, {"keyscale", "-0.3"}}},
              {4, "2", "0", "0.05", "0.1", "0.3", "0.8", "0.09", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}},
              {5, "3", "0", "0.15", "0.04", "0.2", "0.7", "0.08", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}}}),
        // S5.51: A double reed; the instrument gives it the fixed body resonance near 1 kHz (VCF 1).
        make("Cor anglais", "5", "0",
             {{1, "1", "0", "1", "0.035", "0.2", "0.9", "0.07"},
              {2, "1", "0", "0.12", "0.05", "0.3", "0.85", "0.07", {{"velocity", "0.4"}, {"keyscale", "-0.3"}}},
              {3, "3", "0", "0.5", "0.035", "0.2", "0.9", "0.07"},
              {4, "1", "0", "0.2", "0.045", "0.3", "0.85", "0.07", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {5, "2", "0", "0.4", "0.035", "0.2", "0.9", "0.07"},
              {6, "2", "0", "0.2", "0.05", "0.3", "0.85", "0.07", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}}}),
        // Spec S5.56 (Phase 122): woodwinds, three pairs (algorithm 5); their air from ADDITIVE Breath in the
        // instrument. Flutes: a nearly pure tone, a weak octave and twelfth, a short "chiff" (operator 6 on 5).
        make("Flute", "5", "0",
             {{1, "1", "0", "0.9", "0.06", "0.2", "0.9", "0.12", {{"velocity", "0.3"}}},
              {2, "1", "0", "0.04", "0.04", "0.2", "0.6", "0.12", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {3, "2", "0", "0.25", "0.07", "0.3", "0.8", "0.12", {{"velocity", "0.3"}}},
              {4, "1", "0", "0.03", "0.05", "0.3", "0.6", "0.12", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {5, "3", "0", "0.08", "0.05", "0.2", "0.6", "0.1", {{"keyscale", "-0.3"}}},
              {6, "4", "0", "0.1", "0.001", "0.06", "0", "0.05", {{"velocity", "0.7"}, {"keyscale", "-0.4"}}}}),
        make("Piccolo", "5", "0",
             {{1, "1", "0", "0.95", "0.04", "0.2", "0.9", "0.1", {{"velocity", "0.3"}}},
              {2, "1", "0", "0.03", "0.03", "0.2", "0.6", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.5"}}},
              {3, "2", "0", "0.15", "0.05", "0.3", "0.8", "0.1", {{"velocity", "0.3"}, {"keyscale", "-0.3"}}},
              {4, "1", "0", "0.02", "0.04", "0.3", "0.6", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.5"}}},
              {5, "3", "0", "0.05", "0.04", "0.2", "0.6", "0.08", {{"keyscale", "-0.5"}}},
              {6, "4", "0", "0.08", "0.001", "0.04", "0", "0.04", {{"velocity", "0.7"}, {"keyscale", "-0.5"}}}}),
        // A recorder: purer than the flute, a quick start with a clear chiff.
        make("Recorder", "5", "0",
             {{1, "1", "0", "0.95", "0.025", "0.15", "0.9", "0.08", {{"velocity", "0.2"}}},
              {2, "1", "0", "0.02", "0.02", "0.15", "0.5", "0.08", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {3, "2", "0", "0.12", "0.03", "0.2", "0.8", "0.08", {{"velocity", "0.4"}}},
              {4, "1", "0", "0", "0.03", "0.2", "0.6", "0.08"},
              {5, "3", "0", "0.1", "0.025", "0.15", "0.7", "0.08", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {6, "5", "0", "0.12", "0.001", "0.05", "0", "0.04", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}}}),
        // Pan flute: soft, a strong chiff; Shakuhachi and Bansuri: more octave, the Shakuhachi rougher (feedback).
        make("Pan flute", "5", "0",
             {{1, "1", "0", "0.9", "0.05", "0.25", "0.85", "0.12", {{"velocity", "0.3"}}},
              {2, "1", "0", "0.03", "0.04", "0.2", "0.5", "0.12", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {3, "2", "0", "0.1", "0.06", "0.3", "0.8", "0.12"},
              {4, "1", "0", "0.02", "0.05", "0.3", "0.6", "0.12"},
              {5, "3", "0", "0.05", "0.05", "0.2", "0.6", "0.1", {{"keyscale", "-0.3"}}},
              {6, "4", "0", "0.15", "0.001", "0.08", "0", "0.05", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}}}),
        make("Shakuhachi", "5", "0.6",
             {{1, "1", "0", "0.85", "0.09", "0.3", "0.85", "0.15", {{"velocity", "0.3"}}},
              {2, "1", "0", "0.06", "0.06", "0.3", "0.6", "0.15", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}},
              {3, "2", "0", "0.3", "0.1", "0.3", "0.8", "0.15", {{"velocity", "0.3"}}},
              {4, "1", "0", "0.05", "0.08", "0.3", "0.6", "0.15", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {5, "3", "0", "0.1", "0.08", "0.3", "0.6", "0.12", {{"keyscale", "-0.3"}}},
              {6, "1", "0", "0.03", "0.05", "0.2", "0.5", "0.12", {{"velocity", "0.6"}}}}),
        make("Bansuri", "5", "0",
             {{1, "1", "0", "0.9", "0.07", "0.25", "0.9", "0.15", {{"velocity", "0.3"}}},
              {2, "1", "0", "0.05", "0.05", "0.25", "0.6", "0.15", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {3, "2", "0", "0.2", "0.08", "0.3", "0.8", "0.15", {{"velocity", "0.3"}}},
              {4, "1", "0", "0.03", "0.06", "0.3", "0.6", "0.15", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {5, "3", "0", "0.06", "0.06", "0.2", "0.6", "0.12", {{"keyscale", "-0.3"}}},
              {6, "4", "0", "0.06", "0.001", "0.06", "0", "0.05", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}}}),
        // Single reeds: a modulator at twice the pitch gives the odd harmonics of the clarinets.
        make("Clarinet", "5", "0",
             {{1, "1", "0", "1", "0.04", "0.3", "0.9", "0.1"},
              {2, "2", "0", "0.2", "0.03", "0.3", "0.7", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {3, "1", "0", "0.3", "0.04", "0.3", "0.9", "0.1"},
              {4, "2", "0", "0.1", "0.03", "0.3", "0.6", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {5, "3", "0", "0.1", "0.04", "0.3", "0.8", "0.1", {{"keyscale", "-0.3"}}},
              {6, "2", "0", "0.05", "0.03", "0.3", "0.6", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}}}),
        make("Bass clarinet", "5", "0",
             {{1, "1", "0", "1", "0.05", "0.3", "0.9", "0.12"},
              {2, "2", "0", "0.16", "0.04", "0.3", "0.7", "0.12", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {3, "1", "0", "0.4", "0.05", "0.3", "0.9", "0.12"},
              {4, "2", "0", "0.08", "0.04", "0.3", "0.6", "0.12", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {5, "3", "0", "0.08", "0.05", "0.3", "0.8", "0.12", {{"keyscale", "-0.4"}}},
              {6, "2", "0", "0.04", "0.04", "0.3", "0.6", "0.12", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}}}),
        // Saxophones: every harmonic, brighter as the note swells, an edge from feedback on operator 6.
        make("Alto sax", "5", "0.35",
             {{1, "1", "0", "1", "0.03", "0.3", "0.9", "0.1"},
              {2, "1", "0", "0.3", "0.06", "0.4", "0.75", "0.1", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}},
              {3, "2", "0", "0.4", "0.03", "0.3", "0.85", "0.1", {{"velocity", "0.4"}}},
              {4, "1", "0", "0.2", "0.05", "0.4", "0.7", "0.1", {{"velocity", "0.6"}, {"keyscale", "-0.3"}}},
              {5, "3", "0", "0.2", "0.03", "0.3", "0.8", "0.1", {{"velocity", "0.5"}}},
              {6, "1", "0", "0.15", "0.05", "0.4", "0.7", "0.1", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}}}),
        make("Tenor sax", "5", "0.3",
             {{1, "1", "0", "1", "0.035", "0.3", "0.9", "0.12"},
              {2, "1", "0", "0.25", "0.07", "0.4", "0.75", "0.12", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}},
              {3, "2", "0", "0.5", "0.035", "0.3", "0.85", "0.12", {{"velocity", "0.4"}}},
              {4, "1", "0", "0.18", "0.06", "0.4", "0.7", "0.12", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}},
              {5, "3", "0", "0.15", "0.035", "0.3", "0.8", "0.12", {{"velocity", "0.5"}}},
              {6, "1", "0", "0.12", "0.06", "0.4", "0.7", "0.12", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}}}),
        // Double reeds: nasal, every harmonic; the Oboe's peak higher than the Bassoon's; the Duduk soft and dark.
        make("Oboe", "5", "0.2",
             {{1, "1", "0", "1", "0.03", "0.2", "0.9", "0.08"},
              {2, "1", "0", "0.25", "0.04", "0.3", "0.8", "0.08", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {3, "3", "0", "0.45", "0.03", "0.2", "0.9", "0.08", {{"keyscale", "-0.3"}}},
              {4, "1", "0", "0.12", "0.04", "0.3", "0.8", "0.08", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {5, "4", "0", "0.25", "0.03", "0.2", "0.9", "0.08", {{"keyscale", "-0.4"}}},
              {6, "1", "0", "0.08", "0.04", "0.3", "0.8", "0.08", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}}}),
        make("Bassoon", "5", "0.15",
             {{1, "1", "0", "1", "0.04", "0.25", "0.9", "0.1"},
              {2, "1", "0", "0.22", "0.05", "0.3", "0.8", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.3"}}},
              {3, "2", "0", "0.5", "0.04", "0.25", "0.9", "0.1", {{"keyscale", "-0.2"}}},
              {4, "1", "0", "0.15", "0.05", "0.3", "0.8", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {5, "3", "0", "0.3", "0.04", "0.25", "0.9", "0.1", {{"keyscale", "-0.3"}}},
              {6, "1", "0", "0.1", "0.05", "0.3", "0.8", "0.1", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}}}),
        make("Duduk", "5", "0",
             {{1, "1", "0", "1", "0.08", "0.3", "0.9", "0.15", {{"velocity", "0.3"}}},
              {2, "1", "0", "0.1", "0.08", "0.3", "0.7", "0.15", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {3, "3", "0", "0.25", "0.08", "0.3", "0.8", "0.15", {{"keyscale", "-0.3"}}},
              {4, "1", "0", "0.06", "0.08", "0.3", "0.6", "0.15", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}},
              {5, "2", "0", "0.3", "0.08", "0.3", "0.85", "0.15"},
              {6, "1", "0", "0.05", "0.08", "0.3", "0.6", "0.15", {{"velocity", "0.5"}, {"keyscale", "-0.4"}}}}),
        // Spec S5.57 (Phase 128): a nylon string, plucked. Pair 1-2 the string's tone (brighter by touch, darker up
        // the neck), 3-4 the nail's bright start, 5-6 the short pluck noise; the ringing comes from the RESONATOR's
        // string (the instrument), struck by this.
        make("Classical guitar", "5", "0",
             {{1, "1", "0", "0.8", "0.001", "0.12", "0", "0.1"},
              {2, "1", "0", "0.5", "0.001", "0.08", "0", "0.05", {{"velocity", "0.6"}, {"keyscale", "-0.4"}}},
              {3, "2", "0", "0.3", "0.001", "0.2", "0", "0.1", {{"velocity", "0.4"}}},
              {4, "3", "0", "0.25", "0.001", "0.06", "0", "0.05", {{"velocity", "0.8"}, {"keyscale", "-0.3"}}},
              {5, "1", "0", "0.25", "0", "0.025", "0", "0.02", {{"velocity", "0.5"}}},
              {6, "7", "-0.07", "0.5", "0", "0.02", "0", "0.02", {{"velocity", "0.6"}}}},
             {{"fm6.decaycurve", "0.6"}, {"fm6.releasecurve", "0.6"}})};
    return list;
}

// The values of the preset of that name (none: unknown).
inline Values valuesOf(std::string_view name)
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

}  // namespace lmw::fm6presets
