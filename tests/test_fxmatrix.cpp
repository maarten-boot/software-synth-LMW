// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S6.25-fxmatrix (unit): the rows and columns of the Matrix tab (synth) and the effects matrix (Effects tab):
// 39 x 19 (34 before S5.28) and 5 x 5, no cell where the ports cannot connect (S7.6), together every connectable pair
// exactly once, and the effects matrix in the effects order (S7.14): row r's normalled source is column r.
#include <algorithm>
#include "dsp/Patch.h"
#include <cstdio>
#include <set>
#include <utility>

using namespace lmw::dsp;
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
    const auto si = synthMatrixInputs(), so = synthMatrixOutputs();
    std::printf("Matrix tab %zu x %zu\n", si.size(), so.size());
    CHECK(si.size() == 65 &&
          so.size() == 50);  // 65 x 50 since S5.53 (env3-4, mvca4); 61 x 47 since S5.50 (fm6.*); 46 outputs since S5.49
                             // (steps1-4.*); 57 since S5.48 (vco1-3.index); 54 x 30 since S5.44 I (additive.bright,
                             // mix); 52 x 30 since S5.44 (additive.pitch, fm, gate, out); 49 x 29 before; 48 x 29 since
                             // S5.38 (res.in, res.out);   // 28 since S5.36 (seq2.*); 25 outputs since S5.35 (seq.*);
                             // // 47 since S6.32 (scope.in, the last row); 46 / 22 since S5.32 (mvca1-3); // 40 since
                             // S5.29 (formant.res), 39 since S5.28 (the Shape inputs)
    {                        // S5.29: formant.res right after formant.vowel
        const auto v = std::find(si.begin(), si.end(), static_cast<int>(In::FormantVowel));
        CHECK(v != si.end() && v + 1 != si.end() && *(v + 1) == static_cast<int>(In::FormantRes));
    }
    CHECK(si.front() == static_cast<int>(In::Vco1Pitch) &&
          si.back() == static_cast<int>(In::Fm6Index));  // S5.50 (additive.mix before); S5.44 I (additive.gate before;
                                                         // res.in before S5.44)   // S6.32 (out.pan before)
    CHECK(so.front() == static_cast<int>(Out::KeysPitch) && so.back() == static_cast<int>(Out::Fm6));  // S5.50; S5.44
    for (int order = 0; order < numEffectOrders; ++order)
    {
        const auto ei = effectsMatrixInputs(order), eo = effectsMatrixOutputs(order);
        CHECK(ei.size() == 5 && eo.size() == 5);
        CHECK(ei.back() == static_cast<int>(In::MainIn) && eo.front() == static_cast<int>(Out::OutOut));
        // Every connectable pair in exactly one of the two matrices; no crossed-out cell in either.
        std::set<std::pair<int, int>> cells;
        int crossed = 0;
        for (const auto& [ins, outs] : {std::pair{si, so}, std::pair{ei, eo}})
        {
            for (const int i : ins)
            {
                for (const int o : outs)
                {
                    if (!canConnect(static_cast<In>(i), static_cast<Out>(o)))
                    {
                        ++crossed;
                    }
                    CHECK(cells.insert({i, o}).second);
                }
            }
        }
        int connectable = 0;
        for (int i = 0; i < numInputs; ++i)
        {
            for (int o = 0; o < numOutputs; ++o)
            {
                connectable += canConnect(static_cast<In>(i), static_cast<Out>(o)) ? 1 : 0;
            }
        }
        CHECK(crossed == 0 && static_cast<int>(cells.size()) == connectable);
        // In the chain's order: the normalled source of row r is column r (the diagonal).
        for (std::size_t r = 0; r < ei.size(); ++r)
        {
            CHECK(static_cast<int>(effectNormal(static_cast<In>(ei[r]), order)) == eo[r]);
        }
    }
    const auto rev = effectsMatrixInputs(23);
    std::printf("effects matrix 5 x 5; order 23 rows: %s ... %s\n",
                inputNames[static_cast<std::size_t>(rev.front())].data(),
                inputNames[static_cast<std::size_t>(rev.back())].data());
    CHECK(rev.front() == static_cast<int>(In::ReverbIn));
    if (failures == 0)
    {
        std::printf("T-S6.25-fxmatrix: all passed\n");
    }
    return failures == 0 ? 0 : 1;
}
