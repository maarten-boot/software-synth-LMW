# Handover (snapshot 2027-01-02 night, before a host restart: "too many open files"; crosscheck of 123–128 done)

## State
- Committed today: 09135bf (123 "(all)" instruments S7.23 + 124 FM 6 Curves module / feedback shown S5.50), 4a8a6ec +
  5e1ee80 (125 S6.50 strip tab buttons, Synth 2 button), 5948bb7 (126 S6.51 Additive / FM 6 follow the sound, ◀ Back, Esc;
  127 S2.6 top-level Makefile), 1769ffe (spec S5.57), e8c21b1 (128 Classical guitar (FM 6)). e8c21b1 not pushed yet.
- Crosscheck 2027-01-02 (123–128): spec items match the code, Plan / test statuses right; no parameter, state or DSP
  change since 1.21.0 (patches load and sound the same). Version still 1.21.0.
- User asked: "crosscheck, after that release" → release 1.22.0 BLOCKED by CI run 53349772015 (commit 1769ffe, contains
  126/127): Ubuntu job, step "VST3 validators": pluginval strictness 10, no display (editor tests skipped), Segmentation
  fault in "Fuzz parameters", Random seed 0xe9284a. Run before (5e1ee80) green. macOS cancelled (no runner).
- Uncommitted: Plan L74 (historical synth layouts, parked), tests/host/HostTest.cpp new mode
  "LMWHostTest <plugin> fuzz <seed> <rounds>" (random value for every parameter, notes; NOT built yet: the build hit
  "Too many open files"), log lines.
- Ubuntu 24 binary in build-u24/ = Phase 128 (e8c21b1's code).

## Next steps
1. After the restart: `cmake --build build-host -j2` (in the background), then the fuzz mode on an own Xvfb with seed
   0xe9284a and others, under gdb for a backtrace (`gdb -batch -ex run -ex bt --args build-host/LMWHostTest_artefacts/
   Release/LMWHostTest build-host/LMWSynth_artefacts/Release/VST3/LMW-Synth.vst3 fuzz 0xe9284a 40`). pluginval's fuzz sets
   all parameters (normalised 0..1) while processing; suspects: layer.* (swap), res.model / fm6.algorithm Custom,
   scale.*, voice.count changes. Or build pluginval: LMW_VALIDATOR_DIR=… scripts/validate-vst3.sh, then `--seed 0xe9284a`.
2. Fix, test (ctest, make host), commit; the user pushes; CI green (user re-runs a cancelled macOS job).
3. Then release 1.22.0: `gh run list` green just before; CMakeLists.txt VERSION 1.22.0; Changes "Unreleased" →
   "## 1.22.0 (date)" with an upgrade note (1.21.0 patches load unchanged); Spec S6.10; Plan crosscheck line; the user
   tags; afterwards releases > 2 → propose deleting the oldest (1.20.0; never tags).
4. Phase 129 (S5.57 F–K, RESONATOR "Pluck (KS)") after the user has listened to the Classical guitar (FM 6).
- Open: the user listens to the woodwinds, the "(all)" and the guitar (made by measuring); reads docs/Instruments.md;
  a picture of the preset pane. Parked: L73 keyboard scaling, L74 historical layouts, L71, L67, 22e, L6, L17.

## How to run / test
- `make help` (Makefile, S2.6): `make` / `make test` (ctest, 82) / `make host` (own Xvfb :141, scratch HOME; SCRATCH=…)
  / `make pictures` / `make u24` / `make clean`; JOBS ?= 2. One -j2 build at a time (queue: wait for the PID).
- Host test prints "loudness <name> … out.gain a -> b"; set gains in the volume table (InstrumentPresets.h).
- Render a sound for measuring: LMWHostTest <plugin> render <patch> <out.raw> <held s> <total s> <note[:vel[:wheel]]>…
  (a patch from the instrument's values: scratchpad tool gtr/run.sh + dump.cpp, gone after a reboot; easy to redo).
- docs/Instruments.md: `build/test_instruments --write docs/Instruments.md`.

## Gotchas
- The strip (S6.50) is on every tab now: all whole-window pictures moved down; tab pictures crop without it.
- An FM 6 sound that strikes the RESONATOR (res.in=fm6.out): keep every operator short, else the string swells.
- FM 6 ratios must be one of opFmRatios (Oscillator.h); use fine for odd ratios.
- .gitignore ignores Makefile: "!/Makefile" keeps the top one.
- "(all)" combos copy fm6.* / additive.* / res.* per part; a part using VCF 1 or cables into the VCO path clashes.
- CI skips commits touching only architecture/ (paths-ignore); the gh token is read-only (the user re-runs).

## Files to read first
- architecture/Plan.md, architecture/spec/S5.md (S5.57), spec/S6.md (S6.50, S6.51), tests/host/HostTest.cpp
  (fuzzParameters, renderPatch), scripts/validate-vst3.sh, .github/workflows/build.yml.
