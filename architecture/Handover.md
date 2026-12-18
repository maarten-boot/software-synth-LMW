# Handover (snapshot 2026-12-18, after the Phase 95 / 96 crosscheck)

## State
- main: Phase 95 (replay bar picture, S7.19 AE–AH) and Phase 96 (header and colours, S6.46) committed; the
  crosscheck commit after them. The user pushes / tags.
- Releases 1.16.0, 1.15.0 (2 kept); no CI artifacts older than 14 days (checked 2026-12-17).
- Ubuntu 24 binary: build-u24/Standalone/LMW-Synth from 2026-12-18 10:06 (Phase 96, before the crosscheck's
  window-title fix). Rebuild with scripts/build-ubuntu24.sh for the title fix.
- The container build skips only the additive speed check (LMW_SKIP_SPEED=1, commit dec94fd); native ctest still checks it.

## Where the work stopped
- Phase 96 desktop-tested by the user ("commit"); crosscheck done: window title now "LMW-Synth <version>".
- Open: the user's desktop test of Phase 94 replay transport was never reported in detail (Phase 95 "looks ok").
- Open question from 2026-12-16 (not answered): Schematic moves "not recorded" — which view?

## Next steps (user picks)
- Ubuntu 24 binary with the title fix, if wanted.
- L3 / L4 (FM), L6 (audio input), L17 (bus links between Synth 1 and 2).

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (72 tests; at most 2 jobs).
- Host test: `cmake --build build-host -j2` (slow, >10 min: run in the background), own Xvfb `:141`, HOME in the
  scratchpad (CLAUDE.md "Commands"); prints "header: Menu Tab Effects Routing Patch …".
- Pictures: `LMW_PICTURES_DISPLAY=:141 scripts/pictures.sh [build] [outdir]` (an outdir in the scratchpad tries it
  without touching docs/images); ends with the session replay pictures (lesson10-*.png).
- 9P /view: read "header …" (left to right, "*" = pressed), "area … replay|lamp"; write "press effects|routing".

## Gotchas
- unitOf goes by the first 3 letters: "out" → Mix, "sin" → Vco now; a new module name starting with these gets
  those colours.
- Menu ids: 85 = Reset layout (61–63 are themes, 57+ dark themes, 71+ view sizes, 81–84 Layout, 91+ Session).
- The header has no title any more; About (Menu) has the version and 9P address.
- T-S5.44-additive is a timing test: fails while other programs load the cores (skipped in the container).

## Files to read first
- CLAUDE.md (project), architecture/Plan.md (open items, last crosscheck), architecture/Conversation-2026-12-18.md.
- architecture/spec/S6.md S6.46; src/app/EditorLayout.cpp resized(), EditorView.cpp quickTab / viewText, EditorMenus.cpp.
