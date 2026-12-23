// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.39 (choice E a): the classic rhythms for DRUMS — each the kit (8 sounds), its tempo, rate, swing and the
// pattern ('.' off, 'x' on, 'X' accent, 'o' ghost; a track's text length is its length). Starting points, by ear.
// Pure C++, no JUCE.
#pragma once
#include <array>
#include <string>
#include <vector>

namespace lmw::drumpresets
{

struct Rhythm
{
    std::string name;
    std::array<const char*, 8> kit;  // sound names (as the parameter's choices)
    double tempo;                    // BPM
    const char* rate;                // "1/16", "1/8" ...
    double swing;                    // 0 .. 0.75
    std::string pattern;             // "t1 = ..." lines
};

inline const std::vector<Rhythm>& rhythms()
{
    static const std::array<const char*, 8> kit{"Kick",    "Snare",    "Closed hat", "Open hat",
                                                "Low tom", "High tom", "Clap",       "Cowbell"};
    static const std::vector<Rhythm> list{
        {"Rock", kit, 120, "1/16", 0.0, "t1 = x.......x.x.....\nt2 = ....X.......X...\nt3 = x.x.x.x.x.x.x.x.\n"},
        {"Disco", kit, 120, "1/16", 0.0,
         "t1 = x...x...x...x...\nt2 = ....X.......X...\nt3 = x.x.x.x.x.x.x.x.\nt4 = ..x...x...x...x.\nt7 = ....x.......x...\n"},
        {"Funk", kit, 100, "1/16", 0.1, "t1 = x..x..x...x..x..\nt2 = ....X..o.o..X..o\nt3 = xoxoxoxoxoxoxoxo\n"},
        {"Shuffle", kit, 100, "1/16", 0.5, "t1 = x.....x.x.......\nt2 = ....X.......X...\nt3 = x.x.x.x.x.x.x.x.\n"},
        {"Reggae",
         {"Kick", "Rimshot", "Closed hat", "Open hat", "Low tom", "High tom", "Clap", "Cowbell"},
         80,
         "1/16",
         0.15,
         "t1 = ........X.......\nt2 = ........X.......\nt3 = x.x.x.x.x.x.x.x.\nt4 = ..............x.\n"},
        {"Bossa nova",
         {"Kick", "Rimshot", "Closed hat", "Open hat", "Low tom", "High tom", "Claves", "Cowbell"},
         130,
         "1/8",
         0.0,
         "t1 = x..xx..xx..xx..x\nt3 = xxxxxxxxxxxxxxxx\nt7 = x..x..x...x..x..\n"},
        {"Samba",
         {"Kick", "Snare", "Closed hat", "Open hat", "Low tom", "High tom", "Clap", "Cowbell"},
         100,
         "1/16",
         0.0,
         "t1 = x...X...x...X...\nt2 = ..o...o...o..o..\nt3 = xxoxxxoxxxoxxxox\nt8 = x.x..x.x.x..x.x.\n"},
        {"Son clave 3-2",
         {"Kick", "Snare", "Closed hat", "Open hat", "Conga", "Bongo", "Claves", "Cowbell"},
         110,
         "1/8",
         0.0,
         "t1 = x.......x.......\nt5 = ..x...x...x...xx\nt6 = x.x.x.x.x.x.x.x.\nt7 = x..x..x...x.x...\n"},
        {"Rumba",
         {"Kick", "Snare", "Closed hat", "Open hat", "Conga", "Bongo", "Claves", "Cowbell"},
         100,
         "1/8",
         0.0,
         "t5 = ..x.x..x..x.x..x\nt6 = x...x...x...x...\nt7 = x..x...x..x.x...\n"},
        {"Tango", kit, 120, "1/16", 0.0, "t1 = X..x..x.X..x..x.\nt2 = ....x.......x...\nt3 = x.x.x.x.x.x.x.x.\n"},
        {"Waltz", kit, 150, "1/8", 0.0, "t1 = x.....\nt2 = ..x.x.\nt3 = x.x.x.\n"},
        {"Teental",
         {"Tabla", "Tabla", "Closed hat", "Open hat", "Low tom", "High tom", "Clap", "Cowbell"},
         90,
         "1/8",
         0.0,
         "t1 = xxxxxxxx.....xxx\nt2 = XxxXXxxXXxxxxxxX\n"},
        {"Gamelan",
         {"Gong", "Triangle", "Cowbell", "Claves", "Low tom", "High tom", "Clap", "Woodblock"},
         70,
         "1/8",
         0.0,
         "t1 = ...............X\nt3 = ...x...x...x...x\nt4 = x.x.x.x.x.x.x.x.\nt8 = .x.x.x.x.x.x.x.x\n"},
    };
    return list;
}

}  // namespace lmw::drumpresets
