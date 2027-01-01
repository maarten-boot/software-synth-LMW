# Handover (snapshot 2027-01-01 evening, after the crosscheck of Phase 122; no release)

## State
- Phases 120, 121 (S5.50: FM 6 columns, ENV Presets per operator, Compact tab) committed 6a8b19f, 11bde80; CI green.
- Phase 122 (S5.56: 13 FM 6 woodwinds, all "(FM 6)", ADDITIVE Breath, 8 voices; also FM 6 tab presets; Notes info for
  Piccolo, Bass clarinet, Alto / Tenor sax) committed b423be0; CI run 53173745676: see Plan.md crosscheck line.
- Crosscheck 2027-01-01 evening: matches (Plan.md line); As built / Changes now say the 13 are in Presets › Additive too.
- Unreleased (Changes.md "Unreleased" has 118–122); version still 1.21.0.
- Ubuntu 24 binary in build-u24/ = b423be0 (Phase 122).
- User: "no release yet".

## Next steps
- The user listens to the woodwinds (designed by measuring, not by ear) and tries the FM 6 columns, ENV Presets, Compact.
- Open: the user reads docs/Instruments.md (texts from general knowledge); a picture of the preset pane for the docs.
- To discuss: L71 (FM 6 sockets per operator), L67 (STEPS record durations); on request L6, L17; later 22e.
- Release 1.22.0 when the user asks: crosscheck again + `gh run list` green just before; version in CMakeLists.txt,
  Changes "Unreleased" → 1.22.0; after it releases > 2 → propose deleting the oldest (never tags).

## How to run / test
- Build + test: `cmake --build build -j2 && (cd build && ctest -j2)` (82 tests; T-S9.2-host is the host test, slow).
- Host test: `cmake --build build-host -j2`, own Xvfb :141, HOME in the scratchpad (CLAUDE.md); prints
  "loudness <name> ... out.gain a -> b": a new instrument without out.gain shows the gain to set (volume table in
  InstrumentPresets.h).
- docs/Instruments.md: `build/test_instruments --write docs/Instruments.md` after changing InstrumentInfo.h or instruments.
- Ubuntu 24 binary: `scripts/build-ubuntu24.sh` in the background → build-u24/Standalone/LMW-Synth.

## Gotchas
- A new FM 6 preset: test_fm6 "held" set (sustained sounds) and "low <= hard" (soft notes must not be brighter: give upper
  carriers Velocity too); test_instruments "delayed" set (lfo1.delay 0.4, non-World only), counts per family / World.
- clang-format re-wraps the rangeOf table when it grows: harmless churn.
- test_fm6's speed check (+75 %) can fail under load: rerun alone.
- CI skips commits touching only architecture/ (paths-ignore).
- A full build at -j2 takes more than 10 minutes: run it in the background.

## Files to read first
- architecture/Plan.md (open rows), architecture/spec/S5.md (S5.50, S5.56), src/app/Fm6Presets.h, src/app/InstrumentPresets.h
  (fm6 / fm6Sound / fm6Wind, volume, rangeOf), src/app/InstrumentInfo.h.
