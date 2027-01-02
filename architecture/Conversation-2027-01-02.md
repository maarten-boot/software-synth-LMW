# Conversation 2027-01-02

- re-run started, watch the CI run → 53173745676 attempt 3 (b423be0, Phase 122): all green — macOS, Fedora 45, Windows, Ubuntu 24.04 builds; .deb installs Ubuntu 26.04, Ubuntu 24.04, Debian 13
- commit → logs committed
- ok what is still on the todo list ? → listed Plan open rows, user checks, release
- one idea … clarinet (all) combining Clarinet + Clarinet (FM-6) + Clarinet (additive) … → checking, spec proposal
- all recommended → S7.23 A a … F a; spec
  - spec S7.23 committed; Plan 123; T-S7.23-combined planned
  - Phase 123 code: "(all)" builder in InstrumentPresets.h, Combined group, Notes "Parts on MIX 2"; unit tests pass; host test running
- continue → waiting for the build / host test
- on the 'FB 6' (FM 6) … place a small adsr module in the algorithm column, box in the algorithm to show where the feedback goes … show me a plan first → plan (sidebar): Curves into the Algorithm column, feedback drawn and explained
- Start the plan → all recommended (A a … E a); Phase 123 first; spec S5.50 Phase 124
- status ? → Phase 123 host build linking; Phase 124 code started (Fm6View.h)
  - Phase 123 host test: 20 "(all)" 2-8 dB loud before out.gain → measured gains set; Clarinet (all) 8 notes 25.5 % of one core (plain 3.1 %), limit 50 %
  - Phase 124 code: top bar On / Level / Presets; Algorithm column: drawing boxed and titled "Algorithm n: feedback f → t", FB loop in dark orange with arrow, Feedback fader under it, Curves module (blue) at the bottom; /view fm6_feedback
- status ? (×3) → host test: 132 of 132 within ±2 dB, Clarinet (all) 18.9 % of one core, fm6_feedback right; Marimba (all) out.gain capped at 4 (max); pictures fm6-tab / -compact: Curves module fills the column bottom, FB loop 7:1
- and wait after this task → pictures done; waiting
- build the ubuntu 24 binary so i can test → scripts/build-ubuntu24.sh (Phases 123 + 124, uncommitted)
- commit → As built S7.23 / S5.50 Phase 124, Plan 123 / 124 → Plan-done, tests passed, docs (Modules, Terms, Tutorial, AI guide, Changes); host test re-run
