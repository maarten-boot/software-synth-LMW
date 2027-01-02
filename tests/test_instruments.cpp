// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S7.7-instruments: built-in whole-instrument presets. Unique names; every module-preset instrument name
// (the ENV list) is there, plus the voice and FM extras; each preset names voice.count and a reverb; the
// module-based ones carry their ENV 1/ENV 2/VCF 1/VCO 1 module presets; every id is module.key; cable texts
// parse. The values themselves are checked against the real parameters by the host test (4h, over 9P).
#include "app/InstrumentInfo.h"
#include "app/InstrumentPresets.h"
#include "dsp/PatchText.h"
#include <cstdio>
#include <algorithm>
#include <map>
#include <set>
#include <cctype>
#include <fstream>
#include <sstream>

static int failures = 0;
#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

int main(int argc, char** argv)
{
    using namespace lmw;
    const auto& list = instruments::builtIn();
    {  // T-S7.21-info (Phase 119): docs/Instruments.md as generated; --write <file> writes it
        std::vector<std::string> names;
        for (const auto& i : list)
        {
            names.push_back(i.name);
        }
        std::sort(names.begin(), names.end());
        const auto md = instruments::infoMarkdown(names);
        if (argc == 3 && std::string(argv[1]) == "--write")
        {
            std::ofstream(argv[2], std::ios::binary) << md;
            return 0;
        }
        if (argc == 2)
        {
            std::ifstream f(argv[1], std::ios::binary);
            std::stringstream b;
            b << f.rdbuf();
            auto text = b.str();  // a Windows checkout may have CR LF line ends
            text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
            const bool same = text == md;
            std::printf(same ? "T-S7.21-info: %s as generated\n" : "FAIL: %s differs; write it with --write\n",
                        argv[1]);
            return same ? 0 : 1;
        }
    }
    std::set<std::string> names;
    for (const auto& i : list)
    {
        CHECK(!i.name.empty() && names.insert(i.name).second);
        bool voices = false, reverb = false;
        for (const auto& [id, value] : i.values)
        {
            CHECK(id.find('.') != std::string::npos && id.find('.') == id.rfind('.') && !value.empty());
            voices = voices || id == "voice.count";
            reverb = reverb || id == "reverb.mix";
        }
        CHECK(voices && reverb);
        if (!i.cables.empty())
        {
            CHECK(dsp::patchFromText(i.cables).has_value());
        }
    }
    for (const auto& p : presets::builtIn(presets::Kind::Env))
    {
        CHECK(names.count(p.name) == 1);  // the same names (user)
    }
    for (const char* extra :
         {"Choir (aah)", "Male voice (ooo)", "Violin (PM vibrato)", "Electric piano (FM)", "Choral flute"})
    {
        CHECK(names.count(extra) == 1);
    }
    // Flute: its module presets on ENV 1, ENV 2, VCF 1 and VCO 1, one voice.
    for (const auto& i : list)
    {
        if (i.name == "Flute")
        {
            int modules = 0;
            for (const auto& [id, value] : i.values)
            {
                modules += (id.rfind("env1.", 0) == 0 || id.rfind("env2.", 0) == 0 || id.rfind("vcf1.", 0) == 0 ||
                            id.rfind("vco1.", 0) == 0)
                               ? 1
                               : 0;
            }
            CHECK(modules == 9 + 9 + 6 + 10);  // VCO: + ratio, fine, index, feedback (S5.48); + shape (S5.28); ENV: +
                                               // delay, vary, 3 curves (S5.43)
            bool solo = false;
            for (const auto& [id, value] : i.values)
            {
                solo = solo || (id == "voice.count" && value == "1");
            }
            CHECK(solo);
        }
    }
    // S5.24: the solo instruments with vibrato start it after the attack (lfo1.delay 0.4 s); the others have none.
    {
        const std::set<std::string> delayed{"Flute",           "Oboe",
                                            "Clarinet",        "Bassoon",
                                            "Trumpet",         "French horn",
                                            "Violin",          "Male voice (ooo)",
                                            "Choral flute",    "Hollow lead",
                                            "FM brass",        "Brass (FM 6)",
                                            "Cor anglais",     "Flute (FM 6)",
                                            "Piccolo (FM 6)",  "Recorder (FM 6)",
                                            "Clarinet (FM 6)", "Bass clarinet (FM 6)",
                                            "Alto sax (FM 6)", "Tenor sax (FM 6)",
                                            "Oboe (FM 6)",     "Bassoon (FM 6)"};  // FM brass: S5.48; S5.50; S5.56
        for (const auto& i : list)
        {
            std::string d;
            for (const auto& [id, value] : i.values)
            {
                if (id == "lfo1.delay")
                {
                    d = value;
                }
            }
            if (i.group.empty())
            {  // (World: their own; "(all)" as the plain one, S7.23)
                const auto name = i.name.ends_with(" (all)") ? i.name.substr(0, i.name.size() - 6) : i.name;
                CHECK(delayed.count(name) ? d == "0.4" : d.empty());
            }
        }
    }
    // Spec S7.16: every instrument has a family; the main ones once in the menu, each world one also in World; the
    // families are the menu's; the new Synth presets use their feature.
    {
        std::map<std::string, int> perFamily;
        for (const auto& i : list)
        {
            CHECK(!i.family.empty());
            CHECK(std::find(lmw::instruments::families.begin(), lmw::instruments::families.end(), i.family) !=
                  lmw::instruments::families.end());
            ++perFamily[i.family];
        }
        for (const auto& [f, n] : perFamily)
        {
            std::printf("  %s: %d\n", f.c_str(), n);
        }
        // Presets > All (user 2026-11-27): every built-in once, A-Z ignoring case — names unique ignoring case
        {
            std::set<std::string> lower;
            for (const auto& i : list)
            {
                std::string l = i.name;
                for (auto& ch : l)
                {
                    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                }
                lower.insert(l);
            }
            CHECK(lower.size() == list.size());
        }
        CHECK(
            perFamily["Woodwinds"] ==
                44 &&  // + 9 (all) (S7.23), + 13 FM 6 woodwinds (S5.56, Phase 122), + Ney (Rast) (S5.55), + Oboe,
                       // Shakuhachi, Bansuri, Duduk (additive) (L61, Phase 81), + Clarinet (additive) (user
                       // 2026-12-13), + Pan flute (additive), Ocarina (S5.44 H), + Recorder / Flute (additive) (S5.44)
            perFamily["Brass"] ==
                10 &&  // + 2 (all) (S7.23), + Trumpet (additive), French horn (additive), Trombone (L61)
            perFamily["Strings"] == 6 &&
            perFamily["Keyboards"] == 22  // Strings + Erhu (additive) (L61, Phase 82)
            && perFamily["Plucked & mallets"] ==
                   29 &&  // + Classical guitar (FM 6) (S5.57), + Gamelan, Steel pan, Vibraphone (additive) (Phase 84),
                          // + Koto, Kalimba (additive) (L61, Phase 82)
            perFamily["Percussion"] == 9 &&
            perFamily["Voices"] == 2 && perFamily["Synth"] == 11);  // + the FM 6 ones (S5.50, Phase 111)
        auto value = [&](const std::string& name, const std::string& id)
        {
            for (const auto& i : list)
            {
                if (i.name == name)
                {
                    for (const auto& [k, v] : i.values)
                    {
                        if (k == id)
                        {
                            return v;
                        }
                    }
                }
            }
            return std::string();
        };
        auto cables = [&](const std::string& name)
        {
            for (const auto& i : list)
            {
                if (i.name == name)
                {
                    return i.cables;
                }
            }
            return std::string();
        };
        CHECK(value("Acid bass", "vcf1.res") == "0.85" && value("Acid bass", "keys.glidemode") == "Legato");
        CHECK(value("Filter sine", "mix.vco1") == "0" && value("Filter sine", "vcf1.res") == "1" &&
              value("Filter sine", "vcf1.key") == "1");
        CHECK(value("Hollow lead", "vco1.shape") == "1" && value("Hollow lead", "delay.mix") != "");
        CHECK(value("Ping-pong pluck", "delay.spread") == "1");
        CHECK(value("Wobble pad", "lfo2.shape") == "0.9" && cables("Wobble pad").find("lfo2.out") != std::string::npos);
        CHECK(value("Shimmer space", "effects.order") == "reverb, comb, ensemble, delay");
        for (const char* n : {"Trumpet", "French horn", "Piano", "Harpsichord", "Electric piano (FM)"})
        {
            CHECK(cables(n).find("vcf1.cutoff=env2.out+keys.vel@0.4") !=
                  std::string::npos);  // velocity brightens, ENV 2 kept
        }
    }
    {  // Spec S5.50 (O): each FM 6 preset but Init is an instrument "... (FM 6)", heard alone; ENV 1 closes the VCA no
       // sooner than the last carrier has faded.
        for (const auto& p : fm6presets::presets())
        {
            if (std::string(p.name) == "Init")
            {
                continue;
            }
            bool found = false;
            for (const auto& i : list)
            {
                const bool usesFm6 = std::find(i.values.begin(), i.values.end(),
                                               std::pair<std::string, std::string>{"fm6.on", "On"}) != i.values.end();
                // (the plain Tubular bells, Marimba, Harpsichord and Organ are other instruments)
                if (i.name != std::string(p.name) + " (FM 6)" && !(i.name == p.name && usesFm6))
                {
                    continue;
                }
                found = true;
                std::map<std::string, std::string> m(i.values.begin(), i.values.end());
                CHECK(m["fm6.on"] == "On" && std::stod(m["mix2.level4"]) > 0 && m["mix.vco1"] == "0" &&
                      m.count("out.gain"));
                for (int k = 1; k <= 6; ++k)
                {
                    const auto r = m.find("fm6.release" + std::to_string(k));
                    CHECK(r == m.end() || std::stod(m["env1.release"]) >= std::stod(r->second));
                }
                for (const auto& [id, value] : p.values)
                {
                    CHECK(m[id] == value);
                }
                const auto range = instruments::rangeText(i.name);  // S7.21
                CHECK(i.family == "Synth" ? range.empty() : range.rfind(i.name + ": most natural from ", 0) == 0);
            }
            CHECK(found);
        }
    }
    CHECK(instruments::rangeText("Celesta").rfind("Celesta: most natural from C4 to C8.", 0) == 0);
    CHECK(instruments::rangeText("Default").empty() && instruments::rangeText("My patch").empty());
    {  // T-S5.57-guitar: FM 6 strikes the RESONATOR's string; E2-B5, 6 voices, in Plucked & mallets and FM 6
        const instruments::Instrument* g = nullptr;
        for (const auto& i : list)
        {
            g = i.name == "Classical guitar (FM 6)" ? &i : g;
        }
        CHECK(g != nullptr);
        if (g != nullptr)
        {
            const auto r = instruments::rangeOf(g->name, "Plucked & mallets");
            CHECK(r.low == 40 && r.high == 83);
            CHECK(instruments::uses(*g, "fm6.on") && g->cables.find("res.in=fm6.out") != std::string::npos);
            std::string voices, model;
            for (const auto& [k, x] : g->values)
            {
                voices = k == "voice.count" ? x : voices;
                model = k == "res.model" ? x : model;
            }
            CHECK(voices == "6" && model == "String");
            CHECK(instruments::rangeText(g->name).find("E2") != std::string::npos);
        }
    }
    std::printf("%zu built-in instrument presets\n", list.size());
    CHECK(list.size() ==
          133);  // + Classical guitar (FM 6) (S5.57, Phase 128), + 20 "(all)" (S7.23, Phase 123), + 13 FM 6 woodwinds
                 // (S5.56, Phase 122), + six in their own scale (S5.55, Phase 117), + eight of S5.51 (Phase 112), + ten
                 // FM 6 ones (S5.50, Phase 111), + Gamelan, Steel pan, Vibraphone (additive) (L61, Phase 84), + Koto,
                 // Kalimba, Erhu (additive) (L61, Phase 82),
                 // + 7 brass and woodwinds (additive) (L61, Phase 81), + Clarinet (additive), Organ (additive), Bells
                 // (additive) (user 2026-12-13), + Pan flute (additive), Ocarina (S5.44 H), + Recorder (additive),
                 // Flute (additive) (S5.44)
                 // + 6 Synth (S7.16), + PWM strings (S5.28), + Choral flute (S5.26), + 13 world instruments (S7.13)
    {  // S5.55: the tuned ones name a built-in scale and switch it on
        int scaled = 0;
        for (const auto& i : list)
        {
            if (i.scale.empty())
            {
                continue;
            }
            ++scaled;
            CHECK(dsp::findBuiltInScale(i.scale) != nullptr);
            bool on = false;
            for (const auto& [k, v] : i.values)
            {
                on = on || (k == "keys.scale" && v == "On");
            }
            CHECK(on);
        }
        CHECK(scaled == 6);
    }
    {  // S7.13: the World group, 13 instruments; + Shakuhachi, Bansuri, Duduk (additive) (L61, Phase 81); + Koto,
       // Kalimba, Erhu (additive) (Phase 82); + Gamelan, Steel pan (additive) (Phase 84)
        int world = 0;
        for (const auto& i : list)
        {
            world += i.group == "World" ? 1 : 0;
        }
        CHECK(world == 44);  // + 9 "(all)" of world ones (S7.23), + Pan flute, Shakuhachi, Bansuri, Duduk (FM 6)
                             // (S5.56), + Gamelan (slendro, pelog), Balafon (7-tone), Santur (Shur), Ney (Rast)
                             // (S5.55), + Singing bowl, Balafon, Harmonium, Santur, Ney (S5.51)
        for (const char* n : {"Shakuhachi",
                              "Bansuri",
                              "Pan flute",
                              "Duduk",
                              "Erhu",
                              "Shamisen",
                              "Koto",
                              "Sitar",
                              "Oud",
                              "Kalimba",
                              "Gamelan",
                              "Steel pan",
                              "Didgeridoo",
                              "Shakuhachi (additive)",
                              "Bansuri (additive)",
                              "Duduk (additive)",
                              "Koto (additive)",
                              "Kalimba (additive)",
                              "Erhu (additive)",
                              "Gamelan (additive)",
                              "Steel pan (additive)"})
        {
            CHECK(names.count(n) == 1);
        }
    }
    {  // S5.44 (L61, Phase 84): the struck-metal instruments play at their ADDITIVE preset's Custom ratios
        const auto valueIn = [&](const std::string& name, const std::string& id)
        {
            std::string found;
            for (const auto& i : list)
            {
                if (i.name == name)
                {
                    for (const auto& [k, v] : i.values)
                    {
                        if (k == id)
                        {
                            found = v;
                        }
                    }
                }
            }
            return found;
        };
        for (const char* n :
             {"Gamelan (additive)", "Steel pan (additive)", "Vibraphone (additive)", "Kalimba (additive)"})
        {
            CHECK(valueIn(n, "additive.custom") == "On");
        }
        CHECK(valueIn("Gamelan (additive)", "additive.ratio3") == "2.76" &&
              valueIn("Gamelan (additive)", "additive.ratio6") == "8.93");
        CHECK(valueIn("Vibraphone (additive)", "additive.ratio2") == "4" &&
              valueIn("Vibraphone (additive)", "additive.ratio3") == "10");
        CHECK(valueIn("Kalimba (additive)", "additive.ratio3") == "6.27");
        CHECK(valueIn("Koto (additive)", "additive.custom").empty());  // the others keep the Set
    }
    {  // T-S7.22-menus (Phase 118): every submenu A–Z ignoring case; Additive / FM 6 by the module switched on
        const auto m = instruments::menu();
        CHECK(m.size() == instruments::families.size() + 5);  // + Combined (S7.23)
        const auto az = [&](const std::vector<std::size_t>& v)
        {
            for (std::size_t k = 1; k < v.size(); ++k)
            {
                if (presetorder::lessIgnoreCase(list[v[k]].name, list[v[k - 1]].name))
                {
                    return false;
                }
            }
            return true;
        };
        std::size_t inFamilies = 0;
        for (std::size_t f = 0; f < instruments::families.size(); ++f)
        {
            CHECK(m[f].title == instruments::families[f]);
            CHECK(az(m[f].items) && az(m[f].world));
            for (const auto i : m[f].items)
            {
                CHECK(list[i].family == m[f].title && list[i].group != "World");
            }
            for (const auto i : m[f].world)
            {
                CHECK(list[i].family == m[f].title && list[i].group == "World");
            }
            inFamilies += m[f].items.size() + m[f].world.size();
        }
        CHECK(inFamilies == list.size());
        const auto& world = m[m.size() - 5];
        const auto& additive = m[m.size() - 4];
        const auto& fm6 = m[m.size() - 3];
        const auto& all = m[m.size() - 1];
        CHECK(world.title == "World" && additive.title == "Additive" && fm6.title == "FM 6" && all.title == "All");
        CHECK(m[m.size() - 2].title == "Combined" && az(m[m.size() - 2].items));
        CHECK(az(world.items) && az(additive.items) && az(fm6.items) && az(all.items));
        CHECK(all.items.size() == list.size());
        std::size_t nWorld = 0, nAdd = 0, nFm = 0;
        for (const auto& i : list)
        {
            nWorld += i.group == "World";
            nAdd += instruments::uses(i, "additive.on");
            nFm += instruments::uses(i, "fm6.on");
            if (i.name.find("(additive)") != std::string::npos)
            {
                CHECK(instruments::uses(i, "additive.on"));
            }
            if (i.name.find("(FM 6)") != std::string::npos)
            {
                CHECK(instruments::uses(i, "fm6.on"));
            }
        }
        CHECK(world.items.size() == nWorld && additive.items.size() == nAdd && fm6.items.size() == nFm);
        std::printf("menus: World %zu, Additive %zu, FM 6 %zu, All %zu\n", nWorld, nAdd, nFm, list.size());
        // module and tab presets: A–Z, Init first
        CHECK(presetorder::lessIgnoreCase("bass", "Bells") && !presetorder::lessIgnoreCase("Bells", "bass"));
        const auto& ap = additive::presets();
        const auto ao = presetorder::sorted(ap);
        CHECK(ap[ao.front()].name == "Init");
        for (std::size_t k = 2; k < ao.size(); ++k)
        {
            CHECK(!presetorder::lessIgnoreCase(ap[ao[k]].name, ap[ao[k - 1]].name));
        }
        const auto& env = presets::builtIn(presets::Kind::Env);
        const auto eo = presetorder::sorted(env);
        CHECK(eo.size() == env.size());
        for (std::size_t k = 1; k < eo.size(); ++k)
        {
            CHECK(!presetorder::lessIgnoreCase(env[eo[k]].name, env[eo[k - 1]].name));
        }
    }
    {  // T-S7.21-info: every built-in but Synth has its origin, history and how played; each text short
        for (const auto& i : list)
        {
            const auto* info = instruments::infoOf(i.name);
            CHECK((info != nullptr) == (i.family != "Synth"));
            if (info == nullptr && i.family != "Synth")
            {
                std::printf("no info: %s\n", i.name.c_str());
            }
            if (info != nullptr)
            {
                for (const auto t : {info->origin, info->history, info->played})
                {
                    CHECK(!t.empty() && t.size() <= 200);
                    if (t.size() > 200)
                    {
                        std::printf("too long (%zu): %s\n", t.size(), std::string(t).c_str());
                    }
                }
                CHECK(instruments::infoText(i.name).rfind("Origin: ", 0) == 0);
            }
        }
        CHECK(instruments::infoText("Default").empty() && instruments::infoText("Acid bass").empty());
        CHECK(instruments::infoBase("Gamelan (pelog)") == "Gamelan" &&
              instruments::infoBase("DX piano") == "Electric piano");
        for (const auto& b : instruments::infos)
        {  // no text without a preset
            bool used = false;
            for (const auto& i : list)
            {
                used = used || instruments::infoBase(i.name) == b.name;
            }
            CHECK(used);
            if (!used)
            {
                std::printf("unused info: %s\n", std::string(b.name).c_str());
            }
        }
    }
    {  // T-S7.23-combined (Phase 123): "(all)" = the variants on different modules together
        std::size_t combined = 0;
        for (const auto& i : list)
        {
            if (!i.name.ends_with(" (all)"))
            {
                continue;
            }
            ++combined;
            const std::string plain = i.name.substr(0, i.name.size() - 6);
            std::map<std::string, std::string> m;
            for (const auto& [k, v] : i.values)
            {
                m[k] = v;
            }
            CHECK(m["voice.count"] == "8" && m["keys.glide"] == "0" && m.count("out.gain"));
            CHECK(std::stod(m["mix2.level1"]) > 0);  // the VCO one
            int parts = 1;
            for (const auto& j : list)
            {  // every variant on another module is in, at its MIX 2 input
                if (j.name == plain + " (additive)")
                {
                    ++parts;
                    CHECK(m["additive.on"] == "On" && std::stod(m["mix2.level3"]) > 0);
                }
                if (j.name == plain + " (FM 6)")
                {
                    ++parts;
                    CHECK(m["fm6.on"] == "On" && std::stod(m["mix2.level4"]) > 0);
                }
                if (j.name == plain + " (resonator)")
                {
                    ++parts;
                    CHECK(m.count("res.model") && std::stod(m["mix2.level2"]) > 0);
                }
                if (j.name == plain)
                {
                    CHECK(j.family == i.family && j.group == i.group);
                    const auto a = instruments::rangeOf(j.name, j.family), b = instruments::rangeOf(i.name, i.family);
                    CHECK(a.low == b.low && a.high == b.high);
                }
            }
            CHECK(parts >= 2);
            std::set<std::string> inputs;  // no input cabled twice
            std::stringstream cables(i.cables);
            for (std::string c; std::getline(cables, c, ';');)
            {
                CHECK(inputs.insert(c.substr(0, c.find('='))).second);
            }
            CHECK(instruments::rangeText(i.name).find("Parts on MIX 2: Level 1") != std::string::npos);
            CHECK(instruments::infoText(i.name) == instruments::infoText(plain));
        }
        CHECK(combined == 20);
        const auto m = instruments::menu();
        CHECK(std::any_of(m.begin(), m.end(),
                          [](const auto& s)
                          {
                              return s.title == "Combined" && s.items.size() == 20;
                          }));
    }
    std::printf(failures ? "%d FAILED\n" : "T-S7.7-instruments: all passed\n", failures);
    return failures ? 1 : 0;
}
