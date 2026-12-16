# Handover (snapshot 2026-12-16, after the Phase 93 crosscheck)

## State
- main at Phase 93 (14a98e0) + its crosscheck commit; ahead of origin (the user pushes / tags).
- Releases 1.16.0, 1.15.0 (2 kept); no CI artifacts older than 14 days.
- Ubuntu 24 binary: build-u24/Standalone/LMW-Synth is from 13:19 (Phase 92 + its crosscheck fix, NOT Phase 93).
  A build waiting for a quiet machine was started in the background (another project's build loaded the cores;
  the container's ctest fails on T-S5.44-additive then and the script copies nothing). Check the file time; if still
  13:19, run `scripts/build-ubuntu24.sh` when `uptime` is quiet.

## Where the work stopped
- Phase 93 (S7.19 S–V: rack panel order recorded / replayed / undone, key "rack"; 9P /view move) committed at the
  user's word "commit", crosschecked.
- Finding: Schematic block moves were already recorded and replayed (key "schematic"); the user said they were not —
  not cleared up: ask what they did (Schematic 2? Effects Schematic? replay of an older file?).
- Phase 92 / 93 desktop test by the user not explicitly reported: ask (record, move panels in rack and Schematic,
  replay ½× / 2×, next-file follow-on with session_minutes = 10, red lamp, greyed PLAYER).

## Next steps (user picks)
- Finish the Ubuntu 24 binary (above), then the desktop test.
- Optional: a replay bar picture for Tutorial lesson 10 step 6.
- Else L3 / L4 (FM), L6 (audio input), L17 (bus links between Synth 1 and 2).

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (72 tests; global rule: at most 2 jobs).
- Host test: `cmake --build build-host -j2`, own Xvfb `:141`, HOME in the scratchpad (CLAUDE.md "Commands");
  section 4d-4 = session recorder, section 5 = T-S7.19-layout (/view move NOISE right, undo, replay).
- Drive the standalone: `build/lmw9p "unix!/run/user/1000/lmw-synth/<pid>-1.sock" …`; `/view` takes
  `move <panel> left|right|up|down`; `/session` on, off, flush, replay <file>, pause, play, stop, seek m:ss, speed.
- xdotool drags do not move Schematic blocks on Xvfb; use a click then Shift+arrow (moves the cursor's block).

## Gotchas
- T-S5.44-additive is a timing test: fails while other programs load the cores. Check `uptime`; rerun when quiet.
- A host's editor (createEditorAndMakeActive on a VST3) is a wrapper: the plugin's components cannot be found from
  the host test; drive the GUI over 9P /view.
- "rack" empty = the default layout = the own default (config.ini layout) where set.

## Files to read first
- CLAUDE.md (project), architecture/Plan.md (open items, last crosscheck), architecture/Conversation-2026-12-16.md.
- architecture/spec/S7.md S7.19 (A–R recorder, S–V layout moves).
