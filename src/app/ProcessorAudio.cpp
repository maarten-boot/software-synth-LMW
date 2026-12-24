// SPDX-License-Identifier: AGPL-3.0-or-later
// LMWSynthProcessor: audio: effects, sequencers, PLAYER, DRUMS, MIDI, processBlock (Spec S2.5: split from
// PluginProcessor.cpp, code unchanged).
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
#include "ProcessorShared.h"

void LMWSynthProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate);
    layerEngine.prepare(sampleRate);                                                   // Spec S5.33
    layerBufL.assign(static_cast<std::size_t>(std::max(samplesPerBlock, 512)), 0.0f);  // allocates: here
    layerBufR.assign(layerBufL.size(), 0.0f);
    layerLevelSmooth.reset(sampleRate, 0.02);
    layerLevelSmooth.setCurrentAndTargetValue(raw.layerLevel->load());
    layerRouter.clear();
    sequencer.prepare(sampleRate);   // Spec S5.35
    sequencer2.prepare(sampleRate);  // Spec S5.36
    for (int t = 0; t < lmw::dsp::stepsTracks; ++t)
    {  // Spec S5.49
        stepsPlayers[static_cast<std::size_t>(t)].setTrack(t);
        stepsShown[static_cast<std::size_t>(t)].store(-1, std::memory_order_relaxed);
    }
    player.prepare(sampleRate);     // Spec S5.37
    takeClock.prepare(sampleRate);  // Spec S5.45
    click.prepare(sampleRate);
    drumClock.prepare(sampleRate);  // Spec S5.39
    for (auto& v : drumVoices)
    {
        v.prepare(sampleRate);
    }
    drumBufL.assign(layerBufL.size(), 0.0f);
    drumBufR.assign(layerBufL.size(), 0.0f);
    loadMeter.prepare(sampleRate);  // Spec S6.28
    pullParameters(engine, raw, false);
    reverb.setParameters(reverbParameters());  // before setSampleRate, which makes them current (no glide)
    reverb.setSampleRate(sampleRate);          // allocates: here, not on the audio thread
    reverb.reset();
    hall.setParameters(raw.revSize->load(), raw.revDamping->load(), raw.revWidth->load());
    hall.prepare(sampleRate);  // allocates: Spec S7.15
    hallShown = raw.revType->load() >= 0.5f;
    predelayBuf.assign(static_cast<std::size_t>(std::ceil(0.2 * sampleRate)) + 4, Stereo{});
    predelayPos = 0;
    predelayNow = predelayTarget = static_cast<double>(raw.revPredelay->load()) * sampleRate;
    reverbMix.reset(sampleRate, 0.02);
    reverbMix.setCurrentAndTargetValue(raw.revMix->load());
    reverbRunning = false;
    combL.prepare(sampleRate);
    combR.prepare(sampleRate);  // allocates: Spec S7.6
    combMix.reset(sampleRate, 0.02);
    combMix.setCurrentAndTargetValue(raw.combMix->load());
    combRunning = false;
    delayFx.prepare(sampleRate);  // allocates: Spec S7.8
    delayMix.reset(sampleRate, 0.02);
    delayMix.setCurrentAndTargetValue(raw.delayMix->load());
    delayRunning = false;
    ensembleFx.prepare(sampleRate);  // allocates: Spec S7.11
    ensembleMix.reset(sampleRate, 0.02);
    ensembleMix.setCurrentAndTargetValue(raw.ensembleMix->load());
    ensembleRunning = false;
    prevComb = {};
    prevEnsemble = {};
    prevDelay = {};
    prevReverb = {};
}

juce::Reverb::Parameters LMWSynthProcessor::reverbParameters() const noexcept
{
    juce::Reverb::Parameters rp;
    rp.roomSize = raw.revSize->load();
    rp.damping = raw.revDamping->load();
    rp.width = raw.revWidth->load();
    rp.wetLevel = 1.0f / 3.0f;  // JUCE scales wet by 3: about unity loudness
    rp.dryLevel = 0.0f;         // wet only; dry is mixed in applyReverb
    return rp;
}

// Spec S7.4: out = dry x (1 - mix) + wet x mix, mix smoothed over 20 ms. The reverb runs while Mix is
// above 0 or still fading; once Mix has reached 0 it stops and its tail is cleared (it would be silent).
LMWSynthProcessor::Stereo LMWSynthProcessor::reverbSample(Stereo in, bool stereo) noexcept
{
    if (!reverbRunning && !reverbMix.isSmoothing() && reverbMix.getCurrentValue() <= 0.0f)
    {
        return in;
    }
    reverbRunning = true;
    Stereo wet = predelay(in);  // Spec S7.15: 0 = exactly the input
    if (hallShown)
    {  // S7.15: Hall (the engine has its own level and damping)
        hall.process(wet.l, stereo ? wet.r : wet.l, wet.l, wet.r);
        if (!stereo)
        {
            wet.r = wet.l;
        }
    }
    else
    {
        if (stereo)
        {
            reverb.processStereo(&wet.l, &wet.r, 1);
        }
        else
        {
            reverb.processMono(&wet.l, 1);
            wet.r = wet.l;
        }
        // Spec S7.4 (2026-11-26): the same loudness at every Size, and Damping darkens the tail audibly.
        const float k = reverbLpCoeff;
        reverbLp.l = wet.l * reverbSizeGain * (1.0f - k) + reverbLp.l * k;
        reverbLp.r = wet.r * reverbSizeGain * (1.0f - k) + reverbLp.r * k;
        wet = reverbLp;
    }
    const float m = reverbMix.getNextValue();
    const Stereo out{in.l * (1.0f - m) + wet.l * m, in.r * (1.0f - m) + wet.r * m};
    if (!reverbMix.isSmoothing() && reverbMix.getCurrentValue() <= 0.0f)
    {
        reverb.reset();  // RT-safe: clears the delay lines
        hall.reset();
        std::fill(predelayBuf.begin(), predelayBuf.end(), Stereo{});
        reverbLp = {};
        reverbRunning = false;
    }
    return out;
}

// Spec S7.15: Pre-delay on the reverb input; a change glides (about 50 ms), 0 is exactly the input.
LMWSynthProcessor::Stereo LMWSynthProcessor::predelay(Stereo in) noexcept
{
    const auto n = predelayBuf.size();
    if (n == 0)
    {
        return in;
    }
    predelayBuf[predelayPos] = in;
    predelayNow += (predelayTarget - predelayNow) * 0.0005;
    if (std::fabs(predelayTarget - predelayNow) < 0.01)
    {
        predelayNow = predelayTarget;
    }
    Stereo out = in;
    if (predelayNow > 0.0)
    {
        double rp = static_cast<double>(predelayPos) - std::min(predelayNow, static_cast<double>(n - 2));
        if (rp < 0)
        {
            rp += static_cast<double>(n);
        }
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
LMWSynthProcessor::Stereo LMWSynthProcessor::combSample(Stereo in) noexcept
{
    if (!combRunning && !combMix.isSmoothing() && combMix.getCurrentValue() <= 0.0f)
    {
        return in;
    }
    combRunning = true;
    const float m = combMix.getNextValue();
    const Stereo wet{combL.process(in.l), combR.process(in.r)};
    const Stereo out{in.l * (1.0f - m) + wet.l * m, in.r * (1.0f - m) + wet.r * m};
    if (!combMix.isSmoothing() && combMix.getCurrentValue() <= 0.0f)
    {
        combL.reset();
        combR.reset();
        combRunning = false;
    }
    return out;
}

// Spec S7.11: ENSEMBLE, the same Mix rule (0: not run, the input passes exactly).
LMWSynthProcessor::Stereo LMWSynthProcessor::ensembleSample(Stereo in) noexcept
{
    if (!ensembleRunning && !ensembleMix.isSmoothing() && ensembleMix.getCurrentValue() <= 0.0f)
    {
        return in;
    }
    ensembleRunning = true;
    const float m = ensembleMix.getNextValue();
    Stereo wet;
    ensembleFx.process(in.l, in.r, wet.l, wet.r);
    const Stereo out{in.l * (1.0f - m) + wet.l * m, in.r * (1.0f - m) + wet.r * m};
    if (!ensembleMix.isSmoothing() && ensembleMix.getCurrentValue() <= 0.0f)
    {
        ensembleFx.reset();
        ensembleRunning = false;
    }
    return out;
}

// Spec S7.8: DELAY, the same Mix rule.
LMWSynthProcessor::Stereo LMWSynthProcessor::delaySample(Stereo in) noexcept
{
    if (!delayRunning && !delayMix.isSmoothing() && delayMix.getCurrentValue() <= 0.0f)
    {
        return in;
    }
    delayRunning = true;
    const float m = delayMix.getNextValue();
    Stereo wet;
    delayFx.process(in.l, in.r, wet.l, wet.r);
    const Stereo out{in.l * (1.0f - m) + wet.l * m, in.r * (1.0f - m) + wet.r * m};
    if (!delayMix.isSmoothing() && delayMix.getCurrentValue() <= 0.0f)
    {
        delayFx.reset();
        delayRunning = false;
    }
    return out;
}

// Spec S7.4, S7.6, S7.8, S7.11: the effects rack. Effect inputs read out.out (the synth after OUT), comb.out,
// ensemble.out, delay.out and reverb.out: their normalled sources (out.out -> COMB -> ENSEMBLE -> DELAY -> REVERB
// -> main.in; since S7.14 in the order of effects.order) or their cables. Per sample in the effects order, then main;
// a source later in that order is its previous sample's value.
void LMWSynthProcessor::processEffects(float* left, float* right, int n) noexcept
{
    using lmw::dsp::In;
    using lmw::dsp::Out;
    reverbMix.setTargetValue(raw.revMix->load());
    combMix.setTargetValue(raw.combMix->load());
    delayMix.setTargetValue(raw.delayMix->load());
    ensembleMix.setTargetValue(raw.ensembleMix->load());
    ensembleFx.setParameters(raw.ensembleDepth->load(), raw.ensembleRate->load(), raw.ensembleShimmer->load());
    delayFx.setParameters(raw.delayTime->load(), raw.delayFeedback->load(), raw.delayDamping->load(),
                          raw.delaySpread->load());
    predelayTarget = static_cast<double>(raw.revPredelay->load()) * getSampleRate();  // Spec S7.15
    if (const bool h = raw.revType->load() >= 0.5f; h != hallShown)
    {  // S7.15: a switch starts the other engine clean
        hallShown = h;
        if (h)
        {
            hall.reset();
        }
        else
        {
            reverb.reset();
        }
        reverbLp = {};
    }
    if (hallShown)
    {
        hall.setParameters(raw.revSize->load(), raw.revDamping->load(), raw.revWidth->load());
    }
    if (reverbRunning || reverbMix.isSmoothing() || reverbMix.getTargetValue() > 0.0f)
    {
        reverb.setParameters(reverbParameters());
        // Spec S7.4 (2026-11-26). Size: Freeverb's combs feed back g = 0.7 + 0.28 x Size, so a held note builds up
        // up to 1 / (1 - g^2) in energy (in practice about half that in dB, measured: +3 dB at 95 %): above Size 50 %
        // the wet level is scaled down by the fourth root of that ratio (never up), so a
        // cathedral is as loud as a hall instead of overloading. Damping: a one-pole lowpass on the wet signal,
        // 20 kHz at 0 down to 1.2 kHz at 100 % (cutoff = 20 kHz x 0.06^(Damping^2)), on top of Freeverb's own.
        const double g = 0.7 + 0.28 * static_cast<double>(raw.revSize->load()), gRef = 0.84;
        reverbSizeGain = static_cast<float>(
            std::min(1.0, std::pow((1.0 - g * g) / (1.0 - gRef * gRef), 0.25)));  // measured: half the theory in dB
        const double d = static_cast<double>(raw.revDamping->load());
        const double fc = 20000.0 * std::pow(0.06, d * d);
        reverbLpCoeff = static_cast<float>(
            std::exp(-2.0 * juce::MathConstants<double>::pi * std::min(fc, 0.45 * getSampleRate()) / getSampleRate()));
    }
    {  // COMB frequency with key tracking (newest note), feedback, damping
        const double hz = static_cast<double>(raw.combFreq->load()) *
                          std::exp2(static_cast<double>(raw.combKey->load() * engine.newestKeyOctaves()));
        for (auto* c : {&combL, &combR})
        {
            c->setParameters(hz, raw.combFeedback->load(), raw.combDamping->load());
        }
    }
    const auto& patch = engine.getPatch();

    struct Source
    {
        Out out;
        float level;
    };

    struct Sources
    {
        std::array<Source, lmw::dsp::Patch::maxPins> s{};
        int n = 0;
        bool plain = false;
    };

    const auto sourcesOf = [&patch](In in)
    {
        Sources r;
        const int k = patch.pinCount(in);
        if (k == 0)
        {  // normalled: one source at full level
            r.s[0] = {patch.normals(in).s[0].source, 1.0f};
            r.n = 1;
            r.plain = true;  // S7.14: the effects order
        }
        else
        {
            for (int i = 0; i < k; ++i)
            {
                r.s[static_cast<std::size_t>(i)] = {static_cast<Out>(patch.pin(in, i).source), patch.pin(in, i).level};
            }
            r.n = k;
        }
        return r;
    };
    const Sources comb = sourcesOf(In::CombIn), ens = sourcesOf(In::EnsembleIn), dly = sourcesOf(In::DelayIn),
                  rev = sourcesOf(In::ReverbIn), mainIn = sourcesOf(In::MainIn);
    const bool stereo = right != nullptr;
    const auto order = lmw::dsp::effectOrder(patch.effectOrderIndex());
    for (int i = 0; i < n; ++i)
    {
        const Stereo synth{left[i], stereo ? right[i] : left[i]};
        Stereo combOut = prevComb, ensOut = prevEnsemble, delayOut = prevDelay,
               revOut = prevReverb;  // until computed this sample
        const auto value = [&](Out o)
        {
            switch (o)
            {
                case Out::OutOut: return synth;
                case Out::CombOut: return combOut;
                case Out::EnsembleOut: return ensOut;
                case Out::DelayOut: return delayOut;
                case Out::ReverbOut: return revOut;
                default: return Stereo{};
            }
        };
        const auto sum = [&](const Sources& src)
        {
            if (src.plain)
            {
                return value(src.s[0].out);  // exactly the source (default: bit-identical)
            }
            Stereo t;
            for (int k = 0; k < src.n; ++k)
            {
                const auto v = value(src.s[static_cast<std::size_t>(k)].out);
                t.l += v.l * src.s[static_cast<std::size_t>(k)].level;
                t.r += v.r * src.s[static_cast<std::size_t>(k)].level;
            }
            return t;
        };
        for (const int e : order)
        {  // Spec S7.14: in the chain's order
            switch (e)
            {
                case 0: combOut = combSample(sum(comb)); break;
                case 1: ensOut = ensembleSample(sum(ens)); break;
                case 2: delayOut = delaySample(sum(dly)); break;
                default: revOut = reverbSample(sum(rev), stereo); break;
            }
        }
        const Stereo out = sum(mainIn);
        mainPeak = std::fmax(mainPeak, std::fmax(std::fabs(out.l), stereo ? std::fabs(out.r) : 0.0f));  // S5.31
        left[i] = lmw::dsp::MainLimiter::process(out.l);  // Spec S7.4 (2026-11-26): no clipping after the effects
        if (stereo)
        {
            right[i] = lmw::dsp::MainLimiter::process(out.r);
        }
        prevComb = combOut;
        prevEnsemble = ensOut;
        prevDelay = delayOut;
        prevReverb = revOut;
    }
}

bool LMWSynthProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void LMWSynthProcessor::pullParameters(lmw::dsp::Engine& e, const RawParams& r, bool isLayer) noexcept
{
    lmw::dsp::VoiceParams p;
    for (std::size_t n = 0; n < 3; ++n)
    {
        p.waves[n] = static_cast<lmw::dsp::Waveform>(static_cast<int>(r.wave[n]->load()));
    }
    p.attack = r.e1a->load();
    p.decay = r.e1d->load();
    p.sustain = r.e1s->load();
    p.release = r.e1r->load();
    p.env2Attack = r.e2a->load();
    p.env2Decay = r.e2d->load();
    p.env2Sustain = r.e2s->load();
    p.env2Release = r.e2r->load();
    for (std::size_t k = 0; k < p.env34.size(); ++k)
    {  // S5.53
        p.env34[k] = {r.env34Attack[k]->load(), r.env34Decay[k]->load(), r.env34Sustain[k]->load(),
                      r.env34Release[k]->load()};
    }
    for (std::size_t k = 0; k < p.envShape.size(); ++k)  // S5.43: the curves -100..+100 % as -1..+1
    {
        p.envShape[k] = {r.envDelay[k]->load(), r.envVary[k]->load(), r.envAttackCurve[k]->load(),
                         r.envDecayCurve[k]->load(), r.envReleaseCurve[k]->load()};
    }
    e.setParams(p);

    lmw::dsp::ModParams m;
    for (std::size_t n = 0; n < 3; ++n)
    {
        m.fmSemitones[n] = r.fm[n]->load();
        m.pmIndex[n] = r.pm[n]->load();                           // Spec S5.20
        m.vcoShape[n] = r.shape[n]->load();                       // Spec S5.28
        m.octave[n] = static_cast<int>(r.octave[n]->load()) - 2;  // choice index 0..4 = -2..+2
        m.tune[n] = r.tune[n]->load();
        m.mixVco[n] = r.mixVco[n]->load();
        m.opfm[n] = {
            lmw::dsp::opFmRatios[static_cast<std::size_t>(std::clamp(
                static_cast<int>(r.opRatio[n]->load() + 0.5f), 0, static_cast<int>(lmw::dsp::opFmRatios.size()) - 1))],
            r.opFine[n]->load(), r.opIndex[n]->load(), r.opFeedback[n]->load()};  // Spec S5.48
    }
    m.mixNoise = r.mixNoise->load();
    const auto slope = [&r](std::size_t n)
    {
        return static_cast<lmw::dsp::FilterSlope>(static_cast<int>(r.vcfSlope[n]->load()));
    };
    const auto type = [&r](std::size_t n)
    {
        return static_cast<lmw::dsp::FilterType>(static_cast<int>(r.vcfType[n]->load()));
    };
    m.cutoff = r.cutoff[0]->load();
    m.resonance = r.resonance[0]->load();
    m.envOctaves = r.vcfEnv[0]->load();
    m.vcfSlope = slope(0);
    m.vcfType = type(0);
    m.vcf2Cutoff = r.cutoff[1]->load();
    m.vcf2Resonance = r.resonance[1]->load();
    m.vcf2EnvOctaves = r.vcfEnv[1]->load();
    m.vcf2Slope = slope(1);
    m.vcf2Type = type(1);
    m.keyTrack = r.vcfKey[0]->load();
    m.vcf2KeyTrack = r.vcfKey[1]->load();
    m.formantVowel = r.formantVowel->load();  // Spec S5.16
    m.formantVoice = static_cast<lmw::dsp::FormantVoice>(static_cast<int>(r.formantVoice->load()));
    m.formantRes = r.formantRes->load();
    m.formantMix = r.formantMix->load();
    m.vcfRouting =
        r.vcfRouting->load() >= 0.5f ? lmw::dsp::VcfRouting::Parallel : lmw::dsp::VcfRouting::Serial;  // Spec S5.17
    m.effectOrder = effectOrder();               // Spec S7.14 (the main one: the effects are shared)
    m.modular = r.patchModular->load() >= 0.5f;  // Spec S5.47 (each sound its own)
    m.vcaInitial = r.vcaInitial->load();
    m.lfoRate = r.lfoRate->load();
    m.lfoWave = static_cast<lmw::dsp::LfoWave>(static_cast<int>(r.lfoWave->load()));
    m.lfo2Rate = r.lfo2Rate->load();
    m.lfo2Wave = static_cast<lmw::dsp::LfoWave>(static_cast<int>(r.lfo2Wave->load()));
    m.lfoDelay = {r.lfoDelay->load(), r.lfo2Delay->load()};                                        // Spec S5.24
    m.lfoPolarity = {static_cast<lmw::dsp::LfoPolarity>(static_cast<int>(r.lfoPolarity->load())),  // Spec S5.30
                     static_cast<lmw::dsp::LfoPolarity>(static_cast<int>(r.lfo2Polarity->load()))};
    m.lfoShape = r.lfoShape->load();  // Spec S5.28
    m.lfo2Shape = r.lfo2Shape->load();
    m.pan = r.outPan->load();  // Spec S5.25
    m.spread = r.outSpread->load();
    m.spreadMode = static_cast<lmw::dsp::SpreadMode>(static_cast<int>(r.spreadMode->load()));
    m.glide = (isLayer ? raw : r).glide->load();  // S5.33: the layer glides as the main sound // Spec S5.27
    m.glideMode = static_cast<lmw::dsp::GlideMode>(static_cast<int>((isLayer ? raw : r).glideMode->load()));
    for (std::size_t k = 0; k < 4; ++k)
    {
        m.mix2Level[k] = r.mix2Level[k]->load();
        m.mix2Pan[k] = r.mix2Pan[k]->load();
    }  // S5.26, S5.40
    for (std::size_t k = 0; k < m.mvcaLevel.size(); ++k)
    {
        m.mvcaLevel[k] = r.mvcaLevel[k]->load();  // S5.32
    }
    const auto bank = [](lmw::dsp::SineBank& b, const auto& levels, std::atomic<float>* set, std::atomic<float>* chain)
    {
        for (std::size_t k = 0; k < 9; ++k)
        {
            b.level[k] = levels[k]->load();
        }
        b.set = static_cast<lmw::dsp::SinesSet>(std::clamp(static_cast<int>(set->load() + 0.5f), 0, 3));
        b.chain = chain->load();
    };
    bank(m.sines[0], r.sinesLevel, r.sinesSet, r.sinesChain);  // S5.34: VCO 1 (sines.*)
    for (std::size_t v = 0; v < 2; ++v)
    {  // S5.42: VCO 2, 3: own or VCO 1's
        if (r.sinesLinkX[v]->load() >= 0.5f)
        {
            m.sines[v + 1] = m.sines[0];
        }
        else
        {
            bank(m.sines[v + 1], r.sinesLevelX[v], r.sinesSetX[v], r.sinesChainX[v]);
        }
    }
    m.res.model =
        static_cast<lmw::dsp::ResModel>(std::clamp(static_cast<int>(r.resModel->load() + 0.5f), 0, 4));  // S5.38
    m.res.tune = r.resTune->load();
    m.res.key = r.resKey->load();
    m.res.decay = r.resDecay->load();
    m.res.damping = r.resDamping->load();
    m.res.spread = r.resSpread->load();
    m.res.position = r.resPosition->load();
    m.res.strike = static_cast<lmw::dsp::ResStrike>(std::clamp(static_cast<int>(r.resStrike->load() + 0.5f), 0, 2));
    m.res.hardness = r.resHardness->load();
    m.res.level = r.resLevel->load();
    m.fm6.on = r.fm6On->load() >= 0.5f;  // S5.50
    if (m.fm6.on)
    {
        m.fm6.level = r.fm6Level->load();
        m.fm6.feedback = r.fm6Feedback->load();
        m.fm6.algorithm = std::clamp(static_cast<int>(r.fm6Algorithm->load() + 0.5f), 0, lmw::dsp::fm6Custom);
        if (m.fm6.algorithm == lmw::dsp::fm6Custom)
        {  // S5.52
            std::array<int, 6> route{};
            for (std::size_t k = 0; k < route.size(); ++k)
            {
                route[k] = static_cast<int>(r.fm6Route[k]->load() + 0.5f);
            }
            m.fm6.custom = lmw::dsp::fm6CustomPlan(route, static_cast<int>(r.fm6FeedbackFrom->load() + 0.5f),
                                                   static_cast<int>(r.fm6FeedbackTo->load() + 0.5f) + 1);
        }
        m.fm6.attackCurve = r.fm6Curve[0]->load();
        m.fm6.decayCurve = r.fm6Curve[1]->load();
        m.fm6.releaseCurve = r.fm6Curve[2]->load();
        for (std::size_t k = 0; k < 6; ++k)
        {
            auto& op = m.fm6.op[k];
            op.ratio = lmw::dsp::opFmRatios[static_cast<std::size_t>(std::clamp(
                static_cast<int>(r.fm6Ratio[k]->load() + 0.5f), 0, static_cast<int>(lmw::dsp::opFmRatios.size()) - 1))];
            op.fine = r.fm6Fine[k]->load();
            op.fixed = r.fm6Fixed[k]->load() >= 0.5f;
            op.freq = r.fm6Freq[k]->load();
            op.level = r.fm6OpLevel[k]->load();
            op.delay = r.fm6Delay[k]->load();
            op.attack = r.fm6Attack[k]->load();
            op.decay = r.fm6Decay[k]->load();
            op.sustain = r.fm6Sustain[k]->load();
            op.release = r.fm6Release[k]->load();
            op.velocity = r.fm6Velocity[k]->load();
            op.keyScale = r.fm6KeyScale[k]->load();
        }
    }
    m.additive.on = r.additiveOn->load() >= 0.5f;  // S5.44
    if (m.additive.on)
    {
        m.additive.level = r.additiveLevel->load();
        m.additive.set =
            static_cast<lmw::dsp::SinesSet>(std::clamp(static_cast<int>(r.additiveSet->load() + 0.5f), 0, 3));
        m.additive.lfoRate = r.additiveLfoRate->load();
        m.additive.attackCurve = r.additiveCurve[0]->load();
        m.additive.decayCurve = r.additiveCurve[1]->load();
        m.additive.releaseCurve = r.additiveCurve[2]->load();
        for (std::size_t row = 0; row < 8; ++row)
        {
            for (std::size_t k = 0; k < 9; ++k)
            {
                m.additive.table[row][k] = r.additiveTable[row][k]->load();
            }
        }
        m.additive.spread = r.additiveSpread->load();
        m.additive.chiff = r.additiveChiff->load();  // S5.44 H
        m.additive.keyTilt = r.additiveKeyTilt->load();
        m.additive.velocity = r.additiveVelocity->load();
        m.additive.vary = r.additiveVary->load();
        m.additive.vibDepth = r.additiveVibDepth->load();
        m.additive.vibDelay = r.additiveVibDelay->load();
        m.additive.vibRate = r.additiveVibRate->load();
        m.additive.breath = r.additiveBreath->load();
        m.additive.breathTone = r.additiveBreathTone->load();  // S5.44 I
        m.additive.breathWidth = r.additiveBreathWidth->load();
        m.additive.breathAttack = r.additiveBreathAttack->load();
        m.additive.breathDecay = r.additiveBreathDecay->load();
        m.additive.breathSustain = r.additiveBreathSustain->load();
        m.additive.breathRelease = r.additiveBreathRelease->load();
        m.additive.fill = r.additiveFill->load();
        m.additive.custom = r.additiveCustom->load() >= 0.5f;  // S5.44 O
        for (std::size_t k = 0; k < 9; ++k)
        {
            m.additive.ratio[k] = r.additiveRatio[k]->load();
        }
    }
    m.tremolo = r.tremolo->load();
    m.vcaVelocity = r.vcaVelocity->load();
    m.vca2Initial = r.vca2Initial->load();  // S5.54
    m.vca2Tremolo = r.vca2Tremolo->load();
    m.vca2Velocity = r.vca2Velocity->load();
    m.noiseColour = static_cast<lmw::dsp::NoiseColour>(static_cast<int>(r.noiseColour->load()));
    m.randRate = r.noiseRate->load();
    m.randSmooth = r.noiseSmooth->load();
    e.setModParams(m);

    e.setGain(r.gain->load());
    e.setVoiceCount(static_cast<int>(r.voices->load()));
}

// Spec S5.33: each note to the main sound, the layer or both (by the layer's mode); a note-off where its note-on went.
// Spec S5.35: in Key mode with Run on, the keys steer SEQ (transpose, start, stop) instead of playing; its own notes
// come with fromSeq.
void LMWSynthProcessor::applyNoteEvent(const lmw::dsp::NoteEvent& e, bool fromSeq) noexcept
{
    applyNoteEvent(e, fromSeq, 2);
}

void LMWSynthProcessor::applyNoteEvent(const lmw::dsp::NoteEvent& e, bool fromSeq, int target) noexcept
{
    using K = lmw::dsp::NoteEvent::Kind;
    if (!fromSeq && e.kind == K::On && drumKeyAt < 0)
    {
        drumKeyAt = midiOffset;  // S5.41: a played note (Key start)
    }
    if (!fromSeq && e.kind != K::AllOff)
    {  // S5.49 102-D / 103-F: the Steps tab's note fields, step record
        StepsKey k;
        k.on = e.kind == K::On;
        k.note = static_cast<unsigned char>(e.note & 0x7F);
        k.velocity = static_cast<unsigned char>(std::clamp(juce::roundToInt(e.velocity * 127.0f), 1, 127));
        // Phase 104 (104-B / E / F): while STEPS plays, the armed track's nearest step at this key's beat (before
        // runSteps the block's start, after it the MIDI event's sample); a step ahead is silent on this pass.
        if (const int arm = stepsArmAudio.load(std::memory_order_relaxed);
            k.on && arm >= 0 && stepsWasRunning && !keysTranspose())
        {
            const double beat = stepsBlockDone ? stepsBlockStart + midiOffset * stepsPerSample : stepsBeat;
            const auto& tr = stepsBuffers[static_cast<std::size_t>(stepsActive.load(std::memory_order_acquire))]
                                 .tracks[static_cast<std::size_t>(arm)];
            k.at = lmw::dsp::stepsNearestStep(tr, beat + 1e-9);
            auto& pl = stepsPlayers[static_cast<std::size_t>(arm)];
            if (k.at.step >= 0 && k.at.id > pl.currentId())
            {
                pl.skip(k.at.id);
            }
        }
        stepsKeys.push(k);
    }
    if (!fromSeq && keysTranspose() && e.kind != K::AllOff)
    {  // S5.35 / S5.49: Key mode
        const auto n = static_cast<std::size_t>(std::clamp(static_cast<int>(e.note), 0, 127));
        if (e.kind == K::On && !seqKeys[n])
        {
            seqKeys[n] = true;
            ++seqKeyCount;
            seqLastKey = e.note;
        }
        else if (e.kind == K::Off && seqKeys[n])
        {
            seqKeys[n] = false;
            --seqKeyCount;
        }
        return;
    }
    if (e.kind == K::On)
    {
        const auto r = layerRouter.on(layerMode(), layerOn.load(std::memory_order_relaxed), e.note, e.channel,
                                      layerSplitNote(), juce::roundToInt(raw.layerTranspose->load()), target);
        if (r.main)
        {
            engine.noteOn(e.note, e.velocity);
        }
        if (r.layer)
        {
            layerEngine.noteOn(r.layerNote, e.velocity);
        }
    }
    else if (e.kind == K::Off)
    {
        const auto r = layerRouter.off(e.note, e.channel);
        if (r.main || !r.layer)
        {
            engine.noteOff(e.note);
        }
        if (r.layer)
        {
            layerEngine.noteOff(r.layerNote);
        }
    }
    else
    {
        engine.allNotesOff();
        layerEngine.allNotesOff();
        layerRouter.clear();
        seqKeys.fill(false);
        seqKeyCount = 0;
    }
}

// Spec S5.35: the sequencer's settings from the parameters.
// Spec S5.36: which = 1 for SEQ 2 (the tempo is SEQ 1's).
lmw::dsp::SeqSettings LMWSynthProcessor::seqSettings(int which) const noexcept
{
    lmw::dsp::SeqSettings s;
    const auto index = [](std::atomic<float>* p)
    {
        return static_cast<int>(p->load() + 0.5f);
    };
    const bool two = which == 1;
    for (std::size_t k = 0; k < 16; ++k)
    {
        s.steps[k].note = lmw::dsp::seqNoteLowest + index((two ? raw.seq2Note : raw.seqNote)[k]);
        s.steps[k].gate =
            static_cast<lmw::dsp::SeqGate>(std::clamp(index((two ? raw.seq2Gate : raw.seqGate)[k]), 0, 2));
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
void LMWSynthProcessor::runSequencer(int n) noexcept
{
    seqEventCount = 0;
    const auto emit = [this](const lmw::dsp::SeqEvent& ev)
    {
        if (seqEventCount < static_cast<int>(seqEvents.size()))
        {
            seqEvents[static_cast<std::size_t>(seqEventCount++)] = ev;
        }
    };
    auto s = seqSettings(0);
    const bool seq2On = raw.seq2On->load() >= 0.5f, chained = seq2Chained();
    const int length1 = s.length;
    if (chained)
    {  // Spec S5.36: SEQ 2's steps after SEQ 1's, SEQ 1's timing
        const auto s2 = seqSettings(1);
        for (int k = 0; k < s2.length; ++k)
        {
            s.steps[static_cast<std::size_t>(length1 + k)] = s2.steps[static_cast<std::size_t>(k)];
        }
        s.length = length1 + s2.length;
    }
    seqEventCount2 = 0;
    const auto emit2 = [this](const lmw::dsp::SeqEvent& ev)
    {
        if (seqEventCount2 < static_cast<int>(seqEvents2.size()))
        {
            seqEvents2[static_cast<std::size_t>(seqEventCount2++)] = ev;
        }
    };
    auto s2 = seqSettings(1);
    juce::Optional<juce::AudioPlayHead::PositionInfo> host;
    if (auto* ph = getPlayHead())
    {
        host = ph->getPosition();
    }
    const bool hostClock = host.hasValue() && host->getBpm().hasValue() && host->getPpqPosition().hasValue();
    seqFromHost.store(hostClock, std::memory_order_relaxed);
    hostClockNow = hostClock;
    hostPlayingNow = hostClock && host->getIsPlaying();
    hostBpmNow = hostClock ? *host->getBpm() : 120.0;
    hostBeatNow = hostClock ? *host->getPpqPosition() : -1.0;
    if (hostClock)
    {
        s.bpm = *host->getBpm();
    }
    s2.bpm = s.bpm;
    const bool key = seqMode() == lmw::dsp::SeqMode::Key;
    bool want = seqRunning() && !sessHold.load(std::memory_order_relaxed);  // S7.19: a replay plays the recorded steps
    if (key)
    {
        want = want && seqKeyCount > 0;
    }
    else if (hostClock)
    {
        want = want && host->getIsPlaying();
    }
    const int transpose = key ? seqLastKey - lmw::dsp::seqKeyCentre : 0;
    const double startBeat = !key && hostClock ? *host->getPpqPosition() : 0.0;
    double blockBeat = startBeat;  // SEQ 1's clock at the block start (SEQ 2 joins it)
    if (!want)
    {
        if (sequencer.running())
        {
            sequencer.stop(0, emit);
        }
        seqKeyStarted = false;
    }
    else
    {
        // S5.41: started while the drums run (no host clock): SEQ joins the drums' next bar.
        if (!sequencer.running())
        {
            sequencer.start(!hostClock && drumClock.running() ? lmw::dsp::joinBeat(drumClock.beat()) : startBeat);
        }
        else if (!key && hostClock)
        {
            sequencer.setBeat(*host->getPpqPosition());  // follow the host's position
        }
        blockBeat = sequencer.beat();
        seqBlockBeat = blockBeat;
        sequencer.process(n, s, transpose, emit);
    }
    // Spec S5.36: SEQ 2 side by side (on, not chained), on the same clock.
    if (want && seq2On && !chained)
    {
        if (!sequencer2.running())
        {
            sequencer2.start(blockBeat);
        }
        else
        {
            sequencer2.setBeat(blockBeat);  // one clock for both
        }
        sequencer2.process(n, s2, transpose, emit2);
    }
    else if (sequencer2.running())
    {
        sequencer2.stop(0, emit2);
    }
    mergeSeqEvents(seqEvents2.data(), seqEventCount2);  // the two, each in time order, into seqEvents
    int shown1 = sequencer.running() ? sequencer.step() : -1, shown2 = sequencer2.running() ? sequencer2.step() : -1;
    if (chained && shown1 >= length1)
    {
        shown2 = shown1 - length1;
        shown1 = -1;
    }
    seqShownStep.store(shown1, std::memory_order_relaxed);
    seqShownStep2.store(shown2, std::memory_order_relaxed);
}

// Spec S5.49: Key mode of SEQ (while it runs) or of STEPS (while its Run, or SEQ's with On, is on).
bool LMWSynthProcessor::keysTranspose() const noexcept
{
    if (seqRunning() && seqMode() == lmw::dsp::SeqMode::Key)
    {
        return true;
    }
    const bool stepsWanted = stepsRunning() || (raw.stepsOn->load() >= 0.5f && seqRunning());
    return stepsWanted && raw.stepsMode->load() >= 0.5f;
}

// Spec S5.49: STEPS' events for this block (after runSequencer: the host clock), merged into seqEvents. Runs while its
// Run is on, or SEQ's with steps.on; in a DAW while the host plays, at its position; Key: while a key is held, from the
// start at the first key, transposed by the last key against C4. Started with SEQ running (no host), it joins SEQ's
// beat. A muted track is stopped (its notes released) and joins again on its own clock.
void LMWSynthProcessor::runSteps(int n) noexcept
{
    stepsEventCount = 0;
    const auto emit = [this](const lmw::dsp::SeqEvent& ev)
    {
        if (stepsEventCount < static_cast<int>(stepsEvents.size()))
        {
            stepsEvents[static_cast<std::size_t>(stepsEventCount++)] = ev;
        }
    };
    const bool key = raw.stepsMode->load() >= 0.5f;
    bool want =
        (stepsRunning() || (raw.stepsOn->load() >= 0.5f && seqRunning())) && !sessHold.load(std::memory_order_relaxed);
    if (key)
    {
        want = want && seqKeyCount > 0;
    }
    else if (hostClockNow)
    {
        want = want && hostPlayingNow;
    }
    if (!want)
    {
        if (stepsWasRunning)
        {
            for (auto& p : stepsPlayers)
            {
                p.stop(0, emit);
            }
        }
        stepsWasRunning = false;
        for (auto& s : stepsShown)
        {
            s.store(-1, std::memory_order_relaxed);
        }
        stepsNow.store(false, std::memory_order_relaxed);
        mergeSeqEvents(stepsEvents.data(), stepsEventCount);
        return;
    }
    const double bpm = std::clamp(hostClockNow ? hostBpmNow : static_cast<double>(raw.seqTempo->load()), 20.0, 400.0);
    const double perSample = bpm / 60.0 / std::max(1.0, getSampleRate());
    if (!stepsWasRunning)
    {
        stepsBeat = !key && hostClockNow ? hostBeatNow : (!key && sequencer.running() ? seqBlockBeat : 0.0);
        stepsWasRunning = true;
    }
    else if (!key && hostClockNow)
    {
        stepsBeat = hostBeatNow;  // follow the host's position
    }
    stepsBlockStart = stepsBeat;  // Phase 104: the MIDI keys after this are stamped from it
    stepsPerSample = perSample;
    stepsBlockDone = true;
    const auto& pattern = stepsBuffers[static_cast<std::size_t>(stepsActive.load(std::memory_order_acquire))];
    const int keyTranspose = key ? seqLastKey - lmw::dsp::seqKeyCentre : 0;
    const int arm = stepsArmAudio.load(std::memory_order_relaxed);
    const bool erasing = stepsEraseAudio.load(std::memory_order_relaxed) && !key;
    for (std::size_t t = 0; t < stepsPlayers.size(); ++t)
    {
        auto& p = stepsPlayers[t];
        if (raw.stepsMute[t]->load() >= 0.5f)
        {
            if (p.running())
            {
                p.stop(0, emit);
            }
            stepsShown[t].store(-1, std::memory_order_relaxed);
            continue;
        }
        if (!p.running())
        {
            p.start();
        }
        lmw::dsp::StepsTrackSettings s;
        s.transpose = static_cast<int>(std::lround(raw.stepsTranspose[t]->load())) + keyTranspose;
        s.gateScale = raw.stepsGateScale->load();
        s.swing = raw.stepsSwing->load();
        p.setErasing(erasing && arm == static_cast<int>(t));  // 104-D: each step entered becomes a rest
        p.erasedCount = 0;
        p.process(n, stepsBeat, perSample, pattern.tracks[t], s, emit);
        for (int k = 0; k < p.erasedCount; ++k)
        {
            StepsKey ek;
            ek.erase = true;
            ek.at.step = p.erased[static_cast<std::size_t>(k)];
            stepsKeys.push(ek);
        }
        stepsShown[t].store(p.step(), std::memory_order_relaxed);
    }
    // each track's events are in time order; the four together by offset (insertion sort: stable, no allocation)
    for (int i = 1; i < stepsEventCount; ++i)
    {
        const auto e = stepsEvents[static_cast<std::size_t>(i)];
        int j = i;
        for (; j > 0 && stepsEvents[static_cast<std::size_t>(j - 1)].offset > e.offset; --j)
        {
            stepsEvents[static_cast<std::size_t>(j)] = stepsEvents[static_cast<std::size_t>(j - 1)];
        }
        stepsEvents[static_cast<std::size_t>(j)] = e;
    }
    stepsBeat += n * perSample;
    stepsNow.store(true, std::memory_order_relaxed);
    mergeSeqEvents(stepsEvents.data(), stepsEventCount);
}

// Spec S5.49: a new STEPS pattern (message thread): to the audio thread (double buffer), the state, the GUIs.
void LMWSynthProcessor::setStepsPattern(const lmw::dsp::StepsPattern& p)
{
    stepsPat = p;
    const int next = 1 - stepsActive.load(std::memory_order_relaxed);
    stepsBuffers[static_cast<std::size_t>(next)] = p;
    stepsActive.store(next, std::memory_order_release);
    ++stepsSerial;
    if (p.empty())
    {
        apvts.state.removeProperty(stepsProp, nullptr);
    }
    else
    {
        apvts.state.setProperty(stepsProp, juce::String::fromUTF8(lmw::dsp::stepsPatternText(p).c_str()), nullptr);
    }
    noteChange();
}

// Phase 104 (104-H): Mode Key with STEPS wanted: the keys transpose, no recording.
bool LMWSynthProcessor::stepsKeyModeLocked() const noexcept
{
    const bool wanted = stepsRunning() || (raw.stepsOn->load() >= 0.5f && seqRunning());
    return wanted && raw.stepsMode->load() >= 0.5f;
}

// Phase 104 (104-G): a live take is one undo step: the pattern before the take's first change against now.
void LMWSynthProcessor::endStepsTake()
{
    if (!stepsTakeOpen)
    {
        return;
    }
    stepsTakeOpen = false;
    auto before = soundState();
    before["steps"] = stepsTakeBefore;
    history.begin("Steps live record", before);
    history.end(soundState());
}

// Phase 103 (S5.49 103-A … F): step record, message thread. Phase 104: also while STEPS plays (live).
void LMWSynthProcessor::setStepsArmed(int track, int after)
{
    endStepsTake();
    stepsRec.reset();
    stepsLive.reset();
    stepsEraseAudio.store(false, std::memory_order_relaxed);
    stepsArm = track >= 0 && track < lmw::dsp::stepsTracks && !stepsKeyModeLocked() ? track : -1;
    stepsArmAudio.store(stepsArm, std::memory_order_relaxed);
    stepsAfter = -1;
    if (stepsArm >= 0)
    {
        setStepsRecordAfter(after);
    }
    ++stepsSerial;
}

void LMWSynthProcessor::setStepsRecordAfter(int after)
{
    if (stepsArm < 0)
    {
        return;
    }
    const int len = stepsPat.tracks[static_cast<std::size_t>(stepsArm)].length;
    stepsAfter = std::clamp(after, -1, len - 1);
}

bool LMWSynthProcessor::stepsRecordStep(const lmw::dsp::StepsStep& recorded, const juce::String& what)
{
    if (stepsArm < 0 || stepsPlaying())
    {
        return false;  // 104-A: while running only live record
    }
    auto st = recorded;
    st.base =
        static_cast<std::uint8_t>(std::clamp(stepsNewBase, 0, static_cast<int>(lmw::dsp::stepsBaseBeats.size()) - 1));
    st.kind = static_cast<lmw::dsp::StepsDurKind>(std::clamp(stepsNewKind, 0, 2));
    auto p = stepsPat;
    auto& tr = p.tracks[static_cast<std::size_t>(stepsArm)];
    setStepsRecordAfter(stepsAfter);  // an undo may have shortened the track
    if (!lmw::dsp::stepsInsert(tr, stepsAfter + 1, st))
    {
        return false;
    }
    const ScopedStep step(*this, what);
    setStepsPattern(p);
    ++stepsAfter;
    return true;
}

bool LMWSynthProcessor::stepsRecordRest()
{
    return stepsRecordStep({}, "Step recorded (rest)");
}

bool LMWSynthProcessor::stepsRecordTie()
{
    if (stepsArm < 0 || stepsPlaying())
    {
        return false;
    }
    setStepsRecordAfter(stepsAfter);
    auto p = stepsPat;
    auto& tr = p.tracks[static_cast<std::size_t>(stepsArm)];
    if (stepsAfter < 0)
    {
        return false;
    }
    auto& st = tr.steps[static_cast<std::size_t>(stepsAfter)];
    if (st.tie || st.rest())
    {
        return false;
    }
    st.tie = true;
    const ScopedStep step(*this, "Step tied");
    setStepsPattern(p);
    return true;
}

bool LMWSynthProcessor::stepsRecordBack()
{
    if (stepsArm < 0 || stepsPlaying())
    {
        return false;
    }
    setStepsRecordAfter(stepsAfter);
    auto p = stepsPat;
    if (!lmw::dsp::stepsErase(p.tracks[static_cast<std::size_t>(stepsArm)], stepsAfter))
    {
        return false;
    }
    const ScopedStep step(*this, "Step removed");
    setStepsPattern(p);
    --stepsAfter;
    return true;
}

void LMWSynthProcessor::drainStepsKeys()
{
    if (stepsArm >= 0 && stepsKeyModeLocked())
    {
        setStepsArmed(-1, -1);  // 104-H: not in Mode Key
    }
    const bool playing = stepsPlaying();
    if (playing != stepsWasLive)
    {  // started or stopped: a held step-record chord and a take end
        stepsWasLive = playing;
        stepsRec.reset();
        stepsLive.reset();
        if (!playing)
        {
            endStepsTake();
            stepsEraseAudio.store(false, std::memory_order_relaxed);
        }
    }
    auto p = stepsPat;
    bool changed = false;
    StepsKey k;
    while (stepsKeys.pop(k))
    {
        if (k.on)
        {
            playedKey = ((playedKey >> 8) + 1) << 8 | k.note;
        }
        if (stepsArm < 0)
        {
            continue;
        }
        auto& tr = p.tracks[static_cast<std::size_t>(stepsArm)];
        if (k.erase)
        {
            changed |= stepsLive.erase(tr, k.at.step);  // 104-D
        }
        else if (k.at.step >= 0)
        {
            if (k.on)
            {
                changed |= stepsLive.on(tr, k.at, k.note, k.velocity);
            }
        }  // 104-B / C
        else if (playing)
        {
            continue;  // played as STEPS started: not stamped, not recorded
        }
        else if (k.on)
        {
            stepsRec.on(k.note, k.velocity);
        }
        else if (const auto st = stepsRec.off(k.note))
        {
            stepsRecordStep(*st, "Step recorded");
            p = stepsPat;
        }
    }
    if (changed)
    {
        if (!stepsTakeOpen)
        {
            stepsTakeOpen = true;
            stepsTakeBefore = lmw::dsp::stepsPatternText(stepsPat);
        }
        setStepsPattern(p);
    }
}

// Merges `count` events (in time order) into seqEvents (in time order); at the same sample, seqEvents' first.
void LMWSynthProcessor::mergeSeqEvents(const lmw::dsp::SeqEvent* more, int count) noexcept
{
    if (count <= 0)
    {
        return;
    }
    std::array<lmw::dsp::SeqEvent, 256> merged{};
    int a = 0, b = 0, m = 0;
    while ((a < seqEventCount || b < count) && m < static_cast<int>(merged.size()))
    {
        const bool takeA =
            b >= count || (a < seqEventCount && seqEvents[static_cast<std::size_t>(a)].offset <= more[b].offset);
        merged[static_cast<std::size_t>(m++)] = takeA ? seqEvents[static_cast<std::size_t>(a++)] : more[b++];
    }
    seqEvents = merged;
    seqEventCount = m;
}

// Spec S5.37: the PLAYER's notes for this block (part 2, their file channel), into seqEvents. A new song starts over;
// a jump or Stop releases the sounding notes; in a DAW it plays while the host plays.
void LMWSynthProcessor::runPlayer(int n) noexcept
{
    const auto* s = songForAudio.load(std::memory_order_acquire);
    int count = 0;
    const auto emit = [&](const lmw::dsp::PlayerEvent& p)
    {
        if (count >= static_cast<int>(playerEvents.size()))
        {
            return;
        }
        lmw::dsp::SeqEvent e;
        e.kind = p.kind == lmw::dsp::MidiNote::Control ? lmw::dsp::SeqEvent::Kind::Control
                 : p.kind == lmw::dsp::MidiNote::Bend  ? lmw::dsp::SeqEvent::Kind::Bend
                 : p.on                                ? lmw::dsp::SeqEvent::Kind::On
                                                       : lmw::dsp::SeqEvent::Kind::Off;
        e.offset = p.offset;
        e.note = p.note;
        e.velocity = p.velocity;
        e.part = 2;
        e.channel = p.channel;
        playerEvents[static_cast<std::size_t>(count++)] = e;
    };
    if (const auto g = playerGeneration.load(std::memory_order_acquire); g != playerSeenGeneration)
    {
        playerSeenGeneration = g;
        player.stop(nullptr, 0, emit);
        player.seek(s, 0.0, 0, emit);
    }
    if (const double to = playerSeekTo.exchange(-1.0, std::memory_order_relaxed); to >= 0.0)
    {
        player.seek(s, to, 0, emit);
    }
    const bool want = playerWanted.load(std::memory_order_relaxed) && s != nullptr && (!hostClockNow || hostPlayingNow);
    if (want && !player.playing())
    {
        player.play();
    }
    if (!want && player.playing())
    {
        player.stop(s, 0, emit);
    }
    const bool wasPlaying = player.playing();
    playerBlockStart = player.position();                   // S5.45: Overdub times its events by it
    player.setAllEvents(raw.playerRecord->load() >= 0.5f);  // S5.45: Record All plays bend and the mod wheel too
    player.process(s, n, raw.playerTempo->load(), juce::roundToInt(raw.playerTranspose->load()),
                   raw.playerLoop->load() >= 0.5f, emit);
    if (wasPlaying && !player.playing())
    {
        playerWanted.store(false, std::memory_order_relaxed);  // the end (no loop)
    }
    playerPos.store(player.position(), std::memory_order_relaxed);
    // seqEvents holds at most 256; the player's (up to 512 in a dense block) go in as far as there is room.
    mergeSeqEvents(playerEvents.data(), count);
}

// Spec S5.39: a General MIDI drum note: the track with that sound (unless muted), else the spare voice.
void LMWSynthProcessor::drumHit(int offset, int note, float velocity) noexcept
{
    const auto sound = lmw::dsp::gmDrum(note);
    if (!sound || drumTriggerCount >= static_cast<int>(drumTriggers.size()))
    {
        return;
    }
    int track = -1;
    for (int t = 0; t < lmw::dsp::drumTracks && track < 0; ++t)
    {
        if (static_cast<int>(raw.drumSound[static_cast<std::size_t>(t)]->load() + 0.5f) == static_cast<int>(*sound))
        {
            track = t;
        }
    }
    if (track >= 0 && raw.drumMute[static_cast<std::size_t>(track)]->load() >= 0.5f)
    {
        return;
    }
    drumTriggers[static_cast<std::size_t>(drumTriggerCount++)] = {offset, track, static_cast<int>(*sound), velocity};
}

// Spec S5.39: the pattern's steps (while Run and DRUMS On; in a DAW while the host plays, at its position), the hits,
// the voices — added x DRUMS Level to the output (out.out), before the effects.
void LMWSynthProcessor::runDrums(float* left, float* right, int n) noexcept
{
    // S5.41: DRUMS' own Run (not SEQ's); armed (Key start) until a note is played.
    int from = 0;
    bool keyStart = false;
    if (drumRun.load(std::memory_order_relaxed) && drumArmed.load(std::memory_order_relaxed))
    {
        if (hostClockNow)
        {
            drumArmed.store(false, std::memory_order_relaxed);  // in a DAW: the host's transport
        }
        else if (drumKeyAt >= 0)
        {
            from = drumKeyAt;
            keyStart = true;
            drumArmed.store(false, std::memory_order_relaxed);
        }
    }
    const bool want = drumRun.load(std::memory_order_relaxed) && !drumArmed.load(std::memory_order_relaxed) &&
                      raw.drumsOn->load() >= 0.5f && (!hostClockNow || hostPlayingNow) &&
                      !sessHold.load(std::memory_order_relaxed);  // S7.19: a replay plays the recorded hits
    const auto& pattern = drumBuffers[static_cast<std::size_t>(drumActive.load(std::memory_order_acquire))];
    if (!want && drumClock.running())
    {
        drumClock.stop();
    }
    if (want)
    {
        // S5.41: the host's position; else joined to SEQ's next bar while SEQ runs (not on Key start: at the note).
        if (!drumClock.running())
        {
            drumClock.start(hostClockNow && hostBeatNow >= 0.0 ? hostBeatNow
                            : !keyStart && sequencer.running() ? lmw::dsp::joinBeat(seqBlockBeat)
                                                               : 0.0);
        }
        else if (hostClockNow && hostBeatNow >= 0.0)
        {
            drumClock.setBeat(hostBeatNow);
        }
        const double bpm = hostClockNow ? hostBpmNow : raw.seqTempo->load();
        const auto rate = static_cast<std::size_t>(std::clamp(static_cast<int>(raw.drumsRate->load() + 0.5f), 0, 4));
        drumClock.process(
            n, pattern, bpm, lmw::dsp::seqRateBeats[rate], raw.drumsSwing->load(),
            [&](int off, int t, float v)
            {
                if (raw.drumMute[static_cast<std::size_t>(t)]->load() >= 0.5f ||
                    drumTriggerCount >= static_cast<int>(drumTriggers.size()))
                {
                    return;
                }
                drumTriggers[static_cast<std::size_t>(drumTriggerCount++)] = {off, t, -1, v};
                SessNote sn;  // Spec S7.19: the pattern's hits recorded
                sn.kind = SessNote::Hit;
                sn.part = t;
                sn.velocity = v;
                sessionNote(off, sn);
            },
            from);
    }
    for (int t = 0; t < lmw::dsp::drumTracks; ++t)
    {
        drumShown[static_cast<std::size_t>(t)].store(drumClock.running() ? drumClock.step(t) : -1,
                                                     std::memory_order_relaxed);
    }
    bool anySounding = drumTriggerCount > 0;
    for (const auto& v : drumVoices)
    {
        anySounding = anySounding || v.sounding();
    }
    if (!anySounding)
    {
        return;  // nothing to add: the output exactly as before
    }
    std::sort(drumTriggers.begin(), drumTriggers.begin() + drumTriggerCount,
              [](const DrumTrigger& a, const DrumTrigger& b)
              {
                  return a.offset < b.offset;
              });
    const float level = raw.drumsLevel->load();
    const auto settings = [&](int t)
    {
        lmw::dsp::DrumTrackSettings s;
        const auto ti = static_cast<std::size_t>(t);
        s.sound =
            static_cast<lmw::dsp::DrumSound>(std::clamp(static_cast<int>(raw.drumSound[ti]->load() + 0.5f), 0, 17));
        s.tune = raw.drumTune[ti]->load();
        s.decay = raw.drumDecay[ti]->load();
        s.level = raw.drumLevel[ti]->load();
        s.pan = raw.drumPan[ti]->load();
        return s;
    };
    int next = 0;
    for (int i = 0; i < n; ++i)
    {
        for (; next < drumTriggerCount && drumTriggers[static_cast<std::size_t>(next)].offset <= i; ++next)
        {
            const auto& tr = drumTriggers[static_cast<std::size_t>(next)];
            if (tr.track >= 0)
            {
                drumVoices[static_cast<std::size_t>(tr.track)].hit(settings(tr.track), tr.velocity);
            }
            else
            {
                lmw::dsp::DrumTrackSettings s;
                s.sound = static_cast<lmw::dsp::DrumSound>(tr.sound);
                drumVoices[lmw::dsp::drumTracks].hit(s, tr.velocity);
            }
        }
        float l = 0.0f, r = 0.0f;
        for (auto& v : drumVoices)
        {
            v.process(l, r);
        }
        if (right != nullptr)
        {
            left[i] += l * level;
            right[i] += r * level;
        }
        else
        {
            left[i] += 0.5f * (l + r) * level;
        }
    }
}

// Spec S5.41: DRUMS' own Run (message thread). Run switches On on (so Run always sounds); Key start arms.
void LMWSynthProcessor::setDrumsRunning(bool on)
{
    if (on && raw.drumsOn->load() < 0.5f)
    {
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(apvts.getParameter(lmw::param::drumsOn)))
        {
            setNormalised(*r, 1.0f);
        }
    }
    drumArmed.store(on && raw.drumsKeyStart->load() >= 0.5f, std::memory_order_relaxed);
    drumRun.store(on, std::memory_order_relaxed);
}

void LMWSynthProcessor::setDrumPattern(const lmw::dsp::DrumPattern& p)
{  // message thread
    drums = p;
    const int next = 1 - drumActive.load(std::memory_order_relaxed);
    drumBuffers[static_cast<std::size_t>(next)] = p;
    drumActive.store(next, std::memory_order_release);
    const auto text = lmw::dsp::drumPatternText(p);
    if (p == lmw::dsp::DrumPattern{})
    {
        apvts.state.removeProperty(drumsProp, nullptr);
    }
    else
    {
        apvts.state.setProperty(drumsProp, juce::String::fromUTF8(text.c_str()), nullptr);
    }
    ++drumSerial;
    noteChange();
}

// Spec S5.37: loads a MIDI file (message thread): the song for the PLAYER, its path in the state; stopped at 0.
bool LMWSynthProcessor::loadPlayerFile(const juce::File& f, juce::String& error)
{
    juce::MemoryBlock data;
    if (!f.existsAsFile() || !f.loadFileAsData(data))
    {
        error = "Cannot read " + f.getFullPathName();
        return false;
    }
    std::string why;
    auto read =
        lmw::dsp::readMidiFile(std::string_view(static_cast<const char*>(data.getData()), data.getSize()), &why);
    if (!read)
    {
        error = f.getFileName() + ": " + juce::String(why);
        return false;
    }
    playerWanted.store(false, std::memory_order_relaxed);
    retiredSong = std::move(song);
    song = std::make_unique<lmw::dsp::MidiSong>(std::move(*read));
    songForAudio.store(song.get(), std::memory_order_release);
    playerGeneration.fetch_add(1, std::memory_order_acq_rel);
    apvts.state.setProperty(playerProp, f.getFullPathName(), nullptr);
    apvts.state.removeProperty(takeProp, nullptr);  // S5.45: a file in place of an unsaved take
    unsavedTake = false;
    removeRecovery();
    ++playerSerial;
    return true;
}

void LMWSynthProcessor::unloadPlayer()
{
    playerWanted.store(false, std::memory_order_relaxed);
    if (song)
    {
        retiredSong = std::move(song);
        songForAudio.store(nullptr, std::memory_order_release);
        playerGeneration.fetch_add(1, std::memory_order_acq_rel);
    }
    apvts.state.removeProperty(playerProp, nullptr);
    apvts.state.removeProperty(takeProp, nullptr);  // S5.45
    unsavedTake = false;
    removeRecovery();
    ++playerSerial;
}

// Spec S5.35: a sequencer event at its sample: the outputs, then the note (through LAYER as a key would).
void LMWSynthProcessor::applySeqEvent(const lmw::dsp::SeqEvent& ev) noexcept
{
    if (ev.part == 3)
    {  // Spec S7.19: a replayed MIDI message (keys, wheels, MIDI in)
        midiOffset = ev.offset;
        const unsigned char d[3] = {static_cast<unsigned char>(ev.note & 0xFF),
                                    static_cast<unsigned char>((ev.note >> 8) & 0x7F),
                                    static_cast<unsigned char>((ev.note >> 16) & 0x7F)};
        handleMidi(d, std::clamp(ev.channel, 1, 3));
        return;
    }
    const bool stepsPart = ev.part >= lmw::dsp::stepsPartFirst;  // Spec S5.49: a STEPS track (parts 4 .. 7)
    if ((ev.part < 2 || stepsPart) &&
        (ev.kind == lmw::dsp::SeqEvent::Kind::On || ev.kind == lmw::dsp::SeqEvent::Kind::Off ||
         ev.kind == lmw::dsp::SeqEvent::Kind::Cv))
    {  // Spec S7.19: SEQ / SEQ 2 / STEPS steps recorded
        SessNote sn;
        sn.kind = SessNote::Seq;
        sn.part = ev.part;
        sn.step = ev.kind == lmw::dsp::SeqEvent::Kind::On ? 0 : ev.kind == lmw::dsp::SeqEvent::Kind::Off ? 1 : 2;
        sn.note = static_cast<unsigned char>(std::clamp(ev.note, 0, 127));
        sn.velocity = ev.velocity;
        sn.pitch = ev.pitch;
        sn.gate = ev.gate;
        sn.accent = ev.accent;
        sessionNote(ev.offset, sn);
    }
    if (ev.part < 2)
    {                                                              // S5.37: the PLAYER (part 2) has no outputs
        const float pitch = scaledPitch(ev.pitch);                 // S5.55 H
        engine.setSeqSignals(pitch, ev.gate, ev.accent, ev.part);  // S5.36: seq2.* for SEQ 2's steps
        layerEngine.setSeqSignals(pitch, ev.gate, ev.accent, ev.part);
    }
    else if (stepsPart)
    {  // S5.49: stepsN.pitch, gate, velocity (accent), cv
        const int t = ev.part - lmw::dsp::stepsPartFirst;
        const float pitch = scaledPitch(ev.pitch);  // S5.55 H
        engine.setStepsSignals(t, pitch, ev.gate, ev.accent, ev.cv);
        layerEngine.setStepsSignals(t, pitch, ev.gate, ev.accent, ev.cv);
    }
    if (ev.kind == lmw::dsp::SeqEvent::Kind::Cv)
    {
        return;
    }
    if (ev.kind == lmw::dsp::SeqEvent::Kind::Control)
    {  // S5.45: the PLAYER's pedal and mod wheel, as MIDI in
        if (ev.note == 64)
        {
            engine.setSustain(ev.velocity >= 0.5f);
            layerEngine.setSustain(ev.velocity >= 0.5f);
        }
        else if (ev.note == 1)
        {
            engine.setModWheel(ev.velocity);
            layerEngine.setModWheel(ev.velocity);
            modWheelValue.store(ev.velocity, std::memory_order_relaxed);
        }
        return;
    }
    if (ev.kind == lmw::dsp::SeqEvent::Kind::Bend)
    {
        bendValue.store(ev.velocity, std::memory_order_relaxed);
        applyBend();
        return;
    }
    if (ev.part < 2 || stepsPart)  // S5.45: SEQ's and STEPS' notes are recorded (channel 1; not the PLAYER's own)
    {
        recordEvent(ev.offset,
                    {0.0, ev.kind == lmw::dsp::SeqEvent::Kind::On, static_cast<std::uint8_t>(ev.note), 1, ev.velocity});
    }
    if (ev.part == 2 && ev.channel == 10)
    {  // Spec S5.39: a MIDI file's drum part plays DRUMS
        if (ev.kind == lmw::dsp::SeqEvent::Kind::On)
        {
            drumHit(ev.offset, ev.note, ev.velocity);
        }
        return;
    }
    lmw::dsp::NoteEvent e;
    // S5.36: SEQ 1 / SEQ 2 kept apart in the LAYER router (channels 15, 16); S5.37: the PLAYER's notes on their file
    // channel; S5.49: STEPS tracks on 11 .. 14
    e.channel = static_cast<unsigned char>(ev.part == 2 ? std::clamp(ev.channel, 1, 16)
                                           : stepsPart  ? 11 + (ev.part - lmw::dsp::stepsPartFirst)
                                                        : 15 + ev.part);
    e.note = static_cast<unsigned char>(ev.note);
    e.kind = ev.kind == lmw::dsp::SeqEvent::Kind::On ? lmw::dsp::NoteEvent::Kind::On : lmw::dsp::NoteEvent::Kind::Off;
    e.velocity = ev.velocity;
    const auto* targetParam =
        stepsPart      ? raw.stepsTarget[static_cast<std::size_t>(std::clamp(ev.part - lmw::dsp::stepsPartFirst, 0, 3))]
        : ev.part == 2 ? raw.playerTarget
        : ev.part == 1 ? raw.seq2Target
                       : raw.seqTarget;
    const int target = std::clamp(static_cast<int>(targetParam->load() + 0.5f), 0, 2);
    applyNoteEvent(e, true, target);  // S5.36: Main / Layer / Both
    audioToGui.push(e);               // the keyboard shows the sequencer's notes too
}

// Spec S5.55: the pitch of every key from the scale, Root and A4, to both engines (new notes take it).
void LMWSynthProcessor::updateKeyTable() noexcept
{
    const int active = raw.scaleOn->load() >= 0.5f ? scaleActive.load(std::memory_order_acquire) : -1;
    const auto root = static_cast<std::size_t>(std::clamp(static_cast<int>(raw.scaleRoot->load() + 0.5f), 0, 11));
    const double offset = lmw::dsp::a4Offset(static_cast<double>(raw.a4->load()));
    const auto equal = lmw::dsp::equalKeys();
    const auto& from = active < 0 ? equal : scaleBuffers[static_cast<std::size_t>(active)][root];
    for (std::size_t k = 0; k < keyTable.size(); ++k)
    {
        keyTable[k] = from[k] + offset;
    }
    engine.setKeyTable(keyTable);
    layerEngine.setKeyTable(keyTable);
}

float LMWSynthProcessor::scaledPitch(float octaves) const noexcept
{
    const int key = static_cast<int>(std::lround(octaves * 12.0f)) + 60;
    return static_cast<float>(keyTable[static_cast<std::size_t>(std::clamp(key, 0, 127))] / 12.0);
}

// Spec S3.4, S5.33: the bend (wheel x range) in both engines; the layer also its Detune (cents).
void LMWSynthProcessor::applyBend() noexcept
{
    const double b = static_cast<double>(bendValue.load(std::memory_order_relaxed)) * bendRangeSemitones();
    engine.setPitchBend(b);
    layerEngine.setPitchBend(b + static_cast<double>(raw.layerDetune->load()) / 100.0);
}

// Spec S5.33 (choice H a): the layer, after its own OUT stage, x Level added to out.out (in place), in chunks of
// its buffer.
void LMWSynthProcessor::renderLayer(float* left, float* right, int n) noexcept
{
    const int cap = static_cast<int>(layerBufL.size());
    if (cap == 0)
    {
        return;
    }
    while (n > 0)
    {
        const int c = std::min(n, cap);
        layerEngine.render(layerBufL.data(), right != nullptr ? layerBufR.data() : nullptr, c);
        for (int i = 0; i < c; ++i)
        {
            const float g = layerLevelSmooth.getNextValue();
            left[i] += layerBufL[static_cast<std::size_t>(i)] * g;
            if (right != nullptr)
            {
                right[i] += layerBufR[static_cast<std::size_t>(i)] * g;
            }
        }
        left += c;
        if (right != nullptr)
        {
            right += c;
        }
        n -= c;
    }
}

// Spec S3.4, S6.24: keys.bendrange 1 / 2 / 7 / 12 semitones.
double LMWSynthProcessor::bendRangeSemitones() const noexcept
{
    static constexpr double ranges[] = {1.0, 2.0, 7.0, 12.0};
    const int i = std::clamp(static_cast<int>(raw.bendRange->load()), 0, 3);
    return ranges[i];
}

// External MIDI (host / MIDI device), audio thread: play it and queue notes for the keyboard display.
// Raw bytes are decoded in place (no MidiMessage copy, which allocates for SysEx) — Spec S10.2.
void LMWSynthProcessor::handleMidi(const juce::uint8* data, int size) noexcept
{
    using M = lmw::dsp::MidiEvent::Kind;
    using K = lmw::dsp::NoteEvent::Kind;
    const auto m = lmw::dsp::parseMidi(data, size);
    sessionMidi(midiOffset, data, size);  // Spec S7.19
    {                                     // Spec S5.45: MIDI in recorded (Normal / All: recordEvent)
        using N = lmw::dsp::MidiNote;
        const auto ch = static_cast<std::uint8_t>(m.channel);
        if (m.kind == M::NoteOn || m.kind == M::NoteOff)
        {
            recordEvent(midiOffset, {0.0, m.kind == M::NoteOn, static_cast<std::uint8_t>(m.note), ch,
                                     m.kind == M::NoteOn ? m.value : 0.0f});
        }
        else if (m.kind == M::PitchBend)
        {
            recordEvent(midiOffset, {0.0, false, 0, ch, m.value, N::Bend});
        }
        else if (size >= 3 && (data[0] & 0xF0) == 0xB0 && (data[1] & 0x7F) != 120 && (data[1] & 0x7F) != 123)
        {
            recordEvent(midiOffset, {0.0, false, static_cast<std::uint8_t>(data[1] & 0x7F), ch,
                                     static_cast<float>(data[2] & 0x7F) / 127.0f, N::Control});
        }
    }
    lmw::dsp::NoteEvent e;
    e.channel = static_cast<unsigned char>(m.channel);
    e.note = static_cast<unsigned char>(m.note);
    switch (m.kind)
    {
        case M::NoteOn:
            e.kind = K::On;
            e.velocity = m.value;
            break;
        case M::NoteOff: e.kind = K::Off; break;
        case M::AllNotesOff: e.kind = K::AllOff; break;
        case M::Sustain:  // Spec S3.3 (S5.33: both)
            engine.setSustain(m.value > 0.5f);
            layerEngine.setSustain(m.value > 0.5f);
            return;
        case M::PitchBend:  // Spec S3.4, S6.24
            bendValue.store(m.value, std::memory_order_relaxed);
            applyBend();
            return;
        case M::ModWheel:  // Spec S3.5
            engine.setModWheel(m.value);
            layerEngine.setModWheel(m.value);
            modWheelValue.store(m.value, std::memory_order_relaxed);
            return;
        case M::None: return;
    }
    if (m.channel == 10)
    {  // Spec S5.39: the drum channel plays DRUMS (General MIDI notes)
        if (e.kind == K::On)
        {
            drumHit(midiOffset, e.note, e.velocity);
        }
        return;
    }
    applyNoteEvent(e);
    audioToGui.push(e);  // dropped if the GUI is not draining (editor closed)
}

void LMWSynthProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    blockWallMs = juce::Time::getMillisecondCounterHiRes();  // Spec S7.19: the session's clock

    struct LoadTimer
    {  // Spec S6.28: the whole block, whichever way it returns
        LMWSynthProcessor& p;
        int samples;
        double start = juce::Time::getMillisecondCounterHiRes();

        ~LoadTimer()
        {
            const double end = juce::Time::getMillisecondCounterHiRes();
            // An offline render (a DAW's bounce) is not real time: a slow block is no dropout there (crosscheck 47).
            p.loadMeter.block((end - start) / 1000.0, samples, end / 1000.0, !p.isNonRealtime());
            p.voicesPlaying.store(p.engine.activeVoices() + (p.layerWasOn ? p.layerEngine.activeVoices() : 0),
                                  std::memory_order_relaxed);
        }
    } loadTimer{*this, n};

    // Spec S6.38: while Synth 2 is edited the data is swapped, so each engine reads the other source and keeps
    // its sound; during the swap itself (busy) both keep the values they have.
    const bool edit2 = editLayer.load(std::memory_order_acquire), swapBusy = editBusy.load(std::memory_order_acquire);
    updateKeyTable();  // Spec S5.55
    if (!swapBusy)
    {
        if (edit2)
        {
            pullParameters(engine, layerRaw, true);
        }
        else
        {
            pullParameters(engine, raw, false);
        }
    }
    const bool scopeNow = scopeOn.load(std::memory_order_relaxed);
    engine.setScope(scopeNow && !edit2 ? scope.get() : nullptr);  // Spec S6.32 (S6.38: the edited sound)
    layerEngine.setScope(scopeNow && edit2 ? scope.get() : nullptr);

    lmw::dsp::PatchCommand pc;  // cable changes (Spec S5.4), lock-free
    // Spec S5.33: the layer — its cables always (they arrive with a new sound), the rest while one is chosen.
    if (!swapBusy)
    {
        while (patchToAudio.pop(pc))
        {
            (edit2 ? layerEngine : engine).apply(pc);
        }
        while (layerPatchToAudio.pop(pc))
        {
            (edit2 ? engine : layerEngine).apply(pc);
        }
    }
    const bool layerNow = layerOn.load(std::memory_order_relaxed);
    if (layerNow)
    {
        if (!swapBusy)
        {
            if (edit2)
            {
                pullParameters(layerEngine, raw, false);
            }
            else
            {
                pullParameters(layerEngine, layerRaw, true);
            }
        }
        layerEngine.setSustain(engine.isSustainDown());
        layerEngine.setModWheel(modWheelValue.load(std::memory_order_relaxed));
        if (!layerWasOn)
        {
            layerEngine.allNotesOff();  // nothing left over from before it was off
        }
        layerLevelSmooth.setTargetValue(raw.layerLevel->load());
    }
    layerWasOn = layerNow;

    stepsBlockDone = false;  // Phase 104: runSteps not yet run in this block
    drumKeyAt = -1;          // S5.41: Key start's note, this block
    midiOffset = 0;          // on-screen notes at the block start
    recorderBegin(n);        // Spec S5.45: Rec / Stop, the count-in
    lmw::dsp::NoteEvent e;   // on-screen / QWERTY notes, lock-free
    while (guiToAudio.pop(e))
    {
        if (e.kind != lmw::dsp::NoteEvent::Kind::AllOff)
        {  // S5.45: the keyboard on screen / QWERTY recorded
            recordEvent(0, {0.0, e.kind == lmw::dsp::NoteEvent::Kind::On, e.note, e.channel, e.velocity});
            const bool on = e.kind == lmw::dsp::NoteEvent::Kind::On;  // S7.19: as MIDI bytes
            const unsigned char d[3] = {
                static_cast<unsigned char>((on ? 0x90 : 0x80) | ((std::clamp<int>(e.channel, 1, 16) - 1) & 0x0F)),
                static_cast<unsigned char>(e.note & 0x7F),
                static_cast<unsigned char>(on ? std::clamp(juce::roundToInt(e.velocity * 127.0f), 1, 127) : 0)};
            sessionMidi(0, d, 3);
        }
        applyNoteEvent(e);
    }
    // Spec S6.24: the on-screen wheels (or 9P), then the bend at the current range (the range may have changed).
    if (const float b = bendRequest.exchange(std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed);
        !std::isnan(b))
    {
        bendValue.store(b, std::memory_order_relaxed);
        recordEvent(0, {0.0, false, 0, 1, b, lmw::dsp::MidiNote::Bend});             // S5.45 (Record All)
        const int v = std::clamp(juce::roundToInt((b + 1.0f) * 8192.0f), 0, 16383);  // S7.19: as MIDI bytes
        const unsigned char d[3] = {0xE0, static_cast<unsigned char>(v & 0x7F), static_cast<unsigned char>(v >> 7)};
        sessionMidi(0, d, 3);
    }
    if (const float w = modRequest.exchange(std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed);
        !std::isnan(w))
    {
        engine.setModWheel(w);
        layerEngine.setModWheel(w);
        modWheelValue.store(w, std::memory_order_relaxed);
        recordEvent(0, {0.0, false, 1, 1, w, lmw::dsp::MidiNote::Control});  // S5.45 (Record All)
        const unsigned char d[3] = {0xB0, 1,
                                    static_cast<unsigned char>(std::clamp(juce::roundToInt(w * 127.0f), 0, 127))};
        sessionMidi(0, d, 3);  // S7.19
    }
    applyBend();

    float* left = buffer.getWritePointer(0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;

    drumTriggerCount = 0;  // Spec S5.39: hits of this block (pattern, channel 10, PLAYER)
    runSequencer(n);       // Spec S5.35: this block's steps
    runSteps(n);           // Spec S5.49: STEPS (after SEQ: the host clock)
    runPlayer(n);          // Spec S5.37: the music box
    recorderSync();        // Spec S5.45: Overdub follows the player
    sessionReplay(n);      // Spec S7.19: replayed notes, steps and hits due now
    int pos = 0;           // sample-accurate MIDI and sequencer events, in time order
    const auto renderTo = [&](int at)
    {
        engine.render(left + pos, right ? right + pos : nullptr, at - pos);
        if (layerNow)
        {
            renderLayer(left + pos, right ? right + pos : nullptr, at - pos);
        }
        pos = at;
    };
    int si = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit(pos, n, meta.samplePosition);
        for (; si < seqEventCount && seqEvents[static_cast<std::size_t>(si)].offset <= at; ++si)
        {
            renderTo(std::max(pos, std::min(n, seqEvents[static_cast<std::size_t>(si)].offset)));
            applySeqEvent(seqEvents[static_cast<std::size_t>(si)]);
        }
        renderTo(at);
        midiOffset = at;  // S5.39: a drum hit's sample
        handleMidi(meta.data, meta.numBytes);
    }
    for (; si < seqEventCount; ++si)
    {
        renderTo(std::max(pos, std::min(n, seqEvents[static_cast<std::size_t>(si)].offset)));
        applySeqEvent(seqEvents[static_cast<std::size_t>(si)]);
    }
    renderTo(n);
    runDrums(left, right, n);        // Spec S5.39: added to out.out before the effects
    processEffects(left, right, n);  // Spec S7.4, S7.6
    recorderEnd(left, right, n);     // Spec S5.45: the click; the take's time runs on
    {                                // Spec S5.31: the limiter lamps
        const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        outLimit.block(lmw::dsp::reductionDb<lmw::dsp::SoftLimiter>(engine.takeOutPeak()), now);
        mainLimit.block(lmw::dsp::reductionDb<lmw::dsp::MainLimiter>(mainPeak), now);
        mainPeak = 0.0f;
    }
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
    {
        buffer.clear(ch, 0, n);
    }
}
