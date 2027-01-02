# LMW-Synth tutorial

Twelve short lessons, from the first note to remote control and the AI assistant. Each lesson starts from a **lesson sound**
(Presets ▸ Tutorial ▸ *Lesson n*), gives a few steps — *do this, listen for that* — and ends with
something to try on your own. A lesson takes 5 to 10 minutes. Lessons 1–4 are the basics; take the
others in any order.

Status: reviewed (2026-11-21). Screenshots: the *String section* preset.

**Words**: every term (VCO, cutoff, envelope, normalled, ...) is explained on the [Terms](../Terms.md)
page — also in the program, Menu › Terms... (with a Find field; select text and Ctrl+C, or right-click ›
Copy term, to paste it elsewhere). A linked word below goes there. Every module with a picture and all its settings
and sockets: the [module reference](../Modules.md).

**Conventions**
- Controls are written as *PANEL › Control*, e.g. *VCF 1 › Cutoff*.
- A cable is written *source → input*, e.g. *lfo2.out → vcf1.cutoff* (the names the Matrix tab uses).
- Double-click any fader to put it back to its default; hover over it for 2 s to see what it does,
  where its input comes from and its scale.
- Choosing a preset never touches your notes; the header shows *Patch: name\** once you have changed
  something since.

**Tabs**: the window has several pages — Synth, Matrix, Schematic, (Synth 2, Matrix 2, Schematic 2 and Sound
routing: the second sound, Lesson 9), Effects, Drums, Steps, Notes, Assistant. Choose one in the tab box at the left of the
header, right of *Menu* (or Ctrl+1 … Ctrl+9, Ctrl+0); the two most used have their own buttons beside it,
*Effects* and *Sound routing* (click again to go back). The strip under the header ("Editing Synth 1 — …") has
buttons at its right end on every tab: *Synth*, *Schematic*, *Matrix*, *Notes* — one click to jump between them (the
shown one looks pressed; with a second sound also *Synth 2*, Lesson 9). On the Additive and FM 6 tabs a *◀ Synth*
button at its left (or Esc) goes back to where *Edit…* was pressed. "The Matrix tab" below means that page.

**Playing**: the on-screen keyboard (mouse), a MIDI keyboard, or the computer keyboard:
`a w s e d f t g y h u j k o l p ;` play C4 to E5 (the row `a s d f g h j k l ;` are the white keys).
The keys work whichever control you used last, except while you type a value.

---

## Lesson 1 — First sound

**Lesson sound:** *Default* (everything at its default; Volume −1.9 dB).

![The Synth tab with the Lesson 1 sound (Default): the module panels, the on-screen keyboard below](../images/lesson1-synth.png)

1. Play a few notes and a chord. You hear a plain sawtooth: bright, buzzy, with a short click-free
   start and a short release.
2. *KEYS › Voices*: drag it down to 1 and play a chord. Only the last note sounds: one voice, like a
   flute. Back to 8 (double-click): chords again.
3. *OUT › Volume*: the overall level, up to +12 dB. The output never clips hard: a soft limiter catches
   peaks, and its lamp (*limit* at the top of OUT) lights while it works. Raise the Volume until the
   lamp only flickers on the loudest chords.
4. Look at the tabs: **Synth** (the panels you see), **Matrix**, **Schematic**, **Effects**, **Notes**.
   Open **Schematic**: the whole instrument as a drawing, the sound flowing from left to right.
   A dashed outline marks a unit that has [no effect](../Terms.md#no-effect) on the sound yet (VCO 2 and
   3 while their MIXER levels are 0); long dashes: it passes the sound unchanged (an effect at Mix 0).

![The Schematic tab: the sound flows from the keys and oscillators on the left to OUT and the EFFECTS box on the right](../images/lesson1-schematic.png)

**Listen for:** the difference between one and eight voices.
**Try yourself:** hold a note and pick *Compact* in the View box (top right): the same synthesizer,
smaller. *Compact H* makes only the panels narrower, *Compact V* only the rows lower, *Large* everything
larger. Then
*Menu › Theme*: *Dark* for a dark screen, and *Panel gradient* for panels that fade from their unit
colour to the page.

![Panel gradient on: each coloured panel fades from its title colour down to the page](../images/lesson1-gradient.png)

*Menu › Hide unused* (on the Synth and Schematic tabs) leaves only the modules that make this sound —
the others ([no effect](../Terms.md#no-effect), dashed) step aside, and the rest closes up. Patch a cable or
raise a fader and the module it brings in appears. Panels cannot be moved meanwhile; *Menu › Hide unused*
again (or *Menu › Reset layout*) brings everything back.

![Hide unused with the Lesson 1 sound: only the modules that make it](../images/lesson1-hide.png)

Your own arrangement: drag a panel by its title to another place; drag it below the last row (a *new row*
band shows) to give it a row of its own. When you like it, *Menu › Layout › Save as my default*: *Reset
layout* and every new window then start from it. *Menu › Layout › Factory layout* shows the original again.

![Compact H: narrower panels, the rows as high as before — all of row 2 fits the screen](../images/lesson1-compact-h.png)

---

## Lesson 2 — Oscillators: the raw sound

**Lesson sound:** *Lesson 2* — like Default, with *VCO 1 › Wave* on Saw and *ENV 1* sustain at 100 %
so a held note stays.

1. *VCO 1 › Wave*: try Sine (soft, flute-like), Triangle (a little brighter), Square (hollow,
   clarinet-like), Pulse (thin and nasal), Saw (bright, string- and brass-like).
2. *VCO 1 › Oct*: −1 and +1 move by octaves; *Tune* moves by semitones (±7).
3. *MIXER › VCO 2* up to 100 %: VCO 2 joins. Set *VCO 2 › Tune* to 0.08 (8 cents): the sound
   starts to move and get wider — **detune** ([tune](../Terms.md#tune)), the classic way to make one note sound like several.
4. *VCO 2 › Oct* +1 and *Tune* 0: an octave on top, organ-like. *VCO 2 › Tune* 7: a fifth.
5. *MIXER › Noise* to 10 %: a breath on top of the tone. *NOISE › Colour*: White, Pink (softer),
   Brown (darker).
6. *VCO 1 › Wave* Square, then *VCO 1 › Shape* slowly up: the square narrows to a thin pulse
   ([shape](../Terms.md#shape)). Patch *LFO 2 › Out* to *VCO 1 › Shape* (Shape at 40 %): the width moves —
   pulse-width modulation, the rich, slowly moving sound of *Presets › Synth › PWM strings*.
7. *VCO 1 › Wave* **Sines**: the VCO now plays the 9 sines of the **SINES** panel (a 4th row, below OUT;
   [sines](../Terms.md#sines)), like the drawbars of an organ ([drawbar](../Terms.md#drawbar)). Raise *16'*
   and *4'* next to *8'*: a fuller organ. *SINES › Set* Bell: bell partials; *Chain* up: brighter, FM-like.
   *SINES › Presets › Jazz 888000000*, or *Presets › Keyboards › Church organ*. Two manuals: *VCO 2 › Wave* Sines,
   *MIXER › VCO 2* up, then on SINES pick *VCO 2* and set *Same* to *Own*: VCO 2 gets its own registration (e.g. 16' only
   under VCO 1's flutes). *VCO 1 › Shape* up bends each sine brighter, even *8'* alone (see it on the
   [scope](../Terms.md#scope)); the high sines get louder too. While no VCO uses Sines, the SINES panel is one column
   (a click opens it).

   ![The SINES panel with the Church organ preset](../images/lesson2-sines.png)

8. **Every overtone its own envelope**: *Presets › Woodwinds › Recorder (additive)*. The **ADDITIVE** panel
   (4th row) adds 9 sines per voice ([additive](../Terms.md#additive)); unlike SINES, each has its own envelope
   and LFO. *ADDITIVE › Edit...* opens the **Additive** tab: pick a row (*Level*, *Delay*, *Attack* …) and drag
   across the bars to draw it for all nine; the drawing below shows each sine's level over time. Raise the
   *Delay* of the upper sines: the tone gets brighter just after the start. *LFO depth* on a few upper sines with an
   *LFO delay*: the overtones start to breathe once the note is held. It sounds through *MIX 2 › Level 3*.
   The macros change all nine at once: raise *Chiff* for the short "tu" at the start of each note, *Vibrato Depth*
   with a *Delay* of 0.5 s for a singing tone, *Velocity* so soft notes sound darker. Try *Presets › Pan flute*
   and *Ocarina* on the tab. *Breath* adds the air: noise that follows the note (*Tone*, *Width*, and its own
   envelope, all in the *Breath* box). *Fill* adds the overtones above the 9th, for a reedy or organ-pipe tone. Made something you like? *Presets ›
   Save as preset...* keeps it under *Your presets*.

   ![The Additive tab with the Recorder (additive) preset](../images/lesson2-additive.png)

**Listen for:** how much character the wave alone gives — before any filter.
**Try yourself:** VCO 1, 2 and 3 all on Saw, Tune 0, +0.1 and −0.08, mixer 100/80/60 %: a string
section from three oscillators.

---

## Lesson 3 — The filter: shaping the tone

**Lesson sound:** *Lesson 3* — VCO 1 Saw, *VCF 1 › Cutoff* 1 kHz, Reso 20 %.

![The VCF 1 panel with the Lesson 3 sound: Cutoff 1.00 kHz, Reso 20 %, Slope 24 dB, Type Low](../images/lesson3-vcf.png)

1. Hold a note and move *VCF 1 › Cutoff* slowly from the top to the bottom: the sound goes from
   bright to dull, as if a hand covers a speaker. That is a **lowpass** filter (see [cutoff](../Terms.md#cutoff),
   [filter type](../Terms.md#filter-type)).
2. *Reso* up to 70 %: a whistling peak at the cutoff. Sweep the cutoff again: the classic "wow".
   Near the top the filter sings on its own.
3. *Type*: High (the low end disappears, thin), Band (only around the cutoff, telephone-like),
   Notch (a hole). *Slope*: 36 dB is the steepest, 6 dB gentle.
4. *VCF 1 › Key* 100 %: play low and high notes. The cutoff now follows the keys, so high notes are
   as bright as low ones — as on real instruments.
5. *VCF 2*: a second filter after the first. Set it to High, Cutoff 300 Hz: VCF 1 removes the top,
   VCF 2 the bottom. The box under *VCF 2 › Type* says Serial; set it to Parallel: both filters get the mixer and are mixed 50/50.

**Listen for:** the cutoff decides "bright or dark", resonance "neutral or vocal".
**Try yourself:** VCF 1 Low 24 dB at 500 Hz, Reso 75 %: a squelchy acid bass (play low notes). Then
*MIXER › VCO 1* 0 %, *Reso* 100 %, *Key* 100 %: no oscillator at all — the filter itself sings a sine
that follows the keys.

---

## Lesson 4 — Envelopes: how a note starts and ends

**Lesson sound:** *Lesson 4* — VCO 1 Saw, *VCF 1 › Cutoff* 600 Hz, *VCF 1 › Env 2* +3 oct.

**ENV 1** shapes the loudness (it drives the [VCA](../Terms.md#vca)), **ENV 2** the filter (it drives the cutoff, by the
*Env 2* fader of each VCF). Each [envelope](../Terms.md#envelope) has Attack, Decay, Sustain, Release ([ADSR](../Terms.md#adsr)):
attack = time to rise, decay = time to fall to the sustain level, release = time to die away after
the key is let go.

![The ENV 2 and ENV 1 panels with the Lesson 4 sound](../images/lesson4-env.png)

1. *ENV 1 › Attack* 1 s: notes swell in, like strings. Back to 10 ms.
2. *ENV 1 › Sustain* 0 %, *Decay* 400 ms: a pluck. *Release* 1 s: it rings on after the key.
3. Now the filter: *ENV 2 › Decay* 300 ms, *Sustain* 0 %. Each note starts bright and closes: the
   brightness moves, not only the loudness. Try *VCF 1 › Env 2* at −2 oct: opening instead of closing.
   More: the button *Basic ▸* in the ENV title shows the page *Shape* — *A curve* +60 % with *Attack* 150 ms: the soft
   swell of a flute — and *Time*: *Delay* 300 ms (the note waits), *Vary* 30 % (every note a little different).
4. Choose *ENV 1 › Presets › Piano*, then *Pad (slow)*: the panel's presets set all four faders at
   once; the title bar shows the preset name, with "\*" once you change a fader.
5. **A spare envelope**: *ENV 3*, *ENV 4* and *VCA 2* (last row) do nothing until you patch them. A vibrato that
   comes in late, as a violinist plays it: cables *LFO 1 › Out → VCA 2 › In* and *VCA 2 › Out → VCO 1 › FM* (*ENV 3*
   already opens *VCA 2*); *VCO 1 › FM* 0.5, *ENV 3 › Attack* 1.5 s, *Sustain* 100 %. Hold a note: it starts
   still, then begins to sing. Remove the cables when you are done.
6. **See it** ([scope](../Terms.md#scope)): *Menu › Scope* (or *SCOPE › On*), a cable *ENV 1 › Out →
   SCOPE › In*, *SCOPE › Time* 1 s. Play a short note: the screen draws the rise, the fall to the
   sustain level, the level while you hold the key and the release. Change the faders and watch the
   shape change. Remove the cable and switch the scope off when you are done.

   ![The SCOPE panel: ENV 1 at Time 1 s, a note held 0.3 s](../images/lesson4-scope.png)
7. **Let it play itself** ([sequencer](../Terms.md#sequencer)): the **SEQ** panel (4th row) holds 16
   [steps](../Terms.md#step). *SEQ › Presets › Bass line*, then *Run* (or Space): the steps play the sound
   you are shaping. Now move *ENV 1 › Decay* and *VCF 1 › Cutoff* while it runs. Each step has a note
   fader, a gate button (On, [Tie](../Terms.md#tie): held into the next step, — : a rest) and an
   [accent](../Terms.md#accent) button (A: louder). *Swing* moves every second step later
   ([swing](../Terms.md#swing)); *Human* adds a little random timing and loudness, less mechanical. *Mode* Key: with Run on, hold a key — the pattern starts from step 1,
   transposed by the key.

   ![The SEQ panel running the Acid line pattern](../images/lesson4-seq.png)

   A second sequencer, **SEQ 2**, sits in the 5th row: *SEQ 2 › On*, *Presets › Arp up*, *Rate* 1/8 — it runs
   beside SEQ 1 on the same tempo. With a [layer](../Terms.md#layer) sound, set *SEQ › Target* Main and
   *SEQ 2 › Target* Layer: a bass line and an arpeggio, two sounds at once. *SEQ 2 › Chain* plays SEQ 1's steps
   and then SEQ 2's as one long pattern ([chain](../Terms.md#chain)). On the Schematic tab, while they run,
   dotted arrows show where their notes go: SEQ → KEYS ("notes"), "→ LAYER" in the block, SEQ 2 → SEQ ("chain").

   ![SEQ 2 with Arp up at 1/8, side by side with SEQ 1](../images/lesson4-seq2.png)

   **A music box**: *Presets › Plucked & mallets › Music box*, then *PLAYER › Load...* (5th row) and choose a
   [MIDI file](../Terms.md#midi-file) (a free one, e.g. from midiworld.com): *Play*. *Tempo* slows it down,
   *Transpose* moves it, the bar jumps. With a layer sound and *Target* Both, the melody and its
   accompaniment can sound different (LAYER Mode Channel 2: the file's second channel on the layer).

   ![The PLAYER playing a little tune with the Music box preset](../images/lesson4-player.png)

   **Record what you play**: press *PLAYER › Rec* (it shows "Armed: play to start") and play a few notes; the
   first note starts the [take](../Terms.md#take). Press *Stop rec* (or *Stop*): the take is now the PLAYER's,
   *Play* plays it back. *Quantise › 1/16* straightens the timing; with *Overdub* On a second *Rec* adds a
   part to it; *Click* On and *Count-in* 1 bar give a beat to play to. *Save take...* keeps it as a .mid file.
   Until then it is kept in the saved state and, should LMW-Synth crash, offered back at the next start.

   ![The PLAYER recording: Stop rec, the bar says Recording](../images/lesson4-record.png)

   **A longer pattern** ([STEPS](../Terms.md#steps)): the *Steps* tab (in the tab box, after Drums) has four
   tracks; each step is a box as wide as it lasts. Click track 1's "+" (after its last step) to add a step, then type its
   note in the editor below (*Notes* C3, or click the field and play a key), choose *Duration* 1/8 and *Dotted*,
   and *Add after* for the next. Set *Velocity* low on some steps and *Tie* on others; *Run* plays the tracks,
   each looping on its own length. To let a track drive one module alone, go to the *Synth* tab: the *STEPS* panel
   (last row) has the sockets of the four tracks. Drag a cable from track 1's *Pitch* to *VCO 3 › Pitch*: that
   track now drives VCO 3 alone. A double-click on the panel brings you back to the Steps tab, where the track shows
   "pitch → vco3.pitch".

   **Play the steps in** ([step record](../Terms.md#step-record)): choose *New step* 1/8, press *Rec* beside
   track 2 and play a few keys, one after the other: each becomes a step. Hold three keys and let go: a chord. Press
   *Rest* for a pause, *Tie* to hold the last step into the next, Backspace to take a step back. *Rec* again (or
   *Run*) ends it. Or begin from *Presets › Walking bass* and change it.

   ![Step record on track 2: Rec lit, the black bar where the next step goes](../images/lesson4-steprec.png)

   **Play along** ([live record](../Terms.md#live-record)): choose *Presets › Berlin school*, press *Run*, then
   *Rec* beside track 1 (it blinks). Play a key in time: it lands on the nearest step and replaces its note; two
   keys in the same step make a chord. The next round plays what you played. Hold *Erase* (or Backspace) for a
   moment: the steps passing become rests. *Stop* ends the take; one *Undo* takes the whole take back.

   ![Live record on track 1 while Berlin school runs: the bar at the play point, the new notes in the first steps](../images/lesson4-steplive.png)

   ![The Steps tab running: a bass line, chords, a melody with triplets and a CV ramp](../images/lesson4-steps.png)

**Listen for:** a pluck has a fast attack and no sustain; a pad a slow attack and long release.
**Try yourself:** ENV 1 attack 5 ms, decay 1 s, sustain 0; ENV 2 the same: a plucked string.

---

## Lesson 5 — Movement: vibrato and tremolo

**Lesson sound:** *Lesson 5* — VCO 1 Sine, ENV 1 sustain 100 %.

1. *VCO 1 › FM* to 0.3 st: [vibrato](../Terms.md#vibrato). **LFO 1** (a slow oscillator, an [LFO](../Terms.md#lfo)) is connected to the FM inputs of
   all three VCOs; the FM fader sets how much. The mod wheel of a MIDI keyboard adds to it.
2. *LFO 1 › Rate*: 5–6 Hz is a singer's vibrato; 0.5 Hz a slow drift; 15 Hz a nervous warble.
   *LFO 1 › Wave* Square: a trill between two pitches.
3. *LFO 1 › Delay* to 1 s and play long notes: each note starts plain and the vibrato comes in after it
   ([delayed vibrato](../Terms.md#delayed-vibrato)), as a singer or violinist does: nothing for the first
   half second, then it fades in, full at 1 s. The delay counts **per note**: in a chord every note fades in
   from its own start. The LFO itself keeps running; what is delayed is how much of it each note gets —
   wherever LFO 1 goes into a voice (the VCOs' FM, a VCF, the VCA, any cable from *lfo1.out* to a voice).
   A cable from LFO 1 straight to OUT, or to an LFO's Rate, is **not** delayed: there the LFO is used once
   for all notes together (their hover text says so). The Schematic shows "delay 1.00 s" under LFO 1, and
   the hover texts of the sockets it feeds say "delayed". Set it back to 0 s.

   ![The LFO 1 panel: Rate 5 Hz, Delay 1.00 s](../images/lesson5-lfo1.png)

4. *VCA › Tremolo* to 50 %: the loudness pulses ([tremolo](../Terms.md#tremolo)). That is **LFO 2**, connected to the VCA's Mod input.

   ![The VCA panel: Tremolo 50 %](../images/lesson5-vca.png)

5. *LFO 2 › Rate* 25 Hz, *Tremolo* 80 %: a growl; on a vowel (lesson 7) this becomes a rolled "rrr".
6. The LFO's speed can be changed by a signal too: Lesson 6 shows how, with a cable from ENV 2 to
   *LFO 1 › Rate*, so the vibrato speeds up while a note is held.

**Listen for:** vibrato moves pitch, tremolo moves loudness.
**Try yourself:** a slow LFO 1 (0.3 Hz) with *VCO 2 › FM* 0.15 and VCO 2 mixed in: a gently drifting pad.
Then patch *lfo2.out* → *vca.cv*, set *VCA › Initial* 0 and LFO 2's polarity box (under Wave) to **+**: the sound
pulses up from silence and back. With **±** it is silent half the time: the lower half of the wave is below 0.

---

## Lesson 6 — Cables: the patch

**Lesson sound:** *Lesson 6* — like Lesson 3 (filtered saw), Cutoff 800 Hz.

LMW-Synth is **[semi-modular](../Terms.md#semi-modular)**: everything is already connected ("[normalled](../Terms.md#normalled)", the dashed lines in the
Schematic), and a cable replaces a normal connection where you want something else.

1. Sockets are under the panels: white = input, black = output. The ring around each tells the kind of
   signal it is made for: solid blue = audio (sound), double orange = control voltage (a signal that moves a
   setting, like an LFO or an envelope), dashed magenta = gate (on / off); the hover text says it too, and
   the Schematic has a legend. Any output may still go to any input — a VCO on another VCO's FM is FM
   synthesis. Drag from *LFO 2 › Out* to *VCF 1 › Cut* (the cutoff input). The filter now wobbles with LFO 2 instead of following ENV 2.
2. Choose **Matrix** in the tab box: every input of the synth is a row, every output a column (the effects
   have their own matrix on the Effects tab, Lesson 9). The cable is a filled cell
   at 100 %. Click the cell (that only selects it) and drag up/down, or use the slider on the right:
   set it to 30 %. A click on an empty cell makes a cable at 100 %, a double-click removes a cable, and
   right-click opens a small menu (100 %, Type level..., Remove cable). A ring in a cell shows a normal
   connection, used while that input has no cable; a dashed ring one that a cable replaced (here env2.out
   on vcf1.cutoff: the cable from LFO 2 took its place — add env2.out as a second cable to have both).

   ![The Matrix tab: inputs as rows, outputs as columns; rings are the normal connections; the cable lfo2.out → vcf1.cutoff at 30 %](../images/lesson6-matrix.png)

   Modules that do nothing yet (no cable, no normal connection: the sequencers, STEPS, the mini VCAs) are
   folded into a narrow grey band with ▸ ([collapsed group](../Terms.md#matrix)). Click a band to open it;
   right-click a label for *Collapse*, *Expand all* and *Collapse unused*. A group that gets a cable opens by
   itself. When the grid is taller or wider than the window it scrolls: the wheel up and down, Shift + wheel
   sideways (or the scroll bars); the names stay at the edges.

   ![The upper right of the matrix: SEQ, SEQ 2 and STEPS 1 to 4 folded into bands](../images/lesson6-matrix-bands.png)

3. Cables add up: in the Matrix also set *env2.out × vcf1.cutoff* to 100 %: envelope **and** wobble.
4. Back on **Synth**: drag the cable's plug from *VCF 1 › Cut* into empty space to remove it.
   Right-click (or Tab to a socket and press Enter) for a menu of connections. At its bottom every
   connection of that socket has a fader: drag it to change the level while you listen (*Type a level*
   in the same menu does it without a mouse).
5. *ENV 2 › Out* → *LFO 1 › Rate*, *VCO 1 › FM* 0.3 st: the vibrato speeds up as a note is held.
6. **Schematic** tab: cables are solid lines, normal connections dashed; you can patch there too.
7. Fully modular: click **Modular** in the OUT panel's title bar ([modular mode](../Terms.md#modular-mode)). The normal
   connections that carry sound become real cables — the Schematic shows them solid, the Matrix as filled
   cells — and the sound stays the same. Now remove the cable into *VCA › In*: silence, nothing comes back.
   Click **Modular** again: the cables that were normal connections go, the default returns (your own cables stay).

**Listen for:** a cable on an input switches off its normal source — unplug it and the default returns.
**Try yourself:** *noise.rand* (the random steps of NOISE) → *vcf1.cutoff* at 40 %: the classic
"sample & hold" bleeps.
**Inverted:** right-click *VCF 1 › Cut* and drag the *env2.out* fader below 0 (to −50 %): the
envelope now closes the filter as it rises. Modulation inputs take −100 … +100 %; *keys.pitch* at
−30 % on *VCA › Mod* makes low notes louder.

---

## Lesson 7 — Voices: vowels with FORMANT

**Lesson sound:** *Lesson 7* — VCO 1 Pulse, VCO 2 Saw (+0.1) at 70 %, FORMANT Mix 100 %, Voice Tenor.

![The FORMANT panel with the Lesson 7 sound: Voice Tenor, Vowel A, Mix 100 %](../images/lesson7-formant.png)

1. *FORMANT › Vowel*: slide from A to U and play. The filter shapes the sound like a mouth ([formant](../Terms.md#formant)): aa, ee,
   ii, oo, uu, gliding in between.
2. *FORMANT › Voice*: Bass, Baritone, Tenor, Alto, Sopr(ano), Child — the vowels move up.
3. *FORMANT › Reso*: higher is more pronounced, lower more natural.
4. A vowel that moves: in the **Matrix**, set *lfo2.out × formant.vowel* to **10 %** (100 % would swing
   over all vowels): a slow "aa-ee-aa". *LFO 2 › Rate* 0.5 Hz.
5. Try *Presets* (top) › *Choir (aah)* and *Male voice (ooo)*.

**Listen for:** a bright source (Pulse, Saw) gives clear vowels; a sine has nothing to shape.
**Try yourself:** Voice Baritone, Vowel O, LFO 2 at 25 Hz with *VCA › Tremolo* 60 %: a rolled "rrr".

---

## Lesson 8 — FM: bells and electric pianos

**Lesson sound:** *Lesson 8* — VCO 1 and VCO 2 Sine, VCO 2 not in the mixer, cable *vco2.out → vco1.pm*.

**Phase modulation** ([PM](../Terms.md#pm); called FM on DX synthesizers, see [FM](../Terms.md#fm)): one oscillator wobbles the phase of another so fast
that you hear new overtones instead of vibrato.

![The Schematic with the Lesson 8 sound: the cable from VCO 2's output to VCO 1's pm input](../images/lesson8-schematic.png)

1. *VCO 1 › PM* from 0 up to 2: the plain sine gets brighter and brighter. The fader is the
   **index**; the lower half of its travel (0–2) is the most musical. On the Schematic, right-click the
   *VCO 1* block: its panel opens beside it, so you can turn PM while you watch the cable (× or Esc closes it).
   Its title bar has the panel's buttons (Presets; Page on ENV, Modular on OUT); *Synth tab* takes you to the
   panel there, with the mouse pointer on it.

   ![VCO 1's panel opened from the Schematic, beside its block](../images/lesson8-popup.png)
2. *VCO 2 › Oct* +1: a different, bell-like set of overtones. *VCO 2 › Tune* 3.5 or 7: metallic.
3. *ENV 1* as in *Piano* (fast attack, long decay, no sustain): an electric piano.
   **PM that follows an envelope** ([MVCA](../Terms.md#mvca)): move the cable to *vco2.out → MVCA 1 › In*, add
   *ENV 2 › Out → MVCA 1 › CV* and *MVCA 1 › Out → VCO 1 › PM* (MVCA 1 › Level 100 %). Now the brightness is
   loudest at the attack and fades with ENV 2 (*Decay* 0.5 s, *Sustain* 0): the bell gets mellow as it rings.
   *MVCA 1 › Level* 50 % halves the brightness all the way; *ENV 2 › Sustain* 20 % keeps a little after the decay.
4. **Feedback**: remove the cable, then *vco1.out → vco1.pm* and PM 1.5: the sine turns into a buzzy,
   saw-like tone.
5. The PM violin: *lfo1.out* into all three PM inputs, PM 0.6 on VCO 1 and 2, Saw waves — see
   *Presets › Strings › Violin (PM vibrato)*.
   **FM in one VCO** ([Op FM](../Terms.md#op-fm)): remove the cables, *VCO 1 › Wave* Op FM. The **OPERATOR**
   panel (4th row) is now solid: VCO 1's own modulator. *Index* 0 is a plain sine, 2 bright; *Ratio* 3.5 and
   *Fine* +0.04 make a bell, *Feedback* 40 % with Ratio 1 brass. A cable *ENV 2 › Out → OPERATOR › Idx 1* makes
   each note bright at the start and mellow as it rings — the same as the MVCA patch in step 3, without the
   MVCA. *Presets › Keyboards › DX piano* and *Tubular bells (FM)* are built this way.

   ![The OPERATOR panel with VCO 1 on Op FM](../images/lesson8-operator.png)

   **FM with six operators** ([algorithm](../Terms.md#algorithm)): *Presets › Default*, then **FM 6** (last row) *On*,
   *MIX 2 › Level 4* 100 % and *Level 1* 0: a plain sine. *Edit…* opens the FM 6 tab. Operator 2 bends operator 1: its
   *Level* 25 %, *Decay* 0.8 s, *Sustain* 10 % — bright at the strike, then mellow. Choose *Algorithm* 5: three such
   pairs. In the second, operator 3 *Level* 70 %, operator 4 *Ratio* 14, *Level* 15 %, *Decay* 0.2 s, *Sustain* 0: the
   tine of an electric piano. *ENV 1* closes the sound at the end: *Sustain* 100 %.
   Each operator is a column: *Pitch*, *Level* and its own *ENV*, coloured as the panels of the same kind. *Presets* in
   an operator's ENV box gives it the times of an ENV preset: *Piano* on operator 2 makes the strike ring out for 3 s.
   On a small screen choose *View size › Compact* (top right): the tab then fits 1280 px wide.
   Finished ones: *Presets* on the FM 6 tab, or whole instruments such as *Presets › Keyboards › E-piano (FM 6)* and
   *Presets › Percussion › Log drum (FM 6)*; open the tab to see how each is made.

   **Your own algorithm**: with algorithm 5 press *Edit as Custom*: the same plan, now yours. Drag in the drawing from
   operator 6 to operator 1: a third voice in the first pair's sound. Drag from 2 down to *Out*: you hear the modulator
   itself too. Click a line to remove it; Undo takes any step back. A higher number can bend any lower one; from a box to
   itself (out and back) or to a higher number is the one feedback. *Wire 2 ▾* offers the same as a menu. The title of
   the drawing shows where the feedback goes (orange loop, "FB"); *Feedback* under it sets how much: up to 100 % the
   operator turns from a sine to a buzz. The blue *Curves* module below shapes all six envelopes at once.

   ![The FM 6 tab with algorithm 5](../images/modules/fm6-tab.png)

6. **Struck instead of played**: *Presets › Percussion › Marimba (resonator)*. The **RESONATOR** (4th row)
   is a struck object ([resonator](../Terms.md#resonator)): a strike ([exciter](../Terms.md#exciter)) sets
   its [modes](../Terms.md#mode) ringing. *Model* Membrane, *Key* 0: a drum at every key; *Bell*: a gong.
   *Strike* Click is sharp, Mallet softer (*Hardness*). It sounds through *MIX 2 › Level 2*; a cable from
   *NOISE › Out* to *RESONATOR › In* lets the noise excite it instead.

   ![The RESONATOR with the Marimba (resonator) preset](../images/lesson8-resonator.png)

   **Modules together**: *Presets › World › Santur*. FM 6 gives the light hammer and the bright start; a cable *FM 6 ›
   Out → RESONATOR › In* lets it strike the resonator's string, which rings on. Turn *MIX 2 › Level 2* down to hear FM 6
   alone, *Level 4* down for the string alone. *Presets › Plucked & mallets › Classical guitar (FM 6)* is made the same
   way: FM 6 is the finger or nail, the string rings in the RESONATOR (a Noise strike near the bridge for the bright
   partials); the mod wheel makes the pluck harder. *Presets › Woodwinds › Cor anglais* sends FM 6 through *VCF 1* as the
   wooden body: always near 1 kHz, whatever key you play. The Notes tab says on which keys each instrument sounds most
   natural ([natural range](../Terms.md#natural-range)), where it comes from and how it is played: read it for Santur
   before you play — fast repeated strokes, as with the light hammers. *Presets › Woodwinds* also has 13 winds made
   with FM 6, e.g. *Alto sax (FM 6)*: the air comes from ADDITIVE *Breath*, the mod wheel makes them brighter; keep to
   the keys the Notes tab gives. *Presets › FM 6* lists every instrument with FM 6
   in it, *Presets › Additive* those with ADDITIVE. *Presets › Combined* plays the variants of one instrument
   together, e.g. *Clarinet (all)*: the plain one, the ADDITIVE one and the FM 6 one at once. Each part has its own
   fader on *MIX 2* (Level 1 the plain one, 2 RESONATOR, 3 ADDITIVE, 4 FM 6; the Notes tab says which): pull one
   down to hear the others.
7. **A drum machine**: the **Drums** tab ([drum machine](../Terms.md#drum-machine)). *Presets › Rock*, then *Run*
   (or Space on this tab, Shift+Space on any tab): eight tracks, each its own drum sound, without the synth — to play
   along, play the keys over them. Tick *Key start* and press *Run*: the drums wait ("Armed") for your first note. SEQ
   has its own Run; started while the drums play, it joins at the next bar. A click on a step cycles on, accent, ghost
   ([ghost note](../Terms.md#ghost-note)) and off. Set a track's *Length* to 12 while the others stay 16: it drifts
   against them ([polymeter](../Terms.md#polymeter)). Try *Presets › Bossa nova*, *Son clave 3-2*, *Teental*. A MIDI
   keyboard on channel 10 plays the drums too, and the PLAYER plays a MIDI file's drum part on them.

   ![The Drums tab playing Rock](../images/drums.png)

**Listen for:** FM gives brightness without a filter; index and ratio change the character a lot.
**Try yourself:** *Presets › Keyboards › Electric piano (FM)* and raise *VCO 1 › PM* step by step.

---

## Lesson 9 — Effects: comb, ensemble, delay and reverb

**Lesson sound:** *Lesson 9* — *Flute* without its comb and reverb (all effect Mix faders at 0).

The **Effects** tab: SYNTH (the instrument) → COMB → ENSEMBLE → DELAY → REVERB → MAIN (what you
hear), connected by default; [Mix](../Terms.md#mix) 0 means an [effect](../Terms.md#effect) is off. In a narrow window REVERB and MAIN wrap to
a second row. Drag an effect's title left or right to change the order: the connections follow (e.g. REVERB
first, then COMB, rings the comb on the reverb's tail). Below the panels and the matrix the effects' own
Schematic draws them in that order; you can patch and move the blocks there as on the Schematic tab. A click on the SYNTH
panel goes back to the Synth tab; a double-click on the SYNTH symbol of the effects Schematic opens the synth
Schematic.
Next to MAIN (or below the panels) is the effects' own
[matrix](../Terms.md#matrix): the same connections as a grid, in the effects' order — a click in a cell
makes a cable.

![The Effects tab with the Lesson 9 sound and the ENSEMBLE preset Solina: SYNTH, COMB, ENSEMBLE, DELAY, REVERB and MAIN](../images/lesson9-effects.png)

![The Effects tab's Schematic with the order REVERB, COMB, ENSEMBLE, DELAY (REVERB dragged to the front): the blocks follow the order](../images/lesson9-fxschematic.png)

1. *REVERB › Mix* 25 %, *Size* 80 %: a hall. *Damping* darker, *Width* narrower or wider, *Pre-delay*
   30 ms: the flute stays clear in front of the hall. *Type* Classic is the reverb of older versions.
2. *COMB › Mix* 30 %, *Key* 100 %, *Freq* 262 Hz (C4), *Feedback* 40 %: a resonant body that
   follows the notes — the breathy flute gets a tube.
3. *COMB › Feedback* −50 %: odd harmonics, clarinet-like. *Damping* softens it. Back to *COMB › Mix* 0.
4. *Presets › Strings › String section*, then *ENSEMBLE › Mix* 0 and back to 70 %: the string-machine chorus
   (as in the Solina; [ENSEMBLE](../Terms.md#ensemble)) that makes the saws wide and moving. *Depth*: how far it sweeps; *Shimmer*: the
   fast trembling; *Rate*: both sweeps faster or slower. *ENSEMBLE › Presets › Wide* or *Subtle chorus*.
5. *DELAY › Mix* 30 %, *Time* 350 ms, *Feedback* 40 %: echoes. *Spread* 100 %: they bounce between
   left and right (ping-pong). *Damping*: each echo darker.
6. Hold a note and move *DELAY › Time* while the echoes ring: their pitch bends, like a tape
   machine slowing down — the "dynamic" delay.
7. Order with cables: on the Effects tab, *SYNTH › Out* → *REVERB › In*, *REVERB › Out* →
   *COMB › In*, *COMB › Out* → *MAIN › In*: now the comb colours the reverb too (ensemble and delay are
   out of the chain until you patch them back). The effects matrix shows the three cables (or click them
   there: *out.out × reverb.in*, *reverb.out × comb.in*, *comb.out × main.in*).
8. **Stereo**: on the Synth tab, *OUT › Spread* 60 % (the box under it: Keys) and play a chord across the
   keyboard: low notes come from the left, high notes from the right, as on a piano — each voice gets its
   own place before the effects, so the reverb and delay sound wider ([spread](../Terms.md#spread)). Set the box to
   Voices with *KEYS › Voices* 6: even one note played twice moves. *OUT › Pan* moves the whole sound
   ([pan](../Terms.md#pan)); a cable from *LFO 2 › Out* to *OUT › Pan* makes it wander (auto-pan).
   One voice can be stereo too: **MIX 2** (after the filters) has a Pan for each input — *Presets › Woodwinds ›
   Choral flute* sends VCO 1 through VCF 1 to the left and VCO 2 through VCF 2 to the right
   ([MIX 2](../Terms.md#mix-2)). A cable into one of its inputs replaces the module there: each filter can get its own input.

Each effect has its own **Presets** in its title bar, e.g. *DELAY › Presets › Ping-pong* or
*COMB › Presets › Hollow tube*.

9. **A second sound**: choose **Sound routing** in the tab box ([sound routing](../Terms.md#sound-routing)):
   Synth 1 (your String section) on the left, Synth 2 ([layer](../Terms.md#layer)) on the right. *Synth 2 ›
   Sound › Voices › Choir (aah)*: every key now plays the strings and a choir together; *Level* sets how loud
   the choir is, *Transpose* −12 puts it an octave lower, *Detune* a few cents makes it fuller. *Mode* Split
   low ([split](../Terms.md#split)): below C4 only the choir, from C4 only the strings — the bar over the keys
   shows it; drag the split mark to move it. To change the choir's own sound, press **Edit Synth 2** (or choose
   *Synth 2*, *Matrix 2*, *Schematic 2* in the tab box; [Synth 2](../Terms.md#synth-2)): the same pages, now
   with the choir — a yellow strip says so, and you still hear both sounds as before. Edit it, then choose
   *Synth* to go back. (*Swap* exchanges the two for good.) *Synth 2 › Sound › Off* removes it.

   ![Sound routing: Choir (aah) as Synth 2 under the String section, split at C4](../images/lesson9-layer.png)

**Listen for:** COMB is tied to the pitch (with Key), DELAY to time, REVERB to the room.
**Try yourself:** COMB Key 0 %, Freq 100 Hz, Feedback 90 %: a metallic, flanger-like ring; DELAY
Time 30 ms, Feedback 70 %: a short metallic repeat (a slap echo).

---

## Lesson 10 — Presets and patches

**Lesson sound:** *Clarinet*.

1. *Presets* (header) › *Woodwinds* › *Clarinet*: a whole sound — modules, voices (1), comb, reverb (the
   instruments are grouped by family: Woodwinds, Brass, Strings, Keyboards, Plucked & mallets, Voices,
   Synth, and World; each world instrument is also in its family, below a line). Look at the
   panels: VCO 1, VCF 1, ENV 1 and ENV 2 show "Clarinet" in their title bars; on the Effects tab
   COMB shows "Clarinet" and REVERB "Chamber".
2. Change *VCF 1 › Cutoff*: the header says *Patch: Clarinet\**, the VCF 1 title *Clarinet\**.
3. *Module presets*: *VCF 1 › Presets › Oboe* changes only that filter.
4. *Presets › Save as instrument preset…*: your sound, under *Your presets* from now on.
   *Save…* writes a patch file (with your notes); *Load…* reads one. Both are plain text you can
   open in an editor.
5. The **Notes** tab: write what you did; it is saved with the patch.
6. Click *○ Rec* in the header, left of CPU (standalone; or *Menu › Session › Record sessions*): from now on everything
   you play and change is written down with its time; the button turns red, *● Rec m:ss*. Experiment for a few
   minutes, then the button's *▾* (or a right-click on it) › *Replay this session*: you hear what you played and see
   the faders move, the cables change and the panels you moved (rack or Schematic) go to their new places
   (*Replay other…* picks an older file). Use the replay bar: *Pause*, *▶▶* to skip ahead, *Change ▶* to
   jump to the next thing you changed, *Events* for the presets you loaded, *Go to* 1:30; *Stop* goes back to the
   start. *Exit* keeps the replayed sound; *Undo* "Replay" brings back yours. Switch it off again in the same menu if
   you do not want to keep sessions.
7. *Presets › World › Ney (Rast)*: play C D E F G on the white keys. E sounds between E flat and E: a
   [maqam](../Terms.md#scale-tuning), not a wrong note. The *Scale* button on KEYS shows it; click it › *Off* and play
   the same keys, then choose *Maqam & Persian › Maqam Rast* again and another *Root*. *Gamelan (slendro)* has five
   notes per octave, on the black keys. *Keep scale when choosing an instrument* plays any other sound in the scale
   you chose.

   ![The header while a session replays: the red ▶ Replay button left of the CPU meter](../images/lesson10-lamp.png)

   ![The replay bar, paused at 0:02 of 0:04: Start, skip, Play / Pause / Stop, previous / next change and file, Go to, Events, speed, Exit; the slider with a tick at the preset load](../images/lesson10-replay.png)

**Listen for:** "\*" means "changed since" — nothing is lost until you choose another preset.
**Try yourself:** start from *Default* and build your own flute with lessons 2–9; save it.

---

## Lesson 11 — Advanced: remote control over 9P

**Lesson sound:** any.

LMW-Synth is also a small file server (the **9P** protocol): every parameter, the cables, the notes
and the keys are files. Tools and other programs (such as the Kukel GUI, or an AI assistant later)
use it to control the synth.

1. *Menu › About LMW-Synth...* gives the address, e.g.
   `unix!/run/user/1000/lmw-synth/12345-1.sock`.
2. In a terminal, with the `lmw9p` tool that comes with LMW-Synth:
   ```sh
   lmw9p unix!/run/user/1000/lmw-synth/12345-1.sock ls params
   lmw9p unix!/run/user/1000/lmw-synth/12345-1.sock cat params/vcf1/cutoff
   lmw9p unix!/run/user/1000/lmw-synth/12345-1.sock write params/vcf1/cutoff 800
   ```
   The fader moves as you write.
3. Cables: `write cables "vcf1.cutoff=lfo2.out@0.3"`; `cat cables` lists them; `cat ports` shows every
   socket and its normal source.
4. Play: `write keys "on 60 100"` and `write keys "off 60"`.
5. `cat info` lists every parameter with its range and unit (JSON); `cat serial` changes whenever
   anything changes — a client polls it to know when to read again.
6. A whole window over 9P: from the source (git clone), `python3 tools/lmw-gui/lmw-gui.py` (Python 3.11
   or newer). It finds the synth, lists the modules on the left; move VCF 1 Cutoff there and watch the
   fader in LMW-Synth follow — and the other way round.

7. A pattern for STEPS as text: `write steps "t1 = C3/8 E3/16 G3/16 C4/4."`, then `write steps run`; the
   Steps tab shows the boxes, `cat steps` the step each track is on.

**Listen for:** the synth reacts at once; the GUI and 9P are two views of the same instrument.
**Try yourself:** a small shell loop that writes a new cutoff every 0.2 s — your own LFO.

---

## Lesson 12 — The assistant: describe a sound in words

**Lesson sound:** any. The *Assistant* tab is in the stand-alone program (not in the plug-in).

In the *Assistant* tab you ask questions about the synth or describe the sound you want, in your own
words; an AI model (Claude, by Anthropic) answers, changes the sound and plays a note so you hear it.
It needs a **Claude API key**: a paid account at Anthropic. A question costs well under a cent with the
default model (a few cents with the bigger ones); the tab shows what each answer and the whole session cost.

1. Get a key (once): open the Claude Console at https://platform.claude.com in your browser, sign
   up (or log in), add a little credit under *Billing* (for example $5), then under *API keys* choose
   *Create key*, give it a name such as *LMW-Synth* and copy the key (it starts with `sk-ant-`). The
   Console shows it only once: keep it somewhere safe, it works like a password.
2. In LMW-Synth: the *Assistant* tab › *Settings...* (also *Menu* › *Assistant settings...*). Press
   *Paste*, then *Test connection*: it should say *the key works*.
3. Choose where the key is kept: *the system keychain* (safest) or *the settings file* (simplest,
   plain text). *Model* starts at Claude Haiku 5.5, the cheapest; choose Sonnet or Opus for more
   careful sound design at a higher price. The *Spending limit* (default $2 per session) makes it ask before going on. Press *OK*.
4. Type a wish, e.g. *a soft flute with a slow vibrato*, and press Enter. Grey lines show each change
   (*set vcf1.cutoff 800*, *played C4 for 2 s*).
5. Not what you wanted? Say so (*less vibrato, a bit brighter*), or press *Undo last answer* to put the
   sound back. *Stop* ends an answer that runs too long.
6. Like it? Ask *save it as My flute*: the synth asks you first, then it appears under *Presets* ›
   *Your presets*, also in the plug-in.

**Good to know:** your questions, the answers and the current sound (parameters, cables, name and
notes) are sent to Anthropic to be answered; no audio, no other files.
**Try yourself:** ask *why does my sound click at the start of a note?* with a sound that clicks.

---

## Lesson sounds (for the implementation)

| Preset | Based on | Changes |
|---|---|---|
| Lesson 2 | Default | env1.sustain 1 |
| Lesson 3 | Default | vcf1.cutoff 1000, vcf1.res 0.2 |
| Lesson 4 | Default | vcf1.cutoff 600, vcf1.env 3 |
| Lesson 5 | Default | vco1.wave Sine, env1.sustain 1 |
| Lesson 6 | Lesson 3 | vcf1.cutoff 800 |
| Lesson 7 | Default | vco1.wave Pulse, vco2.wave Saw, vco2.tune 0.1, mix.vco2 0.7, formant.mix 1, formant.voice Tenor |
| Lesson 8 | Default | vco1.wave Sine, vco2.wave Sine, mix.vco2 0, env1.sustain 1, vco1.pm 0; cable vco1.pm = vco2.out |
| Lesson 9 | Flute | comb.mix 0, reverb.mix 0 (delay.mix is 0 already) |

Lessons 1, 10, 11 and 12 use existing presets (Default, Clarinet, any, any). Each lesson preset carries its
lesson's steps in the Notes text. Choosing a preset normally keeps your notes (S7.7); the lesson
presets are the one exception (user 2026-11-21): they replace the notes with the lesson's steps,
headed "Tutorial lesson n — from docs/tutorial/Tutorial.md".
