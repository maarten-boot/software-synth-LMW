// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S6.32-scope (unit): the oscilloscope — trigger, time window, columns, clip; the engine writes scope.in of the
// newest note's voice while on and patched, nothing otherwise; the buffer; the port; the config setting; the cost.
#include "dsp/Engine.h"
#include "dsp/Scope.h"
#include "ui/Config.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <numbers>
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

int main()
{
    {  // Trigger: a sine (any phase) starts at a rising zero crossing with a whole window after it.
        const int W = 480;  // 10 ms at 48 kHz
        for (const double phase : {0.3, 1.7, 4.0})
        {
            std::vector<float> s(2 * W);
            for (int i = 0; i < 2 * W; ++i)
            {
                s[static_cast<std::size_t>(i)] =
                    static_cast<float>(0.8 * std::sin(2 * std::numbers::pi * 440.0 * i / 48000.0 + phase));
            }
            const auto t = scopeTrace(s, W, 150);
            CHECK(t.triggered && t.start >= 1 && t.start + W <= 2 * W);
            CHECK(s[static_cast<std::size_t>(t.start - 1)] < 0.0f && s[static_cast<std::size_t>(t.start)] >= 0.0f);
            CHECK(t.lo.size() == 150 && !t.clip);
            CHECK(t.lo.front() >= 0.0f && t.lo.front() < 0.05f &&
                  t.last.front() > t.lo.front());  // starts at 0, rising
            float hi = -1, lo = 1;
            for (std::size_t c = 0; c < 150; ++c)
            {
                hi = std::max(hi, t.hi[c]);
                lo = std::min(lo, t.lo[c]);
            }
            CHECK(hi > 0.79f && hi <= 0.8f && lo < -0.79f && lo >= -0.8f);
        }
    }
    {  // A low note on a short screen (110 Hz saw on 5 ms): the 50 ms search still finds a rising crossing.
        const int W = 240;
        const int n = W + scopeSearch(W, 48000.0);
        CHECK(n == 240 + 2400);
        std::vector<float> s(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
        {
            const double ph = std::fmod(110.0 * i / 48000.0 + 0.1, 1.0);
            s[static_cast<std::size_t>(i)] = static_cast<float>(2 * ph - 1);
        }
        const auto t = scopeTrace(s, W, 100);
        CHECK(t.triggered && std::fabs(s[static_cast<std::size_t>(t.start)]) < 0.01f);
    }
    {  // No crossing within the search (a slow ramp, a constant): free, the newest window.
        std::vector<float> s(1000, 0.5f);
        const auto t = scopeTrace(s, 400, 100);
        CHECK(!t.triggered && t.start == 600);
        CHECK(t.hi[0] == 0.5f && t.lo[99] == 0.5f);
    }
    {  // Clip: beyond +-1 drawn at the edge, marked.
        std::vector<float> s(200, 1.5f);
        s[10] = -3.0f;
        const auto t = scopeTrace(s, 100, 50);
        CHECK(t.clip && t.hi[49] == 1.0f);
        std::vector<float> ok(200, 1.0f);
        CHECK(!scopeTrace(ok, 100, 50).clip);
    }
    {  // A window shorter than the columns (1 ms = 48 samples on 150 columns): every column one sample.
        std::vector<float> s(96);
        for (int i = 0; i < 96; ++i)
        {
            s[static_cast<std::size_t>(i)] = static_cast<float>(i) / 96.0f;
        }
        const auto t = scopeTrace(s, 48, 150);
        CHECK(t.lo.size() == 150 && t.start == 48 && t.lo[0] == t.hi[0] &&
              std::fabs(t.last[149] - 95.0f / 96.0f) < 1e-6f);
    }
    {  // Too few samples, no window: an empty trace.
        CHECK(scopeTrace({}, 10, 10).lo.empty() && scopeTrace(std::vector<float>(5), 10, 10).lo.empty());
    }
    {  // Buffer: the newest samples, oldest first, across the ring's wrap.
        auto b = std::make_unique<ScopeBuffer>();
        std::vector<float> out;
        b->copyNewest(out, 10);
        CHECK(out.empty());
        for (std::size_t i = 0; i < ScopeBuffer::capacity + 10; ++i)
        {
            b->push(static_cast<float>(i % 1000));
        }
        b->copyNewest(out, 5);
        const auto last = static_cast<float>((ScopeBuffer::capacity + 9) % 1000);
        CHECK(out.size() == 5 && out[4] == last && out[0] == last - 4.0f);
    }
    {  // Engine: scope.in = keys.vel of the newest note's voice; nothing while off or unpatched.
        auto b = std::make_unique<ScopeBuffer>();
        Engine e;
        e.prepare(48000);
        e.setVoiceCount(4);
        std::vector<float> l(480), r(480);
        e.noteOn(60, 0.3f);
        e.setScope(b.get());
        e.render(l.data(), r.data(), 480);
        CHECK(b->count() == 0);  // unpatched: nothing
        e.addPin(In::ScopeIn, Out::KeysVel, 1.0f);
        e.render(l.data(), r.data(), 480);
        CHECK(b->count() == 480);
        std::vector<float> out;
        b->copyNewest(out, 480);
        CHECK(std::fabs(out.front() - 0.3f) < 1e-6f && std::fabs(out.back() - 0.3f) < 1e-6f);
        e.noteOn(64, 0.9f);  // a newer note: its voice
        e.render(l.data(), r.data(), 480);
        b->copyNewest(out, 1);
        CHECK(b->count() == 960 && std::fabs(out[0] - 0.9f) < 1e-6f);
        e.addPin(In::ScopeIn, Out::KeysVel, -0.5f);  // a negative level: shown inverted (replaces the level)
        e.render(l.data(), r.data(), 480);
        b->copyNewest(out, 1);
        CHECK(std::fabs(out[0] + 0.45f) < 1e-6f);
        e.setScope(nullptr);  // off: nothing written
        e.render(l.data(), r.data(), 480);
        CHECK(b->count() == 1440);
        // A shared source (LFO 1) as it is this sample: the same values the engine uses.
        e.disconnect(In::ScopeIn);
        e.addPin(In::ScopeIn, Out::Lfo1, 1.0f);
        e.setScope(b.get());
        l.resize(4800);
        r.resize(4800);
        e.render(l.data(), r.data(), 4800);
        b->copyNewest(out, 4800);
        float lo = 1, hi = -1;
        for (const float v : out)
        {
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        CHECK(hi > 0.9f && lo < -0.9f);  // LFO 1 at 5 Hz: a whole cycle in 0.1 s
    }
    {  // Port and type: synth side, CV (any signal, either sign), no normalled source; the last Matrix row.
        CHECK(inputNames[static_cast<std::size_t>(In::ScopeIn)] == "scope.in");
        CHECK(!isEffectIn(In::ScopeIn) && canConnect(In::ScopeIn, Out::Vco1) &&
              !canConnect(In::ScopeIn, Out::ReverbOut));
        CHECK(normalled[static_cast<std::size_t>(In::ScopeIn)] == noSource && bipolar(In::ScopeIn) &&
              !audioInput(In::ScopeIn));
        CHECK(synthMatrixInputs().back() ==
              static_cast<int>(In::Fm6Index));  // S5.50; S5.44 I (additive.gate before; res.in before S5.44)
        Patch p;
        CHECK(p.connect(In::ScopeIn, Out::Vca));
        CHECK(unitUse(p, UseParams{}).unit("scope") == Use::Used);  // a display: never "no effect"
    }
    {  // Config: off by default; "scope = yes" reads and writes.
        CHECK(!lmw::ui::parseConfig("").scope);
        const auto s = lmw::ui::parseConfig("scope = yes\n");
        CHECK(s.scope && lmw::ui::parseConfig(lmw::ui::writeConfig(s)).scope);
    }
    {  // Time choices: 1 ms .. 1 s, default 20 ms.
        CHECK(scopeTimes.front() == 0.001f && scopeTimes.back() == 1.0f &&
              scopeTimes[static_cast<std::size_t>(scopeTimeDefault)] == 0.02f);
    }
    {  // Cost: 8 voices, VCO 1 at scope.in, 2 s: on vs off (the audio side only; printed, loose bound).
        auto b = std::make_unique<ScopeBuffer>();
        auto timeIt = [&](bool on)
        {
            Engine e;
            e.prepare(48000);
            e.setVoiceCount(8);
            e.addPin(In::ScopeIn, Out::Vco1, 1.0f);
            e.setScope(on ? b.get() : nullptr);
            for (int k = 0; k < 8; ++k)
            {
                e.noteOn(48 + 3 * k, 0.8f);
            }
            std::vector<float> l(512), r(512);
            const auto t0 = std::chrono::steady_clock::now();
            for (int blk = 0; blk < 188; ++blk)
            {
                e.render(l.data(), r.data(), 512);
            }
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        };
        timeIt(false);
        timeIt(true);  // warm up
        double off = 1e9, on = 1e9;
        for (int k = 0; k < 5; ++k)
        {
            off = std::min(off, timeIt(false));
            on = std::min(on, timeIt(true));
        }
        std::printf("cost: 2 s of 8 voices off %.1f ms, on %.1f ms (+%.1f %%)\n", off * 1e3, on * 1e3,
                    (on / off - 1) * 100);
        CHECK(on < off * 2.0);  // loose: timing on a shared machine (CI, parallel tests) varies
    }
    if (failures == 0)
    {
        std::printf("T-S6.32-scope: all passed\n");
    }
    return failures == 0 ? 0 : 1;
}
