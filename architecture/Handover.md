# Handover (snapshot 2026-12-19, after the release 1.17.0 crosscheck)

## State
- main: release 1.17.0 (a548ac3) and the CI fixes (26bc82f) pushed; tag v1.17.0 on 26bc82f; release published
  (7 assets), CI and release runs all green. The crosscheck commit after them when the user says "commit".
- Releases: 1.17.0, 1.16.0, 1.15.0 → deleting 1.15.0 proposed (`gh release delete v1.15.0 --yes`, the user runs
  it: the token here is read-only; never the tag). CI artifacts older than 14 days: none.
- Ubuntu 24 binary: build-u24/Standalone/LMW-Synth 1.17.0 (00:41, a548ac3; the CI fixes touch tests only).
- All user tests since 1.16.0 OK (Tests rows "user-tested OK 2026-12-19").

## Where the work stopped
- Crosscheck done: docs only (S5.44 As built: the speed check skipped in CI; Plan crosscheck line; done CI rows to
  Plan-done; row for the CI repair). Not yet committed.

## Next steps (user picks)
- L64: the session recorder controls in the header beside CPU — the user is thinking it over; ask before a spec.
- L4 multi-operator FM engine; Phase 19 SEQ / 20 Python GUI / 22e providers ("to discuss" / "later");
  L6 / L17 on request.

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (74 tests; T-S5.44-additive's speed check
  is relative now: ADDITIVE ≤ 75 % of the plain 32 voices; LMW_SKIP_SPEED=1 skips it).
- Host test: `cmake --build build-host -j2`, own Xvfb `:141`, HOME in the scratchpad (see CLAUDE.md); "0 FAIL" and
  "T-S9.2-host: all passed".
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background (container ctest 74/74).
- Crosscheck always just before a release (user 2026-12-19, CLAUDE.md step 7). CI: after every push check `gh run list` — it was red for four days (Phases 87–98) without anyone seeing it.

## Gotchas
- Tests must build with MSVC: no setenv (use _putenv_s), no <unistd.h> / getpid; std::filesystem::temp_directory_path.
- macOS paths: userApplicationDataDirectory is ~/Library; the app uses "Application Support/LMW-Synth/…"
  (LMWSynthProcessor::recoveryFolder) — tests must use the same.
- sineTable (Oscillator.h) is built at start-up: do not call tableSine from other static initialisers.
- `git fetch` over ssh fails here (no key); read the remote with `gh api`.

## Files to read first
- architecture/Plan.md (open items, crosscheck line), architecture/Changes.md (1.17.0), this file.
