// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.45-record (unit): PLAYER records — controllers and bend read from a file and played as Record Normal (sustain)
// or All (also mod wheel and bend), released at Stop; a take from recorded events; a .mid written and read back the
// same; quantise; overdub merge; the take clock (armed, count-in) and the click; the recovery file (whole after a
// cut-off write, found when its program is gone).
#include "dsp/MidiFile.h"
#include "ui/Recovery.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <random>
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

static MidiNote note(double t, bool on, int n, int ch = 1, float v = 0.8f)
{
    return {t, on, static_cast<std::uint8_t>(n), static_cast<std::uint8_t>(ch), on ? v : 0.0f};
}

static MidiNote control(double t, int cc, float v, int ch = 1)
{
    return {t, false, static_cast<std::uint8_t>(cc), static_cast<std::uint8_t>(ch), v, MidiNote::Control};
}

static MidiNote bend(double t, float v, int ch = 1)
{
    return {t, false, 0, static_cast<std::uint8_t>(ch), v, MidiNote::Bend};
}

struct Log
{
    std::vector<PlayerEvent> e;

    void operator()(const PlayerEvent& p)
    {
        e.push_back(p);
    }

    int count(int kind, int number = -1) const
    {
        int c = 0;
        for (const auto& p : e)
        {
            if (p.kind == kind && (number < 0 || p.note == number))
            {
                ++c;
            }
        }
        return c;
    }
};

int main()
{
    constexpr double sr = 48000.0;
    // A take: C4 with the pedal, a bend, the mod wheel, a volume controller, E4; built unsorted, with an off without
    // an on and G4 still held at the end.
    std::vector<MidiNote> rec{note(0.5, false, 60), note(0.0, true, 60),    control(0.1, 64, 1.0f),
                              bend(0.2, 0.5f),      control(0.25, 1, 0.4f), control(0.3, 7, 0.9f),
                              note(0.6, true, 64),  note(0.9, false, 64),   control(1.0, 64, 0.0f),
                              bend(1.0, 0.0f),      note(0.7, false, 72),   note(1.2, true, 67)};
    const auto take = songFromEvents(rec, 1.5);
    CHECK(take.notes == 3 && take.maxAtOnce == 1 && take.tracks == 1);
    CHECK(std::fabs(take.length - 1.5) < 1e-9);
    {
        bool sorted = true;
        for (std::size_t i = 1; i < take.events.size(); ++i)
        {
            sorted = sorted && take.events[i - 1].time <= take.events[i].time;
        }
        CHECK(sorted);
        int offs = 0;
        for (const auto& e : take.events)
        {
            if (e.kind == MidiNote::Note && !e.on)
            {
                ++offs;
            }
        }
        CHECK(offs == 3);  // 72's lone off dropped, G4 ended at 1.5
        CHECK(!take.events.back().on && take.events.back().note == 67 &&
              std::fabs(take.events.back().time - 1.5) < 1e-9);
    }

    // Written and read back: the same events (times to a tick, 480 a quarter at 120 BPM = 1/960 s).
    const auto bytes = writeMidiFile(take, 120.0);
    std::string error;
    const auto back = readMidiFile(bytes, &error);
    CHECK(back.has_value());
    if (back)
    {
        CHECK(back->format == 0 && back->tracks == 1 && back->notes == take.notes);
        CHECK(back->events.size() == take.events.size());
        for (std::size_t i = 0; i < std::min(back->events.size(), take.events.size()); ++i)
        {
            const auto& a = back->events[i];
            const auto& b = take.events[i];
            const bool same = a.kind == b.kind && a.on == b.on && a.note == b.note && a.channel == b.channel &&
                              std::fabs(a.time - b.time) < 1.0 / 900.0 &&
                              std::fabs(a.velocity - b.velocity) < 1.0f / 100.0f;
            CHECK(same);
            if (!same)
            {
                std::printf("  event %zu: kind %d/%d note %d/%d t %.4f/%.4f v %.3f/%.3f\n", i, a.kind, b.kind, a.note,
                            b.note, a.time, b.time, static_cast<double>(a.velocity), static_cast<double>(b.velocity));
            }
        }
    }
    {  // another tempo: the times stay
        const auto at90 = readMidiFile(writeMidiFile(take, 90.0));
        CHECK(at90 && std::fabs(at90->length - 1.5) < 1e-3);
    }

    // Playback: Normal plays the pedal only; All also the mod wheel and bend; never controller 7. Stop releases the
    // pedal and the bend.
    for (int all = 0; all < 2; ++all)
    {
        MidiPlayer p;
        p.prepare(sr);
        p.setAllEvents(all == 1);
        p.play();
        Log l;
        for (int b = 0; b < 30; ++b)
        {
            p.process(&take, 1000, 1.0, 0, false, l);  // 0.625 s: pedal down, bend 0.5
        }
        CHECK(l.count(MidiNote::Control, 64) == 1);
        CHECK(l.count(MidiNote::Control, 1) == (all ? 1 : 0));
        CHECK(l.count(MidiNote::Control, 7) == 0);
        CHECK(l.count(MidiNote::Bend) == (all ? 1 : 0));
        Log s;
        p.stop(&take, 0, s);
        CHECK(s.count(MidiNote::Control, 64) == 1 && s.e.back().kind == (all ? MidiNote::Bend : MidiNote::Control));
        CHECK(s.count(MidiNote::Bend) == (all ? 1 : 0));
    }

    // Quantise 1/16 at 120 BPM (a step of 0.125 s): an on at 0.13 to 0.125, its off 0.40 to 0.395; controllers stay.
    {
        const auto q = quantise(songFromEvents({note(0.13, true, 60), note(0.40, false, 60), control(0.2, 64, 1.0f),
                                                note(0.30, true, 62), note(0.31, false, 62)},
                                               0.5),
                                120.0, 16);
        CHECK(q.events.size() == 5);
        for (const auto& e : q.events)
        {
            if (e.kind == MidiNote::Control)
            {
                CHECK(std::fabs(e.time - 0.2) < 1e-9);
            }
            else if (e.note == 60)
            {
                CHECK(std::fabs(e.time - (e.on ? 0.125 : 0.395)) < 1e-9);
            }
            else
            {
                CHECK(std::fabs(e.time - (e.on ? 0.25 : 0.26)) < 1e-9);
            }
        }
        const auto q8 = quantise(songFromEvents({note(0.13, true, 60), note(0.2, false, 60)}, 0.5), 120.0, 8);
        CHECK(std::fabs(q8.events[0].time - 0.25) < 1e-9);  // 1/8 = 0.25 s: 0.13 rounds up
    }

    // Overdub: the old take and the new events together, in time order.
    {
        const auto m = mergeTake(take, {note(0.05, true, 48), note(0.4, false, 48), note(2.0, true, 50)}, 2.5);
        CHECK(m.notes == take.notes + 2 && std::fabs(m.length - 2.5) < 1e-9);
        bool found48 = false;
        for (const auto& e : m.events)
        {
            if (e.on && e.note == 48)
            {
                found48 = std::fabs(e.time - 0.05) < 1e-9;
            }
        }
        CHECK(found48);
    }

    // The take clock: Armed — the first event is time 0, later ones after it; nothing while Off.
    {
        TakeClock c;
        c.prepare(sr);
        double t = -1.0;
        CHECK(!c.eventTime(0, t));
        c.arm(false, 120.0, false);
        CHECK(c.state() == TakeClock::State::Armed);
        c.beginBlock(480);
        c.endBlock(480, true);  // no event: still armed, no time
        CHECK(c.state() == TakeClock::State::Armed && c.time() == 0.0);
        c.beginBlock(480);
        CHECK(c.eventTime(100, t) && t == 0.0 && c.state() == TakeClock::State::Recording);
        CHECK(c.eventTime(340, t) && std::fabs(t - 240.0 / sr) < 1e-12);
        c.endBlock(480, true);
        c.beginBlock(480);
        CHECK(c.eventTime(0, t) && std::fabs(t - 380.0 / sr) < 1e-12);
        c.endBlock(480, false);  // the host stopped: the time waits
        CHECK(std::fabs(c.time() - 380.0 / sr) < 1e-12);
        c.stop();
        CHECK(!c.eventTime(0, t));
        // Count-in at 120 BPM: a bar of 2 s, events ignored, then Recording from 0.
        c.arm(true, 120.0, false);
        int blocks = 0;
        while (c.state() == TakeClock::State::CountIn && blocks < 1000)
        {
            c.beginBlock(480);
            if (c.state() == TakeClock::State::CountIn)
            {
                CHECK(!c.eventTime(10, t));
            }
            else
            {
                break;
            }
            c.endBlock(480, true);
            ++blocks;
        }
        CHECK(blocks == 199);  // 200 blocks of 10 ms = 2 s, the last starts it
        CHECK(c.eventTime(479, t) && t < 1e-3);
        // Overdub: at once, at the player's position.
        c.arm(false, 120.0, true, 3.0);
        CHECK(c.state() == TakeClock::State::Recording && c.eventTime(0, t) && t == 3.0);
    }

    // The click: a tick on each beat (at 0 and 0.5 s at 120 BPM), silent between.
    {
        Click k;
        k.prepare(sr);
        std::vector<float> buf(static_cast<std::size_t>(sr), 0.0f);
        k.render(buf.data(), nullptr, static_cast<int>(buf.size()), 0.0, 120.0);
        const auto peak = [&](int from, int to)
        {
            float m = 0.0f;
            for (int i = from; i < to; ++i)
            {
                m = std::max(m, std::fabs(buf[static_cast<std::size_t>(i)]));
            }
            return m;
        };
        CHECK(peak(0, 480) > 0.1f && peak(24000, 24480) > 0.1f);
        CHECK(peak(12000, 23900) < 1e-3f);
    }

    // Recovery: a whole file, a cut-off .tmp beside it does not hurt; found when its program is gone; removed.
    {
        namespace fs = std::filesystem;
        const fs::path dir = fs::temp_directory_path() /
                             ("lmw-test-recovery-" + std::to_string(std::random_device{}()));  // MSVC: no getpid
        fs::remove_all(dir);
        const auto file = dir / lmw::recovery::fileName(424242, 1);
        CHECK(lmw::recovery::pidOf(file.filename().string()) == 424242);
        CHECK(lmw::recovery::pidOf("take-x.mid") == -1 && lmw::recovery::pidOf("take-1-2.mid.tmp") == -1);
        CHECK(lmw::recovery::writeWhole(file, bytes));
        {  // a crash in the middle of the next write: only half of a .tmp
            auto tmp = file;
            tmp += ".tmp";
            std::ofstream half(tmp, std::ios::binary);
            half.write(bytes.data(), static_cast<std::streamsize>(bytes.size() / 2));
        }
        CHECK(readMidiFile(lmw::recovery::readAll(file)).has_value());
        const auto none = lmw::recovery::orphans(dir,
                                                 [](long)
                                                 {
                                                     return true;
                                                 });
        CHECK(none.empty());
        const auto found = lmw::recovery::orphans(dir,
                                                  [](long pid)
                                                  {
                                                      return pid != 424242;
                                                  });
        CHECK(found.size() == 1 && found[0].pid == 424242);
        if (!found.empty())
        {
            const auto again = readMidiFile(lmw::recovery::readAll(found[0].file));
            CHECK(again && again->notes == take.notes);
        }
        lmw::recovery::remove(file);
        CHECK(!fs::exists(file) && lmw::recovery::orphans(dir,
                                                          [](long)
                                                          {
                                                              return false;
                                                          })
                                       .empty());
        fs::remove_all(dir);
    }

    if (failures == 0)
    {
        std::printf("ok\n");
    }
    else
    {
        std::printf("%d FAILED\n", failures);
    }
    return failures == 0 ? 0 : 1;
}
