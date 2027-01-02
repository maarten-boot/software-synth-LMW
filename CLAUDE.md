# LMW-Synth — notes for Claude

C++20 / JUCE semi-modular synth (standalone + VST3). Repo docs: architecture/ — Spec.md and Tests.md
are indexes, the text in spec/<section>.md and tests/<section>.md (read only the file needed); Plan.md open items,
Plan-done.md history; Changes.md, Conversation-YYYY-MM-DD.md. docs/ (Terms.md, tutorial/Tutorial.md, ai/SoundDesign.md, images/).

## Work per phase
1. Propose a spec with lettered choices (a = recommended); the user confirms ("all recommended", or letters).
2. Commit the spec (item in spec/<section>.md + index line in Spec.md, Plan row, row in tests/<section>.md "planned", log line), then implement.
3. Test: native ctest, the host test, pictures when the layout changes (look at one crop only).
4. Build the Ubuntu 24 binary for the user; the user tests and says "commit"; the user pushes and tags.
5. Docs per phase: Spec "As built" (3–5 lines), Plan / Tests status (a finished phase moves to Plan-done.md), Changes (user words), Terms, Tutorial
   step, AI guide when parameters change, one log line per user message.
6. Commit only when the user asks. End messages with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
7. Release: crosscheck Spec / Plan against the code (and `gh run list` green) always just BEFORE preparing the release
   (user 2026-12-19); after it: releases > 2 → propose deleting the oldest (never tags).

## Commands (repo root)
- Makefile (S2.6): `make` / `make test` / `make host` / `make pictures` / `make u24` / `make deb` / `make format` / `make clean` / `make distclean`; JOBS ?= 2 (`make help`). The lines below are what it runs.
- Build + test: `cmake --build build -j8 && (cd build && ctest -j8)`
- Host test: `cmake --build build-host -j8`, then with a scratch HOME and an own Xvfb display:
  `HOME=<scratch>/home XDG_RUNTIME_DIR=/run/user/1000 DISPLAY=:141 build-host/LMWHostTest_artefacts/Release/LMWHostTest build-host/LMWSynth_artefacts/Release/VST3/LMW-Synth.vst3`
  (prints "loudness …" per instrument preset: each must be within ±2 dB; set out.gain in InstrumentPresets.h)
- Pictures: `LMW_PICTURES_DISPLAY=:141 scripts/pictures.sh` (starts its own Xvfb: stop yours first)
- Ubuntu 24 binary (container, slow): `scripts/build-ubuntu24.sh` in the background → build-u24/Standalone/LMW-Synth
- .deb (S9.9): `scripts/build-deb.sh --no-build --test` after that → build-u24/LMW-Synth-<version>-amd64.deb, installed in Ubuntu 24.04 / Debian 13 / Ubuntu 26.04 containers
- Drive a running standalone: `build/lmw9p "unix!/run/user/1000/lmw-synth/<pid>-1.sock" cat|write <file> …`
  (/view, /preset, /params/…, /cables, /seq, /player, /drums, /layer, /snapshot)
- CI: `gh run list`, `gh run watch <id> --exit-status` in the background (the token is read-only: the user re-runs).

## Where things are
- src/dsp: Engine.h (voices, ModParams, routing), Patch.h (ports In / Out, names, normals, types, matrix order),
  Oscillator.h (waves, Sines), Resonator.h, Sequencer.h, Drums.h, MidiFile.h, Layer.h — pure C++, unit-tested.
- src/app processor (one class, several files): PluginProcessor.cpp (constructor, bindRaw, LAYER, effect order,
  useParams), ProcessorParameters.cpp (createLayout), ProcessorAudio.cpp (prepare, effects, pullParameters, SEQ /
  PLAYER / DRUMS, MIDI, processBlock), ProcessorState.cpp (state, value texts, patch text, sound state, undo),
  ProcessorRecord.cpp (PLAYER records), ProcessorSession.cpp (session recorder, audio side);
  shared helpers ProcessorShared.h.
- src/app editor (one class): PluginEditor.cpp (look and feel, constructor = panels: groups, ports; timer, keys),
  EditorLayout.cpp (faders, view size, panel pop-up, panel / effect moves, paint, resized), EditorCables.cpp
  (sockets, cables, socket menu), EditorMenus.cpp (config, menus, themes, contrast, About), EditorView.cpp (tabs,
  Schematic layout, scrolling, /preset /view /snapshot, use), EditorPresets.cpp (module / instrument presets, patch
  files, LAYER menu); shared EditorShared.h.
- src/app other: SessionRecorder.cpp (S7.19: session files, gzip, cleanup, replay; editor side EditorSession.cpp),
  NinePService.cpp (9P files), ModulePresets.h / InstrumentPresets.h / DrumPresets.h, SchematicView, DrumsView.h.
- src/ui: Schematic.h (blocks, canvas), Config.h, ViewSize.h, RackLayout.h, Session.h (session file format).
- tests/: test_*.cpp per feature, tests/host/HostTest.cpp (VST3 in JUCE's host, 9P, audio).

## A new parameter / port / panel — what moves
- Parameter: add last in createLayout (ProcessorParameters.cpp) (saved states keep theirs); count in tests/host/HostTest.cpp ("objects ==").
- Port: Patch.h enums + names + normals (+ types, audioInput); counts in test_formant, test_pins, test_fxmatrix,
  test_lforate, test_scope; a Schematic block (Schematic.h, test_schematic counts, panelOfBlock).
- Module reference (S7.18), after any of these or a tooltip / socket change: run the standalone, then
  `scripts/modules-doc.py fetch build/lmw9p "unix!<socket>"` and `write` (docs/modules.json, the tables); a new panel
  also needs a block + text in docs/Modules.md, a new port its use text in src/dsp/PortUse.h; pictures:
  `LMW_PICTURES_ONLY=modules scripts/pictures.sh`. Else ctest T-S7.18-modules fails.
- Title-bar button (PanelHeader): also in PanelPopup (S6.45: the Schematic pop-up) and its buttonsText (/view edit_buttons).
- Panel: groups.push_back (PluginEditor.cpp constructor) + the default order list (by title) + ports; faders / choices array sizes in
  PluginEditor.h; module presets (Kind, keys, test_presets count); instrument presets (families, test_instruments).

## Rules (see also the global ~/.claude/CLAUDE.md)
- Temporary files only in the session scratchpad; rm with "${S:?}/…"; kill only own processes by PID.
- C++ layout: .clang-format (Allman, 120 columns, { } always): `clang-format -i <changed files>` before a commit. An if / for body split
  by #if / #else needs its { } written by hand.
- GUI: white / black, contrast ≥ 4.5:1 by default (the user may choose a lower Custom ratio, S6.42). CI actions pinned by SHA.
- Keep the default sound bit-identical when a new module is unused (not run while unused).
