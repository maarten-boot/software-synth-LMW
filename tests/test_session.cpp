// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S7.19-session: the session recorder's files (src/ui/Session.h, Spec S7.19): events written and read back, a
// cut-off last line, rotation by time and size, thinning to 10 ms, cleanup by size and age, a dump replays to the
// same state. (.gz reading is the host test's: it needs JUCE's zlib.)
#include "ui/Session.h"
#include <cstdio>
#include <string>

namespace s = lmw::ui::session;
using K = s::Event::Kind;
static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static s::Event state(double ms, std::string key, std::string text) {
    s::Event e;
    e.ms = ms; e.kind = K::State; e.key = std::move(key); e.text = std::move(text);
    return e;
}
static s::Event mark(double ms, K k, std::string text = {}) {
    s::Event e;
    e.ms = ms; e.kind = k; e.text = std::move(text);
    return e;
}

int main() {
    {   // escaping
        const std::string t = "a\\b\nc\rd e";
        CHECK(s::escape(t) == "a\\\\b\\nc\\rd e");
        CHECK(s::unescape(s::escape(t)) == t);
    }
    {   // every kind written and read back the same
        std::vector<s::Event> ev;
        ev.push_back(mark(0, K::DumpBegin));
        ev.push_back(state(0, "p:vcf1.cutoff", "0.5"));
        ev.push_back(state(0, "notes", "line 1\nline \\2"));
        ev.push_back(mark(0, K::DumpEnd));
        ev.push_back(mark(12.5, K::View, "tab Schematic"));
        ev.push_back(mark(60000, K::Clock, "2026-12-16T10:16:00"));
        ev.push_back(mark(70000, K::Undo, "VCF 1 Cutoff"));
        ev.push_back(mark(70001, K::Redo, "VCF 1 Cutoff"));
        ev.push_back(state(80000, "c:vcf1.in", ""));      // a cable removed
        s::Event m; m.ms = 100.3; m.kind = K::Midi; m.size = 3; m.midi = {0x90, 60, 100};
        ev.push_back(m);
        s::Event b; b.ms = 101.0; b.kind = K::Midi; b.size = 3; b.midi = {0xE0, 0x00, 0x40};
        ev.push_back(b);
        s::Event q; q.ms = 200.0; q.kind = K::Seq; q.part = 1; q.step = s::Event::Step::Cv; q.note = 48;
        q.velocity = 0.75f; q.pitch = -0.25f; q.gate = 1.0f; q.accent = 0.0f;
        ev.push_back(q);
        s::Event h; h.ms = 250.0; h.kind = K::Hit; h.part = 3; h.velocity = 0.5f;
        ev.push_back(h);
        s::Header hd{"2026-12-16T10:15:00", "1.16.0", "session-2026-12-16_09-15-00.lmwsession"};
        std::string text = s::format(hd);
        for (const auto& e : ev) text += s::format(e);
        const auto f = s::read(text);
        CHECK(f && f->header == hd);
        CHECK(f && f->events == ev);
        // a crash while writing: the cut-off last line is left out, the rest is read
        const auto cut = s::read(text + "300.0 S p:vcf1.cut");
        CHECK(cut && cut->events == ev);
        // a line that cannot be read is skipped
        const auto bad = s::read(s::format(hd) + "x S a b\n12 m 3c\n" + s::format(ev[1]));
        CHECK(bad && bad->events.size() == 1 && bad->events[0] == ev[1]);
        CHECK(!s::read("not a session\n"));
    }
    {   // names, rotation
        const auto n = s::fileName(2026, 12, 16, 9, 5, 7);
        CHECK(n == "session-2026-12-16_09-05-07.lmwsession");
        CHECK(s::isSessionFile(n) && s::isSessionFile(n + ".gz") && !s::isSessionFile("take-1.mid"));
        CHECK(s::baseName(n + ".gz") == n);
        CHECK(!s::needsNewFile(59.9 * 60000, 1000, 60, s::defaultMaxFileBytes));
        CHECK(s::needsNewFile(60 * 60000, 1000, 60, s::defaultMaxFileBytes));            // the hour
        CHECK(s::needsNewFile(1000, s::defaultMaxFileBytes, 60, s::defaultMaxFileBytes)); // 100 MB
        CHECK(s::needsNewFile(10 * 60000, 0, 1, s::defaultMaxFileBytes));                // at least 10 minutes
        CHECK(!s::needsNewFile(23 * 3600000.0, 0, 100000, s::defaultMaxFileBytes));      // at most 24 hours
    }
    {   // cleanup: by age, by size, oldest first, never the current file
        const std::uint64_t mb = 1024 * 1024;
        std::vector<s::Stored> files{{"session-2026-09-01_10-00-00.lmwsession.gz", 10 * mb, 106},
                                     {"session-2026-12-15_10-00-00.lmwsession.gz", 10 * mb, 1},
                                     {"session-2026-12-14_10-00-00.lmwsession.gz", 10 * mb, 2},
                                     {"session-2026-12-16_10-00-00.lmwsession", 10 * mb, 0}};
        auto del = s::toDelete(files, 2048 * mb, 90, "session-2026-12-16_10-00-00.lmwsession");
        CHECK(del.size() == 1 && del[0] == files[0].name);                         // older than 90 days
        del = s::toDelete(files, 25 * mb, 90, "session-2026-12-16_10-00-00.lmwsession");
        CHECK(del.size() == 2 && del[0] == files[0].name && del[1] == files[2].name);   // 40 MB → 20 MB
        del = s::toDelete(files, 0, 0, "session-2026-12-16_10-00-00.lmwsession");
        CHECK(del.size() == 3);                                                    // never the current one
    }
    {   // diff and thinning: a fader moved every millisecond gives at most one line per 10 ms, the last value kept
        s::State a{{"p:x", "0.1"}, {"c:vcf1.in", "vco1.out@1"}};
        s::State b{{"p:x", "0.2"}, {"p:y", "1"}};
        const auto d = s::diff(a, b);
        CHECK(d.size() == 3 && d[0] == std::make_pair(std::string("c:vcf1.in"), std::string()) && d[1].second == "0.2" && d[2].first == "p:y");
        s::Changes c;
        c.reset(a, 0.0);
        int lines = 0;
        s::State now = a;
        for (int i = 1; i <= 100; ++i) {                                           // 100 ms, a change each ms
            now["p:x"] = std::to_string(i);
            lines += static_cast<int>(c.poll(now, i).size());
        }
        CHECK(lines == 10);
        CHECK(c.poll(now, 200.0).empty());                                         // nothing new
        now["p:x"] = "last";
        CHECK(c.poll(now, 201.0).empty());                                         // within 10 ms: held
        const auto later = c.poll(now, 211.0);
        CHECK(later.size() == 1 && later[0].second == "last");
    }
    {   // a dump replays to the same state; a jump starts from the last dump before it
        s::State sound{{"p:a", "0.5"}, {"p:b", "1"}, {"c:vcf1.in", "vco1.out@1"}, {"name", "Init"}};
        std::vector<s::Event> ev;
        ev.push_back(mark(0, K::DumpBegin));
        for (const auto& [k, v] : sound) ev.push_back(state(0, k, v));
        ev.push_back(mark(0, K::DumpEnd));
        ev.push_back(mark(5, K::View, "tab Matrix"));
        ev.push_back(state(10, "p:a", "0.6"));
        ev.push_back(state(20, "c:vcf1.in", ""));
        ev.push_back(mark(30, K::DumpBegin));                                       // a preset loaded
        ev.push_back(state(30, "p:a", "0.9"));
        ev.push_back(state(30, "p:b", "0"));
        ev.push_back(mark(30, K::DumpEnd));
        ev.push_back(state(40, "p:b", "0.3"));
        auto snap = s::stateAt(ev, s::indexAt(ev, 25));
        CHECK(snap.state.size() == 3 && snap.state["p:a"] == "0.6" && !snap.state.contains("c:vcf1.in"));
        CHECK(snap.view["tab"] == "tab Matrix");
        snap = s::stateAt(ev, ev.size());
        CHECK(snap.state.size() == 2 && snap.state["p:a"] == "0.9" && snap.state["p:b"] == "0.3");
        CHECK(snap.view["tab"] == "tab Matrix");                                    // the view from before the dump
        CHECK(s::stateAt(ev, s::indexAt(ev, 0)).state.empty());
        CHECK(s::dumpBefore(ev, s::indexAt(ev, 35)) == 9 && s::dumpBefore(ev, 3) == 0);
        CHECK(s::stateAt(ev, 6).state == sound);                                    // the first dump is the sound
        CHECK(s::clockText(61000) == "1:01" && s::clockText(3723000) == "1:02:03");
    }
    {   // T-S7.19-layout (S7.19 S–V): the rack order and the Schematic places as state lines, read back and replayed
        const std::string rack = "0,1,2,3,4;5,6,7,14;8,9,10,11,12,13", moved = "1,0,2,3,4;5,6,7,14;8,9,10,11,12,13";
        std::vector<s::Event> ev;
        ev.push_back(mark(0, K::DumpBegin));
        ev.push_back(state(0, "rack", ""));
        ev.push_back(state(0, "schematic", ""));
        ev.push_back(mark(0, K::DumpEnd));
        ev.push_back(state(1000, "rack", moved));
        ev.push_back(state(2000, "schematic", "lfo1:4,5;keys:2,23"));
        ev.push_back(state(3000, "rack", rack));
        std::string text = s::format(s::Header{"2026-12-16T21:00:00", "1.16.0", ""});
        for (const auto& e : ev) text += s::format(e);
        const auto f = s::read(text);
        CHECK(f && f->events == ev);
        CHECK(f && f->events[4].key == "rack" && f->events[4].text == moved);
        auto snap = s::stateAt(ev, s::indexAt(ev, 1500));
        CHECK(snap.state["rack"] == moved && snap.state["schematic"].empty());
        snap = s::stateAt(ev, s::indexAt(ev, 2500));
        CHECK(snap.state["rack"] == moved && snap.state["schematic"] == "lfo1:4,5;keys:2,23");
        snap = s::stateAt(ev, ev.size());
        CHECK(snap.state["rack"] == rack);
    }
    if (failures == 0) std::printf("ok\n");
    else std::printf("%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
