# Handover (snapshot 2027-01-01, after the crosscheck of Phases 120, 121; no release)

## State
- Phase 120 (S5.50, Plan L72: FM 6 operators as six columns, Pitch / Level / ENV boxes in the unit colours, ENV
  Presets ▾ per operator, /view fm6_env) committed 6a8b19f; Phase 121 (S5.50: compact FM 6 tab following View size,
  fits 1280 × 720 in Compact, /view fm6_page) committed 11bde80. CI run 53063911912 all green. Log commit 0e1959d
  (architecture/ only: CI skips it, paths-ignore).
- Unreleased (Changes.md "Unreleased" has 118–121); version still 1.21.0.
- Crosscheck 2027-01-01: matches (Plan.md line); As built 120 fixed: 15 built-in ENV presets (not 16).
- Ubuntu 24 binary in build-u24/ = 11bde80 (Phase 121). User has it to test.
- User: "no release yet".

## Next steps
- Wait for the user's test of the FM 6 columns, ENV Presets and Compact view.
- Open: the user reads docs/Instruments.md (texts from general knowledge); a picture of the preset pane for the docs.
- To discuss: L71 (FM 6 sockets per operator), L67 (STEPS record durations); on request L6, L17; later 22e.
- Release 1.22.0 when the user asks: crosscheck again + `gh run list` green just before; version in CMakeLists.txt,
  Changes "Unreleased" → 1.22.0; after it releases > 2 → propose deleting the oldest (never tags).

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (82 tests).
- Host test: `cmake --build build-host -j2`, own Xvfb :141, HOME in the scratchpad (CLAUDE.md); prints
  "fm6 page: normal 1760 x 664, compact 1236 x 528".
- Pictures: `LMW_PICTURES_DISPLAY=:141 scripts/pictures.sh` — it rewrites ~36 unrelated pictures (pixel noise): keep
  only the ones meant, `git checkout` the rest.
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background → build-u24/Standalone/LMW-Synth.

## Gotchas
- Fm6View page size: pageWidth() / pageHeight() are the minimum; the real page grows with the window (/view reports
  the minimum, so host checks are exact).
- docs/Modules.md prose must not contain the literal "modules:" (T-S9.8-html reads it as a leftover marker).
- Compact ENV fader values: font 2 px smaller, min horizontal scale 0.6, label border 0 — else "400 ..." cut.
- A full build at -j2 takes more than 10 minutes: run it in the background.
- The preset pane is a juce::CallOutBox: on Xvfb (no compositor) its shadow area is black.

## Files to read first
- architecture/Plan.md (open rows), architecture/spec/S5.md (S5.50 Phases 120, 121), src/app/Fm6View.h
  (layout(), paintUnitBox, setViewMode), src/ui/Theme.h (unit colours).
