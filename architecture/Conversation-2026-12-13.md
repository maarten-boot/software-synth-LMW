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
