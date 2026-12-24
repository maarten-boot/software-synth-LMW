# Conversation 2026-12-24

- User: "pushed" → CI run 51524372699 (ad2b1fa, Phase 115) watched.
- User: "check the CI run" → all four builds green, then the three .deb installs too.
- User: "do the crosscheck, then prepare release 1.20.0" → Phases 108–115 against code, tests and docs: matches. With the 1.19.0 release build: its 76 instruments sound the same in both (ADDITIVE Breath: only the random noise differs); new patches in 1.19.0: open without FM 6, or refused with a cable to a new socket → upgrade note. Version 1.20.0, Changes, S6.10, Plan / Plan-done (L4 moved), Handover.
- 1.20.0 built: 80/80 tests, host test all passed, 93 of 93 instruments within ±2 dB.
- User: "commit" → release 1.20.0 committed.
- User: "pushed and tagged, watch the release run" → main build 51535830907 green; release run 51535879567: no macOS runner at GitHub, publish skipped.
- User: "restarted, watch the release run" → attempt 2; macOS building at 10:43 UTC, the other three green.
- User: "i need to reboot, we will take a break" → state in Handover.md; the release run not finished yet.
- Release run 51535879567 (attempt 2) green, 1.20.0 published 10:49 UTC with 7 assets; three releases → deleting 1.18.0 proposed (tag kept).
- User: "deleted 1.18.0 and the old artifacts, commit" → releases 1.20.0, 1.19.0; 7 CI artifacts of 2026-12-10 deleted; log and handover committed.
- User: "continue" → nothing open; offered L70, L67, L68, L71.
- User: "write the spec for scales per patch and the window size fix" → S5.55 and S6.49 proposed.
- User: "all recommended, start with the window size fix" → both confirmed, spec committed; Phase 116 started.
- User: "commit 116 when all pass, then start Phase 117" → 80/80 tests, host test, 93 of 93 loudness; 116 committed; 117 started.
