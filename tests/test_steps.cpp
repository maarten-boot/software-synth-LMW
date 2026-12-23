// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.49-steps: STEPS (src/dsp/Steps.h) — pattern text round trip, uneven / dotted / triplet timing, gate, tie,
// velocity, chords, CV, polymeter loops, swing, transpose, a note-off for every note-on (also at Stop).
// T-S5.49-rec (Phase 103): the step recorder (chords, at most 4 notes, velocity), insert / erase, the built-in presets.
// T-S5.49-live (Phase 104): nearest step, replace then chord per pass, rest → note, erase, polymeter, skip / erase in
// the player.
#include "dsp/Steps.h"
#include "app/StepsPresets.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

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

using namespace lmw::dsp;

namespace
{
constexpr double sr = 48000.0, bpm = 120.0;
constexpr double perSample = bpm / 60.0 / sr;  // beats per sample: 1 beat = 24000 samples

struct Hit
{
    long long at;
    SeqEvent e;
};

// Runs one track for `beats` beats in blocks of 64 samples; the events with their absolute sample.
std::vector<Hit> run(const StepsTrack& tr, double beats, StepsTrackSettings s = {}, bool stopAtEnd = true)
{
    StepsTrackPlayer p;
    p.setTrack(0);
    p.start();
    std::vector<Hit> out;
    const long long total = static_cast<long long>(std::llround(beats / perSample));
    long long at = 0;
    while (at < total)
    {
        const int n = static_cast<int>(std::min<long long>(64, total - at));
        p.process(n, static_cast<double>(at) * perSample, perSample, tr, s,
                  [&](const SeqEvent& e)
                  {
                      out.push_back({at + e.offset, e});
                  });
        at += n;
    }
    if (stopAtEnd)
    {
        p.stop(0,
               [&](const SeqEvent& e)
               {
                   out.push_back({at, e});
               });
    }
    return out;
}

StepsTrack track(const char* text)
{
    const auto p = stepsParsePattern(std::string("t1 = ") + text, StepsPattern{});
    CHECK(p.has_value());
    return p ? p->tracks[0] : StepsTrack{};
}

std::vector<Hit> only(const std::vector<Hit>& h, SeqEvent::Kind k)
{
    std::vector<Hit> o;
    for (const auto& x : h)
    {
        if (x.e.kind == k)
        {
            o.push_back(x);
        }
    }
    return o;
}

bool balanced(const std::vector<Hit>& h)
{  // every note-on has its note-off, none twice
    std::map<int, int> open;
    for (const auto& x : h)
    {
        if (x.e.kind == SeqEvent::Kind::On)
        {
            ++open[x.e.note];
        }
        if (x.e.kind == SeqEvent::Kind::Off && --open[x.e.note] < 0)
        {
            return false;
        }
    }
    for (const auto& [n, c] : open)
    {
        if (c != 0)
        {
            return false;
        }
    }
    return true;
}
}  // namespace

int main()
{
    // Text: notes, chords, rests, durations, marks; round trip; errors.
    {
        const auto p = stepsParsePattern("t1 = C4/8@100 E4+G4/16 -/16\nt3 = Bb2/4.@90~ C#5/8t%25^0.5\n# comment\n",
                                         StepsPattern{});
        CHECK(p.has_value());
        CHECK(p->tracks[0].length == 3 && p->tracks[1].length == 0 && p->tracks[2].length == 2);
        CHECK(p->tracks[0].steps[1].notes[0] == 64 && p->tracks[0].steps[1].notes[1] == 67 &&
              p->tracks[0].steps[2].rest());
        CHECK(p->tracks[2].steps[0].notes[0] == 46 && p->tracks[2].steps[0].tie &&
              p->tracks[2].steps[0].velocity == 90);
        CHECK(std::fabs(p->tracks[2].steps[0].beats() - 1.5) < 1e-12 &&
              std::fabs(p->tracks[2].steps[1].beats() - 1.0 / 3.0) < 1e-12);
        CHECK(p->tracks[2].steps[1].gate == 25 && p->tracks[2].steps[1].cv == 0.5f);
        const auto text = stepsPatternText(*p);
        CHECK(text == "t1 = C4/8 E4+G4/16 -/16\nt2 =\nt3 = A#2/4.@90~ C#5/8t%25^0.5\nt4 =\n");
        CHECK(stepsParsePattern(text, StepsPattern{}) == p);
        // only the lines given change; "t1 =" empties a track
        const auto q = stepsParsePattern("t1 =", *p);
        CHECK(q && q->tracks[0].length == 0 && q->tracks[2] == p->tracks[2]);
        std::string why;
        CHECK(!stepsParsePattern("t5 = C4/8", {}, &why) && why.find("t1 to t4") != std::string::npos);
        CHECK(!stepsParsePattern("t1 = C4/7", {}, &why) && why.find("duration") != std::string::npos);
        CHECK(!stepsParsePattern("t1 = H4/8", {}, &why) && why.find("note") != std::string::npos);
        CHECK(!stepsParsePattern("t1 = C9/8", {}, &why));
        CHECK(!stepsParsePattern("t1 = C4+D4+E4+F4+G4/8", {}, &why) && why.find("4 notes") != std::string::npos);
        CHECK(!stepsParsePattern("t1 = C4/8@0", {}, &why) && !stepsParsePattern("t1 = C4/8%101", {}, &why));
        CHECK(!stepsParsePattern("t1 = C4/8^2", {}, &why) && !stepsParsePattern("t1 = C4", {}, &why));
        std::string many = "t2 =";
        for (int i = 0; i < 65; ++i)
        {
            many += " C4/32";
        }
        CHECK(!stepsParsePattern(many, {}, &why) && why.find("64") != std::string::npos);
        CHECK(stepsParseNote("C0") == 12 && stepsParseNote("c8") == 108 && stepsParseNote("Eb3") == 51 &&
              !stepsParseNote("B8"));
    }
    // Uneven durations: C4/4 D4/8 E4/8. (dotted) F4/16t — starts at 0, 1, 1.5, 2.25 beats; loop 2.25 + 1/6.
    {
        const auto tr = track("C4/4 D4/8 E4/8. F4/16t");
        const auto h = run(tr, 2.0 * (2.25 + 1.0 / 6.0));
        const auto ons = only(h, SeqEvent::Kind::On);
        CHECK(ons.size() == 8);
        const double starts[] = {0.0, 1.0, 1.5, 2.25};
        const double loop = 2.25 + 1.0 / 6.0;
        for (std::size_t k = 0; k < ons.size() && k < 8; ++k)
        {
            const double want = (k >= 4 ? loop : 0.0) + starts[k % 4];
            CHECK(std::llabs(ons[k].at - std::llround(want / perSample)) <= 1);
        }
        CHECK(ons[0].e.note == 60 && ons[3].e.note == 65 && ons[4].e.note == 60);
        // gate 50 %: C4's off half way through its quarter
        const auto offs = only(h, SeqEvent::Kind::Off);
        CHECK(!offs.empty() && std::llabs(offs[0].at - std::llround(0.5 / perSample)) <= 1);
        CHECK(balanced(h));
    }
    // Velocity, gate %, gate scale, CV and the outputs carried by the events.
    {
        const auto tr = track("C4/4@64%25^0.75 -/4^0.2");
        auto h = run(tr, 2.0);
        const auto ons = only(h, SeqEvent::Kind::On);
        CHECK(ons.size() == 1 && std::fabs(ons[0].e.velocity - 64.0f / 127.0f) < 1e-6f && ons[0].e.gate == 1.0f);
        CHECK(ons[0].e.accent == ons[0].e.velocity && ons[0].e.cv == 0.75f && ons[0].e.part == stepsPartFirst);
        CHECK(ons[0].e.pitch == 0.0f);
        const auto offs = only(h, SeqEvent::Kind::Off);
        CHECK(offs.size() == 1 && std::llabs(offs[0].at - std::llround(0.25 / perSample)) <= 1 &&
              offs[0].e.gate == 0.0f);
        const auto cvs = only(h, SeqEvent::Kind::Cv);
        CHECK(cvs.size() == 1 && cvs[0].e.cv == 0.2f && std::llabs(cvs[0].at - std::llround(1.0 / perSample)) <= 1);
        StepsTrackSettings half;
        half.gateScale = 0.5;
        h = run(tr, 1.0, half);
        CHECK(std::llabs(only(h, SeqEvent::Kind::Off)[0].at - std::llround(0.125 / perSample)) <= 1);
    }
    // Tie: held into the next step; the same note tied is not played again; a rest ends it.
    {
        const auto h = run(track("C4/8~ C4/8~ E4/8 -/8"), 2.0, {}, false);
        const auto ons = only(h, SeqEvent::Kind::On), offs = only(h, SeqEvent::Kind::Off);
        CHECK(ons.size() == 2);  // C4 (tied twice), E4
        CHECK(ons[0].e.note == 60 && ons[1].e.note == 64);
        // C4 sounds until E4 starts at 1.0 beat (legato: E4 on before C4 off at the same sample)
        CHECK(offs[0].e.note == 60 && offs[0].at == ons[1].at);
        bool onFirst = false;
        for (std::size_t k = 0; k + 1 < h.size(); ++k)
        {
            if (h[k].e.kind == SeqEvent::Kind::On && h[k].e.note == 64 && h[k + 1].e.kind == SeqEvent::Kind::Off &&
                h[k + 1].e.note == 60)
            {
                onFirst = true;
            }
        }
        CHECK(onFirst);
    }
    // The same note again without a tie at gate 100 %: off first, then on.
    {
        const auto h = run(track("C4/8%100 C4/8%100"), 0.75);
        CHECK(h.size() >= 3 && h[0].e.kind == SeqEvent::Kind::On && h[1].e.kind == SeqEvent::Kind::Off &&
              h[2].e.kind == SeqEvent::Kind::On);
        CHECK(h[1].at == h[2].at && balanced(h));
    }
    // Chords: all notes on at once, off together; pitch = the lowest; a tied chord into a changed chord keeps the
    // shared note.
    {
        auto h = run(track("G4+C4+E4/4"), 1.0);
        auto ons = only(h, SeqEvent::Kind::On);
        CHECK(ons.size() == 3 && ons[0].at == ons[2].at && ons[0].e.pitch == 0.0f);
        CHECK(only(h, SeqEvent::Kind::Off).size() == 3 && balanced(h));
        h = run(track("C4+E4/4~ C4+G4/4"), 2.0);
        ons = only(h, SeqEvent::Kind::On);
        CHECK(ons.size() == 3 && ons[2].e.note == 67);  // C4 held, G4 new, E4 off
        CHECK(balanced(h));
    }
    // Polymeter: a 3-step and a 4-step track of 1/16 meet again after 12 steps (3 beats).
    {
        const auto three = only(run(track("C4/16 D4/16 E4/16"), 3.0), SeqEvent::Kind::On);
        const auto four = only(run(track("C3/16 D3/16 E3/16 F3/16"), 3.0), SeqEvent::Kind::On);
        CHECK(three.size() == 12 && four.size() == 12);
        CHECK(three[0].e.note == 60 && three[3].e.note == 60 && four[4].e.note == 48);
        CHECK(three[11].e.note == 64 && four[11].e.note == 53);
    }
    // Swing: the second 1/16 of each 1/8 later by swing / 6 beats; transpose.
    {
        StepsTrackSettings s;
        s.swing = 0.6;
        s.transpose = 12;
        const auto ons = only(run(track("C4/16 D4/16"), 1.0, s), SeqEvent::Kind::On);
        CHECK(ons.size() == 4 && ons[0].e.note == 72 && ons[1].e.note == 74);
        CHECK(std::llabs(ons[1].at - std::llround((0.25 + 0.1) / perSample)) <= 1);
        CHECK(std::llabs(ons[2].at - std::llround(0.5 / perSample)) <= 1);
    }
    // Stop releases what sounds; an empty track plays nothing; a jump back (host relocate) starts the step again.
    {
        StepsTrackPlayer p;
        p.start();
        const auto tr = track("C4+E4/1~");
        std::vector<SeqEvent> ev;
        p.process(256, 0.0, perSample, tr, {},
                  [&](const SeqEvent& e)
                  {
                      ev.push_back(e);
                  });
        CHECK(ev.size() == 2 && p.gateOut() == 1.0f && p.step() == 0);
        p.stop(5,
               [&](const SeqEvent& e)
               {
                   ev.push_back(e);
               });
        CHECK(ev.size() == 4 && ev[2].kind == SeqEvent::Kind::Off && ev[3].offset == 5 && p.gateOut() == 0.0f &&
              p.step() == -1);
        ev.clear();
        p.start();
        p.process(256, 0.0, perSample, StepsTrack{}, {},
                  [&](const SeqEvent& e)
                  {
                      ev.push_back(e);
                  });
        CHECK(ev.empty());
    }
    // T-S5.49-rec: a key alone; a chord written only when all keys are up (played order, the loudest velocity);
    // at most 4 notes; a key pressed twice counts once; keys outside C0 .. C8 and unknown offs ignored.
    {
        StepsRecorder r;
        r.on(60, 90);
        CHECK(r.busy());
        auto st = r.off(60);
        CHECK(st && st->notes[0] == 60 && st->notes[1] == -1 && st->velocity == 90 && !r.busy());
        r.on(67, 80);
        r.on(64, 120);
        CHECK(!r.off(67));
        r.on(67, 30);  // pressed again while E4 is held: one note
        CHECK(!r.off(64));
        st = r.off(67);
        CHECK(st && st->notes[0] == 67 && st->notes[1] == 64 && st->notes[2] == -1 && st->velocity == 120);
        for (int n : {48, 52, 55, 59, 62})
        {
            r.on(n, 100);
        }
        for (int n : {48, 52, 55, 59})
        {
            CHECK(!r.off(n));
        }
        st = r.off(62);
        CHECK(st && st->notes[0] == 48 && st->notes[3] == 59);
        r.on(5, 100);  // below C0
        CHECK(!r.busy() && !r.off(5) && !r.off(70));
        r.on(60, 100);
        r.reset();
        CHECK(!r.busy() && !r.off(60));
    }
    {
        auto tr = track("C4/8 D4/8");
        StepsStep e;
        e.notes = {64, -1, -1, -1};
        CHECK(stepsInsert(tr, 1, e) && stepsTrackText(tr) == " C4/8 E4/16 D4/8");
        CHECK(stepsInsert(tr, 0, e) && stepsInsert(tr, tr.length, e) && tr.length == 5);
        CHECK(!stepsInsert(tr, 7, e) && !stepsInsert(tr, -1, e));
        CHECK(stepsErase(tr, 0) && stepsErase(tr, 3) && stepsTrackText(tr) == " C4/8 E4/16 D4/8");
        CHECK(!stepsErase(tr, 3) && !stepsErase(tr, -1));
        StepsTrack full;
        while (stepsInsert(full, full.length, e))
        {
        }
        CHECK(full.length == stepsMaxSteps && !stepsInsert(full, 0, e));
    }
    // T-S5.49-rec: every built-in preset parses, names at least one track, and plays with a note-off for every note-on.
    {
        const auto& list = lmw::stepspresets::builtIn();
        CHECK(list.size() == 6);
        for (const auto& pr : list)
        {
            std::string why;
            const auto p = stepsParsePattern(pr.pattern, StepsPattern{}, &why);
            if (!p)
            {
                std::printf("preset %s: %s\n", pr.name.c_str(), why.c_str());
            }
            CHECK(p && !p->empty());
            if (p)
            {
                for (const auto& tr : p->tracks)
                {
                    if (tr.length > 0)
                    {
                        CHECK(balanced(run(tr, 8.0)));
                    }
                }
            }
            CHECK(pr.swing >= 0.0 && pr.swing <= 0.75 && pr.gateScale >= 0.1 && pr.gateScale <= 1.0);
        }
        const auto poly = stepsParsePattern(list[1].pattern, StepsPattern{});
        CHECK(poly && poly->tracks[0].totalBeats() == 1.5 && poly->tracks[1].totalBeats() == 2.0);  // 3 : 4
    }
    // T-S5.49-live (Phase 104): the nearest step start; ids per pass (polymeter: each track its own length).
    {
        const auto tr = track("C4/8 D4/4 E4/8");  // starts 0, 0.5, 1.5; total 2 beats
        auto at = [&](double b)
        {
            return stepsNearestStep(tr, b);
        };
        CHECK(at(0.0).step == 0 && at(0.0).id == 0);
        CHECK(at(0.24).step == 0 && at(0.26).step == 1);            // half of a 1/8 = 0.25
        CHECK(at(0.99).step == 1 && at(1.01).step == 2);            // half of a 1/4 = 0.5
        CHECK(at(1.76).step == 0 && at(1.76).id == stepsMaxSteps);  // past the last half: step 1 of the next pass
        CHECK(at(2.1).step == 0 && at(2.1).id == stepsMaxSteps && at(2.6).id == stepsMaxSteps + 1);
        CHECK(at(-0.1).step == -1 && stepsNearestStep(StepsTrack{}, 1.0).step == -1);
        const auto three = track("C4/8 C4/8 C4/8");  // 1.5 beats against 2: own loops
        CHECK(stepsNearestStep(three, 1.6).step == 0 && stepsNearestStep(three, 1.6).id == stepsMaxSteps);
        CHECK(stepsNearestStep(tr, 1.6).step == 2 && stepsNearestStep(tr, 1.6).id == 2);
    }
    // the live recorder: replace on a new pass, a chord in the same pass, a rest becomes a note step, erase.
    {
        auto tr = track("C4/8@90 -/8~ E4+G4/8");
        StepsLiveRecorder r;
        CHECK(r.on(tr, {0, 0}, 62, 80) && stepsTrackText(tr) == " D4/8@80 -/8~ E4+G4/8");
        CHECK(r.on(tr, {0, 0}, 65, 100) && stepsTrackText(tr) == " D4+F4/8 -/8~ E4+G4/8");  // same pass: chord, loudest
        CHECK(!r.on(tr, {0, 0}, 65, 50));  // already there, softer: no change
        CHECK(r.on(tr, {0, stepsMaxSteps}, 67, 70) &&
              stepsTrackText(tr) == " G4/8@70 -/8~ E4+G4/8");  // next pass: replace
        CHECK(r.on(tr, {1, 1}, 48, 100) &&
              stepsTrackText(tr) == " G4/8@70 C3/8~ E4+G4/8");  // rest → note, gate / tie kept
        for (int n : {50, 52, 53, 55})
        {
            r.on(tr, {1, 1}, n, 100);  // at most 4 notes
        }
        CHECK(stepsTrackText(tr) == " G4/8@70 C3+D3+E3+F3/8~ E4+G4/8");
        CHECK(!r.on(tr, {3, 3}, 60, 100) && !r.on(tr, {0, 2 * stepsMaxSteps}, 5, 100));  // past the end, below C0
        CHECK(r.erase(tr, 1) && !tr.steps[1].tie && tr.steps[1].rest());
        CHECK(!r.erase(tr, 1) && !r.erase(tr, 3));
        CHECK(r.on(tr, {1, 1}, 60, 100) && tr.steps[1].notes[0] == 60 &&
              tr.steps[1].notes[1] == -1);                                  // after erase: replace again
        CHECK(tr.length == 3 && std::fabs(tr.totalBeats() - 1.5) < 1e-12);  // the grid is unchanged
    }
    // the player: a skipped pass plays the step as a rest, the next pass plays it; erasing lists the steps passed.
    {
        const auto tr = track("C4/4 D4/4");  // 1 beat each, total 2
        StepsTrackPlayer p;
        p.setTrack(0);
        p.start();
        std::vector<Hit> out;
        long long at = 0;
        const auto blocks = [&](double beats)
        {
            const long long end = at + std::llround(beats / perSample);
            while (at < end)
            {
                const int n = static_cast<int>(std::min<long long>(64, end - at));
                p.process(n, static_cast<double>(at) * perSample, perSample, tr, {},
                          [&](const SeqEvent& e)
                          {
                              out.push_back({at + e.offset, e});
                          });
                at += n;
            }
        };
        blocks(0.6);
        CHECK(p.currentId() == 0);
        p.skip(1);    // step 2 on this pass: silent
        blocks(2.0);  // to beat 2.6: step 1 again (id 64)
        auto ons = only(out, SeqEvent::Kind::On);
        CHECK(ons.size() == 2 && ons[0].e.note == 60 && ons[1].e.note == 60 && ons[1].at == 48000);
        blocks(1.0);  // step 2 of the next pass plays
        ons = only(out, SeqEvent::Kind::On);
        CHECK(ons.size() == 3 && ons[2].e.note == 62);
        p.setErasing(true);
        blocks(2.0);  // steps 1 and 2 passed: silent, listed
        p.setErasing(false);
        CHECK(only(out, SeqEvent::Kind::On).size() == 3 && p.erasedCount == 2 && p.erased[0] == 0 && p.erased[1] == 1);
        p.stop(0,
               [&](const SeqEvent& e)
               {
                   out.push_back({at, e});
               });
        CHECK(balanced(out));
    }
    std::printf("%s (%d failures)\n", failures == 0 ? "T-S5.49-steps: all passed" : "T-S5.49-steps: FAILED", failures);
    return failures == 0 ? 0 : 1;
}
