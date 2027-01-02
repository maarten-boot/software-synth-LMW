# LMW-Synth module reference

Every module of LMW-Synth: what it is for, a picture, each setting and each socket. The order follows the
program: the Synth tab row by row, the sequencers and players, the Additive and FM 6 tabs, the Effects tab, Sound routing, the
Matrix and the Schematic. Learning the synth step by step: the [Tutorial](tutorial/Tutorial.md). A word you do
not know: [Terms](Terms.md) (also in the program: Menu › Terms...).

**How to read the tables**
- *Setting*: the name on the panel. *Parameter*: its name for patch files, 9P (`/params/vco1/fm`) and DAW
  automation. Numbered settings are one row (`seq.note1` … `seq.note16`: step 1 to 16).
- *Range* and *Default*: as the program shows them. A fader at 0 to 1 shows 0 to 100 %. Double-click a fader to
  put it back to its default.
- *What it does*: the same text you see when you hold the mouse over the control for 2 seconds.
- *Socket*: the patch point's name (as in the Matrix tab). *Type*: [audio](Terms.md#audio-signal),
  [CV](Terms.md#control-voltage-cv) (a control signal) or [gate](Terms.md#gate) (on / off). *Normally*: its
  [normalled](Terms.md#normalled) connection, the one it has with no [cable](Terms.md#cable) in it ("—": none).
- Units: seconds, ms (thousandths of a second), Hz (times per second), semitones (12 to an octave), cents
  (100 to a semitone), octaves, BPM (beats per minute).

The tables are made from the program itself (scripts/modules-doc.py), so they list every setting and socket. The
pictures show the *Default* sound.

**Contents**
- Synth tab: [VCO](#vco-1-vco-2-vco-3) · [NOISE](#noise) · [MIXER](#mixer) · [VCF](#vcf-1-vcf-2) ·
  [FORMANT](#formant) · [MIX 2](#mix-2) · [MVCA](#mvca-1-mvca-2-mvca-3) · [SCOPE](#scope) · [KEYS](#keys) ·
  [ENV](#env-1-env-2-env-3-env-4) · [LFO](#lfo-1-lfo-2) · [VCA](#vca-vca-2) · [OUT](#out) · [SINES](#sines) ·
  [OPERATOR](#operator) · [RESONATOR](#resonator) · [ADDITIVE](#additive) · [FM 6](#fm-6)
- Playing: [SEQ and SEQ 2](#seq-and-seq-2) · [PLAYER](#player) · [DRUMS](#drums) · [STEPS](#steps)
- [Additive tab](#additive-tab) · [FM 6 tab](#fm-6-tab)
- Effects tab: [the chain](#effects-tab) · [COMB](#comb) · [ENSEMBLE](#ensemble) · [DELAY](#delay) ·
  [REVERB](#reverb) · [Effect order](#effect-order)
- [Sound routing](#sound-routing) · [Matrix](#matrix) · [Schematic](#schematic)

## Synth tab

The panels of one voice, in signal flow: sound sources on the first row, the filters and mixers on the second,
the control modules and the output on the third, more sources and the sequencers below. Each key you play gets its
own [voice](Terms.md#voice): its own VCOs, filters, envelopes and VCA.

### VCO 1, VCO 2, VCO 3

![VCO 1](images/modules/vco.png)

The three [oscillators](Terms.md#vco): they make the raw sound, a [waveform](Terms.md#waveform) at the pitch
of the key. Each has its own wave, octave, tuning and [Shape](Terms.md#shape), and can be modulated in frequency
([FM](Terms.md#fm)) or phase ([PM](Terms.md#pm)). By default only VCO 1 is heard (MIXER: VCO 1 at 100 %).

<!-- modules:VCO 1,VCO 2,VCO 3 begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| FM | `vco1.fm`<br>`vco2.fm`<br>`vco3.fm` | 0 to 12 semitones | 0 semitones | Vibrato depth in semitones: how far the FM input (normally LFO 1) moves the pitch. Vibrato depth = FM + mod wheel x 1 st |
| PM | `vco1.pm`<br>`vco2.pm`<br>`vco3.pm` | 0 to 10 radians | 0 radians | Phase modulation (FM as on DX synths): index in radians for 1.0 at the PM input. Patch another VCO here (it becomes the modulator), or this VCO's own Out (feedback). 0 = off; a sine carrier and modulator sound clearest |
| Tune | `vco1.tune`<br>`vco2.tune`<br>`vco3.tune` | -7 to 7 semitones | 0 semitones | Detune, -7 to +7 semitones; Oct shifts by whole octaves |
| Shape | `vco1.shape`<br>`vco2.shape`<br>`vco3.shape` | 0 to 100 % | 0 % | Shape of the wave: Square narrows to a pulse (PWM), Triangle leans to a saw, Saw doubles (an octave up at 100 %), Sine bends brighter, Pulse narrows further. 0 = the plain wave. Sines: each sine bends brighter (as Sine) and the high sines get louder against the low ones. Shape input: added to the fader (an LFO here gives pulse-width modulation) |
| Wave | `vco1.wave`<br>`vco2.wave`<br>`vco3.wave` | Sine / Saw / Square / Triangle / Pulse / Sines / Op FM | Saw | Waveform. Pulse: narrow (12.5 %), bright and nasal, good under FORMANT. Sines: the 9 sines of the SINES panel (organ, bells). Op FM: a sine bent by its own modulator, set on the OPERATOR panel (bells, e-piano, brass, bass); Shape then bends the modulator |
| Oct | `vco1.octave`<br>`vco2.octave`<br>`vco3.octave` | -2 / -1 / 0 / +1 / +2 | 0 | Octave: the whole wave 1 or 2 octaves down (-) or up (+); Tune adds semitones |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `vco1.fm`<br>`vco2.fm`<br>`vco3.fm` | in | CV, also audio | from lfo1.out | Frequency modulation in semitones, depth set by the FM fader. Normally LFO 1 (vibrato); another VCO here gives audio-rate FM (metallic, bell-like) |
| `vco1.pm`<br>`vco2.pm`<br>`vco3.pm` | in | CV, also audio | — | Phase modulation (FM as on DX synths), index set by the PM fader. Patch another VCO here as the modulator, or this VCO's own Out for feedback |
| `vco1.pitch`<br>`vco2.pitch`<br>`vco3.pitch` | in | CV | from keys.pitch | The pitch: 1.0 = one octave up. Normally the keys; patch SEQ or an LFO here to play or bend it another way |
| `vco1.shape`<br>`vco2.shape`<br>`vco3.shape` | in | CV | — | Added to the Shape fader: an LFO here gives pulse-width modulation (a moving, chorus-like sound) |
| `vco1.out`<br>`vco2.out`<br>`vco3.out` | out | audio | to mix.in1<br>to mix.in2<br>to mix.in3 | The oscillator's wave |
<!-- modules:VCO 1,VCO 2,VCO 3 end -->

**Typical use**: two VCOs a few cents apart (Tune) for a fat sound; VCO 2 an octave up for brightness; VCO 2 into
VCO 1's PM socket for bells and electric pianos. Tutorial: Lesson 2 (oscillators), Lesson 8 (FM).

### NOISE

![NOISE](images/modules/noise.png)

[Noise](Terms.md#noise) for breath, wind, snare drums and sea sounds, and a [random](Terms.md#random) source
(sample & hold) that picks a new value Rate times a second. Heard through MIXER Noise.

<!-- modules:NOISE begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Colour | `noise.colour` | White / Pink / Brown | White | Noise colour: white (flat), pink (-3 dB/octave), brown (-6 dB/octave) |
| Rate | `noise.rate` | 0.05 to 50 Hz | 4 Hz | Sample & hold: new random value (noise.rand) this many times per second |
| Smooth | `noise.smooth` | 0 to 100 % | 0 % | 0 = random steps; higher = glides from value to value |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `noise.out` | out | audio | to mix.in4 | Noise in the chosen colour |
| `noise.rand` | out | CV | — | A random value (-1 to +1) Rate times a second, stepped or smooth: sample & hold |
<!-- modules:NOISE end -->

**Typical use**: a little pink noise under a flute (MIXER Noise 10 %); noise.rand into a VCF's Cutoff for the
classic random "computer" filter. Tutorial: Lesson 2 and 6.

### MIXER

![MIXER](images/modules/mixer.png)

The [mixer](Terms.md#mixer) before the filter: the three VCOs and the noise, each at its own level.

<!-- modules:MIXER begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| VCO | `mix.vco1` … `mix.vco3` | 0 to 100 % | 0 % (`mix.vco1` 100 %) | Level of VCO 1 (mixer input n) into the filter |
| Noise | `mix.noise` | 0 to 100 % | 0 % | Level of NOISE (mixer input 4) into the filter |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `mix.in1` | in | audio | from vco1.out | Mixer input 1 (Level VCO 1). Normally VCO 1; any audio can be mixed in here |
| `mix.in2` | in | audio | from vco2.out | Mixer input 2 (Level VCO 2). Normally VCO 2 |
| `mix.in3` | in | audio | from vco3.out | Mixer input 3 (Level VCO 3). Normally VCO 3 |
| `mix.in4` | in | audio | from noise.out | Mixer input 4 (Level Noise). Normally NOISE |
| `mix.out` | out | audio | to vcf1.in | The four inputs mixed |
<!-- modules:MIXER end -->

**Typical use**: VCO 1 at 100 % and VCO 2 at 60 % for a two-oscillator sound; Noise at 10 % for breath. Tutorial: Lesson 1 and 2.

### VCF 1, VCF 2

![VCF 1](images/modules/vcf.png)

The two [filters](Terms.md#vcf): they take away part of the sound — the highs (Lowpass), the lows (Highpass),
both sides (Bandpass) or a narrow band (Notch). [Cutoff](Terms.md#cutoff) sets where,
[Resonance](Terms.md#resonance) adds a ring at that point, [Slope](Terms.md#slope) how steep. VCF 2 follows VCF 1
in a row, or works next to it ([routing](Terms.md#vcf-routing): Parallel). ENV 2 moves the cutoff of both
(Env fader).

<!-- modules:VCF 1,VCF 2 begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Cutoff | `vcf1.cutoff`<br>`vcf2.cutoff` | 20 to 18000 Hz | 18000 Hz | *VCF 1*: Cutoff frequency: where the filter starts to take sound away (Lowpass: the highs above it)<br>*VCF 2*: Cutoff frequency: where the filter starts to take sound away. At the top (24 dB, Low, Reso 0) VCF 2 is open: bypassed exactly. |
| Reso | `vcf1.res`<br>`vcf2.res` | 0 to 100 % | 0 % | Resonance; self-oscillates near the top. A signal on the Res input (e.g. keys.vel) adds to it, up to the maximum. |
| Env 2 | `vcf1.env`<br>`vcf2.env` | -5 to 5 octaves | 0 octaves | How far ENV 2 (the Cutoff input) moves the cutoff, in octaves: + opens it, - closes it |
| Key | `vcf1.key`<br>`vcf2.key` | 0 to 100 % | 0 % | Key tracking: at 100 % the cutoff follows the keys one octave per octave (unchanged at C4); 0 % = same cutoff for every note |
| Slope | `vcf1.slope`<br>`vcf2.slope` | 36 dB / 24 dB / 12 dB / 6 dB | 24 dB | Steepness. Bandpass and notch: 12 or 24 dB (6 dB acts as 12 dB, 36 dB as 24 dB). |
| Type | `vcf1.type`<br>`vcf2.type` | Lowpass / Highpass / Bandpass / Notch | Lowpass | Lowpass: lets the lows through (darker); Highpass: the highs (thinner); Bandpass: a band around the cutoff (nasal); Notch: all but that band |
| Routing | `vcf2.routing` | Serial / Parallel | Serial | VCF routing. Serial: mixer -> VCF 1 -> VCF 2. Parallel: the mixer feeds both VCFs; FORMANT gets their average (50 % each). |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `vcf1.in`<br>`vcf2.in` | in | audio | from mix.out<br>from vcf1.out | The sound to filter. Normally the MIXER |
| `vcf1.res`<br>`vcf2.res` | in | CV | — | Added to the Res fader, up to the maximum. E.g. keys.vel for more resonance on hard notes |
| `vcf1.cutoff`<br>`vcf2.cutoff` | in | CV | from env2.out | Moves the cutoff, by the Env fader (in octaves). Normally ENV 2; an LFO here gives a wah, keys.vel a brighter hard note |
| `vcf1.out`<br>`vcf2.out` | out | audio | to vcf2.in<br>to formant.in | The filtered sound |
<!-- modules:VCF 1,VCF 2 end -->

**Typical use**: Cutoff low with Env up for a sound that opens with each note; Resonance 60 % on a 24 dB lowpass
for acid basslines; Key 100 % so the filter follows the keyboard. Tutorial: Lesson 3.

### FORMANT

![FORMANT](images/modules/formant.png)

A [formant](Terms.md#formant) filter: it gives the sound a [vowel](Terms.md#vowel) (A, E, I, O, U) of a human
voice type, from bass to child. Mix sets how much of it you hear (0 = not run at all).

<!-- modules:FORMANT begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Voice | `formant.voice` | Bass / Baritone / Tenor / Alto / Soprano / Child | Tenor | Voice type: Bass, Baritone, Tenor, Alto, Soprano or Child (formants from low to high) |
| Vowel | `formant.vowel` | 0 to 4 vowel | 0 vowel | Vowel A, E, I, O, U, gliding in between. A signal on the Vowel input adds to it: 1.0 = the whole A to U span. |
| Reso | `formant.res` | 0 to 100 % | 50 % | Sharpness of the formants: 50 % = as sung, higher = narrower peaks. A signal on the Res input adds to it: 1.0 = the whole range. |
| Mix | `formant.mix` | 0 to 100 % | 0 % | 0 = off (the input passes unchanged), 100 % = only the formants |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `formant.in` | in | audio | from vcf2.out | The sound to give a vowel. Normally VCF 2 (with Parallel routing both VCFs) |
| `formant.vowel` | in | CV | — | Added to the Vowel fader: an LFO or envelope here makes it speak (A E I O U) |
| `formant.res` | in | CV | — | Added to the Res fader: sharper or softer vowels |
| `formant.out` | out | audio | to mix2.in1 | The sound with its vowel |
<!-- modules:FORMANT end -->

**Typical use**: a saw or pulse wave with Mix 100 % for a choir "aah"; an LFO into the Vowel socket for a talking
sound. Tutorial: Lesson 7.

### MIX 2

![MIX 2](images/modules/mix2.png)

The second [mixer](Terms.md#mix-2), after FORMANT: it adds the RESONATOR, ADDITIVE and FM 6 (and any other audio) to
the main sound, each input with its own level and [pan](Terms.md#pan).

<!-- modules:MIX 2 begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Level | `mix2.level1` … `mix2.level4` | 0 to 100 % | 0 % (`mix2.level1` 100 %) | Level of input n (normally FORMANT, so 100 % = as before) |
| Pan | `mix2.pan1` … `mix2.pan4` | -100 to 100 % | 0 % | Where input n sits: -100 % left, 0 centre, +100 % right (equal power). While an input is off the centre the voice is stereo from here through the VCA to OUT. |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `mix2.in1` | in | audio | from formant.out | MIX 2 input 1. Normally FORMANT (the main path) |
| `mix2.in2` | in | audio | from res.out | MIX 2 input 2. Normally RESONATOR |
| `mix2.in3` | in | audio | from additive.out | MIX 2 input 3. Normally ADDITIVE |
| `mix2.in4` | in | audio | from fm6.out | MIX 2 input 4. Normally FM 6 |
| `mix2.out` | out | audio | to vca.in | The four inputs mixed and panned |
<!-- modules:MIX 2 end -->

**Typical use**: raise Level 2 to hear the RESONATOR, Level 3 for ADDITIVE, Level 4 for FM 6; pan two sources apart for a wide
sound. Tutorial: Lesson 2 and 9.

### MVCA 1, MVCA 2, MVCA 3

![MVCA 1](images/modules/mvca.png)

Three small [VCAs](Terms.md#mvca) for your own patches: whatever goes in comes out times the CV and times Level.
Not connected, they do nothing (and cost nothing).

<!-- modules:MVCA 1,MVCA 2,MVCA 3 begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Level | `mvca1.level`<br>`mvca2.level`<br>`mvca3.level` | 0 to 100 % | 100 % | How far the CV opens it: out = in x CV x Level (CV below 0 counts as 0); nothing at CV: Level alone, a fixed volume. E.g. VCO 2 Out -> In, ENV 2 -> CV, Out -> VCO 1 PM: the PM depth follows the envelope, Level sets its maximum. |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `mvca1.in`<br>`mvca2.in`<br>`mvca3.in` | in | audio | — | The signal to scale: audio or a control signal |
| `mvca1.cv`<br>`mvca2.cv`<br>`mvca3.cv` | in | CV | — | How much passes, times the Level fader (0 = nothing). E.g. an envelope or the mod wheel (keys.mod) |
| `mvca1.out`<br>`mvca2.out`<br>`mvca3.out` | out | audio | — | The input times CV times Level |
<!-- modules:MVCA 1,MVCA 2,MVCA 3 end -->

**Typical use**: the mod wheel (keys.mod) into an MVCA's CV with LFO 2 into its In, and the Out into a VCF Cutoff:
the wheel brings in the filter wobble. Tutorial: Lesson 8.

### SCOPE

![SCOPE](images/modules/scope.png)

An oscilloscope: it draws the signal at its In socket over time (newest voice). Shown when Menu › Show scope is
on. See [Scope](Terms.md#scope).

<!-- modules:SCOPE begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Time | `scope.time` | 1 ms / 2 ms / 5 ms / 10 ms / 20 ms / 50 ms / 100 ms / 200 ms / 500 ms / 1 s | 20 ms | Time: how long the screen shows, from left to right. A steady tone stands still: the trace starts where the wave rises through 0. |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `scope.in` | in | CV | — | The signal SCOPE draws (newest voice) |
<!-- modules:SCOPE end -->

**Typical use**: a cable from env1.out to see the envelope (Time 1 s); from vco1.out to see the wave (Time 5 ms).
Tutorial: Lesson 4.

### KEYS

![KEYS](images/modules/keys.png)

Where the notes come from: the on-screen [keyboard](Terms.md#keyboard), the computer keys and MIDI. Its sockets
give each voice's pitch, gate, velocity and the mod wheel. Voices sets the [polyphony](Terms.md#polyphony). The Scale
button opens a menu with the [scales](Terms.md#scale-tuning), Load Scala file, the [root](Terms.md#root), the keys a short scale
lies on, the [concert pitch](Terms.md#concert-pitch) A4 and "Keep scale when choosing an instrument". Glide,
the bend range and the wheels are on the bar left of the keyboard:

![The keyboard bar](images/modules/keyboard.png)

<!-- modules:KEYS begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Voices | `voice.count` | 1 to 32 | 8 | Number of voices. Keyboard, computer keys and MIDI play the voices; the sockets below give each voice's pitch, gate and velocity. |
| Scale | `keys.scale` | Off / On | Off | On: every key gets its pitch from the chosen scale (just intonation, maqam, slendro, a Scala file ...). Off: equal temperament. Held notes keep their pitch |
| Root | `keys.root` | C / C# / D / Eb / E / F / F# / G / Ab / A / Bb / B | C | The key the scale starts on; it keeps its normal pitch. Without effect with a key mapping (.kbm) |
| A4 | `keys.a4` | 400 to 480 Hz | 440 Hz | Concert pitch: the frequency of A4 (415 Hz baroque, 442 Hz many orchestras); moves every key, also with Scale Off |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `keys.pitch` | out | CV | to vco1.pitch, vco2.pitch, vco3.pitch, additive.pitch, fm6.pitch | The pitch of the key played (with glide and pitch bend), per voice |
| `keys.gate` | out | gate | to env1.gate, env2.gate, env3.gate, env4.gate, additive.gate, fm6.gate | On while the key is held (and the sustain pedal holds it) |
| `keys.vel` | out | CV | to vca.vel, vca2.vel | How hard the key was played, 0 to 1 |
| `keys.mod` | out | CV | — | The mod wheel (MIDI CC 1), 0 to 1 |
<!-- modules:KEYS end -->

The bar left of the keyboard:

<!-- modules:Keyboard bar begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Glide | `keys.glide` | 0 to 2 seconds | 0 seconds | Glide (portamento): how long a new note takes to slide in from the last one; 0 = none |
| Glide mode | `keys.glidemode` | Always / Legato | Always | Glide on every new note (Always), or only while another key is held (Legato) |
| Bend range | `keys.bendrange` | 1 / 2 / 7 / 12 | 2 | Pitch bend range: how far the bend wheel (and MIDI pitch bend) bends at its ends |
<!-- modules:Keyboard bar end -->

**Typical use**: Voices 1 with Glide and Legato for a monophonic lead; keys.vel into a VCF Cutoff for brighter
hard notes. Tutorial: Lesson 1.

### ENV 1, ENV 2, ENV 3, ENV 4

![ENV 1, page Basic](images/modules/env.png)

The [envelopes](Terms.md#envelope): how a note starts, holds and ends ([ADSR](Terms.md#adsr)). ENV 1 sets the
loudness (it drives the VCA), ENV 2 the tone (it moves the VCF cutoff). ENV 3 and ENV 4 (last row) are
spare: they start with the key; ENV 3 opens VCA 2 once that is patched, ENV 4 goes nowhere until you drag a cable from its Out. Until then they cost nothing.
The note still ends with ENV 1. Each has three pages — click the page name under the title: Basic (A D S R), Shape (the curves, with a drawing) and Time (Delay, Vary):

![ENV 1, page Shape](images/modules/env-shape.png) ![ENV 1, page Time](images/modules/env-time.png)

<!-- modules:ENV 1 → VCA,ENV 2 → VCF,ENV 3,ENV 4 begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Attack | `env1.attack`<br>`env2.attack`<br>`env3.attack`<br>`env4.attack` | 0 to 5 seconds | 10 ms | Attack: the time from the key to full level (0 = at once) |
| Decay | `env1.decay`<br>`env2.decay`<br>`env3.decay`<br>`env4.decay` | 0 to 5 seconds | 300 ms (`env1.decay` 200 ms) | Decay: the time from full level down to Sustain (0 = at once) |
| Sustain | `env1.sustain`<br>`env2.sustain`<br>`env3.sustain`<br>`env4.sustain` | 0 to 100 % | 0 % (`env1.sustain` 70 %) | Sustain: the level held while the key stays down |
| Release | `env1.release`<br>`env2.release`<br>`env3.release`<br>`env4.release` | 0 to 10 seconds | 300 ms | Release: the time from the key let go to silence (0 = at once) |
| A curve | `env1.attackcurve`<br>`env2.attackcurve`<br>`env3.attackcurve`<br>`env4.attackcurve` | -100 to 100 % | 0 % | Attack Curve: 0 a straight line; + fast at first, then slow; - slow at first, then fast. + : the soft swell of flutes and recorders. |
| D curve | `env1.decaycurve`<br>`env2.decaycurve`<br>`env3.decaycurve`<br>`env4.decaycurve` | -100 to 100 % | 0 % | Decay Curve: 0 a straight line; + fast at first, then slow; - slow at first, then fast. |
| R curve | `env1.releasecurve`<br>`env2.releasecurve`<br>`env3.releasecurve`<br>`env4.releasecurve` | -100 to 100 % | 0 % | Release Curve: 0 a straight line; + fast at first, then slow; - slow at first, then fast. - : a long natural tail. |
| Delay | `env1.delay`<br>`env2.delay`<br>`env3.delay`<br>`env4.delay` | 0 to 5 seconds | 0 seconds | Time from the key to the attack. A key let go in the delay plays nothing. |
| Vary | `env1.vary`<br>`env2.vary`<br>`env3.vary`<br>`env4.vary` | 0 to 100 % | 0 % | Each note its own Attack, Decay and Release: up to +-25 % at 100 %. |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `env1.gate`<br>`env2.gate`<br>`env3.gate`<br>`env4.gate` | in | gate | from keys.gate | Starts the envelope while on, releases it when off. Normally the keys; SEQ's gate here plays it from the sequencer |
| `env1.out`<br>`env2.out`<br>`env3.out`<br>`env4.out` | out | CV | to vca.cv<br>to vcf1.cutoff, vcf2.cutoff<br>to vca2.cv<br>— | The envelope, 0 to 1, per voice |
<!-- modules:ENV 1 → VCA,ENV 2 → VCF,ENV 3,ENV 4 end -->

**Typical use**: Attack 0, Decay 300 ms, Sustain 0 for a pluck; a slow Attack for strings and pads; a long
Release for a piano-like tail. ENV 3 with [VCA 2](#vca-vca-2) for a sound that comes in later or leaves earlier than the rest:
*ADDITIVE Out → VCA 2 In*, *VCA 2 Out → MIX 2 In 3* (ENV 3 opens VCA 2 without a cable). Tutorial: Lesson 4.

### LFO 1, LFO 2

![LFO 1](images/modules/lfo1.png)

Two slow [oscillators](Terms.md#lfo) that move other settings. LFO 1 is normalled to the three VCOs' FM inputs
([vibrato](Terms.md#vibrato), depth by the FM faders), LFO 2 to the VCA's Mod input
([tremolo](Terms.md#tremolo), depth by VCA Tremolo). Both are shared by all voices. Delay fades the LFO in after
each note ([delayed vibrato](Terms.md#delayed-vibrato)).

<!-- modules:LFO 1,LFO 2 begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Shape | `lfo1.shape`<br>`lfo2.shape` | 0 to 100 % | 0 % | Shape of the wave: Triangle leans to a ramp, Square gets shorter (pulses), Saw doubles, Sine bends. 0 = the plain wave. Shape input: added to the fader (per-voice sources: newest note) |
| Wave | `lfo1.wave`<br>`lfo2.wave` | Sine / Triangle / Saw / Square | Sine | The wave: Sine and Triangle swing smoothly, Saw ramps up and drops, Square jumps between two values |
| Rate | `lfo1.rate`<br>`lfo2.rate` | 0.05 to 20 Hz | 5 Hz (`lfo2.rate` 4 Hz) | *LFO 1*: Shared LFO 1 (vibrato): lfo1.out feeds vco1.fm, vco2.fm and vco3.fm (normalled); the FM faders set the depth. Rate input: +1.0 doubles the rate, -1.0 halves it (per-voice sources: newest note)<br>*LFO 2*: Shared LFO 2 (tremolo): lfo2.out feeds vca.mod (normalled); the VCA Tremolo fader sets the depth. Rate input: +1.0 doubles the rate, -1.0 halves it (per-voice sources: newest note) |
| Delay | `lfo1.delay`<br>`lfo2.delay` | 0 to 5 seconds | 0 seconds | *LFO 1*: Delayed vibrato: after each note starts, LFO 1 has no effect for the first half of this time, then fades in to full at this time (0 = at once).<br>*LFO 2*: Delayed tremolo: after each note starts, LFO 2 has no effect for the first half of this time, then fades in to full at this time (0 = at once). |
| Polarity | `lfo1.polarity`<br>`lfo2.polarity` | Bipolar / Positive / Negative | Bipolar | *LFO 1*: Polarity of lfo1.out, wherever it goes (also its normal connection): ± = -1 to +1 (as before), + = 0 to +1 (only up), − = -1 to 0 (only down). + helps where an input adds to a fader at its end, e.g. VCA CV with Initial 0, Shape from 0.<br>*LFO 2*: Polarity of lfo2.out, wherever it goes (also its normal connection): ± = -1 to +1 (as before), + = 0 to +1 (only up), − = -1 to 0 (only down). + helps where an input adds to a fader at its end, e.g. VCA CV with Initial 0, Shape from 0. |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `lfo1.shape`<br>`lfo2.shape` | in | CV | — | Added to the Shape fader |
| `lfo1.rate`<br>`lfo2.rate` | in | CV | — | Changes the rate: +1.0 doubles it, -1.0 halves it |
| `lfo1.out`<br>`lfo2.out` | out | CV | to vco1.fm, vco2.fm, vco3.fm<br>to vca.mod, vca2.mod | The slow wave (-1 to +1, or by Polarity), shared by all voices |
<!-- modules:LFO 1,LFO 2 end -->

**Typical use**: VCO FM 0.2 semitones at Rate 5 Hz with Delay 0.5 s for a violin vibrato; LFO 2 into a VCF
Cutoff (a cable) for a wah. Tutorial: Lesson 5.

### VCA, VCA 2

![VCA](images/modules/vca.png)

The [VCA](Terms.md#vca) sets the loudness of each voice: ENV 1 into its CV makes each note start and end; LFO 2
into Mod gives tremolo; keys.vel into Vel makes hard notes louder.
VCA 2 (last row) is a second one for your own patches: a cable to its In and one from its Out put it to work, and ENV 3
opens it without a cable. Its Velocity starts at 0 %, as the main VCA after it already follows the keys. Unpatched it
costs nothing. It is mono (per note); to place a sound left or right, go on into MIX 2.

<!-- modules:VCA,VCA 2 begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Initial | `vca.initial`<br>`vca2.initial` | 0 to 100 % | 0 % | *VCA*: Gain = Initial + CV (0..1). Above 0, notes keep sounding after release.<br>*VCA 2*: Gain = Initial + CV (0..1). A cable at In and one from Out put VCA 2 to work |
| Tremolo | `vca.tremolo`<br>`vca2.tremolo` | 0 to 100 % | 0 % | *VCA*: Tremolo depth: vca.mod swings the gain down by up to this much (0 = off)<br>*VCA 2*: Tremolo depth: vca2.mod swings the gain down by up to this much (0 = off) |
| Velocity | `vca.velocity`<br>`vca2.velocity` | 0 to 100 % | 100 % (`vca2.velocity` 0 %) | *VCA*: How much the note velocity (vca.vel, normally keys.vel) sets the loudness: 100 % = soft notes quiet, 0 % = every note full<br>*VCA 2*: How much the note velocity (vca2.vel, normally keys.vel) sets the loudness: 100 % = soft notes quiet, 0 % = every note full (the main VCA follows it too) |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `vca.in`<br>`vca2.in` | in | audio | from mix2.out<br>— | The sound whose loudness the VCA sets. Normally MIX 2 |
| `vca.cv`<br>`vca2.cv` | in | CV | from env1.out<br>from env3.out | The loudness: 0 = silent, 1 = full, added to Initial. Normally ENV 1 (the note's loudness over time) |
| `vca.mod`<br>`vca2.mod` | in | CV | from lfo2.out | Tremolo: moves the loudness, by the Tremolo fader. Normally LFO 2 |
| `vca.vel`<br>`vca2.vel` | in | CV | from keys.vel | Velocity: how hard the key was played, by the Velocity fader. Normally keys.vel |
| `vca.out`<br>`vca2.out` | out | audio | to out.in<br>— | The sound at its loudness |
<!-- modules:VCA,VCA 2 end -->

**Typical use**: Velocity 0 % for an organ (every note equally loud); Tremolo 30 % for a vibraphone feel. VCA 2: one part of
a sound with its own loudness, *ADDITIVE Out → VCA 2 In*, *VCA 2 Out → MIX 2 In 3*. Tutorial: Lesson 4 and 5.

### OUT

![OUT](images/modules/out.png)

The end of the voice part: all voices summed, placed left to right ([Pan](Terms.md#pan),
[Spread](Terms.md#spread)), at [Volume](Terms.md#volume), then a soft [limiter](Terms.md#limiter). Its sound goes
on to the Effects tab.

<!-- modules:OUT begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Volume | `out.gain` | 0 to 4 dB | 0.8 dB | All voices summed, then soft limiter (per side) |
| Pan | `out.pan` | -100 to 100 % | 0 % | Where the sound sits: -100 % left, 0 centre, +100 % right (equal power). Pan input: added per voice, e.g. LFO 2 for auto-pan, noise.rand for a random place per note |
| Spread | `out.spread` | 0 to 100 % | 0 % | How far the notes spread around Pan: by pitch (Keys: low left, high right, as on a piano) or by voice (Voices: alternating; one voice stays in the centre). The box below chooses. |
| Spread mode | `out.spreadmode` | Keys / Voices | Keys | Spread by Keys (pitch: C4 in the centre, +-3 octaves to the sides) or by Voices (alternating left / right) |
| Modular | `patch.modular` | Off / On | Off | Modular mode. On: the default paths that carry sound now become real cables (the sound stays the same); after that an input without a cable gets nothing. Off: the cables that are exactly a default path go, the default paths are back. The effect chain keeps its default paths. One undo step. |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `out.in` | in | audio | from vca.out | Everything the voices play, summed. Normally the VCA |
| `out.pan` | in | CV | — | Added to Pan, per voice: LFO 2 for auto-pan, noise.rand for a random place per note |
<!-- modules:OUT end -->

**Typical use**: Spread 50 % by Keys for a piano that is wider low and high; an LFO into Pan for auto-pan. Tutorial: Lesson 1.

### SINES

![SINES with VCO 1 on the wave Sines](images/modules/sines.png)

The nine sines of the wave [Sines](Terms.md#sines), like organ drawbars: a VCO set to the wave Sines plays them,
each at its level. Each VCO has its own registration: the VCO box chooses which one the faders show (or "As VCO
1"). SINES is one column wide until a VCO uses the wave Sines.

![SINES showing VCO 2's own sines](images/modules/sines-vco2.png)

<!-- modules:SINES begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| 16' … 1' | `sines.level1` … `sines.level9`<br>`sines2.level1` … `sines2.level9`<br>`sines3.level1` … `sines3.level9` | 0 to 100 % | 0 % (`sines.level3` 100 %, `sines2.level3` 100 %, `sines3.level3` 100 %) | Sine n at 0.50 x the VCO's pitch: its level in every VCO set to the wave Sines (like an organ drawbar) |
| Set | `sines.set`<br>`sines2.set`<br>`sines3.set` | Organ / Harmonic / Odd / Bell | Organ | The sines' pitches. Organ: the drawbars 16' to 1'. Harmonic: 1 to 9 times the pitch. Odd: odd harmonics (hollow, clarinet-like). Bell: the partials of a bell (not harmonic) |
| Same | `sines2.link`<br>`sines3.link` | Off / On | On | As VCO 1: this VCO plays VCO 1's sines (the faders show them, greyed). Own: its own registration |
| Chain | `sines.chain`<br>`sines2.chain`<br>`sines3.chain` | 0 to 100 % | 0 % | Each sine bends the phase of the next one: 0 = pure sines, more = brighter, FM-like |
<!-- modules:SINES end -->

**Typical use**: VCO 1 on Sines with 16', 8' and 4' up for a church organ; Set Bell for bells. Tutorial: Lesson 2.

### OPERATOR

![OPERATOR with VCO 1 on the wave Op FM](images/modules/operator.png)

The modulator of the wave [Op FM](Terms.md#op-fm): a VCO set to Op FM plays a sine whose phase this sine of its
own bends, as on the classic FM synthesizers. Each VCO has its own settings: the VCO box chooses which one the
controls show (only VCOs on Op FM can be chosen). The VCO's Shape bends the modulator towards a half-sine; Oct,
Tune, FM and PM work on the carrier. Near the top of the keyboard the Index is lowered by itself, so high notes
do not alias. Dashed (no effect) while no VCO in use plays Op FM.

<!-- modules:OPERATOR begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Ratio | `vco1.ratio`<br>`vco2.ratio`<br>`vco3.ratio` | 18 choices: 0.5 … 16 | 1 | The modulator's pitch as a multiple of the VCO's: whole numbers sound harmonic (1 = brass, strings; 2 = hollow, reed; 3.5 = bell-like); Fine detunes it for bells and metal |
| Fine | `vco1.fine`<br>`vco2.fine`<br>`vco3.fine` | -0.5 to 0.5 | 0 | Added to the Ratio, -0.5 to +0.5: off the harmonics, for bells, gongs and metal |
| Index | `vco1.index`<br>`vco2.index`<br>`vco3.index` | 0 to 10 radians | 2 radians | How strongly the modulator bends the carrier, 0 to 10: the brightness. 0 = a pure sine. Index input (Idx 1-3): added, 1.0 = +10 (ENV 2 for a bright start, keys.vel for velocity) |
| Feedback | `vco1.feedback`<br>`vco2.feedback`<br>`vco3.feedback` | 0 to 100 % | 0 % | The modulator modulates itself: from a sine towards a saw (brass, buzz); high = noisy |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `vco1.index`<br>`vco2.index`<br>`vco3.index` | in | CV | — | Op FM brightness: adds to OPERATOR's Index (1.0 = +10). Patch ENV 2 for a bright start that mellows, or keys.vel for harder = brighter |
<!-- modules:OPERATOR end -->

**Typical use**: Ratio 1, Index 1.5, Feedback 35 % for brass; Ratio 3.5, Fine +0.04 for a bell; ENV 2 into Idx 1
for a bright attack that mellows (DX piano). Tutorial: Lesson 8.

### RESONATOR

![RESONATOR](images/modules/resonator.png)

Struck [modes](Terms.md#mode) for drums and percussion: a short [exciter](Terms.md#exciter) (click, mallet or
noise) makes a modelled membrane, bar, bell, tube or string ring. It plays with each note, heard through MIX 2
Level 2. See [Resonator](Terms.md#resonator).

<!-- modules:RESONATOR begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Model | `res.model` | Membrane / Bar / Bell / Tube / String | Membrane | What is struck: Membrane (drums), Bar (marimba, glockenspiel), Bell (gong, bells), Tube (wood, bamboo) or String |
| Strike | `res.strike` | Click / Mallet / Noise | Mallet | How it is struck at each note: Click (sharp), Mallet (softer; Hardness), Noise (a short burst). A cable into In excites it with that sound instead |
| Tune | `res.tune` | 20 to 2000 Hz | 200 Hz | Its pitch at C4 (with Key 0: at every key) |
| Key | `res.key` | 0 to 100 % | 0 % | 0: every key the same pitch (a drum); 100 %: follows the keys (a marimba) |
| Decay | `res.decay` | 0.05 to 8 seconds | 600 ms | How long it rings |
| Damping | `res.damping` | 0 to 100 % | 30 % | The high modes die faster: darker, softer |
| Spread | `res.spread` | 0 to 100 % | 50 % | Stretches the modes: 50 % = the model; more or less = more metallic |
| Position | `res.position` | 0 to 100 % | 30 % | Where it is struck: which modes sound most |
| Hardness | `res.hardness` | 0 to 100 % | 50 % | Mallet: harder = brighter; Noise: shorter burst |
| Level | `res.level` | 0 to 100 % | 100 % | Its level; it sounds through MIX 2 In 2 (raise MIX 2 Level 2) or a cable from Out |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `res.in` | in | audio | — | An outside exciter: replaces the built-in strike (e.g. noise or a VCO through an envelope) |
| `res.out` | out | audio | to mix2.in2 | The resonator's ring |
<!-- modules:RESONATOR end -->

**Typical use**: Model Bar, Strike Mallet, Decay 1 s for a marimba; Model Membrane with Key 0 for a tuned drum.
Tutorial: Lesson 8.

### ADDITIVE

![ADDITIVE](images/modules/additive.png)

[Additive](Terms.md#additive) synthesis: nine sines per voice, each with its own envelope and LFO, edited on the
[Additive tab](#additive-tab). This panel switches it on, sets its level and holds its sockets. Heard through MIX
2 Level 3.

<!-- modules:ADDITIVE begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| On | `additive.on` | Off / On | Off | On: nine sines per voice, each with its own envelope and LFO (edit them on the Additive tab). They sound through MIX 2 In 3 (raise MIX 2 Level 3) or a cable from Out. Off: nothing is computed |
| Level | `additive.level` | 0 to 100 % | 100 % | Its level; the nine sines together never above it |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `additive.pitch` | in | CV | from keys.pitch | The pitch: 1.0 = one octave up. Normally the keys |
| `additive.fm` | in | CV, also audio | — | Frequency modulation of all nine sines (also audio rate) |
| `additive.gate` | in | gate | from keys.gate | Starts the nine envelopes while on. Normally the keys |
| `additive.bright` | in | CV | — | Brighter (+, the upper sines up to 4 x louder) or darker (-); Fill follows it |
| `additive.mix` | in | CV | — | Tilts the nine levels: + the low sines softer and the high ones louder (straight line), - the other way |
| `additive.out` | out | audio | to mix2.in3 | The nine sines summed |
<!-- modules:ADDITIVE end -->

**Typical use**: On, MIX 2 Level 3 up and MIX 2 Level 1 down to hear only the additive sound (the presets
*… (additive)* do this). Tutorial: Lesson 2.

### FM 6

![FM 6](images/modules/fm6.png)

[FM](Terms.md#op-fm) with six [operators](Terms.md#operator) per voice, as on the classic FM synthesizers: sines that
bend each other, each with its own envelope. The [algorithm](Terms.md#algorithm) says which are heard and which bend
them. This panel switches it on and holds its sockets; the operators' own settings are under
[FM 6 tab](#fm-6-tab). Heard through MIX 2 Level 4.

<!-- modules:FM 6 begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| On | `fm6.on` | Off / On | Off | On: six sine operators per voice that modulate each other, each with its own envelope (edit them on the FM 6 tab). They sound through MIX 2 In 4 (raise MIX 2 Level 4) or a cable from Out. Off: nothing is computed |
| Algorithm | `fm6.algorithm` | 33 choices: 1 … Custom | 1 | The plan: which operators are heard (carriers) and which bend them (modulators), numbered 1 to 32 as on the classic six-operator synths |
| Level | `fm6.level` | 0 to 100 % | 100 % | Its level; the carriers together never above it |
| Feedback | `fm6.feedback` | 0 to 100 % | 0 % | How much the plan's feedback operator bends itself: 0 a sine, up towards a saw-like buzz and noise |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `fm6.pitch` | in | CV | from keys.pitch | The pitch: 1.0 = one octave up. Normally the keys (operators set to Fixed ignore it) |
| `fm6.fm` | in | CV, also audio | — | Frequency modulation of all six operators but the Fixed ones (also audio rate; the cable's level sets the depth, 1.0 = one octave) |
| `fm6.gate` | in | gate | from keys.gate | Starts the six envelopes while on. Normally the keys |
| `fm6.index` | in | CV | — | Brightness: all modulator depths times (1 + this), from none to twice. Patch ENV 2 for a bright start that mellows, an LFO or keys.mod |
| `fm6.out` | out | audio | to mix2.in4 | The six operators' carriers summed |
<!-- modules:FM 6 end -->

**Typical use**: On, MIX 2 Level 4 up and Level 1 down to hear it alone; ENV 2 on Index for a bright start that
mellows.

## Playing

### SEQ and SEQ 2

![SEQ](images/modules/seq.png)

A 16-step [sequencer](Terms.md#sequencer): each step a note, a gate (On, [Tie](Terms.md#tie), rest) and an
[accent](Terms.md#accent). Run starts it (Space). It plays the synth like your keys, or drives anything through
its sockets. SEQ 2 is a second one, with its own pattern and rate, playing along with SEQ or after it
([Chain](Terms.md#chain)). Both are one column wide while unused.

![SEQ 2](images/modules/seq2.png)

<!-- modules:SEQ,SEQ 2 begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Length | `seq.length`<br>`seq2.length` | 1 to 16 | 16 | How many steps the pattern has (1 to 16) |
| Tempo | `seq.tempo` | 40 to 240 BPM | 120 BPM | Tempo in beats per minute (also SEQ 2's) |
| Swing | `seq.swing`<br>`seq2.swing` | 0 to 75 % | 0 % | Moves every second step later: 0 = straight, 50 % = a triplet feel, 75 % = the most |
| Gate | `seq.gatelength`<br>`seq2.gatelength` | 10 to 100 % | 50 % | How long an On step sounds, in part of a step |
| Human | `seq.humanize`<br>`seq2.humanize` | 0 to 100 % | 0 % | Humanize: each step a little late (up to 15 ms) and a little louder or softer (up to 15 %), at random: less mechanical. 0 = exactly as written |
| Rate | `seq.rate`<br>`seq2.rate` | 1/8 / 1/16 / 1/32 / 1/8T / 1/16T | 1/16 | Step length: eighths, sixteenths, thirty-seconds, or triplets (T) |
| Mode | `seq.mode` | Free / Key | Free | Free: plays as written while Run is on. Key: with Run on, holding a key plays the pattern(s) from step 1, transposed by the key against C4 (the keys do not play themselves) |
| Target | `seq.target`<br>`seq2.target` | Main / Layer / Both | Both | Which sound it plays: Main (Synth 1), Layer (Synth 2, the Sound routing page; without one the main sound) or Both (as your keys, by the LAYER mode) |
| Note | `seq.note1` … `seq.note16`<br>`seq2.note1` … `seq2.note16` | 73 choices: C1 … C7 | C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, C3, C4, C4, C4, C4, C4, C4, C4, C4, C4, C4, C4, C4, C4, C4, C4, C4 | Step n: its note (C4 = middle C). Under it: Gate (On: played; Tie: held into the next step, legato; Off: a rest) and Accent (A: louder) |
| Gate | `seq.gate1` … `seq.gate16`<br>`seq2.gate1` … `seq2.gate16` | On / Tie / Off | On | Step n gate: On, Tie (held into the next step), — (a rest). Click to change. |
| Accent | `seq.accent1` … `seq.accent16`<br>`seq2.accent1` … `seq2.accent16` | Off / On | Off | Step n accent: A = louder (velocity 127). Click to change. |
| On | `seq2.on` | Off / On | Off | SEQ 2 plays along (with SEQ 1's Run) or sits out |
| Chain | `seq2.chain` | Off / Chain | Off | Off: SEQ 2 runs beside SEQ 1, each looping its own pattern. Chain: SEQ 1's steps, then SEQ 2's, as one pattern (up to 32 steps), in SEQ 1's timing |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `seq.pitch`<br>`seq2.pitch` | out | CV | — | The step's note as pitch (1.0 = one octave) |
| `seq.gate`<br>`seq2.gate` | out | gate | — | On while a step plays (Gate length), held over Ties |
| `seq.accent`<br>`seq2.accent` | out | CV | — | 1 on accented steps, else 0 |
<!-- modules:SEQ,SEQ 2 end -->

**Typical use**: a bassline on SEQ with Mode Key (hold a key to transpose it); an arpeggio on SEQ 2 at 1/8.
Tutorial: Lesson 4.

### PLAYER

![PLAYER with a file loaded](images/modules/player.png)

Plays a [MIDI file](Terms.md#midi-file) through the synth (channel 10 to DRUMS), and records what you play as a
[take](Terms.md#take): Rec, play, Stop; Save take... writes it as a .mid file. One column wide until a file is
loaded.

<!-- modules:PLAYER begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Tempo | `player.tempo` | 25 to 200 % | 100 % | Tempo: the file's tempo x this (25 % to 200 %) |
| Transpose | `player.transpose` | -24 to 24 | 0 | Every note this many semitones up or down |
| Loop | `player.loop` | Off / On | Off | On: starts again at the end |
| Target | `player.target` | Main / Layer / Both | Both | Which sound it plays: Main, Layer or Both (each note keeps its file channel, so LAYER's Channel 2 and Split modes work) |
| BPM | `player.bpm` | 40 to 240 BPM | 120 BPM | The tempo of the click and the count-in, the Quantise steps and the saved take (40 to 240) |
| Overdub | `player.overdub` | Off / On | Off | On: Rec plays the take (or file) from the start and adds what you play to it; Off: a new take |
| Click | `player.click` | Off / On | Off | On: a tick on every beat while recording (at BPM) |
| Count-in | `player.countin` | Off / 1 bar | Off | 1 bar: four clicks before the take starts; Off: the first note you play starts it |
| Record | `player.record` | Normal / All | Normal | Normal: notes and the sustain pedal are recorded and played; All: also pitch bend, the mod wheel and every controller (also for loaded MIDI files) |
<!-- modules:PLAYER end -->

**Typical use**: load a song and choose an instrument preset to hear it on that sound; record a take with Click
on, then Quantise 1/16. Tutorial: Lesson 4.

### DRUMS

![The Drums tab](images/modules/drums.png)

A [drum machine](Terms.md#drum-machine) on its own tab: eight tracks, each a drum sound with tune, decay, level and
pan, and up to 64 steps (each track its own length: [polymeter](Terms.md#polymeter)). A step is off, on, accent or
[ghost](Terms.md#ghost-note). It runs with its own Run or with SEQ, at SEQ's tempo, and goes to the effects with
the synth.

<!-- modules:DRUMS begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Track n Sound | `drums.sound1` … `drums.sound8` | 18 choices: Kick … Gong | Kick, Snare, Closed hat, Open hat, Low tom, High tom, Clap, Cowbell | Track n's drum sound: each has its own sound model (kick, snare, toms, hats, hand drums, cymbal, gong) |
| Track n Mute | `drums.mute1` … `drums.mute8` | Off / On | Off | Mute this track: its steps stay, it plays nothing |
| Track n Tune | `drums.tune1` … `drums.tune8` | -12 to 12 semitones | 0 semitones | Tune: the sound higher or lower, in semitones |
| Track n Decay | `drums.decay1` … `drums.decay8` | 25 to 400 % | 100 % | Decay: how long it sounds, times the sound's own (25 % short to 400 % long) |
| Track n Level | `drums.level1` … `drums.level8` | 0 to 100 % | 80 % | Level of this track |
| Track n Pan | `drums.pan1` … `drums.pan8` | -100 to 100 % | 0 % | Pan: where it sits, from left (-100 %) to right (+100 %) |
| Key start | `drums.keystart` | Off / On | Off | Key start: Run arms the drums, the first note you play starts them |
| On | `drums.on` | Off / On | Off | On: the pattern plays while Run is on; Off: silent |
| Rate | `drums.rate` | 1/8 / 1/16 / 1/32 / 1/8T / 1/16T | 1/16 | Step length: eighths, sixteenths, thirty-seconds, or triplets (T) |
| Swing | `drums.swing` | 0 to 75 % | 0 % | Swing: moves every second step later (0 = straight, 50 % = a triplet feel) |
| Level | `drums.level` | 0 to 100 % | 70 % | The drums' level (added to the synth before the effects) |
<!-- modules:DRUMS end -->

**Typical use**: Presets › Rock, then Run; Key start on so the first note you play starts the drums in time.

### STEPS

![The STEPS panel on the Synth tab](images/modules/steps-panel.png)

![The Steps tab](images/modules/steps.png)

A [step sequencer](Terms.md#steps) with a panel on the Synth tab (its 16 sockets, Run, and Edit... or a double-click to
open the tab; a track's number is filled while it plays) and an editor on its own tab: four tracks of up to 64 steps, each step up to four notes (a
chord) or a rest, with its own [duration](Terms.md#duration) (1/32 … 1, dotted or triplet), gate or tie, velocity and
a CV value. Each track loops on its own length ([polymeter](Terms.md#polymeter)) and plays the synth as keys
(Target), and has four sockets — stepsN.pitch, gate, velocity, cv — to drive one module alone with a cable
(drag it on the Synth tab or the Schematic; the Steps tab shows what each track feeds). It runs
with its own Run, or with SEQ's when With SEQ is On, at SEQ's tempo. 9P: /steps.

<!-- modules:STEPS,Steps tab begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| With SEQ | `steps.on` | Off / On | Off | With SEQ: On lets SEQ's Run (the button, Space) start and stop STEPS too, in time with SEQ |
| Mode | `steps.mode` | Free / Key | Free | Mode: Free plays the notes as written; Key plays while you hold a key, moved by it (C4 = as written) |
| Swing | `steps.swing` | 0 to 75 % | 0 % | Swing: steps that start on the second 1/16 of an 1/8 come later (0 = straight) |
| Gate scale | `steps.gatescale` | 10 to 100 % | 100 % | Gate scale: every step's gate times this (100 % = as written; lower = shorter, more staccato) |
| Track n Mute | `steps.mute1` … `steps.mute4` | Off / On | Off | Mute this track: its steps stay, it plays nothing |
| Track n Transpose | `steps.transpose1` … `steps.transpose4` | -24 to 24 | 0 | Transpose this track, in semitones (-24 to +24) |
| Track n Target | `steps.target1` … `steps.target4` | Main / Layer / Both | Both | Which sound this track plays: Main (Synth 1), Layer (Synth 2) or Both (as the keys do) |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `steps1.pitch`<br>`steps2.pitch`<br>`steps3.pitch`<br>`steps4.pitch` | out | CV | — | STEPS track 1: the step's lowest note as pitch (1.0 = one octave) |
| `steps1.gate`<br>`steps2.gate`<br>`steps3.gate`<br>`steps4.gate` | out | gate | — | STEPS track 1: on while a step sounds (its gate), held over ties |
| `steps1.velocity`<br>`steps2.velocity`<br>`steps3.velocity`<br>`steps4.velocity` | out | CV | — | STEPS track 1: the step's velocity, 0 to 1 (kept until the next note) |
| `steps1.cv`<br>`steps2.cv`<br>`steps3.cv`<br>`steps4.cv` | out | CV | — | STEPS track 1: the step's CV value, 0 to 1 (kept until the next step) |
<!-- modules:STEPS,Steps tab end -->

**Typical use**: a bass line on track 1 played by the keys, a melody on track 2 whose stepsN.pitch drives VCO 3
alone (a cable), the CV of track 4 on VCF 1 Cutoff. Start from Presets › Berlin school and change it, or press Rec
beside a track and play the notes in (step record: a chord is written when all its keys are up). While STEPS runs,
Rec records live: each key replaces the nearest step, Erase held makes the steps passing rests (live record).

## FM 6 tab

![The FM 6 tab](images/modules/fm6-tab.png)

All of [FM 6](#fm-6) on one page (Tab box, or *Edit…* on its panel; of Synth 2 while Synth 2 is edited; *◀ Synth* at the
left of the strip or Esc goes back). Left the algorithm as boxes: the thick ones at the
bottom are heard, the others bend the operators below them; ◀ ▶ or the list choose another. The box title says where the
feedback goes, e.g. "Algorithm 5: feedback 6 → 6": the orange loop (FB, arrow) takes one operator's own output back
into its own input (or a higher one's: 4 → 6 in algorithm 4), not the combined output; *Feedback* under the drawing sets how much.
*Edit as Custom* copies the algorithm so you can wire it yourself: drag from an operator to a lower number to bend it,
to *Out* to hear it (a modulator may be heard too), to itself (out and back) or a higher number for the one feedback;
click a line to remove it, or use *Wire* for the selected operator. Dashed boxes reach Out nowhere and cost nothing.
Right the six operators side by side, each a column with three small modules — *Pitch* (Ratio, Fine, Fixed, Frequency;
pink as the VCOs), *Level* (Level, Velocity, Key scale; green as the VCAs) and *ENV* (blue as the ENV panels: its curve,
the key held 1 second, and Delay, Attack, Decay, Sustain, Release as faders; its *Presets* puts an ENV preset, built-in
or your own, on that operator's five times). The blue *Curves (all six ENV)* module at the bottom of the left column holds the three curve shapes (Attack,
Decay, Release) shared by all six, with an example envelope drawn with them. In *View size*
Compact the tab fits a 1280-wide window: labels beside their controls, the ENV box's Presets in its title band, smaller
values (Compact H only narrower, Compact V only shorter).

![The FM 6 tab in Compact view, 1280 × 720](images/modules/fm6-tab-compact.png) A click in a column
selects that operator: *Copy* and *Paste* carry all its settings to another one. *Presets* sets all of FM 6 but On: Init, E-piano,
Tubular bells, Brass, Bass, Marimba, Harpsichord, Clavinet, Organ, Glass pad, Log drum,
Celesta, Singing bowl, Balafon, Harmonium, Santur, Timpani, Ney, Cor anglais, the woodwinds Flute, Piccolo, Recorder,
Pan flute, Shakuhachi, Bansuri, Clarinet, Bass clarinet, Alto sax, Tenor sax, Oboe, Bassoon, Duduk, and your own. Each but
Init is also an instrument, e.g. *Presets › Keyboards › E-piano (FM 6)* or *Presets › Woodwinds › Alto sax (FM 6)*, with
the envelope, mixer and effects that go with it (the woodwinds: their breath from ADDITIVE, 8 voices).

<!-- modules:FM 6 tab begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Attack curve | `fm6.attackcurve` | -100 to 100 % | 0 % | Attack curve for all six operators: 0 straight; + fast at first, then slow; - slow at first, then fast |
| Decay curve | `fm6.decaycurve` | -100 to 100 % | 0 % | Decay curve for all six operators: 0 straight; + fast at first, then slow; - slow at first, then fast |
| Release curve | `fm6.releasecurve` | -100 to 100 % | 0 % | Release curve for all six operators: 0 straight; + fast at first, then slow; - slow at first, then fast |
| Ratio | `fm6.ratio1` … `fm6.ratio6` | 18 choices: 0.5 … 16 | 1 | The operator's pitch as a multiple of the key's. Whole numbers sound harmonic, 3.5 or Fine away from 0 like bells and metal |
| Fine | `fm6.fine1` … `fm6.fine6` | -0.5 to 0.5 | 0 | Added to Ratio: a little (0.002) beats slowly against the others, more makes the sound inharmonic |
| Fixed | `fm6.fixed1` … `fm6.fixed6` | Off / On | Off | On: the operator stays at its Frequency whatever key is played (drums, breath, clicks). Off: it follows the key at its Ratio |
| Frequency | `fm6.freq1` … `fm6.freq6` | 1 to 8000 Hz | 440 Hz | The operator's pitch while Fixed is On |
| Level | `fm6.level1` … `fm6.level6` | 0 to 100 % | 0 % (`fm6.level1` 100 %) | On a carrier how loud it is; on a modulator how strongly it bends the operators it feeds: the brightness (100 % = index 10; high keys get less, against aliasing) |
| Delay | `fm6.delay1` … `fm6.delay6` | 0 to 5 seconds | 0 seconds | The wait from the key to the start of the operator's envelope |
| Attack | `fm6.attack1` … `fm6.attack6` | 0 to 5 seconds | 5 ms | The time from the operator's start to its full level |
| Decay | `fm6.decay1` … `fm6.decay6` | 0 to 10 seconds | 500 ms | The time from full level down to Sustain; on a modulator the sound mellows in this time |
| Sustain | `fm6.sustain1` … `fm6.sustain6` | 0 to 100 % | 100 % | The part of its level the operator holds while the key stays down |
| Release | `fm6.release1` … `fm6.release6` | 0 to 10 seconds | 200 ms | The time from the key let go to silence. ENV 1 closes the VCA, so set its Release at least as long |
| Velocity | `fm6.velocity1` … `fm6.velocity6` | 0 to 100 % | 0 % | How much soft notes lower the operator's level: on a carrier softer, on a modulator darker |
| Key scale | `fm6.keyscale1` … `fm6.keyscale6` | -100 to 100 % | 0 % | Its level per octave from C4: at -100 % half an octave up and double an octave down, + the other way. A little - on modulators keeps high notes from getting harsh |
| Operator n goes to | `fm6.route1` … `fm6.route6` | 2 to 64 choices: none … to 1 2 3 4 5 Out | Out, to 1, Out, to 3, to 4, to 5 | Used by Algorithm Custom: where the operator goes: to Out (heard), to lower operators (bends them), both or none. Set by dragging in the drawing |
| Feedback from | `fm6.feedbackfrom` | none / 1 / 2 / 3 / 4 / 5 / 6 | 6 | Used by Algorithm Custom: the operator whose output is fed back; none: no feedback |
| Feedback to | `fm6.feedbackto` | 1 / 2 / 3 / 4 / 5 / 6 | 6 | Used by Algorithm Custom: the operator the feedback bends: the same or a higher one; a lower choice counts as the same |
<!-- modules:FM 6 tab end -->

## Additive tab

![The Additive tab](images/modules/additive-tab.png)

The editor of [ADDITIVE](#additive) (of Synth 2 while Synth 2 is edited; *◀ Synth* or Esc goes back): the nine sines as rows of bars — choose a row (Level, Delay, Attack, Decay,
Sustain, Release, LFO depth, LFO delay, Ratio) and drag across the bars to draw it; below, each sine's level over
time. Around it: the Set (the sines' pitches), the curves, and the macros for breath, chiff, vibrato and more.

<!-- modules:Additive tab begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Set | `additive.set` | Organ / Harmonic / Odd / Bell | Harmonic | The sines' ratios to the note: Harmonic 1-9 (flutes, recorders), Organ (drawbar footages), Odd 1, 3, 5 ... (clarinet-like), Bell (inharmonic) |
| Custom ratios | `additive.custom` | Off / On | Off | Custom ratios: On plays the sines at the Ratio row's values (0.25-16 x the note; inharmonic sounds such as gamelan bars, steel pan, kalimba tines) instead of the Set's. Fill adds nothing then |
| LFO rate | `additive.lforate` | 0.05 to 20 Hz | 5 Hz | The LFO's rate, for all nine (each sine starts at its own phase) |
| Attack curve | `additive.attackcurve` | -100 to 100 % | 0 % | Attack curve for all nine: 0 straight; + fast at first, then slow; - slow at first, then fast |
| Decay curve | `additive.decaycurve` | -100 to 100 % | 0 % | Decay curve for all nine: 0 straight; + fast at first, then slow; - slow at first, then fast |
| Release curve | `additive.releasecurve` | -100 to 100 % | 0 % | Release curve for all nine: 0 straight; + fast at first, then slow; - slow at first, then fast |
| Spread | `additive.spread` | 0 to 100 % | 0 % | Spread: the higher sines start later (sine 9 up to 0.25 s after sine 1), on top of each Delay |
| Chiff | `additive.chiff` | 0 to 100 % | 0 % | Chiff: a short burst on the upper sines at the start of each note (the 'tu' of a recorder) |
| Key tilt | `additive.keytilt` | -100 to 100 % | 0 % | Key tilt: per octave above C4 the upper sines louder (+) or softer (-); below C4 the other way |
| Velocity | `additive.velocity` | 0 to 100 % | 0 % | Velocity: soft notes darker and slower to start, hard notes brighter and faster |
| Vary | `additive.vary` | 0 to 100 % | 0 % | Vary: each note a little different (attack, decay, release and each sine's level at random) |
| Vibrato depth | `additive.vibdepth` | 0 to 100 % | 0 % | Vibrato depth: the pitch of all nine, 100 % = +-50 cents |
| Vibrato delay | `additive.vibdelay` | 0 to 5 seconds | 0 seconds | Vibrato delay: none for the first half, then fading in up to this time after the note-on |
| Vibrato rate | `additive.vibrate` | 0.5 to 12 Hz | 5.5 Hz | Vibrato rate: how many times a second the pitch swings |
| Breath | `additive.breath` | 0 to 100 % | 0 % | Breath: noise through a band filter that follows the pitch (the air of a flute), on its own envelope |
| Breath tone | `additive.breathtone` | 1 to 8 x | 2 x | Breath tone: the band's centre as a multiple of the note's pitch |
| Breath width | `additive.breathwidth` | 0.5 to 20 Q | 3 Q | Breath width: the band's Q; low = wide and airy, high = narrow and whistling |
| Fill | `additive.fill` | 0 to 100 % | 0 % | Fill: the harmonics above sine 9 (10-24; Odd: 19-47), softer the higher, on sine 9's envelope; ADDITIVE Bright moves it. For low reeds and organ pipes. Bell: none |
| Breath Attack | `additive.breathattack` | 0 to 5 seconds | 20 ms | Breath attack: the time from the key until the air is at its full level |
| Breath Decay | `additive.breathdecay` | 0 to 5 seconds | 300 ms | Breath decay: the time from full air down to Breath sustain |
| Breath Sustain | `additive.breathsustain` | 0 to 100 % | 30 % | Breath sustain: the air that stays while the key is held |
| Breath Release | `additive.breathrelease` | 0 to 10 seconds | 200 ms | Breath release: the time the air takes to die away after the key is let go |
| Level | `additive.level1` … `additive.level9` | 0 to 100 % | 0 % (`additive.level1` 100 %) | Show and draw each sine's loudness |
| Delay | `additive.delay1` … `additive.delay9` | 0 to 5 seconds | 0 seconds | Show and draw each sine's wait from the key to the start of its envelope |
| Attack | `additive.attack1` … `additive.attack9` | 0 to 5 seconds | 10 ms | Show and draw each sine's attack: the time from its start to full level |
| Decay | `additive.decay1` … `additive.decay9` | 0 to 5 seconds | 300 ms | Show and draw each sine's decay: the time from full level down to its Sustain |
| Sustain | `additive.sustain1` … `additive.sustain9` | 0 to 100 % | 100 % | Show and draw each sine's sustain: the level it holds while the key stays down |
| Release | `additive.release1` … `additive.release9` | 0 to 10 seconds | 300 ms | Show and draw each sine's release: the time from the key let go to silence |
| LFO depth | `additive.lfodepth1` … `additive.lfodepth9` | 0 to 100 % | 0 % | Show and draw how much the shared LFO swings each sine's level (a slow shimmer; each sine at its own phase) |
| LFO delay | `additive.lfodelay1` … `additive.lfodelay9` | 0 to 5 seconds | 0 seconds | Show and draw each sine's wait from the key before its LFO fades in |
| Ratio | `additive.ratio1` … `additive.ratio9` | 0.25 to 16 x | 1 x, 2 x, 3 x, 4 x, 5 x, 6 x, 7 x, 8 x, 9 x | Show and draw each sine's ratio to the note (log scale), used while Custom is On |
<!-- modules:Additive tab end -->

**Typical use**: Presets › Recorder, then raise Breath for more air; draw a shorter Decay on the upper sines for a
plucked sound. Tutorial: Lesson 2.

## Effects tab

![The Effects tab](images/modules/effects.png)

The sound of OUT goes through four [effects](Terms.md#effect) in a row, then to MAIN (the speakers). The order can
be changed (drag a panel); Mix 0 % leaves an effect out (not run). SYNTH and MAIN are the ends of the chain:

<!-- modules:SYNTH begin -->
| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `out.out` | out | audio | to comb.in | All voices summed, panned and at Volume: into the effects |
<!-- modules:SYNTH end -->

<!-- modules:MAIN begin -->
| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `main.in` | in | audio | from reverb.out | The sound to the speakers (after the limiter). Normally the last effect in the effect order |
<!-- modules:MAIN end -->

Tutorial: Lesson 9.

### COMB

![COMB](images/modules/comb.png)

A [comb filter](Terms.md#comb): a very short delay fed back, which rings at a pitch. Metallic, flanger-like or
string-like sounds.

<!-- modules:COMB begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Freq | `comb.freq` | 20 to 5000 Hz | 440 Hz | Comb frequency: the resonances lie at its multiples (hollow, tube-like) |
| Key | `comb.key` | 0 to 100 % | 0 % | Key tracking: at 100 % the frequency follows the newest note one octave per octave (from C4) |
| Feedback | `comb.feedback` | -95 to 95 % | 50 % | Positive: resonances at every multiple; negative: at the odd ones (clarinet-like). 0 = off |
| Damping | `comb.damping` | 0 to 100 % | 20 % | Softens the high resonances |
| Mix | `comb.mix` | 0 to 100 % | 0 % | Dry/wet: 0 = off (the input passes unchanged), 100 % = only the comb |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `comb.in` | in | audio | from out.out | The sound into the effect. Normally the previous one in the effect order (first: the synth's OUT) |
| `comb.out` | out | audio | to ensemble.in | The sound after the effect |
<!-- modules:COMB end -->

**Typical use**: Key 100 % so it rings at the note played; negative Feedback for a hollow sound. Tutorial: Lesson 9.

### ENSEMBLE

![ENSEMBLE](images/modules/ensemble.png)

A string [ensemble](Terms.md#ensemble) chorus: several slowly moving copies of the sound make it wide and full,
like the string machines of the 1970s.

<!-- modules:ENSEMBLE begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Depth | `ensemble.depth` | 0 to 100 % | 60 % | How far the three chorus lines sweep: more = wider and more moving |
| Rate | `ensemble.rate` | 0.15 to 2.4 Hz | 0.6 Hz | Speed of the slow sweep; the fast shimmer runs 10 times faster |
| Shimmer | `ensemble.shimmer` | 0 to 100 % | 40 % | The fast sweep's share: 0 = a slow chorus, 100 % = the full string-machine shimmer |
| Mix | `ensemble.mix` | 0 to 100 % | 0 % | Dry/wet: 0 = off (the input passes unchanged), 100 % = only the ensemble |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `ensemble.in` | in | audio | from comb.out | The sound into the effect. Normally the previous one in the effect order (first: the synth's OUT) |
| `ensemble.out` | out | audio | to delay.in | The sound after the effect |
<!-- modules:ENSEMBLE end -->

**Typical use**: Presets › Solina on a saw pad; a little on an electric piano. Tutorial: Lesson 9.

### DELAY

![DELAY](images/modules/delay.png)

An echo: the sound comes back after Time, softer each time ([Feedback](Terms.md#feedback)); Spread sends the
echoes left and right (ping-pong).

<!-- modules:DELAY begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Time | `delay.time` | 0 to 2 seconds | 350 ms | Echo time; moving it while echoes ring bends their pitch (tape-like glide) |
| Feedback | `delay.feedback` | 0 to 95 % | 35 % | How much of each echo comes back: more = more repeats |
| Damping | `delay.damping` | 0 to 100 % | 30 % | Each repeat darker than the one before |
| Spread | `delay.spread` | 0 to 100 % | 50 % | 0 = each side echoes itself; 100 % = ping-pong between left and right |
| Mix | `delay.mix` | 0 to 100 % | 0 % | Dry/wet: 0 = off (the input passes unchanged), 100 % = only the echoes |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `delay.in` | in | audio | from ensemble.out | The sound into the effect. Normally the previous one in the effect order (first: the synth's OUT) |
| `delay.out` | out | audio | to reverb.in | The sound after the effect |
<!-- modules:DELAY end -->

**Typical use**: Time 350 ms, Feedback 35 %, Mix 20 % for a lead; Slapback (one short echo) for a guitar. Tutorial: Lesson 9.

### REVERB

![REVERB](images/modules/reverb.png)

The sound of a room or hall: thousands of reflections that die away. Size sets how long, Damping how dark it
gets, Pre-delay the gap before it starts.

<!-- modules:REVERB begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Type | `reverb.type` | Classic / Hall | Hall | Reverb engine. Hall: smooth, dense tail without a metallic ring (new sounds). Classic: the reverb of LMW-Synth 1.7 and before (older patches keep it). |
| Size | `reverb.size` | 0 to 100 % | 50 % | Room size: longer decay when larger (Hall: about 0.3 s to 12 s) |
| Damping | `reverb.damping` | 0 to 100 % | 50 % | High-frequency damping of the reflections: darker when higher |
| Width | `reverb.width` | 0 to 100 % | 100 % | Stereo width of the reverb: 0 = mono, 100 % = widest |
| Pre-delay | `reverb.predelay` | 0 to 0.2 seconds | 0 seconds | A gap before the reverb starts (0-200 ms): voices and solo instruments stay clear |
| Mix | `reverb.mix` | 0 to 100 % | 0 % | Dry/wet balance: 0 = off (no reverb at all), 100 % = only reverb |

| Socket | In / out | Type | Normally | What it is for |
|---|---|---|---|---|
| `reverb.in` | in | audio | from delay.out | The sound into the effect. Normally the previous one in the effect order (first: the synth's OUT) |
| `reverb.out` | out | audio | to main.in | The sound after the effect |
<!-- modules:REVERB end -->

**Typical use**: Presets › Concert hall with Mix 25 % for strings; Small room for drums. Tutorial: Lesson 9.

### Effect order

<!-- modules:Effect order begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Order | `effects.order` | 24 choices: comb, ensemble, delay, reverb … reverb, delay, ensemble, comb | comb, ensemble, delay, reverb | The order of COMB, ENSEMBLE, DELAY and REVERB in the effects chain: drag an effect's panel left or right on the Effects tab (or arrow keys, or right-click its title: move menu) |
<!-- modules:Effect order end -->

## Sound routing

![The Sound routing page](images/modules/routing.png)

A second sound, Synth 2 (the [LAYER](Terms.md#layer)), played with the first: on every key (Layer), split over the
keyboard (Split low / high) or on MIDI channel 2. Choose its sound with Synth 2 › Sound; edit it on the tabs Synth
2, Matrix 2 and Schematic 2. See [Sound routing](Terms.md#sound-routing).

<!-- modules:Sound routing begin -->
| Setting | Parameter | Range | Default | What it does |
|---|---|---|---|---|
| Level | `layer.level` | 0 to 100 % | 70 % | How loud Synth 2 is next to Synth 1 |
| Transpose | `layer.transpose` | -24 to 24 | 0 | Synth 2's notes this many semitones up or down (12 = an octave) |
| Detune | `layer.detune` | -50 to 50 cents | 0 cents | Synth 2 a few cents off: a fuller, chorus-like sound |
| Mode | `layer.mode` | Layer / Split low / Split high / Channel 2 | Layer | Layer: every key plays both. Split low: below the split key Synth 2, from it Synth 1. Split high: the other way round. Channel 2: MIDI channel 2 plays Synth 2, every other channel (and the on-screen and computer keys) Synth 1. |
| Split Key | `layer.split` | 97 choices: C0 … C8 | C4 | The split key (Split low / high): also by dragging on the bar below, and marked on the keyboard |
<!-- modules:Sound routing end -->

**Typical use**: the String section with a Choir (aah) layer at Level 50 %; a bass below C3 and a piano above it
(Split low). Tutorial: Lesson 4.

## Matrix

![The Matrix tab](images/modules/matrix.png)

All connections in one grid, like the pin matrix of the EMS VCS3: a row per input, a column per output. A
filled cell is a [cable](Terms.md#cable) with its level, a ring the normalled connection. It shows the same patch as
the sockets on the panels (the effects have a small matrix of their own on the Effects tab). Modules without a cable or
normal connection that do nothing yet are folded into a narrow band (click to open; right-click a label: Collapse,
Expand all, Collapse unused); a grid larger than the window scrolls (wheel, Shift + wheel), the names stay at the
edges. See [Matrix](Terms.md#matrix). Tutorial: Lesson 6.

## Schematic

![The Schematic tab](images/modules/schematic.png)

The patch as a drawing: a block per module, the sound flowing left to right, each connection a line; dotted arrows
are links made by a setting (key tracking, the sequencers' notes). Right-click a block (or select it and press
Enter) to open its panel beside it; Ctrl + wheel zooms. The effects have their own Schematic on the Effects tab. See [Schematic](Terms.md#schematic). Tutorial: Lesson 1 and 8.
