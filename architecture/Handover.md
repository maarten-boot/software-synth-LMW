# Handover (snapshot 2026-12-16, after the Phase 91 crosscheck)

## State
- main at Phase 91 (0a3ac17) + its crosscheck; ahead of origin by Phase 91's spec and build (c7e3f5c, 0a3ac17) and the
  crosscheck commit: the user pushes / tags.
- Releases 1.16.0, 1.15.0 (2 kept); no CI artifacts older than 14 days.
- Ubuntu 24 binary build-u24/Standalone/LMW-Synth has Phase 91 (built 2026-12-16 06:19, ctest 71/71 in the container).

## Where the work stopped
- Phase 91 (S6.45, title-bar buttons in the Schematic pop-up: Modular, Page; "Synth tab" moves the pointer) done,
  committed and crosschecked.
- User-tested on the desktop: Phases 86–89 OK. Phases 90 (Modular mode) and 91: committed at the user's word "commit";
  no explicit "OK" from the desktop test yet — ask.
- Pictures not regenerated for the OUT title "Modular" button (README / lesson pictures still show the old OUT title).

## Next steps (user picks)
- L63 Session recorder: write the spec. Decided: opt-in; 1 hour per file (configurable), then the next file; compress
  when the machine is idle, replay reads compressed files; PLAYER off while recording; undo / redo recorded; a full
  dump at each file start. Open: where stored, total kept (size / age), file / compression format.
- Else L3 / L4 (FM), L6 (audio input), L17 (bus links between Synth 1 and 2).
- Optional: `scripts/pictures.sh` for the OUT title button.

## How to run / test
- Build + test: `cmake --build build -j8 && (cd build && ctest -j8)` (71 tests).
- Host test: `cmake --build build-host -j8`, then own Xvfb `:141`, HOME in the scratchpad (CLAUDE.md "Commands").
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background (about 7 minutes when the machine is quiet).
- Drive the standalone: `build/lmw9p "unix!/run/user/1000/lmw-synth/<pid>-1.sock" cat|write …`; the pop-up:
  `write view "tab schematic` / `edit OUT"`, read `/view` → `edit_buttons modular=off`.

## Gotchas
- T-S5.44-additive is a timing test (ADDITIVE cost < 200 ms per second of 32 voices): it fails when other programs load
  the 4 cores (2026-12-15: mini-daw at 277 %), and then build-ubuntu24.sh stops before copying the binary. Check
  `uptime` first; rerun when quiet.
- A new title-bar button on a panel also goes into PanelPopup and buttonsText (CLAUDE.md).
- /view edit needs the exact panel title, "ENV 1 → VCA" with the UTF-8 arrow.

## Files to read first
- CLAUDE.md (project), architecture/Plan.md (open items, last crosscheck), architecture/Conversation-2026-12-16.md.
- For L63: architecture/Plan.md row L63; spec style in architecture/spec/S5.md (S5.45 PLAYER records is the closest).
