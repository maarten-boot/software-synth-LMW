// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S6.48-matrix: the Matrix tab layout (src/ui/MatrixLayout.h) — groups, collapsed bands, lane positions and hit
// tests, scrolling, short labels, the collapsed set as text; with the synth's real ports.
#include "ui/MatrixLayout.h"
#include "dsp/Patch.h"
#include <cstdio>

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

using namespace lmw::ui::matrix;

int main()
{
    CHECK(group("vcf1.cutoff") == "vcf1" && group("steps3.cv") == "steps3" && group("keys") == "keys");
    // lanes: a collapsed group's consecutive ports are one band
    const std::vector<int> ports{10, 11, 12, 13, 14};
    const std::vector<std::string> names{"vco1.pitch", "vco1.fm", "steps1.pitch", "steps1.gate", "vca.in"};
    auto ls = lanes(ports, names, {});
    CHECK(ls.size() == 5 && ls[2].port == 12 && ls[2].group == "steps1" && !ls[2].band());
    ls = lanes(ports, names, {"steps1", "nothere"});
    CHECK(ls.size() == 4 && ls[2].band() && ls[2].group == "steps1" && ls[3].port == 14);
    CHECK(laneOf(ls, 14) == 3 && laneOf(ls, 12) == -1);
    // positions and hit tests: cells 30, the band 12
    const auto s = starts(ls, 30, 12);
    CHECK((s == std::vector<int>{0, 30, 60, 72, 102}));
    CHECK(laneAt(s, 0) == 0 && laneAt(s, 59) == 1 && laneAt(s, 60) == 2 && laneAt(s, 71) == 2 && laneAt(s, 72) == 3);
    CHECK(laneAt(s, 102) == -1 && laneAt(s, -1) == -1 && laneAt({0}, 0) == -1);
    // scrolling: keep a lane in view
    CHECK(scrollToShow(0, 100, 300, 150, 180) == 80);
    CHECK(scrollToShow(80, 100, 300, 10, 40) == 10);
    CHECK(scrollToShow(50, 100, 300, 60, 90) == 50);
    CHECK(scrollToShow(250, 100, 300, 0, 0) == 0 && scrollToShow(0, 400, 300, 200, 230) == 0);
    // short labels
    CHECK(shortLabel("steps1.velocity") == std::make_pair(std::string("st1"), std::string("vel")));
    CHECK(shortLabel("mvca2.out") == std::make_pair(std::string("mv2"), std::string("out")));
    CHECK(shortLabel("seq.accent") == std::make_pair(std::string("seq"), std::string("acc")));
    CHECK(shortLabel("additive.out").first == "add" && shortLabel("vcf1.out").first == "vcf1");
    // the collapsed set as text
    CHECK(text({"steps2", "seq", "steps1"}) == "seq steps1 steps2");
    CHECK((parse("  steps1 seq2 Bad! seq2 ") == std::set<std::string>{"steps1", "seq2"}) && parse("").empty());
    // the synth's real ports: every STEPS group collapses into one band each, the rest stays
    {
        using namespace lmw::dsp;
        const auto outs = synthMatrixOutputs();
        std::vector<std::string> on;
        for (const int o : outs)
        {
            on.emplace_back(outputNames[static_cast<std::size_t>(o)]);
        }
        const auto all = lanes(outs, on, {});
        const auto fewer = lanes(outs, on, {"steps1", "steps2", "steps3", "steps4"});
        CHECK(all.size() == outs.size() && fewer.size() == outs.size() - 16 + 4);
        int bands = 0;
        for (const auto& l : fewer)
        {
            bands += l.band() ? 1 : 0;
        }
        CHECK(bands == 4);
        const auto ins = synthMatrixInputs();
        std::vector<std::string> in;
        for (const int i : ins)
        {
            in.emplace_back(inputNames[static_cast<std::size_t>(i)]);
        }
        // a group's inputs are next to each other (one band each); out.pan is below the LFOs (out.in is with the
        // sound path), so "out" is two runs: collapsed, two bands
        for (std::size_t k = 1; k < in.size(); ++k)
        {
            for (std::size_t j = 0; j + 1 < k; ++j)
            {
                if (group(in[j]) == group(in[k]) && group(in[k - 1]) != group(in[k]) && group(in[k]) != "out")
                {
                    std::printf("split group %s\n", in[k].c_str());
                    ++failures;
                }
            }
        }
        int outBands = 0;
        for (const auto& l : lanes(ins, in, {"out"}))
        {
            outBands += l.band() ? 1 : 0;
        }
        CHECK(outBands == 2);
    }
    std::printf("%s (%d failures)\n", failures == 0 ? "T-S6.48-matrix: all passed" : "T-S6.48-matrix: FAILED",
                failures);
    return failures == 0 ? 0 : 1;
}
