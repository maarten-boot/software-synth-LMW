# Conversation 2026-12-25

- User: "commit 117 when all pass" (2026-12-24, late).
- User: "pushed, watch the CI run" → run 51681685560 (Phase 116): Ubuntu, Fedora, Windows green, macOS red: the host test expected a 1400 x 800 window on the runner's small screen; test fixed, checked on a 1024 x 768 display.
- User: "check the CI run" → as above, then still running.
- User: "pushed, watch the CI run" → nothing new on GitHub yet; Phase 117 finished: 81/81 tests, host test, 99 of 99 loudness, committed.
- Ubuntu 24 standalone and VST3 built with 116 and 117.
- User: "pushed, watch the CI run" → run 51772971383 (43d3e3a): all four builds and three .deb installs green, macOS too.
- User: "do the crosscheck, then prepare release 1.21.0" → Phases 116, 117 against code, tests and docs: matches. With the 1.20.0 release build: its 93 instruments and Default sound the same in both (ADDITIVE Breath: only the random noise differs); new patches open in 1.20.0, without their scale → upgrade note. Version 1.21.0, Changes, S6.10, Plan / Plan-done, Handover.
- 1.21.0 built: 81/81 tests, host test all passed (also on a 1024 x 768 display), 99 of 99 instruments within ±2 dB.
- User: "commit" → release 1.21.0 committed.
- User: "pushed and tagged, watch the release run" → main build 51789019039 and release run 51789045081 green; 1.21.0 published 13:24 UTC with 7 assets; three releases → deleting 1.19.0 and 18 CI artifacts of 2026-12-10 proposed.
- User: "check the release run" → builds running, nothing failed; then as above.
- User: "deleted 1.19.0 and the old artifacts, commit" → checked: releases 1.21.0, 1.20.0, tag v1.19.0 kept, no artifact older than 14 days; log and handover committed.
