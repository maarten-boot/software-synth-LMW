# Conversation 2026-12-30

- User: notes for next items: sort all presets (not only World), submenus like World for additive and FM 6; in Notes next to the natural range: origin, history, how it is played → plan with choices A … K (Phases 118, 119).
- User: "Start the plan" → all recommended; spec S7.22 and S7.21 B written, Plan rows 118 / 119, tests planned.
- User: the preset submenus close when the mouse moves a millimetre wrong; keep open until an item or a click outside → asked: own pane (F a) vs JUCE patch vs click-to-open; answered own pane, submenus by module used (24 / 22) → S7.22 F, G.
- Phase 118 coded (PresetOrder.h, instruments::menu, ChoicePane.h pane for Presets and LAYER, sorted module / tab preset menus); Phase 119 coded (InstrumentInfo.h: 56 base instruments, Notes block, /view instrument_origin / _history / _played, docs/Instruments.md generated and checked, Instruments.html); Changes, Terms, Tutorial, README.
- Host test passed; Ubuntu 24 binary built for the user.
