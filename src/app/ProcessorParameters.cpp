// SPDX-License-Identifier: AGPL-3.0-or-later
// LMWSynthProcessor: the parameter layout (Spec S2.5: split from PluginProcessor.cpp, code unchanged).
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
#include "ui/Fm6Drawing.h"
#include "ProcessorShared.h"

APVTS::ParameterLayout LMWSynthProcessor::createLayout(std::map<std::string, FloatInfo>& info)
{
    namespace P = lmw::param;
    namespace tx = lmw::ui::text;
    using Attr = juce::AudioParameterFloatAttributes;
    using Range = juce::NormalisableRange<float>;

    struct Skewed
    {  // a range and, when skewed, its centre (for /info)
        Range range;
        std::optional<float> centre;

        Skewed(Range r, std::optional<float> c = std::nullopt) : range(r), centre(c) {}
    };

    auto skewed = [](float lo, float hi, float centre)
    {
        Range r(lo, hi);
        r.setSkewForCentre(centre);
        return Skewed(r, centre);
    };
    auto time = [&](float maxSec)
    {
        return skewed(0.0f, maxSec, maxSec / 10.0f);
    };
    // Spec S5.31: OUT Volume 0 .. 4 (+12 dB) with 1 (0 dB) at 75 % of the travel: skew s = ln 0.75 / ln 0.25,
    // centre (the value at half travel) = 4 x 0.5^(1/s) = 0.1417 (about -17 dB).
    constexpr float outGainCentre = 0.14169f;
    auto logRange = skewed;

    struct Text
    {  // value text with units (Spec S6.1); no separate host label
        Attr attr;
        const char* unit;  // as /info reports it
    };

    auto attr = [](auto toText, auto fromText, const char* unit)
    {
        return Text{Attr()
                        .withStringFromValueFunction(
                            [toText](float v, int)
                            {
                                return juce::String(toText(v));
                            })
                        .withValueFromStringFunction(
                            [fromText](const juce::String& s)
                            {
                                return fromText(s.toStdString());
                            }),
                    unit};
    };
    const auto seconds = attr(tx::time, tx::parseTime, "s");
    const auto percent = attr(tx::percent, tx::parsePercent, "%");
    const auto decibels = attr(tx::decibels, tx::parseDecibels, "dB");
    const auto hertz = attr(tx::hertz, tx::parseHertz, "Hz");
    const auto octaves = attr(tx::octaves, tx::parseNumber, "oct");
    const auto semis = attr(tx::semitones, tx::parseNumber, "st");
    const auto vowels = attr(tx::vowel, tx::parseVowel, "vowel");  // Spec S5.16: 0 = A .. 4 = U
    const auto index = attr(tx::index, tx::parseNumber, "rad");    // Spec S5.20: PM index
    auto f = [&info](const char* id, const char* name, Skewed r, float def, const Text& t)
    {
        info[id] = FloatInfo{t.unit, def, r.centre};
        return std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id, 1}, name, r.range, def, t.attr);
    };
    auto envelope = [&](APVTS::ParameterLayout& l, const char* a, const char* d, const char* s, const char* r,
                        const char* name, float defA, float defD, float defS, float defR)
    {
        const juce::String n(name);
        l.add(f(a, (n + " Attack").toRawUTF8(), time(5.0f), defA, seconds),
              f(d, (n + " Decay").toRawUTF8(), time(5.0f), defD, seconds),
              f(s, (n + " Sustain").toRawUTF8(), Range(0.0f, 1.0f), defS, percent),
              f(r, (n + " Release").toRawUTF8(), time(10.0f), defR, seconds));
    };

    APVTS::ParameterLayout l;  // Spec S5a.1 — defaults reproduce the Phase-2 sound
    l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::voices, 1}, "Voices", 1,
                                                    lmw::dsp::Engine::maxVoices, 8));
    for (std::size_t n = 0; n < 3; ++n)
    {  // Spec S5.10: VCO 1-3
        const juce::String name = "VCO " + juce::String(static_cast<int>(n) + 1);
        Range tune(-7.0f, 7.0f, 0.01f);
        l.add(std::make_unique<juce::AudioParameterChoice>(
                  juce::ParameterID{P::vcoWave[n], 1}, name + " Wave",
                  juce::StringArray{"Sine", "Saw", "Square", "Triangle", "Pulse", "Sines", "Op FM"},
                  1),  // Pulse: S5.18, Sines: S5.34, Op FM: S5.48
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::vcoOctave[n], 1}, name + " Octave",
                                                           juce::StringArray{"-2", "-1", "0", "+1", "+2"}, 2),
              f(P::vcoTune[n], (name + " Tune").toRawUTF8(), tune, 0.0f, semis),
              // Skewed for more travel where small changes matter (user 2026-11-21): half way = 1 st, PM index 2.
              f(P::vcoFm[n], (name + " FM").toRawUTF8(), skewed(0.0f, 12.0f, 1.0f), 0.0f, semis),
              f(P::vcoPm[n], (name + " PM").toRawUTF8(), skewed(0.0f, 10.0f, 2.0f), 0.0f, index),  // Spec S5.20
              f(P::vcoShape[n], (name + " Shape").toRawUTF8(), Range(0.0f, 1.0f), 0.0f, percent),  // Spec S5.28
              f(P::mixVco[n], ("Mixer " + name).toRawUTF8(), Range(0.0f, 1.0f), n == 0 ? 1.0f : 0.0f, percent));
    }
    l.add(f(P::mixNoise, "Mixer Noise", Range(0.0f, 1.0f), 0.0f, percent));
    // Spec S5.15: NOISE module.
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::noiseColour, 1}, "Noise Colour",
                                                       juce::StringArray{"White", "Pink", "Brown"}, 0),
          f(P::noiseRate, "Noise Random Rate", logRange(0.05f, 50.0f, 4.0f), 4.0f, hertz),
          f(P::noiseSmooth, "Noise Random Smooth", Range(0.0f, 1.0f), 0.0f, percent));
    for (std::size_t n = 0; n < 2; ++n)
    {  // Spec S5.9, S5.11: VCF 1-2 (defaults: VCF 2 open)
        const juce::String name = "VCF " + juce::String(static_cast<int>(n) + 1);
        l.add(f(P::vcfCutoff[n], (name + " Cutoff").toRawUTF8(), logRange(20.0f, 18000.0f, 600.0f), 18000.0f, hertz),
              f(P::vcfRes[n], (name + " Resonance").toRawUTF8(), Range(0.0f, 1.0f), 0.0f, percent),
              f(P::vcfEnv[n], (name + " Env").toRawUTF8(), Range(-5.0f, 5.0f), 0.0f, octaves),
              f(P::vcfKey[n], (name + " Key").toRawUTF8(), Range(0.0f, 1.0f), 0.0f, percent),  // Spec S5.13
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::vcfSlope[n], 1}, name + " Slope",
                                                           juce::StringArray{"36 dB", "24 dB", "12 dB", "6 dB"},
                                                           1),  // S5.23: 36 first, default 24
              std::make_unique<juce::AudioParameterChoice>(
                  juce::ParameterID{P::vcfType[n], 1}, name + " Type",
                  juce::StringArray{"Lowpass", "Highpass", "Bandpass", "Notch"}, 0));
    }
    // Spec S5.17: VCF routing, on the VCF 2 panel.
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::vcfRouting, 1}, "VCF Routing",
                                                       juce::StringArray{"Serial", "Parallel"}, 0));
    // Spec S7.14: the effects order (default: the order before S7.14).
    {
        juce::StringArray orders;
        for (int i = 0; i < lmw::dsp::numEffectOrders; ++i)
        {
            orders.add(LMWSynthProcessor::effectOrderName(i));
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::effectsOrder, 1}, "Effects Order",
                                                           orders, 0));
    }
    // Spec S5.16: FORMANT. Mix 0 = off (bypassed exactly).
    l.add(f(P::formantVowel, "Formant Vowel", Range(0.0f, 4.0f), 0.0f, vowels),
          std::make_unique<juce::AudioParameterChoice>(
              juce::ParameterID{P::formantVoice, 1}, "Formant Voice",
              juce::StringArray{"Bass", "Baritone", "Tenor", "Alto", "Soprano", "Child"}, 2),
          f(P::formantRes, "Formant Resonance", Range(0.0f, 1.0f), 0.5f, percent),
          f(P::formantMix, "Formant Mix", Range(0.0f, 1.0f), 0.0f, percent));
    l.add(f(P::vcaInitial, "VCA Initial", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::vcaTremolo, "VCA Tremolo", Range(0.0f, 1.0f), 0.0f, percent),     // Spec S5.12
          f(P::vcaVelocity, "VCA Velocity", Range(0.0f, 1.0f), 1.0f, percent));  // Spec S5.22
    envelope(l, P::env1Attack, P::env1Decay, P::env1Sustain, P::env1Release, "Env1", 0.01f, 0.2f, 0.7f, 0.3f);
    envelope(l, P::env2Attack, P::env2Decay, P::env2Sustain, P::env2Release, "Env2", 0.01f, 0.3f, 0.0f, 0.3f);
    // Spec S5.12: LFO 1 (vibrato) and LFO 2 (tremolo).
    l.add(f(P::lfoRate, "LFO 1 Rate", logRange(0.05f, 20.0f, 2.0f), 5.0f, hertz),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::lfoWave, 1}, "LFO 1 Wave",
                                                       juce::StringArray{"Sine", "Triangle", "Saw", "Square"}, 0),
          f(P::lfo2Rate, "LFO 2 Rate", logRange(0.05f, 20.0f, 2.0f), 4.0f, hertz),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::lfo2Wave, 1}, "LFO 2 Wave",
                                                       juce::StringArray{"Sine", "Triangle", "Saw", "Square"}, 0),
          f(P::lfoDelay, "LFO 1 Delay", time(5.0f), 0.0f, seconds),  // Spec S5.24
          f(P::lfo2Delay, "LFO 2 Delay", time(5.0f), 0.0f, seconds),
          f(P::lfoShape, "LFO 1 Shape", Range(0.0f, 1.0f), 0.0f, percent),  // Spec S5.28
          f(P::lfo2Shape, "LFO 2 Shape", Range(0.0f, 1.0f), 0.0f, percent),
          // Spec S5.30: Bipolar -1..+1 (as before), Positive 0..+1, Negative -1..0 (the panel shows +-, +, -)
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::lfoPolarity, 1}, "LFO 1 Polarity",
                                                       juce::StringArray{"Bipolar", "Positive", "Negative"}, 0),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::lfo2Polarity, 1}, "LFO 2 Polarity",
                                                       juce::StringArray{"Bipolar", "Positive", "Negative"}, 0),
          // Spec S5.31: up to +12 dB (x 4); skewed so 0 dB is at about three quarters of the travel (centre -17 dB)
          f(P::gain, "Volume", skewed(0.0f, 4.0f, outGainCentre), 0.8f, decibels),
          f(P::outPan, "Pan", Range(-1.0f, 1.0f), 0.0f, percent),  // Spec S5.25
          f(P::outSpread, "Spread", Range(0.0f, 1.0f), 0.0f, percent),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::spreadMode, 1}, "Spread mode",
                                                       juce::StringArray{"Keys", "Voices"}, 0),
          f(P::glide, "Glide", time(2.0f), 0.0f, seconds),  // Spec S6.24, S5.27
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::glideMode, 1}, "Glide mode",
                                                       juce::StringArray{"Always", "Legato"}, 0),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::bendRange, 1}, "Bend range",
                                                       juce::StringArray{"1", "2", "7", "12"}, 1));
    for (std::size_t k = 0; k < 3; ++k)
    {  // Spec S5.26: MIX 2
        const juce::String n = "MIX 2 Level " + juce::String(static_cast<int>(k) + 1),
                           pn = "MIX 2 Pan " + juce::String(static_cast<int>(k) + 1);
        l.add(f(P::mix2Level[k], n.toRawUTF8(), Range(0.0f, 1.0f), k == 0 ? 1.0f : 0.0f, percent),
              f(P::mix2Pan[k], pn.toRawUTF8(), Range(-1.0f, 1.0f), 0.0f, percent));
    }
    // Spec S7.4: reverb on the Effects tab. Mix 0 = off (bypassed exactly).
    l.add(f(P::reverbMix, "Reverb Mix", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::reverbSize, "Reverb Size", Range(0.0f, 1.0f), 0.5f, percent),
          f(P::reverbDamping, "Reverb Damping", Range(0.0f, 1.0f), 0.5f, percent),
          f(P::reverbWidth, "Reverb Width", Range(0.0f, 1.0f), 1.0f, percent),
          f(P::reverbPredelay, "Reverb Pre-delay", Range(0.0f, 0.2f), 0.0f, seconds));  // Spec S7.15
    // Spec S7.15: the reverb engine; new sounds Hall, older patches and states Classic (StateMigration v6).
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::reverbType, 1}, "Reverb Type",
                                                       juce::StringArray{"Classic", "Hall"}, 1));
    // Spec S7.6: COMB on the Effects tab. Mix 0 = off (bypassed exactly).
    l.add(f(P::combFreq, "Comb Frequency", logRange(20.0f, 5000.0f, 440.0f), 440.0f, hertz),
          f(P::combKey, "Comb Key", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::combFeedback, "Comb Feedback", Range(-0.95f, 0.95f), 0.5f, percent),
          f(P::combDamping, "Comb Damping", Range(0.0f, 1.0f), 0.2f, percent),
          f(P::combMix, "Comb Mix", Range(0.0f, 1.0f), 0.0f, percent));
    // Spec S7.8: DELAY on the Effects tab. Mix 0 = off (bypassed exactly).
    l.add(f(P::delayTime, "Delay Time", time(2.0f), 0.35f, seconds),
          f(P::delayFeedback, "Delay Feedback", Range(0.0f, 0.95f), 0.35f, percent),
          f(P::delayDamping, "Delay Damping", Range(0.0f, 1.0f), 0.3f, percent),
          f(P::delaySpread, "Delay Spread", Range(0.0f, 1.0f), 0.5f, percent),
          f(P::delayMix, "Delay Mix", Range(0.0f, 1.0f), 0.0f, percent));
    // Spec S7.11: ENSEMBLE between COMB and DELAY. Mix 0 = off (bypassed exactly). Rate: the slow LFO (fast = 10 x).
    l.add(f(P::ensembleDepth, "Ensemble Depth", Range(0.0f, 1.0f), 0.6f, percent),
          f(P::ensembleRate, "Ensemble Rate", logRange(0.15f, 2.4f, 0.6f), 0.6f, hertz),
          f(P::ensembleShimmer, "Ensemble Shimmer", Range(0.0f, 1.0f), 0.4f, percent),
          f(P::ensembleMix, "Ensemble Mix", Range(0.0f, 1.0f), 0.0f, percent));
    for (std::size_t k = 0; k < 3; ++k)  // Spec S5.32: the mini VCAs (added last)
    {
        l.add(f(P::mvcaLevel[k], ("MVCA " + juce::String(static_cast<int>(k) + 1) + " Level").toRawUTF8(),
                Range(0.0f, 1.0f), 1.0f, percent));  // Phase 55b: default 100 %
    }
    {  // Spec S6.32: the scope's Time (added last)
        juce::StringArray times;
        for (const float t : lmw::dsp::scopeTimes)
        {
            times.add(t < 1.0f ? juce::String(juce::roundToInt(t * 1000.0f)) + " ms"
                               : juce::String(juce::roundToInt(t)) + " s");
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::scopeTime, 1}, "Scope Time", times,
                                                           lmw::dsp::scopeTimeDefault));
    }
    {  // Spec S5.33: LAYER (added last)
        const auto cents = attr(
            [](float v)
            {
                return tx::printf1("%.0f ct", std::round(v));
            },
            tx::parseNumber, "ct");
        l.add(f(P::layerLevel, "Layer Level", Range(0.0f, 1.0f), 0.7f, percent));
        l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::layerTranspose, 1}, "Layer Transpose", -24,
                                                        24, 0));
        l.add(f(P::layerDetune, "Layer Detune", Range(-50.0f, 50.0f, 1.0f), 0.0f, cents));
        juce::StringArray modes, keys;
        for (const auto* m : lmw::dsp::layerModeNames)
        {
            modes.add(m);
        }
        for (int k = lmw::dsp::layerSplitLowest; k <= lmw::dsp::layerSplitHighest; ++k)
        {
            keys.add(lmw::dsp::noteName(k));
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::layerMode, 1}, "Layer Mode", modes, 0));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::layerSplit, 1}, "Layer Split Key", keys,
                                                           lmw::dsp::layerSplitDefault - lmw::dsp::layerSplitLowest));
    }
    {  // Spec S5.34: SINES (added last)
        for (std::size_t k = 0; k < 9; ++k)
        {
            l.add(f(P::sinesLevel[k], ("Sines " + juce::String(lmw::dsp::organFootages[k]) + " Level").toRawUTF8(),
                    Range(0.0f, 1.0f), k == 2 ? 1.0f : 0.0f, percent));
        }
        juce::StringArray sets;
        for (const auto* s : lmw::dsp::sinesSetNames)
        {
            sets.add(s);
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::sinesSet, 1}, "Sines Set", sets, 0));
        l.add(f(P::sinesChain, "Sines Chain", Range(0.0f, 1.0f), 0.0f, percent));
    }
    {  // Spec S5.35: SEQ (added last)
        juce::StringArray notes, gates, accents{"Off", "On"}, rates, modes;
        for (int k = lmw::dsp::seqNoteLowest; k <= lmw::dsp::seqNoteHighest; ++k)
        {
            notes.add(lmw::dsp::noteName(k));
        }
        for (const auto* g : lmw::dsp::seqGateNames)
        {
            gates.add(g);
        }
        for (const auto* r : lmw::dsp::seqRateNames)
        {
            rates.add(r);
        }
        for (const auto* m : lmw::dsp::seqModeNames)
        {
            modes.add(m);
        }
        for (std::size_t k = 0; k < 16; ++k)
        {
            const juce::String step = "Seq Step " + juce::String(static_cast<int>(k) + 1);
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqNote[k], 1}, step + " Note",
                                                               notes, 48 - lmw::dsp::seqNoteLowest),
                  std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqGate[k], 1}, step + " Gate",
                                                               gates, 0),
                  std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqAccent[k], 1}, step + " Accent",
                                                               accents, 0));
        }
        const auto bpm = attr(
            [](float v)
            {
                return tx::printf1("%.0f BPM", std::round(v));
            },
            tx::parseNumber, "BPM");
        l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::seqLength, 1}, "Seq Length", 1, 16, 16));
        l.add(f(P::seqTempo, "Seq Tempo", Range(40.0f, 240.0f, 1.0f), 120.0f, bpm));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqRate, 1}, "Seq Rate", rates, 1));
        l.add(f(P::seqSwing, "Seq Swing", Range(0.0f, 0.75f), 0.0f, percent));
        l.add(f(P::seqGateLen, "Seq Gate Length", Range(0.1f, 1.0f), 0.5f, percent));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqMode, 1}, "Seq Mode", modes, 0));
        l.add(f(P::seqHumanize, "Seq Humanize", Range(0.0f, 1.0f), 0.0f, percent));  // user 2026-11-29
        // Spec S5.36: SEQ 2, the targets and Chain (added last).
        for (std::size_t k = 0; k < 16; ++k)
        {
            const juce::String step = "Seq 2 Step " + juce::String(static_cast<int>(k) + 1);
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Note[k], 1}, step + " Note",
                                                               notes, 60 - lmw::dsp::seqNoteLowest),
                  std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Gate[k], 1}, step + " Gate",
                                                               gates, 0),
                  std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Accent[k], 1}, step + " Accent",
                                                               accents, 0));
        }
        const juce::StringArray targets{"Main", "Layer", "Both"};
        l.add(
            std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::seq2Length, 1}, "Seq 2 Length", 1, 16, 16));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Rate, 1}, "Seq 2 Rate", rates, 1));
        l.add(f(P::seq2Swing, "Seq 2 Swing", Range(0.0f, 0.75f), 0.0f, percent));
        l.add(f(P::seq2GateLen, "Seq 2 Gate Length", Range(0.1f, 1.0f), 0.5f, percent));
        l.add(f(P::seq2Humanize, "Seq 2 Humanize", Range(0.0f, 1.0f), 0.0f, percent));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2On, 1}, "Seq 2 On", accents, 0));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Chain, 1}, "Seq 2 Chain",
                                                           juce::StringArray{"Off", "Chain"}, 0));
        l.add(
            std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seqTarget, 1}, "Seq Target", targets, 2));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::seq2Target, 1}, "Seq 2 Target", targets,
                                                           2));
        // Spec S5.37: PLAYER (added last).
        l.add(f(P::playerTempo, "Player Tempo", Range(0.25f, 2.0f, 0.01f), 1.0f, percent));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::playerLoop, 1}, "Player Loop", accents,
                                                           0));
        l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::playerTranspose, 1}, "Player Transpose",
                                                        -24, 24, 0));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::playerTarget, 1}, "Player Target",
                                                           targets, 2));
    }
    {  // Spec S5.38: RESONATOR (added last)
        juce::StringArray models, strikes;
        for (const auto* m : lmw::dsp::resModelNames)
        {
            models.add(m);
        }
        for (const auto* s : lmw::dsp::resStrikeNames)
        {
            strikes.add(s);
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::resModel, 1}, "Resonator Model", models,
                                                           0));
        l.add(f(P::resTune, "Resonator Tune", logRange(20.0f, 2000.0f, 200.0f), 200.0f, hertz));
        l.add(f(P::resKey, "Resonator Key", Range(0.0f, 1.0f), 0.0f, percent));
        l.add(f(P::resDecay, "Resonator Decay", skewed(0.05f, 8.0f, 0.8f), 0.6f, seconds));
        l.add(f(P::resDamping, "Resonator Damping", Range(0.0f, 1.0f), 0.3f, percent));
        l.add(f(P::resSpread, "Resonator Spread", Range(0.0f, 1.0f), 0.5f, percent));
        l.add(f(P::resPosition, "Resonator Position", Range(0.0f, 1.0f), 0.3f, percent));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::resStrike, 1}, "Resonator Strike",
                                                           strikes, 1));
        l.add(f(P::resHardness, "Resonator Hardness", Range(0.0f, 1.0f), 0.5f, percent));
        l.add(f(P::resLevel, "Resonator Level", Range(0.0f, 1.0f), 1.0f, percent));
    }
    {  // Spec S5.39: DRUMS (added last)
        juce::StringArray sounds, rates;
        for (const auto* s : lmw::dsp::drumSoundNames)
        {
            sounds.add(s);
        }
        for (const auto* r : lmw::dsp::seqRateNames)
        {
            rates.add(r);
        }
        const auto semis2 = attr(tx::semitones, tx::parseNumber, "st");
        for (std::size_t k = 0; k < 8; ++k)
        {
            const juce::String t = "Drums Track " + juce::String(static_cast<int>(k) + 1);
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::drumSound[k], 1}, t + " Sound",
                                                               sounds, static_cast<int>(lmw::dsp::defaultKit[k])));
            l.add(f(P::drumTune[k], (t + " Tune").toRawUTF8(), Range(-12.0f, 12.0f, 0.01f), 0.0f, semis2));
            l.add(f(P::drumDecay[k], (t + " Decay").toRawUTF8(), skewed(0.25f, 4.0f, 1.0f), 1.0f, percent));
            l.add(f(P::drumLevel[k], (t + " Level").toRawUTF8(), Range(0.0f, 1.0f), 0.8f, percent));
            l.add(f(P::drumPan[k], (t + " Pan").toRawUTF8(), Range(-1.0f, 1.0f), 0.0f, percent));
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::drumMute[k], 1}, t + " Mute",
                                                               juce::StringArray{"Off", "On"}, 0));
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::drumsOn, 1}, "Drums On",
                                                           juce::StringArray{"Off", "On"}, 0));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::drumsRate, 1}, "Drums Rate", rates, 1));
        l.add(f(P::drumsSwing, "Drums Swing", Range(0.0f, 0.75f), 0.0f, percent));
        l.add(f(P::drumsLevel, "Drums Level", Range(0.0f, 1.0f), 0.7f, percent));
    }
    // Spec S5.40: MIX 2 In 4 (added last: saved states keep their parameters).
    l.add(f(P::mix2Level[3], "MIX 2 Level 4", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::mix2Pan[3], "MIX 2 Pan 4", Range(-1.0f, 1.0f), 0.0f, percent));
    // Spec S5.41: DRUMS Key start (added last).
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::drumsKeyStart, 1}, "Drums Key start",
                                                       juce::StringArray{"Off", "On"}, 0));
    // Spec S5.42: VCO 2 and VCO 3's own SINES registrations, each with Link "Same as VCO 1" [On] (added last).
    for (std::size_t v = 1; v < 3; ++v)
    {
        const juce::String name = "Sines " + juce::String(static_cast<int>(v) + 1) + " ";
        for (std::size_t k = 0; k < 9; ++k)
        {
            l.add(f(P::sinesLevelOf[v][k], (name + lmw::dsp::organFootages[k] + " Level").toRawUTF8(),
                    Range(0.0f, 1.0f), k == 2 ? 1.0f : 0.0f, percent));
        }
        juce::StringArray sets;
        for (const auto* s : lmw::dsp::sinesSetNames)
        {
            sets.add(s);
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::sinesSetOf[v], 1}, name + "Set", sets,
                                                           0));
        l.add(f(P::sinesChainOf[v], (name + "Chain").toRawUTF8(), Range(0.0f, 1.0f), 0.0f, percent));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::sinesLink[v], 1},
                                                           name + "Same as VCO 1", juce::StringArray{"Off", "On"}, 1));
    }
    // Spec S5.43: per ENV Delay, Vary and the curves (added last; 0 = as before).
    const auto envShape = [&](std::size_t k)
    {
        const juce::String n = "Env" + juce::String(static_cast<int>(k) + 1);
        l.add(f(P::envDelay[k], (n + " Delay").toRawUTF8(), time(5.0f), 0.0f, seconds),
              f(P::envVary[k], (n + " Vary").toRawUTF8(), Range(0.0f, 1.0f), 0.0f, percent),
              f(P::envAttackCurve[k], (n + " Attack curve").toRawUTF8(), Range(-1.0f, 1.0f), 0.0f, percent),
              f(P::envDecayCurve[k], (n + " Decay curve").toRawUTF8(), Range(-1.0f, 1.0f), 0.0f, percent),
              f(P::envReleaseCurve[k], (n + " Release curve").toRawUTF8(), Range(-1.0f, 1.0f), 0.0f, percent));
    };
    envShape(0);
    envShape(1);
    {  // Spec S5.44: ADDITIVE (added last)
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::additiveOn, 1}, "Additive On",
                                                           juce::StringArray{"Off", "On"}, 0));
        l.add(f(P::additiveLevel, "Additive Level", Range(0.0f, 1.0f), 1.0f, percent));
        juce::StringArray sets;
        for (const auto* s : lmw::dsp::sinesSetNames)
        {
            sets.add(s);
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::additiveSet, 1}, "Additive Set", sets,
                                                           static_cast<int>(lmw::dsp::SinesSet::Harmonic)));
        l.add(f(P::additiveLfoRate, "Additive LFO rate", logRange(0.05f, 20.0f, 3.0f), 5.0f, hertz));
        const std::array<const char*, 3> curve{"Additive Attack curve", "Additive Decay curve",
                                               "Additive Release curve"};
        for (std::size_t c = 0; c < 3; ++c)
        {
            l.add(f(P::additiveCurve[c], curve[c], Range(-1.0f, 1.0f), 0.0f, percent));
        }
        for (int row = 0; row < lmw::dsp::addRows; ++row)
        {
            const auto& rr = lmw::dsp::addRowRange[static_cast<std::size_t>(row)];
            for (int k = 0; k < lmw::dsp::numSines; ++k)
            {
                const auto name = juce::String("Additive ") + lmw::dsp::addRowNames[static_cast<std::size_t>(row)] +
                                  " " + juce::String(k + 1);
                const char* id = P::additiveTable[static_cast<std::size_t>(row)][static_cast<std::size_t>(k)];
                const float def = lmw::dsp::addInitValue(row, k);
                l.add(rr.time ? f(id, name.toRawUTF8(), time(rr.hi), def, seconds)
                              : f(id, name.toRawUTF8(), Range(rr.lo, rr.hi), def, percent));
            }
        }
    }
    // Spec S5.44 H (Phase 78): the ADDITIVE macros (added last; 0 = as before).
    l.add(f(P::additiveSpread, "Additive Spread", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::additiveChiff, "Additive Chiff", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::additiveKeyTilt, "Additive Key tilt", Range(-1.0f, 1.0f), 0.0f, percent),
          f(P::additiveVelocity, "Additive Velocity", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::additiveVary, "Additive Vary", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::additiveVibDepth, "Additive Vibrato depth", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::additiveVibDelay, "Additive Vibrato delay", time(5.0f), 0.0f, seconds),
          f(P::additiveVibRate, "Additive Vibrato rate", logRange(0.5f, 12.0f, 5.5f), 5.5f, hertz));
    // Spec S5.44 I (Phase 79): Breath (band noise at the pitch x Tone, its own envelope) and Fill (added last; 0 = as
    // before).
    const auto timesPitch = attr(tx::index, tx::parseNumber, "x");
    const auto quality = attr(tx::index, tx::parseNumber, "Q");
    l.add(f(P::additiveBreath, "Additive Breath", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::additiveBreathTone, "Additive Breath tone", logRange(1.0f, 8.0f, 2.0f), 2.0f, timesPitch),
          f(P::additiveBreathWidth, "Additive Breath width", logRange(0.5f, 20.0f, 3.0f), 3.0f, quality));
    envelope(l, P::additiveBreathAttack, P::additiveBreathDecay, P::additiveBreathSustain, P::additiveBreathRelease,
             "Additive Breath", 0.02f, 0.3f, 0.3f, 0.2f);
    l.add(f(P::additiveFill, "Additive Fill", Range(0.0f, 1.0f), 0.0f, percent));
    // Spec S5.44 O (Phase 83): Custom ratios — On: the sines at ratio 1..9 instead of the Set's (added last; Off = as
    // before).
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::additiveCustom, 1},
                                                       "Additive Custom ratios", juce::StringArray{"Off", "On"}, 0));
    for (std::size_t k = 0; k < 9; ++k)
    {
        l.add(f(P::additiveRatio[k], ("Additive Ratio " + juce::String(static_cast<int>(k) + 1)).toRawUTF8(),
                logRange(lmw::dsp::AdditiveParams::ratioLo, lmw::dsp::AdditiveParams::ratioHi, 2.0f),
                static_cast<float>(k + 1), timesPitch));
    }
    // Spec S5.45 (Phase 87): PLAYER records (added last; nothing runs until Rec).
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::playerRecord, 1}, "Player Record",
                                                       juce::StringArray{"Normal", "All"}, 0),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::playerOverdub, 1}, "Player Overdub",
                                                       juce::StringArray{"Off", "On"}, 0),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::playerClick, 1}, "Player Click",
                                                       juce::StringArray{"Off", "On"}, 0),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::playerCountIn, 1}, "Player Count-in",
                                                       juce::StringArray{"Off", "1 bar"}, 0),
          f(P::playerBpm, "Player BPM", Range(40.0f, 240.0f, 1.0f), 120.0f,
            attr(
                [](float v)
                {
                    return tx::printf1("%.0f BPM", std::round(v));
                },
                tx::parseNumber, "BPM")));
    // Spec S5.47 (Phase 90): modular mode (added last; Off = as before). Not automatable: switching it on or off
    // also changes the cables (LMWSynthProcessor::setModular), which a host cannot do.
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::patchModular, 1}, "Modular mode",
                                                       juce::StringArray{"Off", "On"}, 0,
                                                       juce::AudioParameterChoiceAttributes().withAutomatable(false)));
    // Spec S5.48 (Phase 98): the wave Op FM's OPERATOR per VCO (added last; unused unless a VCO plays Op FM).
    for (std::size_t n = 0; n < 3; ++n)
    {
        const juce::String name = "VCO " + juce::String(static_cast<int>(n) + 1);
        juce::StringArray ratios;
        for (const float r : lmw::dsp::opFmRatios)
        {
            ratios.add(juce::String(r, r == std::floor(r) ? 0 : 1));
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::vcoRatio[n], 1}, name + " Op Ratio",
                                                           ratios, 1),
              f(P::vcoFine[n], (name + " Op Fine").toRawUTF8(), Range(-0.5f, 0.5f), 0.0f,
                attr(
                    [](float v)
                    {
                        return tx::printf1("%+.2f", v);
                    },
                    tx::parseNumber, "")),
              f(P::vcoIndex[n], (name + " Op Index").toRawUTF8(), skewed(0.0f, lmw::dsp::opFmMaxIndex, 2.0f), 2.0f,
                index),
              f(P::vcoFeedback[n], (name + " Op Feedback").toRawUTF8(), Range(0.0f, 1.0f), 0.0f, percent));
    }
    // Spec S5.49 (Phase 101): STEPS (added last; nothing runs until its Run, or SEQ's with On).
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::stepsOn, 1}, "Steps On",
                                                       juce::StringArray{"Off", "On"}, 0),
          std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::stepsMode, 1}, "Steps Mode",
                                                       juce::StringArray{"Free", "Key"}, 0),
          f(P::stepsSwing, "Steps Swing", Range(0.0f, 0.75f), 0.0f, percent),
          f(P::stepsGateScale, "Steps Gate Scale", Range(0.1f, 1.0f), 1.0f, percent));
    for (std::size_t t = 0; t < 4; ++t)
    {
        const juce::String name = "Steps " + juce::String(static_cast<int>(t) + 1);
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::stepsTarget[t], 1}, name + " Target",
                                                           juce::StringArray{"Main", "Layer", "Both"}, 2),
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::stepsMute[t], 1}, name + " Mute",
                                                           juce::StringArray{"Off", "On"}, 0),
              std::make_unique<juce::AudioParameterInt>(juce::ParameterID{P::stepsTranspose[t], 1}, name + " Transpose",
                                                        -24, 24, 0));
    }
    // Spec S5.50 (Phase 109): FM 6 (added last; Off: nothing is computed). Init: operator 1 alone, a sine.
    {
        juce::StringArray algorithms, ratios;
        for (int a = 1; a <= lmw::dsp::fm6Algorithms; ++a)
        {
            algorithms.add(juce::String(a));
        }
        algorithms.add("Custom");  // S5.52
        for (const float r : lmw::dsp::opFmRatios)
        {
            ratios.add(juce::String(r, r == std::floor(r) ? 0 : 1));
        }
        const juce::StringArray offOn{"Off", "On"};
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::fm6On, 1}, "FM 6 On", offOn, 0),
              f(P::fm6Level, "FM 6 Level", Range(0.0f, 1.0f), 1.0f, percent),
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::fm6Algorithm, 1}, "FM 6 Algorithm",
                                                           algorithms, 0),
              f(P::fm6Feedback, "FM 6 Feedback", Range(0.0f, 1.0f), 0.0f, percent),
              f(P::fm6Curve[0], "FM 6 Attack curve", Range(-1.0f, 1.0f), 0.0f, percent),
              f(P::fm6Curve[1], "FM 6 Decay curve", Range(-1.0f, 1.0f), 0.0f, percent),
              f(P::fm6Curve[2], "FM 6 Release curve", Range(-1.0f, 1.0f), 0.0f, percent));
        const lmw::dsp::Fm6Params init;
        for (std::size_t k = 0; k < 6; ++k)
        {
            const auto& o = init.op[k];
            const juce::String name = "FM 6 Op " + juce::String(static_cast<int>(k) + 1) + " ";
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::fm6Ratio[k], 1}, name + "Ratio",
                                                               ratios, 1),
                  f(P::fm6Fine[k], (name + "Fine").toRawUTF8(), Range(-0.5f, 0.5f, 0.001f), 0.0f,
                    attr(
                        [](float v)
                        {
                            return tx::printf1("%+.3f", v);
                        },
                        tx::parseNumber, "")),
                  std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::fm6Fixed[k], 1}, name + "Fixed",
                                                               offOn, 0),
                  f(P::fm6Freq[k], (name + "Frequency").toRawUTF8(), logRange(1.0f, 8000.0f, 200.0f), o.freq, hertz),
                  f(P::fm6OpLevel[k], (name + "Level").toRawUTF8(), Range(0.0f, 1.0f), o.level, percent),
                  f(P::fm6Delay[k], (name + "Delay").toRawUTF8(), time(5.0f), o.delay, seconds),
                  f(P::fm6Attack[k], (name + "Attack").toRawUTF8(), time(5.0f), o.attack, seconds),
                  f(P::fm6Decay[k], (name + "Decay").toRawUTF8(), time(10.0f), o.decay, seconds),
                  f(P::fm6Sustain[k], (name + "Sustain").toRawUTF8(), Range(0.0f, 1.0f), o.sustain, percent),
                  f(P::fm6Release[k], (name + "Release").toRawUTF8(), time(10.0f), o.release, seconds),
                  f(P::fm6Velocity[k], (name + "Velocity").toRawUTF8(), Range(0.0f, 1.0f), o.velocity, percent),
                  f(P::fm6KeyScale[k], (name + "Key scale").toRawUTF8(), Range(-1.0f, 1.0f), o.keyScale, percent));
        }
    }
    // Spec S5.53: ENV 3, ENV 4 (starting as ENV 2; added last)
    for (std::size_t k = 2; k < 4; ++k)
    {
        const std::string n = "Env" + std::to_string(k + 1);
        envelope(l, P::envAttack[k], P::envDecay[k], P::envSustain[k], P::envRelease[k], n.c_str(), 0.01f, 0.3f, 0.0f,
                 0.3f);
        envShape(k);
    }
    {  // Spec S5.52: the FM 6 algorithm Custom, starting as algorithm 1 (added last)
        const auto& start = lmw::dsp::fm6Plans[0];
        for (int k = 0; k < lmw::dsp::fm6Ops; ++k)
        {
            juce::StringArray names;
            for (int route = 0; route < lmw::dsp::fm6Routes(k); ++route)
            {
                names.add(juce::String(lmw::ui::fm6::routeName(route)));
            }
            l.add(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID{P::fm6Route[static_cast<std::size_t>(k)], 1}, "FM 6 Route " + juce::String(k + 1),
                names, lmw::dsp::fm6Route(start, k)));
        }
        const juce::StringArray to{"1", "2", "3", "4", "5", "6"};
        auto from = to;
        from.insert(0, "none");
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::fm6FeedbackFrom, 1},
                                                           "FM 6 Feedback from", from, start.fbFrom),
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::fm6FeedbackTo, 1}, "FM 6 Feedback to",
                                                           to, start.fbTo - 1));
    }
    // Spec S5.54: VCA 2 (added last). Velocity 0 %: the main VCA after it already follows it.
    l.add(f(P::vca2Initial, "VCA 2 Initial", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::vca2Tremolo, "VCA 2 Tremolo", Range(0.0f, 1.0f), 0.0f, percent),
          f(P::vca2Velocity, "VCA 2 Velocity", Range(0.0f, 1.0f), 0.0f, percent));
    {  // Spec S5.55: the scale on / off, its Root, the concert pitch (added last)
        juce::StringArray roots;
        for (const auto* n : lmw::dsp::rootNames)
        {
            roots.add(n);
        }
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::scaleOn, 1}, "Scale",
                                                           juce::StringArray{"Off", "On"}, 0),
              std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{P::scaleRoot, 1}, "Scale Root", roots, 0),
              f(P::a4, "A4", Range(400.0f, 480.0f), 440.0f, hertz));
    }
    return l;
}
