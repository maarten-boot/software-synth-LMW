# LMW-Synth terms

The words LMW-Synth uses, in plain English, by topic. Each term says where you find it in the
program and which other terms go with it. In the program: Menu › Terms... (with a Find field); select a term's text and
copy it (Ctrl+C), or right-click › Copy term / Copy all shown. Every module with all its settings and sockets: the
[module reference](Modules.md).

## Basics

### Synthesizer
An instrument that makes its sound electronically from simple waves, which you then shape: filter
them, give them a start and an end, let them move. LMW-Synth works like the classic analogue
synthesizers, in software.

Where: the whole program.

See also: [Module](#module), [Patch](#patch), [Voice](#voice)

### Semi-modular
Everything is already connected in a sensible way, so it plays at once; with cables you change or
add connections. A fully modular synthesizer plays nothing until you patch it.

Where: the Synth, Matrix, Schematic and Effects tabs.

See also: [Normalled](#normalled), [Cable](#cable), [Patch](#patch)

### Module
One building block with one job, such as a VCO, a VCF or an envelope. Each module is a panel with
faders and sockets.

Where: the panels on the Synth and Effects tabs; the blocks on the Schematic tab and the Effects tab's Schematic.

See also: [Panel](#panel), [Socket](#socket), [Rack](#rack)

### Panel
The box of one module on the Synth or Effects tab: its title bar (in the module's colour), its faders
and choices, and its sockets at the bottom. Drag the title bar to move the panel.

Where: Synth and Effects tabs.

See also: [Module](#module), [Rack](#rack), [Fader](#fader)

### Tab
One page of the window: Synth, Matrix, Schematic, [Synth 2](#synth-2) / Matrix 2 / Schematic 2 for the layer,
[Sound routing](#sound-routing), Effects, Drums, Notes, (in the standalone app) Assistant and [Additive](#additive). Choose one in the tab
box at the left of the header (right of Menu; Effects and Sound routing also have their own buttons beside it,
pressed while shown, click again to go back), or with Ctrl+1 … Ctrl+9, Ctrl+0 for the first ten (in the box's order; on the
Schematic Ctrl+0 resets the zoom); Ctrl+PageDown / Ctrl+PageUp go to the next / previous one. The strip under the
header has buttons for the four most used on every tab: Synth, Schematic, Matrix, Notes (with a LAYER sound also
Synth 2; editing Synth 2: Synth 1, Synth 2, Schematic 2, Matrix 2, Notes); the shown one is pressed.

Where: the tab box in the header; the Effects and Sound routing buttons; the buttons in the strip under the header.

See also: [Schematic](#schematic), [Panel](#panel)

### Fader
A sliding control (vertical on the panels) that sets one value. Drag it, use the arrow keys, or type
a value in the box below it; double-click for its default.

Where: every panel.

See also: [Scale](#scale), [Undo](#undo)

### Voice
One complete copy of the sound engine, playing one note. With 8 voices you can play 8 notes at once;
each voice has its own VCOs, filters and envelopes.

Where: KEYS › Voices.

See also: [Polyphony](#polyphony), [Note](#note), [Load](#load)

### Load
How much of the computer's time the synth needs: "CPU 7 %" in the header is the share of the time each
block of sound may take. Above 70 %, or after a dropout (a block that took too long: a click or a gap),
it turns red. More voices and effects cost more; its hover text also shows the voices playing and the
memory used.

Where: the header, left of Undo.

See also: [Voice](#voice), [Polyphony](#polyphony)

### Polyphony
Playing several notes at once. LMW-Synth has up to 32 voices; when all are in use, a new note takes
one of them over.

Where: KEYS › Voices.

See also: [Voice](#voice)

### Patch
The whole sound: every fader and choice, the cables, the notes you wrote and, when you moved them,
the Schematic positions. Also the file it is saved in.

Where: header › Save..., Load...; Patch: <name> in the header.

See also: [Patch file](#patch-file), [Instrument preset](#instrument-preset), [Cable](#cable)

### Preset
A ready-made setting you can choose from a menu: a whole instrument (header › Presets) or one
module (the Presets button in a panel's title bar).

Where: header › Presets; Presets in the title bars.

See also: [Instrument preset](#instrument-preset), [Module preset](#module-preset)

### Natural range
The keys between which an instrument preset sounds most like the real instrument. All other keys play too, but a real
celesta or timpani does not go there, so it sounds less true.

Where: the line above the notes on the Notes tab, while an instrument preset is loaded (not for the Synth family);
under it where the instrument comes from, a line of its history and how it is normally played (also in
[Instruments](Instruments.md)).

See also: [Instrument preset](#instrument-preset)

## Sound sources

### Drawbar
On an organ, a slider that sets how loud one pitch (one "foot" length: 16', 8', 4' ...) sounds; pulling several
together builds the tone. The SINES panel's 9 Level faders work the same way.

Where: SINES (Synth tab, 4th row).

See also: [Sines](#sines), [VCO](#vco)

### Sines
A VCO wave made of 9 sines at set ratios to the note (Organ: the drawbar pitches; Harmonic; Odd; Bell), each
with its own level on the SINES panel; Shape bends each sine brighter (as on the Sine wave) and tilts towards the high ones, Chain lets each sine bend the next
(brighter, FM-like). Used for organs and bells. Each VCO can have its own sines (like the two manuals of an
organ): pick the VCO on the SINES panel and set Same to Own; As VCO 1 plays VCO 1's sines. The panel shrinks to
one column while no VCO uses Sines (a click opens it).

Where: VCO 1–3 › Wave › Sines; the SINES panel; every setting: [module reference](Modules.md#sines).

See also: [Drawbar](#drawbar), [Waveform](#waveform), [PM](#pm)

### Additive
Building a sound from sines added together, each its own overtone with its own loudness over time.

ADDITIVE (per voice) has 9 sines at the ratios of a Set (Harmonic: 1, 2, 3 … × the note), and for each:
- a Level;
- an envelope (Delay, Attack, Decay, Sustain, Release);
- an LFO that makes its loudness waver (Depth, and a Delay before it starts).

So the overtones can come in one after the other and breathe, as in a flute or recorder; unlike
[Sines](#sines), where all nine follow the one envelope of the VCA.

With Custom On the nine sines play at ratios of your own (the Ratio row, 0.25–16 × the note) instead of the
Set's: for struck metal, whose overtones are not whole multiples (a gamelan bar 1, 2.76, 5.40, 8.93; a
vibraphone bar 1, 4, 10).

Macros on the Additive tab change all nine at once: Spread, Chiff (the short burst of overtones at a note's
start), Key tilt, Velocity, Vary, Vibrato.
- Breath adds noise in a band that follows the note (the air), with its own envelope.
- Fill adds the overtones above the 9th, softer the higher.
- The sockets Bright and Mix take a CV: Bright more (+) or fewer (−) upper overtones, Mix from the low sines
  (−) to the high ones (+).

Presets with it:
- Woodwinds › Recorder (additive), Flute (additive), Pan flute (additive), Ocarina, Clarinet (additive), Oboe
  (additive), Shakuhachi (additive), Bansuri (additive), Duduk (additive);
- Brass › Trumpet (additive), French horn (additive), Trombone;
- Strings › Erhu (additive);
- Plucked & mallets › Koto (additive), Kalimba (additive), Gamelan (additive), Steel pan (additive),
  Vibraphone (additive) (the last three and Kalimba with Custom ratios);
- Keyboards › Organ (additive), Bells (additive).

Where: ADDITIVE (Synth tab, 4th row: On, Level, Edit...) and the Additive tab (the bars and the drawing of the
nine envelopes); it sounds through MIX 2 › Level 3; every setting: [module reference](Modules.md#additive).

See also: [Sines](#sines), [Envelope](#envelope), [Drawbar](#drawbar)

### VCO
Voltage-controlled oscillator: makes the raw tone, a wave repeating at the note's pitch. LMW-Synth
has three per voice (VCO 1–3), mixed in the MIXER.

Where: the VCO 1, VCO 2, VCO 3 panels; every setting: [module reference](Modules.md#vco-1-vco-2-vco-3).

See also: [Waveform](#waveform), [Tune](#tune), [Octave](#octave), [FM](#fm), [PM](#pm), [Mixer](#mixer)

### Waveform
The shape of one cycle of a wave; it sets the basic colour of the tone. Sine is pure, triangle soft,
square hollow (clarinet-like), saw bright (strings, brass), pulse thin and nasal.

Where: a VCO's Wave choice; an LFO's Wave choice.

See also: [VCO](#vco), [LFO](#lfo), [Shape](#shape)

### Shape
Bends the wave: a square becomes a narrow pulse (pulse-width modulation, PWM, when an LFO moves it), a
triangle leans towards a saw, a saw doubles (an octave up at 100 %), a sine gets brighter (with Sines: each
sine, and the high sines louder), a pulse narrower. 0 is the plain wave. An LFO on the Shape socket
makes the sound move and shimmer.

Where: VCO › Shape and its socket; LFO › Shape (under Wave) and its socket.

See also: [Waveform](#waveform), [LFO](#lfo)

### Octave
Twelve semitones: the same note, twice or half the pitch. A VCO's Oct choice moves it −2 … +2
octaves.

Where: VCO › Oct.

See also: [Tune](#tune), [Semitone](#semitone)

### Semitone
The step between two neighbouring keys on the keyboard (twelve in an octave). The VCO Tune and FM
faders count in semitones (st).

Where: VCO › Tune, VCO › FM.

See also: [Tune](#tune), [Octave](#octave)

### Tune
Shifts a VCO up or down a little, up to ±7 semitones. Two VCOs a fraction apart (e.g. +0.1 and
−0.08 st) beat against each other and sound wide: the classic "detune".

Where: VCO › Tune.

See also: [Semitone](#semitone), [VCO](#vco)

### Noise
A sound without pitch: hiss. White noise is bright, pink softer, brown dull. Good for breath, wind,
drums. The NOISE module also gives random steps (Rand).

Where: the NOISE panel; MIXER › Noise; every setting: [module reference](Modules.md#noise).

See also: [Random](#random), [Mixer](#mixer)

### Random
NOISE's Rand output: a new random value at Rate per second, held in between (or smoothed with
Smooth). Patched to a filter it gives the "sample and hold" bleeps.

Where: NOISE › Rate, Smooth, Rand socket.

See also: [Noise](#noise), [Modulation](#modulation)

### FM
Frequency modulation: one signal moves a VCO's pitch up and down. Slow and small it is vibrato; fast
and large it makes bell-like, metallic tones. A VCO's FM fader sets how far (in semitones); LFO 1 is
connected to it from the start.

Where: VCO › FM fader and socket.

See also: [PM](#pm), [Vibrato](#vibrato), [LFO](#lfo)

### PM
Phase modulation: one signal moves a VCO's phase instead of its pitch. With another VCO as the source
it gives the clear, glassy tones of electric pianos and bells.

Where: VCO › PM fader and socket.

See also: [FM](#fm), [VCO](#vco), [Op FM](#op-fm)

### Op FM
A VCO wave: a sine (the carrier) whose phase is bent by a second sine of its own (the modulator), as on the
classic FM synthesizers — bells, electric pianos, brass and basses from one VCO, without cables. Its settings are
on the OPERATOR panel: Ratio, Fine, Index and Feedback. Shape bends the modulator from a sine towards a
half-sine; Oct, Tune, FM and PM work on the carrier as on any wave. High notes get a lower Index on their own,
so they do not alias.

Where: VCO › Wave › Op FM; settings in OPERATOR.

See also: [Operator](#operator), [Ratio](#ratio), [Index](#index), [PM](#pm)

### Operator
On FM synthesizers a sine oscillator with its own envelope. The module FM 6 has six of
them. The panel OPERATOR is the modulator of the VCOs set to Op FM. Its VCO box picks which VCO's settings it shows (each VCO has its own); its Idx 1 / 2 / 3 sockets
are the three VCOs' Index inputs. Dashed (no effect) while no VCO in use plays Op FM.

Where: OPERATOR panel, 4th row, beside SINES.

See also: [Op FM](#op-fm), [Ratio](#ratio), [Index](#index)

### Ratio
In Op FM the modulator's pitch as a multiple of the VCO's (0.5 to 16). Whole numbers give harmonic tones
(1: brass and strings, 2: hollow, reed-like); 3.5 and Fine away from 0 give bells, gongs and metal.

Where: OPERATOR › Ratio and Fine.

See also: [Op FM](#op-fm), [Index](#index)

### Algorithm
On FM synthesizers with several operators: the plan that connects them. FM 6 has 32, numbered as on the classic
six-operator synths. In plan 5 three pairs sound side by side, in plan 1 a chain of four makes one bright tone, in
plan 32 all six are heard as plain sines. One operator in each plan can also bend itself (Feedback): its own output
goes back into its own input (in plans 4 and 6 into operator 6's), not the sum of the carriers; the FM 6 tab draws
the loop in orange and names it in the title, e.g. "feedback 6 → 6".
After 32 comes *Custom*: your own plan, wired in the drawing of the FM 6 tab.

Where: FM 6 › Algorithm; the FM 6 tab draws it.

See also: [Operator](#operator), [Carrier](#carrier), [Modulator](#modulator)

### Carrier
An operator that is heard. Its Level is its loudness, its envelope the shape of the note. FM 6 adds all carriers of
the plan together.

Where: FM 6 › Algorithm decides which operators are carriers.

See also: [Modulator](#modulator), [Algorithm](#algorithm)

### Modulator
An operator that is not heard itself but bends the phase of another one. Its Level is the brightness it gives (100 %
is an Index of 10), and its envelope moves that brightness: a fast decay makes a bright strike that mellows.

Where: FM 6, the operators that are not carriers in the plan; OPERATOR for a VCO on Op FM.

See also: [Carrier](#carrier), [Index](#index), [Algorithm](#algorithm)

### Fixed frequency
An FM 6 operator with Fixed on stays at one Frequency on every key instead of following it: a knock or a click under
each note, breath, drums.

Where: the FM 6 tab: each operator's Fixed and Frequency.

See also: [Ratio](#ratio), [Operator](#operator)

### Index
In Op FM how strongly the modulator bends the carrier, 0 to 10: the brightness. 0 is a pure sine; around 1–3
warm and clear, higher harsh. The Index input adds to the fader (1.0 = +10): ENV 2 there makes a note bright at
its start and mellow as it rings, keys.vel makes harder notes brighter.

Where: OPERATOR › Index; sockets OPERATOR › Idx 1 / 2 / 3 (vco1.index … vco3.index).

See also: [Op FM](#op-fm), [Ratio](#ratio), [Envelope](#envelope)

### Mixer
Adds the three VCOs and the noise together, each at its own level, before the filters.

Where: the MIXER panel; every setting: [module reference](Modules.md#mixer).

See also: [VCO](#vco), [Noise](#noise), [VCF](#vcf), [MIX 2](#mix-2)

### MIX 2
A second mixer after the filters (and FORMANT), with a level and a pan for each of its four inputs. In 1
gets FORMANT, In 2 the RESONATOR, In 3 ADDITIVE and In 4 FM 6; each also takes cables, e.g. VCF 1 left and VCF 2 right, so the VCOs of
one voice can sit apart and each filter can have its own input. While an input is off the centre the voice is stereo from here through the VCA to OUT.

Where: the MIX 2 panel; Presets › Woodwinds › Choral flute uses it; every setting: [module reference](Modules.md#mix-2).

See also: [Mixer](#mixer), [Pan](#pan), [Stereo](#stereo)

## Filters

### VCF
Voltage-controlled filter: takes away part of the sound — usually the highs, making it darker. It is
the main tool to shape the tone. LMW-Synth has two (VCF 1 and VCF 2), in a row or side by side.

Where: the VCF 1 and VCF 2 panels; every setting: [module reference](Modules.md#vcf-1-vcf-2).

See also: [Cutoff](#cutoff), [Resonance](#resonance), [Slope](#slope), [VCF routing](#vcf-routing)

### Cutoff
The frequency where a filter starts to work. A lowpass filter with a low cutoff sounds dark and
muffled; moving the cutoff while a note plays is the classic "wah" sweep.

Where: VCF › Cutoff; the Cut socket.

See also: [VCF](#vcf), [Resonance](#resonance), [Envelope](#envelope), [Key tracking](#key-tracking)

### Resonance
Makes a filter ring at its cutoff: a peak that sounds nasal or whistling; above about 91 % the filter
sings on its own — a sine at the cutoff, even with nothing at its input (set MIXER's levels to 0 and
play: Key 100 % makes it follow the keys). Its own output patched back into its input lowers the
resonance (at 100 % Reso a loop above about 40 % stops it).

Where: VCF › Reso; the Res socket.

See also: [Cutoff](#cutoff), [VCF](#vcf)

### Slope
How steeply a filter takes away what it removes: 24 dB per octave is steep and smooth, 12 softer, 6
gentle; 36 dB is the steepest and darkest, with a softer resonance.

Where: VCF › Slope.

See also: [dB](#db), [VCF](#vcf)

### Filter type
Which part a filter keeps: Lowpass keeps the lows (darker), Highpass the highs (thinner), Bandpass a
band around the cutoff (telephone-like), Notch everything except a band.

Where: VCF › Type.

See also: [VCF](#vcf), [Cutoff](#cutoff)

### Key tracking
The filter's cutoff follows the notes you play: higher notes open it, so they keep their brightness.

Where: VCF › Key.

See also: [Cutoff](#cutoff), [Keyboard](#keyboard)

### VCF routing
How the two filters are connected: Serial (VCF 1 then VCF 2) or Parallel (both get the mixer, their
outputs are mixed).

Where: VCF 2 › the Serial / Parallel choice.

See also: [VCF](#vcf), [Normalled](#normalled)

### Formant
The peaks in a sound's spectrum that make a vowel: our ears hear "a", "e", "o" from where they lie.
The FORMANT module filters the sound into a sung vowel.

Where: the FORMANT panel (Voice, Vowel, Reso, Mix; the sockets In, Vowel, Res, Out); every setting: [module reference](Modules.md#formant).

See also: [Vowel](#vowel), [VCF](#vcf)

### Vowel
The sung vowel the FORMANT module makes: A, E, I, O or U, gliding in between; the Vowel socket lets an
LFO or envelope move it.

Where: FORMANT › Vowel.

See also: [Formant](#formant), [Modulation](#modulation)

### dB
Decibel: a step in loudness. 6 dB is about twice (or half) the level; −inf is silence.

Where: OUT › Volume; VCF › Slope (dB per octave).

See also: [Slope](#slope), [Volume](#volume)

## Shaping over time

### Envelope
A shape that runs once per note: it rises when the key goes down and falls when it is released. ENV 1 shapes
the loudness (into the VCA), ENV 2 the filter; ENV 3 opens VCA 2, and ENV 4 is free, for whatever you patch it to.

Each ENV panel has three pages (the button at the left of its title, or right-click › Page):
- Basic: Attack, Decay, Sustain, Release;
- Shape: a curve for Attack, Decay and Release, and a drawing of the envelope;
- Time: Delay (a wait before the attack; a key let go in it plays nothing) and Vary (each note its own A, D and
  R, up to ±25 %, so repeated notes sound less mechanical).

Curve 0 is a straight line; + rises fast and then slowly (the soft swell of flutes and recorders), − starts
slowly; on a fall − gives a long tail.

Each FM 6 operator has an envelope of its own too: the blue ENV box in its column on the FM 6 tab, with the same
Delay, Attack, Decay, Sustain and Release; its Presets takes the ENV presets (in Compact view in the box's blue
title band).

Where: the ENV 1 → VCA, ENV 2 → VCF, ENV 3 and ENV 4 panels, the ENV box of each operator on the FM 6 tab; every setting: [module reference](Modules.md#env-1-env-2-env-3-env-4).

See also: [ADSR](#adsr), [VCA](#vca), [Cutoff](#cutoff), [Gate](#gate)

### ADSR
The four stages of an envelope. Attack: the time to rise; Decay: the time to fall to the Sustain
level, which holds while the key is down; Release: the time to fade after the key is let go.

Where: ENV › Attack, Decay, Sustain, Release.

See also: [Envelope](#envelope)

### Gate
An on/off signal: on while a key is held. It starts and stops the envelopes. Gate sockets have a
dashed ring (magenta).

Where: KEYS › Gate socket; ENV › Gate socket.

See also: [Envelope](#envelope), [Note](#note), [Socket](#socket)

### LFO
Low-frequency oscillator: a slow wave (below what you hear as a tone) that moves something else.
LFO 1 gives vibrato (pitch), LFO 2 tremolo (loudness). Its Delay lets it fade in after each note starts.

Where: the LFO 1 and LFO 2 panels; every setting: [module reference](Modules.md#lfo-1-lfo-2).

See also: [Vibrato](#vibrato), [Tremolo](#tremolo), [Rate](#rate), [Delayed vibrato](#delayed-vibrato), [Polarity](#polarity), [Modulation](#modulation)

### Polarity
Which way an LFO swings: ± from −1 to +1 (up and down, the usual), + from 0 to +1 (only up), − from −1 to 0
(only down). + is handy where a signal adds to a fader at its end: an LFO on VCA CV with Initial at 0
pulses from silence instead of being silent half the time.

Where: LFO 1 and LFO 2, the box under Delay (above the Out socket).

See also: [LFO](#lfo), [Control voltage (CV)](#control-voltage-cv)

### Rate
How fast an LFO (or the NOISE random steps) runs, in Hz: cycles per second.

Where: LFO › Rate; NOISE › Rate; the Rate sockets.

See also: [LFO](#lfo), [Hz](#hz)

### Hz
Hertz: times per second. A pitch of 440 Hz is the A above middle C; an LFO at 5 Hz wobbles five
times a second.

Where: VCF › Cutoff, LFO › Rate and other faders.

See also: [Rate](#rate), [Cutoff](#cutoff)

### Vibrato
A gentle, regular wobble of the pitch, as singers and violinists use. Here: LFO 1 on the VCOs' FM;
the FM fader sets how far.

Where: LFO 1; VCO › FM; the mod wheel adds more.

See also: [LFO](#lfo), [FM](#fm), [Mod wheel](#mod-wheel), [Delayed vibrato](#delayed-vibrato)

### Delayed vibrato
Vibrato that starts a moment after the note, as singers and violinists play it: the note begins
plain, then the wobble fades in. LFO 1 › Delay sets when it is at full depth (nothing for the first
half of that time, then a smooth fade-in); 0 = at once. LFO 2 has the same for tremolo. It counts per
note and works wherever the LFO goes into a voice (VCOs, VCFs, VCA); a cable from the LFO straight to OUT
or to an LFO's Rate input is not delayed (the LFO is used once there, for all notes).

Where: LFO 1 › Delay (LFO 2 › Delay for tremolo).

See also: [Vibrato](#vibrato), [LFO](#lfo), [Tremolo](#tremolo)

### Tremolo
A regular wobble of the loudness. Here: LFO 2 on the VCA's Mod input; VCA › Tremolo sets how deep.

Where: LFO 2; VCA › Tremolo.

See also: [LFO](#lfo), [VCA](#vca)

### VCA
Voltage-controlled amplifier: sets how loud each voice is, normally following ENV 1, so notes start
and end. Initial adds a level without any envelope, Velocity how much the key velocity counts.

VCA 2 (last row) is a second one, free for your own patches: ENV 3 opens it, and it works once a cable goes in and one
comes out.

Where: the VCA and VCA 2 panels; every setting: [module reference](Modules.md#vca-vca-2).

See also: [Envelope](#envelope), [Velocity](#velocity), [Tremolo](#tremolo), [MVCA](#mvca)

### MVCA
Mini VCA: a small amplifier with one fader (Level) and three sockets — In, CV and Out. Out is In times
CV times Level: the CV opens it (from 0 to 100 %), Level sets how far; with nothing at CV, Level alone is
a fixed volume. Use it to let an envelope or LFO control how much
of something goes somewhere: VCO 2 Out → MVCA 1 In, ENV 2 Out → MVCA 1 CV, MVCA 1 Out → VCO 1 PM, and
the PM (the brightness) follows the envelope — a bright attack that mellows, as in FM bells. There are
three, independent, per note. Nothing is connected until you patch them.

Where: the MVCA 1, MVCA 2 and MVCA 3 panels (before MIXER); every setting: [module reference](Modules.md#mvca-1-mvca-2-mvca-3).

See also: [VCA](#vca), [PM](#pm), [Envelope](#envelope)

### Velocity
How hard (fast) a key is struck, from a MIDI keyboard. It sets the loudness through the VCA (Velocity
fader) and can be patched elsewhere from KEYS › Vel.

Where: VCA › Velocity and Vel socket; KEYS › Vel.

See also: [VCA](#vca), [MIDI](#midi)

## Patching

### Socket
A round connection point at the bottom of a panel. White sockets are inputs, black ones outputs; a
plugged input has a black centre. The ring around it tells the type of signal: a solid ring (blue) for
audio, a double ring (orange) for a control voltage, a dashed ring (magenta) for a gate. Any output can
still go to any input; the ring says what the input is made for, and its hover text names the type.
Menu › Show socket rings switches the rings off (the hover text keeps the type).

Where: the bottom row of every panel; the ports on the Schematic (its legend shows the rings).

See also: [Input](#input), [Output](#output), [Cable](#cable), [Audio signal](#audio-signal), [Control voltage (CV)](#control-voltage-cv), [Gate](#gate)

### Stereo
Sound with a left and a right side. In LMW-Synth every voice is mono until OUT, which gives each voice
its own place left–right (Pan, Spread) before the voices are added; the effects then work in stereo.

Where: OUT › Pan and Spread; the Effects tab.

See also: [Pan](#pan), [Spread](#spread), [Effect](#effect)

### Pan
Where a sound sits between left and right: −100 % left, 0 the centre, +100 % right. Equal power: a
voice moved to one side is as loud as in the centre. The Pan input moves each voice by a signal, e.g.
LFO 2 for auto-pan or noise.rand for a random place per note.

Where: OUT › Pan and its Pan socket.

See also: [Spread](#spread), [Stereo](#stereo), [LFO](#lfo)

### Spread
How far the notes spread around Pan. Keys: by pitch, as on a piano (C4 in the centre, low notes left,
high notes right). Voices: by voice, alternating left and right; with one voice the note stays in the
centre, so a solo sound spreads only when you give it more voices.

Where: OUT › Spread and the box under it.

See also: [Pan](#pan), [Voice](#voice), [Stereo](#stereo)

### Audio signal
A signal you can hear: the sound itself, from a VCO, NOISE, the mixer, a filter, FORMANT, the VCA, OUT
or an effect. Audio sockets have a solid ring (blue).

Where: the sockets with a solid ring; "audio" in 9P /ports.

See also: [Control voltage (CV)](#control-voltage-cv), [Gate](#gate), [Socket](#socket)

### Control voltage (CV)
A slower signal that moves a setting instead of being heard: an LFO, an envelope, the key pitch and
velocity, noise.rand. CV sockets have a double ring (orange); a modulation input takes it at a level
from −100 to +100 %. The FM and PM inputs of the VCOs are CV inputs that also take audio (a VCO on
another VCO's FM or PM gives new overtones).

Where: the sockets with a double ring; "cv" in 9P /ports ("cv+audio" for FM and PM).

See also: [Modulation](#modulation), [Audio signal](#audio-signal), [Gate](#gate), [PM](#pm)

### Input
A socket where a signal goes in: it changes something, e.g. VCF › Cut moves the cutoff.

Where: the white sockets.

See also: [Output](#output), [Socket](#socket)

### Output
A socket where a signal comes out, e.g. LFO 1 › Out or ENV 2 › Out.

Where: the black sockets.

See also: [Input](#input), [Socket](#socket)

### Cable
A connection you make from an output to an input (drag from one socket to another, or click in the
Matrix). A cable replaces the input's normal connection; up to 4 cables on one input add up.

Where: the Synth, Matrix, Schematic and Effects tabs.

See also: [Normalled](#normalled), [Level](#level), [Matrix](#matrix)

### Normalled
Connected from the start, without a cable: e.g. ENV 2 → VCF 1 cutoff. Patching a cable into the input
replaces it; removing the cable brings it back.

Where: the dashed lines on the Schematic, the rings in the Matrix.

See also: [Cable](#cable), [Semi-modular](#semi-modular), [No effect](#no-effect), [Modular mode](#modular-mode)

### Modular mode
A switch per patch ("Modular" in the OUT panel's title bar) that turns the synth from semi-modular into fully
modular. On: every normalled connection that carries sound now becomes a real cable, so the sound stays the
same; after that an input without a cable gets nothing, and removing a cable leaves it silent. Paths that carry
no sound (VCO 2 while MIXER's In 2 is at 0, RESONATOR, ADDITIVE off) get no cable. Off: the cables that are
exactly a normalled connection go again and the normalled connections are back; other cables stay. VCF routing
is greyed while it is on (the cables decide). The effect chain keeps its normalled connections.

Where: OUT › Modular; 9P /params/patch/modular.

See also: [Normalled](#normalled), [Cable](#cable), [Semi-modular](#semi-modular)

### No effect
A unit whose output does not reach MAIN, or only through a level of 0 (e.g. VCO 2 while MIXER's In 2 is
at 0), changes nothing in the sound. Its outline is drawn with short dashes and the lines from it dotted;
FORMANT or an effect at Mix 0 passes the sound unchanged: long dashes. A unit that no sound reaches
(e.g. VCF 1 with only its own output patched into its input) is silent, and so is everything after it.
Its hover text says why.

Where: the Schematic, the Synth and Effects tabs.

See also: [Normalled](#normalled), [Level](#level), [Mix](#mix), [Hide unused](#hide-unused)

### Hide unused
A Menu item (ticked while on) on the Synth and Schematic tabs that hides every unit with [no effect](#no-effect), so
only what makes the sound is left; the other panels close up (your layout stays as it was). It follows
your changes: patch a cable or raise a fader and the unit appears. Panels and symbols cannot be moved
while it is on; Menu › Hide unused again (the item counts the hidden units) or Menu › Reset layout brings
everything back.

Where: Menu › Hide unused.

See also: [No effect](#no-effect), [Rack](#rack)

### Loudness
How loud a sound seems to the ear, which is not the same as its level: the ear hears 2–5 kHz best and deep bass
less, and a short hit seems softer than a held note of the same level. The instrument presets are balanced by
perceived loudness (K-weighting after ITU-R BS.1770, in LUFS): three notes in each instrument's own range, the
loudest 400 ms (100 ms for percussion), each set with OUT Volume to the middle of all presets within ±2 dB. So
a bright oboe has a low OUT Volume and a soft choir a high one.

Where: OUT › Volume of each instrument preset.

See also: [Level](#level), [Instrument preset](#instrument-preset)

### Level
How much of a cable's signal arrives, 0–100 % (−100 … +100 % on modulation inputs). Set it in a
socket's menu (right-click), with the Matrix slider, or over 9P.

Where: right-click a socket › Levels; the Matrix.

See also: [Cable](#cable), [Inverted](#inverted)

### Inverted
A cable at a negative level: the source upside down. An inverted envelope on the cutoff closes the
filter as the envelope rises.

Where: modulation inputs, levels below 0.

See also: [Level](#level), [Modulation](#modulation)

### Modulation
One signal changing a setting over time: an LFO moving the pitch, an envelope moving the cutoff.
Modulation inputs (pitch, FM, PM, cutoff, resonance, vowel, VCA CV and Mod, LFO rates) take negative
levels too.

Where: the inputs under the faders.

See also: [LFO](#lfo), [Envelope](#envelope), [Inverted](#inverted)

### Matrix
A grid of every input (rows) and every output (columns), like the pin matrix of the EMS VCS3: a
filled cell is a cable with its level, a ring a normal connection. The synth's inputs and outputs are
on the Matrix tab; the effects' (COMB, ENSEMBLE, DELAY, REVERB, MAIN) in a small matrix of their own on
the Effects tab, in the effects' order.

A collapsed group: a module that does nothing yet (no cable, no normal connection, no effect on the sound — e.g.
STEPS, SEQ, the mini VCAs) folded into one narrow grey band with ▸; a click opens it, and a cable opens it by itself.
Right-click a label: Collapse (only without a cable), Expand all, Collapse unused. A grid larger than the window
scrolls (wheel, Shift + wheel sideways, the scroll bars) while the names stay at the edges.

Where: the Matrix tab (and Matrix 2); the Effects tab (the effects, never collapsed); 9P /view "matrix collapsed …",
"matrix expand <group> | all", "matrix collapse <group> | unused"; config.ini matrix_collapsed; every setting:
[module reference](Modules.md#matrix).

See also: [Cable](#cable), [Normalled](#normalled), [Level](#level)

### Schematic
The whole instrument drawn as a diagram, the sound flowing left to right: every module a block, every
connection a line. You can patch and move blocks there too.

It is drawn at the Synth tab's text size; Ctrl + wheel or Ctrl + / − zooms (Ctrl 0: 100 %).
- Drag on empty space (or Ctrl / Shift-click, Ctrl + A) to select several symbols; drag one of them to move
  them all.
- Right-click a block (or select it and press Enter) to open its panel beside it: the same faders and boxes as
  on the Synth tab, to tune one module while you look at the patch; × or Esc closes it. Its title bar has the
  panel's buttons too: Presets, Page (ENV) and Modular (OUT). Synth tab shows the panel there and puts the mouse
  pointer on it.

The Schematic tab ends with OUT → EFFECTS (the effects in their order); the effects themselves (SYNTH → COMB …
REVERB → MAIN) have their own Schematic on the Effects tab, below the panels and the effects matrix
(double-click EFFECTS to go there).

Dotted arrows are internal links, made by a setting rather than a cable:
- key tracking (KEYS → VCF, "key 50 %");
- while a [sequencer](#sequencer) plays, its notes (SEQ → KEYS "notes", "→ LAYER" in the block for Target
  Layer, SEQ 2 → SEQ "chain").

Where: the Schematic tab; the Effects tab, at the bottom; every setting: [module reference](Modules.md#schematic).

See also: [Module](#module), [Cable](#cable)

### Rack
The rows the panels sit in, as in a studio rack; the lines between rows are the rack rails. Drag a panel's
title to move it; drag a panel below the last row (a "new row" band shows) to start a new row; up to 10 rows.

A rack larger than the window scrolls: the scroll bars, the mouse wheel (Shift + wheel sideways), dragging the
empty grey space, Home / End; Tab brings a control into view.

Moving a panel (also Reset layout) is one undo step, "Rack layout"; the session recorder records it.

Your own default layout (kept in the config file, key layout):
- arrange the panels, then Menu › Layout › Save as my default; Reset layout and a new window then use it;
- Menu › Layout › Factory layout puts the panels back as they came;
- Forget my default makes the factory layout the default again.

Where: the Synth tab; Menu › Reset layout; Menu › Layout; 9P /view move <panel> left|right|up|down.

See also: [Panel](#panel), [Compact](#compact)

## Effects

### Effect
A stage after the voices that changes the whole sound: COMB, ENSEMBLE, DELAY and REVERB, in that
order from SYNTH to MAIN; each is off while its Mix is 0.

Where: the Effects tab; every setting: [module reference](Modules.md#effects-tab).

See also: [Mix](#mix), [COMB](#comb), [ENSEMBLE](#ensemble), [DELAY](#delay), [REVERB](#reverb)

### Mix
Dry / wet: how much of an effect you hear. 0 = off (the sound passes unchanged), 100 % = only the
effect.

Where: each effect's Mix fader; FORMANT › Mix.

See also: [Effect](#effect)

### COMB
A comb filter: many short resonances at multiples of one frequency, a hollow, tube- or body-like
colour; with Key it follows the notes (wind instruments, plucked strings).

Where: Effects tab › COMB; every setting: [module reference](Modules.md#comb).

See also: [Feedback](#feedback), [Effect](#effect)

### ENSEMBLE
A chorus like the string machines of the 1970s (the Solina): three slightly delayed copies whose
delays keep moving, spread left and right, so a plain saw sound becomes a wide string section.

Where: Effects tab › ENSEMBLE (Depth, Rate, Shimmer, Mix); every setting: [module reference](Modules.md#ensemble).

See also: [Chorus](#chorus), [Effect](#effect)

### Chorus
Copies of a sound slightly delayed and gently moving in pitch, mixed with the original: it sounds
like several players at once, wider and livelier.

Where: Effects tab › ENSEMBLE.

See also: [ENSEMBLE](#ensemble)

### DELAY
Echoes: the sound repeated after Time, each repeat (Feedback) a little darker (Damping); Spread lets
them bounce between left and right.

Where: Effects tab › DELAY; every setting: [module reference](Modules.md#delay).

See also: [Feedback](#feedback), [Effect](#effect)

### REVERB
The sound of a room: many reflections blending into a tail. Size sets the room, Damping how dark,
Width how wide, Pre-delay the gap before the tail starts (clarity for voices and solo instruments).
Type: Hall (a smooth, dense tail; new sounds) or Classic (the reverb of version 1.7 and before; older
patches keep it, so they sound as they did).

Where: Effects tab › REVERB; every setting: [module reference](Modules.md#reverb).

See also: [Effect](#effect)

### Feedback
Part of an effect's output fed back into it, so it repeats or rings longer (DELAY: more echoes; COMB:
stronger resonances).

Where: DELAY › Feedback; COMB › Feedback.

See also: [DELAY](#delay), [COMB](#comb)

## Playing

### MIDI file
A file (.mid) that holds music as notes and their times, not as sound — the synth plays it with its own
sound. Free ones are on sites such as midiworld.com. The PLAYER reads the usual kinds (type 0 and 1) and plays
the drums (channel 10) on DRUMS.

Where: PLAYER › Load...; 9P /player; every setting: [module reference](Modules.md#player).

See also: [Music box](#music-box), [MIDI](#midi)

### Music box
The PLAYER: it plays a MIDI file on the synth like a mechanical music box plays its pinned cylinder or punched
disc (as the Kalliope boxes from Leipzig did). Tempo, Transpose, Loop and a position bar; Target sends it to the
main sound, the layer or both. The presets Music box and Kalliope give it steel-tine sounds.

Where: PLAYER (Synth tab, 5th row); Presets › Plucked & mallets.

See also: [MIDI file](#midi-file), [Layer](#layer), [Take](#take)

### Take
What you play recorded by the PLAYER: the keys, MIDI in and SEQ's notes, with their timing, as a MIDI file in
memory. Rec arms the PLAYER; the first note starts the take (with Count-in a bar of four clicks first); Rec or
Stop ends it. The take then plays like a loaded file.

- Record Normal keeps the notes and the sustain pedal; All also pitch bend, the mod wheel and every controller.
- Click ticks every beat at BPM while recording.
- An unsaved take is kept in the saved state and, against a crash, in a recovery file; after a crash the next
  start offers it back (Recover / Discard).

Save take... writes it as a .mid file (Documents/LMW-Synth MIDI), which is then the PLAYER's file.

Where: PLAYER › Rec, Save take...; 9P /player record, stop, save <path>.

See also: [Overdub](#overdub), [Quantise](#quantise), [MIDI file](#midi-file)

### Overdub
Recording on top of what is there: with Overdub On, Rec plays the take (or the loaded file) from the start and
what you play now is added to it. With Overdub Off, Rec starts a new take.

Where: PLAYER › Overdub; 9P /player overdub on|off.

See also: [Take](#take), [Quantise](#quantise)

### Quantise
Moving each recorded note to the nearest step of a grid (1/8, 1/16 or 1/32 note at BPM), so that the timing is
exact; a note keeps its length, the pedal and controllers stay where they are. One undo step.

Where: PLAYER › Quantise; 9P /player quantise 1/16.

See also: [Take](#take), [Overdub](#overdub)

### Session recorder
Writes down everything you do while you play and experiment: every note (keys, MIDI in, SEQ steps, DRUMS hits),
every fader, cable, preset and Synth 2 change, every panel moved in the rack or on the Schematic, the tab you look
at, and each Undo / Redo, each with its time. You
switch it on once — the Session button in the header ("○ Rec", left of CPU) or Menu › Session › Record sessions — and
it stays on, also after a restart. The button turns red, "● Rec m:ss", while it records, and "▶ Replay" while a
session replays; its ▾ (or a right-click) opens the Session menu: Record sessions, Replay this session (from the
start of this run; before you record, Replay last session), Replay other... (pick a file), Exit replay, Open
sessions folder.

- The files go to Documents/LMW-Synth Sessions, one per hour (session-<date>_<time>.lmwsession); each starts with
  the whole sound, so any file can be replayed on its own.
- When the synth has been idle for 2 minutes, older files are compressed (.gz); the oldest are deleted beyond
  2 GB or 90 days (config.ini: session_minutes, session_keep_mb, session_keep_days, session_folder).
- PLAYER is off while the recorder is on.
- Standalone only; in a DAW the DAW records.

Where: the Session button in the header (standalone), Menu › Session; 9P /session on, off.

See also: [Replay](#replay), [Undo](#undo), [Take](#take)

### Replay
Plays a session file back: you hear the notes and see the faders move, the cables change and the tabs switch as they
did. The replay bar under the header has two rows. The top row: *|◀ Start* (0:00 of the first file of the session),
*◀◀* / *▶▶* (10 s back / forward, 1 min with Shift), *Play*, *Pause*, *Stop* (back to the start of the file; the
replay stays open), *◀ Change* / *Change ▶* (the previous / next change of the sound: a fader, a cable, a load, an
undo step; notes do not count), *◀ File* / *File ▶* (the files of the session), *Go to* (type 1:30 for a moment in the
file, or @14:05 for a time of day, then Return), *Events* (a list of loads, name changes and undo / redo steps: click
one to jump there), the speed (½×, 1×, 2×) and *Exit*. The bottom row: the position slider (drag it: it shows the
time; the ticks under it are loads) and the file, the time of day it was recorded and the last Undo / Redo. Keys,
when the bar has the focus: Space Play / Pause, Left / Right 10 s (Shift: 1 min), Home Start, Esc Stop. The next
file of the same session follows on its own. While it replays you cannot edit; *Exit* keeps the sound as replayed,
and Undo "Replay" brings back yours.

Where: the Session button's ▾ or Menu › Session › Replay this session, Replay other..., Exit replay; 9P /session replay <file> | current | last, play, pause, stop, exit, start, back,
forward, prev-change, next-change, prev-file, next-file, seek m:ss, at hh:mm, speed 2.

See also: [Session recorder](#session-recorder)

### Drum machine
DRUMS, on the Drums tab: eight tracks of steps (up to 64 each), each track its own drum sound (kick, snare,
hi-hats, toms, clap, cowbell, conga, tabla, gong …, made like the RESONATOR plus noise), with Tune, Decay,
Level and Pan; classic rhythms as presets. It has its own Run (Space on the Drums tab, Shift+Space anywhere), at
SEQ's tempo: started while SEQ plays it joins at the next bar, and SEQ joins it the same way. With Key start, Run
waits for the first note you play. MIDI channel 10 plays it too.

Where: the Drums tab; 9P /drums; every setting: [module reference](Modules.md#drums).

See also: [Polymeter](#polymeter), [Ghost note](#ghost-note), [Sequencer](#sequencer)

### Polymeter
Patterns of different lengths played together, so they shift against each other and meet again only after a
while — e.g. a 12-step track against 16-step ones.

Where: the Drums tab, each track's Length; STEPS, each track's total length (3 steps against 4 meet every 12).

See also: [Drum machine](#drum-machine), [STEPS](#steps)

### Ghost note
A very soft hit between the main ones, felt more than heard — typical of funk and jazz drumming.

Where: the Drums tab, a step clicked three times (a small circle).

See also: [Drum machine](#drum-machine), [Accent](#accent)

### Resonator
An object that rings when struck: a drum skin, a bar, a bell, a tube or a string, made of several tuned
modes. RESONATOR (per voice) is struck at every note (or excited by any sound at its In) and rings by
itself; Model sets the object, Tune and Key the pitch, Decay how long it rings. Used for drums and
percussion (Presets › Percussion).

Where: RESONATOR (Synth tab, 4th row); MIX 2 › Level 2 lets it sound; every setting: [module reference](Modules.md#resonator).

See also: [Exciter](#exciter), [Mode](#mode)

### Exciter
What sets a resonator ringing: a strike (Click, a soft Mallet, a burst of noise) at each note, louder with a
harder key (velocity), or any sound cabled into RESONATOR › In.

Where: RESONATOR › Strike, Hardness, In.

See also: [Resonator](#resonator)

### Mode
One way an object vibrates: a pitch it rings at. A string's modes are harmonic (1, 2, 3 × …), a drum's and a
bar's are not — that is what makes them sound like a drum or a bar. RESONATOR has 8.

Where: RESONATOR › Model, Spread, Position.

See also: [Resonator](#resonator)

### Sequencer
A device that plays notes by itself, step by step, in time. SEQ has 16 steps, each with a note, a gate
(On, Tie or a rest) and an accent; Length, Tempo, Rate (the step length), Swing, Gate length and Humanize (a little random
timing and loudness) set how it plays. Run (or Space; on the Drums tab Space starts the drums instead) starts it; in a DAW it follows the host's tempo and play / stop. Mode Key: holding a key
plays the pattern transposed. Its sockets seq.pitch, seq.gate and seq.accent can drive anything else.

An unused sequencer (SEQ not running, SEQ 2 off, no cables) shrinks to one column; click it to open it.

Where: SEQ (Synth tab, 4th row); 9P /seq; every setting: [module reference](Modules.md#seq-and-seq-2).

See also: [Step](#step), [Tie](#tie), [Accent](#accent), [Swing](#swing), [STEPS](#steps)

### STEPS
A second, larger sequencer: 4 tracks of up to 64 steps, where every step has its own duration (1/32 to a whole
note, also dotted or triplet), up to 4 notes (a chord) or a rest, a gate (how long of the step it sounds, or Tie
into the next step), a velocity (1-127) and a CV value. Each track loops on its own length (see Polymeter), plays
the sound as keys (Target Main, Layer or Both) and has its own sockets (stepsN.pitch, gate, velocity, cv) to drive
anything, e.g. one VCO alone. Its own Run; with On, SEQ's Run (and Space) starts it too. Mode Key: a held key
transposes it. Mute and Transpose per track.

Where: the Steps tab (tab box, after Drums): a lane per track, each step a box as wide as its duration (click to
select, after the last step to add one), the step editor below (notes, duration, gate / tie, velocity, CV); the
STEPS panel on the Synth tab and the block STEPS on the Schematic with the sockets of the four tracks (double-click a
track: the tab at that track); 9P /steps (the pattern as lines "t1 = C4/8@100 E4+G4/16 -/16"); Rec per track (step record); Presets on the tab (Bass + arp,
Polymeter 3:4, Berlin school, Chord stabs, Walking bass, Melody with velocity, your own). Every setting:
[module reference](Modules.md#steps).

See also: [Sequencer](#sequencer), [Duration](#duration), [Polymeter](#polymeter), [Step record](#step-record)

### Duration
How long a STEPS step lasts before the next one starts: 1/32, 1/16, 1/8, 1/4, 1/2 or a whole note; dotted is
half as long again (1/8. = 3/16), a triplet two thirds (three 1/8t in the time of two 1/8). In the step text:
/32, /16, /8, /4, /2, /1, with "." or "t".

Where: STEPS.

See also: [STEPS](#steps)

### Step record
Writing a pattern by playing it, one step at a time, without keeping time: each key you play (or each chord: the
step is written when all its keys are up) becomes the next step, at a duration chosen beforehand and with the
velocity you played. Rests and ties are added with buttons.

Where: STEPS (the Steps tab: Rec beside a track while STEPS is stopped; Rest, Tie, Backspace while it records;
the New step duration on top); 9P /steps "record 1" … "record off", "rest", "tie", "back". While STEPS runs, Rec
records live instead: see Live record.

See also: [STEPS](#steps), [Duration](#duration), [Take](#take), [Live record](#live-record)

### Live record
Recording into a running pattern: while STEPS plays, each key you play goes to the nearest step of the armed track
(in the first half of a step: that step; in the second half: the next one) and replaces its notes; keys played into
the same step on the same round become a chord. The steps keep their lengths, so the pattern stays in time. Holding
Erase (or Backspace) turns every step that passes into a rest. A note played just before its step does not sound twice:
that step stays quiet on this round and plays from the next. A whole take (until Stop or Rec off) is one undo step.

Where: STEPS (the Steps tab: Rec beside a track while STEPS runs, it blinks; Erase in the Step box); 9P /steps
"record 1" … "record 4" while running ("record 1 live"), "erase on" / "erase off". Not in Mode Key (there the keys
transpose).

See also: [Step record](#step-record), [STEPS](#steps)

### Chain
SEQ 2's Chain: SEQ 1's steps, then SEQ 2's, played as one long pattern (up to 32 steps) that loops, in SEQ 1's
timing. With Chain Off both sequencers run side by side, each looping its own pattern (each may play its own
sound: Target Main, Layer or Both).

Where: SEQ 2 › Chain (and On).

See also: [Sequencer](#sequencer), [Layer](#layer)

### Step
One position of a sequencer's pattern: a note played for a set time (the Rate: e.g. a sixteenth note).

Where: SEQ.

See also: [Sequencer](#sequencer)

### Tie
A step that holds its note into the next one instead of ending it: the notes join without a new attack
(legato), and glide (if on) slides between them.

Where: SEQ, the gate button of a step.

See also: [Sequencer](#sequencer), [Glide](#glide)

### Accent
A step played louder (velocity 127 instead of 80); with velocity on the VCA or the filter it also sounds
brighter or harder. seq.accent gives it as a signal.

Where: SEQ, the A button of a step.

See also: [Sequencer](#sequencer), [Velocity](#velocity)

### Swing
Every second step a little later, for a shuffling, less mechanical rhythm: 0 straight, 50 % a triplet feel.

Where: SEQ › Swing.

See also: [Sequencer](#sequencer)

### Layer
A second sound playing together with the one you edit: a whole sound (a preset, your own preset, a patch
file, or a copy of the main sound), added before the effects. Level, Transpose and Detune set how it sits
under the main sound; Mode decides which keys play it (both, a split, or MIDI channel 2). Swap exchanges
the two for good. The main sound is called Synth 1 and the layer Synth 2. To edit the layer, choose
[Synth 2](#synth-2) in the tab box. It costs about as much CPU again while both play.

Where: the [Sound routing](#sound-routing) page; 9P /layer.

See also: [Sound routing](#sound-routing), [Split](#split), [Synth 2](#synth-2), [Preset](#preset), [Effect](#effect)

### Sound routing
The page with both sounds side by side: Synth 1 (the main sound) with its Sound menu, Edit and Volume, Synth 2
(the [layer](#layer)) with its Sound menu, Edit, Level, Transpose and Detune, and between them Swap, Mode and the
split key. A bar over the keys shows which sound each key plays; in Split low / high drag it to move the split
key. Synth 2 is added to Synth 1 before the effects, which both share.

Where: the tab box (Ctrl+7); 9P /view tab Sound routing; every setting: [module reference](Modules.md#sound-routing).

See also: [Layer](#layer), [Split](#split), [Synth 2](#synth-2), [Tab](#tab)

### Synth 2
The LAYER sound shown in the normal pages to edit it: Synth 2, Matrix 2 and Schematic 2 in the tab box are the
Synth, Matrix and Schematic pages with the layer's sound in them. A yellow strip under the header says so (on
every other page a strip in Synth 1's colour says "Editing Synth 1 — the main sound"). The strip's buttons Synth 1,
Synth 2, Schematic 2, Matrix 2 and Notes switch between them; Synth 1 goes back to the main sound. With a LAYER
sound loaded the Synth 1 strip has a Synth 2 button too. Each sound has its own ADDITIVE and FM 6: while Synth 2 is
edited their tabs (Edit… on the panel) show Synth 2's; DRUMS, STEPS, SEQ, PLAYER and the effects are one, shared. On
the Additive and FM 6 tabs "◀ Synth" (or "◀ Synth 2", Esc) goes back to the page Edit… was pressed on.

- What you hear does not change (each sound keeps its level, transpose, detune and keys).
- Presets and module presets act on it; host automation and 9P parameters move Synth 2 meanwhile.
- Any other page goes back to the main sound (Synth 1); saved state and patch files always keep the main sound
  first.
- Greyed until Synth 2 has a sound (Sound routing › Synth 2 › Sound).
- Entering and leaving are undo steps.

Where: the tab box (Ctrl+4, 5, 6); 9P /view tab Synth 2, /layer edit / back.

See also: [Layer](#layer), [Sound routing](#sound-routing), [Tab](#tab)

### Split
The keyboard divided at a split key: below it one sound, from it the other (LAYER Mode Split low / high).
The split key is marked on the on-screen keyboard and on the Sound routing page's bar (drag it there).

Where: the Sound routing page, Mode and Split key.

See also: [Layer](#layer), [Keyboard](#keyboard)

### Keyboard
The on-screen piano at the bottom (A0 to C8). The computer keys play too: A W S E D F T G Y H U J K
from middle C. Ctrl+K hides it.

Where: the bottom of the window; Menu › Show keyboard; every setting: [module reference](Modules.md#keys).

See also: [Note](#note), [MIDI](#midi)

### Note
One key played: a pitch with a start (key down) and an end (key up), played by one voice.

Where: the keyboard, a MIDI keyboard, 9P /keys.

See also: [Voice](#voice), [Gate](#gate), [Velocity](#velocity)

### MIDI
The standard way music keyboards and computers send notes and controls. Connect a MIDI keyboard in
Options › Audio/MIDI Settings...; in a DAW it comes from the track.

Where: Options › Audio/MIDI Settings...

See also: [Keyboard](#keyboard), [Mod wheel](#mod-wheel), [Velocity](#velocity)

### Mod wheel
The wheel next to a MIDI keyboard's keys: here it adds vibrato (more FM depth on every VCO).
 The Mod wheel left of the keyboard does the same; KEYS › Mod is its output, to patch it anywhere.
Where: a MIDI keyboard; the VCO hover texts.

See also: [Vibrato](#vibrato), [FM](#fm)


### Glide
Portamento: a new note slides in from the pitch of the last one instead of jumping. Glide sets how long
the slide takes (0 = none); Always slides on every note, Legato only while another key is still held —
play smoothly to slide, detached to jump.

Where: left of the keyboard (Glide and its box).

See also: [Note](#note), [Pitch bend](#pitch-bend), [Voice](#voice)
### Pitch bend
The other wheel on a MIDI keyboard: bends the pitch of the notes up or down.
 The Bend wheel left of the keyboard does the same and springs back; the Range box sets how far (1, 2, 7 or 12 semitones).
Where: a MIDI keyboard.

See also: [MIDI](#midi)

### Scale (tuning)
The pitch of every key. Normally all semitones are equal (equal temperament); with a scale the keys play just
intonation, an old European tuning, a maqam, a gamelan tuning and so on. A new note takes the scale, a held one keeps
its pitch. A scale of 7 notes lies on the white keys, one of 5 on the black keys (or on C D E G A, moved to the root);
the keys between play the next lower note.

Where: KEYS › Scale (the button and its menu); 9P /scale and /preset "scale Maqam Rast"; saved in the patch.

See also: [Root](#root), [Concert pitch](#concert-pitch), [Cent](#cent), [Scala file](#scala-file)

### Root
The key a scale starts on. It keeps its normal pitch, the other keys are tuned from it: Maqam Rast on C has E and B
half-flat, on D it has F sharp and C sharp half-flat.

Where: KEYS › Scale › Root.

See also: [Scale (tuning)](#scale-tuning)

### Concert pitch
The frequency of the A above middle C (A4): 440 Hz normally, 415 Hz for baroque music, 442 or 443 Hz in many
orchestras. It moves all keys, with or without a scale.

Where: KEYS › Scale › A4 (400 to 480 Hz).

See also: [Hz](#hz), [Scale (tuning)](#scale-tuning)

### Cent
A hundredth of a semitone, the measure for small differences in pitch: 50 cents is a quarter tone, 1200 an octave.

Where: the values in a Scala file.

See also: [Scale (tuning)](#scale-tuning), [Tune](#tune)

### Scala file
A text file with a scale (.scl) or with the keys it lies on (.kbm), as the program Scala writes them; thousands of
scales can be found in this form.

Where: KEYS › Scale › Load Scala file.

See also: [Scale (tuning)](#scale-tuning)

### Sustain pedal
A pedal on a MIDI keyboard that holds the notes after the keys are released, as on a piano.

Where: a MIDI keyboard.

See also: [MIDI](#midi), [Envelope](#envelope)

### Volume
The loudness of the whole synth, before the effects: from silent up to +12 dB (0 dB at three quarters of
the fader). Above about 0 dB loud chords reach the limiter: its lamp lights.

Where: OUT › Volume; every setting: [module reference](Modules.md#out).

See also: [dB](#db), [Limiter](#limiter)

### Limiter
Squashes peaks that would be too loud, so the output never clips hard. OUT has one before the effects,
MAIN one after them; each has a lamp ("limit" and a dot) that is filled while it works. If it stays
lit, lower the Volume (or the effects' Mix); a flicker on the loudest notes is fine.

Where: OUT and MAIN, the lamp at the top.

See also: [Volume](#volume), [dB](#db)

## Files and control

### Patch file
A .lmwpatch text file with a whole sound (values, cables, notes, Schematic positions). You can open it
in any text editor.

Where: header › Save..., Load...; Documents/LMW-Synth Patches.

See also: [Patch](#patch)

### Instrument preset
A whole sound in the header's Presets pane: the built-in instruments, grouped by family (Woodwinds,
Brass, Strings, Keyboards, Plucked & mallets, Voices, Synth; the world instruments also under World; those that use
ADDITIVE or FM 6 also under Additive and FM 6; the "(all)" ones — every variant of an instrument played together —
also under Combined; all of them under All), each group A–Z, and your own (Save as instrument
preset...). The pane stays open until you pick an instrument, press Esc or click outside it.

Where: header › Presets.

See also: [Preset](#preset), [Module preset](#module-preset)

### Module preset
The settings of one module, from the Presets button in its title bar; the title bar shows its name
("Oboe", with * once you change it).

Where: the Presets button of a panel.

See also: [Preset](#preset), [Instrument preset](#instrument-preset)

### Theme
The colours of the panels, cables and highlight: Default, Soft, Vivid, Monochrome, Dark (light text on
dark grey), Dark high contrast, Follow system (Dark while your computer is in dark mode) or your own,
on a light or a dark base. The keyboard always looks like a piano. Panel gradient lets each coloured
panel fade from its title colour down to the page.

Where: Menu › Theme.

See also: [Contrast](#contrast), [Highlight](#highlight)

### Undo
Takes back the last change to the sound (a fader drag, a cable, a preset, a panel or block moved); Redo does it again. The
last 100 changes of this session.

Where: the ↶ Undo and Redo ↷ buttons; Ctrl+Z, Ctrl+Shift+Z.

See also: [Patch](#patch)

### 9P
A simple file protocol: every parameter, the cables, the notes and the keys are files that other
programs can read and write.

Where: Menu › About LMW-Synth... for the address; the lmw9p tool; 9P /presets lists every preset name; /gesture
"begin" … "end" makes the parameter writes in between one undo step (a slider drag in the Python GUI).

See also: [lmw-mcp](#lmw-mcp), [Python GUI](#python-gui)

### lmw-mcp
A small program that lets an AI assistant you already use (Claude Desktop, Claude Code) set up
sounds through 9P.

Where: in every download; README.

See also: [9P](#9p), [Assistant](#assistant), [Python GUI](#python-gui)

### Python GUI
A second window for LMW-Synth, written in Python (3.11 or newer, nothing else to install): it finds the
running synth and shows its parameters module by module, the presets, the cables, SEQ / PLAYER / Session
and a small keyboard, all through 9P. Black on white; View › Contrast AA, AAA, Max or Custom. A slider drag is one
undo step in the synth.

Where: `python3 tools/lmw-gui/lmw-gui.py` in the source (git clone); README.

See also: [9P](#9p), [lmw-mcp](#lmw-mcp)

### Assistant
The Assistant tab: describe a sound in your own words and Claude sets it up and plays it. Needs a
Claude API key.

Where: the Assistant tab; Menu › Assistant settings...

See also: [lmw-mcp](#lmw-mcp)

## Display

### Contrast
How strongly colours stand out against the text (black, or light in a dark theme): AA 4.5:1 (default),
AAA 7:1, Max 21:1 (only black and white), or your own ratio from 1 to 21 (1: no correction, your colours as
you chose them). Below 4.5 the menu says "(below AA)": faint cables and soft theme colours stay as you set
them, but some text may be hard to read.

Where: Menu › Contrast.

See also: [Theme](#theme)

### Compact
A smaller view: narrower panels, shorter faders, a smaller Schematic; the window keeps its size.
*Compact H* makes only the columns narrower (the rows keep their height), *Compact V* only the rows
shorter, *Compact* both. *Large* is the other way: everything a quarter larger, for a big screen or
easier reading (on a small screen the rack scrolls). The space between the panels is *Menu › Panel gap*
(0, 2, 5 or 10 px).

Where: header › View box; Menu › View size; Menu › Panel gap.

See also: [Rack](#rack)

### Highlight
The golden-yellow box around the socket under the mouse, with keyboard focus or under a dragged
cable.

Where: the sockets; Menu › Theme › Edit colours....

See also: [Socket](#socket), [Theme](#theme)

### Scope
An oscilloscope: a small screen that draws a signal as it moves — a wave, an envelope, an LFO. Patch
any synth output to SCOPE › In; Time sets how long the screen shows (1 ms for a wave's shape, 1 s for
an envelope). A steady tone stands still. It shows the newest note. Off by default: use it to learn
and to find out what a patch does, and switch it off while playing (it costs a little CPU).

Where: the SCOPE panel (end of row 2); Menu › Scope; every setting: [module reference](Modules.md#scope).

See also: [Envelope](#envelope), [LFO](#lfo), [Socket](#socket)

### Scale
How a fader's travel maps to its value, shown by its tag and ticks: lin (even steps), ± (around 0),
log (frequencies and rates), curve (more travel at small values, e.g. times). Menu › Show fader scales
switches the ticks and tags off (the hover text keeps the line).

Where: under each fader's name; the hover text; Menu › Show fader scales.

See also: [Fader](#fader)
