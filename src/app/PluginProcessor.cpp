// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"
#include "ui/Schematic.h"
#include "dsp/PatchText.h"
#include "dsp/Modular.h"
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
#include "SessionRecorder.h"

LMWSynthProcessor::LMWSynthProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "LMWSynth", createLayout(floatInfo))
{
    namespace P = lmw::param;
    auto get = [this](const char* id)
    {
        auto* p = apvts.getRawParameterValue(id);
        jassert(p != nullptr);
        return p;
    };
    bindRaw(raw, get);
    // Spec S5.33: the layer's values, one per parameter (defaults until a sound is chosen), read like raw.
    {
        const auto& params = getParameters();
        layerValues = std::make_unique<std::atomic<float>[]>(static_cast<std::size_t>(params.size()));
        for (int i = 0; i < params.size(); ++i)
        {
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(params[i]))
            {
                paramIndex[r->paramID.toStdString()] = i;
                layerValues[static_cast<std::size_t>(i)].store(r->convertFrom0to1(r->getDefaultValue()));
            }
        }
        bindRaw(layerRaw,
                [this](const char* id)
                {
                    return &layerValues[static_cast<std::size_t>(paramIndex.at(id))];
                });
    }
    keyboard.addListener(this);
    recTimer.startTimer(50);  // Spec S5.45: the recorded events into the take
    for (auto* param : getParameters())
    {
        param->addListener(this);  // Spec S10.10 /serial
    }
    apvts.state.addListener(this);

    // Spec S10: 9P server — a Unix socket per instance, TCP when ninep_tcp is set in the config file.
    ninep = std::make_unique<NinePService>(*this);
    const auto settings = lmw::ui::parseConfig(LMWSynthEditor::configFile().loadFileAsString().toStdString());
    ninepAddress = ninep->start(settings.tcpEndpoint());
    // Spec S7.19 (A a): the session recorder in the standalone (LMW_SESSION_ANYWHERE: also in a plugin, for the host
    // test).
    if (wrapperType == wrapperType_Standalone || std::getenv("LMW_SESSION_ANYWHERE") != nullptr)
    {
        sessionRec = std::make_unique<SessionRecorder>(*this);
        sessionRec->configure(settings);
    }
    std::fprintf(stderr, "LMW-Synth 9P: %s\n", ninepAddress.empty() ? "(not available)" : ninepAddress.c_str());
}

void LMWSynthProcessor::bindRaw(RawParams& r, const std::function<std::atomic<float>*(const char*)>& get)
{
    namespace P = lmw::param;
    r.voices = get(P::voices);
    r.mixNoise = get(P::mixNoise);
    r.vcaInitial = get(P::vcaInitial);
    for (std::size_t n = 0; n < 2; ++n)
    {
        r.cutoff[n] = get(P::vcfCutoff[n]);
        r.resonance[n] = get(P::vcfRes[n]);
        r.vcfEnv[n] = get(P::vcfEnv[n]);
        r.vcfKey[n] = get(P::vcfKey[n]);
        r.vcfSlope[n] = get(P::vcfSlope[n]);
        r.vcfType[n] = get(P::vcfType[n]);
    }
    r.e1a = get(P::env1Attack);
    r.e1d = get(P::env1Decay);
    r.e1s = get(P::env1Sustain);
    r.e1r = get(P::env1Release);
    r.e2a = get(P::env2Attack);
    r.e2d = get(P::env2Decay);
    r.e2s = get(P::env2Sustain);
    r.e2r = get(P::env2Release);
    r.lfoRate = get(P::lfoRate);
    r.lfoWave = get(P::lfoWave);
    r.gain = get(P::gain);
    r.lfo2Rate = get(P::lfo2Rate);
    r.lfo2Wave = get(P::lfo2Wave);
    r.lfoDelay = get(P::lfoDelay);
    r.lfo2Delay = get(P::lfo2Delay);
    r.lfoShape = get(P::lfoShape);
    r.lfo2Shape = get(P::lfo2Shape);  // Spec S5.28
    r.lfoPolarity = get(P::lfoPolarity);
    r.lfo2Polarity = get(P::lfo2Polarity);  // Spec S5.30
    r.outPan = get(P::outPan);
    r.outSpread = get(P::outSpread);
    r.spreadMode = get(P::spreadMode);
    r.glide = get(P::glide);
    r.glideMode = get(P::glideMode);
    r.bendRange = get(P::bendRange);
    r.scaleOn = get(P::scaleOn);  // S5.55
    r.scaleRoot = get(P::scaleRoot);
    r.a4 = get(P::a4);
    for (std::size_t k = 0; k < r.mvcaLevel.size(); ++k)
    {
        r.mvcaLevel[k] = get(P::mvcaLevel[k]);  // Spec S5.32
    }
    for (std::size_t k = 0; k < 4; ++k)
    {
        r.mix2Level[k] = get(P::mix2Level[k]);
        r.mix2Pan[k] = get(P::mix2Pan[k]);
    }
    r.tremolo = get(P::vcaTremolo);
    r.vcaVelocity = get(P::vcaVelocity);
    r.vca2Initial = get(P::vca2Initial);  // S5.54
    r.vca2Tremolo = get(P::vca2Tremolo);
    r.vca2Velocity = get(P::vca2Velocity);
    r.revMix = get(P::reverbMix);
    r.revSize = get(P::reverbSize);
    r.revDamping = get(P::reverbDamping);
    r.revWidth = get(P::reverbWidth);
    r.revType = get(P::reverbType);
    r.revPredelay = get(P::reverbPredelay);
    r.combFreq = get(P::combFreq);
    r.combKey = get(P::combKey);
    r.combFeedback = get(P::combFeedback);
    r.combDamping = get(P::combDamping);
    r.combMix = get(P::combMix);
    r.delayTime = get(P::delayTime);
    r.delayFeedback = get(P::delayFeedback);
    r.delayDamping = get(P::delayDamping);
    r.delaySpread = get(P::delaySpread);
    r.delayMix = get(P::delayMix);
    r.ensembleDepth = get(P::ensembleDepth);
    r.ensembleRate = get(P::ensembleRate);
    r.ensembleShimmer = get(P::ensembleShimmer);
    r.ensembleMix = get(P::ensembleMix);
    r.noiseColour = get(P::noiseColour);
    r.noiseRate = get(P::noiseRate);
    r.noiseSmooth = get(P::noiseSmooth);
    r.formantVowel = get(P::formantVowel);
    r.formantVoice = get(P::formantVoice);
    r.formantRes = get(P::formantRes);
    r.formantMix = get(P::formantMix);
    r.vcfRouting = get(P::vcfRouting);
    r.effectsOrder = get(P::effectsOrder);
    for (std::size_t n = 0; n < 3; ++n)
    {
        r.wave[n] = get(P::vcoWave[n]);
        r.fm[n] = get(P::vcoFm[n]);
        r.pm[n] = get(P::vcoPm[n]);
        r.shape[n] = get(P::vcoShape[n]);
        r.octave[n] = get(P::vcoOctave[n]);
        r.opRatio[n] = get(P::vcoRatio[n]);
        r.opFine[n] = get(P::vcoFine[n]);
        r.opIndex[n] = get(P::vcoIndex[n]);
        r.opFeedback[n] = get(P::vcoFeedback[n]);  // S5.48
        r.tune[n] = get(P::vcoTune[n]);
        r.mixVco[n] = get(P::mixVco[n]);
    }
    r.stepsOn = get(P::stepsOn);
    r.stepsMode = get(P::stepsMode);
    r.stepsSwing = get(P::stepsSwing);
    r.stepsGateScale = get(P::stepsGateScale);  // S5.49
    for (std::size_t t = 0; t < 4; ++t)
    {
        r.stepsTarget[t] = get(P::stepsTarget[t]);
        r.stepsMute[t] = get(P::stepsMute[t]);
        r.stepsTranspose[t] = get(P::stepsTranspose[t]);
    }
    r.layerLevel = get(P::layerLevel);
    r.layerTranspose = get(P::layerTranspose);
    r.layerDetune = get(P::layerDetune);  // S5.33
    r.layerMode = get(P::layerMode);
    r.layerSplit = get(P::layerSplit);
    for (std::size_t k = 0; k < 9; ++k)
    {
        r.sinesLevel[k] = get(P::sinesLevel[k]);  // S5.34
    }
    r.sinesSet = get(P::sinesSet);
    r.sinesChain = get(P::sinesChain);
    for (std::size_t k = 0; k < 2; ++k)
    {  // S5.53
        r.env34Attack[k] = get(P::envAttack[k + 2]);
        r.env34Decay[k] = get(P::envDecay[k + 2]);
        r.env34Sustain[k] = get(P::envSustain[k + 2]);
        r.env34Release[k] = get(P::envRelease[k + 2]);
    }
    for (std::size_t k = 0; k < r.envDelay.size(); ++k)
    {  // S5.43
        r.envDelay[k] = get(P::envDelay[k]);
        r.envVary[k] = get(P::envVary[k]);
        r.envAttackCurve[k] = get(P::envAttackCurve[k]);
        r.envDecayCurve[k] = get(P::envDecayCurve[k]);
        r.envReleaseCurve[k] = get(P::envReleaseCurve[k]);
    }
    r.additiveOn = get(P::additiveOn);
    r.additiveLevel = get(P::additiveLevel);  // S5.44
    r.additiveSet = get(P::additiveSet);
    r.additiveLfoRate = get(P::additiveLfoRate);
    for (std::size_t c = 0; c < 3; ++c)
    {
        r.additiveCurve[c] = get(P::additiveCurve[c]);
    }
    r.additiveSpread = get(P::additiveSpread);
    r.additiveChiff = get(P::additiveChiff);
    r.additiveKeyTilt = get(P::additiveKeyTilt);  // S5.44 H
    r.additiveVelocity = get(P::additiveVelocity);
    r.additiveVary = get(P::additiveVary);
    r.additiveVibDepth = get(P::additiveVibDepth);
    r.additiveVibDelay = get(P::additiveVibDelay);
    r.additiveVibRate = get(P::additiveVibRate);
    r.additiveBreath = get(P::additiveBreath);
    r.additiveBreathTone = get(P::additiveBreathTone);  // S5.44 I
    r.additiveBreathWidth = get(P::additiveBreathWidth);
    r.additiveBreathAttack = get(P::additiveBreathAttack);
    r.additiveBreathDecay = get(P::additiveBreathDecay);
    r.additiveBreathSustain = get(P::additiveBreathSustain);
    r.additiveBreathRelease = get(P::additiveBreathRelease);
    r.additiveFill = get(P::additiveFill);
    r.additiveCustom = get(P::additiveCustom);  // S5.44 O
    r.fm6On = get(P::fm6On);
    r.fm6Level = get(P::fm6Level);
    r.fm6Algorithm = get(P::fm6Algorithm);
    r.fm6Feedback = get(P::fm6Feedback);  // S5.50
    for (std::size_t c = 0; c < 3; ++c)
    {
        r.fm6Curve[c] = get(P::fm6Curve[c]);
    }
    for (std::size_t k = 0; k < 6; ++k)
    {
        r.fm6Ratio[k] = get(P::fm6Ratio[k]);
        r.fm6Fine[k] = get(P::fm6Fine[k]);
        r.fm6Fixed[k] = get(P::fm6Fixed[k]);
        r.fm6Freq[k] = get(P::fm6Freq[k]);
        r.fm6OpLevel[k] = get(P::fm6OpLevel[k]);
        r.fm6Delay[k] = get(P::fm6Delay[k]);
        r.fm6Attack[k] = get(P::fm6Attack[k]);
        r.fm6Decay[k] = get(P::fm6Decay[k]);
        r.fm6Sustain[k] = get(P::fm6Sustain[k]);
        r.fm6Release[k] = get(P::fm6Release[k]);
        r.fm6Velocity[k] = get(P::fm6Velocity[k]);
        r.fm6KeyScale[k] = get(P::fm6KeyScale[k]);
        r.fm6Route[k] = get(P::fm6Route[k]);
    }
    r.fm6FeedbackFrom = get(P::fm6FeedbackFrom);
    r.fm6FeedbackTo = get(P::fm6FeedbackTo);  // S5.52
    r.playerRecord = get(P::playerRecord);
    r.playerOverdub = get(P::playerOverdub);  // S5.45
    r.playerClick = get(P::playerClick);
    r.playerCountIn = get(P::playerCountIn);
    r.playerBpm = get(P::playerBpm);
    r.patchModular = get(P::patchModular);  // S5.47
    for (std::size_t k = 0; k < 9; ++k)
    {
        r.additiveRatio[k] = get(P::additiveRatio[k]);
    }
    for (std::size_t row = 0; row < 8; ++row)
    {
        for (std::size_t k = 0; k < 9; ++k)
        {
            r.additiveTable[row][k] = get(P::additiveTable[row][k]);
        }
    }
    for (std::size_t v = 0; v < 2; ++v)
    {  // S5.42
        for (std::size_t k = 0; k < 9; ++k)
        {
            r.sinesLevelX[v][k] = get(P::sinesLevelOf[v + 1][k]);
        }
        r.sinesSetX[v] = get(P::sinesSetOf[v + 1]);
        r.sinesChainX[v] = get(P::sinesChainOf[v + 1]);
        r.sinesLinkX[v] = get(P::sinesLink[v + 1]);
    }
    for (std::size_t k = 0; k < 16; ++k)
    {
        r.seqNote[k] = get(P::seqNote[k]);
        r.seqGate[k] = get(P::seqGate[k]);
        r.seqAccent[k] = get(P::seqAccent[k]);
    }  // S5.35
    r.seqLength = get(P::seqLength);
    r.seqTempo = get(P::seqTempo);
    r.seqRate = get(P::seqRate);
    r.seqSwing = get(P::seqSwing);
    r.seqGateLen = get(P::seqGateLen);
    r.seqMode = get(P::seqMode);
    r.seqHumanize = get(P::seqHumanize);
    for (std::size_t k = 0; k < 16; ++k)
    {
        r.seq2Note[k] = get(P::seq2Note[k]);
        r.seq2Gate[k] = get(P::seq2Gate[k]);
        r.seq2Accent[k] = get(P::seq2Accent[k]);
    }  // S5.36
    r.seq2Length = get(P::seq2Length);
    r.seq2Rate = get(P::seq2Rate);
    r.seq2Swing = get(P::seq2Swing);
    r.seq2GateLen = get(P::seq2GateLen);
    r.seq2Humanize = get(P::seq2Humanize);
    r.seq2On = get(P::seq2On);
    r.seq2Chain = get(P::seq2Chain);
    r.seqTarget = get(P::seqTarget);
    r.seq2Target = get(P::seq2Target);
    r.playerTempo = get(P::playerTempo);
    r.playerLoop = get(P::playerLoop);  // S5.37
    r.playerTranspose = get(P::playerTranspose);
    r.playerTarget = get(P::playerTarget);
    r.resModel = get(P::resModel);
    r.resTune = get(P::resTune);
    r.resKey = get(P::resKey);
    r.resDecay = get(P::resDecay);  // S5.38
    r.resDamping = get(P::resDamping);
    r.resSpread = get(P::resSpread);
    r.resPosition = get(P::resPosition);
    r.resStrike = get(P::resStrike);
    r.resHardness = get(P::resHardness);
    r.resLevel = get(P::resLevel);
    for (std::size_t k = 0; k < 8; ++k)
    {  // S5.39
        r.drumSound[k] = get(P::drumSound[k]);
        r.drumTune[k] = get(P::drumTune[k]);
        r.drumDecay[k] = get(P::drumDecay[k]);
        r.drumLevel[k] = get(P::drumLevel[k]);
        r.drumPan[k] = get(P::drumPan[k]);
        r.drumMute[k] = get(P::drumMute[k]);
    }
    r.drumsOn = get(P::drumsOn);
    r.drumsRate = get(P::drumsRate);
    r.drumsSwing = get(P::drumsSwing);
    r.drumsLevel = get(P::drumsLevel);
    r.drumsKeyStart = get(P::drumsKeyStart);
}

LMWSynthProcessor::~LMWSynthProcessor()
{
    sessionRec.reset();    // Spec S7.19: the session file closed first
    recTimer.stopTimer();  // Spec S5.45: a normal close; the state keeps an unsaved take
    removeRecovery();
    ninep.reset();  // stops the 9P threads before anything else goes
    apvts.state.removeListener(this);
    for (auto* param : getParameters())
    {
        param->removeListener(this);
    }
    keyboard.removeListener(this);
}

void LMWSynthProcessor::handleNoteOn(juce::MidiKeyboardState*, int channel, int note, float velocity)
{
    if (applyingMidiInput)
    {
        return;
    }
    guiToAudio.push({lmw::dsp::NoteEvent::Kind::On, static_cast<unsigned char>(channel),
                     static_cast<unsigned char>(note), velocity});
}

void LMWSynthProcessor::handleNoteOff(juce::MidiKeyboardState*, int channel, int note, float)
{
    if (applyingMidiInput)
    {
        return;
    }
    guiToAudio.push(
        {lmw::dsp::NoteEvent::Kind::Off, static_cast<unsigned char>(channel), static_cast<unsigned char>(note), 0.0f});
}

void LMWSynthProcessor::resetKeyboardDisplay()
{
    audioToGui.clear();
    keyboard.reset();  // clears the display only; does not notify listeners
}

void LMWSynthProcessor::updateKeyboardFromMidiInput()
{
    const juce::ScopedValueSetter<bool> guard(applyingMidiInput, true);
    lmw::dsp::NoteEvent e;
    while (audioToGui.pop(e))
    {
        if (e.kind == lmw::dsp::NoteEvent::Kind::On)
        {
            keyboard.noteOn(e.channel, e.note, e.velocity);
        }
        else if (e.kind == lmw::dsp::NoteEvent::Kind::Off)
        {
            keyboard.noteOff(e.channel, e.note, 0.0f);
        }
        else
        {
            keyboard.allNotesOff(e.channel);
        }
    }
}

// ---- Spec S5.33 (Phase 60): LAYER ----

bool LMWSynthProcessor::layerShared(std::string_view id)
{
    for (const std::string_view prefix : {"reverb.", "comb.", "delay.", "ensemble.", "effects.", "layer.", "scope."})
    {
        if (id.substr(0, prefix.size()) == prefix)
        {
            return true;
        }
    }
    if (id.substr(0, 4) == "seq." || id.substr(0, 5) == "seq2." || id.substr(0, 7) == "player." ||
        id.substr(0, 6) == "drums." || id.substr(0, 6) == "steps.")
    {
        return true;  // S5.35-S5.39, S5.49
    }
    return id == lmw::param::glide || id == lmw::param::glideMode || id == lmw::param::bendRange ||
           id == lmw::param::scaleOn || id == lmw::param::scaleRoot || id == lmw::param::a4;  // S5.55 H
}

std::string LMWSynthProcessor::layerToText(const std::optional<LayerSound>& s)
{
    if (!s)
    {
        return {};
    }
    lmw::patchfile::Patch p;
    p.stateVersion = lmw::migration::currentStateVersion;
    p.layer.emplace();
    p.layer->name = s->name;
    for (const auto& [id, value] : s->values)
    {
        p.layer->parameters.push_back({id, value, {}});
    }
    p.layer->cables = cablePairs(s->cables);
    return lmw::patchfile::write(p);
}

std::optional<LMWSynthProcessor::LayerSound> LMWSynthProcessor::layerFromText(std::string_view text)
{
    const auto p = lmw::patchfile::parse(text);
    if (!p || !p->layer)
    {
        return std::nullopt;
    }
    const int version = p->stateVersion > 0 ? p->stateVersion : lmw::migration::currentStateVersion;
    LayerSound s;
    s.name = p->layer->name;
    for (const auto& prm : p->layer->parameters)
    {
        if (const auto id = lmw::migration::parameterId(version, prm.id); !layerShared(id))
        {
            s.values[id] = prm.value;
        }
    }
    s.cables = lmw::migration::cables(version, joinCables(p->layer->cables));
    return s;
}

void LMWSynthProcessor::setLayer(std::optional<LayerSound> s)
{
    if (s && !lmw::dsp::patchFromText(s->cables))
    {
        s->cables.clear();  // unreadable cables: none
    }
    layer = std::move(s);
    ++layerSerial;
    if (layer)
    {
        apvts.state.setProperty(layerProp, juce::String::fromUTF8(layerToText(layer).c_str()), nullptr);
    }
    else
    {
        apvts.state.removeProperty(layerProp, nullptr);
    }
    pushLayerToAudio();
    noteChange();
}

void LMWSynthProcessor::pushLayerToAudio()
{
    if (!layer)
    {
        layerOn.store(false, std::memory_order_relaxed);
        return;
    }
    const auto& params = getParameters();
    for (const auto& [id, i] : paramIndex)
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(params[i]);
        if (r == nullptr)
        {
            continue;
        }
        float normalised = r->getDefaultValue();
        if (const auto it = layer->values.find(id); it != layer->values.end())
        {
            normalised = parseValue(*r, juce::String::fromUTF8(it->second.c_str())).value_or(normalised);
        }
        layerValues[static_cast<std::size_t>(i)].store(r->convertFrom0to1(normalised), std::memory_order_relaxed);
    }
    const auto cables = lmw::dsp::patchFromText(layer->cables).value_or(lmw::dsp::Patch{});
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {  // as setPatch, on the layer's own queue
        const auto in = static_cast<lmw::dsp::In>(i);
        if (cables.samePins(layerGuiPatch, in))
        {
            continue;
        }
        layerGuiPatch.disconnect(in);
        layerPatchToAudio.push({in, lmw::dsp::Patch::none, 1.0f});
        for (int k = 0; k < cables.pinCount(in); ++k)
        {
            const auto& pin = cables.pin(in, k);
            layerGuiPatch.connect(in, static_cast<lmw::dsp::Out>(pin.source), pin.level);
            layerPatchToAudio.push({in, pin.source, pin.level});
        }
    }
    layerOn.store(true, std::memory_order_relaxed);
}

LMWSynthProcessor::LayerSound LMWSynthProcessor::mainAsLayer() const
{
    LayerSound s;
    s.name = patchName().isNotEmpty() ? patchName().toStdString() : std::string("Main sound");
    for (auto* param : getParameters())
    {
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
            r != nullptr && !layerShared(r->paramID.toStdString()))
        {
            s.values[r->paramID.toStdString()] = currentText(*r);
        }
    }
    s.cables = lmw::dsp::patchToText(guiPatch);
    return s;
}

bool LMWSynthProcessor::setLayerPreset(const juce::String& name, juce::String& error)
{
    if (name.trim().equalsIgnoreCase("Default"))
    {
        setLayer(LayerSound{"Default", {}, {}});
        return true;
    }
    for (const auto& ins : lmw::instruments::builtIn())
    {
        if (juce::String::fromUTF8(ins.name.c_str()).equalsIgnoreCase(name.trim()))
        {
            LayerSound s{ins.name, {}, ins.cables};
            for (const auto& [id, value] : ins.values)
            {
                if (!layerShared(id))
                {
                    s.values[id] = value;  // later entries win
                }
            }
            setLayer(std::move(s));
            return true;
        }
    }
    const auto folder = LMWSynthEditor::instrumentFolder();
    for (const auto& f : folder.findChildFiles(juce::File::findFiles, false, "*.lmwpatch"))
    {
        if (f.getFileNameWithoutExtension().equalsIgnoreCase(name.trim()))
        {
            if (!setLayerFile(f.loadFileAsString(), error))
            {
                error = f.getFileName() + ": " + error;
                return false;
            }
            layer->name = f.getFileNameWithoutExtension().toStdString();
            setLayer(layer);
            return true;
        }
    }
    error = "no instrument preset named " + name.trim();
    return false;
}

bool LMWSynthProcessor::setLayerFile(const juce::String& text, juce::String& error)
{
    const auto p = lmw::patchfile::parse(text.toStdString());
    if (!p)
    {
        error = "Not an LMW-Synth patch file (or made by a newer version).";
        return false;
    }
    const int version = p->stateVersion > 0 ? p->stateVersion : lmw::migration::currentStateVersion;
    LayerSound s;
    s.name = p->name.empty() ? std::string("Patch") : p->name;
    for (const auto& prm : p->parameters)
    {
        if (const auto id = lmw::migration::parameterId(version, prm.id); !layerShared(id))
        {
            s.values[id] = prm.value;
        }
    }
    s.cables = lmw::migration::cables(version, joinCables(p->cables));
    if (!lmw::dsp::patchFromText(s.cables))
    {
        error = "The cables name an unknown socket or one input twice.";
        return false;
    }
    setLayer(std::move(s));
    return true;
}

bool LMWSynthProcessor::swapLayer(juce::String& error)
{
    if (!setEditingLayer(false, error))
    {
        return false;  // S6.38: a real swap starts from the true order
    }
    return swapSounds(error);
}

// Spec S6.38: Synth 2 on / off — the data swaps, the flag tells the audio thread which engine reads which source.
bool LMWSynthProcessor::setEditingLayer(bool on, juce::String& error)
{
    if (on == editingLayer())
    {
        return true;
    }
    if (on && !layer)
    {
        error = "choose a Synth 2 sound first (Sound routing > Synth 2 > Sound)";
        return false;
    }
    const bool unchanged = !soundChanged();  // the "*" (S7.7) stays as it was: the true sound is the same
    editBusy.store(true, std::memory_order_release);
    editLayer.store(on, std::memory_order_release);
    const bool ok = swapSounds(error);
    if (ok && unchanged)
    {
        recordSound();
    }
    if (!ok)
    {
        editLayer.store(!on, std::memory_order_release);
    }
    editBusy.store(false, std::memory_order_release);
    return ok;
}

bool LMWSynthProcessor::swapSounds(juce::String& error)
{
    if (!layer)
    {
        error = "no layer sound to swap with";
        return false;
    }
    const auto oldMain = mainAsLayer();
    const auto l = *layer;
    auto values = l.values;
    for (auto* param : getParameters())  // the shared ones stay as they are
    {
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
            r != nullptr && layerShared(r->paramID.toStdString()))
        {
            values[r->paramID.toStdString()] = currentText(*r);
        }
    }
    if (!applySound(juce::String::fromUTF8(l.name.c_str()), values, l.cables, error))
    {
        return false;
    }
    setLayer(oldMain);
    return true;
}

// Spec S7.14.
juce::String LMWSynthProcessor::effectOrderName(int index)
{
    juce::String s;
    for (const int e : lmw::dsp::effectOrder(index))
    {
        if (s.isNotEmpty())
        {
            s << ", ";
        }
        const auto n = lmw::dsp::effectNames[static_cast<std::size_t>(e)];
        s << juce::String(n.data(), n.size());
    }
    return s;
}

// One step: the parameter, and on the Schematic the four effect blocks take each other's places (left to right in
// the new order).
bool LMWSynthProcessor::setModular(bool on)
{
    auto* p = apvts.getParameter(lmw::param::patchModular);
    if (p == nullptr || on == modular())
    {
        return true;
    }
    const ScopedStep step(*this, on ? "Modular mode on" : "Modular mode off");
    const auto setFlag = [p, on]
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(on ? 1.0f : 0.0f);
        p->endChangeGesture();
    };
    bool ok = true;
    if (on)
    {
        lmw::dsp::UseLevels l;
        for (std::size_t n = 0; n < 3; ++n)
        {
            l.mix[n] = raw.mixVco[n]->load();
        }
        l.mix[3] = raw.mixNoise->load();
        for (std::size_t k = 0; k < 4; ++k)
        {
            l.mix2[k] = raw.mix2Level[k]->load();
        }
        l.additiveOn = raw.additiveOn->load() >= 0.5f;
        l.fm6On = raw.fm6On->load() >= 0.5f;  // S5.50
        for (const auto& c : lmw::dsp::modularCables(currentPatch(), l))
        {
            ok = requestPatch(c.in, static_cast<std::int8_t>(c.from), c.level) && ok;
        }
        setFlag();
    }
    else
    {
        setFlag();
        for (const auto in : lmw::dsp::defaultPathInputs(currentPatch()))
        {
            ok = requestPatch(in, lmw::dsp::Patch::none) && ok;
        }
    }
    return ok;
}

void LMWSynthProcessor::setEffectOrder(int index)
{
    index = std::clamp(index, 0, lmw::dsp::numEffectOrders - 1);
    auto* p = apvts.getParameter(lmw::param::effectsOrder);
    if (p == nullptr || index == effectOrder())
    {
        return;
    }
    const ScopedStep step(*this, "Effects order");
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(index)));
    p->endChangeGesture();
    namespace sc = lmw::ui::schematic;
    const auto text = schematicLayout().toStdString();
    auto layout = text.empty() ? std::optional<sc::Layout>(sc::Layout()) : sc::Layout::parse(text);
    if (!layout)
    {
        return;
    }
    std::vector<std::size_t> blocks;
    for (const int e : lmw::dsp::effectOrder(index))
    {
        const auto n = lmw::dsp::effectNames[static_cast<std::size_t>(e)];
        blocks.push_back(sc::Layout::indexOf(juce::String(n.data(), n.size()).toUpperCase().toStdString()));
    }
    layout->arrange(blocks);
    setSchematicLayout(layout->isDefault() ? juce::String() : juce::String(layout->serialize()));
}

// Spec S6.26: each input's gain is the fader that scales it in the engine (Engine.h Voice::process); 0 = no effect.
lmw::dsp::UseParams LMWSynthProcessor::useParams() const
{
    using lmw::dsp::In;
    using lmw::dsp::Out;
    lmw::dsp::UseParams u;
    const auto v = [](const std::atomic<float>* a)
    {
        return a->load(std::memory_order_relaxed);
    };
    const auto set = [&](In i, float g)
    {
        u.gain[static_cast<std::size_t>(i)] = g;
    };
    for (int n = 0; n < lmw::dsp::numVcos; ++n)
    {
        const auto k = static_cast<std::size_t>(n);
        set(lmw::dsp::vcoFmIn(n),
            v(raw.fm[k]) + modWheel() * lmw::dsp::modWheelFmSemitones);  // S3.5: the wheel adds depth
        set(lmw::dsp::vcoPmIn(n), v(raw.pm[k]));
        set(static_cast<In>(static_cast<int>(In::MixIn1) + n), v(raw.mixVco[k]));
        set(static_cast<In>(static_cast<int>(In::Mix2In1) + n), v(raw.mix2Level[k]));
    }
    set(In::Mix2In4, v(raw.mix2Level[3]));  // S5.40
    set(In::MixIn4, v(raw.mixNoise));
    set(In::Vcf1Cutoff, v(raw.vcfEnv[0]));
    set(In::Vcf2Cutoff, v(raw.vcfEnv[1]));
    set(In::FormantVowel, v(raw.formantMix));
    set(In::FormantRes, v(raw.formantMix));  // Spec S5.29: as the vowel input, nothing at Mix 0
    set(In::VcaMod, v(raw.tremolo));
    set(In::VcaVel, v(raw.vcaVelocity));
    {  // Spec S5.54: VCA 2's CV, Mod and Vel count while something is at its In
        const float at = currentPatch().isPatched(In::Vca2In) ? 1.0f : 0.0f;
        set(In::Vca2Cv, at);
        set(In::Vca2Mod, at * v(raw.vca2Tremolo));
        set(In::Vca2Vel, at * v(raw.vca2Velocity));
    }
    // Spec S5.32 (Phase 55b: out = in x CV x Level): a mini VCA's In counts while its Level is above 0; its CV while
    // In has a cable and Level is above 0 (nothing at In or Level 0: nothing to scale).
    {
        const auto& pt = currentPatch();
        for (int n = 0; n < lmw::dsp::numMvcas; ++n)
        {
            const auto k = static_cast<std::size_t>(n);
            const bool level = v(raw.mvcaLevel[k]) > 0.0f;
            set(lmw::dsp::mvcaIn(n), level ? 1.0f : 0.0f);
            set(lmw::dsp::mvcaCv(n), level && pt.isPatched(lmw::dsp::mvcaIn(n)) ? 1.0f : 0.0f);
        }
    }
    const auto pass = [&](Out o, const std::atomic<float>* mix)
    {
        u.passing[static_cast<std::size_t>(o)] = v(mix) <= 0.0f;
    };
    pass(Out::Formant, raw.formantMix);
    pass(Out::CombOut, raw.combMix);
    pass(Out::EnsembleOut, raw.ensembleMix);
    pass(Out::DelayOut, raw.delayMix);
    pass(Out::ReverbOut, raw.revMix);
    // S6.27 choice C: a VCF above the self-oscillation threshold sounds on its own (Ladder.h: feedback k = 4.4 x Res,
    // threshold 4). Its own output cabled into its input at level L takes about L off (u = x - k tanh(y4), x ~ L y4):
    // measured 2026-11-27, Res 100 % rings with a loop up to ~40 %, not at 50 %. A cable on Res may take it there.
    const auto& patch = currentPatch();
    const auto self = [&](int n, In in, In res, Out out)
    {
        return 4.4f * v(raw.resonance[static_cast<std::size_t>(n)]) - patch.level(in, out) > 4.0f ||
               patch.isPatched(res);
    };
    u.selfSounding[static_cast<std::size_t>(Out::Vcf1)] = self(0, In::Vcf1In, In::Vcf1Res, Out::Vcf1);
    u.selfSounding[static_cast<std::size_t>(Out::Vcf2)] = self(1, In::Vcf2In, In::Vcf2Res, Out::Vcf2);
    return u;
}
