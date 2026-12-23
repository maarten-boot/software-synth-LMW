// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.39-drums (unit): DRUMS — step timing per rate with swing, track lengths (polymeter), accent / ghost velocity,
// every drum sound sounds and ends, the General MIDI drum map, the pattern text round trip.
#include "dsp/Drums.h"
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

struct Hit
{
    long long at;
    int track;
    float velocity;
};

static std::vector<Hit> run(const DrumPattern& p, double bpm, double stepBeats, double swing, long long samples)
{
    DrumSequencer q;
    q.prepare(sr);
    q.start();
    std::vector<Hit> hits;
    for (long long done = 0; done < samples; done += 512)
    {
        const int n = static_cast<int>(std::min<long long>(512, samples - done));
        q.process(n, p, bpm, stepBeats, swing,
                  [&](int off, int t, float v)
                  {
                      hits.push_back({done + off, t, v});
                  });
    }
    return hits;
}

int main()
{
    {  // 120 BPM 1/16: track 1 on every step -> 6000 samples apart; swing 75 %: the second of a pair at 9000.
        DrumPattern p;
        for (int k = 0; k < 16; ++k)
        {
            p.steps[0][static_cast<std::size_t>(k)] = drumOn;
        }
        auto h = run(p, 120.0, 0.25, 0.0, 48000);
        CHECK(h.size() == 8);
        for (std::size_t i = 0; i < h.size(); ++i)
        {
            CHECK(h[i].at == static_cast<long long>(i) * 6000 && h[i].track == 0);
        }
        h = run(p, 120.0, 0.25, 0.75, 24000);
        CHECK(h.size() >= 3 && std::llabs(h[1].at - 9000) <= 1 && std::llabs(h[2].at - 12000) <= 1);
        h = run(p, 120.0, 0.5, 0.0, 48000);  // 1/8: 12000 apart
        CHECK(h.size() == 4 && h[1].at == 12000);
    }
    {  // Polymeter: track 1 length 4 (step 1 on), track 2 length 3 (step 1 on): 12 steps -> 3 and 4 hits; both on step
       // 1
        // again at step 13.
        DrumPattern p;
        p.length[0] = 4;
        p.length[1] = 3;
        p.steps[0][0] = drumOn;
        p.steps[1][0] = drumOn;
        const auto h = run(p, 120.0, 0.25, 0.0, 12LL * 6000);
        int a = 0, b = 0;
        for (const auto& x : h)
        {
            (x.track == 0 ? a : b)++;
        }
        CHECK(a == 3 && b == 4);
        CHECK(h.front().at == 0 && h[1].at == 0);  // both at the start
    }
    {  // Velocities: on 0.8, accent 1, ghost 0.35.
        DrumPattern p;
        p.steps[0][0] = drumOn;
        p.steps[0][1] = drumAccent;
        p.steps[0][2] = drumGhost;
        const auto h = run(p, 120.0, 0.25, 0.0, 18000);
        CHECK(h.size() == 3 && h[0].velocity == 0.8f && h[1].velocity == 1.0f && h[2].velocity == 0.35f);
    }
    {  // Every sound: a hit sounds and has ended within 10 s (the gong rings longest); pan full left: only left.
        for (int s = 0; s < 18; ++s)
        {
            DrumVoice v;
            v.prepare(sr);
            DrumTrackSettings t;
            t.sound = static_cast<DrumSound>(s);
            v.hit(t, 1.0f);
            double e = 0;
            long long n = 0;
            while (v.sounding() && n < static_cast<long long>(10 * sr))
            {
                float l = 0, r = 0;
                v.process(l, r);
                e += double(l) * l;
                ++n;
            }
            const double rmsFirst = std::sqrt(e / std::max<long long>(n, 1));
            if (!(e > 1e-4 && !v.sounding()))
            {
                std::printf("  %s: energy %.6f, %lld samples, %s\n", drumSoundNames[static_cast<std::size_t>(s)], e, n,
                            v.sounding() ? "still sounding" : "ended");
            }
            CHECK(e > 1e-4 && !v.sounding());
            (void)rmsFirst;
        }
        DrumVoice v;
        v.prepare(sr);
        DrumTrackSettings t;
        t.sound = DrumSound::Snare;
        t.pan = -1.0;
        v.hit(t, 1.0f);
        double left = 0, right = 0;
        for (int i = 0; i < 4800; ++i)
        {
            float l = 0, r = 0;
            v.process(l, r);
            left += std::fabs(l);
            right += std::fabs(r);
        }
        CHECK(left > 0.1 && right < 1e-3 * left);
    }
    {  // General MIDI: 36 kick, 38 snare, 42 closed hat, 46 open hat, 56 cowbell; 60 bongo; 20 nothing.
        CHECK(gmDrum(36) == DrumSound::Kick && gmDrum(38) == DrumSound::Snare && gmDrum(42) == DrumSound::ClosedHat &&
              gmDrum(46) == DrumSound::OpenHat && gmDrum(56) == DrumSound::Cowbell && gmDrum(60) == DrumSound::Bongo &&
              !gmDrum(20));
    }
    {  // Text round trip, lengths kept; a line for one track leaves the others.
        DrumPattern p;
        p.length[0] = 12;
        p.steps[0][0] = drumAccent;
        p.steps[0][4] = drumOn;
        p.steps[0][11] = drumGhost;
        p.length[7] = 64;
        p.steps[7][63] = drumOn;
        const auto text = drumPatternText(p);
        CHECK(text.find("t1 = X...x......o\n") != std::string::npos);
        CHECK(parseDrumPattern(text) == p);
        const auto q = parseDrumPattern("t2 = x.x.\njunk line\n", p);
        CHECK(q.length[1] == 4 && q.steps[1][2] == drumOn && q.length[0] == 12 && q.steps[0][0] == drumAccent);
    }
    if (failures == 0)
    {
        std::printf("T-S5.39-drums: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
