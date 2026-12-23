// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.5: named presets per module (user 2026-11-18) — starting points for one ENV, VCF, VCO, the
// FORMANT (S5.16), the COMB (S7.6), DELAY (S7.8) or REVERB, next to whole-patch files (S7.1). Built-in presets follow
// classical instruments (flute, recorder, oboe, clarinet, ...); the user's own are small text files, one per preset:
//
//   # LMW-Synth module preset
//   format = 1
//   module = env
//   name = My flute
//   attack = 0.08
//   ...
//
// Values are texts as in patch files and 9P (S7.1, S10.10): numbers in the parameter's own unit (seconds,
// Hz, octaves, semitones, 0-1 for %), choices by name. Keys are the parameter names after the module
// ("attack" for env1.attack). Pure C++, no JUCE (T-S7.5).
#pragma once
#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lmw::presets
{

enum class Kind
{
    Env,
    Vcf,
    Vco,
    Reverb,
    Formant,
    Comb,
    Delay,
    Ensemble,
    Sines,
    Seq,
    Res
};  // Sines: S5.34, Seq: S5.35, Res: S5.38

struct Preset
{
    std::string name;
    std::vector<std::pair<std::string, std::string>> values;  // key ("attack") -> value text ("0.08")
};

// The module kind of a parameter prefix: env1-env4 (S5.53), vcf1/vcf2, vco1-vco3, reverb.
inline std::optional<Kind> kindOf(std::string_view module)
{
    if (module == "env1" || module == "env2" || module == "env3" || module == "env4")
    {
        return Kind::Env;
    }
    if (module == "vcf1" || module == "vcf2")
    {
        return Kind::Vcf;
    }
    if (module == "vco1" || module == "vco2" || module == "vco3")
    {
        return Kind::Vco;
    }
    if (module == "reverb")
    {
        return Kind::Reverb;
    }
    if (module == "formant")
    {
        return Kind::Formant;
    }
    if (module == "comb")
    {
        return Kind::Comb;  // S7.6
    }
    if (module == "delay")
    {
        return Kind::Delay;  // S7.8
    }
    if (module == "ensemble")
    {
        return Kind::Ensemble;  // S7.11
    }
    if (module == "sines" || module == "sines2" || module == "sines3")
    {
        return Kind::Sines;  // S5.34, S5.42: VCO 2 / 3
    }
    if (module == "seq" || module == "seq2")
    {
        return Kind::Seq;  // S5.35, S5.36
    }
    if (module == "res")
    {
        return Kind::Res;  // S5.38: RESONATOR
    }
    return std::nullopt;
}

inline std::string_view kindName(Kind k)
{  // "module = ..." in the file
    switch (k)
    {
        case Kind::Env: return "env";
        case Kind::Vcf: return "vcf";
        case Kind::Vco: return "vco";
        case Kind::Formant: return "formant";
        case Kind::Reverb: return "reverb";
        case Kind::Comb: return "comb";
        case Kind::Delay: return "delay";
        case Kind::Ensemble: return "ensemble";
        case Kind::Sines: return "sines";
        case Kind::Seq: return "seq";
        case Kind::Res: return "res";
    }
    return "reverb";
}

inline std::string_view folderName(Kind k)
{  // Documents/LMW-Synth Presets/<folder>
    switch (k)
    {
        case Kind::Env: return "ENV";
        case Kind::Vcf: return "VCF";
        case Kind::Vco: return "VCO";
        case Kind::Formant: return "FORMANT";
        case Kind::Reverb: return "REVERB";
        case Kind::Comb: return "COMB";
        case Kind::Delay: return "DELAY";
        case Kind::Ensemble: return "ENSEMBLE";
        case Kind::Sines: return "SINES";
        case Kind::Seq: return "SEQ";
        case Kind::Res: return "RESONATOR";
    }
    return "REVERB";
}

// The parameters a preset of this kind sets, in panel order.
inline const std::vector<std::string_view>& keys(Kind k)
{
    static const std::vector<std::string_view> env{
        "attack", "decay", "sustain",     "release",  // S5.43: + delay ... releasecurve
        "delay",  "vary",  "attackcurve", "decaycurve", "releasecurve"};
    static const std::vector<std::string_view> vcf{"cutoff", "res", "env", "key", "slope", "type"};
    static const std::vector<std::string_view> vco{"wave",  "octave", "tune",  "fm",
                                                   "pm",    "shape",                         // pm: S5.20, shape: S5.28
                                                   "ratio", "fine",   "index", "feedback"};  // S5.48: Op FM
    static const std::vector<std::string_view> reverb{"mix",   "size",     "damping",
                                                      "width", "predelay", "type"};  // S7.15: + predelay, type
    static const std::vector<std::string_view> formant{"vowel", "voice", "res", "mix"};
    static const std::vector<std::string_view> comb{"freq", "key", "feedback", "damping", "mix"};
    static const std::vector<std::string_view> delay{"time", "feedback", "damping", "spread", "mix"};
    static const std::vector<std::string_view> ensemble{"depth", "rate", "shimmer", "mix"};  // S7.11
    static const std::vector<std::string_view> sines{"level1", "level2", "level3", "level4", "level5", "level6",
                                                     "level7", "level8", "level9", "set",    "chain"};  // S5.34
    static const std::vector<std::string_view> res{"model",  "tune",     "key",    "decay",    "damping",
                                                   "spread", "position", "strike", "hardness", "level"};  // S5.38
    static const std::vector<std::string_view> seq = []
    {  // S5.35: note1..16, gate1..16, accent1..16, settings
        static std::vector<std::string> names;
        for (const char* kind : {"note", "gate", "accent"})
        {
            for (int k = 1; k <= 16; ++k)
            {
                names.push_back(std::string(kind) + std::to_string(k));
            }
        }
        for (const char* n : {"length", "tempo", "rate", "swing", "gatelength"})
        {
            names.emplace_back(n);
        }
        std::vector<std::string_view> v;
        for (const auto& n : names)
        {
            v.emplace_back(n);
        }
        return v;
    }();
    switch (k)
    {
        case Kind::Env: return env;
        case Kind::Vcf: return vcf;
        case Kind::Vco: return vco;
        case Kind::Formant: return formant;
        case Kind::Reverb: return reverb;
        case Kind::Comb: return comb;
        case Kind::Delay: return delay;
        case Kind::Ensemble: return ensemble;
        case Kind::Sines: return sines;
        case Kind::Seq: return seq;
        case Kind::Res: return res;
    }
    return reverb;
}

namespace detail
{
inline Preset make(std::string name, Kind k, std::vector<std::string> values)
{
    Preset p{std::move(name), {}};
    if (k == Kind::Env)
    {
        while (values.size() < keys(k).size())
        {
            values.emplace_back("0");  // S5.43: as before
        }
    }
    if (k == Kind::Vco)  // S5.48: the Op FM settings at their defaults
    {
        for (const char* d : {"1", "0", "2", "0"})
        {
            if (values.size() < keys(k).size())
            {
                values.emplace_back(d);
            }
        }
    }
    const auto& ks = keys(k);
    for (std::size_t i = 0; i < ks.size() && i < values.size(); ++i)
    {
        p.values.emplace_back(std::string(ks[i]), values[i]);
    }
    return p;
}
}  // namespace detail

// Built-in presets: approximate starting points, not models of the real instruments. The panel menu also
// offers "Default" (the parameters' defaults), which is not in this list.
inline const std::vector<Preset>& builtIn(Kind k)
{
    using detail::make;
    // attack s, decay s, sustain 0-1, release s
    static const std::vector<Preset> env{
        make("Flute", Kind::Env, {"0.08", "0.3", "0.85", "0.15"}),
        make("Recorder", Kind::Env, {"0.03", "0.15", "0.9", "0.08"}),
        make("Oboe", Kind::Env, {"0.04", "0.2", "0.85", "0.1"}),
        make("Clarinet", Kind::Env, {"0.05", "0.15", "0.9", "0.12"}),
        make("Bassoon", Kind::Env, {"0.06", "0.2", "0.85", "0.12"}),
        make("Trumpet", Kind::Env, {"0.04", "0.3", "0.75", "0.15"}),
        make("French horn", Kind::Env, {"0.1", "0.4", "0.8", "0.3"}),
        make("Violin", Kind::Env, {"0.15", "0.3", "0.9", "0.3"}),
        make("String section", Kind::Env, {"0.4", "0.5", "0.9", "0.8"}),
        make("Organ", Kind::Env, {"0.005", "0.01", "1", "0.02"}),
        make("Piano", Kind::Env, {"0.002", "3", "0", "0.5"}),
        make("Harpsichord", Kind::Env, {"0.001", "1.5", "0", "0.2"}),
        make("Guitar (plucked)", Kind::Env, {"0.002", "2", "0", "0.3"}),
        make("Marimba", Kind::Env, {"0.001", "0.6", "0", "0.4"}),
        make("Pad (slow)", Kind::Env, {"1.5", "1", "0.8", "3"}),
    };
    // cutoff Hz, resonance 0-1, env octaves, key tracking 0-1, slope, type
    static const std::vector<Preset> vcf{
        make("Flute", Kind::Vcf, {"2500", "0.05", "0.5", "0.5", "12 dB", "Lowpass"}),
        make("Recorder", Kind::Vcf, {"1800", "0", "0.3", "0.5", "12 dB", "Lowpass"}),
        make("Oboe", Kind::Vcf, {"1300", "0.5", "0.5", "0.3", "12 dB", "Bandpass"}),
        make("Clarinet", Kind::Vcf, {"1600", "0.15", "0.5", "0.5", "24 dB", "Lowpass"}),
        make("Bassoon", Kind::Vcf, {"700", "0.3", "0.5", "0.3", "12 dB", "Bandpass"}),
        make("Trumpet", Kind::Vcf, {"900", "0.2", "2.5", "0.5", "24 dB", "Lowpass"}),
        make("French horn", Kind::Vcf, {"500", "0.1", "1.5", "0.5", "24 dB", "Lowpass"}),
        make("Violin", Kind::Vcf, {"3000", "0.2", "0.5", "0.5", "12 dB", "Lowpass"}),
        make("String section", Kind::Vcf, {"4000", "0.1", "0.3", "0.3", "12 dB", "Lowpass"}),
        make("Organ", Kind::Vcf, {"6000", "0", "0", "0.5", "12 dB", "Lowpass"}),
        make("Piano", Kind::Vcf, {"1500", "0.05", "2", "0.6", "12 dB", "Lowpass"}),
        make("Harpsichord", Kind::Vcf, {"2500", "0.2", "2.5", "0.5", "24 dB", "Lowpass"}),
        make("Guitar (plucked)", Kind::Vcf, {"1200", "0.1", "2.5", "0.5", "24 dB", "Lowpass"}),
        make("Marimba", Kind::Vcf, {"800", "0.3", "2", "0.6", "24 dB", "Lowpass"}),
        make("Pad (slow)", Kind::Vcf, {"1200", "0.3", "1", "0.3", "24 dB", "Lowpass"}),
        make("Acid bass", Kind::Vcf, {"300", "0.75", "3.5", "0.3", "24 dB", "Lowpass"}),
        make("Telephone", Kind::Vcf, {"1000", "0.2", "0", "0", "12 dB", "Bandpass"}),
    };
    // wave, octave, tune semitones, FM (vibrato depth from LFO 1) semitones; PM index 0 (S5.20)
    static const std::vector<Preset> vco{
        make("Flute", Kind::Vco, {"Sine", "0", "0", "0.15", "0", "0"}),
        make("Piccolo", Kind::Vco, {"Sine", "+1", "0", "0.15", "0", "0"}),
        make("Recorder", Kind::Vco, {"Triangle", "0", "0", "0", "0", "0"}),
        make("Oboe", Kind::Vco, {"Saw", "0", "0", "0.1", "0", "0"}),
        make("Clarinet", Kind::Vco, {"Square", "0", "0", "0.05", "0", "0"}),
        make("Bassoon", Kind::Vco, {"Saw", "-1", "0", "0.05", "0", "0"}),
        make("Trumpet", Kind::Vco, {"Saw", "0", "0", "0.08", "0", "0"}),
        make("French horn", Kind::Vco, {"Saw", "-1", "0", "0.05", "0", "0"}),
        make("Violin", Kind::Vco, {"Saw", "0", "0", "0.25", "0", "0"}),
        make("Cello", Kind::Vco, {"Saw", "-1", "0", "0.2", "0", "0"}),
        make("Organ", Kind::Vco, {"Sine", "0", "0", "0", "0", "0"}),
        make("Organ 16'", Kind::Vco, {"Sine", "-1", "0", "0", "0", "0"}),
        make("Detuned +8 cents", Kind::Vco, {"Saw", "0", "0.08", "0", "0", "0"}),
        make("Fifth above", Kind::Vco, {"Saw", "0", "7", "0", "0", "0"}),
        make("Sub bass", Kind::Vco, {"Square", "-2", "0", "0", "0", "0"}),
        make("PWM (Shape 50 %)", Kind::Vco, {"Square", "0", "0", "0.1", "0", "0.5"}),  // S5.28: patch an LFO into Shape
        // S5.48: Op FM (ratio, fine, index, feedback after the six); patch ENV 2 into OPERATOR's Idx for a decaying
        // brightness
        make("FM bell", Kind::Vco, {"Op FM", "0", "0", "0", "0", "0", "3.5", "0.04", "4", "0"}),
        make("FM e-piano", Kind::Vco, {"Op FM", "0", "0", "0", "0", "0", "1", "0", "1.5", "0.1"}),
        make("FM brass", Kind::Vco, {"Op FM", "0", "0", "0.08", "0", "0", "1", "0", "2.5", "0.35"}),
        make("FM bass", Kind::Vco, {"Op FM", "-1", "0", "0", "0", "0", "1", "0", "3", "0.5"}),
    };
    // mix 0-1, size 0-1, damping 0-1, width 0-1, pre-delay 0-0.2 s, type (S7.15: the presets are the Hall's; by ear,
    // user)
    static const std::vector<Preset> reverb{
        make("Small room", Kind::Reverb, {"0.15", "0.3", "0.6", "0.7", "0.005", "Hall"}),
        make("Ambience", Kind::Reverb, {"0.1", "0.4", "0.7", "0.5", "0", "Hall"}),
        make("Chamber", Kind::Reverb, {"0.2", "0.5", "0.5", "1", "0.01", "Hall"}),
        make("Concert hall", Kind::Reverb, {"0.25", "0.8", "0.4", "1", "0.025", "Hall"}),
        make("Cathedral", Kind::Reverb,
             {"0.35", "0.85", "0.5", "1", "0.04", "Hall"}),  // 2026-11-26: was 0.95 / 0.3 (overloaded, metallic)
        make("Plate", Kind::Reverb, {"0.25", "0.6", "0.1", "1", "0", "Hall"}),
    };
    // COMB (S7.6): frequency Hz, key tracking 0-1 (1: follows the note, Freq at C4), feedback -0.95..0.95
    // (negative: odd harmonics, clarinet-like), damping 0-1, mix 0-1. The wind and guitar bodies are the
    // ones the instrument presets of the same name use (S7.7).
    static const std::vector<Preset> comb{
        make("Flute", Kind::Comb, {"261.6", "1", "0.4", "0.3", "0.2"}),
        make("Oboe", Kind::Comb, {"261.6", "1", "0.3", "0.2", "0.25"}),
        make("Clarinet", Kind::Comb, {"261.6", "1", "-0.5", "0.2", "0.3"}),
        make("Bassoon", Kind::Comb, {"261.6", "1", "-0.4", "0.3", "0.25"}),
        make("Guitar (plucked)", Kind::Comb, {"261.6", "1", "0.6", "0.4", "0.3"}),
        make("Hollow tube", Kind::Comb, {"261.6", "1", "0.75", "0.2", "0.4"}),
        make("Odd harmonics", Kind::Comb, {"261.6", "1", "-0.8", "0.1", "0.5"}),
        make("Metallic", Kind::Comb, {"1200", "0", "0.85", "0", "0.35"}),
        make("Low resonator", Kind::Comb, {"110", "0", "0.9", "0.4", "0.4"}),
    };
    // DELAY (S7.8): time s, feedback 0-0.95, damping 0-1, spread 0-1 (1 = ping-pong), mix 0-1.
    static const std::vector<Preset> delay{
        make("Doubling", Kind::Delay, {"0.03", "0", "0", "0", "0.4"}),
        make("Slapback", Kind::Delay, {"0.09", "0.1", "0.2", "0", "0.3"}),
        make("Short echo", Kind::Delay, {"0.25", "0.3", "0.3", "0", "0.25"}),
        make("Ping-pong", Kind::Delay, {"0.375", "0.45", "0.3", "1", "0.3"}),
        make("Tape echo", Kind::Delay, {"0.33", "0.55", "0.6", "0.3", "0.3"}),
        make("Dub", Kind::Delay, {"0.5", "0.75", "0.7", "0.6", "0.35"}),
        make("Long ambient", Kind::Delay, {"0.8", "0.65", "0.5", "0.8", "0.3"}),
    };
    // ENSEMBLE (S7.11): depth 0-1, rate Hz (slow LFO; fast = 10 x), shimmer 0-1, mix 0-1.
    static const std::vector<Preset> ensemble{
        make("Solina", Kind::Ensemble, {"0.7", "0.6", "0.5", "0.7"}),
        make("Subtle chorus", Kind::Ensemble, {"0.35", "0.48", "0", "0.4"}),
        make("Wide", Kind::Ensemble, {"0.9", "0.36", "0.2", "0.6"}),
        make("Vibrato strings", Kind::Ensemble, {"0.5", "0.78", "0.9", "1"}),
    };
    // Spec S5.34: SINES — the 9 levels (organ drawbars 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1', a drawbar n = n /
    // 8), the set, Chain.
    static const std::vector<Preset> sines{
        make("Principal 8'", Kind::Sines, {"0", "0", "1", "0", "0", "0", "0", "0", "0", "Organ", "0"}),
        make("Full organ", Kind::Sines, {"1", "1", "1", "1", "1", "1", "1", "1", "1", "Organ", "0"}),
        make("Jazz 888000000", Kind::Sines, {"1", "1", "1", "0", "0", "0", "0", "0", "0", "Organ", "0"}),
        make("Gospel 888800000", Kind::Sines, {"1", "1", "1", "1", "0", "0", "0", "0", "0", "Organ", "0"}),
        make("Flute 8' 4'", Kind::Sines, {"0", "0", "0.75", "0.625", "0", "0", "0", "0", "0", "Organ", "0"}),
        make("Bells", Kind::Sines, {"0.6", "1", "0.5", "0.4", "0.7", "0.3", "0.25", "0.2", "0.15", "Bell", "0.1"}),
    };
    // Spec S5.35: SEQ — 16 notes, 16 gates (On, Tie, Off), 16 accents (On, Off), length, tempo, rate, swing, gate
    // length.
    static const std::vector<Preset> seq = []
    {
        const auto pattern = [](std::string name, std::vector<std::string> notes, std::string gates,
                                std::string accents, std::vector<std::string> settings)
        {
            std::vector<std::string> v;
            for (std::size_t k = 0; k < 16; ++k)
            {
                v.push_back(notes[k % notes.size()]);
            }
            for (std::size_t k = 0; k < 16; ++k)
            {
                v.push_back(gates[k] == 'o' ? "On" : gates[k] == 't' ? "Tie" : "Off");
            }
            for (std::size_t k = 0; k < 16; ++k)
            {
                v.push_back(accents[k] == 'a' ? "On" : "Off");
            }
            for (auto& s : settings)
            {
                v.push_back(s);
            }
            return make(std::move(name), Kind::Seq, v);
        };
        return std::vector<Preset>{
            pattern("Bass line", {"C2", "C2", "C3", "C2", "D#2", "C2", "G2", "A#2"}, "oooooooooooooooo",
                    "a...a...a...a...", {"16", "120", "1/16", "0.1", "0.5"}),
            pattern("Arp up", {"C3", "D#3", "G3", "C4"}, "oooooooooooooooo", "a...a...a...a...",
                    {"16", "120", "1/16", "0", "0.6"}),
            pattern("Arp up-down", {"C3", "D#3", "G3", "C4", "G3", "D#3"}, "oooooooooooooooo", "a.....a.....a...",
                    {"12", "120", "1/16", "0", "0.6"}),
            pattern("Octaves", {"C2", "C3"}, "oooooooooooooooo", "a.a.a.a.a.a.a.a.",
                    {"16", "120", "1/16", "0.2", "0.4"}),
            pattern("Berlin school", {"C2", "G2", "C3", "D#3", "G2", "C3", "D#3", "G3"}, "oooooooooooooooo",
                    "a.......a.......", {"16", "128", "1/16", "0", "0.7"}),
            pattern("Acid line",
                    {"C2", "C2", "C3", "C2", "D#3", "C2", "F2", "G2", "C2", "C3", "A#2", "C2", "G2", "C2", "D#2", "C3"},
                    "otoo.oto.ootoo.o", "a..a...a..a....a", {"16", "130", "1/16", "0.15", "0.5"}),
        };
    }();
    // Spec S5.38: RESONATOR — model, tune (Hz at C4), key, decay s, damping, spread, position, strike, hardness, level.
    static const std::vector<Preset> res{
        make("Kick", Kind::Res, {"Membrane", "50", "0", "0.5", "0.6", "0.5", "0.2", "Mallet", "0.3", "1"}),
        make("Tom", Kind::Res, {"Membrane", "110", "0.2", "0.6", "0.4", "0.5", "0.25", "Mallet", "0.5", "1"}),
        make("Snare body", Kind::Res, {"Membrane", "190", "0", "0.25", "0.3", "0.6", "0.4", "Noise", "0.6", "1"}),
        make("Conga", Kind::Res, {"Membrane", "220", "0.1", "0.5", "0.4", "0.5", "0.15", "Mallet", "0.6", "1"}),
        make("Tabla", Kind::Res, {"Membrane", "300", "0.5", "0.9", "0.2", "0.45", "0.1", "Click", "0.8", "1"}),
        make("Woodblock", Kind::Res, {"Tube", "800", "0.3", "0.3", "0.5", "0.5", "0.3", "Click", "1", "1"}),
        make("Marimba bar", Kind::Res, {"Bar", "261.6", "1", "1", "0.5", "0.5", "0.25", "Mallet", "0.4", "1"}),
        make("Glockenspiel", Kind::Res, {"Bar", "1046.5", "1", "2.5", "0.2", "0.5", "0.3", "Click", "0.9", "1"}),
        make("Cowbell", Kind::Res, {"Bell", "560", "0", "0.4", "0.4", "0.55", "0.3", "Click", "0.9", "1"}),
        make("Gong", Kind::Res, {"Bell", "90", "0.3", "6", "0.2", "0.45", "0.4", "Mallet", "0.2", "1"}),
        make("Triangle", Kind::Res, {"Bell", "1500", "0", "3", "0.1", "0.6", "0.2", "Click", "1", "0.8"}),
        make("Steel drum", Kind::Res, {"Bell", "261.6", "1", "1.5", "0.3", "0.5", "0.3", "Mallet", "0.5", "1"}),
    };
    // Spec S5.16: every voice type with every vowel ("Bass A" .. "Child U"): vowel 0-4, voice, resonance, mix 1.
    static const std::vector<Preset> formant = []
    {
        std::vector<Preset> list;
        for (const char* voice : {"Bass", "Baritone", "Tenor", "Alto", "Soprano", "Child"})
        {
            for (int v = 0; v < 5; ++v)
            {
                list.push_back(make(std::string(voice) + " " + "AEIOU" [v], Kind::Formant,
                                    {
                                        std::to_string(v), voice, "0.5", "1"
                                    }));
            }
        }
        return list;
    }();
    switch (k)
    {
        case Kind::Env: return env;
        case Kind::Vcf: return vcf;
        case Kind::Vco: return vco;
        case Kind::Formant: return formant;
        case Kind::Reverb: return reverb;
        case Kind::Comb: return comb;
        case Kind::Delay: return delay;
        case Kind::Ensemble: return ensemble;
        case Kind::Sines: return sines;
        case Kind::Seq: return seq;
        case Kind::Res: return res;
    }
    return reverb;
}

// A preset's file name (without extension): letters, digits, space, '-', '_', '(', ')', '\'' and '+'
// kept, anything else '_'; trimmed; "Preset" when nothing is left.
inline std::string fileName(std::string_view name)
{
    std::string out;
    for (char c : name)
    {
        const auto u = static_cast<unsigned char>(c);
        out += (std::isalnum(u) != 0 || u >= 0x80 || std::string_view(" -_()'+").find(c) != std::string_view::npos)
                   ? c
                   : '_';
    }
    const auto first = out.find_first_not_of(' ');
    if (first == std::string::npos)
    {
        return "Preset";
    }
    out = out.substr(first, out.find_last_not_of(' ') - first + 1);
    return out;
}

inline std::string write(Kind k, const Preset& p)
{
    std::string out = "# LMW-Synth module preset (hand-editable; values as in patch files)\nformat = 1\nmodule = ";
    out += kindName(k);
    out += "\nname = " + p.name + "\n";
    for (const auto& [key, value] : p.values)
    {
        out += key + " = " + value + "\n";
    }
    return out;
}

// Reads a preset file of kind k. Refused (nullopt, *error set): no "format = 1", or another module kind.
// Ignored: '#' comments, blank lines, CR, unknown keys. Keys missing from the file leave those parameters
// as they are. Without a name line the name is empty (the caller uses the file name).
inline std::optional<Preset> parse(Kind k, std::string_view text, std::string* error = nullptr)
{
    auto fail = [error](const char* why)
    {
        if (error != nullptr)
        {
            *error = why;
        }
        return std::optional<Preset>();
    };
    auto trim = [](std::string_view s)
    {
        const auto a = s.find_first_not_of(" \t\r");
        if (a == std::string_view::npos)
        {
            return std::string_view{};
        }
        return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
    };
    Preset p;
    bool format = false, module = false;
    const auto& ks = keys(k);
    while (!text.empty())
    {
        const auto nl = text.find('\n');
        const auto line = trim(text.substr(0, nl));
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        if (line.empty() || line.front() == '#')
        {
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string_view::npos)
        {
            continue;
        }
        const auto key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (key == "format")
        {
            if (value != "1")
            {
                return fail("This preset was made by a newer LMW-Synth (format is not 1).");
            }
            format = true;
        }
        else if (key == "module")
        {
            if (value != kindName(k))
            {
                return fail("This preset is for another kind of module.");
            }
            module = true;
        }
        else if (key == "name")
        {
            p.name = std::string(value);
        }
        else if (std::find(ks.begin(), ks.end(), key) != ks.end())
        {
            const auto it = std::find_if(p.values.begin(), p.values.end(),
                                         [&](const auto& kv)
                                         {
                                             return kv.first == key;
                                         });
            if (it != p.values.end())
            {
                it->second = std::string(value);  // the last one counts
            }
            else
            {
                p.values.emplace_back(std::string(key), std::string(value));
            }
        }
    }
    if (!format)
    {
        return fail("Not an LMW-Synth module preset (no \"format = 1\" line).");
    }
    if (!module)
    {
        return fail("The preset does not say which module it is for (no \"module =\" line).");
    }
    if (k == Kind::Env)  // S5.43: an older ENV preset (A D S R only): Delay, Vary, curves 0
    {
        for (const auto key : {"delay", "vary", "attackcurve", "decaycurve", "releasecurve"})
        {
            if (std::none_of(p.values.begin(), p.values.end(),
                             [&](const auto& kv)
                             {
                                 return kv.first == key;
                             }))
            {
                p.values.emplace_back(key, "0");
            }
        }
    }
    return p;
}

}  // namespace lmw::presets
