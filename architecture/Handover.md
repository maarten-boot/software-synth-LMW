# Handover (snapshot 2026-12-17, after the Phase 94 crosscheck)

## State
- main: Phase 94 (2e466a6, replay transport S7.19 W–AD) + its crosscheck commit; ahead of origin (the user pushes / tags).
- Releases 1.16.0, 1.15.0 (2 kept); no CI artifacts older than 14 days.
- Ubuntu 24 binary: build-u24/Standalone/LMW-Synth is from 2026-12-17 05:32 (Phase 93, NOT Phase 94). A build waiting
  for a quiet machine (5-min load < 1.0) was started in the background; another project keeps the cores busy and the
  container's ctest then fails on T-S5.44-additive (timing) and copies nothing. Check the file time; if old, run
  `scripts/build-ubuntu24.sh` when `uptime` is quiet.

## Where the work stopped
- Phase 94 committed at the user's word "commit" (before the user could test the new binary), crosschecked.
- The user's desktop test of Phase 94 is still to come: Stop (back to 0:00, bar stays), Exit, Play / Pause greyed,
  ◀◀ / ▶▶ (Shift 1 min), ◀ Change / Change ▶, Go to 1:30 and @hh:mm, Events, Start, ◀ File / File ▶ (needs a session
  longer than session_minutes, e.g. 10), slider time pop-up and load ticks, keys Space / Left / Right / Home / Esc.
- Open question from 2026-12-16 (not answered): Schematic moves "not recorded" — which view (Schematic 2, Effects
  Schematic, an older file)? Phase 92 / 93 desktop test: user said "session looks ok".

## Next steps (user picks)
- Finish the Ubuntu 24 binary, then the desktop test of Phase 94.
- Optional: a replay bar picture for Tutorial lesson 10 step 6.
- Else L3 / L4 (FM), L6 (audio input), L17 (bus links between Synth 1 and 2).

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (72 tests; global rule: at most 2 jobs).
- Host test: `cmake --build build-host -j2`, own Xvfb `:141`, HOME in the scratchpad (CLAUDE.md "Commands");
  4d-4 = session recorder + transport (stop, next-change, Go to, two-file chain, exit), section 5 = rack layout.
- Drive the standalone: `build/lmw9p "unix!/run/user/1000/lmw-synth/<pid>-1.sock" write /session "<cmd>"` (the
  text is an argument, not a file); /session: on, off, flush, replay <file>, play, pause, stop, exit, start, back,
  forward, prev-change, next-change, prev-file, next-file, seek m:ss, at hh:mm, speed.

## Gotchas
- 9P /session "stop" no longer closes a replay (it goes to 0:00, paused); "exit" closes it.
- Sound keys "p:<id>" hold normalised values (0..1), not display values.
- A jump (seek) now applies the events at that very time; jumpChange / Events seek 1 ms after the event.
- T-S5.44-additive is a timing test: fails while other programs load the cores.
- xdotool drags do not move Schematic blocks on Xvfb; click then Shift+arrow. Keys reach the replay bar after a click on it.

## Files to read first
- CLAUDE.md (project), architecture/Plan.md (open items, last crosscheck), architecture/Conversation-2026-12-17.md.
- architecture/spec/S7.md S7.19 (A–R recorder, S–V layout, W–AD transport); src/app/EditorSession.cpp, SessionRecorder.cpp.
