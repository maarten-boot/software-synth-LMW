# Spec — software-synth-LMW

Index (S2.5): the items live in spec/, one file per section; read only the file you need. Items marked (?) await user confirmation.

## S1 Purpose → spec/S1-S4.md
- S1.1 A polyphonic software synthesizer, inspired by AlsaModularSynth
- S1.2 Semi-modular

## S2 Platforms & language → spec/S1-S4.md
- S2.1 Runs on Linux, macOS and Windows from one codebase
- S2.2 C++20, CMake, JUCE 9
- S2.3 CI and other external build steps
- S2.4 Build dependencies
- S2.5 Small files
- S2.6 Top-level Makefile: one place for every build, make clean (A–F, Phase 127)

## S3 Audio & MIDI → spec/S1-S4.md
- S3.1 Audio output via JUCE audio device layer
- S3.2 Input
- S3.3 Sustain pedal
- S3.4 Pitch bend
- S3.5 Mod wheel

## S4 Polyphony → spec/S1-S4.md
- S4.1 Voice count configurable at runtime, range 1–32
- S4.2 When all voices are busy, a new note steals the oldest voice, …
- S4.3 A note-on for a note that is already sounding retriggers that voice
- S4.4 Stealing/retriggering keeps phase and envelope level continuous
- S4.5 Lowering the voice count releases the excess voices
- S4.6 The summed output passes a soft limiter

## S5 Modules (initial set) → spec/S5.md
- S5.1 VCO, VCF, VCA, ADSR, LFO, Mixer, Noise, MIDI-in, Audio-out
- S5.2 Default normalled patch
- S5.3 Ports
- S5.4 Cables
- S5.5 Signal levels
- S5.6 Shared
- S5.7 VCF: 24 dB/oct lowpass ladder (zero-delay-feedback, 4 one-pole …
- S5.8 KEYS module
- S5.9 VCF modes
- S5.10 VCO 1–3
- S5.11 VCF 2
- S5.12 LFO 2 and tremolo
- S5.13 VCF key tracking and resonance input
- S5.14 Pin matrix model
- S5.15 NOISE module
- S5.16 FORMANT module
- S5.17 VCF routing
- S5.18 Pulse wave
- S5.19 LFO rate inputs
- S5.20 Phase modulation
- S5.21 Inverted
- S5.28 VCO Shape
- S5.29 FORMANT Res input
- S5.30 LFO Polarity
- S5.31 OUT Volume above 0 dB and limiter lights
- S5.32 Mini VCAs
- S5.33 LAYER — a second sound under the main one
- S5.34 Sines VCO — wave Sines and the SINES panel
- S5.35 SEQ — a classic step sequencer
- S5.36 SEQ 2 and Chain
- S5.37 PLAYER — a music box
- S5.38 RESONATOR — struck modes for drums and percussion
- S5.39 DRUMS — a percussion sequencer with its own drum voices
- S5.40 MIX 2 fourth input
- S5.41 DRUMS run on their own
- S5.42 SINES per VCO
- S5.43 ENV Delay, Vary and Curves; paged ENV panel
- S5.44 ADDITIVE — 9 sines with an envelope and an LFO each
- S5.45 PLAYER records — takes, overdub, save as MIDI
- S5.46 Shape on Sines — phase distortion per sine
- S5.47 Modular mode — default paths become cables
- S5.48 Op FM per VCO — a carrier and modulator pair, OPERATOR panel (Ratio, Fine, Index, Feedback)
- S5.49 STEPS — multitrack step sequencer, duration / velocity / gate per step (A–L, Phases 101–104; Phase 103: 103-A … I; Phase 104 live record: 104-A … L; Phase 108 STEPS panel, track boxes: 108-A … H)
- S5.50 FM 6 — a six-operator FM module: algorithms, an envelope per operator, own tab (A–P, Phases 109–111; Phase 120 operators drawn taller with ENV / Pitch / Level boxes: A–F; Phase 121 compact tab: A–D; Phase 124 Curves module in the Algorithm column, feedback shown: A–E)
- S5.51 Eight classical and world instruments: celesta … cor anglais, FM 6 alone and combined (A–F, Phase 112)
- S5.52 FM 6 own algorithms: Custom, wired in the drawing; operator sockets as a choice (A–G, Phase 113)
- S5.53 MVCA 4, ENV 3 and ENV 4 (A–D, Phase 114)
- S5.54 VCA 2 in place of MVCA 4, normalled to ENV 3; 6th row (A–F, Phase 115)
- S5.55 Scales per patch: built-in scales, Scala files, Root, A4 (A–L, Phase 117)
- S5.56 FM 6 woodwinds: 13 woodwind instruments played by FM 6, with breath, 8 voices (A–G, Phase 122)
- S5.57 Classical guitar from FM 6 + RESONATOR, then a Karplus–Strong RESONATOR model "Pluck (KS)" (A–K, Phases 128, 129)

## S5a Parameters → spec/S5a.md
- S5a.1 Parameter IDs are dotted paths that map 1:1 to 9P files
- S5a.2 MIDI events are applied sample-accurately within an audio block
- S5a.3 Parameter changes act on sounding notes
- S5.22 Velocity input and amount on the VCA
- S5.23 36 dB/oct filter slope
- S5.24 LFO Delay — delayed vibrato
- S5.25 Stereo and pan per voice
- S5.26 MIX 2 — a mixer after the filters with pan per input

## S6 User interface → spec/S6.md
- S6.1 Simple GUI with vertical sliders
- S6.2 Default white background, black text
- S6.3 Contrast adjustable interactively and via config file
- S6.4 Compact view
- S6.5 Rack layout
- S6.6 Patch points and cables
- S6.7 Schematic view
- S6.8 Matrix view
- S6.9 Unit colours
- S6.10 Version
- S6.11 Menu
- S6.12 Hide / show keyboard
- S6.13 Themes
- S6.14 Undo / redo
- S6.15 Socket highlight
- S6.16 Window fills the screen
- S6.17 Fader scale
- S6.18 Cable faders in the socket menu
- S6.19 Socket types
- S6.20 Beginner aids on / off
- S6.21 Panning the view
- S6.22 Schematic at the Synth tab's text size
- S6.23 Schematic
- S6.24 Playing controls left of the keyboard
- S6.25 Effects matrix
- S6.26 Units without effect
- S6.27 Cable hint
- S6.28 Load meter
- S6.29 Dark themes
- S6.30 Panel gradient
- S6.31 Effects Schematic on the Effects tab
- S6.32 Oscilloscope SCOPE
- S6.33 Hide unused
- S6.34 View size per direction and panel gap
- S6.35 Panel from the Schematic
- S6.36 Sequencer links on the Schematic
- S6.37 Tabs as one choice box
- S6.38 Synth 2, Matrix 2, Schematic 2 (the LAYER sound)
- S6.39 Sound routing page (Synth 1 + Synth 2)
- S6.40 Choice lists drop straight down
- S6.41 A strip on Synth 1's pages too
- S6.42 Three interface fixes (RESONATOR colour, resizable text windows, contrast below AA)
- S6.43 Boxes around related controls
- S6.44 Own default layout (Menu › Layout, a new-row band, 10 rows)
- S6.45 Title-bar buttons in the Schematic pop-up (Modular, Page; pointer to the panel)
- S6.46 Header and colours (OUT as MIXER, SINES as VCO; Menu left, Effects / Sound routing buttons; title, Hide unused, Reset layout to the Menu)
- S6.47 Effects tab: the SYNTH panel opens the Synth tab; SYNTH block double-click opens the synth Schematic
- S6.48 Matrix tab: collapsed unused groups and scrolling (A–H, Phase 106)
- S6.49 Plugin window size: fits the screen, a dragged size is kept (A–C, Phase 116)
- S6.50 Tab buttons in the Editing strip: Synth, Schematic, Matrix, Notes on every tab (A–F, Phase 125)
- S6.51 Additive and FM 6 tabs follow the sound (Synth 2 too), a Back button (A–E, Phase 126)

## S7 Persistence → spec/S7.md
- S7.1 Save/load patches
- S7.2 Notes
- S7.3 The plugin/standalone state also keeps the notes and the patch name
- S7.4 Effects tab
- S7.6 COMB and patchable effects
- S7.7 Instrument presets
- S7.8 DELAY
- S7.9 Tutorial
- S7.5 Module presets
- S7.10 Terms
- S7.11 ENSEMBLE
- S7.12 Tutorial pictures per lesson
- S7.13 World instruments
- S7.14 Effects order
- S7.15 New reverb engine
- S7.16 Preset review
- S7.17 Terms window: select and copy, paragraphs and lists
- S7.18 Module reference
- S7.19 Session recorder (AI–AO: the Session button in the header, Phase 99; AP–AT: Replay this session, Phase 100)
- S7.20 Perceptual loudness of the instrument presets (K-weighted, three notes in range)
- S7.21 Natural range of an instrument, a line above the notes (Phase 112); B: origin, history, how played (Phase 119)
- S7.22 Preset menus sorted, Additive and FM 6 submenus (Phase 118)
- S7.23 Combined "(all)" instruments: the plain, ADDITIVE, FM 6 and RESONATOR variants played together (A–F, Phase 123)

## S8 Licence → spec/S8-S12.md
- S8.1 Project code is licensed AGPL-3.0-or-later
- S8.2 Every dependency must be AGPLv3-compatible

## S9 Deliverables → spec/S8-S12.md
- S9.0 Product name
- S9.1 Standalone application
- S9.2 VST3 plugin from the same codebase
- S9.3 CI runs on every push and pull request except those that only change …
- S9.4 The VST3 passes the two third-party validators, both built from …
- S9.5 Windows installer
- S9.6 Releases
- S9.7 Cleanup monitor
- S9.8 Documents as HTML
- S9.9 Linux .deb package (Ubuntu 24.04, Debian 13, Ubuntu 26.04)
- S9.10 Program icon (standalone, Windows installer, .deb)

## S10 GUI / engine split → spec/S8-S12.md
- S10.1 Engine and GUI communicate over 9P2000
- S10.2 The audio thread never performs socket I/O, locking or allocation
- S10.3 The 9P2000 server is implemented in this project
- S10.4 Transports
- S10.5 Each engine instance
- S10.6 Telemetry
- S10.7 Plugin and standalone keep a built-in JUCE GUI
- S10.8 External GUI is written in Kukel
- S10.9 Engine exposes /source
- S10.10 File tree
- S10.11 Semantics
- S10.12 Changes from 9P are applied on the message thread
- S10.13 Endpoints
- S10.14 Tool
- S10.15 Python GUI (A–H, Phase 20)
- S10.16 9P gesture: a Python GUI slider drag is one undo step (A–G, Phase 107)

## S11 AI assistant (MCP server, Phase 18) → spec/S8-S12.md
- S11.1 Purpose
- S11.2 Program
- S11.3 Protocol
- S11.4 Tools
- S11.5 Resources
- S11.6 Setup for the user
- S11.7 Safety

## S12 Assistant tab (Phase 22) → spec/S8-S12.md
- S12.1 Purpose
- S12.2 Inside the synth
- S12.3 Claude request
- S12.4 Tool loop
- S12.5 The tab
- S12.6 Settings
- S12.7 Cost
- S12.8 Privacy
- S12.9 Safety
- S12.10 Later
