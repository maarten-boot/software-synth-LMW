# Handover (snapshot 2026-12-18, after the Phase 97 / 98 crosscheck)

## State
- main: Phase 97 (perceptual loudness, S7.20) and Phase 98 (Op FM per VCO, S5.48) committed and pushed; the
  crosscheck commit (OPERATOR colour) after them when the user says "commit".
- Releases 1.16.0, 1.15.0 (2 kept). CI artifacts older than 14 days: 24, but only 2 releases → no cleanup due.
- Ubuntu 24 binary: build-u24/Standalone/LMW-Synth 19:39 (Phase 98, before the OPERATOR colour fix).

## Where the work stopped
- Crosscheck done; one fix (OPERATOR in the VCO colour), 18 pictures updated. Not yet committed.

## Next steps (user picks)
- Ubuntu 24 binary with the colour fix, if wanted; release 1.17.0 (Phases 95–98).
- Follow-ups: /view should say which VCO SINES / OPERATOR show; T-S5.44-additive speed check (+205 … +243 ms vs
  200 ms even when quiet): the limit or the cost.
- L4 (multi-operator FM engine), L6 / L17 on request.

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (73 tests; exclude T-S5.44-additive when busy).
- Host test: `cmake --build build-host -j2` (slow: background), own Xvfb `:141`, HOME in the scratchpad; prints
  "loudness <name> ±x dB … out.gain a -> b" per instrument: a new instrument preset needs its out.gain in the
  volume table of InstrumentPresets.h (median ±2 dB, 75 presets now).
- Pictures: `LMW_PICTURES_DISPLAY=:141 scripts/pictures.sh`; many PNGs differ in bytes only: restore the
  pixel-identical ones before committing.
- New panel / parameter / port: CLAUDE.md "what moves"; modules.json via a running standalone and
  `scripts/modules-doc.py fetch build/lmw9p "unix!<socket>"` then `write`; a missing picture fails T-S9.8-html and
  T-S7.18-modules in the container build.

## Gotchas
- unitOf goes by the first 3 letters: "out" → Mix, "sin" / "add" / "ope" → Vco.
- Op FM parameters are vcoN.ratio / fine / index / feedback (the spec said opfmN.*); OPERATOR rebinds its controls
  per VCO (showOperator), like SINES (showSinesBank).
- ENV decay max is 5 s: the host test 4h rejects instrument values out of range.

## Files to read first
- architecture/Plan.md (open items, crosscheck line), architecture/spec/S5.md S5.48, src/dsp/Oscillator.h opFm,
  src/app/PluginEditor.cpp (OPERATOR block, showOperator, operatorInUse).
