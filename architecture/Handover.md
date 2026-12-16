# Handover (snapshot 2026-12-16, after the Phase 92 crosscheck)

## State
- main at Phase 92 (33b7e7f) + its crosscheck commit; ahead of origin (the user pushes / tags).
- Releases 1.16.0, 1.15.0 (2 kept); no CI artifacts older than 14 days.
- Ubuntu 24 binary build-u24/Standalone/LMW-Synth has Phase 92 (built 2026-12-16 12:01, ctest 72/72 in the container),
  but not the crosscheck fix (compression / cleanup skip files changed in the last 5 minutes).

## Where the work stopped
- Phase 92 (S7.19 Session recorder) done, committed at the user's word "commit", crosschecked.
- User-tested on the desktop: Phases 86–91 OK. Phase 92: no desktop "OK" yet — ask.
- Not tested yet: replay speed ½× / 2× in the GUI; the next-file follow-on (needs a rotated session: set
  session_minutes = 10 in config.ini and record > 10 minutes); the red "● Session" lamp and the greyed PLAYER were
  not looked at in a picture (the "▶ Replay" lamp and the replay bar were).

## Next steps (user picks)
- Ask for the Phase 92 desktop test (Menu › Session › Record sessions, play, Replay…).
- Optional: a picture of the replay bar for the Tutorial (lesson 10 step 6 has none).
- Else L3 / L4 (FM), L6 (audio input), L17 (bus links between Synth 1 and 2).

## How to run / test
- Build + test: `cmake --build build -j8 && (cd build && ctest -j8)` (72 tests).
- Host test: `cmake --build build-host -j8`, then own Xvfb `:141`, HOME in the scratchpad (CLAUDE.md "Commands");
  section 4d-4 tests the session recorder (main() sets LMW_SESSION_ANYWHERE so the plugin has one).
- Drive the standalone: `build/lmw9p "unix!/run/user/1000/lmw-synth/<pid>-1.sock" cat|write session`
  (on, off, flush, replay <file>, pause, play, stop, seek m:ss, speed 0.5|1|2); files in
  $HOME/Documents/LMW-Synth Sessions.
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background (about 10 minutes).

## Gotchas
- T-S5.44-additive is a timing test: it fails while other programs load the cores (2026-12-16: another project's
  build). Check `uptime`; rerun when quiet.
- Session files: compression waits for 2 idle minutes, a quiet machine (Linux load < half the cores) and a file
  unchanged for 5 minutes.
- Session code: format src/ui/Session.h; recorder src/app/SessionRecorder.cpp; audio side ProcessorSession.cpp (keys
  as MIDI bytes, SEQ steps, DRUMS hits; replayed MIDI is SeqEvent part 3); editor EditorSession.cpp.

## Files to read first
- CLAUDE.md (project), architecture/Plan.md (open items, last crosscheck), architecture/Conversation-2026-12-16.md.
- architecture/spec/S7.md S7.19 for the recorder.
