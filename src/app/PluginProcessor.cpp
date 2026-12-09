// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"
#include "ui/Schematic.h"
#include "dsp/PatchText.h"
#include "app/StateMigration.h"
#include "app/PatchFile.h"
#include "app/NinePService.h"
#include "app/InstrumentPresets.h"
#include "ui/Config.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include "PluginEditor.h"
#include "ui/ParamText.h"

namespace {
// "in=pins;in=pins" (PatchText.h) <-> pairs, as patch files keep cables.
std::vector<std::pair<std::string, std::string>> cablePairs(const std::string& text) {
    std::vector<std::pair<std::string, std::string>> out;
    std::string_view rest(text);
    while (!rest.empty()) {
        const auto semi = rest.find(';');
        const auto item = rest.substr(0, semi);
        rest = semi == std::string_view::npos ? std::string_view{} : rest.substr(semi + 1);
        if (const auto eq = item.find('='); eq != std::string_view::npos)
            out.emplace_back(std::string(item.substr(0, eq)), std::string(item.substr(eq + 1)));
    }
    return out;
}
std::string joinCables(const std::vector<std::pair<std::string, std::string>>& pairs) {
    std::string t;
    for (const auto& [in, from] : pairs) { if (!t.empty()) t += ';'; t += in + "=" + from; }
    return t;
}
} // namespace

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout LMWSynthProcessor::createLayout(std::map<std::string, FloatInfo>& info) {
    namespace P = lmw::param;
    namespace tx = lmw::ui::text;
    using Attr = juce::AudioParameterFloatAttributes;
    using Range = juce::NormalisableRange<float>;
    struct Skewed {                                  // a range and, when skewed, its centre (for /info)
        Range range;
        std::optional<float> centre;
        Skewed(Range r, std::optional<float> c = std::nullopt) : range(r), centre(c) {}
    };
    auto skewed = [](float lo, float hi, float centre) { Range r(lo, hi); r.setSkewForCentre(centre); return Skewed(r, centre); };
    auto time = [&](float maxSec) { return skewed(0.0f, maxSec, maxSec / 10.0f); };
    // Spec S5.31: OUT Volume 0 .. 4 (+12 dB) with 1 (0 dB) at 75 % of the travel: skew s = ln 0.75 / ln 0.25,
    // centre (the value at half travel) = 4 x 0.5^(1/s) = 0.1417 (about -17 dB).
    constexpr float outGainCentre = 0.14169f;
    auto logRange = skewed;
    struct Text {                                    // value text with units (Spec S6.1); no separate host label
        Attr attr;
        const char* unit;                            // as /info reports it
    };
    auto attr = [](auto toText, auto fromText, const char* unit) {
        return Text{Attr()
            .withStringFromValueFunction([toText](float v, int) { return juce::String(toText(v)); })
            .withValueFromStringFunction([fromText](const juce::String& s) { return fromText(s.toStdString()); }), unit};
    };
    const auto seconds  = attr(tx::time, tx::parseTime, "s");
    const auto percent  = attr(tx::percent, tx::parsePercent, "%");
    const auto decibels = attr(tx::decibels, tx::parseDecibels, "dB");
    const auto hertz    = attr(tx::hertz, tx::parseHertz, "Hz");
    const auto octaves  = attr(tx::octaves, tx::parseNumber, "oct");
    const auto semis    = attr(tx::semitones, tx::parseNumber, "st");
    const auto vowels   = attr(tx::vowel, tx::parseVowel, "vowel");   // Spec S5.16: 0 = A .. 4 = U
    const auto index    = attr(tx::index, tx::parseNumber, "rad");     // Spec S5.20: PM index
    auto f = [&info](const char* id, const char* name, Skewed r, float def, const Text& t) {
        info[id] = FloatInfo{t.unit, def, r.centre};
        return std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id, 1}, name, r.range, def, t.attr);
    };
    auto envelope = [&](APVTS::ParameterLayout& l, const char* a, const char* d, const char* s, const char* r,
                        const char* name, float defA, float defD, float defS, float defR) {
        const juce::String n(name);
        l.add(f(a, (n + " Attack").toRawUTF8(),  time(5.0f),  defA, seconds),
              f(d, (n + " Decay").toRawUTF8(),   time(5.0f),  defD, seconds),
              f(s, (n + " Sustain").toRawUTF8(), Range(0.0f, 1.0f), defS, percent),
              f(r, (n + " Release").toRawUTF8(), time(10.0f), defR, seconds));
    };

    APVTS::ParameterLayout l;   // Spec S5a.1 — defaults reproduce the Phase-2 sound
    l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::voices, 1}, "Voices", 1, lmw::dsp::Engine::maxVoices, 8));
    for (std::size_t n = 0; n < 3; ++n) {          // Spec S5.10: VCO 1-3
        const juce::String name = "VCO " + juce::String(static_cast<int>(n) + 1);
        Range tune(-7.0f, 7.0f, 0.01f);
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::vcoWave[n], 1}, name + " Wave",
                  juce::StringArray{"Sine", "Saw", "Square", "Triangle", "Pulse", "Sines"}, 1),   // Pulse: S5.18, Sines: S5.34
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::vcoOctave[n], 1}, name + " Octave",
                  juce::StringArray{"-2", "-1", "0", "+1", "+2"}, 2),
              f(P::vcoTune[n], (name + " Tune").toRawUTF8(), tune, 0.0f, semis),
              // Skewed for more travel where small changes matter (user 2026-11-21): half way = 1 st, PM index 2.
              f(P::vcoFm[n],   (name + " FM").toRawUTF8(), skewed(0.0f, 12.0f, 1.0f), 0.0f, semis),
              f(P::vcoPm[n],   (name + " PM").toRawUTF8(), skewed(0.0f, 10.0f, 2.0f), 0.0f, index),   // Spec S5.20
              f(P::vcoShape[n], (name + " Shape").toRawUTF8(), Range(0.0f, 1.0f), 0.0f, percent),    // Spec S5.28
              f(P::mixVco[n],  ("Mixer " + name).toRawUTF8(), Range(0.0f, 1.0f), n == 0 ? 1.0f : 0.0f, percent));
    }
    l.add(f(P::mixNoise,  "Mixer Noise",   Range(0.0f, 1.0f), 0.0f, percent));
    // Spec S5.15: NOISE module.
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::noiseColour, 1}, "Noise Colour",
              juce::StringArray{"White", "Pink", "Brown"}, 0),
          f(P::noiseRate,   "Noise Random Rate",   logRange(0.05f, 50.0f, 4.0f), 4.0f, hertz),
          f(P::noiseSmooth, "Noise Random Smooth", Range(0.0f, 1.0f), 0.0f, percent));
    for (std::size_t n = 0; n < 2; ++n) {          // Spec S5.9, S5.11: VCF 1-2 (defaults: VCF 2 open)
        const juce::String name = "VCF " + juce::String(static_cast<int>(n) + 1);
        l.add(f(P::vcfCutoff[n], (name + " Cutoff").toRawUTF8(),    logRange(20.0f, 18000.0f, 600.0f), 18000.0f, hertz),
              f(P::vcfRes[n],    (name + " Resonance").toRawUTF8(), Range(0.0f, 1.0f), 0.0f, percent),
              f(P::vcfEnv[n],    (name + " Env").toRawUTF8(),       Range(-5.0f, 5.0f), 0.0f, octaves),
              f(P::vcfKey[n],    (name + " Key").toRawUTF8(),       Range(0.0f, 1.0f), 0.0f, percent),   // Spec S5.13
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::vcfSlope[n], 1}, name + " Slope",
                  juce::StringArray{"36 dB", "24 dB", "12 dB", "6 dB"}, 1),   // S5.23: 36 first, default 24
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::vcfType[n], 1}, name + " Type",
                  juce::StringArray{"Lowpass", "Highpass", "Bandpass", "Notch"}, 0));
    }
    // Spec S5.17: VCF routing, on the VCF 2 panel.
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::vcfRouting, 1}, "VCF Routing",
              juce::StringArray{"Serial", "Parallel"}, 0));
    // Spec S7.14: the effects order (default: the order before S7.14).
    {
        juce::StringArray orders;
        for (int i = 0; i < lmw::dsp::numEffectOrders; ++i) orders.add(LMWSynthProcessor::effectOrderName(i));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::effectsOrder, 1}, "Effects Order", orders, 0));
    }
    // Spec S5.16: FORMANT. Mix 0 = off (bypassed exactly).
    l.add(f(P::formantVowel, "Formant Vowel", Range(0.0f, 4.0f), 0.0f, vowels),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::formantVoice, 1}, "Formant Voice",
              juce::StringArray{"Bass", "Baritone", "Tenor", "Alto", "Soprano", "Child"}, 2),
          f(P::formantRes, "Formant Resonance", Range(0.0f, 1.0f), 0.5f, percent),
          f(P::formantMix, "Formant Mix", Range(0.0f, 1.0f), 0.0f, percent));
    l.add(f(P::vcaInitial, "VCA Initial",  Range(0.0f, 1.0f), 0.0f, percent),
          f(P::vcaTremolo, "VCA Tremolo",  Range(0.0f, 1.0f), 0.0f, percent),    // Spec S5.12
          f(P::vcaVelocity, "VCA Velocity", Range(0.0f, 1.0f), 1.0f, percent));   // Spec S5.22
    envelope(l, P::env1Attack, P::env1Decay, P::env1Sustain, P::env1Release, "Env1", 0.01f, 0.2f, 0.7f, 0.3f);
    envelope(l, P::env2Attack, P::env2Decay, P::env2Sustain, P::env2Release, "Env2", 0.01f, 0.3f, 0.0f, 0.3f);
    // Spec S5.12: LFO 1 (vibrato) and LFO 2 (tremolo).
    l.add(f(P::lfoRate, "LFO 1 Rate", logRange(0.05f, 20.0f, 2.0f), 5.0f, hertz),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::lfoWave, 1}, "LFO 1 Wave",
              juce::StringArray{"Sine", "Triangle", "Saw", "Square"}, 0),
          f(P::lfo2Rate, "LFO 2 Rate", logRange(0.05f, 20.0f, 2.0f), 4.0f, hertz),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::lfo2Wave, 1}, "LFO 2 Wave",
              juce::StringArray{"Sine", "Triangle", "Saw", "Square"}, 0),
          f(P::lfoDelay, "LFO 1 Delay", time(5.0f), 0.0f, seconds),      // Spec S5.24
          f(P::lfo2Delay, "LFO 2 Delay", time(5.0f), 0.0f, seconds),
          f(P::lfoShape, "LFO 1 Shape", Range(0.0f, 1.0f), 0.0f, percent),     // Spec S5.28
          f(P::lfo2Shape, "LFO 2 Shape", Range(0.0f, 1.0f), 0.0f, percent),
          // Spec S5.30: Bipolar -1..+1 (as before), Positive 0..+1, Negative -1..0 (the panel shows +-, +, -)
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::lfoPolarity, 1}, "LFO 1 Polarity",
              juce::StringArray{"Bipolar", "Positive", "Negative"}, 0),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::lfo2Polarity, 1}, "LFO 2 Polarity",
              juce::StringArray{"Bipolar", "Positive", "Negative"}, 0),
          // Spec S5.31: up to +12 dB (x 4); skewed so 0 dB is at about three quarters of the travel (centre -17 dB)
          f(P::gain, "Volume", skewed(0.0f, 4.0f, outGainCentre), 0.8f, decibels),
          f(P::outPan, "Pan", Range(-1.0f, 1.0f), 0.0f, percent),          // Spec S5.25
          f(P::outSpread, "Spread", Range(0.0f, 1.0f), 0.0f, percent),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::spreadMode, 1}, "Spread mode",
              juce::StringArray{"Keys", "Voices"}, 0),
          f(P::glide, "Glide", time(2.0f), 0.0f, seconds),                 // Spec S6.24, S5.27
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::glideMode, 1}, "Glide mode",
              juce::StringArray{"Always", "Legato"}, 0),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::bendRange, 1}, "Bend range",
              juce::StringArray{"1", "2", "7", "12"}, 1));
    for (std::size_t k = 0; k < 3; ++k) {                                   // Spec S5.26: MIX 2
        const juce::String n = "MIX 2 Level " + juce::String(static_cast<int>(k) + 1), pn = "MIX 2 Pan " + juce::String(static_cast<int>(k) + 1);
        l.add(f(P::mix2Level[k], n.toRawUTF8(), Range(0.0f, 1.0f), k == 0 ? 1.0f : 0.0f, percent),
              f(P::mix2Pan[k], pn.toRawUTF8(), Range(-1.0f, 1.0f), 0.0f, percent));
    }
    // Spec S7.4: reverb on the Effects tab. Mix 0 = off (bypassed exactly).
    l.add(f(P::reverbMix,     "Reverb Mix",     Range(0.0f, 1.0f), 0.0f, percent),
          f(P::reverbSize,    "Reverb Size",    Range(0.0f, 1.0f), 0.5f, percent),
          f(P::reverbDamping, "Reverb Damping", Range(0.0f, 1.0f), 0.5f, percent),
          f(P::reverbWidth,   "Reverb Width",   Range(0.0f, 1.0f), 1.0f, percent),
          f(P::reverbPredelay, "Reverb Pre-delay", Range(0.0f, 0.2f), 0.0f, seconds));   // Spec S7.15
    // Spec S7.15: the reverb engine; new sounds Hall, older patches and states Classic (StateMigration v6).
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::reverbType, 1}, "Reverb Type",
              juce::StringArray{"Classic", "Hall"}, 1));
    // Spec S7.6: COMB on the Effects tab. Mix 0 = off (bypassed exactly).
    l.add(f(P::combFreq,     "Comb Frequency", logRange(20.0f, 5000.0f, 440.0f), 440.0f, hertz),
          f(P::combKey,      "Comb Key",       Range(0.0f, 1.0f), 0.0f, percent),
          f(P::combFeedback, "Comb Feedback",  Range(-0.95f, 0.95f), 0.5f, percent),
          f(P::combDamping,  "Comb Damping",   Range(0.0f, 1.0f), 0.2f, percent),
          f(P::combMix,      "Comb Mix",       Range(0.0f, 1.0f), 0.0f, percent));
    // Spec S7.8: DELAY on the Effects tab. Mix 0 = off (bypassed exactly).
    l.add(f(P::delayTime,     "Delay Time",     time(2.0f), 0.35f, seconds),
          f(P::delayFeedback, "Delay Feedback", Range(0.0f, 0.95f), 0.35f, percent),
          f(P::delayDamping,  "Delay Damping",  Range(0.0f, 1.0f), 0.3f, percent),
          f(P::delaySpread,   "Delay Spread",   Range(0.0f, 1.0f), 0.5f, percent),
          f(P::delayMix,      "Delay Mix",      Range(0.0f, 1.0f), 0.0f, percent));
    // Spec S7.11: ENSEMBLE between COMB and DELAY. Mix 0 = off (bypassed exactly). Rate: the slow LFO (fast = 10 x).
    l.add(f(P::ensembleDepth,   "Ensemble Depth",   Range(0.0f, 1.0f), 0.6f, percent),
          f(P::ensembleRate,    "Ensemble Rate",    logRange(0.15f, 2.4f, 0.6f), 0.6f, hertz),
          f(P::ensembleShimmer, "Ensemble Shimmer", Range(0.0f, 1.0f), 0.4f, percent),
          f(P::ensembleMix,     "Ensemble Mix",     Range(0.0f, 1.0f), 0.0f, percent));
    for (std::size_t k = 0; k < 3; ++k)                                      // Spec S5.32: the mini VCAs (added last)
        l.add(f(P::mvcaLevel[k], ("MVCA " + juce::String(static_cast<int>(k) + 1) + " Level").toRawUTF8(),
                Range(0.0f, 1.0f), 1.0f, percent));                      // Phase 55b: default 100 %
    {                                                                        // Spec S6.32: the scope's Time (added last)
        juce::StringArray times;
        for (const float t : lmw::dsp::scopeTimes)
            times.add(t < 1.0f ? juce::String(juce::roundToInt(t * 1000.0f)) + " ms" : juce::String(juce::roundToInt(t)) + " s");
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::scopeTime, 1}, "Scope Time", times,
                                                           lmw::dsp::scopeTimeDefault));
    }
    {                                                                        // Spec S5.33: LAYER (added last)
        const auto cents = attr([](float v) { return tx::printf1("%.0f ct", std::round(v)); }, tx::parseNumber, "ct");
        l.add(f(P::layerLevel, "Layer Level", Range(0.0f, 1.0f), 0.7f, percent));
        l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::layerTranspose, 1}, "Layer Transpose", -24, 24, 0));
        l.add(f(P::layerDetune, "Layer Detune", Range(-50.0f, 50.0f, 1.0f), 0.0f, cents));
        juce::StringArray modes, keys;
        for (const auto* m : lmw::dsp::layerModeNames) modes.add(m);
        for (int k = lmw::dsp::layerSplitLowest; k <= lmw::dsp::layerSplitHighest; ++k) keys.add(lmw::dsp::noteName(k));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::layerMode, 1}, "Layer Mode", modes, 0));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::layerSplit, 1}, "Layer Split Key", keys,
                                                           lmw::dsp::layerSplitDefault - lmw::dsp::layerSplitLowest));
    }
    {                                                                        // Spec S5.34: SINES (added last)
        for (std::size_t k = 0; k < 9; ++k)
            l.add(f(P::sinesLevel[k], ("Sines " + juce::String(lmw::dsp::organFootages[k]) + " Level").toRawUTF8(),
                    Range(0.0f, 1.0f), k == 2 ? 1.0f : 0.0f, percent));
        juce::StringArray sets;
        for (const auto* s : lmw::dsp::sinesSetNames) sets.add(s);
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::sinesSet, 1}, "Sines Set", sets, 0));
        l.add(f(P::sinesChain, "Sines Chain", Range(0.0f, 1.0f), 0.0f, percent));
    }
    {                                                                        // Spec S5.35: SEQ (added last)
        juce::StringArray notes, gates, accents{"Off", "On"}, rates, modes;
        for (int k = lmw::dsp::seqNoteLowest; k <= lmw::dsp::seqNoteHighest; ++k) notes.add(lmw::dsp::noteName(k));
        for (const auto* g : lmw::dsp::seqGateNames) gates.add(g);
        for (const auto* r : lmw::dsp::seqRateNames) rates.add(r);
        for (const auto* m : lmw::dsp::seqModeNames) modes.add(m);
        for (std::size_t k = 0; k < 16; ++k) {
            const juce::String step = "Seq Step " + juce::String(static_cast<int>(k) + 1);
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqNote[k], 1}, step + " Note", notes,
                                                               48 - lmw::dsp::seqNoteLowest),
                  std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqGate[k], 1}, step + " Gate", gates, 0),
                  std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqAccent[k], 1}, step + " Accent", accents, 0));
        }
        const auto bpm = attr([](float v) { return tx::printf1("%.0f BPM", std::round(v)); }, tx::parseNumber, "BPM");
        l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::seqLength, 1}, "Seq Length", 1, 16, 16));
        l.add(f(P::seqTempo, "Seq Tempo", Range(40.0f, 240.0f, 1.0f), 120.0f, bpm));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqRate, 1}, "Seq Rate", rates, 1));
        l.add(f(P::seqSwing, "Seq Swing", Range(0.0f, 0.75f), 0.0f, percent));
        l.add(f(P::seqGateLen, "Seq Gate Length", Range(0.1f, 1.0f), 0.5f, percent));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqMode, 1}, "Seq Mode", modes, 0));
        l.add(f(P::seqHumanize, "Seq Humanize", Range(0.0f, 1.0f), 0.0f, percent));   // user 2026-11-29
        // Spec S5.36: SEQ 2, the targets and Chain (added last).
        for (std::size_t k = 0; k < 16; ++k) {
            const juce::String step = "Seq 2 Step " + juce::String(static_cast<int>(k) + 1);
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Note[k], 1}, step + " Note", notes,
                                                               60 - lmw::dsp::seqNoteLowest),
                  std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Gate[k], 1}, step + " Gate", gates, 0),
                  std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Accent[k], 1}, step + " Accent", accents, 0));
        }
        const juce::StringArray targets{"Main", "Layer", "Both"};
        l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::seq2Length, 1}, "Seq 2 Length", 1, 16, 16));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Rate, 1}, "Seq 2 Rate", rates, 1));
        l.add(f(P::seq2Swing, "Seq 2 Swing", Range(0.0f, 0.75f), 0.0f, percent));
        l.add(f(P::seq2GateLen, "Seq 2 Gate Length", Range(0.1f, 1.0f), 0.5f, percent));
        l.add(f(P::seq2Humanize, "Seq 2 Humanize", Range(0.0f, 1.0f), 0.0f, percent));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2On, 1}, "Seq 2 On", accents, 0));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Chain, 1}, "Seq 2 Chain", juce::StringArray{"Off", "Chain"}, 0));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqTarget, 1}, "Seq Target", targets, 2));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Target, 1}, "Seq 2 Target", targets, 2));
        // Spec S5.37: PLAYER (added last).
        l.add(f(P::playerTempo, "Player Tempo", Range(0.25f, 2.0f, 0.01f), 1.0f, percent));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::playerLoop, 1}, "Player Loop", accents, 0));
        l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::playerTranspose, 1}, "Player Transpose", -24, 24, 0));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::playerTarget, 1}, "Player Target", targets, 2));
    }
    {                                                                        // Spec S5.38: RESONATOR (added last)
        juce::StringArray models, strikes;
        for (const auto* m : lmw::dsp::resModelNames) models.add(m);
        for (const auto* s : lmw::dsp::resStrikeNames) strikes.add(s);
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::resModel, 1}, "Resonator Model", models, 0));
        l.add(f(P::resTune, "Resonator Tune", logRange(20.0f, 2000.0f, 200.0f), 200.0f, hertz));
        l.add(f(P::resKey, "Resonator Key", Range(0.0f, 1.0f), 0.0f, percent));
        l.add(f(P::resDecay, "Resonator Decay", skewed(0.05f, 8.0f, 0.8f), 0.6f, seconds));
        l.add(f(P::resDamping, "Resonator Damping", Range(0.0f, 1.0f), 0.3f, percent));
        l.add(f(P::resSpread, "Resonator Spread", Range(0.0f, 1.0f), 0.5f, percent));
        l.add(f(P::resPosition, "Resonator Position", Range(0.0f, 1.0f), 0.3f, percent));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::resStrike, 1}, "Resonator Strike", strikes, 1));
        l.add(f(P::resHardness, "Resonator Hardness", Range(0.0f, 1.0f), 0.5f, percent));
        l.add(f(P::resLevel, "Resonator Level", Range(0.0f, 1.0f), 1.0f, percent));
    }
    {                                                                        // Spec S5.39: DRUMS (added last)
        juce::StringArray sounds, rates;
        for (const auto* s : lmw::dsp::drumSoundNames) sounds.add(s);
        for (const auto* r : lmw::dsp::seqRateNames) rates.add(r);
        const auto semis2 = attr(tx::semitones, tx::parseNumber, "st");
        for (std::size_t k = 0; k < 8; ++k) {
            const juce::String t = "Drums Track " + juce::String(static_cast<int>(k) + 1);
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::drumSound[k], 1}, t + " Sound", sounds,
                                                               static_cast<int>(lmw::dsp::defaultKit[k])));
            l.add(f(P::drumTune[k], (t + " Tune").toRawUTF8(), Range(-12.0f, 12.0f, 0.01f), 0.0f, semis2));
            l.add(f(P::drumDecay[k], (t + " Decay").toRawUTF8(), skewed(0.25f, 4.0f, 1.0f), 1.0f, percent));
            l.add(f(P::drumLevel[k], (t + " Level").toRawUTF8(), Range(0.0f, 1.0f), 0.8f, percent));
            l.add(f(P::drumPan[k], (t + " Pan").toRawUTF8(), Range(-1.0f, 1.0f), 0.0f, percent));
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::drumMute[k], 1}, t + " Mute",
                                                               juce::StringArray{"Off", "On"}, 0));
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::drumsOn, 1}, "Drums On", juce::StringArray{"Off", "On"}, 0));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::drumsRate, 1}, "Drums Rate", rates, 1));
        l.add(f(P::drumsSwing, "Drums Swing", Range(0.0f, 0.75f), 0.0f, percent));
        l.add(f(P::drumsLevel, "Drums Level", Range(0.0f, 1.0f), 0.7f, percent));
    }
    return l;
}

LMWSynthProcessor::LMWSynthProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "LMWSynth", createLayout(floatInfo)) {
    namespace P = lmw::param;
    auto get = [this](const char* id) { auto* p = apvts.getRawParameterValue(id); jassert(p != nullptr); return p; };
    bindRaw(raw, get);
    // Spec S5.33: the layer's values, one per parameter (defaults until a sound is chosen), read like raw.
    {
        const auto& params = getParameters();
        layerValues = std::make_unique<std::atomic<float>[]>(static_cast<std::size_t>(params.size()));
        for (int i = 0; i < params.size(); ++i)
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(params[i])) {
                paramIndex[r->paramID.toStdString()] = i;
                layerValues[static_cast<std::size_t>(i)].store(r->convertFrom0to1(r->getDefaultValue()));
            }
        bindRaw(layerRaw, [this](const char* id) { return &layerValues[static_cast<std::size_t>(paramIndex.at(id))]; });
    }
    keyboard.addListener(this);
    for (auto* param : getParameters()) param->addListener(this);   // Spec S10.10 /serial
    apvts.state.addListener(this);

    // Spec S10: 9P server — a Unix socket per instance, TCP when ninep_tcp is set in the config file.
    ninep = std::make_unique<NinePService>(*this);
    const auto settings = lmw::ui::parseConfig(LMWSynthEditor::configFile().loadFileAsString().toStdString());
    ninepAddress = ninep->start(settings.tcpEndpoint());
    std::fprintf(stderr, "LMW-Synth 9P: %s\n", ninepAddress.empty() ? "(not available)" : ninepAddress.c_str());
}

void LMWSynthProcessor::bindRaw(RawParams& r, const std::function<std::atomic<float>*(const char*)>& get) {
    namespace P = lmw::param;
    r.voices = get(P::voices); r.mixNoise = get(P::mixNoise); r.vcaInitial = get(P::vcaInitial);
    for (std::size_t n = 0; n < 2; ++n) {
        r.cutoff[n] = get(P::vcfCutoff[n]); r.resonance[n] = get(P::vcfRes[n]); r.vcfEnv[n] = get(P::vcfEnv[n]); r.vcfKey[n] = get(P::vcfKey[n]);
        r.vcfSlope[n] = get(P::vcfSlope[n]); r.vcfType[n] = get(P::vcfType[n]);
    }
    r.e1a = get(P::env1Attack); r.e1d = get(P::env1Decay); r.e1s = get(P::env1Sustain); r.e1r = get(P::env1Release);
    r.e2a = get(P::env2Attack); r.e2d = get(P::env2Decay); r.e2s = get(P::env2Sustain); r.e2r = get(P::env2Release);
    r.lfoRate = get(P::lfoRate); r.lfoWave = get(P::lfoWave); r.gain = get(P::gain);
    r.lfo2Rate = get(P::lfo2Rate); r.lfo2Wave = get(P::lfo2Wave);
    r.lfoDelay = get(P::lfoDelay); r.lfo2Delay = get(P::lfo2Delay);
    r.lfoShape = get(P::lfoShape); r.lfo2Shape = get(P::lfo2Shape);   // Spec S5.28
    r.lfoPolarity = get(P::lfoPolarity); r.lfo2Polarity = get(P::lfo2Polarity);   // Spec S5.30
    r.outPan = get(P::outPan); r.outSpread = get(P::outSpread); r.spreadMode = get(P::spreadMode);
    r.glide = get(P::glide); r.glideMode = get(P::glideMode); r.bendRange = get(P::bendRange);
    for (std::size_t k = 0; k < 3; ++k) r.mvcaLevel[k] = get(P::mvcaLevel[k]);   // Spec S5.32
    for (std::size_t k = 0; k < 3; ++k) { r.mix2Level[k] = get(P::mix2Level[k]); r.mix2Pan[k] = get(P::mix2Pan[k]); } r.tremolo = get(P::vcaTremolo);
    r.vcaVelocity = get(P::vcaVelocity);
    r.revMix = get(P::reverbMix); r.revSize = get(P::reverbSize);
    r.revDamping = get(P::reverbDamping); r.revWidth = get(P::reverbWidth);
    r.revType = get(P::reverbType); r.revPredelay = get(P::reverbPredelay);
    r.combFreq = get(P::combFreq); r.combKey = get(P::combKey); r.combFeedback = get(P::combFeedback);
    r.combDamping = get(P::combDamping); r.combMix = get(P::combMix);
    r.delayTime = get(P::delayTime); r.delayFeedback = get(P::delayFeedback); r.delayDamping = get(P::delayDamping);
    r.delaySpread = get(P::delaySpread); r.delayMix = get(P::delayMix);
    r.ensembleDepth = get(P::ensembleDepth); r.ensembleRate = get(P::ensembleRate);
    r.ensembleShimmer = get(P::ensembleShimmer); r.ensembleMix = get(P::ensembleMix);
    r.noiseColour = get(P::noiseColour); r.noiseRate = get(P::noiseRate); r.noiseSmooth = get(P::noiseSmooth);
    r.formantVowel = get(P::formantVowel); r.formantVoice = get(P::formantVoice);
    r.formantRes = get(P::formantRes); r.formantMix = get(P::formantMix);
    r.vcfRouting = get(P::vcfRouting);
    r.effectsOrder = get(P::effectsOrder);
    for (std::size_t n = 0; n < 3; ++n) {
        r.wave[n] = get(P::vcoWave[n]); r.fm[n] = get(P::vcoFm[n]); r.pm[n] = get(P::vcoPm[n]); r.shape[n] = get(P::vcoShape[n]); r.octave[n] = get(P::vcoOctave[n]);
        r.tune[n] = get(P::vcoTune[n]); r.mixVco[n] = get(P::mixVco[n]);
    }
    r.layerLevel = get(P::layerLevel); r.layerTranspose = get(P::layerTranspose); r.layerDetune = get(P::layerDetune);   // S5.33
    r.layerMode = get(P::layerMode); r.layerSplit = get(P::layerSplit);
    for (std::size_t k = 0; k < 9; ++k) r.sinesLevel[k] = get(P::sinesLevel[k]);   // S5.34
    r.sinesSet = get(P::sinesSet); r.sinesChain = get(P::sinesChain);
    for (std::size_t k = 0; k < 16; ++k) { r.seqNote[k] = get(P::seqNote[k]); r.seqGate[k] = get(P::seqGate[k]); r.seqAccent[k] = get(P::seqAccent[k]); }   // S5.35
    r.seqLength = get(P::seqLength); r.seqTempo = get(P::seqTempo); r.seqRate = get(P::seqRate);
    r.seqSwing = get(P::seqSwing); r.seqGateLen = get(P::seqGateLen); r.seqMode = get(P::seqMode); r.seqHumanize = get(P::seqHumanize);
    for (std::size_t k = 0; k < 16; ++k) { r.seq2Note[k] = get(P::seq2Note[k]); r.seq2Gate[k] = get(P::seq2Gate[k]); r.seq2Accent[k] = get(P::seq2Accent[k]); }   // S5.36
    r.seq2Length = get(P::seq2Length); r.seq2Rate = get(P::seq2Rate); r.seq2Swing = get(P::seq2Swing); r.seq2GateLen = get(P::seq2GateLen);
    r.seq2Humanize = get(P::seq2Humanize); r.seq2On = get(P::seq2On); r.seq2Chain = get(P::seq2Chain);
    r.seqTarget = get(P::seqTarget); r.seq2Target = get(P::seq2Target);
    r.playerTempo = get(P::playerTempo); r.playerLoop = get(P::playerLoop);   // S5.37
    r.playerTranspose = get(P::playerTranspose); r.playerTarget = get(P::playerTarget);
    r.resModel = get(P::resModel); r.resTune = get(P::resTune); r.resKey = get(P::resKey); r.resDecay = get(P::resDecay);   // S5.38
    r.resDamping = get(P::resDamping); r.resSpread = get(P::resSpread); r.resPosition = get(P::resPosition);
    r.resStrike = get(P::resStrike); r.resHardness = get(P::resHardness); r.resLevel = get(P::resLevel);
    for (std::size_t k = 0; k < 8; ++k) {                                   // S5.39
        r.drumSound[k] = get(P::drumSound[k]); r.drumTune[k] = get(P::drumTune[k]); r.drumDecay[k] = get(P::drumDecay[k]);
        r.drumLevel[k] = get(P::drumLevel[k]); r.drumPan[k] = get(P::drumPan[k]); r.drumMute[k] = get(P::drumMute[k]);
    }
    r.drumsOn = get(P::drumsOn); r.drumsRate = get(P::drumsRate); r.drumsSwing = get(P::drumsSwing); r.drumsLevel = get(P::drumsLevel);
}

LMWSynthProcessor::~LMWSynthProcessor() {
    ninep.reset();                                   // stops the 9P threads before anything else goes
    apvts.state.removeListener(this);
    for (auto* param : getParameters()) param->removeListener(this);
    keyboard.removeListener(this);
}

void LMWSynthProcessor::handleNoteOn(juce::MidiKeyboardState*, int channel, int note, float velocity) {
    if (applyingMidiInput) return;
    guiToAudio.push({lmw::dsp::NoteEvent::Kind::On, static_cast<unsigned char>(channel),
                     static_cast<unsigned char>(note), velocity});
}

void LMWSynthProcessor::handleNoteOff(juce::MidiKeyboardState*, int channel, int note, float) {
    if (applyingMidiInput) return;
    guiToAudio.push({lmw::dsp::NoteEvent::Kind::Off, static_cast<unsigned char>(channel),
                     static_cast<unsigned char>(note), 0.0f});
}

void LMWSynthProcessor::resetKeyboardDisplay() {
    audioToGui.clear();
    keyboard.reset();            // clears the display only; does not notify listeners
}

void LMWSynthProcessor::updateKeyboardFromMidiInput() {
    const juce::ScopedValueSetter<bool> guard(applyingMidiInput, true);
    lmw::dsp::NoteEvent e;
    while (audioToGui.pop(e)) {
        if (e.kind == lmw::dsp::NoteEvent::Kind::On)       keyboard.noteOn(e.channel, e.note, e.velocity);
        else if (e.kind == lmw::dsp::NoteEvent::Kind::Off) keyboard.noteOff(e.channel, e.note, 0.0f);
        else                                                keyboard.allNotesOff(e.channel);
    }
}

void LMWSynthProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine.prepare(sampleRate);
    layerEngine.prepare(sampleRate);               // Spec S5.33
    layerBufL.assign(static_cast<std::size_t>(std::max(samplesPerBlock, 512)), 0.0f);   // allocates: here
    layerBufR.assign(layerBufL.size(), 0.0f);
    layerLevelSmooth.reset(sampleRate, 0.02);
    layerLevelSmooth.setCurrentAndTargetValue(raw.layerLevel->load());
    layerRouter.clear();
    sequencer.prepare(sampleRate);                 // Spec S5.35
    sequencer2.prepare(sampleRate);                // Spec S5.36
    player.prepare(sampleRate);                    // Spec S5.37
    drumClock.prepare(sampleRate);                 // Spec S5.39
    for (auto& v : drumVoices) v.prepare(sampleRate);
    drumBufL.assign(layerBufL.size(), 0.0f);
    drumBufR.assign(layerBufL.size(), 0.0f);
    loadMeter.prepare(sampleRate);                 // Spec S6.28
    pullParameters(engine, raw, false);
    reverb.setParameters(reverbParameters());      // before setSampleRate, which makes them current (no glide)
    reverb.setSampleRate(sampleRate);              // allocates: here, not on the audio thread
    reverb.reset();
    hall.setParameters(raw.revSize->load(), raw.revDamping->load(), raw.revWidth->load());
    hall.prepare(sampleRate);                      // allocates: Spec S7.15
    hallShown = raw.revType->load() >= 0.5f;
    predelayBuf.assign(static_cast<std::size_t>(std::ceil(0.2 * sampleRate)) + 4, Stereo{});
    predelayPos = 0;
    predelayNow = predelayTarget = static_cast<double>(raw.revPredelay->load()) * sampleRate;
    reverbMix.reset(sampleRate, 0.02);
    reverbMix.setCurrentAndTargetValue(raw.revMix->load());
    reverbRunning = false;
    combL.prepare(sampleRate); combR.prepare(sampleRate);   // allocates: Spec S7.6
    combMix.reset(sampleRate, 0.02);
    combMix.setCurrentAndTargetValue(raw.combMix->load());
    combRunning = false;
    delayFx.prepare(sampleRate);                   // allocates: Spec S7.8
    delayMix.reset(sampleRate, 0.02);
    delayMix.setCurrentAndTargetValue(raw.delayMix->load());
    delayRunning = false;
    ensembleFx.prepare(sampleRate);                // allocates: Spec S7.11
    ensembleMix.reset(sampleRate, 0.02);
    ensembleMix.setCurrentAndTargetValue(raw.ensembleMix->load());
    ensembleRunning = false;
    prevComb = {}; prevEnsemble = {}; prevDelay = {}; prevReverb = {};
}

juce::Reverb::Parameters LMWSynthProcessor::reverbParameters() const noexcept {
    juce::Reverb::Parameters rp;
    rp.roomSize = raw.revSize->load();
    rp.damping = raw.revDamping->load();
    rp.width = raw.revWidth->load();
    rp.wetLevel = 1.0f / 3.0f;                     // JUCE scales wet by 3: about unity loudness
    rp.dryLevel = 0.0f;                            // wet only; dry is mixed in applyReverb
    return rp;
}

// Spec S7.4: out = dry x (1 - mix) + wet x mix, mix smoothed over 20 ms. The reverb runs while Mix is
// above 0 or still fading; once Mix has reached 0 it stops and its tail is cleared (it would be silent).
LMWSynthProcessor::Stereo LMWSynthProcessor::reverbSample(Stereo in, bool stereo) noexcept {
    if (!reverbRunning && !reverbMix.isSmoothing() && reverbMix.getCurrentValue() <= 0.0f) return in;
    reverbRunning = true;
    Stereo wet = predelay(in);                    // Spec S7.15: 0 = exactly the input
    if (hallShown) {                              // S7.15: Hall (the engine has its own level and damping)
        hall.process(wet.l, stereo ? wet.r : wet.l, wet.l, wet.r);
        if (!stereo) wet.r = wet.l;
    } else {
        if (stereo) reverb.processStereo(&wet.l, &wet.r, 1);
        else        { reverb.processMono(&wet.l, 1); wet.r = wet.l; }
        // Spec S7.4 (2026-11-26): the same loudness at every Size, and Damping darkens the tail audibly.
        const float k = reverbLpCoeff;
        reverbLp.l = wet.l * reverbSizeGain * (1.0f - k) + reverbLp.l * k;
        reverbLp.r = wet.r * reverbSizeGain * (1.0f - k) + reverbLp.r * k;
        wet = reverbLp;
    }
    const float m = reverbMix.getNextValue();
    const Stereo out{in.l * (1.0f - m) + wet.l * m, in.r * (1.0f - m) + wet.r * m};
    if (!reverbMix.isSmoothing() && reverbMix.getCurrentValue() <= 0.0f) {
        reverb.reset();                            // RT-safe: clears the delay lines
        hall.reset();
        std::fill(predelayBuf.begin(), predelayBuf.end(), Stereo{});
        reverbLp = {};
        reverbRunning = false;
    }
    return out;
}

// Spec S7.15: Pre-delay on the reverb input; a change glides (about 50 ms), 0 is exactly the input.
LMWSynthProcessor::Stereo LMWSynthProcessor::predelay(Stereo in) noexcept {
    const auto n = predelayBuf.size();
    if (n == 0) return in;
    predelayBuf[predelayPos] = in;
    predelayNow += (predelayTarget - predelayNow) * 0.0005;
    if (std::fabs(predelayTarget - predelayNow) < 0.01) predelayNow = predelayTarget;
    Stereo out = in;
    if (predelayNow > 0.0) {
        double rp = static_cast<double>(predelayPos) - std::min(predelayNow, static_cast<double>(n - 2));
        if (rp < 0) rp += static_cast<double>(n);
        const auto i0 = static_cast<std::size_t>(rp);
        const auto i1 = i0 + 1 == n ? 0 : i0 + 1;
        const float f = static_cast<float>(rp - static_cast<double>(i0));
        out = {predelayBuf[i0].l + (predelayBuf[i1].l - predelayBuf[i0].l) * f,
               predelayBuf[i0].r + (predelayBuf[i1].r - predelayBuf[i0].r) * f};
    }
    predelayPos = predelayPos + 1 == n ? 0 : predelayPos + 1;
    return out;
}

// Spec S7.6: COMB, the same Mix rule as the reverb.
LMWSynthProcessor::Stereo LMWSynthProcessor::combSample(Stereo in) noexcept {
    if (!combRunning && !combMix.isSmoothing() && combMix.getCurrentValue() <= 0.0f) return in;
    combRunning = true;
    const float m = combMix.getNextValue();
    const Stereo wet{combL.process(in.l), combR.process(in.r)};
    const Stereo out{in.l * (1.0f - m) + wet.l * m, in.r * (1.0f - m) + wet.r * m};
    if (!combMix.isSmoothing() && combMix.getCurrentValue() <= 0.0f) {
        combL.reset(); combR.reset();
        combRunning = false;
    }
    return out;
}

// Spec S7.11: ENSEMBLE, the same Mix rule (0: not run, the input passes exactly).
LMWSynthProcessor::Stereo LMWSynthProcessor::ensembleSample(Stereo in) noexcept {
    if (!ensembleRunning && !ensembleMix.isSmoothing() && ensembleMix.getCurrentValue() <= 0.0f) return in;
    ensembleRunning = true;
    const float m = ensembleMix.getNextValue();
    Stereo wet;
    ensembleFx.process(in.l, in.r, wet.l, wet.r);
    const Stereo out{in.l * (1.0f - m) + wet.l * m, in.r * (1.0f - m) + wet.r * m};
    if (!ensembleMix.isSmoothing() && ensembleMix.getCurrentValue() <= 0.0f) {
        ensembleFx.reset();
        ensembleRunning = false;
    }
    return out;
}

// Spec S7.8: DELAY, the same Mix rule.
LMWSynthProcessor::Stereo LMWSynthProcessor::delaySample(Stereo in) noexcept {
    if (!delayRunning && !delayMix.isSmoothing() && delayMix.getCurrentValue() <= 0.0f) return in;
    delayRunning = true;
    const float m = delayMix.getNextValue();
    Stereo wet;
    delayFx.process(in.l, in.r, wet.l, wet.r);
    const Stereo out{in.l * (1.0f - m) + wet.l * m, in.r * (1.0f - m) + wet.r * m};
    if (!delayMix.isSmoothing() && delayMix.getCurrentValue() <= 0.0f) {
        delayFx.reset();
        delayRunning = false;
    }
    return out;
}

// Spec S7.4, S7.6, S7.8, S7.11: the effects rack. Effect inputs read out.out (the synth after OUT), comb.out,
// ensemble.out, delay.out and reverb.out: their normalled sources (out.out -> COMB -> ENSEMBLE -> DELAY -> REVERB
// -> main.in; since S7.14 in the order of effects.order) or their cables. Per sample in the effects order, then main;
// a source later in that order is its previous sample's value.
void LMWSynthProcessor::processEffects(float* left, float* right, int n) noexcept {
    using lmw::dsp::In;
    using lmw::dsp::Out;
    reverbMix.setTargetValue(raw.revMix->load());
    combMix.setTargetValue(raw.combMix->load());
    delayMix.setTargetValue(raw.delayMix->load());
    ensembleMix.setTargetValue(raw.ensembleMix->load());
    ensembleFx.setParameters(raw.ensembleDepth->load(), raw.ensembleRate->load(), raw.ensembleShimmer->load());
    delayFx.setParameters(raw.delayTime->load(), raw.delayFeedback->load(), raw.delayDamping->load(), raw.delaySpread->load());
    predelayTarget = static_cast<double>(raw.revPredelay->load()) * getSampleRate();   // Spec S7.15
    if (const bool h = raw.revType->load() >= 0.5f; h != hallShown) {   // S7.15: a switch starts the other engine clean
        hallShown = h;
        if (h) hall.reset(); else reverb.reset();
        reverbLp = {};
    }
    if (hallShown) hall.setParameters(raw.revSize->load(), raw.revDamping->load(), raw.revWidth->load());
    if (reverbRunning || reverbMix.isSmoothing() || reverbMix.getTargetValue() > 0.0f) {
        reverb.setParameters(reverbParameters());
        // Spec S7.4 (2026-11-26). Size: Freeverb's combs feed back g = 0.7 + 0.28 x Size, so a held note builds up
        // up to 1 / (1 - g^2) in energy (in practice about half that in dB, measured: +3 dB at 95 %): above Size 50 %
        // the wet level is scaled down by the fourth root of that ratio (never up), so a
        // cathedral is as loud as a hall instead of overloading. Damping: a one-pole lowpass on the wet signal,
        // 20 kHz at 0 down to 1.2 kHz at 100 % (cutoff = 20 kHz x 0.06^(Damping^2)), on top of Freeverb's own.
        const double g = 0.7 + 0.28 * static_cast<double>(raw.revSize->load()), gRef = 0.84;
        reverbSizeGain = static_cast<float>(std::min(1.0, std::pow((1.0 - g * g) / (1.0 - gRef * gRef), 0.25)));   // measured: half the theory in dB
        const double d = static_cast<double>(raw.revDamping->load());
        const double fc = 20000.0 * std::pow(0.06, d * d);
        reverbLpCoeff = static_cast<float>(std::exp(-2.0 * juce::MathConstants<double>::pi * std::min(fc, 0.45 * getSampleRate()) / getSampleRate()));
    }
    {   // COMB frequency with key tracking (newest note), feedback, damping
        const double hz = static_cast<double>(raw.combFreq->load())
                        * std::exp2(static_cast<double>(raw.combKey->load() * engine.newestKeyOctaves()));
        for (auto* c : {&combL, &combR}) c->setParameters(hz, raw.combFeedback->load(), raw.combDamping->load());
    }
    const auto& patch = engine.getPatch();
    struct Source { Out out; float level; };
    struct Sources { std::array<Source, lmw::dsp::Patch::maxPins> s{}; int n = 0; bool plain = false; };
    const auto sourcesOf = [&patch](In in) {
        Sources r;
        const int k = patch.pinCount(in);
        if (k == 0) {                                 // normalled: one source at full level
            r.s[0] = {patch.normals(in).s[0].source, 1.0f}; r.n = 1; r.plain = true;   // S7.14: the effects order
        } else {
            for (int i = 0; i < k; ++i) r.s[static_cast<std::size_t>(i)] = {static_cast<Out>(patch.pin(in, i).source), patch.pin(in, i).level};
            r.n = k;
        }
        return r;
    };
    const Sources comb = sourcesOf(In::CombIn), ens = sourcesOf(In::EnsembleIn), dly = sourcesOf(In::DelayIn), rev = sourcesOf(In::ReverbIn),
                  mainIn = sourcesOf(In::MainIn);
    const bool stereo = right != nullptr;
    const auto order = lmw::dsp::effectOrder(patch.effectOrderIndex());
    for (int i = 0; i < n; ++i) {
        const Stereo synth{left[i], stereo ? right[i] : left[i]};
        Stereo combOut = prevComb, ensOut = prevEnsemble, delayOut = prevDelay, revOut = prevReverb;   // until computed this sample
        const auto value = [&](Out o) {
            switch (o) {
                case Out::OutOut:    return synth;
                case Out::CombOut:   return combOut;
                case Out::EnsembleOut: return ensOut;
                case Out::DelayOut:  return delayOut;
                case Out::ReverbOut: return revOut;
                default:             return Stereo{};
            }
        };
        const auto sum = [&](const Sources& src) {
            if (src.plain) return value(src.s[0].out);   // exactly the source (default: bit-identical)
            Stereo t;
            for (int k = 0; k < src.n; ++k) {
                const auto v = value(src.s[static_cast<std::size_t>(k)].out);
                t.l += v.l * src.s[static_cast<std::size_t>(k)].level;
                t.r += v.r * src.s[static_cast<std::size_t>(k)].level;
            }
            return t;
        };
        for (const int e : order) {                   // Spec S7.14: in the chain's order
            switch (e) {
                case 0:  combOut = combSample(sum(comb)); break;
                case 1:  ensOut = ensembleSample(sum(ens)); break;
                case 2:  delayOut = delaySample(sum(dly)); break;
                default: revOut = reverbSample(sum(rev), stereo); break;
            }
        }
        const Stereo out = sum(mainIn);
        mainPeak = std::fmax(mainPeak, std::fmax(std::fabs(out.l), stereo ? std::fabs(out.r) : 0.0f));   // S5.31
        left[i] = lmw::dsp::MainLimiter::process(out.l);   // Spec S7.4 (2026-11-26): no clipping after the effects
        if (stereo) right[i] = lmw::dsp::MainLimiter::process(out.r);
        prevComb = combOut;
        prevEnsemble = ensOut;
        prevDelay = delayOut;
        prevReverb = revOut;
    }
}

bool LMWSynthProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void LMWSynthProcessor::pullParameters(lmw::dsp::Engine& e, const RawParams& r, bool isLayer) noexcept {
    lmw::dsp::VoiceParams p;
    for (std::size_t n = 0; n < 3; ++n) p.waves[n] = static_cast<lmw::dsp::Waveform>(static_cast<int>(r.wave[n]->load()));
    p.attack      = r.e1a->load(); p.decay      = r.e1d->load();
    p.sustain     = r.e1s->load(); p.release    = r.e1r->load();
    p.env2Attack  = r.e2a->load(); p.env2Decay  = r.e2d->load();
    p.env2Sustain = r.e2s->load(); p.env2Release = r.e2r->load();
    e.setParams(p);

    lmw::dsp::ModParams m;
    for (std::size_t n = 0; n < 3; ++n) {
        m.fmSemitones[n] = r.fm[n]->load();
        m.pmIndex[n]     = r.pm[n]->load();        // Spec S5.20
        m.vcoShape[n]    = r.shape[n]->load();     // Spec S5.28
        m.octave[n]      = static_cast<int>(r.octave[n]->load()) - 2;    // choice index 0..4 = -2..+2
        m.tune[n]        = r.tune[n]->load();
        m.mixVco[n]      = r.mixVco[n]->load();
    }
    m.mixNoise    = r.mixNoise->load();
    const auto slope = [&r](std::size_t n) { return static_cast<lmw::dsp::FilterSlope>(static_cast<int>(r.vcfSlope[n]->load())); };
    const auto type  = [&r](std::size_t n) { return static_cast<lmw::dsp::FilterType>(static_cast<int>(r.vcfType[n]->load())); };
    m.cutoff      = r.cutoff[0]->load();   m.resonance     = r.resonance[0]->load();
    m.envOctaves  = r.vcfEnv[0]->load();   m.vcfSlope      = slope(0);   m.vcfType = type(0);
    m.vcf2Cutoff  = r.cutoff[1]->load();   m.vcf2Resonance = r.resonance[1]->load();
    m.vcf2EnvOctaves = r.vcfEnv[1]->load(); m.vcf2Slope    = slope(1);   m.vcf2Type = type(1);
    m.keyTrack    = r.vcfKey[0]->load();   m.vcf2KeyTrack  = r.vcfKey[1]->load();
    m.formantVowel = r.formantVowel->load();      // Spec S5.16
    m.formantVoice = static_cast<lmw::dsp::FormantVoice>(static_cast<int>(r.formantVoice->load()));
    m.formantRes   = r.formantRes->load();
    m.formantMix   = r.formantMix->load();
    m.vcfRouting   = r.vcfRouting->load() >= 0.5f ? lmw::dsp::VcfRouting::Parallel : lmw::dsp::VcfRouting::Serial;   // Spec S5.17
    m.effectOrder  = effectOrder();                   // Spec S7.14 (the main one: the effects are shared)
    m.vcaInitial  = r.vcaInitial->load();
    m.lfoRate     = r.lfoRate->load();
    m.lfoWave     = static_cast<lmw::dsp::LfoWave>(static_cast<int>(r.lfoWave->load()));
    m.lfo2Rate    = r.lfo2Rate->load();
    m.lfo2Wave    = static_cast<lmw::dsp::LfoWave>(static_cast<int>(r.lfo2Wave->load()));
    m.lfoDelay    = {r.lfoDelay->load(), r.lfo2Delay->load()};          // Spec S5.24
    m.lfoPolarity = {static_cast<lmw::dsp::LfoPolarity>(static_cast<int>(r.lfoPolarity->load())),   // Spec S5.30
                     static_cast<lmw::dsp::LfoPolarity>(static_cast<int>(r.lfo2Polarity->load()))};
    m.lfoShape    = r.lfoShape->load();                                    // Spec S5.28
    m.lfo2Shape   = r.lfo2Shape->load();
    m.pan         = r.outPan->load();                                      // Spec S5.25
    m.spread      = r.outSpread->load();
    m.spreadMode  = static_cast<lmw::dsp::SpreadMode>(static_cast<int>(r.spreadMode->load()));
    m.glide       = (isLayer ? raw : r).glide->load();   // S5.33: the layer glides as the main sound                                       // Spec S5.27
    m.glideMode   = static_cast<lmw::dsp::GlideMode>(static_cast<int>((isLayer ? raw : r).glideMode->load()));
    for (std::size_t k = 0; k < 3; ++k) { m.mix2Level[k] = r.mix2Level[k]->load(); m.mix2Pan[k] = r.mix2Pan[k]->load(); }   // S5.26
    for (std::size_t k = 0; k < 3; ++k) m.mvcaLevel[k] = r.mvcaLevel[k]->load();   // S5.32
    for (std::size_t k = 0; k < 9; ++k) m.sines.level[k] = r.sinesLevel[k]->load();   // S5.34
    m.sines.set = static_cast<lmw::dsp::SinesSet>(std::clamp(static_cast<int>(r.sinesSet->load() + 0.5f), 0, 3));
    m.sines.chain = r.sinesChain->load();
    m.res.model = static_cast<lmw::dsp::ResModel>(std::clamp(static_cast<int>(r.resModel->load() + 0.5f), 0, 4));   // S5.38
    m.res.tune = r.resTune->load(); m.res.key = r.resKey->load(); m.res.decay = r.resDecay->load();
    m.res.damping = r.resDamping->load(); m.res.spread = r.resSpread->load(); m.res.position = r.resPosition->load();
    m.res.strike = static_cast<lmw::dsp::ResStrike>(std::clamp(static_cast<int>(r.resStrike->load() + 0.5f), 0, 2));
    m.res.hardness = r.resHardness->load(); m.res.level = r.resLevel->load();
    m.tremolo     = r.tremolo->load();
    m.vcaVelocity = r.vcaVelocity->load();
    m.noiseColour = static_cast<lmw::dsp::NoiseColour>(static_cast<int>(r.noiseColour->load()));
    m.randRate    = r.noiseRate->load();
    m.randSmooth  = r.noiseSmooth->load();
    e.setModParams(m);

    e.setGain(r.gain->load());
    e.setVoiceCount(static_cast<int>(r.voices->load()));
}

// Spec S5.33: each note to the main sound, the layer or both (by the layer's mode); a note-off where its note-on went.
// Spec S5.35: in Key mode with Run on, the keys steer SEQ (transpose, start, stop) instead of playing; its own notes
// come with fromSeq.
void LMWSynthProcessor::applyNoteEvent(const lmw::dsp::NoteEvent& e, bool fromSeq) noexcept { applyNoteEvent(e, fromSeq, 2); }

void LMWSynthProcessor::applyNoteEvent(const lmw::dsp::NoteEvent& e, bool fromSeq, int target) noexcept {
    using K = lmw::dsp::NoteEvent::Kind;
    if (!fromSeq && seqRunning() && seqMode() == lmw::dsp::SeqMode::Key && e.kind != K::AllOff) {
        const auto n = static_cast<std::size_t>(std::clamp(static_cast<int>(e.note), 0, 127));
        if (e.kind == K::On && !seqKeys[n]) { seqKeys[n] = true; ++seqKeyCount; seqLastKey = e.note; }
        else if (e.kind == K::Off && seqKeys[n]) { seqKeys[n] = false; --seqKeyCount; }
        return;
    }
    if (e.kind == K::On) {
        const auto r = layerRouter.on(layerMode(), layerOn.load(std::memory_order_relaxed), e.note, e.channel,
                                      layerSplitNote(), juce::roundToInt(raw.layerTranspose->load()), target);
        if (r.main) engine.noteOn(e.note, e.velocity);
        if (r.layer) layerEngine.noteOn(r.layerNote, e.velocity);
    } else if (e.kind == K::Off) {
        const auto r = layerRouter.off(e.note, e.channel);
        if (r.main || !r.layer) engine.noteOff(e.note);
        if (r.layer) layerEngine.noteOff(r.layerNote);
    } else {
        engine.allNotesOff();
        layerEngine.allNotesOff();
        layerRouter.clear();
        seqKeys.fill(false);
        seqKeyCount = 0;
    }
}

// Spec S5.35: the sequencer's settings from the parameters.
// Spec S5.36: which = 1 for SEQ 2 (the tempo is SEQ 1's).
lmw::dsp::SeqSettings LMWSynthProcessor::seqSettings(int which) const noexcept {
    lmw::dsp::SeqSettings s;
    const auto index = [](std::atomic<float>* p) { return static_cast<int>(p->load() + 0.5f); };
    const bool two = which == 1;
    for (std::size_t k = 0; k < 16; ++k) {
        s.steps[k].note = lmw::dsp::seqNoteLowest + index((two ? raw.seq2Note : raw.seqNote)[k]);
        s.steps[k].gate = static_cast<lmw::dsp::SeqGate>(std::clamp(index((two ? raw.seq2Gate : raw.seqGate)[k]), 0, 2));
        s.steps[k].accent = index((two ? raw.seq2Accent : raw.seqAccent)[k]) == 1;
        s.steps[k].part = which;
    }
    s.length = std::clamp(index(two ? raw.seq2Length : raw.seqLength), 1, 16);
    s.bpm = raw.seqTempo->load();
    s.rate = static_cast<lmw::dsp::SeqRate>(std::clamp(index(two ? raw.seq2Rate : raw.seqRate), 0, 4));
    s.swing = (two ? raw.seq2Swing : raw.seqSwing)->load();
    s.gateLength = (two ? raw.seq2GateLen : raw.seqGateLen)->load();
    s.humanize = (two ? raw.seq2Humanize : raw.seqHumanize)->load();
    return s;
}

// Spec S5.35: this block's sequencer events (seqEvents). Free: runs while Run is on (in a DAW also only while the host
// plays, at its tempo and position); Key: while Run is on and a key is held, from step 1 at the first key, transposed
// by the last key against C4. Key changes take effect at the next block.
void LMWSynthProcessor::runSequencer(int n) noexcept {
    seqEventCount = 0;
    const auto emit = [this](const lmw::dsp::SeqEvent& ev) {
        if (seqEventCount < static_cast<int>(seqEvents.size())) seqEvents[static_cast<std::size_t>(seqEventCount++)] = ev;
    };
    auto s = seqSettings(0);
    const bool seq2On = raw.seq2On->load() >= 0.5f, chained = seq2Chained();
    const int length1 = s.length;
    if (chained) {                                       // Spec S5.36: SEQ 2's steps after SEQ 1's, SEQ 1's timing
        const auto s2 = seqSettings(1);
        for (int k = 0; k < s2.length; ++k) s.steps[static_cast<std::size_t>(length1 + k)] = s2.steps[static_cast<std::size_t>(k)];
        s.length = length1 + s2.length;
    }
    seqEventCount2 = 0;
    const auto emit2 = [this](const lmw::dsp::SeqEvent& ev) {
        if (seqEventCount2 < static_cast<int>(seqEvents2.size())) seqEvents2[static_cast<std::size_t>(seqEventCount2++)] = ev;
    };
    auto s2 = seqSettings(1);
    juce::Optional<juce::AudioPlayHead::PositionInfo> host;
    if (auto* ph = getPlayHead()) host = ph->getPosition();
    const bool hostClock = host.hasValue() && host->getBpm().hasValue() && host->getPpqPosition().hasValue();
    seqFromHost.store(hostClock, std::memory_order_relaxed);
    hostClockNow = hostClock;
    hostPlayingNow = hostClock && host->getIsPlaying();
    hostBpmNow = hostClock ? *host->getBpm() : 120.0;
    hostBeatNow = hostClock ? *host->getPpqPosition() : -1.0;
    if (hostClock) s.bpm = *host->getBpm();
    s2.bpm = s.bpm;
    const bool key = seqMode() == lmw::dsp::SeqMode::Key;
    bool want = seqRunning();
    if (key) want = want && seqKeyCount > 0;
    else if (hostClock) want = want && host->getIsPlaying();
    const int transpose = key ? seqLastKey - lmw::dsp::seqKeyCentre : 0;
    const double startBeat = !key && hostClock ? *host->getPpqPosition() : 0.0;
    double blockBeat = startBeat;                        // SEQ 1's clock at the block start (SEQ 2 joins it)
    if (!want) {
        if (sequencer.running()) sequencer.stop(0, emit);
        seqKeyStarted = false;
    } else {
        if (!sequencer.running()) sequencer.start(startBeat);
        else if (!key && hostClock) sequencer.setBeat(*host->getPpqPosition());   // follow the host's position
        blockBeat = sequencer.beat();
        sequencer.process(n, s, transpose, emit);
    }
    // Spec S5.36: SEQ 2 side by side (on, not chained), on the same clock.
    if (want && seq2On && !chained) {
        if (!sequencer2.running()) sequencer2.start(blockBeat);
        else sequencer2.setBeat(blockBeat);              // one clock for both
        sequencer2.process(n, s2, transpose, emit2);
    } else if (sequencer2.running()) {
        sequencer2.stop(0, emit2);
    }
    mergeSeqEvents(seqEvents2.data(), seqEventCount2);   // the two, each in time order, into seqEvents
    int shown1 = sequencer.running() ? sequencer.step() : -1, shown2 = sequencer2.running() ? sequencer2.step() : -1;
    if (chained && shown1 >= length1) { shown2 = shown1 - length1; shown1 = -1; }
    seqShownStep.store(shown1, std::memory_order_relaxed);
    seqShownStep2.store(shown2, std::memory_order_relaxed);
}

// Merges `count` events (in time order) into seqEvents (in time order); at the same sample, seqEvents' first.
void LMWSynthProcessor::mergeSeqEvents(const lmw::dsp::SeqEvent* more, int count) noexcept {
    if (count <= 0) return;
    std::array<lmw::dsp::SeqEvent, 256> merged{};
    int a = 0, b = 0, m = 0;
    while ((a < seqEventCount || b < count) && m < static_cast<int>(merged.size())) {
        const bool takeA = b >= count || (a < seqEventCount && seqEvents[static_cast<std::size_t>(a)].offset <= more[b].offset);
        merged[static_cast<std::size_t>(m++)] = takeA ? seqEvents[static_cast<std::size_t>(a++)] : more[b++];
    }
    seqEvents = merged;
    seqEventCount = m;
}

// Spec S5.37: the PLAYER's notes for this block (part 2, their file channel), into seqEvents. A new song starts over;
// a jump or Stop releases the sounding notes; in a DAW it plays while the host plays.
void LMWSynthProcessor::runPlayer(int n) noexcept {
    const auto* s = songForAudio.load(std::memory_order_acquire);
    int count = 0;
    const auto emit = [&](const lmw::dsp::PlayerEvent& p) {
        if (count >= static_cast<int>(playerEvents.size())) return;
        lmw::dsp::SeqEvent e;
        e.kind = p.on ? lmw::dsp::SeqEvent::Kind::On : lmw::dsp::SeqEvent::Kind::Off;
        e.offset = p.offset;
        e.note = p.note;
        e.velocity = p.velocity;
        e.part = 2;
        e.channel = p.channel;
        playerEvents[static_cast<std::size_t>(count++)] = e;
    };
    if (const auto g = playerGeneration.load(std::memory_order_acquire); g != playerSeenGeneration) {
        playerSeenGeneration = g;
        player.stop(nullptr, 0, emit);
        player.seek(s, 0.0, 0, emit);
    }
    if (const double to = playerSeekTo.exchange(-1.0, std::memory_order_relaxed); to >= 0.0) player.seek(s, to, 0, emit);
    const bool want = playerWanted.load(std::memory_order_relaxed) && s != nullptr && (!hostClockNow || hostPlayingNow);
    if (want && !player.playing()) player.play();
    if (!want && player.playing()) player.stop(s, 0, emit);
    const bool wasPlaying = player.playing();
    player.process(s, n, raw.playerTempo->load(), juce::roundToInt(raw.playerTranspose->load()), raw.playerLoop->load() >= 0.5f, emit);
    if (wasPlaying && !player.playing()) playerWanted.store(false, std::memory_order_relaxed);   // the end (no loop)
    playerPos.store(player.position(), std::memory_order_relaxed);
    // seqEvents holds at most 256; the player's (up to 512 in a dense block) go in as far as there is room.
    mergeSeqEvents(playerEvents.data(), count);
}

// Spec S5.39: a General MIDI drum note: the track with that sound (unless muted), else the spare voice.
void LMWSynthProcessor::drumHit(int offset, int note, float velocity) noexcept {
    const auto sound = lmw::dsp::gmDrum(note);
    if (!sound || drumTriggerCount >= static_cast<int>(drumTriggers.size())) return;
    int track = -1;
    for (int t = 0; t < lmw::dsp::drumTracks && track < 0; ++t)
        if (static_cast<int>(raw.drumSound[static_cast<std::size_t>(t)]->load() + 0.5f) == static_cast<int>(*sound)) track = t;
    if (track >= 0 && raw.drumMute[static_cast<std::size_t>(track)]->load() >= 0.5f) return;
    drumTriggers[static_cast<std::size_t>(drumTriggerCount++)] = {offset, track, static_cast<int>(*sound), velocity};
}

// Spec S5.39: the pattern's steps (while Run and DRUMS On; in a DAW while the host plays, at its position), the hits,
// the voices — added x DRUMS Level to the output (out.out), before the effects.
void LMWSynthProcessor::runDrums(float* left, float* right, int n) noexcept {
    const bool want = seqRunning() && raw.drumsOn->load() >= 0.5f && (!hostClockNow || hostPlayingNow);
    const auto& pattern = drumBuffers[static_cast<std::size_t>(drumActive.load(std::memory_order_acquire))];
    if (!want && drumClock.running()) drumClock.stop();
    if (want) {
        if (!drumClock.running()) drumClock.start(hostClockNow && hostBeatNow >= 0.0 ? hostBeatNow : 0.0);
        else if (hostClockNow && hostBeatNow >= 0.0) drumClock.setBeat(hostBeatNow);
        const double bpm = hostClockNow ? hostBpmNow : raw.seqTempo->load();
        const auto rate = static_cast<std::size_t>(std::clamp(static_cast<int>(raw.drumsRate->load() + 0.5f), 0, 4));
        drumClock.process(n, pattern, bpm, lmw::dsp::seqRateBeats[rate], raw.drumsSwing->load(), [&](int off, int t, float v) {
            if (raw.drumMute[static_cast<std::size_t>(t)]->load() >= 0.5f || drumTriggerCount >= static_cast<int>(drumTriggers.size())) return;
            drumTriggers[static_cast<std::size_t>(drumTriggerCount++)] = {off, t, -1, v};
        });
    }
    for (int t = 0; t < lmw::dsp::drumTracks; ++t)
        drumShown[static_cast<std::size_t>(t)].store(drumClock.running() ? drumClock.step(t) : -1, std::memory_order_relaxed);
    bool anySounding = drumTriggerCount > 0;
    for (const auto& v : drumVoices) anySounding = anySounding || v.sounding();
    if (!anySounding) return;                            // nothing to add: the output exactly as before
    std::sort(drumTriggers.begin(), drumTriggers.begin() + drumTriggerCount,
              [](const DrumTrigger& a, const DrumTrigger& b) { return a.offset < b.offset; });
    const float level = raw.drumsLevel->load();
    const auto settings = [&](int t) {
        lmw::dsp::DrumTrackSettings s;
        const auto ti = static_cast<std::size_t>(t);
        s.sound = static_cast<lmw::dsp::DrumSound>(std::clamp(static_cast<int>(raw.drumSound[ti]->load() + 0.5f), 0, 17));
        s.tune = raw.drumTune[ti]->load(); s.decay = raw.drumDecay[ti]->load();
        s.level = raw.drumLevel[ti]->load(); s.pan = raw.drumPan[ti]->load();
        return s;
    };
    int next = 0;
    for (int i = 0; i < n; ++i) {
        for (; next < drumTriggerCount && drumTriggers[static_cast<std::size_t>(next)].offset <= i; ++next) {
            const auto& tr = drumTriggers[static_cast<std::size_t>(next)];
            if (tr.track >= 0) drumVoices[static_cast<std::size_t>(tr.track)].hit(settings(tr.track), tr.velocity);
            else {
                lmw::dsp::DrumTrackSettings s;
                s.sound = static_cast<lmw::dsp::DrumSound>(tr.sound);
                drumVoices[lmw::dsp::drumTracks].hit(s, tr.velocity);
            }
        }
        float l = 0.0f, r = 0.0f;
        for (auto& v : drumVoices) v.process(l, r);
        if (right != nullptr) { left[i] += l * level; right[i] += r * level; }
        else left[i] += 0.5f * (l + r) * level;
    }
}

void LMWSynthProcessor::setDrumPattern(const lmw::dsp::DrumPattern& p) {   // message thread
    drums = p;
    const int next = 1 - drumActive.load(std::memory_order_relaxed);
    drumBuffers[static_cast<std::size_t>(next)] = p;
    drumActive.store(next, std::memory_order_release);
    const auto text = lmw::dsp::drumPatternText(p);
    if (p == lmw::dsp::DrumPattern{}) apvts.state.removeProperty(drumsProp, nullptr);
    else apvts.state.setProperty(drumsProp, juce::String::fromUTF8(text.c_str()), nullptr);
    ++drumSerial;
    noteChange();
}

// Spec S5.37: loads a MIDI file (message thread): the song for the PLAYER, its path in the state; stopped at 0.
bool LMWSynthProcessor::loadPlayerFile(const juce::File& f, juce::String& error) {
    juce::MemoryBlock data;
    if (!f.existsAsFile() || !f.loadFileAsData(data)) { error = "Cannot read " + f.getFullPathName(); return false; }
    std::string why;
    auto read = lmw::dsp::readMidiFile(std::string_view(static_cast<const char*>(data.getData()), data.getSize()), &why);
    if (!read) { error = f.getFileName() + ": " + juce::String(why); return false; }
    playerWanted.store(false, std::memory_order_relaxed);
    retiredSong = std::move(song);
    song = std::make_unique<lmw::dsp::MidiSong>(std::move(*read));
    songForAudio.store(song.get(), std::memory_order_release);
    playerGeneration.fetch_add(1, std::memory_order_acq_rel);
    apvts.state.setProperty(playerProp, f.getFullPathName(), nullptr);
    ++playerSerial;
    return true;
}

void LMWSynthProcessor::unloadPlayer() {
    playerWanted.store(false, std::memory_order_relaxed);
    if (song) {
        retiredSong = std::move(song);
        songForAudio.store(nullptr, std::memory_order_release);
        playerGeneration.fetch_add(1, std::memory_order_acq_rel);
    }
    apvts.state.removeProperty(playerProp, nullptr);
    ++playerSerial;
}

// Spec S5.35: a sequencer event at its sample: the outputs, then the note (through LAYER as a key would).
void LMWSynthProcessor::applySeqEvent(const lmw::dsp::SeqEvent& ev) noexcept {
    if (ev.part < 2) {                                   // S5.37: the PLAYER (part 2) has no outputs
        engine.setSeqSignals(ev.pitch, ev.gate, ev.accent, ev.part);   // S5.36: seq2.* for SEQ 2's steps
        layerEngine.setSeqSignals(ev.pitch, ev.gate, ev.accent, ev.part);
    }
    if (ev.kind == lmw::dsp::SeqEvent::Kind::Cv) return;
    if (ev.part == 2 && ev.channel == 10) {              // Spec S5.39: a MIDI file's drum part plays DRUMS
        if (ev.kind == lmw::dsp::SeqEvent::Kind::On) drumHit(ev.offset, ev.note, ev.velocity);
        return;
    }
    lmw::dsp::NoteEvent e;
    // S5.36: SEQ 1 / SEQ 2 kept apart in the LAYER router (channels 15, 16); S5.37: the PLAYER's notes on their file channel
    e.channel = static_cast<unsigned char>(ev.part == 2 ? std::clamp(ev.channel, 1, 16) : 15 + ev.part);
    e.note = static_cast<unsigned char>(ev.note);
    e.kind = ev.kind == lmw::dsp::SeqEvent::Kind::On ? lmw::dsp::NoteEvent::Kind::On : lmw::dsp::NoteEvent::Kind::Off;
    e.velocity = ev.velocity;
    const auto* targetParam = ev.part == 2 ? raw.playerTarget : ev.part == 1 ? raw.seq2Target : raw.seqTarget;
    const int target = std::clamp(static_cast<int>(targetParam->load() + 0.5f), 0, 2);
    applyNoteEvent(e, true, target);                      // S5.36: Main / Layer / Both
    audioToGui.push(e);                                  // the keyboard shows the sequencer's notes too
}

// Spec S3.4, S5.33: the bend (wheel x range) in both engines; the layer also its Detune (cents).
void LMWSynthProcessor::applyBend() noexcept {
    const double b = static_cast<double>(bendValue.load(std::memory_order_relaxed)) * bendRangeSemitones();
    engine.setPitchBend(b);
    layerEngine.setPitchBend(b + static_cast<double>(raw.layerDetune->load()) / 100.0);
}

// Spec S5.33 (choice H a): the layer, after its own OUT stage, x Level added to out.out (in place), in chunks of
// its buffer.
void LMWSynthProcessor::renderLayer(float* left, float* right, int n) noexcept {
    const int cap = static_cast<int>(layerBufL.size());
    if (cap == 0) return;
    while (n > 0) {
        const int c = std::min(n, cap);
        layerEngine.render(layerBufL.data(), right != nullptr ? layerBufR.data() : nullptr, c);
        for (int i = 0; i < c; ++i) {
            const float g = layerLevelSmooth.getNextValue();
            left[i] += layerBufL[static_cast<std::size_t>(i)] * g;
            if (right != nullptr) right[i] += layerBufR[static_cast<std::size_t>(i)] * g;
        }
        left += c;
        if (right != nullptr) right += c;
        n -= c;
    }
}

// Spec S3.4, S6.24: keys.bendrange 1 / 2 / 7 / 12 semitones.
double LMWSynthProcessor::bendRangeSemitones() const noexcept {
    static constexpr double ranges[] = {1.0, 2.0, 7.0, 12.0};
    const int i = std::clamp(static_cast<int>(raw.bendRange->load()), 0, 3);
    return ranges[i];
}

// External MIDI (host / MIDI device), audio thread: play it and queue notes for the keyboard display.
// Raw bytes are decoded in place (no MidiMessage copy, which allocates for SysEx) — Spec S10.2.
void LMWSynthProcessor::handleMidi(const juce::uint8* data, int size) noexcept {
    using M = lmw::dsp::MidiEvent::Kind;
    using K = lmw::dsp::NoteEvent::Kind;
    const auto m = lmw::dsp::parseMidi(data, size);
    lmw::dsp::NoteEvent e;
    e.channel = static_cast<unsigned char>(m.channel);
    e.note    = static_cast<unsigned char>(m.note);
    switch (m.kind) {
        case M::NoteOn:      e.kind = K::On; e.velocity = m.value; break;
        case M::NoteOff:     e.kind = K::Off; break;
        case M::AllNotesOff: e.kind = K::AllOff; break;
        case M::Sustain:                                                                       // Spec S3.3 (S5.33: both)
            engine.setSustain(m.value > 0.5f);
            layerEngine.setSustain(m.value > 0.5f);
            return;
        case M::PitchBend:                                                                     // Spec S3.4, S6.24
            bendValue.store(m.value, std::memory_order_relaxed);
            applyBend();
            return;
        case M::ModWheel:                                                                       // Spec S3.5
            engine.setModWheel(m.value);
            layerEngine.setModWheel(m.value);
            modWheelValue.store(m.value, std::memory_order_relaxed);
            return;
        case M::None:        return;
    }
    if (m.channel == 10) {                           // Spec S5.39: the drum channel plays DRUMS (General MIDI notes)
        if (e.kind == K::On) drumHit(midiOffset, e.note, e.velocity);
        return;
    }
    applyNoteEvent(e);
    audioToGui.push(e);                              // dropped if the GUI is not draining (editor closed)
}

void LMWSynthProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    struct LoadTimer {                                   // Spec S6.28: the whole block, whichever way it returns
        LMWSynthProcessor& p; int samples; double start = juce::Time::getMillisecondCounterHiRes();
        ~LoadTimer() {
            const double end = juce::Time::getMillisecondCounterHiRes();
            // An offline render (a DAW's bounce) is not real time: a slow block is no dropout there (crosscheck 47).
            p.loadMeter.block((end - start) / 1000.0, samples, end / 1000.0, !p.isNonRealtime());
            p.voicesPlaying.store(p.engine.activeVoices() + (p.layerWasOn ? p.layerEngine.activeVoices() : 0), std::memory_order_relaxed);
        }
    } loadTimer{*this, n};
    pullParameters(engine, raw, false);
    engine.setScope(scopeOn.load(std::memory_order_relaxed) ? scope.get() : nullptr);   // Spec S6.32

    lmw::dsp::PatchCommand pc;                           // cable changes (Spec S5.4), lock-free
    while (patchToAudio.pop(pc)) engine.apply(pc);
    // Spec S5.33: the layer — its cables always (they arrive with a new sound), the rest while one is chosen.
    while (layerPatchToAudio.pop(pc)) layerEngine.apply(pc);
    const bool layerNow = layerOn.load(std::memory_order_relaxed);
    if (layerNow) {
        pullParameters(layerEngine, layerRaw, true);
        layerEngine.setSustain(engine.isSustainDown());
        layerEngine.setModWheel(modWheelValue.load(std::memory_order_relaxed));
        if (!layerWasOn) layerEngine.allNotesOff();     // nothing left over from before it was off
        layerLevelSmooth.setTargetValue(raw.layerLevel->load());
    }
    layerWasOn = layerNow;

    lmw::dsp::NoteEvent e;                               // on-screen / QWERTY notes, lock-free
    while (guiToAudio.pop(e)) applyNoteEvent(e);
    // Spec S6.24: the on-screen wheels (or 9P), then the bend at the current range (the range may have changed).
    if (const float b = bendRequest.exchange(std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed); !std::isnan(b))
        bendValue.store(b, std::memory_order_relaxed);
    if (const float w = modRequest.exchange(std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed); !std::isnan(w)) {
        engine.setModWheel(w);
        layerEngine.setModWheel(w);
        modWheelValue.store(w, std::memory_order_relaxed);
    }
    applyBend();

    float* left  = buffer.getWritePointer(0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;

    drumTriggerCount = 0;                                // Spec S5.39: hits of this block (pattern, channel 10, PLAYER)
    runSequencer(n);                                     // Spec S5.35: this block's steps
    runPlayer(n);                                        // Spec S5.37: the music box
    int pos = 0;                                         // sample-accurate MIDI and sequencer events, in time order
    const auto renderTo = [&](int at) {
        engine.render(left + pos, right ? right + pos : nullptr, at - pos);
        if (layerNow) renderLayer(left + pos, right ? right + pos : nullptr, at - pos);
        pos = at;
    };
    int si = 0;
    for (const auto meta : midi) {
        const int at = juce::jlimit(pos, n, meta.samplePosition);
        for (; si < seqEventCount && seqEvents[static_cast<std::size_t>(si)].offset <= at; ++si) {
            renderTo(std::max(pos, std::min(n, seqEvents[static_cast<std::size_t>(si)].offset)));
            applySeqEvent(seqEvents[static_cast<std::size_t>(si)]);
        }
        renderTo(at);
        midiOffset = at;                                  // S5.39: a drum hit's sample
        handleMidi(meta.data, meta.numBytes);
    }
    for (; si < seqEventCount; ++si) {
        renderTo(std::max(pos, std::min(n, seqEvents[static_cast<std::size_t>(si)].offset)));
        applySeqEvent(seqEvents[static_cast<std::size_t>(si)]);
    }
    renderTo(n);
    runDrums(left, right, n);                            // Spec S5.39: added to out.out before the effects
    processEffects(left, right, n);                      // Spec S7.4, S7.6
    {                                                    // Spec S5.31: the limiter lamps
        const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        outLimit.block(lmw::dsp::reductionDb<lmw::dsp::SoftLimiter>(engine.takeOutPeak()), now);
        mainLimit.block(lmw::dsp::reductionDb<lmw::dsp::MainLimiter>(mainPeak), now);
        mainPeak = 0.0f;
    }
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear(ch, 0, n);
}

namespace {
const juce::Identifier kPatchProp{"patch"};          // cables as text (Spec S6.6, PatchText.h)
const juce::Identifier kVersionProp{"stateVersion"}; // absent = version 1 (StateMigration.h)
}

void LMWSynthProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto copy = apvts.copyState();
    copy.setProperty(kPatchProp, juce::String(lmw::dsp::patchToText(guiPatch)), nullptr);
    copy.setProperty(kVersionProp, lmw::migration::currentStateVersion, nullptr);
    if (auto xml = copy.createXml()) copyXmlToBinary(*xml, dest);
}

void LMWSynthProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size); xml && xml->hasTagName(apvts.state.getType())) {
        auto tree = juce::ValueTree::fromXml(*xml);
        auto text = tree.getProperty(kPatchProp).toString().toStdString();
        // Spec S5.10, S5.11: translate parameter IDs and cable names from older states.
        const int version = tree.getProperty(kVersionProp, 1);
        if (version < lmw::migration::currentStateVersion) {
            for (auto child : tree)
                if (child.hasProperty("id")) {
                    const auto id = child.getProperty("id").toString().toStdString();
                    const auto newId = lmw::migration::parameterId(version, id);
                    if (newId != id) child.setProperty("id", juce::String(newId), nullptr);
                    if (child.hasProperty("value")) {                // S5.23: choice indices that moved
                        const auto v = static_cast<float>(child.getProperty("value"));
                        const auto nv = lmw::migration::parameterValue(version, newId, v);
                        if (nv != v) child.setProperty("value", nv, nullptr);
                    }
                }
            text = lmw::migration::cables(version, text);
            if (lmw::migration::needsClassicReverb(version) && !tree.getChildWithProperty("id", lmw::param::reverbType).isValid()) {
                juce::ValueTree classic("PARAM");          // S7.15: older states keep Freeverb (index 0)
                classic.setProperty("id", lmw::param::reverbType, nullptr);
                classic.setProperty("value", 0.0f, nullptr);
                tree.appendChild(classic, nullptr);
            }
        }
        tree.removeProperty(kPatchProp, nullptr);
        tree.removeProperty(kVersionProp, nullptr);
        const auto layerText = tree.getProperty(layerProp).toString().toStdString();   // Spec S5.33
        const auto playerPath = tree.getProperty(playerProp).toString();               // Spec S5.37
        const auto drumText = tree.getProperty(drumsProp).toString().toStdString();     // Spec S5.39
        apvts.replaceState(tree);
        // An unreadable cable list is ignored (no cables) rather than failing the whole state.
        // Cable changes go through the message thread (single producer of the cable queue, Spec
        // S10.2); a host restoring state on another thread gets the cables a moment later.
        const auto cables = lmw::dsp::patchFromText(text).value_or(lmw::dsp::Patch{});
        auto layerSound = layerFromText(layerText);
        const auto restorePlayer = [](LMWSynthProcessor& p, const juce::String& path) {   // S5.37: the file again (if there)
            juce::String error;
            if (path.isEmpty() || !p.loadPlayerFile(juce::File(path), error)) p.unloadPlayer();
            if (path.isNotEmpty() && error.isNotEmpty()) p.apvts.state.setProperty(playerProp, path, nullptr);   // remembered
        };
        if (juce::MessageManager::existsAndIsCurrentThread()) {
            setPatch(cables);
            setLayer(std::move(layerSound));
            restorePlayer(*this, playerPath);
            setDrumPattern(lmw::dsp::parseDrumPattern(drumText));
        } else {
            juce::MessageManager::callAsync([weak = juce::WeakReference<LMWSynthProcessor>(this), cables, layerSound, playerPath, restorePlayer, drumText] {
                if (auto* p = weak.get()) {
                    p->setPatch(cables); p->setLayer(layerSound); restorePlayer(*p, playerPath);
                    p->setDrumPattern(lmw::dsp::parseDrumPattern(drumText));
                }
            });
        }
    }
}

juce::AudioProcessorEditor* LMWSynthProcessor::createEditor() { return new LMWSynthEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LMWSynthProcessor(); }

// ---- Spec S7: patch files; S10.10: the same value texts are used over 9P ----

namespace {
// The shortest decimal for which accept(that number as a float) holds, written without an exponent
// ("800", "0.01"; very large or small numbers keep it); empty if none is accepted. Tried: the value
// rounded to 1-9 significant digits, and rounded to 0-9 decimals (so a value snapped to -2e-07 by float
// arithmetic, as JUCE's step snapping does on macOS for a written 0, is still "0").
template <typename Accept>
std::string shortestNumber(float v, Accept accept) {
    char buf[48];
    std::string best;
    auto offer = [&](std::string text) {
        if (text.find_first_not_of("-0.") == std::string::npos) text = "0";   // "-0", "-0.00": 0
        if (best.empty() || text.size() < best.size()) best = text;
    };
    for (int decimals = 0; decimals <= 9; ++decimals) {
        std::snprintf(buf, sizeof buf, "%.*f", decimals, static_cast<double>(v));
        if (accept(static_cast<float>(std::strtod(buf, nullptr)))) { offer(buf); break; }
    }
    for (int digits = 1; digits <= 9; ++digits) {
        std::snprintf(buf, sizeof buf, "%.*e", digits - 1, static_cast<double>(v));
        const double candidate = std::strtod(buf, nullptr);
        if (!accept(static_cast<float>(candidate))) continue;
        const char* e = std::strchr(buf, 'e');
        const int exponent = e != nullptr ? std::atoi(e + 1) : 0;
        if (exponent >= -6 && exponent <= 15)
            std::snprintf(buf, sizeof buf, "%.*f", std::max(0, digits - 1 - exponent), candidate);
        offer(buf);
        break;
    }
    return best;
}
} // namespace

std::string LMWSynthProcessor::valueText(const juce::RangedAudioParameter& r, std::string_view written) {
    if (auto* c = dynamic_cast<const juce::AudioParameterChoice*>(&r)) return c->getCurrentChoiceName().toStdString();
    if (auto* i = dynamic_cast<const juce::AudioParameterInt*>(&r)) return std::to_string(i->get());
    if (auto* f = dynamic_cast<const juce::AudioParameterFloat*>(&r)) {
        // A text that, written back, stores this exact value. The value goes through the 0-1 range as a
        // 32-bit float, so many texts store the same value (1234.5678 and 1234.5673; 800 keeps 800.0001):
        // the text last written while it still stores this value, else the shortest one (Kukel 2026-11-17/18).
        const float stored = f->get();
        const auto& range = f->getNormalisableRange().getRange();
        auto accept = [&](float candidate) {   // in range, and stored as parseValue would
            return candidate >= range.getStart() && candidate <= range.getEnd()
                && f->convertFrom0to1(f->convertTo0to1(candidate)) == stored;
        };
        if (!written.empty()) {
            const std::string w(written);
            char* end = nullptr;
            const double number = std::strtod(w.c_str(), &end);
            if (end == w.c_str() + w.size() && w.find_first_not_of("0123456789+-.eE") == std::string::npos
                && accept(static_cast<float>(number)))
                return w;
        }
        auto text = shortestNumber(stored, accept);
        if (text.empty()) {
            char buf[40];
            std::snprintf(buf, sizeof buf, "%.7g", static_cast<double>(stored));
            text = buf;
        }
        return text;
    }
    return {};
}

namespace {
// JSON for /info. Floats as the shortest text that reads back as the same float, always with a decimal
// point (20.0, 0.01); text with " and \ escaped.
std::string jsonFloat(float v) {
    std::string s = shortestNumber(v, [v](float candidate) { return candidate == v; });
    if (s.find_first_of(".eEin") == std::string::npos) s += ".0";
    return s;
}
std::string jsonText(const juce::String& text) {
    std::string out = "\"";
    for (char c : text.toStdString()) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}
} // namespace

std::string LMWSynthProcessor::parameterInfo() const {
    std::string out = "[\n";
    bool first = true;
    for (auto* param : getParameters()) {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
        if (r == nullptr) continue;
        std::string o = "{\"id\": " + jsonText(r->paramID) + ", \"name\": " + jsonText(r->name);
        const float def = r->convertFrom0to1(r->getDefaultValue());
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(r)) {
            o += ", \"kind\": \"choice\", \"choices\": [";
            for (int i = 0; i < c->choices.size(); ++i) o += (i > 0 ? ", " : "") + jsonText(c->choices[i]);
            o += "], \"default\": " + jsonText(c->choices[juce::roundToInt(def)]);
        } else if (auto* n = dynamic_cast<juce::AudioParameterInt*>(r)) {
            o += ", \"kind\": \"int\", \"min\": " + std::to_string(n->getRange().getStart())
               + ", \"max\": " + std::to_string(n->getRange().getEnd()) + ", \"default\": " + std::to_string(juce::roundToInt(def));
        } else {
            const auto& range = r->getNormalisableRange();
            const auto it = floatInfo.find(r->paramID.toStdString());
            const FloatInfo fi = it != floatInfo.end() ? it->second : FloatInfo{"", def, std::nullopt};
            o += ", \"kind\": \"float\", \"min\": " + jsonFloat(range.start) + ", \"max\": " + jsonFloat(range.end)
               + ", \"default\": " + jsonFloat(fi.def) + ", \"unit\": " + jsonText(fi.unit);
            if (fi.centre) o += ", \"centre\": " + jsonFloat(*fi.centre);
            if (range.interval > 0.0f) o += ", \"step\": " + jsonFloat(range.interval);
            o += ", \"scale\": " + jsonText(std::string(lmw::ui::scale::word(            // Spec S6.17
                     lmw::ui::scale::kindOf(fi.unit, range.start, range.end, fi.centre))));
        }
        out += (first ? " " : ",\n ") + o + "}";
        first = false;
    }
    return out + "\n]\n";
}

std::optional<LMWSynthProcessor::Scale> LMWSynthProcessor::scaleOf(const std::string& id) const {
    const auto it = floatInfo.find(id);
    auto* f = dynamic_cast<juce::AudioParameterFloat*>(apvts.getParameter(id));
    if (it == floatInfo.end() || f == nullptr) return std::nullopt;
    const auto& r = f->range;
    std::optional<double> c;
    if (it->second.centre) c = *it->second.centre;
    return Scale{lmw::ui::scale::kindOf(it->second.unit, r.start, r.end, c), it->second.unit, r.start, r.end, it->second.centre};
}

std::optional<float> LMWSynthProcessor::parseValue(const juce::RangedAudioParameter& r, const juce::String& text) {
    const auto v = text.trim();
    if (auto* c = dynamic_cast<const juce::AudioParameterChoice*>(&r)) {
        std::vector<std::string> names;
        for (const auto& n : c->choices) names.push_back(n.toStdString());
        const int index = lmw::ui::text::matchChoice(names, v.toStdString());
        if (index >= 0) return r.convertTo0to1(static_cast<float>(index));
        return std::nullopt;
    }
    if (v.isEmpty() || !v.containsOnly("0123456789+-.eE")) return std::nullopt;
    const float real = static_cast<float>(v.getDoubleValue());
    return r.convertTo0to1(r.getNormalisableRange().getRange().clipValue(real));
}

std::string LMWSynthProcessor::currentText(const juce::RangedAudioParameter& r) const {
    std::string written;
    {
        const std::lock_guard lock(writtenMutex);
        if (const auto it = writtenTexts.find(r.paramID.toStdString()); it != writtenTexts.end()) written = it->second;
    }
    return valueText(r, written);
}

void LMWSynthProcessor::rememberText(const juce::RangedAudioParameter& r, std::string_view text) {
    if (dynamic_cast<const juce::AudioParameterFloat*>(&r) == nullptr) return;
    const auto trimmedText = juce::String::fromUTF8(text.data(), static_cast<int>(text.size())).trim().toStdString();
    const std::lock_guard lock(writtenMutex);
    writtenTexts[r.paramID.toStdString()] = trimmedText;
}

void LMWSynthProcessor::setNormalised(juce::RangedAudioParameter& r, float normalised) {
    r.beginChangeGesture();
    r.setValueNotifyingHost(normalised);
    r.endChangeGesture();
}

juce::String LMWSynthProcessor::patchText(const juce::String& name) const {
    lmw::patchfile::Patch p;
    p.stateVersion = lmw::migration::currentStateVersion;
    p.name = name.toStdString();
    for (auto* param : getParameters()) {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
        if (r == nullptr) continue;
        lmw::patchfile::Parameter out{r->paramID.toStdString(), currentText(*r), {}};
        if (dynamic_cast<juce::AudioParameterFloat*>(r) != nullptr)
            out.comment = r->getCurrentValueAsText().toStdString();                   // with its unit
        p.parameters.push_back(std::move(out));
    }
    for (int i = 0; i < lmw::dsp::numInputs; ++i) {
        const auto in = static_cast<lmw::dsp::In>(i);
        if (!guiPatch.isPatched(in)) continue;
        p.cables.emplace_back(std::string(lmw::dsp::inputNames[static_cast<std::size_t>(i)]),
                              lmw::dsp::pinsToText(guiPatch, in));                    // Spec S5.14: pins with levels
    }
    // Spec S6.7: moved schematic blocks, one line each; nothing while the drawing is the default.
    if (const auto l = lmw::ui::schematic::Layout::parse(schematicLayout().toStdString()); l && !l->isDefault())
        for (std::size_t i = 0; i < lmw::ui::schematic::blocks().size(); ++i) {
            const auto at = l->position(i);
            p.schematic.emplace_back(lmw::ui::schematic::blockId(lmw::ui::schematic::blocks()[i].name),
                                     std::to_string(static_cast<int>(at.x)) + ", " + std::to_string(static_cast<int>(at.y)));
        }
    p.playerFile = playerFilePath().toStdString();       // Spec S5.37
    if (!(drums == lmw::dsp::DrumPattern{})) p.drums = lmw::dsp::drumPatternText(drums);   // Spec S5.39
    if (layer) {                                         // Spec S5.33
        p.layer.emplace();
        p.layer->name = layer->name;
        for (const auto& [id, value] : layer->values) p.layer->parameters.push_back({id, value, {}});
        p.layer->cables = cablePairs(layer->cables);
    }
    p.notes = notes().toStdString();
    return juce::String::fromUTF8(lmw::patchfile::write(p).c_str());
}

bool LMWSynthProcessor::loadPatchText(const juce::String& text, juce::String& error, bool soundOnly) {
    const auto p = lmw::patchfile::parse(text.toStdString());
    if (!p) {
        error = "Not an LMW-Synth patch file (or made by a newer version).";
        return false;
    }
    // Names from older versions are translated like a saved state (StateMigration.h).
    const int version = p->stateVersion > 0 ? p->stateVersion : lmw::migration::currentStateVersion;
    std::string cableText;
    for (const auto& [in, from] : p->cables) {
        if (!cableText.empty()) cableText += ';';
        cableText += in + "=" + from;
    }
    std::map<std::string, std::string> values;
    for (const auto& prm : p->parameters) values[lmw::migration::parameterId(version, prm.id)] = prm.value;
    if (lmw::migration::needsClassicReverb(version) && values.count(lmw::param::reverbType) == 0)
        values[lmw::param::reverbType] = "Classic";              // S7.15: older patch files keep Freeverb
    if (!applySound(juce::String::fromUTF8(p->name.c_str()), values, lmw::migration::cables(version, cableText), error))
        return false;
    // Spec S6.7: the schematic as saved; without a [schematic] section (or an unreadable one) the default. An own
    // instrument preset (soundOnly) restores it only when its file has one (user 2026-11-24), else it stays.
    if (!soundOnly || !p->schematic.empty()) {
        std::string layout;
        for (const auto& [id, at] : p->schematic) layout += id + ":" + at + ";";
        const auto l = lmw::ui::schematic::Layout::parse(layout);
        setSchematicLayout(l && !l->isDefault() ? juce::String(l->serialize()) : juce::String());
    }
    if (!soundOnly) {
        setNotes(juce::String::fromUTF8(p->notes.c_str()));
        // Spec S5.33: the patch's layer (none: Off); an instrument preset (soundOnly) sets the main sound only.
        std::optional<LayerSound> s;
        if (p->layer) {
            s.emplace();
            s->name = p->layer->name;
            for (const auto& prm : p->layer->parameters)
                if (const auto id = lmw::migration::parameterId(version, prm.id); !layerShared(id)) s->values[id] = prm.value;
            s->cables = lmw::migration::cables(version, joinCables(p->layer->cables));
        }
        setLayer(std::move(s));
        // Spec S5.37: the patch's MIDI file (none: unloaded); a missing file is named in the error (the rest loads).
        setDrumPattern(lmw::dsp::parseDrumPattern(p->drums));   // Spec S5.39 (none: an empty pattern)
        juce::String playerError;
        if (p->playerFile.empty()) unloadPlayer();
        else if (!loadPlayerFile(juce::File(juce::String::fromUTF8(p->playerFile.c_str())), playerError)) {
            unloadPlayer();
            error = "The MIDI file of this patch is missing: " + juce::String::fromUTF8(p->playerFile.c_str());
        }
    }
    return true;
}

bool LMWSynthProcessor::applySound(const juce::String& name, const std::map<std::string, std::string>& values,
                                   const std::string& cablesText, juce::String& error) {
    const auto cables = lmw::dsp::patchFromText(cablesText);
    if (!cables) {
        error = "The cables name an unknown socket or one input twice.";
        return false;
    }
    for (auto* param : getParameters()) {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
        if (r == nullptr) continue;
        float normalised = r->getDefaultValue();                 // missing or unreadable: default
        if (const auto it = values.find(r->paramID.toStdString()); it != values.end()) {
            normalised = parseValue(*r, juce::String::fromUTF8(it->second.c_str())).value_or(normalised);
            rememberText(*r, it->second);       // read back as written (S7.1)
        }
        setNormalised(*r, normalised);
    }
    setPatch(*cables);
    setPatchName(name);
    clearPresetRecords();                    // Spec S7.5: the panels show what the sound matches
    recordSound();                           // Spec S7.7: "*" once it changes
    ++loadedPatches;
    return true;
}

// Every parameter's value (normalised, exact) and the cables: equal exactly when the sound is the same.
std::string LMWSynthProcessor::soundSignature() const {
    std::string s;
    char buf[24];
    for (auto* param : getParameters()) {
        if (dynamic_cast<const juce::RangedAudioParameter*>(param) == nullptr) continue;
        std::snprintf(buf, sizeof buf, "%.9g;", static_cast<double>(param->getValue()));
        s += buf;
    }
    return s + "|" + lmw::dsp::patchToText(guiPatch) + "|" + layerToText(layer);   // S5.33: the layer too
}

// Spec S6.14: the sound as keys and texts for the undo history.
lmw::ui::History::State LMWSynthProcessor::soundState() const {
    lmw::ui::History::State s;
    char buf[24];
    for (auto* param : getParameters()) {
        auto* r = dynamic_cast<const juce::RangedAudioParameter*>(param);
        if (r == nullptr) continue;
        std::snprintf(buf, sizeof buf, "%.9g", static_cast<double>(r->getValue()));
        s["p:" + r->paramID.toStdString()] = buf;
    }
    for (int i = 0; i < lmw::dsp::numInputs; ++i) {
        const auto in = static_cast<lmw::dsp::In>(i);
        if (guiPatch.isPatched(in)) s["c:" + std::string(lmw::dsp::inputNames[static_cast<std::size_t>(i)])] = lmw::dsp::pinsToText(guiPatch, in);
    }
    s["schematic"] = schematicLayout().toStdString();
    s["name"] = patchName().toStdString();
    s["notes"] = notes().toStdString();
    s["layer"] = layerToText(layer);                      // Spec S5.33
    s["player"] = song ? playerFilePath().toStdString() : std::string();   // Spec S5.37
    s["drums"] = lmw::dsp::drumPatternText(drums);        // Spec S5.39
    for (int i = 0; i < apvts.state.getNumProperties(); ++i) {
        const auto id = apvts.state.getPropertyName(i).toString();
        if (id.startsWith("preset_") || id.startsWith("presetValues_") || id == soundProp.toString())
            s["s:" + id.toStdString()] = apvts.state.getProperty(id).toString().toStdString();
    }
    return s;
}

namespace {
// Puts back the texts of `changes` (keys from soundState()).
void applyState(LMWSynthProcessor& p, const lmw::ui::History::State& changes) {
    for (const auto& [key, text] : changes) {
        if (key.rfind("p:", 0) == 0) {
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p.state().getParameter(juce::String(key.substr(2)))))
                LMWSynthProcessor::setNormalised(*r, static_cast<float>(std::strtod(text.c_str(), nullptr)));
        } else if (key.rfind("c:", 0) == 0) {
            const auto in = lmw::dsp::inputByName(key.substr(2));
            if (!in) continue;
            p.requestPatch(*in, lmw::dsp::Patch::none);
            if (const auto pins = text.empty() ? std::optional<std::vector<lmw::dsp::Patch::Pin>>() : lmw::dsp::pinsFromText(text))
                for (const auto& pin : *pins) p.requestPatch(*in, pin.source, pin.level);
        } else if (key == "schematic") {
            p.setSchematicLayout(juce::String::fromUTF8(text.c_str()));
        } else if (key == "name") {
            p.setPatchName(juce::String::fromUTF8(text.c_str()));
        } else if (key == "notes") {
            p.setNotes(juce::String::fromUTF8(text.c_str()));
        } else if (key == "layer") {                             // Spec S5.33
            p.setLayer(LMWSynthProcessor::layerFromText(text));
        } else if (key == "drums") {                             // Spec S5.39
            p.setDrumPattern(lmw::dsp::parseDrumPattern(text));
        } else if (key == "player") {                            // Spec S5.37
            juce::String error;
            if (text.empty() || !p.loadPlayerFile(juce::File(juce::String::fromUTF8(text.c_str())), error)) p.unloadPlayer();
        } else if (key.rfind("s:", 0) == 0) {
            const juce::Identifier id(juce::String(key.substr(2)));
            if (text.empty()) p.state().state.removeProperty(id, nullptr);
            else p.state().state.setProperty(id, juce::String::fromUTF8(text.c_str()), nullptr);
        }
    }
}
} // namespace

bool LMWSynthProcessor::undo() {
    const auto step = history.undo();
    if (!step) return false;
    const juce::ScopedValueSetter<bool> applying(applyingHistory, true);
    applyState(*this, step->before);
    return true;
}

bool LMWSynthProcessor::redo() {
    const auto step = history.redo();
    if (!step) return false;
    const juce::ScopedValueSetter<bool> applying(applyingHistory, true);
    applyState(*this, step->after);
    return true;
}

void LMWSynthProcessor::parameterGestureChanged(int index, bool starting) {
    if (applyingHistory) return;
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr || !mm->isThisTheMessageThread()) return;     // the message thread only (S6.14)
    if (!starting) { endStep(); return; }
    const auto& params = getParameters();
    beginStep(index >= 0 && index < params.size() ? params[index]->getName(100).toStdString() : std::string("change"));
}

// ---- Spec S5.33 (Phase 60): LAYER ----

bool LMWSynthProcessor::layerShared(std::string_view id) {
    for (const std::string_view prefix : {"reverb.", "comb.", "delay.", "ensemble.", "effects.", "layer.", "scope."})
        if (id.substr(0, prefix.size()) == prefix) return true;
    if (id.substr(0, 4) == "seq." || id.substr(0, 5) == "seq2." || id.substr(0, 7) == "player." || id.substr(0, 6) == "drums.")
        return true;                                              // S5.35-S5.39
    return id == lmw::param::glide || id == lmw::param::glideMode || id == lmw::param::bendRange;
}


std::string LMWSynthProcessor::layerToText(const std::optional<LayerSound>& s) {
    if (!s) return {};
    lmw::patchfile::Patch p;
    p.stateVersion = lmw::migration::currentStateVersion;
    p.layer.emplace();
    p.layer->name = s->name;
    for (const auto& [id, value] : s->values) p.layer->parameters.push_back({id, value, {}});
    p.layer->cables = cablePairs(s->cables);
    return lmw::patchfile::write(p);
}

std::optional<LMWSynthProcessor::LayerSound> LMWSynthProcessor::layerFromText(std::string_view text) {
    const auto p = lmw::patchfile::parse(text);
    if (!p || !p->layer) return std::nullopt;
    const int version = p->stateVersion > 0 ? p->stateVersion : lmw::migration::currentStateVersion;
    LayerSound s;
    s.name = p->layer->name;
    for (const auto& prm : p->layer->parameters)
        if (const auto id = lmw::migration::parameterId(version, prm.id); !layerShared(id)) s.values[id] = prm.value;
    s.cables = lmw::migration::cables(version, joinCables(p->layer->cables));
    return s;
}

void LMWSynthProcessor::setLayer(std::optional<LayerSound> s) {
    if (s && !lmw::dsp::patchFromText(s->cables)) s->cables.clear();   // unreadable cables: none
    layer = std::move(s);
    ++layerSerial;
    if (layer) apvts.state.setProperty(layerProp, juce::String::fromUTF8(layerToText(layer).c_str()), nullptr);
    else apvts.state.removeProperty(layerProp, nullptr);
    pushLayerToAudio();
    noteChange();
}

void LMWSynthProcessor::pushLayerToAudio() {
    if (!layer) { layerOn.store(false, std::memory_order_relaxed); return; }
    const auto& params = getParameters();
    for (const auto& [id, i] : paramIndex) {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(params[i]);
        if (r == nullptr) continue;
        float normalised = r->getDefaultValue();
        if (const auto it = layer->values.find(id); it != layer->values.end())
            normalised = parseValue(*r, juce::String::fromUTF8(it->second.c_str())).value_or(normalised);
        layerValues[static_cast<std::size_t>(i)].store(r->convertFrom0to1(normalised), std::memory_order_relaxed);
    }
    const auto cables = lmw::dsp::patchFromText(layer->cables).value_or(lmw::dsp::Patch{});
    for (int i = 0; i < lmw::dsp::numInputs; ++i) {               // as setPatch, on the layer's own queue
        const auto in = static_cast<lmw::dsp::In>(i);
        if (cables.samePins(layerGuiPatch, in)) continue;
        layerGuiPatch.disconnect(in);
        layerPatchToAudio.push({in, lmw::dsp::Patch::none, 1.0f});
        for (int k = 0; k < cables.pinCount(in); ++k) {
            const auto& pin = cables.pin(in, k);
            layerGuiPatch.connect(in, static_cast<lmw::dsp::Out>(pin.source), pin.level);
            layerPatchToAudio.push({in, pin.source, pin.level});
        }
    }
    layerOn.store(true, std::memory_order_relaxed);
}

LMWSynthProcessor::LayerSound LMWSynthProcessor::mainAsLayer() const {
    LayerSound s;
    s.name = patchName().isNotEmpty() ? patchName().toStdString() : std::string("Main sound");
    for (auto* param : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(param); r != nullptr && !layerShared(r->paramID.toStdString()))
            s.values[r->paramID.toStdString()] = currentText(*r);
    s.cables = lmw::dsp::patchToText(guiPatch);
    return s;
}

bool LMWSynthProcessor::setLayerPreset(const juce::String& name, juce::String& error) {
    if (name.trim().equalsIgnoreCase("Default")) { setLayer(LayerSound{"Default", {}, {}}); return true; }
    for (const auto& ins : lmw::instruments::builtIn())
        if (juce::String::fromUTF8(ins.name.c_str()).equalsIgnoreCase(name.trim())) {
            LayerSound s{ins.name, {}, ins.cables};
            for (const auto& [id, value] : ins.values) if (!layerShared(id)) s.values[id] = value;   // later entries win
            setLayer(std::move(s));
            return true;
        }
    const auto folder = LMWSynthEditor::instrumentFolder();
    for (const auto& f : folder.findChildFiles(juce::File::findFiles, false, "*.lmwpatch"))
        if (f.getFileNameWithoutExtension().equalsIgnoreCase(name.trim())) {
            if (!setLayerFile(f.loadFileAsString(), error)) { error = f.getFileName() + ": " + error; return false; }
            layer->name = f.getFileNameWithoutExtension().toStdString();
            setLayer(layer);
            return true;
        }
    error = "no instrument preset named " + name.trim();
    return false;
}

bool LMWSynthProcessor::setLayerFile(const juce::String& text, juce::String& error) {
    const auto p = lmw::patchfile::parse(text.toStdString());
    if (!p) { error = "Not an LMW-Synth patch file (or made by a newer version)."; return false; }
    const int version = p->stateVersion > 0 ? p->stateVersion : lmw::migration::currentStateVersion;
    LayerSound s;
    s.name = p->name.empty() ? std::string("Patch") : p->name;
    for (const auto& prm : p->parameters)
        if (const auto id = lmw::migration::parameterId(version, prm.id); !layerShared(id)) s.values[id] = prm.value;
    s.cables = lmw::migration::cables(version, joinCables(p->cables));
    if (!lmw::dsp::patchFromText(s.cables)) { error = "The cables name an unknown socket or one input twice."; return false; }
    setLayer(std::move(s));
    return true;
}

bool LMWSynthProcessor::swapLayer(juce::String& error) {
    if (!layer) { error = "no layer sound to swap with"; return false; }
    const auto oldMain = mainAsLayer();
    const auto l = *layer;
    auto values = l.values;
    for (auto* param : getParameters())                            // the shared ones stay as they are
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(param); r != nullptr && layerShared(r->paramID.toStdString()))
            values[r->paramID.toStdString()] = currentText(*r);
    if (!applySound(juce::String::fromUTF8(l.name.c_str()), values, l.cables, error)) return false;
    setLayer(oldMain);
    return true;
}

// Spec S7.14.
juce::String LMWSynthProcessor::effectOrderName(int index) {
    juce::String s;
    for (const int e : lmw::dsp::effectOrder(index)) {
        if (s.isNotEmpty()) s << ", ";
        const auto n = lmw::dsp::effectNames[static_cast<std::size_t>(e)];
        s << juce::String(n.data(), n.size());
    }
    return s;
}

// One step: the parameter, and on the Schematic the four effect blocks take each other's places (left to right in
// the new order).
void LMWSynthProcessor::setEffectOrder(int index) {
    index = std::clamp(index, 0, lmw::dsp::numEffectOrders - 1);
    auto* p = apvts.getParameter(lmw::param::effectsOrder);
    if (p == nullptr || index == effectOrder()) return;
    const ScopedStep step(*this, "Effects order");
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(index)));
    p->endChangeGesture();
    namespace sc = lmw::ui::schematic;
    const auto text = schematicLayout().toStdString();
    auto layout = text.empty() ? std::optional<sc::Layout>(sc::Layout()) : sc::Layout::parse(text);
    if (!layout) return;
    std::vector<std::size_t> blocks;
    for (const int e : lmw::dsp::effectOrder(index)) {
        const auto n = lmw::dsp::effectNames[static_cast<std::size_t>(e)];
        blocks.push_back(sc::Layout::indexOf(juce::String(n.data(), n.size()).toUpperCase().toStdString()));
    }
    layout->arrange(blocks);
    setSchematicLayout(layout->isDefault() ? juce::String() : juce::String(layout->serialize()));
}

// Spec S6.26: each input's gain is the fader that scales it in the engine (Engine.h Voice::process); 0 = no effect.
lmw::dsp::UseParams LMWSynthProcessor::useParams() const {
    using lmw::dsp::In;
    using lmw::dsp::Out;
    lmw::dsp::UseParams u;
    const auto v = [](const std::atomic<float>* a) { return a->load(std::memory_order_relaxed); };
    const auto set = [&](In i, float g) { u.gain[static_cast<std::size_t>(i)] = g; };
    for (int n = 0; n < lmw::dsp::numVcos; ++n) {
        const auto k = static_cast<std::size_t>(n);
        set(lmw::dsp::vcoFmIn(n), v(raw.fm[k]) + modWheel() * lmw::dsp::modWheelFmSemitones);   // S3.5: the wheel adds depth
        set(lmw::dsp::vcoPmIn(n), v(raw.pm[k]));
        set(static_cast<In>(static_cast<int>(In::MixIn1) + n), v(raw.mixVco[k]));
        set(static_cast<In>(static_cast<int>(In::Mix2In1) + n), v(raw.mix2Level[k]));
    }
    set(In::MixIn4, v(raw.mixNoise));
    set(In::Vcf1Cutoff, v(raw.vcfEnv[0]));
    set(In::Vcf2Cutoff, v(raw.vcfEnv[1]));
    set(In::FormantVowel, v(raw.formantMix));
    set(In::FormantRes, v(raw.formantMix));                  // Spec S5.29: as the vowel input, nothing at Mix 0
    set(In::VcaMod, v(raw.tremolo));
    set(In::VcaVel, v(raw.vcaVelocity));
    // Spec S5.32 (Phase 55b: out = in x CV x Level): a mini VCA's In counts while its Level is above 0; its CV while
    // In has a cable and Level is above 0 (nothing at In or Level 0: nothing to scale).
    {
        const auto& pt = currentPatch();
        for (int n = 0; n < lmw::dsp::numMvcas; ++n) {
            const auto k = static_cast<std::size_t>(n);
            const bool level = v(raw.mvcaLevel[k]) > 0.0f;
            set(lmw::dsp::mvcaIn(n), level ? 1.0f : 0.0f);
            set(lmw::dsp::mvcaCv(n), level && pt.isPatched(lmw::dsp::mvcaIn(n)) ? 1.0f : 0.0f);
        }
    }
    const auto pass = [&](Out o, const std::atomic<float>* mix) { u.passing[static_cast<std::size_t>(o)] = v(mix) <= 0.0f; };
    pass(Out::Formant, raw.formantMix);
    pass(Out::CombOut, raw.combMix);
    pass(Out::EnsembleOut, raw.ensembleMix);
    pass(Out::DelayOut, raw.delayMix);
    pass(Out::ReverbOut, raw.revMix);
    // S6.27 choice C: a VCF above the self-oscillation threshold sounds on its own (Ladder.h: feedback k = 4.4 x Res,
    // threshold 4). Its own output cabled into its input at level L takes about L off (u = x - k tanh(y4), x ~ L y4):
    // measured 2026-11-27, Res 100 % rings with a loop up to ~40 %, not at 50 %. A cable on Res may take it there.
    const auto& patch = currentPatch();
    const auto self = [&](int n, In in, In res, Out out) {
        return 4.4f * v(raw.resonance[static_cast<std::size_t>(n)]) - patch.level(in, out) > 4.0f || patch.isPatched(res);
    };
    u.selfSounding[static_cast<std::size_t>(Out::Vcf1)] = self(0, In::Vcf1In, In::Vcf1Res, Out::Vcf1);
    u.selfSounding[static_cast<std::size_t>(Out::Vcf2)] = self(1, In::Vcf2In, In::Vcf2Res, Out::Vcf2);
    return u;
}
