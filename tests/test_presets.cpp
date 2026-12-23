// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S7.5-presets: module presets (built-in list, file format). The values themselves are checked against
// the real parameters by the host test (section 4f, over 9P).
#include "app/ModulePresets.h"
#include "app/TabPresets.h"
#include <cstdio>
#include <set>

using namespace lmw::presets;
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

int main()
{
    CHECK(kindOf("env1") == Kind::Env && kindOf("env2") == Kind::Env && kindOf("env3") == Kind::Env &&
          kindOf("env4") == Kind::Env && !kindOf("env5"));
    CHECK(kindOf("vcf2") == Kind::Vcf && kindOf("vco3") == Kind::Vco && kindOf("reverb") == Kind::Reverb);
    CHECK(kindOf("formant") == Kind::Formant && kindName(Kind::Formant) == "formant" &&
          folderName(Kind::Formant) == "FORMANT");
    CHECK(kindOf("comb") == Kind::Comb && kindOf("delay") == Kind::Delay && folderName(Kind::Delay) == "DELAY");
    CHECK(kindOf("ensemble") == Kind::Ensemble && kindName(Kind::Ensemble) == "ensemble" &&
          folderName(Kind::Ensemble) == "ENSEMBLE");
    CHECK(kindOf("sines") == Kind::Sines && kindName(Kind::Sines) == "sines" &&
          folderName(Kind::Sines) == "SINES");  // S5.34
    CHECK(!kindOf("lfo1") && !kindOf("vco4") && !kindOf("env") && !kindOf(""));

    // Every built-in preset sets every parameter of its module, in panel order; names are unique; the
    // instruments the user asked for are there (flute, recorder, oboe, clarinet).
    int count = 0;
    for (Kind k : {Kind::Env, Kind::Vcf, Kind::Vco, Kind::Reverb, Kind::Formant, Kind::Comb, Kind::Delay,
                   Kind::Ensemble, Kind::Sines, Kind::Seq, Kind::Res})
    {
        std::set<std::string> names;
        for (const auto& p : builtIn(k))
        {
            ++count;
            CHECK(!p.name.empty() && names.insert(p.name).second);
            CHECK(p.values.size() == keys(k).size());
            for (std::size_t i = 0; i < p.values.size() && i < keys(k).size(); ++i)
            {
                CHECK(p.values[i].first == keys(k)[i]);
                CHECK(!p.values[i].second.empty());
            }
            // write -> parse gives the same preset
            const auto back = parse(k, write(k, p));
            CHECK(back && back->name == p.name && back->values == p.values);
        }
        if (k == Kind::Comb)
        {
            for (const char* n : {"Flute", "Oboe", "Clarinet", "Bassoon", "Guitar (plucked)"})
            {
                CHECK(names.count(n) == 1);
            }
        }
        if (k != Kind::Reverb && k != Kind::Formant && k != Kind::Delay && k != Kind::Comb && k != Kind::Ensemble &&
            k != Kind::Sines && k != Kind::Seq && k != Kind::Res)
        {
            for (const char* n : {"Flute", "Recorder", "Oboe", "Clarinet"})
            {
                CHECK(names.count(n) == 1);
            }
        }
        CHECK(names.size() >= (k == Kind::Ensemble ? 4u : 6u));
    }
    std::printf("%d built-in presets\n", count);
    CHECK(count == 132);  // + 4 Op FM VCO (S5.48); + 12 RESONATOR (S5.38); + 6 SEQ (S5.35); + 6 SINES (S5.34); + PWM
                          // (S5.28); 53 + 30 FORMANT (S5.16) + 9 COMB + 7 DELAY + 4 ENSEMBLE
    CHECK(builtIn(Kind::Formant).size() == 30 && builtIn(Kind::Formant).front().name == "Bass A" &&
          builtIn(Kind::Formant).back().name == "Child U");

    // File format.
    CHECK(write(Kind::Env, {"Soft", {{"attack", "0.5"}, {"release", "2"}}}) ==
          "# LMW-Synth module preset (hand-editable; values as in patch files)\nformat = 1\nmodule = env\nname = Soft\n"
          "attack = 0.5\nrelease = 2\n");
    std::string error;
    auto p = parse(
        Kind::Env,
        "# mine\r\nformat = 1\r\nmodule = env\r\n\r\nattack=0.2\nsustain = 50%\nwhatever = 3\nattack = 0.3\n", &error);
    CHECK(p && p->name.empty() &&
          p->values.size() == 2 + 5);  // unknown key ignored, attack once; S5.43: + delay ... releasecurve 0
    CHECK(p && p->values[2] == std::make_pair(std::string("delay"), std::string("0")) &&
          p->values[6].first == "releasecurve");
    CHECK(p && p->values[0] == std::make_pair(std::string("attack"), std::string("0.3")) &&
          p->values[1].second == "50%");
    CHECK(!parse(Kind::Vcf, "format = 1\nmodule = env\nattack = 1\n", &error) &&
          error.find("another kind") != std::string::npos);
    CHECK(!parse(Kind::Env, "module = env\nattack = 1\n", &error) && error.find("format") != std::string::npos);
    CHECK(!parse(Kind::Env, "format = 2\nmodule = env\n", &error) && error.find("newer") != std::string::npos);
    CHECK(!parse(Kind::Env, "format = 1\nattack = 1\n", &error) && error.find("module") != std::string::npos);

    // File names.
    CHECK(fileName("My flute") == "My flute");
    CHECK(fileName("  a/b:c*?  ") == "a_b_c__");
    CHECK(fileName("   ") == "Preset" && fileName("") == "Preset");
    CHECK(fileName("Organ 16'") == "Organ 16'");

    {  // T-S7.5-tabs (Phase 80): the Additive / Drums tab files — round trip, refused for another module or format,
        // comments and CR ignored, a key twice: the last; the pattern lines kept as they are.
        namespace tp = lmw::tabpresets;
        const tp::Preset p{
            "My drums",
            {{"drums.sound1", "Kick"}, {"seq.tempo", "96"}, {"t1", "x...x...X...x..."}, {"t2", "....o..."}}};
        const auto text = tp::write("drums", p);
        const auto back = tp::parse("drums", text);
        CHECK(back && back->name == "My drums" && back->values == p.values);
        std::string why;
        CHECK(!tp::parse("additive", text, &why) && why.find("another kind") != std::string::npos);
        CHECK(!tp::parse("drums", "module = drums\n", &why) && why.find("format") != std::string::npos);
        CHECK(!tp::parse("drums", "format = 2\nmodule = drums\n"));
        const auto q = tp::parse(
            "additive", "# mine\r\nformat = 1\r\nmodule = additive\nadditive.level1 = 0.5\nadditive.level1 = 0.7\n");
        CHECK(q && q->name.empty() && q->values.size() == 1 && q->values[0].second == "0.7");
    }
    if (failures == 0)
    {
        std::printf("test_presets: all passed\n");
    }
    return failures == 0 ? 0 : 1;
}
