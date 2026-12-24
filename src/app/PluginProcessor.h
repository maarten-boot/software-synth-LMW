// SPDX-License-Identifier: AGPL-3.0-or-later
// JUCE wrapper around lmw::dsp::Engine (Spec S3, S5). Parameters live in an
// AudioProcessorValueTreeState; IDs are dotted paths ("env1.attack") that map
// 1:1 to future 9P files (/params/env1/attack, Spec S5a.1, S10).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "ui/FaderScale.h"
#include "ui/History.h"
#include "dsp/Engine.h"
#include "dsp/Comb.h"
#include "dsp/Ensemble.h"
#include "dsp/Delay.h"
#include "dsp/Reverb.h"
#include "dsp/Load.h"
#include "dsp/SpscQueue.h"
#include "dsp/MidiParse.h"
#include "dsp/Layer.h"
#include "dsp/Sequencer.h"
#include "dsp/MidiFile.h"
#include "dsp/Drums.h"
#include "dsp/Steps.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>
#include <string>
#include <string_view>

namespace lmw::param
{  // Spec S5a.1
inline constexpr const char* voices = "voice.count";
// Spec S5.10: per VCO (index 0..2 = VCO 1..3).
inline constexpr std::array<const char*, 3> vcoWave{"vco1.wave", "vco2.wave", "vco3.wave"};
inline constexpr std::array<const char*, 3> vcoFm{"vco1.fm", "vco2.fm", "vco3.fm"};
inline constexpr std::array<const char*, 3> vcoPm{"vco1.pm", "vco2.pm", "vco3.pm"};              // Spec S5.20
inline constexpr std::array<const char*, 3> vcoShape{"vco1.shape", "vco2.shape", "vco3.shape"};  // Spec S5.28
inline constexpr std::array<const char*, 3> vcoOctave{"vco1.octave", "vco2.octave", "vco3.octave"};
inline constexpr std::array<const char*, 3> vcoTune{"vco1.tune", "vco2.tune", "vco3.tune"};
// Spec S5.48: the wave Op FM's OPERATOR settings per VCO (added last).
inline constexpr std::array<const char*, 3> vcoRatio{"vco1.ratio", "vco2.ratio", "vco3.ratio"};
inline constexpr std::array<const char*, 3> vcoFine{"vco1.fine", "vco2.fine", "vco3.fine"};
inline constexpr std::array<const char*, 3> vcoIndex{"vco1.index", "vco2.index", "vco3.index"};
inline constexpr std::array<const char*, 3> vcoFeedback{"vco1.feedback", "vco2.feedback", "vco3.feedback"};
// Spec S5.49: STEPS (added last).
inline constexpr const char* stepsOn = "steps.on";
inline constexpr const char* stepsMode = "steps.mode";
inline constexpr const char* stepsSwing = "steps.swing";
inline constexpr const char* stepsGateScale = "steps.gatescale";
inline constexpr std::array<const char*, 4> stepsTarget{"steps.target1", "steps.target2", "steps.target3",
                                                        "steps.target4"};
inline constexpr std::array<const char*, 4> stepsMute{"steps.mute1", "steps.mute2", "steps.mute3", "steps.mute4"};
inline constexpr std::array<const char*, 4> stepsTranspose{"steps.transpose1", "steps.transpose2", "steps.transpose3",
                                                           "steps.transpose4"};
inline constexpr std::array<const char*, 3> mixVco{"mix.vco1", "mix.vco2", "mix.vco3"};
inline constexpr const char* mixNoise = "mix.noise";
// Spec S5.15: NOISE module — colour of the noise, and the sample & hold random source.
inline constexpr const char* noiseColour = "noise.colour";
inline constexpr const char* noiseRate = "noise.rate";
inline constexpr const char* noiseSmooth = "noise.smooth";
// Spec S5.9, S5.11: per VCF (index 0..1 = VCF 1..2).
inline constexpr std::array<const char*, 2> vcfCutoff{"vcf1.cutoff", "vcf2.cutoff"};
inline constexpr std::array<const char*, 2> vcfRes{"vcf1.res", "vcf2.res"};
inline constexpr std::array<const char*, 2> vcfEnv{"vcf1.env", "vcf2.env"};
inline constexpr std::array<const char*, 2> vcfKey{"vcf1.key", "vcf2.key"};  // Spec S5.13
inline constexpr std::array<const char*, 2> vcfSlope{"vcf1.slope", "vcf2.slope"};
inline constexpr std::array<const char*, 2> vcfType{"vcf1.type", "vcf2.type"};
inline constexpr const char* vcfRouting = "vcf2.routing";     // Spec S5.17: Serial / Parallel
inline constexpr const char* effectsOrder = "effects.order";  // Spec S7.14: one of the 24 orders of the four effects
// Spec S5.16: FORMANT (vowel filter) after VCF 2.
inline constexpr const char* formantVowel = "formant.vowel";
inline constexpr const char* formantVoice = "formant.voice";
inline constexpr const char* formantRes = "formant.res";
inline constexpr const char* formantMix = "formant.mix";
inline constexpr const char* vcaInitial = "vca.initial";
inline constexpr const char* vcaTremolo = "vca.tremolo";    // Spec S5.12
inline constexpr const char* vcaVelocity = "vca.velocity";  // Spec S5.22
inline constexpr const char* vca2Initial = "vca2.initial";  // Spec S5.54
inline constexpr const char* vca2Tremolo = "vca2.tremolo";
inline constexpr const char* vca2Velocity = "vca2.velocity";
// Spec S5.43: per ENV Delay, Vary and the three curves (added last).
inline constexpr std::array<const char*, 4> envDelay{"env1.delay", "env2.delay", "env3.delay", "env4.delay"};
inline constexpr std::array<const char*, 4> envVary{"env1.vary", "env2.vary", "env3.vary", "env4.vary"};
inline constexpr std::array<const char*, 4> envAttackCurve{"env1.attackcurve", "env2.attackcurve", "env3.attackcurve",
                                                           "env4.attackcurve"};
inline constexpr std::array<const char*, 4> envDecayCurve{"env1.decaycurve", "env2.decaycurve", "env3.decaycurve",
                                                          "env4.decaycurve"};
inline constexpr std::array<const char*, 4> envReleaseCurve{"env1.releasecurve", "env2.releasecurve",
                                                            "env3.releasecurve", "env4.releasecurve"};
inline constexpr const char* env1Attack = "env1.attack";
inline constexpr const char* env1Decay = "env1.decay";
inline constexpr const char* env1Sustain = "env1.sustain";
inline constexpr const char* env1Release = "env1.release";
inline constexpr const char* env2Attack = "env2.attack";
inline constexpr const char* env2Decay = "env2.decay";
inline constexpr const char* env2Sustain = "env2.sustain";
inline constexpr const char* env2Release = "env2.release";
// Spec S5.53: the four envelopes' A D S R (ENV 3 and ENV 4 added last).
inline constexpr std::array<const char*, 4> envAttack{"env1.attack", "env2.attack", "env3.attack", "env4.attack"};
inline constexpr std::array<const char*, 4> envDecay{"env1.decay", "env2.decay", "env3.decay", "env4.decay"};
inline constexpr std::array<const char*, 4> envSustain{"env1.sustain", "env2.sustain", "env3.sustain", "env4.sustain"};
inline constexpr std::array<const char*, 4> envRelease{"env1.release", "env2.release", "env3.release", "env4.release"};
// Spec S5.12: LFO 1 (vibrato, normalled to the VCO FM inputs) and LFO 2 (tremolo, normalled to vca.mod).
inline constexpr const char* lfoRate = "lfo1.rate";
inline constexpr const char* lfoWave = "lfo1.wave";
inline constexpr const char* lfo2Rate = "lfo2.rate";
inline constexpr const char* lfo2Wave = "lfo2.wave";
inline constexpr const char* lfoDelay = "lfo1.delay";  // Spec S5.24: delayed vibrato
inline constexpr const char* lfo2Delay = "lfo2.delay";
inline constexpr const char* lfoShape = "lfo1.shape";  // Spec S5.28
inline constexpr const char* lfo2Shape = "lfo2.shape";
inline constexpr const char* lfoPolarity = "lfo1.polarity";  // Spec S5.30
inline constexpr const char* lfo2Polarity = "lfo2.polarity";
inline constexpr const char* gain = "out.gain";
inline constexpr const char* outPan = "out.pan";  // Spec S5.25: stereo per voice
inline constexpr const char* outSpread = "out.spread";
inline constexpr const char* glide = "keys.glide";  // Spec S6.24, S5.27
inline constexpr const char* glideMode = "keys.glidemode";
inline constexpr const char* bendRange = "keys.bendrange";
inline constexpr const char* scaleOn = "keys.scale";  // Spec S5.55
inline constexpr const char* scaleRoot = "keys.root";
inline constexpr const char* a4 = "keys.a4";
inline constexpr const char* spreadMode = "out.spreadmode";
inline constexpr std::array<const char*, 4> mix2Level{"mix2.level1", "mix2.level2", "mix2.level3",
                                                      "mix2.level4"};  // Spec S5.26, S5.40
inline constexpr std::array<const char*, 4> mix2Pan{"mix2.pan1", "mix2.pan2", "mix2.pan3", "mix2.pan4"};
inline constexpr std::array<const char*, 3> mvcaLevel{"mvca1.level", "mvca2.level", "mvca3.level"};  // Spec S5.32
inline constexpr auto scopeTime = "scope.time";                                                      // Spec S6.32
// Spec S7.4: Effects tab, reverb after the voices (and the soft limiter), before the output.
inline constexpr const char* reverbMix = "reverb.mix";
inline constexpr const char* reverbSize = "reverb.size";
inline constexpr const char* reverbDamping = "reverb.damping";
inline constexpr const char* reverbWidth = "reverb.width";
inline constexpr const char* reverbType = "reverb.type";          // Spec S7.15: Classic / Hall
inline constexpr const char* reverbPredelay = "reverb.predelay";  // Spec S7.15: 0-0.2 s
// Spec S7.6: COMB on the Effects tab.
inline constexpr const char* combFreq = "comb.freq";
inline constexpr const char* combKey = "comb.key";
inline constexpr const char* combFeedback = "comb.feedback";
inline constexpr const char* combDamping = "comb.damping";
inline constexpr const char* combMix = "comb.mix";
// Spec S7.8: DELAY on the Effects tab.
inline constexpr const char* delayTime = "delay.time";
inline constexpr const char* delayFeedback = "delay.feedback";
inline constexpr const char* delayDamping = "delay.damping";
inline constexpr const char* delaySpread = "delay.spread";
inline constexpr const char* delayMix = "delay.mix";
inline constexpr const char* ensembleDepth = "ensemble.depth";  // Spec S7.11
inline constexpr const char* ensembleRate = "ensemble.rate";
inline constexpr const char* ensembleShimmer = "ensemble.shimmer";
inline constexpr const char* ensembleMix = "ensemble.mix";
// Spec S5.33: LAYER (added last).
inline constexpr const char* layerLevel = "layer.level";
inline constexpr const char* layerTranspose = "layer.transpose";
inline constexpr const char* layerDetune = "layer.detune";
inline constexpr const char* layerMode = "layer.mode";
inline constexpr const char* layerSplit = "layer.split";
// Spec S5.34: SINES (added last).
inline constexpr std::array<const char*, 9> sinesLevel{"sines.level1", "sines.level2", "sines.level3",
                                                       "sines.level4", "sines.level5", "sines.level6",
                                                       "sines.level7", "sines.level8", "sines.level9"};
inline constexpr const char* sinesSet = "sines.set";
inline constexpr const char* sinesChain = "sines.chain";
// Spec S5.42: VCO 2 and VCO 3's own registrations and their Link ("Same as VCO 1") (added last); [0] = VCO 1 (sines.*).
inline constexpr std::array<std::array<const char*, 9>, 3> sinesLevelOf{
    {sinesLevel,
     {"sines2.level1", "sines2.level2", "sines2.level3", "sines2.level4", "sines2.level5", "sines2.level6",
      "sines2.level7", "sines2.level8", "sines2.level9"},
     {"sines3.level1", "sines3.level2", "sines3.level3", "sines3.level4", "sines3.level5", "sines3.level6",
      "sines3.level7", "sines3.level8", "sines3.level9"}}};
inline constexpr std::array<const char*, 3> sinesSetOf{sinesSet, "sines2.set", "sines3.set"};
inline constexpr std::array<const char*, 3> sinesChainOf{sinesChain, "sines2.chain", "sines3.chain"};
inline constexpr std::array<const char*, 3> sinesLink{nullptr, "sines2.link", "sines3.link"};
// Spec S5.35: SEQ (added last): per step note, gate, accent; then the settings.
inline constexpr std::array<const char*, 16> seqNote{
    "seq.note1", "seq.note2",  "seq.note3",  "seq.note4",  "seq.note5",  "seq.note6",  "seq.note7",  "seq.note8",
    "seq.note9", "seq.note10", "seq.note11", "seq.note12", "seq.note13", "seq.note14", "seq.note15", "seq.note16"};
inline constexpr std::array<const char*, 16> seqGate{
    "seq.gate1", "seq.gate2",  "seq.gate3",  "seq.gate4",  "seq.gate5",  "seq.gate6",  "seq.gate7",  "seq.gate8",
    "seq.gate9", "seq.gate10", "seq.gate11", "seq.gate12", "seq.gate13", "seq.gate14", "seq.gate15", "seq.gate16"};
inline constexpr std::array<const char*, 16> seqAccent{"seq.accent1",  "seq.accent2",  "seq.accent3",  "seq.accent4",
                                                       "seq.accent5",  "seq.accent6",  "seq.accent7",  "seq.accent8",
                                                       "seq.accent9",  "seq.accent10", "seq.accent11", "seq.accent12",
                                                       "seq.accent13", "seq.accent14", "seq.accent15", "seq.accent16"};
inline constexpr const char* seqLength = "seq.length";
inline constexpr const char* seqTempo = "seq.tempo";
inline constexpr const char* seqRate = "seq.rate";
inline constexpr const char* seqSwing = "seq.swing";
inline constexpr const char* seqGateLen = "seq.gatelength";
inline constexpr const char* seqMode = "seq.mode";
inline constexpr const char* seqHumanize = "seq.humanize";  // user 2026-11-29
// Spec S5.36: SEQ 2 (no tempo or mode of its own), the targets and Chain (added last).
inline constexpr std::array<const char*, 16> seq2Note{"seq2.note1",  "seq2.note2",  "seq2.note3",  "seq2.note4",
                                                      "seq2.note5",  "seq2.note6",  "seq2.note7",  "seq2.note8",
                                                      "seq2.note9",  "seq2.note10", "seq2.note11", "seq2.note12",
                                                      "seq2.note13", "seq2.note14", "seq2.note15", "seq2.note16"};
inline constexpr std::array<const char*, 16> seq2Gate{"seq2.gate1",  "seq2.gate2",  "seq2.gate3",  "seq2.gate4",
                                                      "seq2.gate5",  "seq2.gate6",  "seq2.gate7",  "seq2.gate8",
                                                      "seq2.gate9",  "seq2.gate10", "seq2.gate11", "seq2.gate12",
                                                      "seq2.gate13", "seq2.gate14", "seq2.gate15", "seq2.gate16"};
inline constexpr std::array<const char*, 16> seq2Accent{
    "seq2.accent1",  "seq2.accent2",  "seq2.accent3",  "seq2.accent4",  "seq2.accent5",  "seq2.accent6",
    "seq2.accent7",  "seq2.accent8",  "seq2.accent9",  "seq2.accent10", "seq2.accent11", "seq2.accent12",
    "seq2.accent13", "seq2.accent14", "seq2.accent15", "seq2.accent16"};
inline constexpr const char* seq2Length = "seq2.length";
inline constexpr const char* seq2Rate = "seq2.rate";
inline constexpr const char* seq2Swing = "seq2.swing";
inline constexpr const char* seq2GateLen = "seq2.gatelength";
inline constexpr const char* seq2Humanize = "seq2.humanize";
inline constexpr const char* seq2On = "seq2.on";
inline constexpr const char* seq2Chain = "seq2.chain";
inline constexpr const char* seqTarget = "seq.target";
inline constexpr const char* seq2Target = "seq2.target";
// Spec S5.37: PLAYER (added last).
inline constexpr const char* playerTempo = "player.tempo";
inline constexpr const char* playerLoop = "player.loop";
inline constexpr const char* playerTranspose = "player.transpose";
inline constexpr const char* playerTarget = "player.target";
// Spec S5.45: PLAYER records (added last).
inline constexpr const char* playerRecord = "player.record";  // Normal / All
inline constexpr const char* playerOverdub = "player.overdub";
inline constexpr const char* playerClick = "player.click";
inline constexpr const char* playerCountIn = "player.countin";
inline constexpr const char* playerBpm = "player.bpm";
// Spec S5.47: modular mode (added last; Off / On, not automatable).
inline constexpr const char* patchModular = "patch.modular";
// Spec S5.38: RESONATOR (added last).
inline constexpr const char* resModel = "res.model";
inline constexpr const char* resTune = "res.tune";
inline constexpr const char* resKey = "res.key";
inline constexpr const char* resDecay = "res.decay";
inline constexpr const char* resDamping = "res.damping";
inline constexpr const char* resSpread = "res.spread";
inline constexpr const char* resPosition = "res.position";
inline constexpr const char* resStrike = "res.strike";
inline constexpr const char* resHardness = "res.hardness";
inline constexpr const char* resLevel = "res.level";
// Spec S5.39: DRUMS (added last): per track 1..8 sound, tune, decay, level, pan, mute; then on, rate, swing, level.
inline constexpr std::array<const char*, 8> drumSound{"drums.sound1", "drums.sound2", "drums.sound3", "drums.sound4",
                                                      "drums.sound5", "drums.sound6", "drums.sound7", "drums.sound8"};
inline constexpr std::array<const char*, 8> drumTune{"drums.tune1", "drums.tune2", "drums.tune3", "drums.tune4",
                                                     "drums.tune5", "drums.tune6", "drums.tune7", "drums.tune8"};
inline constexpr std::array<const char*, 8> drumDecay{"drums.decay1", "drums.decay2", "drums.decay3", "drums.decay4",
                                                      "drums.decay5", "drums.decay6", "drums.decay7", "drums.decay8"};
inline constexpr std::array<const char*, 8> drumLevel{"drums.level1", "drums.level2", "drums.level3", "drums.level4",
                                                      "drums.level5", "drums.level6", "drums.level7", "drums.level8"};
inline constexpr std::array<const char*, 8> drumPan{"drums.pan1", "drums.pan2", "drums.pan3", "drums.pan4",
                                                    "drums.pan5", "drums.pan6", "drums.pan7", "drums.pan8"};
inline constexpr std::array<const char*, 8> drumMute{"drums.mute1", "drums.mute2", "drums.mute3", "drums.mute4",
                                                     "drums.mute5", "drums.mute6", "drums.mute7", "drums.mute8"};
inline constexpr const char* drumsOn = "drums.on";
inline constexpr const char* drumsRate = "drums.rate";
inline constexpr const char* drumsSwing = "drums.swing";
inline constexpr const char* drumsLevel = "drums.level";
inline constexpr const char* drumsKeyStart = "drums.keystart";  // Spec S5.41
// Spec S5.50: FM 6 (added last): On, Level, Algorithm, Feedback, the shared curves; per operator twelve settings.
inline constexpr const char* fm6On = "fm6.on";
inline constexpr const char* fm6Level = "fm6.level";
inline constexpr const char* fm6Algorithm = "fm6.algorithm";
inline constexpr const char* fm6Feedback = "fm6.feedback";
inline constexpr std::array<const char*, 3> fm6Curve{"fm6.attackcurve", "fm6.decaycurve", "fm6.releasecurve"};
inline constexpr std::array<const char*, 6> fm6Ratio{"fm6.ratio1", "fm6.ratio2", "fm6.ratio3",
                                                     "fm6.ratio4", "fm6.ratio5", "fm6.ratio6"};
inline constexpr std::array<const char*, 6> fm6Fine{"fm6.fine1", "fm6.fine2", "fm6.fine3",
                                                    "fm6.fine4", "fm6.fine5", "fm6.fine6"};
inline constexpr std::array<const char*, 6> fm6Fixed{"fm6.fixed1", "fm6.fixed2", "fm6.fixed3",
                                                     "fm6.fixed4", "fm6.fixed5", "fm6.fixed6"};
inline constexpr std::array<const char*, 6> fm6Freq{"fm6.freq1", "fm6.freq2", "fm6.freq3",
                                                    "fm6.freq4", "fm6.freq5", "fm6.freq6"};
inline constexpr std::array<const char*, 6> fm6OpLevel{"fm6.level1", "fm6.level2", "fm6.level3",
                                                       "fm6.level4", "fm6.level5", "fm6.level6"};
inline constexpr std::array<const char*, 6> fm6Delay{"fm6.delay1", "fm6.delay2", "fm6.delay3",
                                                     "fm6.delay4", "fm6.delay5", "fm6.delay6"};
inline constexpr std::array<const char*, 6> fm6Attack{"fm6.attack1", "fm6.attack2", "fm6.attack3",
                                                      "fm6.attack4", "fm6.attack5", "fm6.attack6"};
inline constexpr std::array<const char*, 6> fm6Decay{"fm6.decay1", "fm6.decay2", "fm6.decay3",
                                                     "fm6.decay4", "fm6.decay5", "fm6.decay6"};
inline constexpr std::array<const char*, 6> fm6Sustain{"fm6.sustain1", "fm6.sustain2", "fm6.sustain3",
                                                       "fm6.sustain4", "fm6.sustain5", "fm6.sustain6"};
inline constexpr std::array<const char*, 6> fm6Release{"fm6.release1", "fm6.release2", "fm6.release3",
                                                       "fm6.release4", "fm6.release5", "fm6.release6"};
inline constexpr std::array<const char*, 6> fm6Velocity{"fm6.velocity1", "fm6.velocity2", "fm6.velocity3",
                                                        "fm6.velocity4", "fm6.velocity5", "fm6.velocity6"};
inline constexpr std::array<const char*, 6> fm6KeyScale{"fm6.keyscale1", "fm6.keyscale2", "fm6.keyscale3",
                                                        "fm6.keyscale4", "fm6.keyscale5", "fm6.keyscale6"};
// Spec S5.52: the algorithm Custom — whom each operator feeds, and the feedback (added last).
inline constexpr std::array<const char*, 6> fm6Route{"fm6.route1", "fm6.route2", "fm6.route3",
                                                     "fm6.route4", "fm6.route5", "fm6.route6"};
inline constexpr const char* fm6FeedbackFrom = "fm6.feedbackfrom";
inline constexpr const char* fm6FeedbackTo = "fm6.feedbackto";
// Spec S5.44: ADDITIVE (added last): On, Level, Set, LFO rate, the shared curves, and the table, row by row
// (dsp::AddRow order) and sine 1-9.
inline constexpr const char* additiveOn = "additive.on";
inline constexpr const char* additiveLevel = "additive.level";
inline constexpr const char* additiveSet = "additive.set";
inline constexpr const char* additiveLfoRate = "additive.lforate";
inline constexpr std::array<const char*, 3> additiveCurve{"additive.attackcurve", "additive.decaycurve",
                                                          "additive.releasecurve"};
// Spec S5.44 H (Phase 78): the macros (added last)
inline constexpr const char* additiveSpread = "additive.spread";
inline constexpr const char* additiveChiff = "additive.chiff";
inline constexpr const char* additiveKeyTilt = "additive.keytilt";
inline constexpr const char* additiveVelocity = "additive.velocity";
inline constexpr const char* additiveVary = "additive.vary";
inline constexpr const char* additiveVibDepth = "additive.vibdepth";
inline constexpr const char* additiveVibDelay = "additive.vibdelay";
inline constexpr const char* additiveVibRate = "additive.vibrate";
// Spec S5.44 I (Phase 79): Breath and Fill (added last)
inline constexpr const char* additiveBreath = "additive.breath";
inline constexpr const char* additiveBreathTone = "additive.breathtone";
inline constexpr const char* additiveBreathWidth = "additive.breathwidth";
inline constexpr const char* additiveBreathAttack = "additive.breathattack";
inline constexpr const char* additiveBreathDecay = "additive.breathdecay";
inline constexpr const char* additiveBreathSustain = "additive.breathsustain";
inline constexpr const char* additiveBreathRelease = "additive.breathrelease";
inline constexpr const char* additiveFill = "additive.fill";
// Spec S5.44 O (Phase 83): Custom ratios (added last)
inline constexpr const char* additiveCustom = "additive.custom";
inline constexpr std::array<const char*, 9> additiveRatio{"additive.ratio1", "additive.ratio2", "additive.ratio3",
                                                          "additive.ratio4", "additive.ratio5", "additive.ratio6",
                                                          "additive.ratio7", "additive.ratio8", "additive.ratio9"};
inline constexpr std::array<std::array<const char*, 9>, 8> additiveTable{
    {{"additive.level1", "additive.level2", "additive.level3", "additive.level4", "additive.level5", "additive.level6",
      "additive.level7", "additive.level8", "additive.level9"},
     {"additive.delay1", "additive.delay2", "additive.delay3", "additive.delay4", "additive.delay5", "additive.delay6",
      "additive.delay7", "additive.delay8", "additive.delay9"},
     {"additive.attack1", "additive.attack2", "additive.attack3", "additive.attack4", "additive.attack5",
      "additive.attack6", "additive.attack7", "additive.attack8", "additive.attack9"},
     {"additive.decay1", "additive.decay2", "additive.decay3", "additive.decay4", "additive.decay5", "additive.decay6",
      "additive.decay7", "additive.decay8", "additive.decay9"},
     {"additive.sustain1", "additive.sustain2", "additive.sustain3", "additive.sustain4", "additive.sustain5",
      "additive.sustain6", "additive.sustain7", "additive.sustain8", "additive.sustain9"},
     {"additive.release1", "additive.release2", "additive.release3", "additive.release4", "additive.release5",
      "additive.release6", "additive.release7", "additive.release8", "additive.release9"},
     {"additive.lfodepth1", "additive.lfodepth2", "additive.lfodepth3", "additive.lfodepth4", "additive.lfodepth5",
      "additive.lfodepth6", "additive.lfodepth7", "additive.lfodepth8", "additive.lfodepth9"},
     {"additive.lfodelay1", "additive.lfodelay2", "additive.lfodelay3", "additive.lfodelay4", "additive.lfodelay5",
      "additive.lfodelay6", "additive.lfodelay7", "additive.lfodelay8", "additive.lfodelay9"}}};
}

class LMWSynthProcessor final : public juce::AudioProcessor,
                                private juce::MidiKeyboardState::Listener,
                                private juce::AudioProcessorParameter::Listener,
                                private juce::ValueTree::Listener
{
public:
    LMWSynthProcessor();
    ~LMWSynthProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;

    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;

    bool hasEditor() const override
    {
        return true;
    }

    const juce::String getName() const override
    {
        return JucePlugin_Name;
    }

    bool acceptsMidi() const override
    {
        return true;
    }

    bool producesMidi() const override
    {
        return false;
    }

    bool isMidiEffect() const override
    {
        return false;
    }

    // The reverb rings on after the last note (Spec S7.4); without it the sound stops with the notes.
    // Spec S7.6: the comb rings on too (high feedback).
    double getTailLengthSeconds() const override
    {
        // The longest tail of the effects in use. S7.15: Hall = its decay + 1 s + Pre-delay; Classic 10 s as before.
        double t = raw.ensembleMix->load() > 0.0f ? 0.05 : 0.0;
        if (raw.combMix->load() > 0.0f)
        {
            t = std::max(t, 2.0);
        }
        if (raw.delayMix->load() > 0.0f)
        {
            t = std::max(t, 10.0);
        }
        if (raw.revMix->load() > 0.0f)
        {
            t = std::max(t, raw.revType->load() >= 0.5f ? lmw::dsp::HallReverb::rt60(raw.revSize->load()) + 1.0 +
                                                              double(raw.revPredelay->load())
                                                        : 10.0);
        }
        return t;
    }

    int getNumPrograms() override
    {
        return 1;
    }

    int getCurrentProgram() override
    {
        return 0;
    }

    void setCurrentProgram(int) override {}

    // One fixed program; VST3 hosts and the Steinberg validator need it to have a name (S9.2).
    const juce::String getProgramName(int) override
    {
        return "Default";
    }

    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState& state() noexcept
    {
        return apvts;
    }

    juce::MidiKeyboardState& keyboardState() noexcept
    {
        return keyboard;
    }

    // Message thread: show notes that arrived from external MIDI on the on-screen keyboard.
    void updateKeyboardFromMidiInput();
    // Message thread: drop queued display events and clear the keyboard display (editor opened).
    void resetKeyboardDisplay();

    // Message thread (GUI, 9P): change one pin (Spec S5.4, S5.14). Lock-free. `from` = Patch::none
    // removes all pins of the input; lmw::dsp::removePin removes the pin from `from`; else it is added (a
    // cable at `level`, -1..1 on modulation inputs, S5.21) or its level set. False if the input has no room (maxPins)
    // or the queue is full.
    bool requestPatch(lmw::dsp::In input, std::int8_t from, float level = 1.0f) noexcept
    {
        auto next = guiPatch;
        if (from == lmw::dsp::Patch::none)
        {
            next.disconnect(input);
        }
        else if (!next.connect(input, static_cast<lmw::dsp::Out>(from), level))
        {
            return false;
        }
        if (!patchToAudio.push({input, from, level}))
        {
            return false;
        }
        guiPatch = next;
        ++patchSerial;
        noteChange();
        return true;
    }

    // Message thread: replace all pins (restored state, patch files, 9P). False if the queue could
    // not take every change (the GUI mirror then shows what was sent).
    bool setPatch(const lmw::dsp::Patch& p) noexcept
    {
        bool ok = true;
        for (int i = 0; i < lmw::dsp::numInputs; ++i)
        {
            const auto in = static_cast<lmw::dsp::In>(i);
            if (p.samePins(guiPatch, in))
            {
                continue;
            }
            ok = requestPatch(in, lmw::dsp::Patch::none) && ok;
            for (int k = 0; k < p.pinCount(in); ++k)
            {
                ok = requestPatch(in, p.pin(in, k).source, p.pin(in, k).level) && ok;
            }
        }
        return ok;
    }

    // Spec S7: patch files (message thread). The text holds every parameter, the cables and the notes;
    // loading sets parameters missing from the file to their default. False + error text on failure.
    juce::String patchText(const juce::String& name) const;
    // A parameter's value as text (float exact, choice by name, int) and back (choice also by index;
    // numbers clipped to the range); shared by patch files and 9P (Spec S7.1, S10.10).
    // A float reads back as `written` (the text last written to it, over 9P or in a loaded patch) while
    // that text is a number within the range that stores the current value; else as the shortest such text.
    static std::string valueText(const juce::RangedAudioParameter&, std::string_view written = {});
    std::string currentText(const juce::RangedAudioParameter&) const;             // any thread
    void rememberText(const juce::RangedAudioParameter&, std::string_view text);  // any thread
    static std::optional<float> parseValue(const juce::RangedAudioParameter&, const juce::String& text);
    static void setNormalised(juce::RangedAudioParameter&, float normalised);  // message thread
    // Spec S10.10 /info: every parameter as one JSON array, in the synth's order (id, name, kind, range,
    // default; floats with unit, centre and step where they have one). Built from createLayout().
    std::string parameterInfo() const;

    // Spec S6.17: a float parameter's fader scale (nothing for choices and whole numbers).
    struct Scale
    {
        lmw::ui::scale::Kind kind;
        std::string unit;
        float lo, hi;
        std::optional<float> centre;
    };

    std::optional<Scale> scaleOf(const std::string& id) const;

    const std::string& ninepEndpoints() const noexcept
    {
        return ninepAddress;
    }  // "unix!<path> tcp!..."

    const class NinePService* ninepService() const noexcept
    {
        return ninep.get();
    }  // Spec S12.2: in-process files

    // soundOnly (Spec S7.7, instrument presets): parameters, cables and name; the notes stay, the schematic layout
    // too unless the file has a [schematic] section (then it is restored, user 2026-11-24).
    bool loadPatchText(const juce::String& text, juce::String& error, bool soundOnly = false);
    // Spec S7.7: sets the whole sound — every parameter (`values` by id; missing: default) and the cables —
    // and the patch name; keeps notes and the schematic. Message thread.
    bool applySound(const juce::String& name, const std::map<std::string, std::string>& values,
                    const std::string& cablesText, juce::String& error, bool keepScale = false);
    // Spec S5.55 J: an instrument preset: its sound and its scale (a built-in name; "" = none) — or, with Keep scale
    // on, the user's scale, Root and A4 stay.
    bool applyInstrument(const juce::String& name, const std::map<std::string, std::string>& values,
                         const std::string& cablesText, const std::string& scaleName, juce::String& error);

    // Spec S5.55: the patch's scale (message thread); it sounds while keys.scale is On.
    const lmw::dsp::Scale& scale() const noexcept
    {
        return guiScale;
    }

    bool setScale(const lmw::dsp::Scale& s, std::string* why = nullptr);  // false: unreadable, nothing changed
    // One undo step: the scale, keys.scale On and (root 0 .. 11) keys.root.
    bool chooseScale(const lmw::dsp::Scale& s, int root, std::string* why = nullptr);
    void setScaleParameter(const char* id, float value);  // keys.scale, keys.root, keys.a4: in the parameter's units

    std::string scaleReport() const;                                    // 9P /scale, read
    std::string scaleCommand(const std::string& text);                  // 9P /scale, written: "" or what is wrong
    static const lmw::dsp::BuiltInScale* scaleNamed(std::string name);  // "maqam rast", also "rast"

    bool keepsScale() const noexcept
    {
        return keepScale;
    }

    void setKeepScale(bool on) noexcept
    {
        keepScale = on;
    }

    // Spec S7.7: "changed since": the sound (all parameter values, the cables) when the last preset or patch
    // was applied, loaded or saved, kept in the saved state; soundChanged() compares with it. Message thread.
    void recordSound()
    {
        apvts.state.setProperty(soundProp, juce::String(soundSignature()), nullptr);
    }

    bool soundChanged() const
    {
        const auto recorded = apvts.state.getProperty(soundProp).toString();
        return recorded.isNotEmpty() && recorded != juce::String(soundSignature());
    }

    std::string soundSignature() const;
    // Spec S6.14 undo / redo (message thread). The sound as keys and texts: "p:<id>" a parameter (its exact
    // normalised value), "c:<input>" its cables, "schematic", "name", "notes", "s:<property>" the preset
    // labels and the recorded sound (S7.5, S7.7). beginStep/endStep around an action make one step (they
    // nest); undo/redo put back what one step changed and nothing else.
    lmw::ui::History::State soundState() const;

    void beginStep(const std::string& name)
    {  // S6.38: a step on Synth 2 says so
        const bool mark = editingLayer() && !name.starts_with("Edit Synth 2") && !name.starts_with("Back to Synth 1");
        history.begin(mark ? "Synth 2: " + name : name, soundState());
    }

    bool endStep()
    {
        return history.end(soundState());
    }

    void renameStep(const std::string& name)
    {
        history.rename(name);
    }

    struct ScopedStep
    {  // one step for everything in a block

        ScopedStep(LMWSynthProcessor& p, const juce::String& name) : proc(p)
        {
            proc.beginStep(name.toStdString());
        }

        ~ScopedStep()
        {
            proc.endStep();
        }

        ScopedStep(const ScopedStep&) = delete;
        ScopedStep& operator=(const ScopedStep&) = delete;
        LMWSynthProcessor& proc;
    };

    bool undo();
    bool redo();
    // Spec S10.16 (Phase 107): a 9P gesture — the /params writes between begin and end are one undo step (named after
    // the first parameter), only those parameters; it ends by itself 2 s after its last write (message thread).
    void gestureBegin();
    bool gestureEnd();                                       // false: none was open
    void gestureWrite(const juce::RangedAudioParameter& r);  // before the value changes: its old value, the name
    void gestureTick();                                      // the 2 s timeout (the record timer)

    bool gestureOpen() const noexcept
    {
        return gesture.open;
    }

    std::string gestureText() const
    {
        return !gesture.open ? "none" : gesture.firstId.empty() ? "open" : "open " + gesture.firstId;
    }

    const lmw::ui::History& steps() const noexcept
    {
        return history;
    }

    // Free-text notes and the patch name, kept in the saved state and in patch files.
    juce::String notes() const
    {
        return apvts.state.getProperty(notesProp).toString();
    }

    void setNotes(const juce::String& text)
    {
        apvts.state.setProperty(notesProp, text, nullptr);
    }

    juce::String patchName() const
    {
        return apvts.state.getProperty(nameProp).toString();
    }

    void setPatchName(const juce::String& name)
    {
        apvts.state.setProperty(nameProp, name, nullptr);
    }

    // Spec S6.7: positions of the Schematic tab's blocks (Layout::serialize(); empty = default), kept in
    // the saved state and in patch files.
    juce::String schematicLayout() const
    {
        return apvts.state.getProperty(schematicProp).toString();
    }

    void setSchematicLayout(const juce::String& text)
    {
        apvts.state.setProperty(schematicProp, text, nullptr);
    }

    // Spec S7.19 S: the Synth tab's rack panel order (RackLayout::serialize(), empty: the default), a sound key
    // "rack" (undo, session recorder); the editor follows a change.
    juce::String rackLayout() const
    {
        return apvts.state.getProperty(rackProp).toString();
    }

    void setRackLayout(const juce::String& text)
    {
        apvts.state.setProperty(rackProp, text, nullptr);
    }

    std::uint32_t patchFileVersion() const noexcept
    {
        return loadedPatches;
    }  // changes on every load

    // Spec S7.5: the preset last chosen per module ("env1", "vcf2", "vco3", "comb", "delay", "reverb"): its name and
    // the values it set ("key=value;key=value", empty for Default), kept in the saved state (not in patch files; a
    // loaded patch clears them). Message thread.
    juce::String presetName(const juce::String& module) const
    {
        return apvts.state.getProperty("preset_" + module).toString();
    }

    juce::String presetValues(const juce::String& module) const
    {
        return apvts.state.getProperty("presetValues_" + module).toString();
    }

    void setPresetRecord(const juce::String& module, const juce::String& name, const juce::String& values)
    {
        apvts.state.setProperty("preset_" + module, name, nullptr);
        apvts.state.setProperty("presetValues_" + module, values, nullptr);
    }

    void clearPresetRecords()
    {
        for (int i = apvts.state.getNumProperties(); --i >= 0;)
        {
            if (const auto id = apvts.state.getPropertyName(i).toString();
                id.startsWith("preset_") || id.startsWith("presetValues_"))
            {
                apvts.state.removeProperty(id, nullptr);
            }
        }
    }

    // Spec S10.10 /serial: goes up with every change to parameters, cables, patch name, notes, schematic
    // (and the rest of the saved state). Any thread; lock-free.
    std::uint64_t changeCount() const noexcept
    {
        return changeSerial.load(std::memory_order_relaxed);
    }

    // Spec S10.10 /keys (message thread): plays or releases a note as the on-screen keyboard does
    // (velocity 1-127; it shows on the keyboard too).
    void playKey(bool on, int note, int velocity)
    {
        if (on)
        {
            keyboard.noteOn(1, note, static_cast<float>(velocity) / 127.0f);
        }
        else
        {
            keyboard.noteOff(1, note, 0.0f);
        }
    }

    // Increases with every cable change, so the editor can redraw cables changed elsewhere.
    std::uint32_t patchVersion() const noexcept
    {
        return patchSerial;
    }

    // Message thread: the patch as last requested (mirror of the engine's patch) and the latest
    // mod wheel value — for hover texts in the GUI.
    // Its VCF routing (Spec S5.17) is taken from the parameter at each call.
    // and its effects order (S7.14) too.
    const lmw::dsp::Patch& currentPatch() const noexcept
    {
        guiPatch.setRouting(vcfRouting());
        guiPatch.setEffectOrder(effectOrder());
        guiPatch.setModular(modular());
        return guiPatch;
    }

    // Spec S5.47: modular mode of the sound edited now (any thread).
    bool modular() const noexcept
    {
        return raw.patchModular->load() >= 0.5f;
    }

    // Message thread (GUI, 9P): switches modular mode as the user would, one undo step. On: the default paths that
    // carry sound now become cables first, then the flag (the sound stays the same); Off: the flag first, then the
    // cables that are exactly a default path go. False if a cable could not be sent (queue full).
    bool setModular(bool on);

    int effectOrder() const noexcept
    {  // any thread; lmw::dsp::effectOrder(index)
        return std::clamp(static_cast<int>(raw.effectsOrder->load() + 0.5f), 0, lmw::dsp::numEffectOrders - 1);
    }

    // Spec S7.14: sets effects.order as the user would (a host gesture, so it is an undo step); message thread.
    void setEffectOrder(int index);
    static juce::String effectOrderName(int index);  // "comb, ensemble, delay, reverb"

    lmw::dsp::VcfRouting vcfRouting() const noexcept
    {  // any thread
        return raw.vcfRouting->load() >= 0.5f ? lmw::dsp::VcfRouting::Parallel : lmw::dsp::VcfRouting::Serial;
    }

    float modWheel() const noexcept
    {
        return modWheelValue.load(std::memory_order_relaxed);
    }

    // Spec S6.26: the input gains (faders) and the units passing their input unchanged, for unitUse().
    lmw::dsp::UseParams useParams() const;

    // Spec S6.28: the load meter — CPU share of each block (smoothed, 5 s peak), overruns, voices playing; the
    // standalone sets the audio device's xrun count; memoryMB is filled by the caller (lmw::app::residentMemoryMB).
    lmw::dsp::LoadInfo loadInfo() const noexcept
    {
        lmw::dsp::LoadInfo l;
        l.cpu = loadMeter.current();
        l.peak = loadMeter.highest();
        l.voices = voicesPlaying.load(std::memory_order_relaxed);
        l.overruns = loadMeter.overruns();
        l.xruns = static_cast<std::uint32_t>(std::max(0, deviceXruns.load(std::memory_order_relaxed)));
        const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;  // Spec S5.31
        l.limitOut = outLimit.worst(now);
        l.limitMain = mainLimit.worst(now);
        return l;
    }

    // Spec S5.31: the limiter lamps — lit (working now or within 0.3 s) and the most taken off in the last second.
    struct Lamp
    {
        bool lit = false;
        float db = 0.0f;
    };

    Lamp outLamp() const noexcept
    {
        const double t = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        return {outLimit.lit(t), outLimit.worst(t)};
    }

    Lamp mainLamp() const noexcept
    {
        const double t = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        return {mainLimit.lit(t), mainLimit.worst(t)};
    }

    bool loadWarning() const noexcept
    {
        return loadMeter.warning(juce::Time::getMillisecondCounterHiRes() / 1000.0);
    }

    void setDeviceXruns(int n) noexcept
    {
        deviceXruns.store(n, std::memory_order_relaxed);
    }

    // Spec S6.32: the oscilloscope — on / off (the editor's setting; off while no editor is open) and its buffer.
    void setScopeOn(bool on) noexcept
    {
        scopeOn.store(on, std::memory_order_relaxed);
    }

    bool isScopeOn() const noexcept
    {
        return scopeOn.load(std::memory_order_relaxed);
    }

    const lmw::dsp::ScopeBuffer& scopeBuffer() const noexcept
    {
        return *scope;
    }

    // Spec S6.24: the bend wheel's position (-1 .. +1) as last set by MIDI or the on-screen wheel; the on-screen
    // wheels (and 9P /keys bend / mod) ask for a position here, applied at the start of the next block.
    float pitchBend() const noexcept
    {
        return bendValue.load(std::memory_order_relaxed);
    }

    void requestWheels(std::optional<float> bend, std::optional<float> mod) noexcept
    {
        if (bend)
        {
            bendRequest.store(std::clamp(*bend, -1.0f, 1.0f), std::memory_order_relaxed);
        }
        if (mod)
        {
            modRequest.store(std::clamp(*mod, 0.0f, 1.0f), std::memory_order_relaxed);
        }
    }

    double bendRangeSemitones() const noexcept;

    // Spec S5.33 (Phase 60): LAYER — a second sound under the main one (message thread). The sound: every synth
    // parameter as text (missing: default) and the cables; none = Off. Kept in the saved state (layerProp), in patch
    // files ([layer]) and in undo ("layer"). setLayer replaces it (no undo step of its own: callers make one).
    struct LayerSound
    {
        std::string name;
        std::map<std::string, std::string> values;  // parameter id -> value text (as in patch files)
        std::string cables;                         // cable text (PatchText.h)
    };

    const std::optional<LayerSound>& layerSound() const noexcept
    {
        return layer;
    }

    void setLayer(std::optional<LayerSound> s);
    // A built-in instrument preset or one of the user's (by name, case ignored); a patch file's text; the main sound.
    bool setLayerPreset(const juce::String& name, juce::String& error);
    bool setLayerFile(const juce::String& text, juce::String& error);
    LayerSound mainAsLayer() const;
    // Swap: the main sound becomes the layer and the layer the main sound; the shared parameters (effects, LAYER,
    // glide, bend range, scope) stay. False (and nothing changes) without a layer.
    bool swapLayer(juce::String& error);

    // Spec S6.38: Synth 2 — the LAYER sound edited in the normal views. On: the sounds swap places in the data (the
    // parameters and cables then hold the layer sound) while each engine keeps playing its own sound: the main engine
    // reads the layer values and cables, the layer engine the parameters, so Level, Transpose, Detune and the split /
    // channel side stay with the sound and nothing changes in what you hear. Off swaps back. False without a layer.
    // The saved state and patch files are written in the true order (the main sound first) while it is on.
    bool editingLayer() const noexcept
    {
        return editLayer.load(std::memory_order_acquire);
    }

    bool setEditingLayer(bool on, juce::String& error);

    void setEditingFlag(bool on) noexcept
    {
        editLayer.store(on, std::memory_order_release);
    }  // undo: data comes with it

    static bool layerShared(std::string_view id);  // not part of a layer sound (stay with the main one)
    static std::string layerToText(const std::optional<LayerSound>&);
    static std::optional<LayerSound> layerFromText(std::string_view text);

    lmw::dsp::LayerMode layerMode() const noexcept
    {
        return static_cast<lmw::dsp::LayerMode>(std::clamp(static_cast<int>(raw.layerMode->load() + 0.5f), 0, 3));
    }

    int layerSplitNote() const noexcept
    {
        return lmw::dsp::layerSplitLowest + static_cast<int>(raw.layerSplit->load() + 0.5f);
    }

    std::uint32_t layerVersion() const noexcept
    {
        return layerSerial;
    }  // changes with every new layer sound

    // Spec S5.35 (Phase 62): SEQ transport (any thread): Run on / off; the step playing (-1 stopped); the tempo it
    // runs at (the host's in a DAW, else seq.tempo).
    void setSeqRunning(bool on) noexcept
    {
        seqRun.store(on, std::memory_order_relaxed);
    }

    bool seqRunning() const noexcept
    {
        return seqRun.load(std::memory_order_relaxed);
    }

    // Spec S5.41: DRUMS' own Run (not stored). On: switches drums.on on as well (message thread); with Key start (and
    // no host clock) Run arms: the first note played starts the drums. drumsState: 0 stopped, 1 armed, 2 running.
    void setDrumsRunning(bool on);

    bool drumsRunning() const noexcept
    {
        return drumRun.load(std::memory_order_relaxed);
    }

    int drumsState() const noexcept
    {
        return !drumsRunning() ? 0 : drumArmed.load(std::memory_order_relaxed) ? 1 : 2;
    }

    int seqStep(int which = 0) const noexcept
    {
        return (which == 1 ? seqShownStep2 : seqShownStep).load(std::memory_order_relaxed);
    }

    // Spec S5.49 (Phase 101): STEPS. Its own Run (not stored; also SEQ's Run when steps.on); the pattern (message
    // thread; kept in the state, the patch file's [steps], undo); the step each track plays (-1 none).
    void setStepsRunning(bool on)
    {  // message thread; Run disarms only in Mode Key (104-A / H)
        stepsRun.store(on, std::memory_order_relaxed);
        if (on && stepsArm >= 0 && stepsKeyModeLocked())
        {
            setStepsArmed(-1, -1);
        }
    }

    bool stepsRunning() const noexcept
    {
        return stepsRun.load(std::memory_order_relaxed);
    }

    bool stepsPlaying() const noexcept
    {
        return stepsNow.load(std::memory_order_relaxed);
    }

    int stepsStep(int track) const noexcept
    {
        return stepsShown[static_cast<std::size_t>(std::clamp(track, 0, 3))].load(std::memory_order_relaxed);
    }

    const lmw::dsp::StepsPattern& stepsPattern() const noexcept
    {
        return stepsPat;
    }

    void setStepsPattern(const lmw::dsp::StepsPattern& p);

    std::uint32_t stepsVersion() const noexcept
    {
        return stepsSerial;
    }  // Phase 102: the tab redraws on a change

    // Phase 102 (S5.49 102-D): the last key played (keyboard on screen, QWERTY, MIDI; not SEQ / STEPS / PLAYER):
    // (count << 8) | note, so the Steps tab's note fields take it (message thread, from stepsKeys).
    std::uint32_t lastPlayedKey() const noexcept
    {
        return playedKey;
    }

    // Phase 103 (S5.49 103-A … F): step record (message thread). An armed track (-1 none) takes the played keys: a
    // step (a chord: every key until all are up) inserted after step `recordAfter` (-1: at the start) at the new-step
    // duration; Rest, Tie and Back while armed; Run (or a note while STEPS plays) disarms. Each one undo step.
    int stepsArmed() const noexcept
    {
        return stepsArm;
    }

    void setStepsArmed(int track, int after);

    int stepsRecordAfter() const noexcept
    {
        return stepsAfter;
    }

    void setStepsRecordAfter(int after);

    void setStepsNewDuration(int base, int kind) noexcept
    {
        stepsNewBase = base;
        stepsNewKind = kind;
    }

    bool stepsRecordRest();
    bool stepsRecordTie();
    bool stepsRecordBack();
    void drainStepsKeys();  // the played keys (timer; 9P before a read)

    // Phase 104 (S5.49 104-A … J): live record — armed while STEPS plays, each played key goes to the nearest step of
    // the armed track (stamped in the audio thread); erase while held makes each step passed a rest; one undo step per
    // take (until Stop or disarm). Not in Mode Key (the keys transpose: arming is refused, Run disarms).
    bool stepsLiveRecording() const noexcept
    {
        return stepsArm >= 0 && stepsPlaying();
    }

    void setStepsErase(bool on) noexcept
    {
        stepsEraseAudio.store(on && stepsArm >= 0, std::memory_order_relaxed);
    }

    bool stepsErasing() const noexcept
    {
        return stepsEraseAudio.load(std::memory_order_relaxed);
    }

    bool stepsKeyModeLocked() const noexcept;
    // Key mode of SEQ or of STEPS: the played keys transpose (and start) the sequencer instead of sounding.
    bool keysTranspose() const noexcept;
    // Spec S5.37 (Phase 63): PLAYER — a MIDI file played on the synth (message thread, but the atomics).
    bool loadPlayerFile(const juce::File& f, juce::String& error);
    void unloadPlayer();

    const lmw::dsp::MidiSong* playerSong() const noexcept
    {
        return song.get();
    }

    juce::String playerFilePath() const
    {
        return apvts.state.getProperty(playerProp).toString();
    }

    juce::String playerName() const
    {
        if (!song)
        {
            return {};
        }
        return unsavedTake ? juce::String("take (not saved)")
                           : juce::File(playerFilePath()).getFileNameWithoutExtension();
    }

    void setPlayerPlaying(bool on) noexcept
    {
        playerWanted.store(on && song != nullptr && !playerOff(), std::memory_order_relaxed);
    }

    bool playerPlaying() const noexcept
    {
        return playerWanted.load(std::memory_order_relaxed);
    }

    double playerPosition() const noexcept
    {
        return playerPos.load(std::memory_order_relaxed);
    }

    void playerSeek(double seconds) noexcept
    {
        playerSeekTo.store(std::max(0.0, seconds), std::memory_order_relaxed);
    }
    // Spec S5.45 (Phase 87): PLAYER records (message thread, but the state and time). Rec arms (Count-in, Overdub as
    // set); Stop ends the take, which becomes the PLAYER's song, not saved (kept in the state and, against a crash, in
    // a recovery file) until Save take.
    enum class RecState
    {
        Off = 0,
        CountIn = 1,
        Armed = 2,
        Recording = 3
    };

    void startRecording() noexcept
    {
        if (!playerOff())
        {
            recRequest.store(1, std::memory_order_relaxed);
        }
    }

    void stopRecording() noexcept
    {
        recRequest.store(2, std::memory_order_relaxed);
    }

    RecState recordState() const noexcept
    {
        return static_cast<RecState>(recShown.load(std::memory_order_relaxed));
    }

    double recordTime() const noexcept
    {
        return recTimeShown.load(std::memory_order_relaxed);
    }

    bool takeUnsaved() const noexcept
    {
        return unsavedTake;
    }

    bool saveTake(const juce::File& f, juce::String& error);
    bool quantiseTake(int division);                   // 8, 16 or 32; false without a song
    bool setTakeBytes(const std::string& bytes);       // a take from MIDI file bytes (state, undo, recovery)
    std::string takeBytes() const;                     // the unsaved take as a MIDI file, else empty
    static juce::File recoveryFolder();                // <config folder>/recovery
    static std::vector<juce::File> recoveryOrphans();  // the takes left by a program that is gone, newest first
    bool recoverTake(const juce::File& f, juce::String& error);
    void drainRecording();  // the recorded events into the take (message thread, timer)

    std::uint32_t playerVersion() const noexcept
    {
        return playerSerial;
    }

    // Spec S5.39 (Phase 65): DRUMS — the pattern (message thread; the audio thread reads a copy), the step each track
    // is at (-1 stopped).
    const lmw::dsp::DrumPattern& drumPattern() const noexcept
    {
        return drums;
    }

    void setDrumPattern(const lmw::dsp::DrumPattern& p);

    int drumStep(int track) const noexcept
    {
        return drumShown[static_cast<std::size_t>(track)].load(std::memory_order_relaxed);
    }

    std::uint32_t drumVersion() const noexcept
    {
        return drumSerial;
    }

    bool seq2Chained() const noexcept
    {
        return raw.seq2On->load() >= 0.5f && raw.seq2Chain->load() >= 0.5f;
    }  // S5.36

    bool seqHostClock() const noexcept
    {
        return seqFromHost.load(std::memory_order_relaxed);
    }

    lmw::dsp::SeqMode seqMode() const noexcept
    {
        return raw.seqMode->load() >= 0.5f ? lmw::dsp::SeqMode::Key : lmw::dsp::SeqMode::Free;
    }

    // Spec S7.19 (Phase 92): the session recorder (standalone; nullptr in a plugin). The audio thread sends the notes,
    // SEQ / SEQ 2 steps and DRUMS hits played (popSessionNote) while recording, and plays replayed ones
    // (pushSessionNote) when due; while a replay runs (hold) SEQ and DRUMS do not run their own clocks. PLAYER is off
    // while the recorder is on or replays.
    struct SessNote
    {
        enum Kind : unsigned char
        {
            Midi,
            Seq,
            Hit,
            AllOff
        } kind = Midi;

        double ms = 0.0;         // Time::getMillisecondCounterHiRes: when played (recorded) or due (replayed)
        unsigned char size = 0;  // Midi: 1 .. 3 bytes
        std::array<unsigned char, 3> midi{};
        int part = 0;            // Seq: 0 SEQ, 1 SEQ 2; Hit: the track
        unsigned char step = 0;  // Seq: 0 on, 1 off, 2 cv
        unsigned char note = 0;
        float velocity = 0.0f, pitch = 0.0f, gate = 0.0f, accent = 0.0f;
    };

    class SessionRecorder* session() noexcept
    {
        return sessionRec.get();
    }

    bool popSessionNote(SessNote& n) noexcept
    {
        return sessFromAudio.pop(n);
    }

    bool pushSessionNote(const SessNote& n) noexcept
    {
        return sessToAudio.push(n);
    }

    void setSessionFlags(bool record, bool hold, bool playerIsOff) noexcept
    {
        sessRecord.store(record, std::memory_order_relaxed);
        sessHold.store(hold, std::memory_order_relaxed);
        sessPlayerOff.store(playerIsOff, std::memory_order_relaxed);
        if (playerIsOff)
        {
            playerWanted.store(false, std::memory_order_relaxed);
            recRequest.store(2, std::memory_order_relaxed);
        }
    }

    bool playerOff() const noexcept
    {
        return sessPlayerOff.load(std::memory_order_relaxed);
    }

    // Puts back keys of soundState() as undo does (S6.14), not as steps of their own. Message thread.
    void applySoundKeys(const lmw::ui::History::State& changes);
    // Spec S7.19: the editor's view lines (tab, edit, scroll) and how to apply one; set by the editor while it is open.
    std::function<std::string()> sessionViewText;
    std::function<void(const std::string&)> sessionApplyView;

private:
    // What a float's NormalisableRange does not keep (for /info): the unit its text shows ("%" = value x 100,
    // "dB" = 20 log10 value, otherwise the value itself), the default as given, and the skew centre.
    struct FloatInfo
    {
        std::string unit;
        float def = 0.0f;
        std::optional<float> centre;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout(std::map<std::string, FloatInfo>& info);
    struct RawParams;
    void pullParameters(lmw::dsp::Engine& e, const RawParams& r, bool isLayer) noexcept;
    static void bindRaw(RawParams& r, const std::function<std::atomic<float>*(const char*)>& get);
    void renderLayer(float* left, float* right, int n) noexcept;  // Spec S5.33: added in
    lmw::dsp::SeqSettings seqSettings(int which) const noexcept;  // Spec S5.35, S5.36 (1 = SEQ 2)
    void runSequencer(int n) noexcept;                            // fills seqEvents for this block
    void runSteps(int n) noexcept;                                // Spec S5.49: STEPS' events, merged into seqEvents
    void runPlayer(int n) noexcept;                               // Spec S5.37: adds the PLAYER's notes to seqEvents
    void mergeSeqEvents(const lmw::dsp::SeqEvent* more, int count) noexcept;
    void runDrums(float* left, float* right, int n) noexcept;     // Spec S5.39: after the synth, before the effects
    void drumHit(int offset, int note, float velocity) noexcept;  // a General MIDI drum note (channel 10)
    void applyBend() noexcept;                                    // both engines (S5.33: the layer's detune)
    void pushLayerToAudio();                                      // message thread
    void handleMidi(const juce::uint8* data, int size) noexcept;
    void applyNoteEvent(const lmw::dsp::NoteEvent&, bool fromSeq = false) noexcept;
    void applySeqEvent(const lmw::dsp::SeqEvent&) noexcept;                              // Spec S5.35
    void applyNoteEvent(const lmw::dsp::NoteEvent&, bool fromSeq, int target) noexcept;  // S5.36: target 0 / 1 / 2
    // Spec S7.4, S7.6: the effects after the synth (in place on the output), per sample in the order
    // COMB, REVERB, main; their inputs follow the patch (effect ports). Audio thread.
    void processEffects(float* left, float* right, int n) noexcept;

    struct Stereo
    {
        float l = 0.0f, r = 0.0f;
    };

    Stereo combSample(Stereo in) noexcept;
    Stereo delaySample(Stereo in) noexcept;     // Spec S7.8
    Stereo ensembleSample(Stereo in) noexcept;  // Spec S7.11
    Stereo reverbSample(Stereo in, bool stereo) noexcept;
    Stereo predelay(Stereo in) noexcept;  // Spec S7.15
    juce::Reverb::Parameters reverbParameters() const noexcept;

    // MidiKeyboardState::Listener — called on the message thread by on-screen / QWERTY keys.
    void handleNoteOn(juce::MidiKeyboardState*, int channel, int note, float velocity) override;
    void handleNoteOff(juce::MidiKeyboardState*, int channel, int note, float velocity) override;

    // /serial: parameter changes (any thread, also the audio thread for host automation) and changes of
    // the state tree (notes, name, schematic, restored state; message thread).
    void noteChange() noexcept
    {
        changeSerial.fetch_add(1, std::memory_order_relaxed);
    }

    void parameterValueChanged(int, float) override
    {
        noteChange();
    }

    // Spec S6.14: a gesture (a fader drag from press to release, a typed value, a choice; setNormalised)
    // is one step; inside a larger step it joins that one. Not while an undo or redo is applied.
    void parameterGestureChanged(int index, bool starting) override;

    // JUCE copies parameter values into the state tree on a timer (PARAM "value"): already counted by
    // parameterValueChanged, and later, so /serial would tick again on its own after a write.
    void valueTreePropertyChanged(juce::ValueTree& t, const juce::Identifier& id) override
    {
        if (!(t.hasType("PARAM") && id == juce::Identifier("value")))
        {
            noteChange();
        }
    }

    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override
    {
        noteChange();
    }

    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override
    {
        noteChange();
    }

    void valueTreeRedirected(juce::ValueTree&) override
    {
        noteChange();
    }

    std::atomic<std::uint64_t> changeSerial{0};
    mutable std::mutex writtenMutex;                  // guards writtenTexts (9P thread and message thread)
    std::map<std::string, std::string> writtenTexts;  // paramID -> float text last written (S10.10)

    std::map<std::string, FloatInfo> floatInfo;  // filled by createLayout(); declared before apvts
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboard;  // on-screen + computer keyboard input
    lmw::dsp::Engine engine;
    lmw::dsp::LoadMeter loadMeter;             // Spec S6.28
    lmw::dsp::LimitMeter outLimit, mainLimit;  // Spec S5.31: the limiter lamps
    float mainPeak = 0.0f;                     // into MAIN's limiter this block (audio thread)
    std::atomic<int> voicesPlaying{0}, deviceXruns{0};
    std::unique_ptr<lmw::dsp::ScopeBuffer> scope = std::make_unique<lmw::dsp::ScopeBuffer>();  // Spec S6.32
    std::atomic<bool> scopeOn{false};

    // Spec S10.2: no locks on the audio thread. Keyboard notes go GUI -> audio, external MIDI
    // notes go audio -> GUI (display only), each through its own lock-free SPSC queue.
    lmw::dsp::SpscQueue<lmw::dsp::NoteEvent, 256> guiToAudio;
    lmw::dsp::SpscQueue<lmw::dsp::NoteEvent, 256> audioToGui;
    lmw::dsp::SpscQueue<lmw::dsp::PatchCommand, 256> patchToAudio;  // a whole patch: 26 x (1 + 4)
    inline static const juce::Identifier notesProp{"notes"}, nameProp{"patchName"}, schematicProp{"schematicLayout"},
        rackProp{"uiLayout"},                   // Spec S6.5 (the editor's kLayoutProp)
        soundProp{"soundRecorded"};             // Spec S7.7
    std::uint32_t loadedPatches = 0;            // message thread only
    std::unique_ptr<class NinePService> ninep;  // Spec S10: 9P server (started in the constructor)
    std::string ninepAddress;
    lmw::ui::History history;  // Spec S6.14, message thread
    bool applyingHistory = false;
    mutable lmw::dsp::Patch guiPatch;        // message thread only (routing refreshed by currentPatch())
    std::uint32_t patchSerial = 0;           // message thread only
    std::atomic<float> modWheelValue{0.0f};  // written by the audio thread
    std::atomic<float> bendValue{0.0f};      // S6.24: -1 .. +1, written by the audio thread
    std::atomic<float> bendRequest{std::numeric_limits<float>::quiet_NaN()},
        modRequest{std::numeric_limits<float>::quiet_NaN()};  // from the GUI
    bool applyingMidiInput = false;                           // message thread only: don't echo displayed notes back

    // Spec S3.4: was a fixed 2 semitones; since S6.24 the parameter keys.bendrange (bendRangeSemitones()).

    struct RawParams
    {  // atomics owned by apvts, read on the audio thread
        std::atomic<float>*voices{}, *mixNoise{}, *vcaInitial{}, *e1a{}, *e1d{}, *e1s{}, *e1r{}, *e2a{}, *e2d{}, *e2s{},
            *e2r{}, *lfoRate{}, *lfoWave{}, *gain{}, *lfo2Rate{}, *lfo2Wave{}, *lfoDelay{}, *lfo2Delay{}, *lfoShape{},
            *lfo2Shape{}, *lfoPolarity{}, *lfo2Polarity{}, *outPan{}, *outSpread{}, *spreadMode{}, *glide{},
            *glideMode{}, *bendRange{}, *scaleOn{}, *scaleRoot{}, *a4{}, *tremolo{}, *vcaVelocity{}, *revType{},
            *revPredelay{}, *revMix{}, *revSize{}, *revDamping{}, *revWidth{}, *noiseColour{}, *noiseRate{},
            *noiseSmooth{}, *combFreq{}, *combKey{}, *combFeedback{}, *combDamping{}, *combMix{}, *delayTime{},
            *delayFeedback{}, *delayDamping{}, *delaySpread{}, *delayMix{}, *ensembleDepth{}, *ensembleRate{},
            *ensembleShimmer{}, *ensembleMix{}, *formantVowel{}, *formantVoice{}, *formantRes{}, *formantMix{},
            *vcfRouting{}, *effectsOrder{}, *layerLevel{}, *layerTranspose{}, *layerDetune{}, *layerMode{},
            *layerSplit{},               // Spec S5.33
            *sinesSet{}, *sinesChain{},  // Spec S5.34
            *seqLength{}, *seqTempo{}, *seqRate{}, *seqSwing{}, *seqGateLen{}, *seqMode{},
            *seqHumanize{},  // Spec S5.35
            *seq2Length{}, *seq2Rate{}, *seq2Swing{}, *seq2GateLen{}, *seq2Humanize{}, *seq2On{},
            *seq2Chain{},  // S5.36
            *seqTarget{}, *seq2Target{}, *playerTempo{}, *playerLoop{}, *playerTranspose{},
            *playerTarget{},  // Spec S5.37
            *resModel{}, *resTune{}, *resKey{}, *resDecay{}, *resDamping{}, *resSpread{}, *resPosition{}, *resStrike{},
            *resHardness{}, *resLevel{},                                               // Spec S5.38
            *drumsOn{}, *drumsRate{}, *drumsSwing{}, *drumsLevel{}, *drumsKeyStart{};  // Spec S5.39, S5.41
        std::array<std::atomic<float>*, 8> drumSound{}, drumTune{}, drumDecay{}, drumLevel{}, drumPan{}, drumMute{};
        std::array<std::atomic<float>*, 9> sinesLevel{};
        std::array<std::array<std::atomic<float>*, 9>, 2> sinesLevelX{};  // Spec S5.42: VCO 2, VCO 3
        std::array<std::atomic<float>*, 2> env34Attack{}, env34Decay{}, env34Sustain{}, env34Release{};  // S5.53
        std::array<std::atomic<float>*, 4> envDelay{}, envVary{}, envAttackCurve{}, envDecayCurve{},
            envReleaseCurve{};                                                                  // S5.43
        std::atomic<float>*additiveOn{}, *additiveLevel{}, *additiveSet{}, *additiveLfoRate{};  // Spec S5.44
        std::array<std::atomic<float>*, 3> additiveCurve{};
        std::atomic<float>*additiveSpread{}, *additiveChiff{}, *additiveKeyTilt{}, *additiveVelocity{}, *additiveVary{},
            *additiveVibDepth{}, *additiveVibDelay{}, *additiveVibRate{};  // S5.44 H
        std::atomic<float>*additiveBreath{}, *additiveBreathTone{}, *additiveBreathWidth{}, *additiveBreathAttack{},
            *additiveBreathDecay{}, *additiveBreathSustain{}, *additiveBreathRelease{}, *additiveFill{};      // S5.44 I
        std::atomic<float>* additiveCustom{};                                                                 // S5.44 O
        std::atomic<float>*playerRecord{}, *playerOverdub{}, *playerClick{}, *playerCountIn{}, *playerBpm{};  // S5.45
        std::atomic<float>* patchModular{};                                                                   // S5.47
        std::array<std::atomic<float>*, 9> additiveRatio{};
        std::atomic<float>*fm6On{}, *fm6Level{}, *fm6Algorithm{}, *fm6Feedback{};  // Spec S5.50
        std::array<std::atomic<float>*, 3> fm6Curve{};
        std::array<std::atomic<float>*, 6> fm6Ratio{}, fm6Fine{}, fm6Fixed{}, fm6Freq{}, fm6OpLevel{}, fm6Delay{},
            fm6Attack{}, fm6Decay{}, fm6Sustain{}, fm6Release{}, fm6Velocity{}, fm6KeyScale{}, fm6Route{};
        std::atomic<float>*fm6FeedbackFrom{}, *fm6FeedbackTo{};  // Spec S5.52
        std::array<std::array<std::atomic<float>*, 9>, 8> additiveTable{};
        std::array<std::atomic<float>*, 2> sinesSetX{}, sinesChainX{}, sinesLinkX{};
        std::array<std::atomic<float>*, 16> seqNote{}, seqGate{}, seqAccent{};
        std::array<std::atomic<float>*, 16> seq2Note{}, seq2Gate{}, seq2Accent{};  // Spec S5.36
        std::array<std::atomic<float>*, 2> cutoff{}, resonance{}, vcfEnv{}, vcfKey{}, vcfSlope{}, vcfType{};
        std::array<std::atomic<float>*, 4> mix2Level{}, mix2Pan{};          // Spec S5.26, S5.40
        std::atomic<float>*vca2Initial{}, *vca2Tremolo{}, *vca2Velocity{};  // Spec S5.54
        std::array<std::atomic<float>*, 3> mvcaLevel{};                     // Spec S5.32
        std::array<std::atomic<float>*, 3> wave{}, fm{}, pm{}, octave{}, tune{}, mixVco{}, shape{};
        std::array<std::atomic<float>*, 3> opRatio{}, opFine{}, opIndex{}, opFeedback{};  // Spec S5.48
        std::atomic<float>*stepsOn{}, *stepsMode{}, *stepsSwing{}, *stepsGateScale{};     // Spec S5.49
        std::array<std::atomic<float>*, 4> stepsTarget{}, stepsMute{}, stepsTranspose{};
    } raw;

    // Spec S5.33: LAYER. Its sound's values (plain, as getRawParameterValue gives) in layerValues, read through
    // layerRaw like raw; its cables through their own queue. layerOn: a sound is chosen (else not run at all).
    std::optional<LayerSound> layer;       // message thread
    bool swapSounds(juce::String& error);  // the data part of swapLayer (S6.38 too)
    std::atomic<bool> editLayer{false};    // S6.38: Synth 2 being edited (engines read swapped sources)
    std::atomic<bool> editBusy{false};     // S6.38: a swap under way: the audio thread keeps its values
    std::uint32_t layerSerial = 0;
    inline static const juce::Identifier layerProp{"layerSound"};
    lmw::dsp::Engine layerEngine;
    std::unique_ptr<std::atomic<float>[]> layerValues;
    RawParams layerRaw;
    std::map<std::string, int> paramIndex;  // parameter id -> index in getParameters()
    std::atomic<bool> layerOn{false};
    bool layerWasOn = false;  // audio thread
    lmw::dsp::SpscQueue<lmw::dsp::PatchCommand, 256> layerPatchToAudio;
    lmw::dsp::Patch layerGuiPatch;            // message thread
    lmw::dsp::LayerRouter layerRouter;        // audio thread
    std::vector<float> layerBufL, layerBufR;  // sized in prepareToPlay
    juce::SmoothedValue<float> layerLevelSmooth;

    // Spec S5.35: SEQ (audio thread, but the atomics). Its events for the block, merged with the MIDI in processBlock.
    lmw::dsp::Sequencer sequencer;
    std::array<lmw::dsp::SeqEvent, 256> seqEvents{};
    int seqEventCount = 0;
    std::atomic<bool> seqRun{false}, seqFromHost{false};
    std::atomic<bool> drumRun{false}, drumArmed{false};  // Spec S5.41
    int drumKeyAt = -1;                                  // S5.41: this block's first played note (Key start), -1 none
    double seqBlockBeat = 0.0;                           // S5.41: SEQ's beat at the block start (DRUMS join its bar)
    std::atomic<int> seqShownStep{-1}, seqShownStep2{-1};
    lmw::dsp::Sequencer sequencer2;  // Spec S5.36: SEQ 2 (side by side; chained, SEQ 1 plays both)
    std::array<lmw::dsp::SeqEvent, 256> seqEvents2{};
    int seqEventCount2 = 0;
    bool hostClockNow = false, hostPlayingNow = false;  // this block (runSequencer), also for the PLAYER and DRUMS
    double hostBpmNow = 120.0, hostBeatNow = -1.0;
    // Spec S5.37: PLAYER. The song is owned here (message thread); the audio thread reads songForAudio. The one before
    // is kept until the next load (the audio thread has long left it by then); playerGeneration tells it to start over.
    std::unique_ptr<lmw::dsp::MidiSong> song, retiredSong;
    std::atomic<const lmw::dsp::MidiSong*> songForAudio{nullptr};
    std::atomic<std::uint32_t> playerGeneration{0};
    std::uint32_t playerSeenGeneration = 0, playerSerial = 0;
    lmw::dsp::MidiPlayer player;
    std::atomic<bool> playerWanted{false};
    std::atomic<double> playerPos{0.0}, playerSeekTo{-1.0};
    std::array<lmw::dsp::SeqEvent, 512> playerEvents{};
    double playerBlockStart = 0.0;  // S5.45: the player's position at this block's start

    // Spec S5.45: recording. The audio thread times the events (takeClock) and sends them (recToGui); the message
    // thread builds the take (recBuffer, on top of overdubBase for Overdub) and keeps the recovery file.
    struct RecMsg
    {
        enum Kind : unsigned char
        {
            Event,
            Start,
            Stop
        } kind = Event;

        lmw::dsp::MidiNote ev{};
        double end = 0.0;
        bool overdub = false;
    };

    lmw::dsp::SpscQueue<RecMsg, 4096> recToGui;
    lmw::dsp::TakeClock takeClock;
    lmw::dsp::Click click;
    std::atomic<int> recRequest{0}, recShown{0};  // 1 start, 2 stop; the RecState
    std::atomic<double> recTimeShown{0.0};
    bool recOverdub = false, recAll = false;  // audio thread: this recording's settings
    std::vector<lmw::dsp::MidiNote> recBuffer;
    lmw::dsp::MidiSong overdubBase;
    bool recBase = false, recDirty = false, unsavedTake = false;
    double recLastWrite = 0.0;
    juce::File recoveryFile;                                      // this instance's
    void recordEvent(int offset, lmw::dsp::MidiNote e) noexcept;  // audio thread
    void recorderBegin(int n) noexcept;
    void recorderSync() noexcept;
    void recorderEnd(float* left, float* right, int n) noexcept;
    void setTake(lmw::dsp::MidiSong take);
    void writeRecovery(const std::string& bytes);
    void removeRecovery();

    struct RecTimer final : juce::Timer
    {
        explicit RecTimer(LMWSynthProcessor& p) : proc(p) {}

        void timerCallback() override
        {
            proc.drainRecording();
            proc.drainStepsKeys();
            proc.gestureTick();
        }

        LMWSynthProcessor& proc;
    } recTimer{*this};

    inline static const juce::Identifier takeProp{"playerTake"};
    inline static const juce::Identifier playerProp{"playerFile"};
    // Spec S5.39: DRUMS.
    lmw::dsp::DrumPattern drums;  // message thread
    std::uint32_t drumSerial = 0;
    std::array<lmw::dsp::DrumPattern, 2> drumBuffers{};  // the audio thread reads drumBuffers[drumActive]
    std::atomic<int> drumActive{0};
    lmw::dsp::DrumSequencer drumClock;
    std::array<lmw::dsp::DrumVoice, lmw::dsp::drumTracks + 1>
        drumVoices;  // + a spare one for live sounds not in the kit

    struct DrumTrigger
    {
        int offset;
        int track;
        int sound;
        float velocity;
    };  // track -1: the spare voice with `sound`

    std::array<DrumTrigger, 128> drumTriggers{};
    int drumTriggerCount = 0;
    int midiOffset = 0;  // the sample handleMidi is at (for drum hits)
    std::array<std::atomic<int>, lmw::dsp::drumTracks> drumShown{};
    std::vector<float> drumBufL, drumBufR;
    inline static const juce::Identifier drumsProp{"drumsPattern"};
    // Spec S5.55: scales.
    lmw::dsp::Scale guiScale;                             // message thread
    bool keepScale = false;                               // message thread; config keep_scale
    std::array<lmw::dsp::RootTables, 2> scaleBuffers{};   // the audio thread reads scaleBuffers[scaleActive]
    std::atomic<int> scaleActive{-1};                     // -1: no scale
    int scaleNext = 0;                                    // message thread: the buffer last written
    lmw::dsp::KeyTable keyTable = lmw::dsp::equalKeys();  // audio thread: the keys as they sound now
    void updateKeyTable() noexcept;                       // audio thread, every block
    float scaledPitch(float octaves) const noexcept;      // a sequencer's pitch (whole semitones) in the scale
    inline static const juce::Identifier scaleProp{"scaleText"};
    // Spec S5.49: STEPS.
    lmw::dsp::StepsPattern stepsPat;                       // message thread
    std::array<lmw::dsp::StepsPattern, 2> stepsBuffers{};  // the audio thread reads stepsBuffers[stepsActive]
    std::atomic<int> stepsActive{0};
    std::atomic<bool> stepsRun{false}, stepsNow{false};
    std::array<lmw::dsp::StepsTrackPlayer, lmw::dsp::stepsTracks> stepsPlayers{};
    std::array<std::atomic<int>, lmw::dsp::stepsTracks> stepsShown{};
    std::array<lmw::dsp::SeqEvent, 256> stepsEvents{};
    int stepsEventCount = 0;
    double stepsBeat = 0.0;
    bool stepsWasRunning = false;
    std::uint32_t stepsSerial = 0;  // message thread
    std::uint32_t playedKey = 0;    // message thread

    // audio → message thread: the played keys (Phase 103); Phase 104: with the armed track's nearest step while STEPS
    // plays (step -1: not stamped), and the steps passed while erasing (erase).
    struct StepsKey
    {
        bool on = false, erase = false;
        unsigned char note = 0, velocity = 0;
        lmw::dsp::StepsStamp at{};
    };

    lmw::dsp::SpscQueue<StepsKey, 512> stepsKeys;
    lmw::dsp::StepsRecorder stepsRec;
    lmw::dsp::StepsLiveRecorder stepsLive;  // message thread (Phase 104)

    struct Gesture
    {  // Spec S10.16, message thread
        bool open = false;
        std::string name, firstId;
        std::map<std::string, std::string> before;  // "p:<id>" -> the value before the gesture's first write
        double last = 0.0;                          // ms (the begin or the last write)
        bool writing = false;                       // a write in it: no step of its own (parameterGestureChanged)
    } gesture;

public:
    // Spec S10.16: a /params write while a 9P gesture is open (no step of its own; the gesture's at its end).
    void gestureSet(juce::RangedAudioParameter& r, float normalised)
    {
        gestureWrite(r);
        const juce::ScopedValueSetter<bool> w(gesture.writing, true);
        setNormalised(r, normalised);
    }

private:
    std::atomic<int> stepsArmAudio{-1};  // the armed track, for the audio thread's stamps
    std::atomic<bool> stepsEraseAudio{false};
    bool stepsBlockDone = false;  // audio thread: runSteps ran in this block (its start beat known)
    double stepsBlockStart = 0.0, stepsPerSample = 0.0;
    bool stepsWasLive = false, stepsTakeOpen = false;  // message thread: a live take (104-G)
    std::string stepsTakeBefore;
    void endStepsTake();
    int stepsArm = -1, stepsAfter = -1, stepsNewBase = 1, stepsNewKind = 0;
    bool stepsRecordStep(const lmw::dsp::StepsStep& st, const juce::String& what);
    inline static const juce::Identifier stepsProp{"stepsPattern"};
    // Spec S7.19: the session recorder's side of the audio thread.
    std::unique_ptr<class SessionRecorder> sessionRec;
    lmw::dsp::SpscQueue<SessNote, 4096> sessFromAudio, sessToAudio;
    std::atomic<bool> sessRecord{false}, sessHold{false}, sessPlayerOff{false};
    double blockWallMs = 0.0;                  // audio thread: this block's start (millisecond counter)
    std::array<SessNote, 1024> sessPending{};  // replayed notes not yet due
    int sessPendingCount = 0;
    std::array<lmw::dsp::SeqEvent, 256> replayEvents{};
    void sessionNote(int offset, SessNote n) noexcept;  // recorded (while sessRecord)
    void sessionMidi(int offset, const unsigned char* data, int size) noexcept;
    void sessionReplay(int n) noexcept;  // the due replayed notes into seqEvents / drumTriggers
    std::array<bool, 128> seqKeys{};     // Key mode: the keys held (they steer, they do not play)
    int seqKeyCount = 0, seqLastKey = 60;
    bool seqKeyStarted = false;

    // Spec S7.4: reverb (JUCE's Freeverb), wet only, mixed in with our own 20 ms Mix smoothing. While Mix
    // is 0 it is not run at all, so the output is exactly the synth's. Buffers sized in prepareToPlay.
    juce::Reverb reverb;              // S7.15: Type Classic
    lmw::dsp::HallReverb hall;        // S7.15: Type Hall
    bool hallShown = true;            // the type the reverb ran last block (a switch clears the other)
    std::vector<Stereo> predelayBuf;  // S7.15: Pre-delay on the reverb input (0.2 s)
    std::size_t predelayPos = 0;
    double predelayNow = 0.0, predelayTarget = 0.0;  // samples; glides
    juce::SmoothedValue<float> reverbMix;
    bool reverbRunning = false;
    float reverbSizeGain = 1.0f;  // S7.4: wet level compensated for Size
    float reverbLpCoeff = 0.0f;   // S7.4: Damping's lowpass on the wet signal (one pole)
    Stereo reverbLp;              // its state
    // Spec S7.6: COMB, one comb line per channel; Mix 0 = not run, the input passes exactly.
    lmw::dsp::Comb combL, combR;
    juce::SmoothedValue<float> combMix;
    bool combRunning = false;
    // Spec S7.8: DELAY (stereo); Mix 0 = not run.
    lmw::dsp::Delay delayFx;
    juce::SmoothedValue<float> delayMix;
    bool delayRunning = false;
    lmw::dsp::Ensemble ensembleFx;  // Spec S7.11
    juce::SmoothedValue<float> ensembleMix;
    bool ensembleRunning = false;
    Stereo prevComb, prevEnsemble, prevDelay, prevReverb;  // last sample's effect outputs (feedback order)

    JUCE_DECLARE_WEAK_REFERENCEABLE(LMWSynthProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LMWSynthProcessor)
};
