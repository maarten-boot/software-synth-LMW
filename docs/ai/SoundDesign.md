# LMW-Synth sound design guide (for AI assistants)

This guide is served by `lmw-mcp` as `lmw://guide/sound-design` (Spec S11.5). It tells an assistant how
LMW-Synth makes sound, so it can turn a description ("a male ooo voice", "a soft pad") into settings.
Use the tools: `describe_synth` for exact ranges, `set_parameters` and `set_cables` to change the sound,
`play` to listen, `get_sound` to check. Start from a preset when one is close (`list_presets`,
`apply_instrument_preset`), then adjust. Values are written as in patch files: numbers in the
parameter's own unit (seconds, Hz, octaves, semitones; 0-1 for percentages), choices by name.
`describe_synth` also lists every socket with its type: audio (sound), cv (a control voltage: LFO,
envelope, key pitch / velocity) or gate (on / off); "cv+audio" inputs (VCO FM and PM) take audio too.
Patch audio into audio inputs and CV into modulation inputs unless you want an effect such as audio-rate FM.
Stereo: `out.pan` -1..1 [0] (centre), `out.spread` 0-1 [0] with `out.spreadmode` Keys (by pitch, piano-like) or
Voices (alternating; one voice stays centred); a cable into `out.pan` (e.g. lfo2.out at 50 %) pans each voice.
Width before the effects makes ENSEMBLE, DELAY and REVERB sound wider; keep solo instruments centred.
Glide: `keys.glide` 0-2 s [0] with `keys.glidemode` Always / Legato (portamento; 30-80 ms Legato for solo winds,
strings and voices); `keys.bendrange` 1 / 2 / 7 / 12 semitones; `keys.mod` is the mod wheel as a patchable output.
Scales (Spec S5.55): `keys.scale` Off / On [Off], `keys.root` C … B, `keys.a4` 400-480 Hz [440, also with Scale Off]. Choose with
9P /preset `scale Maqam Rast` (Just intonation, Pythagorean, Meantone, Werckmeister III, Vallotti, Maqam Rast / Bayati /
Hijaz / Saba / Sikah, Dastgah Shur, Slendro, Pelog, Indian just, Equal 7-tone, Quarter-tone keys; it sets the usual root) or
write a whole .scl file to /scale; /scale also takes `on`, `off`, `root D`, `a4 415`. 7-note scales lie on the white keys,
slendro on the black ones (root F#). An instrument preset brings its own scale or switches it off: choose the scale after it.
Tuned instruments: Gamelan (slendro), Gamelan (pelog), Balafon (7-tone), Santur (Shur), Ney (Rast), Harpsichord (meantone).
World presets (`list_presets`, `apply_instrument_preset`): Shakuhachi, Bansuri, Pan flute, Duduk, Erhu, Shamisen, Koto,
Sitar, Oud, Kalimba, Gamelan, Steel pan, Didgeridoo — good starting points for non-western timbres.
`list_presets` gives every preset by family (Woodwinds, Brass, Strings, Keyboards, Plucked & mallets, Voices, Synth).
Synth presets: Pad (slow), PWM strings, Acid bass, Filter sine (a self-oscillating VCF), Hollow lead, Ping-pong pluck,
Wobble pad, Shimmer space. Velocity to brightness: `vcf1.cutoff=env2.out+keys.vel@0.4` (keeps ENV 2, adds velocity).
The presets are levelled by how loud they sound (perceived loudness: K-weighted, BS.1770, about −27 LUFS over three notes in the
instrument's range) to within ±2 dB with `out.gain`. Bright sounds (oboe, reed, glockenspiel) sound louder than they measure, soft
low ones (choir, drone, pad) quieter: give a bright sound less `out.gain`, a soft low one more, and keep a new sound near that level.
MIX 2 (after FORMANT, before the VCA): `mix2.level1-4` [1, 0, 0, 0], `mix2.pan1-4` -1..1 [0]; `mix2.in1` is
normalled from formant.out, in2 from res.out, in3 from additive.out, in4 from fm6.out; a cable replaces them. Panning an input makes the voice stereo, e.g. cables
vcf1.in=vco1.out, vcf2.in=vco2.out, mix2.in1=vcf1.out (pan -0.7), mix2.in2=vcf2.out (pan 0.7): see "Choral flute".

## Signal flow (normalled: connected without cables)

KEYS (pitch, gate, velocity) → VCO 1-3 → MIXER → VCF 1 → VCF 2 → FORMANT → VCA → OUT → COMB → ENSEMBLE → DELAY →
REVERB → MAIN (what is heard; the effects order can be changed: effects.order or /effects, e.g.
"reverb comb ensemble delay", and the normal connections follow). ENV 1 opens the VCA (loudness over time), ENV 2 moves the VCF 1 and VCF 2
cutoff, LFO 1 → the VCOs' FM inputs (vibrato, depth = each VCO's FM fader), LFO 2 → the VCA's Mod input
(tremolo, depth = VCA Tremolo). Every module is per voice up to the VCA; OUT and the effects are shared.

A cable replaces an input's normal connection; up to 4 cables per input add up, each with a level
(`input=output@0.5`). To keep the normal source and add another, cable both (e.g.
`vcf1.in=mix.out+vcf1.out@0.4` keeps the mixer and adds feedback). Effect sockets (comb, ensemble, delay, reverb,
out.out, main.in) connect only among themselves.

Modular mode (`patch.modular` Off / On, per patch, S5.47): writing On turns the normal connections that carry sound
now into cables (same sound); after that a synth input without a cable reads 0, so every connection must be cabled.
Off removes the cables that equal a normal connection. Unused paths (VCO 2 / 3 at mixer level 0, RESONATOR, ADDITIVE, FM 6
off) get no cable: when switching such a module up in modular mode, cable it too (e.g. `vco2.pitch=keys.pitch`,
`mix.in2=vco2.out`). `vcf2.routing` has no effect while On; the effect chain keeps its normal connections.

Modulation inputs (`vcoN.pitch`, `vcoN.fm`, `vcoN.pm`, `vcoN.shape`, `vcfN.cutoff`, `vcfN.res`, `formant.vowel`, `formant.res`, `vca.cv`,
`vca.mod`, `lfoN.rate`, `lfoN.shape`, `mvcaN.cv`, `scope.in`) also take a negative level: the source inverted. `vcf1.cutoff=env2.out@-0.5` closes
the filter as the envelope rises (a "negative envelope amount"); `vca.mod=keys.pitch@-0.3` makes low notes
louder (keyboard scaling); with `vca.initial` 1, `vca.cv=env2.out@-1` is loud at rest and dips while the
envelope is up. Audio and gate inputs take 0 to 1 only. A level of 0 keeps a cable, silent.

## Modules and the parameters that matter

- **voice.count** 1-32 [8]: 1 for solo instruments (winds, brass, a lead), 6-16 for chords and pads.
- **VCO 1-3** (`vcoN.wave` Sine / Saw / Square / Triangle / Pulse / Sines / Op FM; `vcoN.octave` -2..+2; `vcoN.tune` ±7
  semitones; `vcoN.fm` 0-12 st vibrato depth from LFO 1; `vcoN.pm` 0-10 phase-modulation index):
  Saw = bright, strings and brass; Square = hollow, clarinet; Triangle = soft, recorder; Sine = pure,
  flute and organ; Pulse = narrow and nasal, oboe, good under FORMANT. Detune VCO 2/3 by 0.05-0.15 st
  for width. PM: cable `vcoN.pm=vcoM.out` (an operator into another) for bells and electric pianos.
  `vcoN.shape` 0-1 bends the wave (0 = plain): Square narrows to a pulse, Triangle leans to a saw, Saw doubles
  (an octave up at 1), Sine brightens. PWM: Square at shape 0.3-0.5 and a cable `vcoN.shape=lfo2.out@0.3`
  with lfo2.rate 0.2-0.5 (preset "PWM strings"). `lfoN.shape` does the same to an LFO's wave.
- **OPERATOR / Op FM** (Spec S5.48; for each VCO set to the wave Op FM, own settings per VCO): a sine carrier
  phase-modulated by its own sine modulator. `vcoN.ratio` 0.5, 1, 1.5, 2, 3, 3.5, 4, 5 ... 14, 16 (modulator /
  carrier; default 1), `vcoN.fine` ±0.5 added to the ratio (inharmonic), `vcoN.index` 0-10 (brightness, default 2),
  `vcoN.feedback` 0-1 (the modulator towards a saw: brass, buzz). `vcoN.shape` bends the modulator towards a
  half-sine. Input `vcoN.index` adds 10 per 1.0 (no normal): `vcoN.index=env2.out@0.2` (a bright start that fades),
  `+keys.vel@0.1` (velocity). The index is lowered by itself near Nyquist. Ratio 1 index 1.5 feedback 0.35 = brass;
  ratio 1 index 0.5 + env = e-piano; ratio 3.5 fine 0.04 = bell; octave -1 ratio 1 feedback 0.5 = bass. Presets
  "Tubular bells (FM)", "DX piano", "FM brass", "FM bass"; VCO module presets FM bell / e-piano / brass / bass.
- **SINES** (Spec S5.34; for every VCO set to the wave Sines): `sines.level1`-`sines.level9` 0-1, the organ
  drawbars 16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1' (a drawbar n = n/8; default 8' only);
  `sines.set` Organ / Harmonic (1-9 x) / Odd (1, 3 ... 17 x) / Bell (bell partials); `sines.chain` 0-1 each sine
  bends the next (brighter, FM-like). With Sines, `vcoN.shape` bends each sine brighter (phase distortion, as on Sine; also one sine alone) and tilts towards the high sines (S5.46). Jazz organ
  888000000 = level1-3 at 1; Gospel 888800000; church organ: all up, reverb Cathedral (presets "Church
  organ", "Jazz organ", "Tubular bells": set Bell). Costs more CPU than the other waves (9 sines per VCO).
  Per VCO (Spec S5.42): `sines.*` is VCO 1's registration; `sines2.*` / `sines3.*` (level1-9, set, chain) VCO 2 / 3's,
  used only with `sines2.link` / `sines3.link` Off (default On = Same as VCO 1). E.g. two manuals: VCO 1 flutes 8' 4',
  VCO 2 (link Off) 16' only.
- **MIXER** (`mix.vco1..3`, `mix.noise` 0-1): VCO 1 at 1, the others 0 by default; noise 0.03-0.08 adds
  breath. **NOISE** `noise.colour` White / Pink / Brown; `noise.rand` output: random steps at
  `noise.rate` Hz (sample & hold), smoothed by `noise.smooth`.
- **VCF 1 / VCF 2** (`vcfN.cutoff` 20-18000 Hz, `vcfN.res` 0-1, `vcfN.env` ±5 octaves from ENV 2,
  `vcfN.key` 0-1 key tracking, `vcfN.slope` 36 dB / 24 dB / 12 dB / 6 dB, `vcfN.type` Lowpass / Highpass /
  Bandpass / Notch; `vcf2.routing` Serial / Parallel): the main tone control. Low cutoff = dark, high
  resonance = a whistling peak (at 1 it rings by itself). Cutoff 600-1500 Hz with env 1.5-3 octaves and
  a short ENV 2 = a plucked or brassy attack. VCF 2 stays open (18 kHz) unless used.
- **FORMANT** (`formant.vowel` 0-4 = A E I O U, gliding between; `formant.voice` Bass / Baritone / Tenor /
  Alto / Soprano / Child; `formant.res` 0-1 with a Res input, e.g. `formant.res=env2.out@0.3`; `formant.mix` 0-1, 0 = off): vowels. For voices: a Saw or
  Pulse source, mix 1, the voice type by range (Bass/Baritone male low, Tenor male high, Alto/Soprano
  female, Child), the vowel (A "aah", E "eh", I "ee", O "oh", U "ooo"), a little vibrato (LFO 1 at 5-6 Hz,
  FM 0.1-0.2 st). A cable `formant.vowel=lfo2.out@0.1` makes the vowel move.
- **VCA** (`vca.initial` 0-1 a level without any envelope; `vca.tremolo` 0-1 depth of LFO 2; `vca.velocity` 0-1
  how much the note velocity sets the loudness, 1 = soft notes quiet, 0 = every note full; the velocity comes
  in on `vca.vel`, normally `keys.vel`: a cable such as `vca.vel=noise.rand@0.5` gives random accents).
- **VCA 2** (`vca2.initial` 0, `vca2.tremolo` 0, `vca2.velocity` 0; sockets `vca2.in`, `.cv` (normally env3.out), `.mod` (lfo2.out),
  `.vel` (keys.vel), `.out`): the same gain law, free, mono per voice. Runs only with a cable at vca2.in and one from vca2.out, e.g.
  `vca2.in = additive.out`, `mix2.in3 = vca2.out` and `env3.*` = that part's own envelope.
- **MVCA 1 / 2 / 3** (`mvcaN.level` 0-1 [1]; sockets `mvcaN.in`, `mvcaN.cv`, `mvcaN.out`; nothing connected by default):
  three small per-voice VCAs, out = in x cv x level (cv clamped to 0..1; nothing at cv: in x level). Level is the
  depth: how far the CV opens it. For modulation that follows an envelope, e.g. PM
  that fades with ENV 2: `mvca1.in=vco2.out`, `mvca1.cv=env2.out`, `vco1.pm=mvca1.out` (with `vco1.pm` 1-3); or an
  LFO whose depth grows with an envelope: `mvca2.in=lfo1.out`, `mvca2.cv=env2.out`, `vcf1.cutoff=mvca2.out@0.3`.
- **SCOPE** (`scope.time` 1 ms .. 1 s [20 ms]; socket `scope.in`, free): an oscilloscope for the user to look at a
  signal (the newest note's voice); it changes no sound. The user switches it on (Menu > Scope); suggest
  `scope.in=env1.out` with `scope.time` "1 s" to show an envelope, or a VCO at "5 ms" to show a wave.
- **ENV 1 → VCA, ENV 2 → VCF, ENV 3, ENV 4** (`envN.attack` / `decay` 0-5 s, `sustain` 0-1, `release` 0-10 s):
  loudness and tone over time. Winds: attack 0.03-0.1, sustain 0.85-0.9, release 0.1-0.15. Strings:
  attack 0.15-0.4. Pads: attack 1-2, release 2-4. Plucked and struck (piano, guitar, marimba): attack
  0.001-0.002, decay 0.6-3, sustain 0. Organ: attack 0.005, sustain 1, release 0.02.
  Spec S5.43 (all 0 = as before): `envN.delay` 0-5 s before the attack (a key let go in it: no note), `envN.vary` 0-1
  (each note its own A, D, R within ±25 % x vary; 0.1-0.3 for wind and string realism), `envN.attackcurve`,
  `decaycurve`, `releasecurve` -1..+1 (0 straight; + fast then slow, - slow then fast). Flute / recorder: attackcurve
  0.4-0.6; natural decays and tails: decaycurve / releasecurve -0.3 to -0.6. Delayed vibrato: an ENV with delay 0.5 into
  the LFO depth.
- **LFO 1 / LFO 2** (`lfoN.rate` 0.05-20 Hz, `lfoN.wave` Sine / Triangle / Saw / Square; Rate inputs):
  vibrato 5-6 Hz, slow movement 0.1-0.5 Hz. A cable `lfo1.rate=env2.out` makes the vibrato speed up.
  `lfoN.delay` 0-5 s (0 = at once): per note the LFO fades in after the start (nothing for half the
  delay, full at the delay) — delayed vibrato, 0.3-0.6 s for solo winds, strings and voices.
  `lfoN.polarity` Bipolar / Positive / Negative [Bipolar]: -1..+1, 0..+1 or -1..0 at lfoN.out (normal
  connections too). Positive where an input adds to a fader at its end: `vca.cv=lfo2.out` with vca.initial 0
  (pulses from silence; Bipolar would be silent half the time), `vcoN.shape=lfo2.out` from shape 0, the
  cutoff only upwards. Positive LFO 1 makes the vibrato go only sharp.
- **OUT** `out.gain` 0-4 (linear gain: the default 0.8 ≈ -1.9 dB, 1 = 0 dB, 2 ≈ +6 dB, 4 = +12 dB); a soft limiter
  catches peaks above -6 dBFS. `get_load` shows `limit_out` / `limit_main`: dB the OUT / MAIN limiter took off in
  the last second. Raise out.gain for a quiet sound until limit_out is only a little above 0 on loud chords.
- **COMB** (`comb.freq` 20-5000 Hz, `comb.key` 0-1, `comb.feedback` -0.95..0.95, `comb.damping` 0-1,
  `comb.mix` 0-1, 0 = off): a resonant tube or body. Key 1 with Freq 261.6 (C4) follows the notes;
  positive feedback = hollow, all harmonics; negative = odd harmonics, clarinet-like.
- **ENSEMBLE** (`ensemble.depth` 0-1 how far the three chorus lines sweep, `ensemble.rate` 0.15-2.4 Hz the slow
  sweep (the fast shimmer is 10 x), `ensemble.shimmer` 0-1 the fast sweep's share, `ensemble.mix` 0-1, 0 = off): the
  string-machine (Solina) chorus between COMB and DELAY; module preset "Solina" (depth 0.7, mix 0.7) turns saw
  pads into a string ensemble; "Subtle chorus", "Wide", "Vibrato strings".
- **DELAY** (`delay.time` 0.001-2 s, `delay.feedback` 0-0.95, `delay.damping` 0-1, `delay.spread` 0-1
  where 1 = ping-pong, `delay.mix` 0-1, 0 = off): echoes; 0.03 s doubling, 0.09 s slapback, 0.3-0.5 s echo.
- **REVERB** (`reverb.mix` 0-1, 0 = off; `reverb.size`, `reverb.damping`, `reverb.width` 0-1; `reverb.predelay`
  0-0.2 s; `reverb.type` Hall (smooth, the default) or Classic (older patches)): the room. Hall Size: about 0.3 s
  to 12 s of decay at the same loudness; Pre-delay 20-40 ms keeps a voice or solo instrument clear.
  Mix 0.1-0.15 small room, 0.25 hall (size 0.8), 0.35 cathedral (size 0.95).

## Recipes

- **Male "ooo"**: vco1.wave Pulse, vco1.octave -1, voice.count 1, formant.mix 1, formant.voice Baritone
  (or Bass), formant.vowel 4 (U "ooo"; 3 is O "oh"), formant.res 0.6, env1.attack 0.15, env1.release 0.4,
  lfo1.rate 5.2, vco1.fm 0.12, reverb Chamber. The preset "Male voice (ooo)" is this.
- **Female "aah" choir**: vco1.wave Pulse, VCO 2 Saw tuned 0.1 st mixed at 0.7, both FM 0.1, voice.count
  12, formant.voice Alto (or Soprano), vowel 0, res 0.6, mix 1, attack 0.35, release 0.9 (preset
  "Choir (aah)").
- **Breathy flute**: vco1.wave Sine, mix.noise 0.06 Pink, vcf1.cutoff 2500, attack 0.08, sustain 0.85,
  vibrato 5.5 Hz FM 0.15, COMB Key 1 Freq 261.6 feedback 0.4 mix 0.2, reverb Chamber (preset "Flute").
- **Brass**: Saw, VCF cutoff 900, env 2.5 octaves, ENV 2 attack 0.04 decay 0.3 sustain 0.6, voice.count 1.
- **Plucked string**: Saw or Pulse, cutoff 1200, env 2.5, ENV 1 and ENV 2 attack 0.002 decay 2 sustain 0,
  COMB Key 1 feedback 0.6 mix 0.3 (preset "Guitar (plucked)").
- **Bell / electric piano**: VCO 1 and 2 Sine, cable `vco1.pm=vco2.out`, vco1.pm 1-3, VCO 2 octave +1 or
  tune 7 st for a metallic ratio, decaying envelope (preset "Electric piano (FM)"). In one VCO: wave Op FM (see
  OPERATOR) with `vco1.index=env2.out@0.3` (presets "DX piano", "Tubular bells (FM)").
- **Pad**: two or three detuned Saws, cutoff 1200, res 0.3, attack 1.5, release 3, slow LFO, reverb 0.3.
- **SEQ, a 16-step sequencer (Spec S5.35)**: `seq.note1`-`seq.note16` (C1-C7, e.g. "D#2"), `seq.gate1`-16
  (On / Tie / Off), `seq.accent1`-16 (On / Off), `seq.length` 1-16, `seq.tempo` 40-240 BPM (a DAW's own tempo
  wins), `seq.rate` 1/8, 1/16, 1/32, 1/8T, 1/16T, `seq.swing` 0-0.75, `seq.gatelength` 0.1-1, `seq.mode` Free /
  Key, `seq.humanize` 0-1 (random late start up to 15 ms and velocity ±15 %). It plays the sound like keys (voices, envelopes, glide, LAYER); 9P /seq takes run / stop. Acid bass:
  VCF Low 24 dB, Reso 0.7, short ENV 2, glide 0.06 with Ties. Outputs seq.pitch / seq.gate / seq.accent can be
  patched (e.g. seq.accent into vcf1.cutoff). SEQ 2 (S5.36): the same `seq2.*` parameters (no tempo or mode: one
  clock) plus `seq2.on` Off / On and `seq2.chain` Off / Chain (SEQ 1 then SEQ 2 as one pattern); `seq.target` /
  `seq2.target` Main / Layer / Both — e.g. a bass line on the main sound and an arpeggio on the LAYER sound.
- **STEPS, a multitrack sequencer (Spec S5.49)**: 4 tracks, each up to 64 steps with its own duration, chord,
  gate, velocity and CV. Written over 9P /steps as lines `t1 = C4/8@100 E4+G4/16 -/16 C#3/8.~ A2/4%90^0.5`:
  notes (C0-C8, `+` joins up to 4, `-` a rest) `/` duration (32, 16, 8, 4, 2, 1; `.` dotted, `t` triplet), then
  `@velocity` (1-127, default 100), `%gate` (1-100 % of the step, default 50) or `~` (tie into the next step),
  `^cv` (0-1). A line replaces that track; `t2 =` empties it; `run`, `stop`, `clear`. Tracks of different total
  length drift (polymeter). Parameters `steps.on` (SEQ's Run starts it too), `steps.mode` Free / Key,
  `steps.swing` 0-0.75, `steps.gatescale` 0.1-1, per track `steps.target1`-4 Main / Layer / Both, `steps.mute1`-4,
  `steps.transpose1`-4 (-24..24). Tempo: `seq.tempo`. Sockets `stepsN.pitch` (the lowest note), `.gate`,
  `.velocity`, `.cv` — e.g. `vco2.pitch=steps2.pitch` plays a second line on VCO 2 alone, `vcf1.cutoff=steps1.cv@0.5`.
  Presets (Phase 103): 9P /preset `steps Bass + arp`, `steps Polymeter 3:4`, `steps Berlin school`, `steps Chord
  stabs`, `steps Walking bass`, `steps Melody with velocity` (pattern, swing, gate scale, targets Both, mute Off,
  transpose; not the tempo) — a quick start to edit from. Step record over 9P: `record 1` … `record 4` (while
  stopped), then /keys on / off (a chord = keys until all are up), `rest`, `tie`, `back`, `record off`. Live record:
  `record N` while running, each /keys on replaces the nearest step (same step, same round: a chord); `erase on` /
  `erase off` makes the steps passing rests; not in Mode Key.
- **RESONATOR (Spec S5.38)**: a struck object per voice, heard through MIX 2 In 2 (`mix2.level2` 1; `mix2.level1` 0
  to hear it alone): `res.model` Membrane / Bar / Bell / Tube / String, `res.tune` 20-2000 Hz (the pitch at C4),
  `res.key` 0-1 (0 every key the same: drums; 1 tracked: marimba), `res.decay` 0.05-8 s, `res.damping`, `res.spread`
  (0.5 = the model), `res.position`, `res.strike` Click / Mallet / Noise, `res.hardness`, `res.level`. ENV 1 should
  hold (sustain 1) so the ring is not cut. Presets in Percussion: Hand drum, Tabla, Marimba (resonator),
  Glockenspiel, Gamelan gong, Wood block; module presets Kick, Tom, Snare body, Conga, Cowbell, Gong, Triangle …
- **ADDITIVE (Spec S5.44)**: 9 sines per voice, heard through MIX 2 In 3 (`mix2.level3` 1; `mix2.level1` 0 to hear
  it alone; `additive.on` On — Off computes nothing). `additive.set` Harmonic / Organ / Odd / Bell (ratios as SINES),
  `additive.level`, `additive.lforate` (Hz, one for all; each sine starts at its own phase), shared curves
  `additive.attackcurve` / `decaycurve` / `releasecurve` (-1..1). Per sine N = 1-9: `additive.levelN` 0-1,
  `additive.delayN` / `attackN` / `decayN` (s), `additive.sustainN` 0-1, `additive.releaseN` (s), `additive.lfodepthN`
  0-1 (its loudness swings down by up to this), `additive.lfodelayN` (s, faded in from half of it). ENV 1 should hold
  (sustain 1, release at least the sines' longest) as the sines shape the note. Sockets: additive.pitch (keys.pitch),
  additive.fm (1.0 = an octave; the cable level sets the depth), additive.gate (keys.gate), additive.out. Recorder /
  flute: sine 1 strong, upper sines a few ms later and softer, a soft attack curve (+0.4..0.6), LFO depth 0.1-0.3 on
  upper sines after 0.4-0.6 s, breath via `mix.noise` 0.04 Pink with `mix.vco1` 0. Presets Recorder (additive),
  Flute (additive), Pan flute (additive), Ocarina, Clarinet (additive), Organ (additive), Bells (additive),
  Trumpet (additive), French horn (additive), Trombone, Oboe (additive), Shakuhachi (additive), Bansuri (additive),
  Duduk (additive), Koto (additive), Kalimba (additive) (plucked: sustain 0, upper sines shorter), Gamelan (additive), Steel pan (additive),
  Vibraphone (additive) (struck metal at Custom ratios), Erhu (additive) (brass: Spread 0.3-0.4, Velocity 0.7-0.8, Fill; oboe: sine 2-4 above sine 1). Macros (all 0 = off): `additive.spread` 0-1 (higher sines up to
  0.25 s later), `additive.chiff` 0-1 (burst on the upper sines at note-on), `additive.keytilt` -1..1 (per octave above
  C4 the upper sines louder +, softer -), `additive.velocity` 0-1 (soft notes darker and slower), `additive.vary` 0-1
  (per note A/D/R and levels), `additive.vibdepth` 0-1 (100 % = +-50 cents), `additive.vibdelay` (s), `additive.vibrate`
  (Hz). Breath and Fill (0 = off): `additive.breath` 0-1 (noise in a band at the pitch x `additive.breathtone` 1-8,
  Q `additive.breathwidth` 0.5-20, own envelope `additive.breathattack` / `breathdecay` / `breathsustain` /
  `breathrelease`; added on top of the sines, so it replaces the MIX noise breath), `additive.fill` 0-1 (harmonics
  above sine 9 at Fill x 9/n on sine 9's envelope; it counts in the normalisation, so keep it about 0.1-0.4).
  CV inputs additive.bright (+1: sine 9 x 4, Fill x 2; -1 darker) and additive.mix (-1 low sines only, +1 high).
  Custom ratios: `additive.custom` Off/On [Off]; On plays sine k at `additive.ratioK` (0.25-16 x the note, Init k)
  instead of the Set (Fill then adds nothing). Inharmonic: Gamelan bar 1, 2.76, 5.4, 8.93, 13.34 (pairs a few cents
  apart for beating), Vibraphone 1, 4, 10, Kalimba tine 1, 6.27, Steel pan 1, 2, 3, 4.05, 5.2.
  Additive-tab presets: Init, Recorder, Flute, Pan flute, Ocarina, Clarinet, Organ-like, Bell-like, the L61 ones (Trumpet ...
  Erhu) and Gamelan bar, Steel pan, Vibraphone (Custom ratios) (Recorder, Flute, Pan
  flute, Ocarina with Breath 0.08-0.28; Clarinet Fill 0.25, Organ-like Fill 0.2); the user's own in
  Documents/LMW-Synth Presets/ADDITIVE.
- **FM 6 (Spec S5.50)**: six sine operators per voice, heard through MIX 2 In 4 (`mix2.level4` 1; `mix2.level1` 0 to hear it
  alone; `fm6.on` On, Off computes nothing). `fm6.algorithm` 1-32, the numbering of the classic six-operator synths: 1 =
  2>1 + 6>5>4>3; 5 = 2>1 + 4>3 + 6>5; 16-18 one carrier; 22 = 2>1 + 6>(3,4,5); 32 = six carriers. `fm6.feedback` 0-1 on the
  plan's feedback operator, `fm6.level`, shared curves `fm6.attackcurve` / `decaycurve` / `releasecurve` (-1..1). Per operator
  N = 1-6: `fm6.ratioN` (0.5 1 1.5 2 3 3.5 4 5 ... 14 16), `fm6.fineN` -0.5..0.5 (0.002: slow beating), `fm6.fixedN` On +
  `fm6.freqN` (Hz, ignores the key), `fm6.levelN` 0-1 (carrier: volume; modulator: depth, 1 = index 10, 0.1-0.3 is mellow),
  `fm6.delayN` / `attackN` / `decayN` / `releaseN` (s), `fm6.sustainN` 0-1, `fm6.velocityN` 0-1 (on a modulator: hard =
  brighter), `fm6.keyscaleN` -1..1 (level per octave from C4; about -0.3 on modulators tames high notes). Own algorithm (S5.52): `fm6.algorithm` Custom + `fm6.route1`-`6` (choice names: `none`, `Out`, `to 1`, `to 3 5 Out`;
  an operator feeds only lower numbers, and may be heard too), `fm6.feedbackfrom` none / 1-6 and `fm6.feedbackto` 1-6 (the same or a
  higher one). Easier over 9P: /view `fm6 route 6>5 5>3 3>out fb 6>6` sets all of it; with `tab FM 6` /view shows the present one, also of
  1-32. Nothing to Out: silent. Init: operator 1 alone,
  a sine. ENV 1 closes the VCA: sustain 1 and a release at least the carriers'. Sockets: fm6.pitch (keys.pitch), fm6.fm (1.0 = an
  octave), fm6.gate (keys.gate), fm6.index (all modulator depths x (1 + CV)), fm6.out. The FM 6 tab draws the plan and has a box per operator (`/view`: `tab FM 6`, `fm6_operator 1`-`6` selects one; `fm6_env 2 Piano` puts an ENV preset on operator 2's delay … release; read: `fm6_feedback <from> <to>`, where the plan's feedback goes, e.g. `4 6` in algorithm 4, `0 0` none; Phase 124). Presets (Phase 111):
  9P /preset `fm6 <name>` sets every fm6 value but `fm6.on`: Init, E-piano, Tubular bells, Brass, Bass, Marimba, Harpsichord,
  Clavinet, Organ, Glass pad, Log drum — a quick start to edit from (then `fm6.on` On, `mix2.level4` 1, `mix.vco1` 0, ENV 1
  sustain 1 and its release at least the operators'). The instruments E-piano (FM 6) ... Log drum (FM 6) have all that set.
  Phase 112 adds (module preset and instrument) Celesta (C4-C8), Singing bowl (C3-C5), Balafon and Harmonium (C3-C6), and combined
  ones: Santur (E3-F6; FM 6 strikes the string: `res.in=fm6.out@0.01`, `res.model` String, both in MIX 2), Timpani (D2-C4; the
  resonator's membrane is the stick's thump), Ney (D4-G6; `additive.breath` for the air, all additive levels 0), Cor anglais
  (E3-A5; a fixed body: `vcf1.in=fm6.out`, VCF 1 Bandpass 1000 Hz with Key 0, plus some direct FM 6). Classical guitar
  (FM 6) (S5.57, Phase 128; E2-B5, 6 voices): as Santur, FM 6 the pluck (all operators under 0.2 s, else the string
  swells), `res.strike` Noise, hardness 0.75, position 0.13, damping 0.15, decay 4.5 s; `fm6.index=keys.mod@0.5` a
  harder pluck. RESONATOR has 8 modes: nothing above the 8th harmonic rings (a Karplus-Strong model follows, Phase 129).
  Phase 122 (S5.56) adds 13 woodwinds, module preset and instrument "<name> (FM 6)", 8 voices: Flute, Piccolo, Recorder, Pan flute,
  Shakuhachi, Bansuri (flutes: `additive.breath` 0.5-1, a short chiff from operator 6 on 5), Clarinet, Bass clarinet (modulator
  ratio 2 = odd harmonics), Alto sax, Tenor sax (feedback 0.3-0.35), Oboe, Bassoon, Duduk (reeds: breath 0.15-0.3); all algorithm 5,
  `fm6.fm=lfo1.out` delayed vibrato, `fm6.index=keys.mod@0.6` the mod wheel brightens. Keep to an instrument's natural
  range for realism: /view on the tab Notes gives it (`instrument Celesta: most natural from C4 to C8. ...`).
  Phase 123 (S7.23): 20 instruments "<name> (all)" (group Combined) play the variants together: the plain one on MIX 2 Level 1,
  RESONATOR Level 2, ADDITIVE Level 3, FM 6 Level 4 — each level x its own out.gain / the largest; ENV 1, effects, LFO from the
  plain one; one ADDITIVE Breath (the stronger); 8 voices. Balance by `mix2.level1`-`4`.
  Two carriers a Fine of 0.003 apart beat: give the second at most half the level, else the sound nearly vanishes at each beat.
  The VCA already follows velocity (`vca.velocity`): on carriers `fm6.velocityN` 0, on modulators 0.4-0.8.
- **DRUMS, a drum machine (Spec S5.39)**: 9P /drums — read "on/off", "running/armed/stopped" (S5.41) and lines `t1 = x...X...o...` ('.' off, 'x' on,
  'X' accent, 'o' ghost; the line's length the track's, up to 64); write such lines, or on / off, or run / stop / toggle (its own Run, S5.41; run switches On on). Per track
  `drums.soundN` (Kick, Snare, Rimshot, Clap, Closed hat, Open hat, Low / Mid / High tom, Conga, Bongo, Tabla,
  Cowbell, Woodblock, Claves, Triangle, Cymbal, Gong), `drums.tuneN`, `drums.decayN`, `drums.levelN`, `drums.panN`,
  `drums.muteN`; `drums.on`, `drums.rate`, `drums.swing`, `drums.level`, `drums.keystart` (Run waits for the first note); /drums run
  starts it without SEQ (seq.tempo; joins SEQ's next bar while SEQ runs).
- **PLAYER, a music box (Spec S5.37)**: plays a MIDI file (9P /player: load <path>, play, stop, loop on|off; no
  tool for it yet) on the sound: `player.tempo` 0.25-2, `player.transpose`, `player.loop`, `player.target` Main /
  Layer / Both. Presets "Music box" and "Kalliope" (Sines Bell set, short ring, 32 voices).
- **PLAYER records (Spec S5.45)**: /player record arms (the first note starts the take), stop ends it; the take
  is then the PLAYER's song, "take (not saved)" until /player save <path>. `player.record` Normal (notes, sustain) /
  All (also bend, mod wheel, controllers; also how loaded files play), `player.overdub` Off / On (add to the take),
  `player.click` Off / On, `player.countin` Off / 1 bar, `player.bpm` 40-240 (click, count-in, quantise, the saved
  file); /player quantise 1/8|1/16|1/32. Not a sound parameter: leave these alone when designing a sound.
- **Session recorder (Spec S7.19, standalone)**: 9P /session reads off / on / "recording <file> m:ss" / "replaying <file> m:ss / m:ss"; takes on, off, replay <file> (in Documents/LMW-Synth Sessions, .lmwsession or .gz), play, pause, stop (back to the start, the replay stays), exit (close it, the replayed sound kept), start (the first file of the session), back / forward (10 s), prev-change / next-change, prev-file / next-file, seek m:ss (or h:mm:ss), at hh:mm (time of day), speed 0.5|1|2. While on, /player refuses play and record. Not a parameter: a config.ini setting (session_record).
- **Two sounds at once (LAYER, Spec S5.33)**: `set_layer` with a preset name puts a whole second sound under
  the main one, e.g. String section + layer "Choir (aah)" at layer.level 0.5, or a split: layer.mode
  "Split low", layer.split C4, layer "Sub bass" for the left hand. layer.transpose -12 an octave lower,
  layer.detune 5-10 cents fuller. To change the layer's own parameters: `set_layer` edit (Synth 2: the
  parameters and cables are then the layer's, nothing changes in what you hear), set them, `set_layer` back.
  (`set_layer` swap exchanges the two for good.) If describe_synth says the window is editing Synth 2, your
  changes go to the layer. The effects are shared; `set_layer` off removes it. In the window the main sound is
  "Synth 1" and the layer "Synth 2"; both are on the Sound routing page (S6.39).

## Working method

1. Read the current sound (`get_sound`) or start from the nearest preset.
2. Change a few parameters at a time (`set_parameters`), then `play` a note or a chord (e.g. 48 for a
   male voice, 60-67 for most, a chord [60, 64, 67] for pads) and describe what changed.
3. Keep effects modest; leave out.gain unless the sound is too quiet or loud.
   After a sound with many voices (keys.voices above 8) or several effects, `play` a chord and check
   `get_load`: above about 70 % cpu, or any overruns, lower keys.voices or switch an effect off.
4. When the user likes it, `name_sound` and offer `save_instrument_preset`.
   When they do not like a change: with lmw-mcp, `undo` takes it back (one step per parameter, cable change
   or preset); inside the synth's Assistant tab there is no undo tool, the musician has Undo last answer.
