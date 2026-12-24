# Handover (snapshot 2026-12-25, Phase 117 done)

## State
- Release 1.20.0 prepared and committed 2026-12-24 (version, Changes with the upgrade note, S6.10, Plan rows; 80/80 tests,
  host test): d31ed7a, pushed and tagged v1.20.0; main build 51535830907 green.
- Release 1.20.0 published 2026-12-24 10:49 UTC (run 51535879567, attempt 2: attempt 1 got no macOS runner; 7 assets).
- In it since 1.19.0: Phases 108–115 (STEPS panel, FM 6 with tab, presets and Custom algorithms, eight instruments and the
  range line, ENV 3 / ENV 4, VCA 2) and the C++ formatting (L69). All pushed (ad2b1fa); CI run 51524372699 all green.
- Crosscheck 2026-12-24: matches (Plan.md line). 1.19.0 patches sound the same (measured with the release build).
- Releases out: 1.20.0, 1.19.0 (1.18.0 deleted 2026-12-24, tag kept).
- Ubuntu 24 binary: build-u24/Standalone/LMW-Synth = Phase 115 (still named 1.19.0; same code as 1.20.0).
- Not yet tried by the user by hand: dragging in the FM 6 tab, VCA 2, the eight instruments by ear.

## Next steps
- Phase 116 (S6.49 plugin window size) pushed; CI 51681685560: macOS red (the test expected 1400 x 800 on a small screen), the
  test is fixed in the 117 commit. Phase 117 (S5.55 scales) done 2026-12-25: after the push watch CI (macOS!).
- User to try: the Scale menu, a Scala file, the six tuned instruments by ear; the plugin window in a DAW (116).
- To discuss: L67 (STEPS record durations), L71 (FM 6 operator sockets). On request: L6, L17; later: 22e.

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (81 tests; new: T-S5.55-scale).
- Host test: `cmake --build build-host -j2`, own Xvfb `:141`, HOME in the scratchpad (CLAUDE.md); "T-S9.2-host: all passed".
  A header change rebuilds a lot: give builds more than 10 minutes (run them in the background).
- Pictures: `LMW_PICTURES_DISPLAY=:141 scripts/pictures.sh` (most pictures change by noise: restore all but the ones
  the change touches with git checkout).
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background → build-u24/Standalone/LMW-Synth.

## Gotchas
- Comparing two versions' sound: "LMWHostTest <vst3> render …" with the same patch is bit-identical, except ADDITIVE Breath (random noise, also between two runs of one version).
- Ubuntu 24 build from a snapshot: a file edited while an earlier container build ran looks older than its object and is not rebuilt (host test of 114 expected 551 parameters): `touch` the changed sources in the snapshot first.
- Matrix: lanes are display positions (ports or bands); hover / pinned are lane indices; rebuild() runs on every
  refresh and opens a collapsed group that got a cable. The effects matrix never collapses (groupsCollapse false).
- 9P gesture: setNormalised starts a JUCE change gesture, which parameterGestureChanged turns into an undo step —
  inside a 9P gesture gesture.writing stops that (gestureSet).
- Live record: a key in the first block after Run is not stamped; scripts wait ~0.5 s after `steps run`.
- Moving a Plan row to Plan-done: insert into the table (above the "—" rows), never write the file anew; check
  `wc -l architecture/Plan-done.md` (239 lines now).
- tests/test_scale.cpp is the fader scale (S6.17), tests/test_tuning.cpp the key scales (S5.55).
- After a change of docs/Terms.md run ctest -R terms (unique names, each with Where and See also).
- Tests must build with MSVC (no setenv, no unistd.h). `git fetch` over ssh fails here: read the remote with `gh api`.

## Files to read first
- architecture/Plan.md, this file; spec/S5.md S5.49 … S5.55, spec/S7.md S7.21.
