// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.43-envshape (unit): ENV Delay, Vary and curves — defaults bit-identical to the plain ADSR, Delay starts the
// attack at its sample, a release in the delay stays silent, Vary within +-25 % and different per note, curves
// above / below the straight line and at their end levels in their set time.
#include "dsp/Adsr.h"
#include <cmath>
#include <cstdio>
#include <vector>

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
constexpr double sr = 48000.0;

// A note: on for `held` samples, then off; the levels.
static std::vector<float> note(Adsr& e, int held, int total)
{
    std::vector<float> x;
    e.noteOn();
    for (int i = 0; i < total; ++i)
    {
        if (i == held)
        {
            e.noteOff();
        }
        x.push_back(e.next());
    }
    return x;
}

static Adsr make(float a, float d, float s, float r)
{
    Adsr e;
    e.setSampleRate(sr);
    e.setParameters(a, d, s, r);
    return e;
}

int main()
{
    {  // Defaults (setShape all 0) bit-identical to an Adsr without setShape.
        auto plain = make(0.05f, 0.2f, 0.6f, 0.3f), shaped = make(0.05f, 0.2f, 0.6f, 0.3f);
        shaped.setShape(0, 0, 0, 0, 0);
        const auto x = note(plain, 24000, 48000), y = note(shaped, 24000, 48000);
        CHECK(x == y);
    }
    {  // Delay 0.1 s: 0 until sample 4800, rising from there.
        auto e = make(0.01f, 0.1f, 0.5f, 0.1f);
        e.setShape(0.1f, 0, 0, 0, 0);
        const auto x = note(e, 20000, 24000);
        bool silent = true;
        for (int i = 0; i < 4799; ++i)
        {
            silent = silent && x[static_cast<std::size_t>(i)] == 0.0f;
        }
        CHECK(silent && x[4800] > 0.0f && e.isActive());
        auto f = make(0.01f, 0.1f, 0.5f, 0.1f);  // released inside the delay: never sounds
        f.setShape(0.1f, 0, 0, 0, 0);
        const auto y = note(f, 1000, 12000);
        bool none = true;
        for (float v : y)
        {
            none = none && v == 0.0f;
        }
        CHECK(none && !f.isActive());
    }
    {  // Vary 100 %: the attack time (samples to 1) within +-25 % of 0.1 s, different from note to note.
        auto e = make(0.1f, 0.1f, 0.5f, 0.05f);
        e.setShape(0, 1.0f, 0, 0, 0);
        std::vector<int> times;
        for (int n = 0; n < 8; ++n)
        {
            e.reset();
            e.noteOn();
            int t = 0;
            while (e.getStage() == Adsr::Stage::Attack && t < 20000)
            {
                e.next();
                ++t;
            }
            times.push_back(t);
            e.noteOff();
        }
        bool inside = true, differ = false;
        for (int t : times)
        {
            inside = inside && t >= 0.75 * 4800 - 2 && t <= 1.25 * 4800 + 2;
            differ = differ || t != times[0];
        }
        std::printf("vary 100 %%: attack samples");
        for (int t : times)
        {
            std::printf(" %d", t);
        }
        std::printf(" (straight 4800)\n");
        CHECK(inside && differ);
    }
    {  // Curves: attack + above the straight line half way, - below; each reaches 1 at 0.1 s (4800 samples).
        for (const float c : {0.5f, -0.5f})
        {
            auto e = make(0.1f, 0.1f, 0.5f, 0.1f);
            e.setShape(0, 0, c, 0, 0);
            const auto x = note(e, 20000, 6000);
            std::printf("attack curve %+.1f: at half %.3f (straight 0.5), at 4800 %.3f\n", c, x[2399], x[4799]);
            CHECK(c > 0 ? x[2399] > 0.6f : x[2399] < 0.4f);
            CHECK(x[4799] >= 0.999f);
        }
        for (const float c : {0.5f, -0.5f})
        {  // decay to 0.5: + falls fast first; at 0.1 s sustain
            auto e = make(0.0f, 0.1f, 0.5f, 0.1f);
            e.setShape(0, 0, 0, c, 0);
            const auto x = note(e, 20000, 6000);
            std::printf("decay curve %+.1f: at half %.3f (straight 0.75), at 4801 %.3f\n", c, x[2400], x[4801]);
            CHECK(c > 0 ? x[2400] < 0.7f : x[2400] > 0.8f);
            CHECK(std::fabs(x[4801] - 0.5f) < 1e-4f);
        }
        for (const float c : {0.5f, -0.5f})
        {  // release from 0.5: idle by 0.1 s
            auto e = make(0.0f, 0.0f, 0.5f, 0.1f);
            e.setShape(0, 0, 0, 0, c);
            const auto x = note(e, 1000, 7000);
            std::printf("release curve %+.1f: at half %.3f (straight 0.25), at end %.4f\n", c, x[1000 + 2399],
                        x[1000 + 4800]);
            CHECK(c > 0 ? x[1000 + 2399] < 0.2f : x[1000 + 2399] > 0.3f);
            CHECK(x[1000 + 4800] == 0.0f && !e.isActive());
        }
    }
    std::printf("%s\n", failures == 0 ? "T-S5.43-envshape: all passed" : "T-S5.43-envshape: FAILED");
    return failures == 0 ? 0 : 1;
}
