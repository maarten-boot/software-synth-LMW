// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.37-player (unit): Standard MIDI files — type 0 and 1, tracks merged, tempo changes, running status, channel 10
// left out, the most notes at once; playback timing at 100 % and 50 % tempo, transpose, loop, a jump and Stop
// releasing every note. The files are built here (no files are bundled).
#include "dsp/MidiFile.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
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

// A tiny MIDI file writer for the tests.
static std::string be(std::uint32_t v, int n)
{
    std::string s;
    for (int i = n - 1; i >= 0; --i)
    {
        s += static_cast<char>((v >> (8 * i)) & 0xFF);
    }
    return s;
}

static std::string vlq(std::uint32_t v)
{
    std::string s(1, static_cast<char>(v & 0x7F));
    while ((v >>= 7) != 0)
    {
        s.insert(s.begin(), static_cast<char>(0x80 | (v & 0x7F)));
    }
    return s;
}

static std::string track(const std::string& body)
{
    return "MTrk" + be(static_cast<std::uint32_t>(body.size() + 4), 4) + body + vlq(0) + "\xFF\x2F" +
           std::string(1, '\0');
}

static std::string header(int format, int tracks, int division)
{
    return std::string("MThd") + be(6, 4) + be(format, 2) + be(tracks, 2) + be(division, 2);
}

static std::string ev(std::uint32_t delta, std::string bytes)
{
    return vlq(delta) + bytes;
}

static std::string on(int ch, int note, int vel)
{
    return std::string{static_cast<char>(0x90 | (ch - 1)), static_cast<char>(note), static_cast<char>(vel)};
}

static std::string off(int ch, int note)
{
    return std::string{static_cast<char>(0x80 | (ch - 1)), static_cast<char>(note), static_cast<char>(64)};
}

struct Log
{
    std::vector<PlayerEvent> e;
    long long at = 0;
    int drumHits = 0;  // S5.39: channel 10 goes to DRUMS (on only)

    void operator()(const PlayerEvent& p)
    {
        if (p.channel == 10)
        {
            ++drumHits;
            return;
        }
        auto c = p;
        c.offset = static_cast<int>(at + p.offset);
        e.push_back(c);
    }
};

static bool balanced(const Log& l)
{
    std::map<int, int> held;
    for (const auto& p : l.e)
    {
        held[p.channel * 128 + p.note] += p.on ? 1 : -1;
    }
    for (const auto& [k, v] : held)
    {
        if (v != 0)
        {
            return false;
        }
    }
    return true;
}

int main()
{
    constexpr double sr = 48000.0;
    // Type 0, 480 ticks a quarter, 120 BPM (the default): C4 0-480, E4 480-960 (running status, a note-on with velocity
    // 0 as its off), a drum on channel 10 (left out), a three-note chord at 960.
    std::string body;
    body += ev(0, on(1, 60, 100)) + ev(0, on(10, 36, 100)) + ev(480, off(1, 60));
    body += ev(0, on(1, 64, 90)) +
            ev(480, std::string{static_cast<char>(64), static_cast<char>(0)});  // running status: 9x 64 0
    body += ev(0, off(10, 36));
    body += ev(0, on(1, 60, 80)) + ev(0, on(2, 64, 80)) + ev(0, on(2, 67, 80));
    body += ev(960, off(1, 60)) + ev(0, off(2, 64)) + ev(0, off(2, 67));
    const auto type0 = header(0, 1, 480) + track(body);
    std::string error;
    const auto s0 = readMidiFile(type0, &error);
    CHECK(s0.has_value());
    if (s0)
    {
        CHECK(s0->format == 0 && s0->tracks == 1 && s0->notes == 5 && s0->maxAtOnce == 3);
        CHECK(s0->events.size() == 11);
        CHECK(s0->events[0].on && s0->events[0].note == 60 && s0->events[0].time == 0.0);
        CHECK(s0->events[1].channel == 10 && s0->events[1].time == 0.0);         // the drum hit
        CHECK(!s0->events[2].on && std::fabs(s0->events[2].time - 0.5) < 1e-9);  // C4 off at 0.5 s
        CHECK(s0->events[3].on && s0->events[3].note == 64 &&
              std::fabs(s0->events[3].velocity - 90.0f / 127.0f) < 1e-6f);
        CHECK(!s0->events[4].on && s0->events[4].note == 64 &&
              std::fabs(s0->events[4].time - 1.0) < 1e-9);  // running status
        CHECK(std::fabs(s0->length - 2.0) < 1e-9);
        int drums = 0;  // S5.39: channel 10 kept as hits (no offs), not counted
        for (const auto& e : s0->events)
        {
            if (e.channel == 10)
            {
                ++drums;
                CHECK(e.on && e.note == 36);
            }
        }
        CHECK(drums == 1 && s0->drumHits == 1);
    }
    // Type 1: a tempo track (120 BPM, then 60 BPM from tick 960) and a note track (notes at ticks 0, 960, 1440).
    std::string tempoTrack = ev(0, std::string("\xFF\x51\x03", 3) + be(500000, 3)) +
                             ev(960, std::string("\xFF\x51\x03", 3) + be(1000000, 3));
    std::string notes = ev(0, on(1, 60, 100)) + ev(240, off(1, 60)) + ev(720, on(1, 62, 100)) + ev(240, off(1, 62)) +
                        ev(240, on(1, 64, 100)) + ev(480, off(1, 64));
    const auto type1 =
        header(1, 2, 480) + track(tempoTrack) + "JUNK" + be(3, 4) + "abc" + track(notes);  // an unknown chunk too
    const auto s1 = readMidiFile(type1, &error);
    CHECK(s1.has_value());
    if (s1)
    {
        CHECK(s1->format == 1 && s1->notes == 3 && s1->maxAtOnce == 1);
        std::vector<double> onTimes;
        for (const auto& e : s1->events)
        {
            if (e.on)
            {
                onTimes.push_back(e.time);
            }
        }
        CHECK(onTimes.size() == 3 && std::fabs(onTimes[1] - 1.0) < 1e-9 &&
              std::fabs(onTimes[2] - 2.0) < 1e-9);  // 480 ticks at 60 BPM = 1 s
        CHECK(std::fabs(s1->length - 3.0) < 1e-9);
    }
    CHECK(!readMidiFile("RIFF....", &error) && !error.empty());
    CHECK(!readMidiFile(header(0, 1, 0x8000 | 25 << 8 | 40) + track(body), &error));  // SMPTE time: refused
    if (!s0 || !s1)
    {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }

    {  // Playback at 100 %: the note-ons at 0, 0.5 s, 1 s (24000 samples apart), transposed +2.
        MidiPlayer p;
        p.prepare(sr);
        p.play();
        Log l;
        for (int b = 0; b < 100; ++b)
        {
            l.at = b * 1000LL;
            p.process(&*s0, 1000, 1.0, 2, false, l);
        }
        std::vector<int> ons;
        for (const auto& e : l.e)
        {
            if (e.on)
            {
                ons.push_back(e.offset);
            }
        }
        CHECK(ons.size() == 5 && ons[0] == 0 && std::abs(ons[1] - 24000) <= 1 && std::abs(ons[2] - 48000) <= 1);
        CHECK(l.e[0].note == 62 && balanced(l) && !p.playing());  // the end: stopped, all released
        CHECK(l.drumHits == 1);                                   // the drum hit, not transposed away
    }
    {  // 50 % tempo: twice as far apart.
        MidiPlayer p;
        p.prepare(sr);
        p.play();
        Log l;
        for (int b = 0; b < 200; ++b)
        {
            l.at = b * 1000LL;
            p.process(&*s0, 1000, 0.5, 0, false, l);
        }
        std::vector<int> ons;
        for (const auto& e : l.e)
        {
            if (e.on)
            {
                ons.push_back(e.offset);
            }
        }
        CHECK(ons.size() == 5 && std::abs(ons[1] - 48000) <= 1);
    }
    {  // Loop: after 2 s it starts again (more note-ons than in the file), all released at Stop.
        MidiPlayer p;
        p.prepare(sr);
        p.play();
        Log l;
        for (int b = 0; b < 250; ++b)
        {
            l.at = b * 1000LL;
            p.process(&*s0, 1000, 1.0, 0, true, l);
        }
        int ons = 0;
        for (const auto& e : l.e)
        {
            if (e.on)
            {
                ++ons;
            }
        }
        CHECK(ons > 5 && p.playing());
        p.stop(&*s0, 0, l);
        CHECK(balanced(l) && !p.playing());
    }
    {  // A jump in the middle of a note releases it; playing on from 1.5 s gives no new note-on before 2 s.
        MidiPlayer p;
        p.prepare(sr);
        p.play();
        Log l;
        for (int b = 0; b < 30; ++b)
        {
            l.at = b * 1000LL;
            p.process(&*s0, 1000, 1.0, 0, false, l);
        }  // in C4
        p.seek(&*s0, 1.5, 0, l);
        CHECK(balanced(l) && std::fabs(p.position() - 1.5) < 1e-9);
        Log l2;
        for (int b = 0; b < 30; ++b)
        {
            l2.at = b * 1000LL;
            p.process(&*s0, 1000, 1.0, 0, false, l2);
        }
        int ons = 0;
        for (const auto& e : l2.e)
        {
            if (e.on)
            {
                ++ons;
            }
        }
        CHECK(ons == 0);
    }
    if (failures == 0)
    {
        std::printf("T-S5.37-player: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
