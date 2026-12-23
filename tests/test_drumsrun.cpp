// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.41-drumsrun (unit): DRUMS on their own clock — joinBeat (the next bar of the other), a clock started at a
// negative beat stays silent until the bar (DRUMS and SEQ), Key start runs from the note's sample.
// The processor part (own Run, no synth notes, On switched by Run, /drums) is in the host test.
#include "dsp/Drums.h"
#include "dsp/Sequencer.h"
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
constexpr double sr = 48000.0;  // 120 BPM: a beat 24000 samples, a bar 96000, a 1/16 step 6000

int main()
{
    {  // joinBeat: at a bar 0; else minus the distance to the next bar (4/4).
        CHECK(joinBeat(0.0) == 0.0);
        CHECK(std::fabs(joinBeat(4.0)) < 1e-12);
        CHECK(std::fabs(joinBeat(1.0) - (-3.0)) < 1e-12);
        CHECK(std::fabs(joinBeat(6.5) - (-1.5)) < 1e-12);
        CHECK(std::fabs(joinBeat(-2.0) - (-2.0)) < 1e-12);  // the other still waiting: the same bar
    }
    {  // DRUMS joining SEQ at beat 1: the first hit at the next bar (3 beats = 72000 samples later), step 1.
        DrumPattern p;
        p.steps[0][0] = drumOn;  // track 1: only step 1
        DrumSequencer q;
        q.prepare(sr);
        q.start(joinBeat(1.0));
        std::vector<long long> at;
        for (long long done = 0; done < 200000; done += 512)
        {
            q.process(512, p, 120.0, 0.25, 0.0,
                      [&](int off, int, float)
                      {
                          at.push_back(done + off);
                      });
        }
        CHECK(at.size() == 2);
        CHECK(!at.empty() && at[0] == 72000);
        CHECK(at.size() > 1 && at[1] == 72000 + 96000);  // 16 steps later
    }
    {  // SEQ joining the drums at beat 2.5: silent (step -1) until the bar, then step 1 at 1.5 beats = 36000 samples.
        Sequencer q;
        q.prepare(sr);
        q.start(joinBeat(2.5));
        SeqSettings s;
        std::vector<long long> on;
        bool silentShown = true;
        for (long long done = 0; done < 48000; done += 500)
        {
            q.process(500, s, 0,
                      [&](const SeqEvent& e)
                      {
                          if (e.kind == SeqEvent::Kind::On)
                          {
                              on.push_back(done + e.offset);
                          }
                      });
            if (done + 500 <= 36000 && q.step() != -1)
            {
                silentShown = false;
            }
        }
        CHECK(silentShown);
        CHECK(!on.empty() && on[0] == 36000);
        CHECK(on.size() == 2 && on[1] == 42000);  // 36000, 42000 (48000 is the next block)
    }
    {  // Key start: the clock runs from the note's sample (300): the first hit there, the next a step later.
        DrumPattern p;
        for (int k = 0; k < 16; ++k)
        {
            p.steps[0][static_cast<std::size_t>(k)] = drumOn;
        }
        DrumSequencer q;
        q.prepare(sr);
        q.start(0.0);
        std::vector<long long> at;
        q.process(
            512, p, 120.0, 0.25, 0.0,
            [&](int off, int, float)
            {
                at.push_back(off);
            },
            300);
        for (long long done = 512; done < 13000; done += 512)
        {
            q.process(512, p, 120.0, 0.25, 0.0,
                      [&](int off, int, float)
                      {
                          at.push_back(done + off);
                      });
        }
        CHECK(at.size() == 3 && at[0] == 300 && at[1] == 6300 && at[2] == 12300);
    }
    std::printf("%s\n", failures == 0 ? "T-S5.41-drumsrun: all passed" : "T-S5.41-drumsrun: FAILED");
    return failures == 0 ? 0 : 1;
}
