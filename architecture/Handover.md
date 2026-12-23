# Handover (snapshot 2026-12-23, release 1.19.0 out)

## State
- main: Phase 104 (STEPS live record, Effects SYNTH links; 3965b86), 106 (Matrix tab collapsed groups and scrolling;
  0ebc558), 107 (9P /gesture: a Python GUI slider drag is one undo step; 15c9fcc) pushed; CI runs 50820749543,
  50874084145, 50883493718 green. Crosscheck 2026-12-21 evening: matches (deviations in As built, Plan.md line).
- Release 1.19.0 published 2026-12-21 (run 50890276577, 7 assets); releases 1.19.0, 1.18.0 (1.17.0 deleted, tag kept).
- Phase 108 (S5.49 108-A … H; 05d73ed) pushed 2026-12-23; CI run 51290706994 green (attempt 2; attempt 1 failed on one installer check, a shortcut left behind).
- Phase 109 (FM 6 engine, parameters, sockets, panel; S5.50) with the uninstaller retry and the Steps tab background: committed 2026-12-23 (ee71172), not pushed; not yet tried by the user.
- L69 C++ formatting committed (da074d6), not pushed: layout only, app machine code identical on Linux (compared without LTO; the build's own objects are LTO, objdump shows nothing there).
- Phase 110 (FM 6 tab; src/app/Fm6View.h, src/ui/Fm6Drawing.h) committed 2026-12-23 (af0d32e), not pushed.
- Phase 111 (src/app/Fm6Presets.h: ten FM 6 sounds + Init, ten instruments "… (FM 6)", /preset "fm6 …") built and tested 2026-12-23 (78/78, host test passed), committed 2026-12-23, not pushed.
- User-tested: 104 (u24, "yep works" for the SYNTH double-click). 106 committed after the u24 binary was handed over;
  107 committed before the u24 binary (20:52) was ready — not yet tried by the user.
- Ubuntu 24 binary of 107: build-u24/Standalone/LMW-Synth (20:52, 77/77 tests in the container).
- Phase 105 does not exist: L66 became Phase 107 (the matrix phase, 106, went first).
- Pushed up to 4f88a2b (Phase 112); CI run 51402361542 all green: the Windows stack fix (/STACK:8388608 for the tests) and the uninstaller retry work.
- Phase 112 (S5.51 eight sounds, S7.21 range line, World A–Z) pushed; Ubuntu 24 binary of 112 in build-u24 (78/78 in the container); not yet heard by the user.
- Phase 114 (S5.53 MVCA 4, ENV 3, ENV 4; e6e0614) pushed; CI run 51416102402 all green. No Ubuntu 24 binary of it: the container kept a stale host test (see Gotchas); the one of 113 contains it.
- Phase 113 (S5.52 FM 6 Custom algorithm; tests/test_fm6route.cpp) done 2026-12-23, not pushed; dragging in the drawing not yet tried by the user.
- No phase is confirmed after 113.
- Seen while taking the pictures: with PLAYER unfolded the last Synth row (ENV 3, ENV 4, MVCA 4 there since 114) is about 2450 px wide and scrolls sideways; folded it ends at 1647. Option to ask the user: a 6th row for ENV 3, ENV 4, MVCA 4.

## Next steps
- Watch CI after the push (Windows: first run with the uninstaller retry and the formatted #if code); Open: L67, L68.
- To discuss later: L67 (STEPS record durations). On request: L6, L17; later: 22e.

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (80 tests; new: T-S5.53-units, T-S5.52-route).
- Host test: `cmake --build build-host -j2`, own Xvfb `:141`, HOME in the scratchpad (CLAUDE.md); "T-S9.2-host: all passed".
  A header change rebuilds a lot: give builds more than 10 minutes (run them in the background).
- Pictures: `LMW_PICTURES_DISPLAY=:141 scripts/pictures.sh` (most pictures change by noise: restore all but the ones
  the change touches with git checkout).
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background → build-u24/Standalone/LMW-Synth.

## Gotchas
- Ubuntu 24 build from a snapshot: a file edited while an earlier container build ran looks older than its object and is not rebuilt (host test of 114 expected 551 parameters): `touch` the changed sources in the snapshot first.
- Matrix: lanes are display positions (ports or bands); hover / pinned are lane indices; rebuild() runs on every
  refresh and opens a collapsed group that got a cable. The effects matrix never collapses (groupsCollapse false).
- 9P gesture: setNormalised starts a JUCE change gesture, which parameterGestureChanged turns into an undo step —
  inside a 9P gesture gesture.writing stops that (gestureSet).
- Live record: a key in the first block after Run is not stamped; scripts wait ~0.5 s after `steps run`.
- Moving a Plan row to Plan-done: insert into the table (above the "—" rows), never write the file anew; check
  `wc -l architecture/Plan-done.md` (235 lines now).
- Tests must build with MSVC (no setenv, no unistd.h). `git fetch` over ssh fails here: read the remote with `gh api`.

## Files to read first
- architecture/Plan.md, this file; spec/S6.md S6.47 / S6.48, spec/S5.md S5.49 (Phase 104), spec/S8-S12.md S10.16.
