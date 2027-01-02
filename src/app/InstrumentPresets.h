// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.7: whole-instrument presets (Phase 17, user 2026-11-20: option B, the same names as the module
// presets, voice count included). A preset is a whole sound: values for the parameters it names (every
// other parameter goes to its default) and its cables (none: everything normalled). Most are built from
// the module presets of the same name (ENV 1 and ENV 2, VCF 1, VCO 1; S7.5), so the panels then show those
// names, plus what makes the instrument: voices, mixer, vibrato, breath noise, comb body, reverb.
// Pure C++ (no JUCE).
#pragma once
#include "app/AdditivePresets.h"
#include "app/Fm6Presets.h"
#include "app/ModulePresets.h"
#include "app/PresetOrder.h"
#include "dsp/Layer.h"  // noteName
#include "dsp/Scale.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lmw::instruments
{

struct Instrument
{
    std::string name;
    std::vector<std::pair<std::string, std::string>> values;  // parameter id -> value text (as in patch files)
    std::string cables;                                       // cable text (PatchText.h); empty = none
    std::string group = {};                                   // "" = the main list, "World" = Presets > World (S7.13)
    std::string family = {};                                  // S7.16: Presets > <family> (world ones there too)
    std::string scale = {};                                   // S5.55: its built-in scale; "" = equal temperament
};

// Spec S7.16: the families of the Presets menu, in menu order (World is its own submenu after them).
inline constexpr std::array<std::string_view, 8> families{
    "Woodwinds",         "Brass",      "Strings", "Keyboards",
    "Plucked & mallets", "Percussion", "Voices",  "Synth"};  // Percussion: S5.38

namespace detail
{
// The values of module preset `preset` of `kind`, for the module `prefix` ("env1", "vcf1", ...).
inline void addModule(Instrument& i, std::string_view prefix, presets::Kind kind, std::string_view preset)
{
    for (const auto& p : presets::builtIn(kind))
    {
        if (p.name == preset)
        {
            for (const auto& [key, value] : p.values)
            {
                i.values.emplace_back(std::string(prefix) + "." + key, value);
            }
        }
    }
}

// An instrument from the module presets of its name (ENV 1 and ENV 2, VCF 1, VCO 1), then `extra` values.
inline Instrument fromModules(const std::string& name, std::vector<std::pair<std::string, std::string>> extra,
                              std::string cables = {})
{
    Instrument i{name, {}, std::move(cables)};
    addModule(i, "env1", presets::Kind::Env, name);
    addModule(i, "env2", presets::Kind::Env, name);
    addModule(i, "vcf1", presets::Kind::Vcf, name);
    addModule(i, "vco1", presets::Kind::Vco, name);
    for (auto& v : extra)
    {
        i.values.push_back(std::move(v));
    }
    return i;
}

// Spec S7.13: an instrument from the module presets of another one (`base`: ENV 1 and ENV 2, VCF 1, VCO 1).
inline Instrument like(const std::string& name, std::string_view base,
                       std::vector<std::pair<std::string, std::string>> extra, std::string cables = {},
                       std::string group = "World")
{
    Instrument i{name, {}, std::move(cables), std::move(group)};
    addModule(i, "env1", presets::Kind::Env, base);
    addModule(i, "env2", presets::Kind::Env, base);
    addModule(i, "vcf1", presets::Kind::Vcf, base);
    addModule(i, "vco1", presets::Kind::Vco, base);
    for (auto& v : extra)
    {
        i.values.push_back(std::move(v));
    }
    return i;
}

// The comb preset of that name (S7.5, S7.6): the wind and guitar bodies.
inline std::vector<std::pair<std::string, std::string>> comb(std::string_view preset)
{
    Instrument i;
    addModule(i, "comb", presets::Kind::Comb, preset);
    return i.values;
}

// The ensemble preset of that name (S7.11): the string-machine chorus.
inline std::vector<std::pair<std::string, std::string>> ensemble(std::string_view preset)
{
    Instrument i;
    addModule(i, "ensemble", presets::Kind::Ensemble, preset);
    return i.values;
}

// The delay preset of that name (S7.8).
inline std::vector<std::pair<std::string, std::string>> delay(std::string_view preset)
{
    Instrument i;
    addModule(i, "delay", presets::Kind::Delay, preset);
    return i.values;
}

// The reverb preset of that name (S7.5).
inline std::vector<std::pair<std::string, std::string>> reverb(std::string_view preset)
{
    Instrument i;
    addModule(i, "reverb", presets::Kind::Reverb, preset);
    return i.values;
}

inline std::vector<std::pair<std::string, std::string>> join(std::vector<std::pair<std::string, std::string>> a,
                                                             const std::vector<std::pair<std::string, std::string>>& b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}
}  // namespace detail

// Built-in instruments, in menu order. Starting points, not models of the real instruments.
// Spec S5.55 J: an instrument in a scale of its own, made from another one.
struct Tuned
{
    std::string_view name, from, scale, a4;
};

inline constexpr std::array<Tuned, 6> tuned{{{"Gamelan (slendro)", "Gamelan (additive)", "Slendro", ""},
                                             {"Gamelan (pelog)", "Gamelan (additive)", "Pelog", ""},
                                             {"Balafon (7-tone)", "Balafon", "Equal 7-tone", ""},
                                             {"Santur (Shur)", "Santur", "Dastgah Shur", ""},
                                             {"Ney (Rast)", "Ney", "Maqam Rast", ""},
                                             {"Harpsichord (meantone)", "Harpsichord (FM 6)", "Meantone", "415"}}};

inline bool uses(const Instrument& i, std::string_view on);  // S7.22, below

inline const std::vector<Instrument>& builtIn()
{
    using detail::fromModules;
    using detail::join;
    using detail::reverb;
    using detail::ensemble;
    using detail::comb;
    using detail::delay;
    static const std::vector<Instrument> list = []
    {
        const auto solo = std::pair<std::string, std::string>{"voice.count", "1"};
        // S5.25: one voice stays centred; with more voices (a "choral" flute, two hands) the notes spread.
        const auto soloSpread = std::pair<std::string, std::string>{"out.spread", "0.4"};
        const auto byVoices = std::pair<std::string, std::string>{"out.spreadmode", "Voices"};
        const auto byKeys = std::pair<std::string, std::string>{"out.spreadmode", "Keys"};
        const auto vibrato = std::pair<std::string, std::string>{"lfo1.rate", "5.5"};
        const auto delayed =
            std::pair<std::string, std::string>{"lfo1.delay", "0.4"};  // S5.24: vibrato after the attack
        // S6.24 (S5.27): a short legato glide on the solo winds and brass, a little longer on the violin (by ear).
        const auto glideShort = std::pair<std::string, std::string>{"keys.glide", "0.04"};
        const auto glideViolin = std::pair<std::string, std::string>{"keys.glide", "0.06"};
        const auto legato = std::pair<std::string, std::string>{"keys.glidemode", "Legato"};
        // S7.16: a little breath under the reeds; velocity brightens (keys.vel added to ENV 2 on the cutoff, scaled by
        // the VCF's Env amount — the cable keeps ENV 2, which it would otherwise replace).
        const auto reedBreath =
            std::vector<std::pair<std::string, std::string>>{{"mix.noise", "0.03"}, {"noise.colour", "Pink"}};
        const std::string velocityBright = "vcf1.cutoff=env2.out+keys.vel@0.4";
        std::vector<Instrument> v;
        // Winds: one voice; breath noise; a comb body that follows the notes (the COMB preset of the name: Key 100 %,
        // from C4).
        v.push_back(fromModules("Flute", join({solo,
                                               glideShort,
                                               legato,
                                               soloSpread,
                                               byVoices,
                                               vibrato,
                                               delayed,
                                               {"mix.noise", "0.06"},
                                               {"noise.colour", "Pink"}},
                                              join(comb("Flute"), reverb("Chamber")))));
        v.push_back(fromModules(
            "Recorder",
            join({solo, glideShort, legato, soloSpread, byVoices, {"mix.noise", "0.04"}, {"noise.colour", "Pink"}},
                 reverb("Small room"))));
        // Spec S5.44 (choice J a): the additive Recorder and Flute — the nine sines of the ADDITIVE preset of the name
        // through MIX 2 In 3; VCO 1 off, the breath noise through VCF 1 as in the plain ones; ENV 1 only holds the VCA
        // open (its release longer than the sines'), the sines' own envelopes shape the note.
        const auto additive = [&](std::string_view preset)
        {
            return join({{"additive.on", "On"},
                         {"mix2.level3", "1"},
                         {"mix.vco1", "0"},
                         {"env1.attack", "0.005"},
                         {"env1.decay", "0.1"},
                         {"env1.sustain", "1"},
                         {"env1.release", "0.4"}},
                        lmw::additive::valuesOf(preset));
        };
        v.push_back(detail::like(
            "Recorder (additive)", "Recorder",
            join(join({solo, glideShort, legato, soloSpread, byVoices}, additive("Recorder")), reverb("Small room")),
            {}, ""));
        v.push_back(detail::like(
            "Flute (additive)", "Flute",
            join(join({solo, glideShort, legato, soloSpread, byVoices}, additive("Flute")), reverb("Chamber")), {},
            ""));
        // S5.44 (J, Phase 78): Pan flute (additive) and Ocarina — the ADDITIVE presets of the name, with their macros.
        // Phase 80: the breath of these four from ADDITIVE Breath (no MIX noise).
        v.push_back(detail::like(
            "Pan flute (additive)", "Recorder",
            join(join({solo, glideShort, legato, soloSpread, byVoices}, additive("Pan flute")), reverb("Chamber")), {},
            ""));
        v.push_back(detail::like(
            "Ocarina", "Recorder",
            join(join({solo, glideShort, legato, soloSpread, byVoices}, additive("Ocarina")), reverb("Small room")), {},
            ""));
        // User 2026-12-13: Clarinet (additive) — the ADDITIVE preset Clarinet with the plain one's breath and comb
        // body.
        v.push_back(detail::like(
            "Clarinet (additive)", "Clarinet",
            join(join(join({solo, glideShort, legato, soloSpread, byVoices}, reedBreath), additive("Clarinet")),
                 join(comb("Clarinet"), reverb("Chamber"))),
            {}, ""));
        // User 2026-12-13 ("add all the presets of the additive also to the main preset menu"): Organ (additive) and
        // Bells (additive), played with chords (8 voices, no breath); the bells' ENV 1 holds as long as the sines ring.
        v.push_back(detail::like("Organ (additive)", "Default",
                                 join(join({{"voice.count", "8"}}, additive("Organ-like")), reverb("Chamber")), {},
                                 ""));
        v.push_back(
            detail::like("Bells (additive)", "Default",
                         join(join(join({{"voice.count", "8"}}, additive("Bell-like")), {{"env1.release", "5"}}),
                              reverb("Concert hall")),
                         {}, ""));
        // Spec S5.44 (L61, Phase 81): brass and more woodwinds from the ADDITIVE presets of the name. Brass without
        // breath noise; Oboe with the plain one's reed breath and comb body; the three world ones (their breath from
        // ADDITIVE Breath) also in Presets > World as their plain ones.
        const auto soloWind =
            std::vector<std::pair<std::string, std::string>>{solo, glideShort, legato, soloSpread, byVoices};
        v.push_back(detail::like("Trumpet (additive)", "Default",
                                 join(join(soloWind, additive("Trumpet")), reverb("Concert hall")), {}, ""));
        v.push_back(detail::like("French horn (additive)", "Default",
                                 join(join(soloWind, additive("French horn")), reverb("Concert hall")), {}, ""));
        v.push_back(detail::like("Trombone", "Default",
                                 join(join(soloWind, additive("Trombone")), reverb("Concert hall")), {}, ""));
        v.push_back(detail::like(
            "Oboe (additive)", "Oboe",
            join(join(join(soloWind, reedBreath), additive("Oboe")), join(comb("Oboe"), reverb("Chamber"))), {}, ""));
        v.push_back(detail::like("Shakuhachi (additive)", "Default",
                                 join(join(soloWind, additive("Shakuhachi")), reverb("Concert hall"))));
        v.push_back(detail::like("Bansuri (additive)", "Default",
                                 join(join(soloWind, additive("Bansuri")), reverb("Chamber"))));
        v.push_back(
            detail::like("Duduk (additive)", "Default", join(join(soloWind, additive("Duduk")), reverb("Chamber"))));
        // Spec S5.44 (L61, Phase 82): plucked Koto and Kalimba (8 voices, spread by keys; ENV 1 holds the VCA while the
        // sines ring, its release as long as theirs) and bowed Erhu (one voice, the violin's glide); also in World.
        const auto plucked = [&](std::string_view preset, std::string_view release)
        {
            return join(join({{"voice.count", "8"}, {"out.spread", "0.4"}, byKeys}, additive(preset)),
                        {{"env1.release", std::string(release)}});
        };
        v.push_back(detail::like("Koto (additive)", "Default", join(plucked("Koto", "1.5"), reverb("Chamber"))));
        v.push_back(
            detail::like("Kalimba (additive)", "Default", join(plucked("Kalimba", "0.8"), reverb("Small room"))));
        v.push_back(detail::like(
            "Erhu (additive)", "Default",
            join(join({solo, glideViolin, legato, soloSpread, byVoices}, additive("Erhu")), reverb("Concert hall"))));
        // Spec S5.44 (L61, Phase 84): struck metal at the Custom ratios, played as the plucked ones; Gamelan and Steel
        // pan also in World, Vibraphone only in Plucked & mallets.
        v.push_back(
            detail::like("Gamelan (additive)", "Default", join(plucked("Gamelan bar", "2"), reverb("Concert hall"))));
        v.push_back(
            detail::like("Steel pan (additive)", "Default", join(plucked("Steel pan", "0.8"), reverb("Chamber"))));
        v.push_back(detail::like("Vibraphone (additive)", "Default",
                                 join(plucked("Vibraphone", "0.4"), reverb("Chamber")), {}, ""));
        v.push_back(fromModules(
            "Oboe", join(join({solo, glideShort, legato, soloSpread, byVoices, vibrato, delayed, {"vco1.shape", "0.1"}},
                              reedBreath),
                         join(comb("Oboe"), reverb("Chamber")))));  // S7.16: Shape 10 % (a little more nasal), breath
        v.push_back(fromModules(
            "Clarinet",
            join(join({solo, glideShort, legato, soloSpread, byVoices, vibrato, delayed, {"vco1.shape", "0.1"}},
                      reedBreath),
                 join(comb("Clarinet"), reverb("Chamber")))));
        v.push_back(fromModules(
            "Bassoon", join(join({solo, glideShort, legato, soloSpread, byVoices, vibrato, delayed}, reedBreath),
                            join(comb("Bassoon"), reverb("Chamber")))));
        // Brass: one voice; VCO 2 slightly detuned for width.
        v.push_back(fromModules("Trumpet",
                                join({solo,
                                      glideShort,
                                      legato,
                                      soloSpread,
                                      byVoices,
                                      vibrato,
                                      delayed,
                                      {"vco2.wave", "Saw"},
                                      {"vco2.tune", "0.06"},
                                      {"mix.vco2", "0.5"}},
                                     reverb("Concert hall")),
                                velocityBright));  // S7.16: harder = brighter
        v.push_back(fromModules("French horn",
                                join({solo,
                                      glideShort,
                                      legato,
                                      soloSpread,
                                      byVoices,
                                      vibrato,
                                      delayed,
                                      {"vco2.wave", "Saw"},
                                      {"vco2.octave", "-1"},
                                      {"vco2.tune", "0.04"},
                                      {"mix.vco2", "0.4"}},
                                     reverb("Concert hall")),
                                velocityBright));
        // Strings.
        v.push_back(fromModules("Violin", join({solo,
                                                glideViolin,
                                                legato,
                                                soloSpread,
                                                byVoices,
                                                vibrato,
                                                delayed,
                                                {"vco2.wave", "Saw"},
                                                {"vco2.tune", "0.05"},
                                                {"mix.vco2", "0.4"}},
                                               reverb("Concert hall"))));
        v.push_back(fromModules("String section", join({{"voice.count", "12"},
                                                        {"out.spread", "0.5"},
                                                        byVoices,
                                                        {"lfo1.rate", "5"},
                                                        {"vco1.fm", "0.12"},
                                                        {"vco2.wave", "Saw"},
                                                        {"vco2.tune", "0.1"},
                                                        {"vco2.fm", "0.12"},
                                                        {"mix.vco2", "0.8"},
                                                        {"vco3.wave", "Saw"},
                                                        {"vco3.tune", "-0.08"},
                                                        {"vco3.fm", "0.12"},
                                                        {"mix.vco3", "0.6"},
                                                        {"vco1.shape", "0.15"},
                                                        {"vco2.shape", "0.15"},
                                                        {"vco3.shape", "0.15"}},  // S7.16: fuller
                                                       join(ensemble("Solina"), reverb("Concert hall")))));  // S7.11
        // Keyboards and plucked.
        v.push_back(fromModules("Organ", join({{"voice.count", "16"},
                                               {"out.spread", "0.4"},
                                               byKeys,
                                               {"vco2.wave", "Sine"},
                                               {"vco2.octave", "+1"},
                                               {"mix.vco2", "0.5"},
                                               {"vco3.wave", "Sine"},
                                               {"vco3.octave", "-1"},
                                               {"mix.vco3", "0.5"},
                                               {"lfo2.rate", "6"},
                                               {"vca.tremolo", "0.15"}},
                                              join(ensemble("Subtle chorus"), reverb("Cathedral")))));  // S7.16: chorus
        v.push_back(fromModules("Piano",
                                join({{"voice.count", "16"},
                                      {"out.spread", "0.4"},
                                      byKeys,
                                      {"vco2.wave", "Triangle"},
                                      {"vco2.tune", "0.03"},
                                      {"mix.vco2", "0.5"}},
                                     reverb("Small room")),
                                velocityBright));  // S7.16
        v.push_back(fromModules("Harpsichord",
                                join({{"voice.count", "12"},
                                      {"out.spread", "0.4"},
                                      byKeys,
                                      {"vco2.wave", "Square"},
                                      {"vco2.octave", "+1"},
                                      {"mix.vco2", "0.3"}},
                                     reverb("Chamber")),
                                velocityBright));
        v.push_back(fromModules(
            "Guitar (plucked)",
            join({{"voice.count", "6"}}, join(join(comb("Guitar (plucked)"), delay("Slapback")), reverb("Ambience")))));
        v.push_back(
            fromModules("Marimba", join({{"voice.count", "8"}, {"out.spread", "0.4"}, byKeys}, reverb("Small room"))));
        v.push_back(fromModules("Pad (slow)", join({{"voice.count", "12"},
                                                    {"out.spread", "0.5"},
                                                    byVoices,
                                                    {"lfo1.rate", "0.3"},
                                                    {"vco1.fm", "0.1"},
                                                    {"vco2.wave", "Saw"},
                                                    {"vco2.tune", "0.12"},
                                                    {"mix.vco2", "0.8"},
                                                    {"lfo2.rate", "0.2"},
                                                    {"vca.tremolo", "0.1"}},
                                                   join(ensemble("Solina"), reverb("Concert hall")))));  // S7.11
        // Beyond the module-preset names (user 2026-11-20/21): voices (FORMANT, S5.16) and FM (PM, S5.20).
        v.push_back({"Choir (aah)",
                     join({{"voice.count", "12"},
                           {"out.spread", "0.5"},
                           byVoices,
                           {"vco1.wave", "Pulse"},
                           {"vco1.fm", "0.1"},
                           {"vco2.wave", "Saw"},
                           {"vco2.tune", "0.1"},
                           {"vco2.fm", "0.1"},
                           {"mix.vco2", "0.7"},
                           {"lfo1.rate", "5"},
                           {"env1.attack", "0.35"},
                           {"env1.decay", "0.3"},
                           {"env1.sustain", "0.9"},
                           {"env1.release", "0.9"},
                           {"formant.vowel", "0"},
                           {"formant.voice", "Alto"},
                           {"formant.res", "0.6"},
                           {"formant.mix", "1"}},
                          reverb("Concert hall")),
                     {}});
        v.push_back({"Male voice (ooo)",
                     join({solo,
                           soloSpread,
                           byVoices,
                           {"vco1.wave", "Pulse"},
                           {"vco1.octave", "-1"},
                           {"vco1.fm", "0.12"},
                           {"lfo1.rate", "5.2"},
                           {"lfo1.delay", "0.4"},
                           {"env1.attack", "0.15"},
                           {"env1.decay", "0.2"},
                           {"env1.sustain", "0.9"},
                           {"env1.release", "0.4"},
                           {"formant.vowel", "4"},
                           {"formant.voice", "Baritone"},
                           {"formant.res", "0.6"},
                           {"formant.mix", "1"}},
                          reverb("Chamber")),
                     {}});
        v.push_back({"Violin (PM vibrato)",
                     join({solo,
                           soloSpread,
                           byVoices,
                           {"vco1.wave", "Saw"},
                           {"vco1.pm", "0.6"},
                           {"vco2.wave", "Saw"},
                           {"vco2.tune", "0.05"},
                           {"vco2.pm", "0.6"},
                           {"mix.vco2", "0.5"},
                           {"lfo1.rate", "5.5"},
                           {"env1.attack", "0.15"},
                           {"env1.decay", "0.3"},
                           {"env1.sustain", "0.9"},
                           {"env1.release", "0.3"},
                           {"vcf1.cutoff", "3000"},
                           {"vcf1.res", "0.2"},
                           {"vcf1.slope", "12 dB"},
                           {"vcf1.key", "0.5"}},
                          reverb("Concert hall")),
                     "vco1.pm=lfo1.out;vco2.pm=lfo1.out;vco3.pm=lfo1.out"});
        // Spec S5.28: pulse-width modulation — two squares at Shape 40 %, LFO 2 moving their widths in opposite
        // directions (the classic PWM string pad).
        v.push_back({"PWM strings",
                     join({{"voice.count", "12"},
                           {"out.spread", "0.5"},
                           byVoices,
                           {"vco1.wave", "Square"},
                           {"vco1.shape", "0.4"},
                           {"vco2.wave", "Square"},
                           {"vco2.tune", "0.08"},
                           {"vco2.shape", "0.4"},
                           {"mix.vco2", "0.8"},
                           {"lfo2.rate", "0.35"},
                           {"lfo1.rate", "5"},
                           {"vco1.fm", "0.08"},
                           {"vco2.fm", "0.08"},
                           {"env1.attack", "0.4"},
                           {"env1.decay", "0.5"},
                           {"env1.sustain", "0.85"},
                           {"env1.release", "1.2"},
                           {"vcf1.cutoff", "3500"},
                           {"vcf1.res", "0.15"}},
                          join(ensemble("Solina"), reverb("Concert hall"))),
                     "vco1.shape=lfo2.out@0.35;vco2.shape=lfo2.out@-0.35"});
        v.push_back({"Electric piano (FM)",
                     join({{"voice.count", "12"},
                           {"out.spread", "0.4"},
                           byKeys,
                           {"vco1.wave", "Sine"},
                           {"vco1.pm", "1.5"},
                           {"vco2.wave", "Sine"},
                           {"mix.vco2", "0"},
                           {"env1.attack", "0.002"},
                           {"env1.decay", "2.5"},
                           {"env1.sustain", "0"},
                           {"env1.release", "0.4"},
                           {"vcf1.cutoff", "2500"},
                           {"vcf1.env", "1.5"},
                           {"vcf1.slope", "12 dB"}},  // S7.16: room for velocity
                          join(delay("Slapback"), reverb("Small room"))),
                     "vco1.pm=vco2.out;" + velocityBright});
        // Spec S5.26 (user 2026-11-26: "add choral flute"; the user's way: 6 voices, two hands, three VCOs with
        // different PM): the Flute modules, VCO 1 through VCF 1 to the left, VCO 2 through VCF 2 to the right and VCO 3
        // unfiltered in the centre (MIX 2), each VCO with its own PM from LFO 1; the voices spread too. By ear.
        {
            auto i = fromModules("Choral flute", join({{"voice.count", "6"},
                                                       soloSpread,
                                                       byVoices,
                                                       vibrato,
                                                       delayed,
                                                       {"vco1.pm", "0.3"},
                                                       {"vco2.wave", "Triangle"},
                                                       {"vco2.tune", "0.07"},
                                                       {"vco2.fm", "0.1"},
                                                       {"vco2.pm", "0.6"},
                                                       {"vco3.wave", "Sine"},
                                                       {"vco3.tune", "-0.05"},
                                                       {"vco3.fm", "0.1"},
                                                       {"vcf2.cutoff", "2500"},
                                                       {"mix2.level1", "1"},
                                                       {"mix2.pan1", "-0.7"},
                                                       {"mix2.level2", "0.9"},
                                                       {"mix2.pan2", "0.7"},
                                                       {"mix2.level3", "0.6"},
                                                       {"mix2.pan3", "0"}},
                                                      join(ensemble("Subtle chorus"), reverb("Concert hall"))));
            i.cables = "vco1.pm=lfo1.out;vco2.pm=lfo1.out;vcf1.in=vco1.out;vcf2.in=vco2.out;"
                       "mix2.in1=vcf1.out;mix2.in2=vcf2.out;mix2.in3=vco3.out";
            v.push_back(std::move(i));
        }
        // Spec S7.16 (Phase 50): Synth presets that show the newer features (by ear, user).
        v.push_back({"Acid bass",
                     join({solo,
                           {"keys.glide", "0.08"},
                           legato,
                           {"vco1.wave", "Saw"},
                           {"vco1.octave", "-1"},
                           {"vcf1.cutoff", "300"},
                           {"vcf1.res", "0.85"},
                           {"vcf1.env", "3"},
                           {"vcf1.slope", "24 dB"},
                           {"env1.attack", "0.001"},
                           {"env1.decay", "0.3"},
                           {"env1.sustain", "0.6"},
                           {"env1.release", "0.1"},
                           {"env2.attack", "0.001"},
                           {"env2.decay", "0.25"},
                           {"env2.sustain", "0"},
                           {"env2.release", "0.1"}},
                          reverb("Ambience")),
                     velocityBright});
        v.push_back({"Filter sine",
                     join({{"voice.count", "8"},
                           {"mix.vco1", "0"},
                           {"vcf1.cutoff", "262"},
                           {"vcf1.res", "1"},
                           {"vcf1.key", "1"},
                           {"env1.attack", "0.01"},
                           {"env1.sustain", "1"},
                           {"env1.release", "0.4"}},
                          reverb("Chamber")),
                     {}});  // S6.27 C: the VCF alone sings, at the key's pitch
        v.push_back({"Hollow lead",
                     join({solo,
                           glideShort,
                           legato,
                           vibrato,
                           delayed,
                           {"vco1.wave", "Saw"},
                           {"vco1.shape", "1"},
                           {"vco2.wave", "Saw"},
                           {"vco2.tune", "0.07"},
                           {"vco2.shape", "0.6"},
                           {"mix.vco2", "0.5"},
                           {"vco1.fm", "0.1"},
                           {"vco2.fm", "0.1"},
                           {"vcf1.cutoff", "2500"},
                           {"vcf1.res", "0.2"}},
                          join(delay("Tape echo"), reverb("Chamber"))),
                     {}});  // S5.28: saw Shape 100 % = hollow
        v.push_back({"Ping-pong pluck",
                     join({{"voice.count", "8"},
                           {"vco1.wave", "Square"},
                           {"vco1.shape", "0.3"},
                           {"env1.attack", "0.001"},
                           {"env1.decay", "0.4"},
                           {"env1.sustain", "0"},
                           {"env1.release", "0.3"},
                           {"env2.attack", "0.001"},
                           {"env2.decay", "0.2"},
                           {"env2.sustain", "0"},
                           {"vcf1.cutoff", "800"},
                           {"vcf1.env", "3"},
                           {"vcf1.res", "0.3"}},
                          join(delay("Ping-pong"), reverb("Ambience"))),
                     {}});
        v.push_back({"Wobble pad",
                     join({{"voice.count", "8"},
                           {"out.spread", "0.5"},
                           byVoices,
                           {"vco1.wave", "Saw"},
                           {"vco2.wave", "Saw"},
                           {"vco2.tune", "0.1"},
                           {"mix.vco2", "0.8"},
                           {"lfo2.wave", "Triangle"},
                           {"lfo2.shape", "0.9"},
                           {"lfo2.rate", "0.5"},
                           {"vcf1.cutoff", "900"},
                           {"vcf1.res", "0.5"},
                           {"vcf1.env", "2"},
                           {"env1.attack", "0.3"},
                           {"env1.sustain", "0.9"},
                           {"env1.release", "1"}},
                          join(ensemble("Subtle chorus"), reverb("Concert hall"))),
                     "vcf1.cutoff=env2.out+lfo2.out@0.6"});  // S5.28: the LFO on a ramp (Shape 90 %) opens the filter
        v.push_back({"Shimmer space",
                     join({{"voice.count", "8"},
                           {"out.spread", "0.5"},
                           byVoices,
                           {"vco1.wave", "Triangle"},
                           {"vco2.wave", "Sine"},
                           {"vco2.octave", "+1"},
                           {"mix.vco2", "0.4"},
                           {"env1.attack", "0.6"},
                           {"env1.sustain", "0.8"},
                           {"env1.release", "2"},
                           {"effects.order", "reverb, comb, ensemble, delay"},  // S7.14: the comb rings on the reverb
                           {"comb.freq", "261.6"},
                           {"comb.key", "1"},
                           {"comb.feedback", "0.85"},
                           {"comb.damping", "0.3"},
                           {"comb.mix", "0.3"}},
                          join(delay("Long ambient"), reverb("Cathedral"))),
                     {}});
        // Spec S7.13 (Phase 37, user 2026-11-26): world instruments, Presets > World. Starting points from the
        // existing modules (a flute, reed, bowed or plucked base); values to be set by ear. Each has its voices
        // and a reverb as the others; one-voice ones spread only when given more voices (S5.25).
        using detail::like;
        using P = std::vector<std::pair<std::string, std::string>>;
        const P breath{{"noise.colour", "Pink"}};
        const P keysSpread{{"out.spread", "0.4"}, byKeys};
        v.push_back(like("Shakuhachi", "Flute",
                         join(P{solo,
                                soloSpread,
                                byVoices,
                                {"vco1.wave", "Sine"},
                                {"vco2.wave", "Triangle"},
                                {"vco2.tune", "0.05"},
                                {"mix.vco2", "0.3"},
                                {"mix.noise", "0.18"},
                                {"env1.attack", "0.12"},
                                {"env1.release", "0.25"},
                                {"lfo1.rate", "5"},
                                {"vco1.fm", "0.15"},
                                {"vco2.fm", "0.15"},
                                {"lfo1.delay", "0.5"},
                                {"formant.voice", "Tenor"},
                                {"formant.vowel", "3"},
                                {"formant.mix", "0.35"}},
                              join(breath, reverb("Concert hall")))));
        v.push_back(like("Bansuri", "Flute",
                         join(P{solo,
                                soloSpread,
                                byVoices,
                                {"vco1.wave", "Sine"},
                                {"mix.noise", "0.1"},
                                {"lfo1.rate", "6"},
                                {"vco1.fm", "0.12"},
                                {"lfo1.delay", "0.3"}},
                              join(breath, reverb("Chamber")))));
        v.push_back(like("Pan flute", "Recorder",
                         join(P{{"voice.count", "4"},
                                {"vco1.wave", "Sine"},
                                {"mix.noise", "0.08"},
                                {"env1.attack", "0.03"},
                                {"env1.release", "0.4"},
                                {"env2.attack", "0.001"},
                                {"env2.decay", "0.08"},
                                {"env2.sustain", "0"},
                                {"vcf1.env", "2"}},
                              join(breath, reverb("Concert hall")))));
        v.push_back(like("Duduk", "Oboe",
                         join(P{solo,
                                soloSpread,
                                byVoices,
                                {"vco1.wave", "Square"},
                                {"vco1.shape", "0.4"},    // S7.16: a 32 % pulse
                                {"vcf1.cutoff", "4000"},  // (was a 12.5 % pulse through 1800 Hz bandpass, formant 0.6:
                                                          // 16 dB too quiet), still nasal
                                {"vcf1.type", "Lowpass"},
                                {"formant.voice", "Tenor"},
                                {"formant.vowel", "3"},
                                {"formant.mix", "0.3"},
                                {"env1.attack", "0.15"},
                                {"lfo1.rate", "4.5"},
                                {"vco1.fm", "0.1"},
                                {"lfo1.delay", "0.6"}},
                              reverb("Chamber"))));
        v.push_back(like("Erhu", "Violin",
                         join(P{solo,
                                soloSpread,
                                byVoices,
                                {"vco1.wave", "Saw"},
                                {"formant.voice", "Alto"},
                                {"formant.vowel", "1"},
                                {"formant.mix", "0.5"},
                                {"env1.attack", "0.08"},
                                {"lfo1.rate", "6.5"},
                                {"vco1.fm", "0.25"},
                                {"lfo1.delay", "0.25"}},
                              reverb("Concert hall"))));
        v.push_back(like("Shamisen", "Guitar (plucked)",
                         join(P{{"voice.count", "3"},
                                {"vco1.wave", "Saw"},
                                {"env1.attack", "0.001"},
                                {"env1.decay", "0.9"},
                                {"env1.sustain", "0"},
                                {"env1.release", "0.25"},
                                {"env2.decay", "0.15"},
                                {"env2.sustain", "0"},
                                {"vcf1.cutoff", "1500"},
                                {"vcf1.env", "3"},
                                {"vcf1.res", "0.3"},
                                {"comb.freq", "261.6"},
                                {"comb.key", "1"},
                                {"comb.feedback", "0.8"},
                                {"comb.damping", "0.1"},
                                {"comb.mix", "0.35"}},
                              reverb("Small room"))));
        v.push_back(like("Koto", "Guitar (plucked)",
                         join(join(P{{"voice.count", "8"},
                                     {"vco1.wave", "Triangle"},
                                     {"vco2.wave", "Saw"},
                                     {"mix.vco2", "0.3"},
                                     {"env1.decay", "1.8"},
                                     {"env1.sustain", "0"},
                                     {"env1.release", "0.6"}},
                                   keysSpread),
                              join(comb("Guitar (plucked)"), reverb("Chamber")))));
        v.push_back(like("Sitar", "Guitar (plucked)",
                         join(P{{"voice.count", "6"},
                                {"vco1.wave", "Saw"},
                                {"vco3.wave", "Saw"},
                                {"vco3.octave", "-1"},
                                {"mix.vco3", "0.25"},
                                {"env1.decay", "3"},
                                {"env1.sustain", "0"},
                                {"env1.release", "1"},
                                {"vcf1.cutoff", "3000"},
                                {"vcf1.res", "0.3"},
                                {"comb.freq", "261.6"},
                                {"comb.key", "1"},
                                {"comb.feedback", "0.9"},
                                {"comb.damping", "0.05"},
                                {"comb.mix", "0.4"}},
                              reverb("Chamber"))));
        v.push_back(like("Oud", "Guitar (plucked)",
                         join(P{{"voice.count", "4"},
                                {"vco1.wave", "Saw"},
                                {"vcf1.cutoff", "1200"},
                                {"env1.decay", "1.2"},
                                {"env1.sustain", "0"}},
                              join(comb("Guitar (plucked)"), reverb("Small room")))));
        v.push_back(like("Kalimba", "Marimba",
                         join(join(P{{"voice.count", "8"},
                                     {"vco1.wave", "Sine"},
                                     {"vco1.pm", "1.2"},
                                     {"vco2.wave", "Sine"},
                                     {"vco2.octave", "+2"},
                                     {"vco2.tune", "0.84"},
                                     {"mix.vco2", "0"},
                                     {"env1.attack", "0.001"},
                                     {"env1.decay", "0.6"},
                                     {"env1.sustain", "0"},
                                     {"env1.release", "0.3"}},
                                   keysSpread),
                              reverb("Small room")),
                         "vco1.pm=vco2.out"));
        v.push_back(like("Gamelan", "Marimba",
                         join(join(P{{"voice.count", "12"},
                                     {"vco1.wave", "Sine"},
                                     {"vco1.pm", "1"},
                                     {"vco2.wave", "Sine"},
                                     {"vco2.octave", "+2"},
                                     {"vco2.tune", "-2.6"},
                                     {"mix.vco2", "0.3"},
                                     {"env1.attack", "0.001"},
                                     {"env1.decay", "4"},
                                     {"env1.sustain", "0"},
                                     {"env1.release", "2"},
                                     {"out.spread", "0.5"},
                                     byKeys},
                                   ensemble("Subtle chorus")),
                              reverb("Concert hall")),
                         "vco1.pm=vco2.out"));
        v.push_back(like("Steel pan", "Marimba",
                         join(join(P{{"voice.count", "8"},
                                     {"vco1.wave", "Sine"},
                                     {"vco1.pm", "0.8"},
                                     {"vco2.wave", "Sine"},
                                     {"vco2.octave", "+1"},
                                     {"mix.vco2", "0"},
                                     {"env1.attack", "0.002"},
                                     {"env1.decay", "1.2"},
                                     {"env1.sustain", "0.1"},
                                     {"env1.release", "0.5"}},
                                   keysSpread),
                              reverb("Chamber")),
                         "vco1.pm=vco2.out"));
        v.push_back(like("Didgeridoo", "Default",
                         join(P{solo,
                                {"vco1.wave", "Pulse"},
                                {"vco1.octave", "-1"},
                                {"vcf1.cutoff", "600"},
                                {"vcf1.res", "0.4"},
                                {"formant.voice", "Bass"},
                                {"formant.vowel", "3"},
                                {"formant.mix", "0.8"},
                                {"lfo2.rate", "1.5"},
                                {"mix.noise", "0.05"},
                                {"noise.colour", "Brown"},
                                {"env1.attack", "0.08"},
                                {"env1.sustain", "1"},
                                {"env1.release", "0.3"}},
                              reverb("Small room")),
                         "formant.vowel=lfo2.out@0.3"));
        // Spec S5.34 (Phase 61): the Sines VCO — two organs and tubular bells (SINES module presets).
        {
            const auto sines = [](std::string_view preset)
            {
                Instrument i;
                detail::addModule(i, "sines", presets::Kind::Sines, preset);
                return i.values;
            };
            v.push_back(like("Church organ", "Organ",
                             join(join(P{{"voice.count", "16"},
                                         {"vco1.wave", "Sines"},
                                         {"env1.attack", "0.03"},
                                         {"env1.release", "0.4"}},
                                       keysSpread),
                                  join(sines("Full organ"), reverb("Cathedral"))),
                             {}, ""));
            v.push_back(like(
                "Jazz organ", "Organ",
                join(
                    join(
                        P{{"voice.count", "16"}, {"vco1.wave", "Sines"}, {"lfo2.rate", "6.5"}, {"vca.tremolo", "0.12"}},
                        keysSpread),
                    join(sines("Jazz 888000000"), join(ensemble("Subtle chorus"), reverb("Small room")))),
                {}, ""));
            v.push_back(like("Tubular bells", "Marimba",
                             join(join(P{{"voice.count", "12"},
                                         {"vco1.wave", "Sines"},
                                         {"env1.attack", "0.002"},
                                         {"env1.decay", "5"},
                                         {"env1.sustain", "0"},
                                         {"env1.release", "2.5"},
                                         {"vcf1.cutoff", "18000"}},
                                       keysSpread),
                                  join(sines("Bells"), reverb("Concert hall"))),
                             {}, ""));
            // Spec S5.37: the music box (PLAYER) — steel tines: Bell partials, a bright short ring; Kalliope: a disc
            // box, a little Chain, a longer ring in a hall. 32 voices (a dense piece).
            v.push_back(like("Music box", "Marimba",
                             join(join(P{{"voice.count", "32"},
                                         {"vco1.wave", "Sines"},
                                         {"vco1.octave", "+1"},
                                         {"env1.attack", "0.001"},
                                         {"env1.decay", "1.2"},
                                         {"env1.sustain", "0"},
                                         {"env1.release", "0.8"},
                                         {"vcf1.cutoff", "18000"},
                                         {"sines.chain", "0.05"}},
                                       keysSpread),
                                  join(sines("Bells"), reverb("Small room"))),
                             {}, ""));
            v.push_back(like("Kalliope", "Marimba",
                             join(join(P{{"voice.count", "32"},
                                         {"vco1.wave", "Sines"},
                                         {"vco1.octave", "+1"},
                                         {"env1.attack", "0.001"},
                                         {"env1.decay", "2.5"},
                                         {"env1.sustain", "0"},
                                         {"env1.release", "1.5"},
                                         {"vcf1.cutoff", "18000"},
                                         {"sines.chain", "0.15"}},
                                       keysSpread),
                                  join(sines("Bells"), reverb("Concert hall"))),
                             {}, ""));
        }
        // Spec S5.38 (Phase 64): RESONATOR instruments — only MIX 2 In 2 (the resonator) sounds; ENV 1 holds while the
        // resonator rings out by itself.
        {
            const auto res = [](std::string_view preset)
            {
                Instrument i;
                detail::addModule(i, "res", presets::Kind::Res, preset);
                return i.values;
            };
            const P strike{{"mix2.level1", "0"},     {"mix2.level2", "1"},  {"voice.count", "8"},
                           {"env1.attack", "0.001"}, {"env1.decay", "5"},   {"env1.sustain", "1"},
                           {"env1.release", "4"},    {"out.spread", "0.3"}, byKeys};
            v.push_back(like("Hand drum", "Default", join(join(strike, res("Conga")), reverb("Small room")), {}, ""));
            v.push_back(like("Tabla", "Default", join(join(strike, res("Tabla")), reverb("Small room")), {}, ""));
            v.push_back(like("Marimba (resonator)", "Default",
                             join(join(strike, res("Marimba bar")), reverb("Chamber")), {}, ""));
            v.push_back(like("Glockenspiel", "Default", join(join(strike, res("Glockenspiel")), reverb("Concert hall")),
                             {}, ""));
            v.push_back(
                like("Gamelan gong", "Default", join(join(strike, res("Gong")), reverb("Concert hall")), {}, ""));
            v.push_back(
                like("Wood block", "Default", join(join(strike, res("Woodblock")), reverb("Small room")), {}, ""));
        }
        // Spec S5.48 (Phase 98): Op FM — a sine carrier and its own modulator per VCO (OPERATOR); ENV 2 into the
        // operator's Index input makes the brightness fall after the attack, as on the classic FM synths. By ear.
        v.push_back({"Tubular bells (FM)",
                     join({{"voice.count", "12"},
                           {"vco1.wave", "Op FM"},
                           {"vco1.ratio", "3.5"},
                           {"vco1.fine", "0.04"},
                           {"vco1.index", "1"},
                           {"env1.attack", "0.002"},
                           {"env1.decay", "5"},
                           {"env1.sustain", "0"},
                           {"env1.release", "3"},
                           {"env2.attack", "0.001"},
                           {"env2.decay", "1.5"},
                           {"env2.sustain", "0"},
                           {"env2.release", "1"}},
                          reverb("Concert hall")),
                     "vco1.index=env2.out@0.4"});
        v.push_back(
            {"DX piano",
             join({{"voice.count", "12"},
                   {"out.spread", "0.4"},
                   byKeys,
                   {"vco1.wave", "Op FM"},
                   {"vco1.ratio", "1"},
                   {"vco1.index", "0.6"},
                   {"vco1.feedback", "0.1"},
                   {"vco2.wave", "Op FM"},
                   {"vco2.ratio", "14"},
                   {"vco2.index", "0"},
                   {"mix.vco2", "0.25"},
                   {"env1.attack", "0.002"},
                   {"env1.decay", "3"},
                   {"env1.sustain", "0"},
                   {"env1.release", "0.5"},
                   {"env2.attack", "0.001"},
                   {"env2.decay", "0.6"},
                   {"env2.sustain", "0"},
                   {"env2.release", "0.3"}},
                  join(delay("Slapback"), reverb("Small room"))),
             "vco1.index=env2.out@0.15+keys.vel@0.08;vco2.index=env2.out@0.3"});  // the tine: a short bright click
        v.push_back({"FM brass",
                     join({{"voice.count", "8"},
                           vibrato,
                           delayed,
                           {"vco1.wave", "Op FM"},
                           {"vco1.ratio", "1"},
                           {"vco1.index", "1.5"},
                           {"vco1.feedback", "0.35"},
                           {"vco1.fm", "0.08"},
                           {"env1.attack", "0.06"},
                           {"env1.decay", "0.3"},
                           {"env1.sustain", "0.8"},
                           {"env1.release", "0.2"},
                           {"env2.attack", "0.08"},
                           {"env2.decay", "0.4"},
                           {"env2.sustain", "0.5"},
                           {"env2.release", "0.2"}},
                          reverb("Chamber")),
                     "vco1.index=env2.out@0.2+keys.vel@0.1"});  // the bite: brighter as the note swells, and harder
        v.push_back({"FM bass",
                     join({solo,
                           {"keys.glide", "0.04"},
                           legato,
                           {"vco1.wave", "Op FM"},
                           {"vco1.octave", "-1"},
                           {"vco1.ratio", "1"},
                           {"vco1.index", "1"},
                           {"vco1.feedback", "0.5"},
                           {"env1.attack", "0.001"},
                           {"env1.decay", "0.6"},
                           {"env1.sustain", "0.5"},
                           {"env1.release", "0.1"},
                           {"env2.attack", "0.001"},
                           {"env2.decay", "0.2"},
                           {"env2.sustain", "0"},
                           {"env2.release", "0.1"}},
                          reverb("Ambience")),
                     "vco1.index=env2.out@0.35"});  // the pluck
        // Spec S5.50 (choice O a, Phase 111): the FM 6 presets as instruments, through MIX 2 In 4 with VCO 1 off; the
        // operators shape the note, ENV 1 only holds the VCA open: its release as long as the longest operator's.
        const auto fm6 = [&](std::string_view preset, std::string_view voices, std::string_view release,
                             std::vector<std::pair<std::string, std::string>> more, std::string cables = {})
        {
            v.push_back({std::string(preset) + " (FM 6)",
                         join(join({{"voice.count", std::string(voices)},
                                    {"fm6.on", "On"},
                                    {"mix2.level4", "1"},
                                    {"mix.vco1", "0"},
                                    {"env1.attack", "0.001"},
                                    {"env1.decay", "0.1"},
                                    {"env1.sustain", "1"},
                                    {"env1.release", std::string(release)}},
                                   lmw::fm6presets::valuesOf(preset)),
                              more),
                         std::move(cables)});
        };
        const auto spread = std::pair<std::string, std::string>{"out.spread", "0.4"};
        fm6("E-piano", "12", "0.5", join({spread, byKeys}, reverb("Small room")));
        fm6("Tubular bells", "12", "3.5", join({spread, byKeys}, reverb("Concert hall")));
        // brass: a little vibrato after the attack, brighter as the mod wheel goes up
        fm6("Brass", "8", "0.25", join({spread, byVoices, vibrato, delayed}, reverb("Chamber")),
            "fm6.fm=lfo1.out@0.006;fm6.index=keys.mod@0.6");
        fm6("Bass", "1", "0.15", join({{"keys.glide", "0.04"}, legato}, reverb("Ambience")));
        fm6("Marimba", "12", "0.7", join({spread, byKeys}, reverb("Chamber")));
        fm6("Harpsichord", "12", "0.15",
            join({spread, byKeys, {"vca.velocity", "0.2"}}, reverb("Chamber")));  // a plucked string: hardly by touch
        fm6("Clavinet", "8", "0.1", reverb("Ambience"));
        fm6("Organ", "12", "0.1", join({{"vca.velocity", "0"}}, reverb("Chamber")));
        fm6("Glass pad", "8", "2.5",
            join(join({{"out.spread", "0.6"}, byVoices}, ensemble("Solina")), reverb("Concert hall")));
        fm6("Log drum", "8", "0.5", join({spread, byKeys}, reverb("Small room")));
        // Spec S5.51 (Phase 112): eight classical and world instruments, FM 6 alone (Celesta, Singing bowl, Balafon,
        // Harmonium), striking the RESONATOR's string (Santur), with its membrane as the stick's thump (Timpani), with
        // ADDITIVE Breath (Ney), through a fixed body resonance (Cor anglais).
        const auto fm6Sound = [&](std::string_view preset, std::string_view voices, std::string_view release,
                                  std::string_view room, bool world,
                                  std::vector<std::pair<std::string, std::string>> more, std::string cables = {})
        {
            fm6(preset, voices, release, join(std::move(more), reverb(room)), std::move(cables));
            v.back().name = std::string(preset);
            v.back().group = world ? "World" : "";
        };
        fm6Sound("Celesta", "12", "0.35", "Chamber", false, {{"out.spread", "0.4"}, {"out.spreadmode", "Keys"}});
        fm6Sound("Singing bowl", "8", "9.5", "Concert hall", true, {{"out.spread", "0.4"}, {"out.spreadmode", "Keys"}});
        fm6Sound("Balafon", "12", "0.4", "Small room", true, {{"out.spread", "0.4"}, {"out.spreadmode", "Keys"}});
        fm6Sound("Harmonium", "12", "0.12", "Small room", true,
                 {{"out.spread", "0.4"}, {"out.spreadmode", "Keys"}, {"vca.velocity", "0"}}, "fm6.index=keys.mod@0.6");
        fm6Sound("Santur", "12", "4", "Chamber", true,
                 {{"out.spread", "0.4"},
                  {"out.spreadmode", "Keys"},
                  {"mix2.level2", "0.5"},
                  {"mix2.level4", "1"},
                  {"res.model", "String"},
                  {"res.tune", "261.6"},
                  {"res.key", "1"},
                  {"res.decay", "5"},
                  {"res.damping", "0.3"},
                  {"res.position", "0.15"},
                  {"res.level", "1"}},
                 "res.in=fm6.out@0.01");
        // Spec S5.57 (Phase 128): the FM 6 pluck strikes the RESONATOR's string (as Santur), the string rings; 6 voices
        // (six strings); the mod wheel brightens (nail / near the bridge).
        fm6("Classical guitar", "6", "0.4",
            join({{"out.spread", "0.3"},
                  {"out.spreadmode", "Keys"},
                  {"keys.glide", "0"},
                  {"mix2.level2", "1"},
                  {"mix2.level4", "0.4"},
                  {"res.model", "String"},
                  {"res.tune", "261.6"},
                  {"res.key", "1"},
                  {"res.decay", "4.5"},
                  {"res.damping", "0.15"},
                  {"res.position", "0.13"},
                  {"res.strike", "Noise"},
                  {"res.hardness", "0.75"},
                  {"res.level", "1"}},
                 reverb("Chamber")),
            "res.in=fm6.out@0.01;fm6.index=keys.mod@0.5");
        fm6Sound("Timpani", "8", "1.3", "Concert hall", false,
                 {{"out.spread", "0.2"},
                  {"out.spreadmode", "Keys"},
                  {"mix2.level2", "1"},
                  {"res.model", "Membrane"},
                  {"res.tune", "230"},
                  {"res.key", "1"},
                  {"res.decay", "0.2"},
                  {"res.damping", "0.6"},
                  {"res.strike", "Mallet"},
                  {"res.hardness", "0.35"},
                  {"res.level", "1"}});
        fm6Sound("Ney", "1", "0.15", "Chamber", true,
                 {{"out.spread", "0.4"},
                  {"out.spreadmode", "Voices"},
                  {"keys.glide", "0.04"},
                  {"keys.glidemode", "Legato"},
                  {"mix2.level3", "1"},
                  {"additive.on", "On"},
                  {"additive.level1", "0"},
                  {"mix2.level4", "0.6"},
                  {"additive.breath", "1"},
                  {"additive.breathtone", "2"},
                  {"additive.breathwidth", "1.5"},
                  {"additive.breathattack", "0.015"},
                  {"additive.breathdecay", "0.12"},
                  {"additive.breathsustain", "0.4"},
                  {"additive.breathrelease", "0.1"},
                  {"vca.velocity", "0.6"},
                  {"lfo1.rate", "4.6"},
                  {"lfo1.delay", "0.7"}},
                 "fm6.fm=lfo1.out@0.009;fm6.index=keys.mod@0.8");
        fm6Sound("Cor anglais", "1", "0.12", "Chamber", false,
                 {{"out.spread", "0.4"},
                  {"out.spreadmode", "Voices"},
                  {"keys.glide", "0.04"},
                  {"keys.glidemode", "Legato"},
                  {"mix2.level1", "1"},
                  {"mix2.level4", "0.4"},
                  {"vcf1.type", "Bandpass"},
                  {"vcf1.cutoff", "1000"},
                  {"vcf1.res", "0.45"},
                  {"vcf1.key", "0"},
                  {"vcf1.slope", "12 dB"},
                  {"lfo1.rate", "5.2"},
                  {"lfo1.delay", "0.4"}},
                 "vcf1.in=fm6.out;fm6.fm=lfo1.out@0.007;fm6.index=keys.mod@0.6");
        // Spec S5.56 (Phase 122): woodwinds played by FM 6, 8 voices; the air from ADDITIVE Breath as in Ney (its sines
        // silent, MIX 2 In 3): `breath` 0..1, strong for the flutes, weak for the reeds; vibrato after the attack, the
        // mod wheel brightens.
        const auto fm6Wind = [&](std::string_view preset, std::string_view release, std::string_view breath,
                                 std::string_view tone, std::string_view width, std::string_view vibratoDepth,
                                 bool world)
        {
            fm6(preset, "8", release,
                join({spread,
                      byVoices,
                      vibrato,
                      delayed,
                      {"vca.velocity", "0.5"},
                      {"mix2.level3", "1"},
                      {"additive.on", "On"},
                      {"additive.level1", "0"},
                      {"additive.breath", std::string(breath)},
                      {"additive.breathtone", std::string(tone)},
                      {"additive.breathwidth", std::string(width)},
                      {"additive.breathattack", "0.015"},
                      {"additive.breathdecay", "0.12"},
                      {"additive.breathsustain", "0.4"},
                      {"additive.breathrelease", "0.1"}},
                     reverb("Chamber")),
                "fm6.fm=lfo1.out@" + std::string(vibratoDepth) + ";fm6.index=keys.mod@0.6");
            v.back().group = world ? "World" : "";
        };
        fm6Wind("Flute", "0.12", "0.8", "2", "1.5", "0.006", false);
        fm6Wind("Piccolo", "0.1", "0.6", "2", "1.5", "0.005", false);
        fm6Wind("Recorder", "0.08", "0.5", "2", "2", "0.004", false);
        fm6Wind("Pan flute", "0.12", "1", "2", "1.2", "0.005", true);
        fm6Wind("Shakuhachi", "0.15", "1", "2", "1", "0.009", true);
        fm6Wind("Bansuri", "0.15", "0.8", "2", "1.5", "0.008", true);
        fm6Wind("Clarinet", "0.1", "0.2", "3", "3", "0.004", false);
        fm6Wind("Bass clarinet", "0.12", "0.2", "3", "3", "0.004", false);
        fm6Wind("Alto sax", "0.1", "0.25", "3", "2", "0.007", false);
        fm6Wind("Tenor sax", "0.12", "0.25", "3", "2", "0.007", false);
        fm6Wind("Oboe", "0.08", "0.15", "4", "3", "0.006", false);
        fm6Wind("Bassoon", "0.1", "0.15", "3", "3", "0.005", false);
        fm6Wind("Duduk", "0.15", "0.3", "2", "2", "0.008", true);
        // Spec S7.16: every instrument's family (world ones by how they are played).
        const std::vector<std::pair<std::string_view, std::vector<std::string_view>>> byFamily{
            {"Woodwinds",
             {"Flute",
              "Recorder",
              "Recorder (additive)",
              "Flute (additive)",
              "Pan flute (additive)",
              "Ocarina",
              "Oboe",
              "Clarinet",
              "Clarinet (additive)",
              "Bassoon",
              "Choral flute",
              "Shakuhachi",
              "Bansuri",
              "Pan flute",
              "Duduk",
              "Oboe (additive)",
              "Shakuhachi (additive)",
              "Bansuri (additive)",
              "Duduk (additive)",
              "Ney",
              "Cor anglais",
              "Flute (FM 6)",
              "Piccolo (FM 6)",
              "Recorder (FM 6)",
              "Pan flute (FM 6)",
              "Shakuhachi (FM 6)",
              "Bansuri (FM 6)",
              "Clarinet (FM 6)",
              "Bass clarinet (FM 6)",
              "Alto sax (FM 6)",
              "Tenor sax (FM 6)",
              "Oboe (FM 6)",
              "Bassoon (FM 6)",
              "Duduk (FM 6)"}},  // L61 (Phase 81); S5.56 (Phase 122)
            {"Brass",
             {"Trumpet", "French horn", "Didgeridoo", "Trumpet (additive)", "French horn (additive)", "Trombone",
              "FM brass", "Brass (FM 6)"}},  // L61 (Phase 81)
            {"Strings",
             {"Violin", "Violin (PM vibrato)", "String section", "Erhu", "Erhu (additive)"}},  // L61 (Phase 82)
            {"Keyboards",
             {"Organ", "Piano", "Harpsichord", "Electric piano (FM)", "Church organ", "Jazz organ", "Tubular bells",
              "Organ (additive)", "Bells (additive)", "Tubular bells (FM)", "DX piano",  // S5.34; S5.48
              "E-piano (FM 6)", "Tubular bells (FM 6)", "Harpsichord (FM 6)", "Clavinet (FM 6)", "Organ (FM 6)",
              "Celesta", "Harmonium"}},
            {"Plucked & mallets",
             {"Guitar (plucked)",
              "Marimba",
              "Shamisen",
              "Koto",
              "Sitar",
              "Oud",
              "Kalimba",
              "Gamelan",
              "Steel pan",
              "Music box",
              "Kalliope",
              "Koto (additive)",
              "Kalimba (additive)",  // S5.37; L61 (Phase 82)
              "Gamelan (additive)",
              "Steel pan (additive)",
              "Vibraphone (additive)",
              "Marimba (FM 6)",
              "Balafon",
              "Santur",
              "Classical guitar (FM 6)"}},  // L61 (Phase 84); S5.57
            {"Percussion",
             {"Hand drum", "Tabla", "Marimba (resonator)", "Glockenspiel", "Gamelan gong", "Wood block",
              "Log drum (FM 6)", "Singing bowl", "Timpani"}},  // S5.38
            {"Voices", {"Choir (aah)", "Male voice (ooo)"}},
            {"Synth",
             {"Pad (slow)", "PWM strings", "Acid bass", "Filter sine", "Hollow lead", "Ping-pong pluck", "Wobble pad",
              "Shimmer space", "FM bass", "Bass (FM 6)", "Glass pad (FM 6)"}}};
        // Spec S7.20 (Phase 97, user 2026-12-18): OUT Volume per instrument so each sounds as loud as the others —
        // K-weighted loudness (BS.1770; Percussion over 100 ms) of three notes in its range, measured through the whole
        // plugin (host test 4h-2), every one set to the median of all (was S7.16: plain RMS of C4 against String
        // section).
        const std::vector<std::pair<std::string_view, std::string_view>> volume{
            {"Flute", "0.319"},
            {"Recorder", "0.333"},
            {"Oboe", "0.418"},
            {"Clarinet", "0.392"},
            {"Bassoon", "0.860"},
            {"Trumpet", "0.665"},
            {"French horn", "0.513"},
            {"Violin", "0.520"},
            {"String section", "0.489"},
            {"Organ", "0.418"},
            {"Piano", "0.317"},
            {"Harpsichord", "0.830"},
            {"Guitar (plucked)", "0.501"},
            {"Marimba", "0.998"},
            {"Pad (slow)", "0.828"},
            {"Choir (aah)", "0.609"},
            {"Male voice (ooo)", "0.701"},
            {"Violin (PM vibrato)", "0.479"},
            {"PWM strings", "0.514"},
            {"Electric piano (FM)", "0.541"},
            {"Tubular bells (FM)", "0.235"},
            {"DX piano", "0.415"},
            {"FM brass", "0.279"},
            {"FM bass", "0.530"},  // S5.48
            {"Choral flute", "0.366"},
            {"Acid bass", "1.828"},
            {"Filter sine", "0.455"},
            {"Hollow lead", "1.110"},
            {"Ping-pong pluck", "1.359"},
            {"Wobble pad", "0.964"},
            {"Shimmer space", "0.397"},
            {"Shakuhachi", "0.424"},
            {"Bansuri", "0.349"},
            {"Pan flute", "0.304"},
            {"Duduk", "0.809"},
            {"Erhu", "0.797"},
            {"Shamisen", "0.529"},
            {"Koto", "0.406"},
            {"Sitar", "0.311"},
            {"Oud", "0.428"},
            {"Kalimba", "0.671"},
            {"Gamelan", "0.863"},
            {"Steel pan", "0.567"},
            {"Didgeridoo", "1.536"},
            {"Church organ", "0.906"},  // S5.34 (measured in Phase 61)
            {"Jazz organ", "0.667"},
            {"Tubular bells", "2.022"},
            {"Music box", "1.581"},  // S5.37 (measured in Phase 63)
            {"Kalliope", "1.862"},
            {"Hand drum", "2.687"},  // S5.38 (measured in Phase 64)
            {"Tabla", "0.857"},
            {"Marimba (resonator)", "3.834"},
            {"Glockenspiel", "0.563"},
            {"Gamelan gong", "0.895"},
            {"Wood block", "2.638"},
            {"Recorder (additive)", "0.364"},  // S5.44 (measured in Phase 77)
            {"Flute (additive)", "0.431"},
            {"Pan flute (additive)", "0.331"},  // S5.44 H (measured in Phase 78)
            {"Ocarina", "0.268"},
            {"Clarinet (additive)", "0.867"},  // user 2026-12-13; Phase 80 with Fill (measured)
            {"Organ (additive)", "0.816"},     // user 2026-12-13; Phase 80 with Fill (measured)
            {"Bells (additive)", "1.736"},
            {"Trumpet (additive)", "1.225"},  // L61 (measured in Phase 81)
            {"French horn (additive)", "0.789"},
            {"Trombone", "1.175"},
            {"Oboe (additive)", "0.844"},
            {"Shakuhachi (additive)", "0.413"},
            {"Bansuri (additive)", "0.338"},
            {"Duduk (additive)", "0.733"},
            {"Koto (additive)", "2.085"},     // L61 (measured in Phase 82)
            {"Kalimba (additive)", "0.992"},  // Phase 84: retuned (+0.9 dB)
            {"Erhu (additive)", "0.874"},
            {"Gamelan (additive)", "1.194"},  // L61 (measured in Phase 84)
            {"Steel pan (additive)", "1.119"},
            {"Vibraphone (additive)", "0.715"},
            {"E-piano (FM 6)", "0.581"},
            {"Tubular bells (FM 6)", "0.732"},
            {"Brass (FM 6)", "0.482"},
            {"Bass (FM 6)", "0.542"},
            {"Marimba (FM 6)", "0.936"},
            {"Harpsichord (FM 6)", "0.482"},
            {"Clavinet (FM 6)", "0.477"},
            {"Organ (FM 6)", "0.529"},
            {"Glass pad (FM 6)", "0.666"},
            {"Log drum (FM 6)", "0.996"},
            {"Celesta", "0.483"},
            {"Singing bowl", "0.646"},
            {"Balafon", "1.403"},
            {"Harmonium", "0.336"},
            {"Santur", "0.962"},
            {"Classical guitar (FM 6)", "0.358"},  // S5.57
            {"Timpani", "0.967"},
            {"Ney", "0.631"},
            {"Cor anglais", "0.408"},   // FM 6: S5.50 (measured in Phase 111)
            {"Flute (FM 6)", "0.327"},  // S5.56 (measured in Phase 122)
            {"Piccolo (FM 6)", "0.251"},
            {"Recorder (FM 6)", "0.300"},
            {"Pan flute (FM 6)", "0.316"},
            {"Shakuhachi (FM 6)", "0.363"},
            {"Bansuri (FM 6)", "0.317"},
            {"Clarinet (FM 6)", "0.228"},
            {"Bass clarinet (FM 6)", "0.245"},
            {"Alto sax (FM 6)", "0.362"},
            {"Tenor sax (FM 6)", "0.377"},
            {"Oboe (FM 6)", "0.401"},
            {"Bassoon (FM 6)", "0.372"},
            {"Duduk (FM 6)", "0.400"},
            {"Flute (all)", "0.164"},  // S7.23 (measured in Phase 123)
            {"Recorder (all)", "0.153"},
            {"Pan flute (all)", "0.143"},
            {"Shakuhachi (all)", "0.181"},
            {"Bansuri (all)", "0.134"},
            {"Duduk (all)", "0.345"},
            {"Clarinet (all)", "0.370"},
            {"Oboe (all)", "0.573"},
            {"Bassoon (all)", "0.790"},
            {"Trumpet (all)", "1.467"},
            {"French horn (all)", "0.742"},
            {"Erhu (all)", "0.740"},
            {"Koto (all)", "1.493"},
            {"Kalimba (all)", "0.637"},
            {"Steel pan (all)", "0.633"},
            {"Gamelan (all)", "0.921"},
            {"Marimba (all)", "4"},  // the most out.gain allows (-1.6 dB)
            {"Organ (all)", "0.437"},
            {"Harpsichord (all)", "0.899"},
            {"Tubular bells (all)", "1.309"}};
        for (auto& i : v)
        {
            for (const auto& [name, gain] : volume)
            {
                if (i.name == name)
                {
                    i.values.emplace_back("out.gain", std::string(gain));
                }
            }
        }
        for (auto& i : v)
        {
            for (const auto& [family, names] : byFamily)
            {
                for (const auto n : names)
                {
                    if (i.name == n)
                    {
                        i.family = std::string(family);
                    }
                }
            }
        }
        // Spec S5.55 J (Phase 117): instruments in their own tuning, else as the one they are made from.
        for (const auto& t : tuned)
        {
            const auto from = std::find_if(v.begin(), v.end(),
                                           [&t](const Instrument& i)
                                           {
                                               return i.name == t.from;
                                           });
            if (from == v.end())
            {
                continue;
            }
            Instrument i = *from;
            i.name = std::string(t.name);
            i.scale = std::string(t.scale);
            const auto* b = dsp::findBuiltInScale(t.scale);
            i.values.emplace_back("keys.scale", "On");
            i.values.emplace_back("keys.root", dsp::rootNames[static_cast<std::size_t>(b != nullptr ? b->root : 0)]);
            if (!t.a4.empty())
            {
                i.values.emplace_back("keys.a4", std::string(t.a4));
            }
            v.push_back(std::move(i));
        }
        // Spec S7.23 (Phase 123): "<name> (all)" — the variants on different modules played together. They meet at
        // MIX 2 (In 1 the VCO / VCF path, In 2 RESONATOR, In 3 ADDITIVE, In 4 FM 6): ENV 1, effects, LFO, VCA from the
        // plain one; each other part brings only its own module's values and its cables; each part's MIX 2 level x its
        // own out.gain / the largest, so each sounds as loud as alone; one Breath (the stronger); 8 voices, no glide.
        struct Combo
        {
            std::string_view name;
            std::vector<std::string_view> parts;  // the plain one first
        };
        const std::vector<Combo> combos{
            {"Flute", {"Flute", "Flute (additive)", "Flute (FM 6)"}},
            {"Recorder", {"Recorder", "Recorder (additive)", "Recorder (FM 6)"}},
            {"Pan flute", {"Pan flute", "Pan flute (additive)", "Pan flute (FM 6)"}},
            {"Shakuhachi", {"Shakuhachi", "Shakuhachi (additive)", "Shakuhachi (FM 6)"}},
            {"Bansuri", {"Bansuri", "Bansuri (additive)", "Bansuri (FM 6)"}},
            {"Duduk", {"Duduk", "Duduk (additive)", "Duduk (FM 6)"}},
            {"Clarinet", {"Clarinet", "Clarinet (additive)", "Clarinet (FM 6)"}},
            {"Oboe", {"Oboe", "Oboe (additive)", "Oboe (FM 6)"}},
            {"Bassoon", {"Bassoon", "Bassoon (FM 6)"}},
            {"Trumpet", {"Trumpet", "Trumpet (additive)"}},
            {"French horn", {"French horn", "French horn (additive)"}},
            {"Erhu", {"Erhu", "Erhu (additive)"}},
            {"Koto", {"Koto", "Koto (additive)"}},
            {"Kalimba", {"Kalimba", "Kalimba (additive)"}},
            {"Steel pan", {"Steel pan", "Steel pan (additive)"}},
            {"Gamelan", {"Gamelan", "Gamelan (additive)"}},
            {"Marimba", {"Marimba", "Marimba (resonator)", "Marimba (FM 6)"}},
            {"Organ", {"Organ", "Organ (additive)", "Organ (FM 6)"}},
            {"Harpsichord", {"Harpsichord", "Harpsichord (FM 6)"}},
            {"Tubular bells", {"Tubular bells", "Tubular bells (FM 6)"}}};  // not "(FM)": VCO 1 as the plain one
        const auto find = [&v](std::string_view name) -> const Instrument*
        {
            for (const auto& i : v)
            {
                if (i.name == name)
                {
                    return &i;
                }
            }
            return nullptr;
        };
        const auto last = [](const Instrument& i, std::string_view key, std::string fallback) -> std::string
        {
            for (auto it = i.values.rbegin(); it != i.values.rend(); ++it)
            {
                if (it->first == key)
                {
                    return it->second;
                }
            }
            return fallback;
        };
        const auto number = [](const std::string& s)
        {
            return std::strtod(s.c_str(), nullptr);
        };
        const auto text = [](double x)
        {
            char b[32];
            std::snprintf(b, sizeof b, "%.3g", x);
            return std::string(b);
        };
        std::vector<Instrument> made;
        for (const auto& c : combos)
        {
            std::vector<const Instrument*> parts;
            for (const auto n : c.parts)
            {
                parts.push_back(find(n));
            }
            if (std::find(parts.begin(), parts.end(), nullptr) != parts.end())
            {
                continue;
            }
            const auto gainOf = [&](const Instrument& i)
            {
                return number(last(i, "out.gain", "0.8"));
            };
            double top = 0.0;
            for (const auto* p : parts)
            {
                top = std::max(top, gainOf(*p));
            }
            const Instrument& plain = *parts.front();
            Instrument i = plain;
            i.name = std::string(c.name) + " (all)";
            const Instrument *additivePart = nullptr, *fm6Part = nullptr;
            for (const auto* p : parts)
            {
                if (p != &plain && uses(*p, "fm6.on"))
                {
                    fm6Part = p;
                }
                else if (p != &plain && uses(*p, "additive.on"))
                {
                    additivePart = p;
                }
            }
            const auto copyModule = [&](const Instrument& from, std::string_view prefix)
            {
                for (const auto& [key, value] : from.values)
                {
                    if (key.rfind(prefix, 0) == 0)
                    {
                        i.values.emplace_back(key, value);
                    }
                }
            };
            const auto addCables = [&](const Instrument& from)
            {
                if (!from.cables.empty())
                {
                    i.cables += (i.cables.empty() ? "" : ";") + from.cables;
                }
            };
            const auto level = [&](const Instrument& from, int input)
            {
                const auto key = "mix2.level" + std::to_string(input);
                return number(last(from, key, input == 1 ? "1" : "0")) * gainOf(from) / top;
            };
            i.values.emplace_back("mix2.level1", text(level(plain, 1)));
            for (const auto* p : parts)
            {
                if (p == &plain)
                {
                    continue;
                }
                if (p == fm6Part)
                {
                    copyModule(*p, "fm6.");
                    i.values.emplace_back("mix2.level4", text(level(*p, 4)));
                    const bool breath = number(last(*p, "additive.breath", "0")) > 0;
                    if (breath && additivePart == nullptr)
                    {  // its breath is its own ADDITIVE (sines silent)
                        copyModule(*p, "additive.");
                        i.values.emplace_back("mix2.level3", text(level(*p, 3)));
                    }
                }
                else if (p == additivePart)
                {
                    copyModule(*p, "additive.");
                    i.values.emplace_back("mix2.level3", text(level(*p, 3)));
                }
                else
                {  // the RESONATOR one
                    copyModule(*p, "res.");
                    i.values.emplace_back("mix2.level2", text(level(*p, 2)));
                }
                addCables(*p);
            }
            if (additivePart != nullptr && fm6Part != nullptr &&
                number(last(*fm6Part, "additive.breath", "0")) > number(last(*additivePart, "additive.breath", "0")))
            {  // one Breath: the stronger one's
                for (const auto& [key, value] : fm6Part->values)
                {
                    if (key.rfind("additive.breath", 0) == 0)
                    {
                        i.values.emplace_back(key, value);
                    }
                }
            }
            i.values.emplace_back("voice.count", "8");
            i.values.emplace_back("keys.glide", "0");
            i.values.emplace_back("out.gain", text(top));
            made.push_back(std::move(i));
        }
        for (auto& i : made)
        {
            for (const auto& [name, gain] : volume)
            {
                if (i.name == name)
                {
                    i.values.emplace_back("out.gain", std::string(gain));  // measured (host test 4h-2)
                }
            }
            v.push_back(std::move(i));
        }
        return v;
    }();
    return list;
}

// Spec S7.20 (Phase 97): the playing range of an instrument (MIDI notes, low and high), for the loudness check:
// the three notes at 1/4, 1/2 and 3/4 of it. The family's range, or the instrument's own where it does not fit.
struct Range
{
    int low = 48, high = 84;
};

inline Range rangeOf(std::string_view name, std::string_view family) noexcept
{
    static constexpr std::pair<std::string_view, Range> own[]{
        {"Bassoon", {34, 72}},
        {"Didgeridoo", {36, 48}},
        {"Trombone", {40, 72}},
        {"French horn", {41, 77}},
        {"French horn (additive)", {41, 77}},
        {"Recorder", {72, 96}},
        {"Recorder (additive)", {72, 96}},
        {"Pan flute", {67, 96}},
        {"Pan flute (additive)", {67, 96}},
        {"Ocarina", {72, 91}},
        {"Duduk", {55, 79}},
        {"Duduk (additive)", {55, 79}},
        {"String section", {43, 88}},
        {"Erhu", {62, 93}},
        {"Erhu (additive)", {62, 93}},
        {"Tubular bells", {60, 77}},
        {"Tubular bells (FM)", {60, 77}},
        {"FM bass", {28, 55}},
        {"Bass (FM 6)", {28, 55}},
        {"Tubular bells (FM 6)", {60, 77}},
        {"Log drum (FM 6)", {36, 72}},
        // S7.21: real instruments where the family's range is off
        {"Clarinet", {50, 91}},
        {"Clarinet (additive)", {50, 91}},
        {"Oboe", {58, 91}},
        {"Oboe (additive)", {58, 91}},
        {"Trumpet", {54, 84}},
        {"Trumpet (additive)", {54, 84}},
        {"Guitar (plucked)", {40, 83}},
        {"Harpsichord", {29, 89}},
        {"Harpsichord (FM 6)", {29, 89}},
        {"Vibraphone (additive)", {53, 89}},
        {"Shakuhachi", {62, 93}},
        {"Shakuhachi (additive)", {62, 93}},
        {"Kalimba", {60, 88}},
        {"Kalimba (additive)", {60, 88}},
        {"Steel pan", {60, 91}},
        {"Steel pan (additive)", {60, 91}},
        {"Celesta", {60, 108}},
        {"Singing bowl", {48, 72}},
        {"Balafon", {48, 84}},
        {"Harmonium", {48, 84}},
        {"Santur", {52, 89}},
        {"Timpani", {38, 60}},
        {"Ney", {62, 91}},
        {"Cor anglais", {52, 81}},
        // S5.56: the FM 6 woodwinds as the plain ones, the new by their range
        {"Recorder (FM 6)", {72, 96}},
        {"Classical guitar (FM 6)", {40, 83}},  // S5.57: E2-B5
        {"Pan flute (FM 6)", {67, 96}},
        {"Duduk (FM 6)", {55, 79}},
        {"Clarinet (FM 6)", {50, 91}},
        {"Oboe (FM 6)", {58, 91}},
        {"Shakuhachi (FM 6)", {62, 93}},
        {"Bassoon (FM 6)", {34, 72}},
        {"Piccolo (FM 6)", {74, 108}},
        {"Alto sax (FM 6)", {49, 80}},
        {"Tenor sax (FM 6)", {44, 75}},
        {"Bass clarinet (FM 6)", {38, 77}},
        {"Glockenspiel", {79, 108}},
        {"Music box", {60, 96}},
        {"Gamelan gong", {36, 60}},
        {"Male voice (ooo)", {41, 67}},
        {"Choir (aah)", {48, 81}},
        {"Acid bass", {28, 55}},
        {"Church organ", {36, 96}},
        {"Hand drum", {48, 72}},
        {"Tabla", {48, 72}},
        {"Wood block", {60, 84}}};
    if (name.size() > 6 && name.substr(name.size() - 6) == " (all)")
    {  // S7.23: as the plain one
        name = name.substr(0, name.size() - 6);
    }
    for (const auto& t : tuned)
    {  // S5.55: as the instrument it is made from
        if (t.name == name)
        {
            name = t.from;
        }
    }
    for (const auto& [n, r] : own)
    {
        if (n == name)
        {
            return r;
        }
    }
    static constexpr std::pair<std::string_view, Range> byFamily[]{
        {"Woodwinds", {60, 96}},         {"Brass", {52, 84}},      {"Strings", {55, 93}}, {"Keyboards", {36, 96}},
        {"Plucked & mallets", {48, 88}}, {"Percussion", {48, 84}}, {"Voices", {48, 79}},  {"Synth", {36, 84}}};
    for (const auto& [f, r] : byFamily)
    {
        if (f == family)
        {
            return r;
        }
    }
    return {};
}

inline std::array<int, 3> loudnessNotes(Range r) noexcept
{  // 1/4, 1/2 and 3/4 up the range
    const int span = r.high - r.low;
    return {r.low + span / 4, r.low + span / 2, r.low + (3 * span) / 4};
}

// Spec S7.21: "Celesta: most natural from C4 to C8. ..." for the built-in instrument of that name; empty for another
// name and for the Synth family (no instrument to be true to).
inline std::string rangeText(std::string_view name)
{
    static constexpr std::pair<std::string_view, std::string_view> how[]{
        {"Celesta", "Harder is a little brighter; the dampers stop the note at key up."},
        {"Singing bowl", "Single notes, left to ring; it rings on after key up."},
        {"Balafon", "Short and dry; repeat a key for a long note."},
        {"Harmonium", "Chords and drones; not by touch; the mod wheel is the bellows."},
        {"Santur", "Fast repeated strokes; the strings ring on after key up."},
        {"Timpani", "One or two notes at a time; harder is brighter; repeat a key for a roll."},
        {"Ney", "One voice: legato lines; softer notes have more air; the mod wheel blows harder."},
        {"Cor anglais", "One voice: legato lines; the mod wheel blows harder."},
        {"Gamelan (slendro)", "Slendro on the black keys, from F sharp."},
        {"Gamelan (pelog)", "Pelog on the white keys, from C."},
        {"Balafon (7-tone)", "Seven equal steps on the white keys."},
        {"Santur (Shur)", "Shur on D: E is about a third of a tone low, A flat plays A koron."},
        {"Ney (Rast)", "Rast on C: E and B are half-flat. Root moves it."},
        {"Harpsichord (meantone)",
         "A4 = 415 Hz, a semitone low; pure thirds from E flat to G sharp, best in C, G, D, F."}};
    for (const auto& i : builtIn())
    {
        if (i.name != name || i.family == "Synth")
        {
            continue;
        }
        const Range r = rangeOf(i.name, i.family);
        std::string s = i.name + ": most natural from " + dsp::noteName(r.low) + " to " + dsp::noteName(r.high) + ".";
        for (const auto& [n, text] : how)
        {
            if (n == name)
            {
                s += " " + std::string(text);
            }
        }
        if (i.name.ends_with(" (all)"))
        {  // S7.23 E a: which MIX 2 fader is which part
            bool res = false, add = false, fm = false;
            for (const auto& [key, value] : i.values)
            {
                res = res || key.rfind("res.", 0) == 0;
                add = add || (key == "additive.on" && value == "On");
                fm = fm || (key == "fm6.on" && value == "On");
            }
            s += " Parts on MIX 2: Level 1 the VCO one";
            s += res ? ", Level 2 RESONATOR" : "";
            s += add ? ", Level 3 ADDITIVE" : "";
            s += fm ? ", Level 4 FM 6" : "";
            s += ".";
        }
        return s;
    }
    return {};
}

// Spec S7.22 (Phase 118): does the instrument switch module `on` ("additive.on", "fm6.on") on?
inline bool uses(const Instrument& i, std::string_view on)
{
    for (const auto& [key, value] : i.values)
    {
        if (key == on)
        {
            return value == "On";
        }
    }
    return false;
}

// Spec S7.22: one submenu of the Presets and LAYER menus. In a family the world instruments follow a separator.
struct Submenu
{
    std::string title;
    std::vector<std::size_t> items;  // indexes into builtIn(), A–Z ignoring case
    std::vector<std::size_t> world;  // a family's world instruments (below a separator), A–Z
};

// The submenus in menu order: the families, then World, Additive, FM 6 and All (every built-in once).
inline std::vector<Submenu> menu()
{
    const auto& list = builtIn();
    const auto order = presetorder::sorted(list);
    std::vector<Submenu> m;
    for (const auto family : families)
    {
        Submenu s{std::string(family), {}, {}};
        for (const auto i : order)
        {
            if (list[i].family == family)
            {
                (list[i].group == "World" ? s.world : s.items).push_back(i);
            }
        }
        m.push_back(std::move(s));
    }
    Submenu world{"World", {}, {}}, additive{"Additive", {}, {}}, fm6{"FM 6", {}, {}}, combined{"Combined", {}, {}},
        all{"All", order, {}};
    for (const auto i : order)
    {
        if (list[i].group == "World")
        {
            world.items.push_back(i);
        }
        if (uses(list[i], "additive.on"))
        {
            additive.items.push_back(i);
        }
        if (uses(list[i], "fm6.on"))
        {
            fm6.items.push_back(i);
        }
        if (list[i].name.ends_with(" (all)"))
        {  // S7.23
            combined.items.push_back(i);
        }
    }
    m.push_back(std::move(world));
    m.push_back(std::move(additive));
    m.push_back(std::move(fm6));
    m.push_back(std::move(combined));
    m.push_back(std::move(all));
    return m;
}

// Spec S7.7: own instrument presets are patch files in Documents/LMW-Synth Presets/INSTRUMENT.
inline constexpr std::string_view folderName = "INSTRUMENT";

}  // namespace lmw::instruments
