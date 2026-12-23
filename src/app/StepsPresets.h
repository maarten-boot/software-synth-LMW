// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.49 (Phase 103, 103-G a): the built-in STEPS presets — a pattern (as /steps and the patch file's [steps]
// write it), swing, gate scale and per track transpose. A preset sets these, the targets (Both) and mute (Off); it
// leaves the tempo, On and Mode. Tracks a preset does not name are empty. Starting points, by ear. Pure C++, no JUCE.
#pragma once
#include <array>
#include <string>
#include <vector>

namespace lmw::stepspresets
{

struct Preset
{
    std::string name;
    double swing;                  // 0 .. 0.75
    double gateScale;              // 0.1 .. 1
    std::array<int, 4> transpose;  // semitones per track
    std::string pattern;           // "t1 = ..." lines
};

inline const std::vector<Preset>& builtIn()
{
    static const std::vector<Preset> list{
        // a bass in eighths under a sixteenth arpeggio (two bars of each)
        {"Bass + arp",
         0.0,
         1.0,
         {0, 0, 0, 0},
         "t1 = C2/8%80 C2/8%40 G2/8 C2/8%40 Eb2/8 C2/8%40 Bb1/8 G1/8%70\n"
         "t2 = C4/16@80 Eb4/16@70 G4/16@75 C5/16@90 G4/16@70 Eb4/16@75 C4/16@80 G3/16@70\n"},
        // three steps against four: the tracks line up again every 12 eighths
        {"Polymeter 3:4",
         0.0,
         1.0,
         {0, 0, 0, 0},
         "t1 = C3/8%70@110 G3/8%70 Eb3/8%70\n"
         "t2 = C4/8@90 D4/8@70 Eb4/8@80 G4/8@70\n"},
        // a running sixteenth sequence and a slow line over it
        {"Berlin school",
         0.0,
         0.7,
         {0, 0, 0, 0},
         "t1 = C2/16@110 C3/16@70 G2/16@80 Bb2/16@70 C3/16@90 Eb3/16@70 G2/16@80 C3/16@70\n"
         "t2 = G4/2%95 F4/4%95 Eb4/4%95 D4/1%95\n"},
        // short chords on the off-beats over a bass
        {"Chord stabs",
         0.0,
         1.0,
         {0, 0, 0, 0},
         "t1 = -/8 C4+Eb4+G4/8%30@110 -/8 C4+Eb4+G4/8%30@90 -/8 Bb3+D4+F4/8%30@110 -/4\n"
         "t2 = C2/4%90 C2/4%90 Bb1/4%90 Bb1/8%50 G1/8%50\n"},
        // quarter notes through a two-bar progression, a light chord on 2 and 4
        {"Walking bass",
         0.0,
         1.0,
         {0, 0, 0, 0},
         "t1 = C2/4%85@100 E2/4%85@80 G2/4%85@90 A2/4%85@80 F2/4%85@100 A2/4%85@80 C3/4%85@90 B2/4%85@80\n"
         "t2 = -/4 E3+Bb3/4%30@70 -/4 E3+Bb3/4%30@70 -/4 Eb3+A3/4%30@70 -/4 Eb3+A3/4%30@70\n"},
        // a melody whose velocity shapes the phrase (two bars)
        {"Melody with velocity",
         0.0,
         1.0,
         {0, 0, 0, 0},
         "t1 = E4/8@112 G4/8@70 A4/4.@100 G4/8@64 E4/8@96 D4/8@60 C4/4@110 -/4 D4/4@80 E4/4%90@90\n"},
    };
    return list;
}

}  // namespace lmw::stepspresets
