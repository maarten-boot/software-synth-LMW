# Handover (snapshot 2026-12-31, after the crosscheck of Phases 118, 119; no release)

## State
- Phases 118 (S7.22: preset menus A–Z, Additive / FM 6 groups, Presets and LAYER as a pane that stays open) and 119
  (S7.21 B: origin, history, how played in the Notes tab; docs/Instruments.md) committed ca8b2ae, CI fix 93f32d2
  (T-S7.21-info ignores CR); CI run 52934923282 all green. Unreleased (Changes.md "Unreleased"); version still 1.21.0.
- Crosscheck 2026-12-31: matches (Plan.md line); Tests.md S7 index repaired (44).
- Ubuntu 24 binary in build-u24/ = Phase 118 + 119 (before the CR test fix; same app). User tested: "commit".
- User: "no release yet".

## Next steps
- L72 (user 2026-12-31): FM 6 tab operators drawn taller, the DADSR envelope as a sub-module inside each operator
  coloured as ENV (blue, Theme.h Unit::Env). Spec choices proposed in the conversation; wait for the user's letters.
  Code: src/app/Fm6View.h layout() (2 x 3 operator boxes, 12 settings as horizontal sliders, envelope curve at the right),
  paintPage / paintEnvelope; pageW / pageH 1200 x 664 (scrolls).
- Open: the user reads docs/Instruments.md (texts from general knowledge); a picture of the preset pane for the docs.
- To discuss: L67, L71; on request L6, L17; later 22e.

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (82 tests; new T-S7.21-info).
- docs/Instruments.md: `build/test_instruments --write docs/Instruments.md` after changing src/app/InstrumentInfo.h.
- Host test: `cmake --build build-host -j2`, own Xvfb :141, HOME in the scratchpad (CLAUDE.md).
- Pane by hand on Xvfb: Presets button at about (1582, 30) on 1920 x 1080; xdotool clicks; /view tab notes shows
  instrument_origin / _history / _played.
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background → build-u24/Standalone/LMW-Synth.

## Gotchas
- The preset pane is a juce::CallOutBox on the desktop: on Xvfb (no compositor) its shadow area is black.
- A full build at -j2 takes more than 10 minutes: run it in the background.
- Comparing two versions' sound: ADDITIVE Breath differs by its random noise only.

## Files to read first
- architecture/Plan.md (L72 row), architecture/spec/S7.md (S7.21 B, S7.22), src/app/Fm6View.h, src/ui/Theme.h (unit colours).
