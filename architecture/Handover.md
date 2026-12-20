# Handover (snapshot 2026-12-20, crosscheck and release 1.18.0 prepared)

## State
- main: Phases 99, 100, 20, 101, 102, 103 pushed (last 4b2c10c), CI run 50623692453 green.
- Release 1.18.0 prepared, not committed: version 1.18.0 (CMakeLists.txt), Changes "## 1.18.0 (2026-12-20)" with the
  upgrade note, S6.10, Plan-done rows 99 / 100 / 20 / 19 / L64 "released in 1.18.0", Plan crosscheck line.
- Plan-done.md repaired: the Phase 99 commit (8824bfc) had overwritten it (219 lines → 2); restored from 146ef7f, the
  new rows inside the table, the lost L64 row added (done, Phase 99).
- Releases: 1.17.0, 1.16.0. CI artifacts older than 14 days: 24 (kept by cleanup.yml while releases ≤ 2).

## Next steps
- User: "commit" the release → push → tag v1.18.0 → watch the release run (7 assets).
- After the release: 3 releases → propose deleting 1.16.0 (tag kept) and the artifacts older than 14 days.
- Open items (Plan.md): L4 multi-operator FM (on request), L6 audio input, L17 Synth 2 bus links, 22e providers.
  Follow-ups: live step record while STEPS runs; Python GUI slider drag = one undo step per write.

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (76 tests).
- Host test: `cmake --build build-host -j2`, own Xvfb `:141`, HOME in the scratchpad (CLAUDE.md); "T-S9.2-host: all passed".
- Pictures: `LMW_PICTURES_DISPLAY=:141 scripts/pictures.sh`; restore pictures that changed only by noise (git checkout).
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background → build-u24/Standalone/LMW-Synth.

## Gotchas
- Moving a Plan row to Plan-done: insert into the table (above the "—" rows), never write the file anew; check
  `wc -l architecture/Plan-done.md` (about 225 lines).
- 9P /params reads plain numbers ("0.7"), not value texts.
- The host test creates the editor only late (~line 1654): /preset and /view checks go after it.
- Tests must build with MSVC (no setenv, no unistd.h). `git fetch` over ssh fails here: read the remote with `gh api`.

## Files to read first
- architecture/Plan.md, architecture/Changes.md (1.18.0), this file; spec/S5.md S5.49 for STEPS.
