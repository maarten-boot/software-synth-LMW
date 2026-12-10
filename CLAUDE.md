# LMW-Synth — notes for Claude

C++20 / JUCE semi-modular synth (standalone + VST3). Repo docs: architecture/ (Spec.md, Plan.md, Tests.md,
Changes.md, Conversation-YYYY-MM-DD.md), docs/ (Terms.md, tutorial/Tutorial.md, ai/SoundDesign.md, images/).

## Work per phase
1. Propose a spec with lettered choices (a = recommended); the user confirms ("all recommended", or letters).
2. Commit the spec (Spec.md item, Plan row, Tests row "planned", log line), then implement.
3. Test: native ctest, the host test, pictures when the layout changes (look at one crop only).
4. Build the Ubuntu 24 binary for the user; the user tests and says "commit"; the user pushes and tags.
5. Docs per phase: Spec "As built" (3–5 lines), Plan / Tests status, Changes (user words), Terms, Tutorial
   step, AI guide when parameters change, one log line per user message.
6. Commit only when the user asks. End messages with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
7. After a release: crosscheck Spec / Plan against the code; releases > 2 → propose deleting the oldest (never tags).

## Commands (repo root)
- Build + test: `cmake --build build -j8 && (cd build && ctest -j8)`
- Host test: `cmake --build build-host -j8`, then with a scratch HOME and an own Xvfb display:
  `HOME=<scratch>/home XDG_RUNTIME_DIR=/run/user/1000 DISPLAY=:141 build-host/LMWHostTest_artefacts/Release/LMWHostTest build-host/LMWSynth_artefacts/Release/VST3/LMW-Synth.vst3`
  (prints "loudness …" per instrument preset: each must be within ±2 dB; set out.gain in InstrumentPresets.h)
- Pictures: `LMW_PICTURES_DISPLAY=:141 scripts/pictures.sh` (starts its own Xvfb: stop yours first)
- Ubuntu 24 binary (container, slow): `scripts/build-ubuntu24.sh` in the background → build-u24/Standalone/LMW-Synth
- Drive a running standalone: `build/lmw9p "unix!/run/user/1000/lmw-synth/<pid>-1.sock" cat|write <file> …`
  (/view, /preset, /params/…, /cables, /seq, /player, /drums, /layer, /snapshot)
- CI: `gh run list`, `gh run watch <id> --exit-status` in the background (the token is read-only: the user re-runs).

## Where things are
- src/dsp: Engine.h (voices, ModParams, routing), Patch.h (ports In / Out, names, normals, types, matrix order),
  Oscillator.h (waves, Sines), Resonator.h, Sequencer.h, Drums.h, MidiFile.h, Layer.h — pure C++, unit-tested.
- src/app: PluginProcessor (parameters: createLayout + RawParams + bindRaw + pullParameters; state, patch files,
  undo keys, LAYER / SEQ / PLAYER / DRUMS audio), PluginEditor (panels: groups, ports, layout, timer, /view),
  NinePService.cpp (9P files), ModulePresets.h / InstrumentPresets.h / DrumPresets.h, SchematicView, DrumsView.h.
- src/ui: Schematic.h (blocks, canvas), Config.h, ViewSize.h, RackLayout.h.
- tests/: test_*.cpp per feature, tests/host/HostTest.cpp (VST3 in JUCE's host, 9P, audio).

## A new parameter / port / panel — what moves
- Parameter: add last in createLayout (saved states keep theirs); count in tests/host/HostTest.cpp ("objects ==").
- Port: Patch.h enums + names + normals (+ types, audioInput); counts in test_formant, test_pins, test_fxmatrix,
  test_lforate, test_scope; a Schematic block (Schematic.h, test_schematic counts, panelOfBlock).
- Panel: groups.push_back + the default order list (by title) + ports; faders / choices array sizes in
  PluginEditor.h; module presets (Kind, keys, test_presets count); instrument presets (families, test_instruments).

## Rules (see also the global ~/.claude/CLAUDE.md)
- Temporary files only in the session scratchpad; rm with "${S:?}/…"; kill only own processes by PID.
- GUI: white / black, contrast ≥ 4.5:1. CI actions pinned by SHA.
- Keep the default sound bit-identical when a new module is unused (not run while unused).
