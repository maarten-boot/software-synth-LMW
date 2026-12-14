# Conversation 2026-12-13

(Phase 78 continued from 2026-12-12.)
- Phase 78 built: unit T-S5.44-macros pass (the Vary check over 5 notes, the Chiff burst ends at −60 dB); host: 420 parameters, Pan flute (additive) +2.7 dB → OUT Volume 0.330, Ocarina +4.2 dB → 0.278, then 0.0 dB; ctest all pass. CPU: Phase 77 code +124–133 ms on the VM today (95 when measured), with all macros +137–158 ms against the 150 ms limit: borderline, to the user. Macro sliders' value boxes 48 px; pictures retaken; docs (Spec As built, S5a.1, S9.2 2501, Tests, Changes, Terms, AI guide, Tutorial step 8). u24 build next.
- User: "yes note L61; raise CPU limit to 200 ms" → L61 (additive instrument set, optional Custom ratio row) in Plan; T-S5.44-additive CPU limit 200 ms (20 % of a core), Spec S5.44 M and Tests updated.
- u24 build of 78: ctest 64/64; CPU check on a quiet machine +112–119 ms (limit 200); to the user. Scratch files removed.
- User: "after a switch in the additive screen to another preset the sound stops until you click the screen ... switching a preset should never need an additional action" → the Additive and Drums tab Presets menus left the focus nowhere (S3.2, as 2026-11-21): both now give the focus back through the editor's restoreFocus.
- User: "add all the presets of the additive also to the main preset menu organ like, bell like are missing. Is clarinet, hoboe and fagot possible better with additive ?" → instruments Organ (additive), Bells (additive) in Keyboards (volumes to measure); clarinet / oboe / bassoon answered (clarinet good with Odd, oboe fair, bassoon needs FORMANT / VCF: few harmonics low down, fixed formants).
- User: "the rest looks ok" → Phase 78 otherwise accepted.
- User: "yes add clarinet (additive) now; would it make sense to add 2 additional sines ... lower register woodwinds or organ pipes ... (bass recorder)" → module preset Clarinet (Odd set) and instrument Clarinet (additive) (Woodwinds); more sines answered with choices.
- User: "keep 9 sines, add Fill to additive.bright in Phase 79" → Spec S5.44 I and Plan 79 noted (harmonics 10–24 on a shared envelope).
- Clarinet (additive) 0.637, Organ (additive) 0.637, Bells (additive) 1.36 measured (Organ / Bells lacked voice.count: 8 added); host and instruments pass. Xvfb: Additive › Presets › Ocarina and Drums › Presets, then the key a plays at once (voices 1): focus fix confirmed. Docs updated. u24 build next.
- u24 build: ctest 64/64; to the user.
- User: "tested ok, commit; I will push" → Phase 78 committed (78 to Plan-done).
- User: "pushed; do the crosscheck first" → crosscheck after Phase 78 (S5.44 H, J, K): S5.44 J / K now list Clarinet (additive), Organ (additive), Bells (additive) and the Clarinet module preset; S7.7 instrument count 51 / 53 / 58; Chiff end (−60 dB) in the As built; checked macro formulas, S5a.1 ranges, 420 / 2501, Synth 2 via bindRaw; Plan "Last crosscheck". Not committed yet.

## Handoff (for a fresh session after /clear)
- State: main at 391c2d4 (Phase 78, pushed) + the crosscheck edits above (architecture/spec/S5.md, S7.md, Plan.md, this log).
- L56 = Phases 77–79 (S5.44 ADDITIVE): 77 and 78 done (Plan-done). 78: macros additive.spread, chiff, keytilt, velocity, vary, vibdepth, vibdelay, vibrate (420; src/dsp/Additive.h gains() / updateLfo / chiff burst), Additive tab macro lines, presets (src/app/AdditivePresets.h) Init, Recorder, Flute, Pan flute, Ocarina, Clarinet, Organ-like, Bell-like; instruments (additive) Recorder, Flute, Pan flute, Ocarina, Clarinet, Organ, Bells; Additive / Drums Presets menus restore focus (refocus → restoreFocus).
- Next: Phase 79 (S5.44 I): Breath (pitch-following band noise, own envelope), inputs additive.bright and additive.mix, Fill (harmonics 10–24 above sine 9 on one shared envelope at a falling level, amount moved by additive.bright; user chose it over more sines); then L61 (additive instrument set: brass, more woodwinds, Erhu, Koto, Kalimba; optional Custom ratio row).
- CPU: T-S5.44-additive limit 200 ms (user); about +115 ms quiet, much more while a container build runs (do not run them together).
- Since 1.15.0: Phases 76, 77, 78 in Changes "Unreleased".
- Open Plan items: L47, L48, L49, L59, L60, L61, 19, 20, 22e, L3, L4, L6, L17 rest.
- CI cleanup proposed, not answered: delete release 1.13.0 (tag kept) and 17 artifacts of 2026-11-28 (user runs, token read-only).
- Test setup: Xvfb :141 + xfwm4 (start / stop by pid); window content at screen y+74 under xfwm4 (Additive Presets at 803,118); /load "voices" shows a held computer key; u24 build scripts/build-ubuntu24.sh.
- User: "yes commit; I will push" → crosscheck committed; ready for /clear.

## Phase 79 (S5.44 I)
- User: "the handoff ... says Phase 79 is next" → Phase 79 started. Proposal answered (all recommended): Breath 7 parameters (additive.breath 0–1 [0], breathtone 1–8 × pitch [2], breathwidth Q 0.5–20 [3], breathattack / breathdecay / breathsustain / breathrelease [20 ms / 0.3 s / 30 % / 0.2 s], white noise through a band filter at the pitch × Tone); Fill 1 parameter (additive.fill 0–1 [0]; harmonic n × Fill × 9/n on sine 9's envelope and LFO; Harmonic / Organ 10–24, Odd 19–47 odd, Bell silent); inputs additive.bright (sine k × 2^(v × 2 × k/8), Fill × (1 + v)) and additive.mix (sine k × clamp(1 + v × (k/4 − 1), 0, 2)), read every 16 samples, unpatched bit-identical; 428 parameters, 59 inputs.
- Phase 79 built: src/dsp/Additive.h Breath (TPT band filter, own Adsr), Fill, CV gains; ports additive.bright / additive.mix (59 inputs, Matrix 54 × 30, ADDITIVE panel sockets Bright, Mix; Schematic block 5 inputs); 8 parameters (428; host 2509); Additive tab lines Breath / Tone / Width / Fill and Air env. Fill as 15 table sines cost +150 ms more (total +300 ms against 200): a phasor recurrence +55 ms; now shared one-cycle tables per Set family and highest harmonic (+10–40 ms; with all macros, Breath and Fill +152 ms). Fill level per harmonic: sine 9's ratio / n (9/n Harmonic, 17/n Odd, 8/n Organ). T-S5.44-breath pass; ctest 64/64; pictures retaken; Additive tab and the panel's sockets checked on Xvfb. Docs: Spec As built, S5a.1, S9.2, Tests, Changes, Terms, Tutorial step 8, AI guide. u24 build next.
- u24 build of 79: ctest 64/64; to the user. Scratch files removed.
- User: "tested ok, also add a save option to the presets of the additive (and any other module that has presets but no save option yet) ... are the new options already used in the presets? ... grouping related faders in a box" → Phase 79 committed (79 to Plan-done); Save, presets and boxes next.
- Answer: no preset used Breath / Fill / Bright / Mix yet. Choices (all recommended or chosen): Save on the Additive and the Drums tab (Your presets, Save as preset..., Show presets folder; ADDITIVE and DRUMS folders; Drums with kit, track settings, rate, swing, tempo and the pattern); boxes on the Additive tab (Curves, Macros, Vibrato, Breath with its envelope, Fill) and the Drums tab's top line (Transport, Timing); the additive presets use Breath instead of the MIX noise (Recorder, Flute, Pan flute, Ocarina) and Fill (Clarinet, Organ-like), volumes measured again → Phase 80.
- Phase 80 built: Save on the Additive and Drums tabs (src/app/TabPresets.h, TabPresetMenu.h; ADDITIVE 94 values, DRUMS 62 with tempo and pattern), boxes (src/app/BoxFrame.h; Additive: Curves, Macros, Vibrato, Fill, Breath; Drums: Transport, Timing), presets with Breath (Recorder 0.15, Flute 0.22, Pan flute 0.28, Ocarina 0.08; MIX noise dropped) and Fill (Clarinet 0.25, Organ-like 0.2); Clarinet (additive) −4.8 dB → OUT Volume 1.11, Organ (additive) −2.7 dB → 0.870, then 58 / 58 within ±2 dB. Xvfb + xdotool: save and load on both tabs. Pictures retaken. Docs: S7.5, S6.43, S5.44 J, Tests, Changes, Tutorial, AI guide. ctest and u24 next.
- Pictures retaken (Curves box full width); u24 build of 80: ctest 64/64; to the user. Scratch files removed.
- User: "tested ok, commit; I will push" → Phase 80 committed (80 to Plan-done).
- User: "pushed; do the crosscheck first" → crosscheck after Phase 80 (S5.44 I, J, L, S5a.1, S9.2, S7.5, S6.43): fixed S5.44 L built counts, the Phase 79 As built's Air env (boxes since 80), Tutorial step 8 "Air env", the Drums tab file count 60 (not 62), T-S6.43-boxes to tests/S6.md, Tests index T-S6.42-windows / T-S6.43-boxes; checked 428 / 2509, 59 inputs, Matrix 54 × 30, CV and Fill formulas, CPU, 94 values, volumes. Plan "Last crosscheck". Not committed yet.

## Handoff (for a fresh session after /clear)
- State: main at d9524db (Phase 80, pushed) + the crosscheck edits above (architecture/spec/S5.md, S7.md, tests/S5.md, S6.md, S7.md, Tests.md, Plan.md, Changes.md, docs/tutorial/Tutorial.md, this log).
- L56 (Phases 77–79, S5.44) done. 79: Breath (TPT band at pitch × Tone, own Adsr), Fill (shared one-cycle tables, src/dsp/Additive.h fillTables), additive.bright / additive.mix (In::AdditiveBright / AdditiveMix); 428 parameters, 59 inputs. 80: Save on the Additive / Drums tabs (src/app/TabPresets.h, TabPresetMenu.h), boxes (src/app/BoxFrame.h), presets with Breath / Fill.
- Next: L61 (additive instrument set: brass, more woodwinds, Erhu, Koto, Kalimba; optional Custom ratio row). Open ideas offered, not answered: boxes on the ENV Shape page, SEQ settings, RESONATOR.
- CPU: T-S5.44-additive limit 200 ms (all macros, Breath, Fill about +152 ms on a loaded VM); do not run with a container build.
- Since 1.15.0: Phases 76–80 in Changes "Unreleased".
- Open Plan items: L47, L48, L49, L59, L60, L61, 19, 20, 22e, L3, L4, L6, L17 rest.
- CI cleanup proposed, not answered: delete release 1.13.0 (tag kept) and 17 artifacts of 2026-11-28 (user runs, token read-only).
- Test setup: Xvfb :141 (no WM needed for 9P + xdotool; Additive Presets at 803,81, Drums Presets at 1433,103 with size 1920 1000); scratch HOME keeps preset files out of ~/Documents; u24 build scripts/build-ubuntu24.sh.
- User: "yes commit; I will push" → crosscheck committed; ready for /clear.

## Phase 81 (L61 part 1: brass and woodwinds)
- User: "yes start L61 with brass and woodwinds" → Phase 81: ADDITIVE module presets Trumpet, French horn, Trombone, Oboe, Shakuhachi, Bansuri, Duduk; instruments Trumpet (additive), French horn (additive), Trombone (Brass), Oboe (additive), Shakuhachi (additive), Bansuri (additive), Duduk (additive) (Woodwinds; the three world ones also in World as their plain ones); volumes measured by the host test. Plucked / Erhu next phase, Custom ratio row after.
- Phase 81 built: src/app/AdditivePresets.h 7 presets (brass: Spread 0.3–0.4, Velocity 0.7–0.8, Fill 0.1–0.6, attacks longer up the row; Oboe sine 2–4 above sine 1, Fill 0.4; Shakuhachi / Bansuri Breath 0.35 / 0.2, five sines; Duduk dark, attacks 0.12–0.2 s); src/app/InstrumentPresets.h 7 instruments (65; Brass 6, Woodwinds 19, World 16). Host loudness first run: Trumpet −5.2, Trombone −3.7, Oboe −3.1, Shakuhachi +5.2, Bansuri +7.1, French horn −0.3, Duduk 0.0 dB → OUT Volume 1.46, 1.23, 1.14, 0.440, 0.353, 0.828, 0.800; then 65 / 65 within ±2 dB. ctest 64/64. Docs: Spec S5.44 J / K, S7.7, Tests (T-S5.44-brasswinds), Plan (81, L61 in progress), Changes, Terms, AI guide. No picture change (no new controls). u24 build next.
- u24 build of 81: ctest 64/64; to the user. Scratch files removed.
- User: "tested ok, commit; I will push" → Phase 81 committed (81 to Plan-done).
- User: "pushed; do the crosscheck first" → crosscheck after Phase 81 (S5.44 J, K, S7.7, S7.13, S7.16): counts, volumes, preset values against the Spec wording, docs; nothing to fix; Presets › All (65) and Woodwinds (19) not checked on screen. Plan "Last crosscheck". Not committed yet.

## Handoff (for a fresh session after /clear)
- State: main at 8bbfc86 (Phase 81, pushed) + the crosscheck edits (architecture/Plan.md, this log).
- L61 in progress. Phase 81 done: ADDITIVE presets Trumpet, French horn, Trombone, Oboe, Shakuhachi, Bansuri, Duduk (src/app/AdditivePresets.h, 15 in all); instruments Trumpet (additive), French horn (additive), Trombone, Oboe (additive), Shakuhachi / Bansuri / Duduk (additive) (also World) in src/app/InstrumentPresets.h (65); volumes measured with the host test (loudness lines in ctest -R T-S9.2-host -V; OUT Volume = 0.8 × 10^(−dB/20) from the default).
- Next: Phase 82 (L61 part 2): plucked Koto, Kalimba (sustain 0, upper sines shorter) and bowed Erhu as (additive); then the Custom ratio row (own phase, Gamelan, Steel pan). Maybe check Presets › All (65) on Xvfb.
- Open ideas offered, not answered: boxes on the ENV Shape page, SEQ settings, RESONATOR.
- CPU: T-S5.44-additive limit 200 ms; do not run with a container build.
- Since 1.15.0: Phases 76–81 in Changes "Unreleased".
- Open Plan items: L47, L48, L49, L59, L60, L61, 19, 20, 22e, L3, L4, L6, L17 rest.
- CI cleanup proposed, not answered: delete release 1.13.0 (tag kept) and 17 artifacts of 2026-11-28 (user runs, token read-only).
- Test setup: Xvfb :141 (Additive Presets at 803,81, Drums Presets at 1433,103 with size 1920 1000); scratch HOME keeps preset files out of ~/Documents; u24 build scripts/build-ubuntu24.sh.
- User: "yes commit; I will push" → crosscheck committed; ready for /clear.

## Phase 82 (L61 part 2: Koto, Kalimba, Erhu)
- User: "yes start Phase 82 with Koto, Kalimba, Erhu" → ADDITIVE presets Koto (Harmonic, sustain 0, decays 2.2 s down to 0.25 s up the row, Chiff 0.3, Velocity 0.7, Fill 0.3), Kalimba (sine 1 with brief sines 3 and 6 as the tine's ping, until the Custom ratio row), Erhu (2nd / 3rd over sine 1, Spread 0.25, Breath 0.1 at Tone 3 for the bow, vibrato 0.22 at 6.5 Hz after 0.25 s, Fill 0.3); instruments Koto (additive), Kalimba (additive) (Plucked & mallets, 8 voices, by keys, ENV 1 release 1.5 / 0.8 s), Erhu (additive) (Strings, one voice, violin glide), all three also in World (68; World 19).
- Host loudness first run: Koto −6.7, Kalimba −0.4, Erhu −3.7 dB → OUT Volume 1.73, 0.838, 1.22; second run 68 / 68 within ±2 dB. ctest 64/64. Docs: Spec S5.44 J / K, S7.7, Tests (T-S5.44-plucked, open until ear), Plan L61 row, Changes, Terms, AI guide.
- A message about a Zim-style tree arrived here by mistake (user: "wrong session, ignore it").
- u24 build of 82, first try: T-S5.44-additive CPU over 200 ms (+237–248 ms in the container, base 288–344 ms against 260 normally; machine busy; no DSP change in 82); binaries not copied. User: "retry the u24 build later when quiet" → retried when quiet (load 0.3): ctest 64/64; to the user.
- User: "tested ok, commit; I will push" → Phase 82 committed (82 to Plan-done).
- User: "pushed; do the crosscheck first" → crosscheck after Phase 82 (S5.44 J, K, S7.7, S7.13, S7.16): counts (68; Strings 5, Plucked & mallets 13, World 19), volumes, preset values against the Spec wording, docs; nothing to fix; Presets › All (68) not checked on screen. Plan "Last crosscheck". Not committed yet.

## Handoff (for a fresh session after /clear)
- State: main at 8b51cca (Phase 82, pushed) + the crosscheck edits (architecture/Plan.md, this log).
- L61 in progress. Phases 81, 82 done: 18 ADDITIVE presets (src/app/AdditivePresets.h), 68 instruments (src/app/InstrumentPresets.h); volumes with the host test (loudness lines in ctest -R T-S9.2-host -V; OUT Volume = 0.8 × 10^(−dB/20) from the default).
- Next: the Custom ratio row (own phase): a 9-ratio row or own Set for inharmonic Gamelan, Steel pan; then Kalimba's tine partials on it. Needs a design proposal first (parameters added last, patch / 9P / Additive tab).
- Open ideas offered, not answered: boxes on the ENV Shape page, SEQ settings, RESONATOR.
- CPU: T-S5.44-additive limit 200 ms; fails when the machine is busy (other projects' containers): Phase 82's u24 build failed once (+237–248 ms), passed when quiet. Do not run with a container build; retry when quiet.
- Since 1.15.0: Phases 76–82 in Changes "Unreleased".
- Open Plan items: L47, L48, L49, L59, L60, L61, 19, 20, 22e, L3, L4, L6, L17 rest.
- CI cleanup proposed, not answered: delete release 1.13.0 (tag kept) and 17 artifacts of 2026-11-28 (user runs, token read-only).
- Test setup: Xvfb :141 (Additive Presets at 803,81, Drums Presets at 1433,103 with size 1920 1000); scratch HOME keeps preset files out of ~/Documents; u24 build scripts/build-ubuntu24.sh (it stops before copying if a test fails).
- User: "yes commit; I will push" → crosscheck committed; ready for /clear.

## Session after /clear (Custom ratio row)
- Read handoff. Next = L61 Custom ratio row; design proposal written (letters A–H, below), waiting for the user's choice.
- Proposal: A form (a: own ratio row + additive.custom switch, Set untouched; b: 5th Set "Custom"), B range (a: 0.25–16, log), C editor (a: 9th row button "Ratio", "From Set" button), D Fill with Custom (a: off, as Bell), E parameters (a: 10 added last, 428 → 438), F presets (a: Gamelan bar, Steel pan, Vibraphone, Kalimba retuned), G instruments (a: Gamelan (additive), Steel pan (additive) in Plucked & mallets + World, Vibraphone (additive), Kalimba (additive) retuned in place), H phases (a: 83 engine / parameters / tab / tests, 84 presets / instruments / volumes).
- User: "all recommended, start Phase 83". User: CI cleanup "after the next release".
- Phase 83 built: src/dsp/Additive.h (custom, ratio[9], fills(), set() invalidates the frequencies on a change), 10 parameters additive.custom / ratio1–9 (438; host 2519), Additive tab Custom (top line), Ratio row, From Set; test_additive T-S5.44-custom (custom 2.76 → 0.500; CPU +121 / +133 ms), host 438 + /params/additive/custom, ratio2 (9P "2"), 2.76 → 1214 Hz; ctest 64/64. Xvfb :141 by hand: labels follow Custom, Ratio bars log, From Set Bell 0.50…4.10, Undo one step, instrument preset resets Custom. Scratch files removed.
- Docs: Spec S5.44 O + As built (Phase 83), S5a.1 (438), S9.2 (438, 2519), tests/S5.md T-S5.44-custom, Tests index (69), Plan rows 83 (built) and 84 (planned). Terms, AI guide, Changes, picture: Phase 84 (H a).
- u24 build of 83: ctest 64/64; to the user. Shadow warning in AdditiveView ratioOf / copySetRatios (local 'set') fixed by a rename afterwards (same code, local build clean).
- User: "test ok" → Phase 83 done (Plan, Tests).
- User: "yes commit; I will push" → Phase 83 committed.
- User: "pushed, do the crosscheck" → crosscheck after Phase 83 (S5.44 O, L, S5a.1, S9.2 against the code and tests): counts, ranges, defaults, rules match; fixed in Spec: As built no Matrix / Schematic claim (sockets only), own presets and 9P view row 8 named; S5.44 L "10 in 83"; Plan crosscheck line.

## Handoff (for a fresh session after /clear)
- State: main at 5c9c150 (Phase 83, pushed) + the crosscheck edits (architecture/spec/S5.md, Plan.md, this log).
- L61 in progress. Phases 81–83 done: 18 ADDITIVE presets, 68 instruments; Phase 83 Custom ratios (additive.custom, ratio1–9; 438 parameters; Additive tab Custom, Ratio row, From Set).
- Next: Phase 84 (Plan row): module presets Gamelan bar (1, 2.76, 5.40, 8.93), Steel pan, Vibraphone (1, 4, 10), Kalimba retuned (1, 6.27) with Custom On; instruments Gamelan (additive), Steel pan (additive) (Plucked & mallets + World), Vibraphone (additive), Kalimba (additive) retuned (71); OUT Volume via host test (OUT Volume = 0.8 × 10^(−dB/20)); Terms, AI guide, Changes ("Unreleased": Phases 76–83), picture lesson2-additive (scripts/pictures.sh, LMW_PICTURES_DISPLAY=:141).
- Pre-existing -Wshadow at AdditiveView.h applyValues (lambda 'set'), not touched.
- CPU: T-S5.44-additive limit 200 ms (Phase 83: +121 / +133 ms); fails when the machine is busy; do not run with a container build.
- CI cleanup: user 2026-12-13 "we will do the cleanup after the next release" (delete release 1.13.0, tag kept; 17 artifacts of 2026-11-28).
- Open Plan items: L47, L48, L49, L59, L60, L61, 84, 19, 20, 22e, L3, L4, L6, L17 rest.
- Test setup: Xvfb :141 (start / stop by pid; Additive tab: Ratio button 810,357, From Set 900,357, Undo 1070,30 at size 1920 1000); scratch HOME; 9P build/lmw9p "unix!$XDG_RUNTIME_DIR/lmw-synth/<pid>-1.sock"; u24 build scripts/build-ubuntu24.sh.
- User: "yes commit; I will push" → crosscheck committed; ready for /clear.

## Session after /clear (Phase 84)
- Read handoff. Next = Phase 84 (L61 part 4, choices F / G a).
- Phase 84 built: src/app/AdditivePresets.h — Gamelan bar (Custom 1, 1.007, 2.76, 2.775, 5.4, 8.93, 13.34: pairs a few cents apart for the beating), Steel pan (1, 2, 3, 4.05, 5.2, 6.4), Vibraphone (1, 4, 10; LFO 5 Hz depth 0.5 / 0.3 on sines 1 / 2 = motor tremolo), Kalimba retuned (Custom 1, 2, 6.27; sine 3 the tine mode); 22 presets. src/app/InstrumentPresets.h — Gamelan (additive), Steel pan (additive) (Plucked & mallets + World), Vibraphone (additive) (Plucked & mallets only), played as Koto (8 voices, by keys); 71 instruments.
- Host loudness first run: Gamelan +0.2, Steel pan −1.1, Vibraphone +2.7, Kalimba +0.9 dB → OUT Volume 0.782, 0.908, 0.586, 0.756 (Kalimba from 0.838); second run 71 / 71 within ±2 dB. test_instruments: 71, Plucked & mallets 16, World 21, the Custom values. ctest 64/64.
- Docs: Spec S5.44 J / K, S7.7, tests/S5.md T-S5.44-mallets (open until ear), Tests index (70), Plan 84 built, L61 row; Changes (Custom ratios of Phase 83 and the new instruments), Terms Additive (Custom), AI guide (additive.custom / ratioN, the new presets). Picture lesson2-additive retaken (Custom, Ratio, From Set shown); the other pictures differed only in bytes, restored.
- u24 build of 84: ctest 64/64; to the user (ear test: Gamelan, Steel pan, Vibraphone, Kalimba (additive)).
- User: "test ok" → Phase 84 done (Plan, Tests).
- User: "yes commit, L61 done; I will push" → L61 moved to Plan-done; Phase 84 committed.
- User: "pushed, do the crosscheck" → crosscheck after Phase 84 (S5.44 J, K, O, S7.7 against the code, tests and docs): ratios, levels, LFO, Custom On, counts (71; Plucked & mallets 16; World 21), volumes match; fixed: S5.44 K "22 in all" → 21 (Init included); Plan crosscheck line.

## Handoff (for a fresh session after /clear)
- State: main at a14e82e (Phase 84, pushed) + the crosscheck edits (architecture/spec/S5.md, Plan.md, this log).
- L61 done (Phases 81–84, in Plan-done): 21 ADDITIVE presets, 71 instruments; Custom ratios (additive.custom, ratio1–9; 438 parameters).
- Next: user's choice among the open Plan items: L47, L48, L49, L59, L60, 19, 20, 22e, L3, L4, L6, L17 rest. Maybe check Presets › All (71) and the Additive tab Presets on Xvfb.
- Pre-existing -Wshadow at AdditiveView.h applyValues (lambda 'set'), not touched.
- CPU: T-S5.44-additive limit 200 ms; fails when the machine is busy; do not run with a container build.
- CI cleanup: user 2026-12-13 "we will do the cleanup after the next release" (delete release 1.13.0, tag kept; 17 artifacts of 2026-11-28).
- Test setup: Xvfb :141 (start / stop by pid); scripts/pictures.sh with LMW_PICTURES_DISPLAY=:141 retakes every picture (keep only those that changed in look); scratch HOME; u24 build scripts/build-ubuntu24.sh (in the background, ~ctest 64/64).
- User: "yes commit; I will push" → crosscheck committed; ready for /clear.

(After /clear.)
- Handoff read; main at 0ad1fdd, clean.
- User: "lets make a release now" → Release 1.16.0 prepared: CMakeLists 1.16.0; Changes 1.16.0 with the upgrade note (1.15.0 patches load unchanged, ADDITIVE Off; 1.15.0 opens 1.16.0 patches without the ADDITIVE settings, refuses a cable to or from an ADDITIVE socket); S6.10; Plan-done 76–84 "released in 1.16.0".
- Build, ctest 64/64; pictures retaken (LMW_PICTURES_DISPLAY=:141): 10 changed only by the title (LMW-Synth 1.16.0) kept; scope and player differ only in live signal / time, reverted with the 18 unchanged ones.
- User: "yes commit; I will push and tag" → Release 1.16.0 committed.
- User: "pushed and tagged v1.16.0" → release run 49167470611, build run 49167313971 started. User: "releases and artifacts cleaned up" → only release 1.15.0 left (1.14.0 and 1.13.0 deleted, tags kept), no artifacts older than 14 days; 1.16.0 published when its run ends.
