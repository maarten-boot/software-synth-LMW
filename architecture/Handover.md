# Handover (snapshot 2026-12-21, Phase 104 pushed)

## State
- main: Phase 104 (3965b86) pushed, CI run 50820749543 green (Windows, macOS, Fedora 45, Ubuntu 24.04, deb installs).
  Not released: Changes "Unreleased" has the two Phase 104 lines. Releases: 1.18.0, 1.17.0.
- Phase 104 = STEPS live step record (S5.49 104-A … L) + Effects tab SYNTH links (S6.47 M, N); user-tested on the
  u24 binary ("yep works" for the effects Schematic SYNTH double-click). Crosscheck 2026-12-21: matches.

## Next steps
- Open (Plan.md): L66 Python GUI slider drag = one undo step (tools/lmw-gui writes /params per move; group a drag:
  a 9P begin / end of a gesture, or a time window per parameter). Parked: L4, L6, L17 (on request), 22e (later).
- Next release: crosscheck + `gh run list` green just BEFORE preparing it; after it, releases > 2 → propose deleting the oldest.

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (76 tests).
- Host test: `cmake --build build-host -j2`, own Xvfb `:141`, HOME in the scratchpad (CLAUDE.md); "T-S9.2-host: all passed".
- Pictures: `LMW_PICTURES_DISPLAY=:141 scripts/pictures.sh` (about all pictures change by noise: restore all but the
  ones the change touches with git checkout).
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background → build-u24/Standalone/LMW-Synth.

## Gotchas
- Live record: a key in the first block after Run (before STEPS played a block) is not stamped and not recorded;
  scripts wait ~0.5 s after `steps run` (pictures.sh does).
- The live take is one history step written at Stop / disarm ("Steps live record": the pattern before the take
  against now), not a ScopedStep held open.
- Moving a Plan row to Plan-done: insert into the table (above the "—" rows), never write the file anew; check
  `wc -l architecture/Plan-done.md` (225 lines now).
- 9P /params reads plain numbers; the host test creates the editor late (~line 1654): /preset and /view checks after it.
- Tests must build with MSVC (no setenv, no unistd.h). `git fetch` over ssh fails here: read the remote with `gh api`.

## Files to read first
- architecture/Plan.md, this file; spec/S5.md S5.49 (STEPS, Phase 104 at the end), spec/S6.md S6.47.
