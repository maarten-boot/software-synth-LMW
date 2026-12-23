// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.35-seq (unit): the step sequencer — step timing per rate and tempo, swing, gate length, tie (legato, the
// same note not played again), rests, accent velocity, transpose, length, a note-off for every note-on (also at Stop).
#include "dsp/Sequencer.h"
#include <cmath>
#include <cstdio>
#include <map>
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

struct Log
{
    std::vector<SeqEvent> e;
    long long at = 0;  // samples before this block
    std::vector<long long> onTimes, offTimes;

    void operator()(const SeqEvent& ev)
    {
        auto copy = ev;
        copy.offset = static_cast<int>(at + ev.offset);
        e.push_back(copy);
        if (ev.kind == SeqEvent::Kind::On)
        {
            onTimes.push_back(at + ev.offset);
        }
        if (ev.kind == SeqEvent::Kind::Off)
        {
            offTimes.push_back(at + ev.offset);
        }
    }
};

static Log run(Sequencer& q, const SeqSettings& s, long long samples, int transpose = 0, int block = 512)
{
    Log log;
    for (long long done = 0; done < samples; done += block)
    {
        const int n = static_cast<int>(std::min<long long>(block, samples - done));
        log.at = done;
        q.process(n, s, transpose, log);
    }
    return log;
}

static bool balanced(const Log& l)
{  // every note-on has its note-off, none twice
    std::map<int, int> held;
    for (const auto& ev : l.e)
    {
        if (ev.kind == SeqEvent::Kind::On)
        {
            if (held[ev.note]++ != 0)
            {
                return false;
            }
        }
        else if (ev.kind == SeqEvent::Kind::Off)
        {
            if (--held[ev.note] != 0)
            {
                return false;
            }
        }
    }
    for (const auto& [n, c] : held)
    {
        if (c != 0)
        {
            return false;
        }
    }
    return true;
}

int main()
{
    constexpr double sr = 48000.0;
    {  // 120 BPM, 1/16: a step every 0.125 s = 6000 samples; off after half a step.
        Sequencer q;
        q.prepare(sr);
        q.start();
        SeqSettings s;
        const auto l = run(q, s, 48000);
        CHECK(l.onTimes.size() == 8);
        for (std::size_t i = 0; i < l.onTimes.size(); ++i)
        {
            CHECK(l.onTimes[i] == static_cast<long long>(i) * 6000);
        }
        CHECK(l.offTimes.size() >= 7 && l.offTimes[0] == 3000);
        CHECK(l.e[0].velocity == seqVelocity && l.e[0].note == 48 && std::fabs(l.e[0].pitch - (-1.0f)) < 1e-6f);
    }
    {  // Each rate: the step length in samples at 120 BPM.
        const double beatSamples = 24000.0;
        for (int r = 0; r < 5; ++r)
        {
            Sequencer q;
            q.prepare(sr);
            q.start();
            SeqSettings s;
            s.rate = static_cast<SeqRate>(r);
            const auto l = run(q, s, 96000);
            const double expect = seqRateBeats[static_cast<std::size_t>(r)] * beatSamples;
            CHECK(l.onTimes.size() >= 3 && std::fabs(static_cast<double>(l.onTimes[1] - l.onTimes[0]) - expect) <= 1.0);
        }
    }
    {  // Swing 75 %: the second step of each pair at three quarters of the pair; 0 straight.
        Sequencer q;
        q.prepare(sr);
        q.start();
        SeqSettings s;
        s.swing = 0.75;
        const auto l = run(q, s, 24000);
        CHECK(l.onTimes.size() >= 4 && std::llabs(l.onTimes[1] - 9000) <= 1 && std::llabs(l.onTimes[2] - 12000) <= 1);
        Sequencer q2;
        q2.prepare(sr);
        q2.start();
        s.swing = 0.5;  // 50 %: a triplet feel (2/3 of the pair)
        const auto l2 = run(q2, s, 24000);
        CHECK(std::llabs(l2.onTimes[1] - 8000) <= 1);
    }
    {  // Gate length 100 %: the note-off with the next step's note-on; 10 %: after 600 samples.
        Sequencer q;
        q.prepare(sr);
        q.start();
        SeqSettings s;
        s.gateLength = 0.1;
        const auto l = run(q, s, 12000);
        CHECK(!l.offTimes.empty() && std::llabs(l.offTimes[0] - 600) <= 1);
    }
    {  // Tie: step 1 Tie on C3, step 2 On on C3 -> one note-on (held), released after step 2's gate; tie into another
        // note: the new note-on first, then the old note-off, at the same sample (legato).
        Sequencer q;
        q.prepare(sr);
        q.start();
        SeqSettings s;
        s.length = 4;
        s.steps[0] = {48, SeqGate::Tie, false};
        s.steps[1] = {48, SeqGate::On, false};
        s.steps[2] = {50, SeqGate::Tie, false};
        s.steps[3] = {52, SeqGate::Off, false};
        const auto l = run(q, s, 24000);
        CHECK(l.onTimes.size() == 2 && l.onTimes[0] == 0 && l.onTimes[1] == 12000);
        CHECK(l.offTimes.size() == 2 && l.offTimes[0] == 9000 &&
              l.offTimes[1] == 18000);  // C3 after step 2's gate; D3 at the rest
        CHECK(balanced(l));
        s.steps[3] = {52, SeqGate::On, true};  // tie into E3 (accented)
        Sequencer q2;
        q2.prepare(sr);
        q2.start();
        const auto l2 = run(q2, s, 24000);
        bool legato = false;
        for (std::size_t i = 0; i + 1 < l2.e.size(); ++i)
        {
            if (l2.e[i].kind == SeqEvent::Kind::On && l2.e[i].note == 52 && l2.e[i + 1].kind == SeqEvent::Kind::Off &&
                l2.e[i + 1].note == 50 && l2.e[i].offset == l2.e[i + 1].offset && l2.e[i].velocity == seqAccentVelocity)
            {
                legato = true;
            }
        }
        CHECK(legato);
    }
    {  // Transpose, length, and Stop releasing the sounding note.
        Sequencer q;
        q.prepare(sr);
        q.start();
        SeqSettings s;
        s.length = 2;
        s.gateLength = 1.0;
        s.steps[0] = {60, SeqGate::On, false};
        s.steps[1] = {67, SeqGate::On, false};
        s.steps[2] = {72, SeqGate::On, false};  // beyond the length: never played
        auto l = run(q, s, 30000, 5);
        bool beyond = false;
        for (const auto& ev : l.e)
        {
            if (ev.kind == SeqEvent::Kind::On && ev.note == 77)
            {
                beyond = true;
            }
        }
        CHECK(!beyond && l.e[0].note == 65 && q.step() == 0);
        q.stop(10, l);
        CHECK(!q.running() && q.step() == -1 && balanced(l) && l.e.back().kind == SeqEvent::Kind::Off);
    }
    {  // A tempo change takes effect at once: 120 then 60 BPM.
        Sequencer q;
        q.prepare(sr);
        q.start();
        SeqSettings s;
        auto l = run(q, s, 6000);  // one step at 120
        s.bpm = 60.0;
        Log l2;
        l2.at = 6000;
        q.process(24000, s, 0, l2);
        CHECK(l2.onTimes.size() == 2 && l2.onTimes[0] == 6000 && l2.onTimes[1] == 18000);  // a step = 12000 samples now
    }
    {  // Humanize: 0 exact (above); at 100 % every step 0 .. 15 ms (720 samples) late, never early, not all the same;
        // the velocity within +-15 %; every note still released.
        Sequencer q;
        q.prepare(sr);
        q.setSeed(12345);
        q.start();
        SeqSettings s;
        s.humanize = 1.0;
        auto l = run(q, s, 96000);
        bool inRange = true, differ = false, velInRange = true, velDiffer = false;
        for (std::size_t i = 0; i < l.onTimes.size(); ++i)
        {
            const long long late = l.onTimes[i] - static_cast<long long>(i) * 6000;
            if (late < 0 || late > 720)
            {
                inRange = false;
            }
            if (i > 0 && late != l.onTimes[0])
            {
                differ = true;
            }
        }
        for (const auto& ev : l.e)
        {
            if (ev.kind == SeqEvent::Kind::On)
            {
                if (ev.velocity < seqVelocity * 0.85f - 1e-6f || ev.velocity > seqVelocity * 1.15f + 1e-6f)
                {
                    velInRange = false;
                }
                if (std::fabs(ev.velocity - seqVelocity) > 1e-4f)
                {
                    velDiffer = true;
                }
            }
        }
        std::printf("humanize: %zu notes, first late by %lld samples\n", l.onTimes.size(),
                    l.onTimes.empty() ? -1 : l.onTimes[0]);
        CHECK(l.onTimes.size() == 16 && inRange && differ && velInRange && velDiffer);
        q.stop(0, l);
        CHECK(balanced(l));
        s.humanize = 0.5;  // half: at most 7.5 ms
        Sequencer q2;
        q2.prepare(sr);
        q2.setSeed(99);
        q2.start();
        const auto l2 = run(q2, s, 96000);
        for (std::size_t i = 0; i < l2.onTimes.size(); ++i)
        {
            CHECK(l2.onTimes[i] - static_cast<long long>(i) * 6000 <= 360);
        }
    }
    {  // T-S5.36-seq2: Chain — SEQ 1 (16 steps) then SEQ 2 (12 steps) as one 28-step pattern, parts on the events; the
        // loop comes back to SEQ 1's step 1; every note released at Stop.
        Sequencer q;
        q.prepare(sr);
        q.start();
        SeqSettings s;
        s.length = 28;
        s.gateLength = 0.5;
        for (int k = 0; k < 28; ++k)
        {
            s.steps[static_cast<std::size_t>(k)] = {k < 16 ? 48 : 60, SeqGate::On, false, k < 16 ? 0 : 1};
        }
        auto l = run(q, s, 6000LL * 30);  // 30 steps: 28, then 2 again
        std::vector<int> parts;
        for (const auto& ev : l.e)
        {
            if (ev.kind == SeqEvent::Kind::On)
            {
                parts.push_back(ev.part);
            }
        }
        CHECK(parts.size() == 30);
        bool order = parts.size() == 30;
        for (std::size_t i = 0; i < parts.size() && order; ++i)
        {
            order = parts[i] == ((i % 28) < 16 ? 0 : 1);
        }
        CHECK(order);
        bool offParts = true;  // a note-off carries its note's part
        for (const auto& ev : l.e)
        {
            if (ev.kind == SeqEvent::Kind::Off && ev.part != (ev.note == 60 ? 1 : 0))
            {
                offParts = false;
            }
        }
        CHECK(offParts);
        q.stop(0, l);
        CHECK(balanced(l));
    }
    {  // T-S5.36-seq2: side by side on one clock — SEQ 1 at 1/16, SEQ 2 at 1/8: in 1 s 8 and 4 notes, SEQ 2's on SEQ
       // 1's
        // even steps; both released at Stop.
        Sequencer a, b;
        a.prepare(sr);
        b.prepare(sr);
        a.start();
        b.start();
        SeqSettings s1, s2;
        s2.rate = SeqRate::Eighth;
        for (auto& st : s2.steps)
        {
            st.part = 1;
        }
        auto la = run(a, s1, 48000), lb = run(b, s2, 48000);
        CHECK(la.onTimes.size() == 8 && lb.onTimes.size() == 4);
        for (std::size_t i = 0; i < lb.onTimes.size(); ++i)
        {
            CHECK(lb.onTimes[i] == la.onTimes[2 * i]);
        }
        a.stop(0, la);
        b.stop(0, lb);
        CHECK(balanced(la) && balanced(lb));
    }
    if (failures == 0)
    {
        std::printf("T-S5.35-seq: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
