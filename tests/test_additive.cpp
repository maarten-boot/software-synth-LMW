// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.44-additive (unit): ADDITIVE — On off: nothing computed and the default sound bit-identical; partial levels per
// Set (DFT); a Delay per sine starts that sine at its sample; LFO depth and delay per sine; the shared curves;
// additive.pitch / fm / gate; a sine at Level 0 or above 0.45 x the sample rate is left out; the cost of 32 voices.
#include "dsp/Additive.h"
#include "dsp/Engine.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <numbers>
#include <vector>

using namespace lmw::dsp;
static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)
constexpr double sr = 48000.0;
constexpr double c4 = 261.6255653005986;

static double amplitude(const std::vector<float>& x, double hz, std::size_t from = 0, std::size_t len = 9600) {
    double re = 0, im = 0, w = 0;
    for (std::size_t i = 0; i < len; ++i) {
        const double h = 0.5 - 0.5 * std::cos(2 * std::numbers::pi * i / (len - 1));
        const double a = 2 * std::numbers::pi * hz * static_cast<double>(i) / sr;
        re += x[from + i] * h * std::cos(a); im += x[from + i] * h * std::sin(a); w += h;
    }
    return 2 * std::sqrt(re * re + im * im) / w;
}
static double rms(const std::vector<float>& x, std::size_t a, std::size_t b) { double s = 0; for (auto i = a; i < b; ++i) s += double(x[i]) * x[i]; return std::sqrt(s / double(b - a)); }
static float& cell(AdditiveParams& p, AddRow r, int k) { return p.table[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)]; }

// One AdditiveVoice: a note at `semis` from C4, held `held` samples of `n`.
static std::vector<float> play(const AdditiveParams& p, int n, int held, double semis = 0.0) {
    AdditiveVoice v; v.prepare(sr); v.set(p); v.noteOn();
    std::vector<float> x(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) { if (i == held) v.noteOff(); x[static_cast<std::size_t>(i)] = v.next(p, semis); }
    return x;
}
static AdditiveParams flat() {                              // instant envelope, sustain 1
    AdditiveParams p; p.on = true;
    for (int k = 0; k < numSines; ++k) { cell(p, AddRow::Attack, k) = 0.0f; cell(p, AddRow::Decay, k) = 0.0f; }
    return p;
}

int main() {
    {   // Partial levels per Set: Harmonic, levels 1, 0.5, 0.25 on sines 1-3 at 1x, 2x, 3x C4 (weights 1.75 -> /1.75).
        auto p = flat();
        cell(p, AddRow::Level, 1) = 0.5f; cell(p, AddRow::Level, 2) = 0.25f;
        const auto x = play(p, 19200, 19200);
        const double a1 = amplitude(x, c4, 9600), a2 = amplitude(x, 2 * c4, 9600), a3 = amplitude(x, 3 * c4, 9600), a4 = amplitude(x, 4 * c4, 9600);
        std::printf("harmonic: %.3f %.3f %.3f (4th %.4f)\n", a1, a2, a3, a4);
        CHECK(std::fabs(a1 - 1.0 / 1.75) < 0.01 && std::fabs(a2 - 0.5 / 1.75) < 0.01 && std::fabs(a3 - 0.25 / 1.75) < 0.01 && a4 < 0.002);
        p.set = SinesSet::Odd;                              // Odd: 1x, 3x, 5x
        const auto y = play(p, 19200, 19200);
        CHECK(amplitude(y, 3 * c4, 9600) > 0.25 && amplitude(y, 5 * c4, 9600) > 0.12 && amplitude(y, 2 * c4, 9600) < 0.002);
    }
    {   // Delay per sine: sine 2 (2x) delayed 0.1 s is silent before and sounds after.
        auto p = flat();
        cell(p, AddRow::Level, 1) = 1.0f; cell(p, AddRow::Delay, 1) = 0.1f;
        const auto x = play(p, 14400, 14400);
        const double before = amplitude(x, 2 * c4, 0, 4000), after = amplitude(x, 2 * c4, 4800, 9600);
        std::printf("delay: 2nd sine before %.4f, after %.4f\n", before, after);
        CHECK(before < 0.002 && after > 0.4);
    }
    {   // LFO depth 1 on sine 1: its level swings between 0 and 1; depth 0: steady. LFO delay 1 s: steady in the first 0.5 s.
        auto p = flat(); p.lfoRate = 4.0f;
        cell(p, AddRow::LfoDepth, 0) = 1.0f;
        const auto x = play(p, 48000, 48000);
        float lo = 1e9f, hi = 0.0f;
        for (std::size_t b = 0; b + 480 <= x.size(); b += 480) {
            float m = 0.0f; for (std::size_t i = b; i < b + 480; ++i) m = std::fmax(m, std::fabs(x[i]));
            lo = std::fmin(lo, m); hi = std::fmax(hi, m);
        }
        std::printf("lfo depth 1: block peaks %.3f .. %.3f\n", lo, hi);
        CHECK(lo < 0.1f && hi > 0.95f);
        cell(p, AddRow::LfoDelay, 0) = 1.0f;
        const auto y = play(p, 24000, 24000);
        float lo2 = 1e9f;
        for (std::size_t b = 480; b + 480 <= y.size(); b += 480) {
            float m = 0.0f; for (std::size_t i = b; i < b + 480; ++i) m = std::fmax(m, std::fabs(y[i]));
            lo2 = std::fmin(lo2, m);
        }
        CHECK(lo2 > 0.99f);
    }
    {   // Envelope per sine: attack 0.1 s on sine 1 only; release 0.05 s after the key: silent soon after.
        auto p = flat();
        cell(p, AddRow::Attack, 0) = 0.1f; cell(p, AddRow::Release, 0) = 0.05f;
        const auto x = play(p, 19200, 9600);
        CHECK(rms(x, 0, 480) < rms(x, 4800, 5280) && rms(x, 14400, 19200) < 1e-4);
        auto q = p; q.attackCurve = 1.0f;                   // a curve: faster at first
        const auto y = play(q, 9600, 9600);
        CHECK(rms(y, 960, 1440) > 1.2 * rms(x, 960, 1440));
    }
    {   // Above 0.45 x sample rate: left out (C8 x 9 = 37.6 kHz): no aliasing below.
        auto p = flat(); cell(p, AddRow::Level, 0) = 0.0f; cell(p, AddRow::Level, 8) = 1.0f;
        const auto x = play(p, 4800, 4800, 48.0);
        CHECK(rms(x, 0, 4800) == 0.0);
    }
    const auto renderEngine = [](bool on, float level3, const std::function<void(Engine&)>& patch) {
        Engine e; e.prepare(sr);
        ModParams m; m.mix2Level = {1.0f, 0.0f, level3, 0.0f};
        m.additive = flat(); m.additive.on = on;
        cell(m.additive, AddRow::Level, 0) = 0.0f; cell(m.additive, AddRow::Level, 2) = 1.0f;
        if (patch) patch(e);
        e.setModParams(m);
        VoiceParams vp; vp.sustain = 1.0f; e.setParams(vp);
        e.noteOn(60, 0.8f);
        std::vector<float> l(9600), r(9600);
        e.render(l.data(), r.data(), 9600);
        return l;
    };
    {   // Engine: Off (or On at Level 3 = 0) the default sound bit-identical; On at MIX 2 Level 3 = 1 it adds the sines.
        Engine e; e.prepare(sr); e.setModParams(ModParams{}); VoiceParams vp; vp.sustain = 1.0f; e.setParams(vp); e.noteOn(60, 0.8f);
        std::vector<float> plain(9600), r(9600); e.render(plain.data(), r.data(), 9600);
        CHECK(renderEngine(false, 1.0f, {}) == plain);
        CHECK(renderEngine(true, 0.0f, {}) == plain);
        // Only the additive (MIX 2 Level 1 = 0): 3rd harmonic of C4 present.
        Engine a; a.prepare(sr);
        ModParams m; m.mix2Level = {0.0f, 0.0f, 1.0f, 0.0f}; m.additive = flat();
        cell(m.additive, AddRow::Level, 0) = 0.0f; cell(m.additive, AddRow::Level, 2) = 1.0f;
        a.setModParams(m); a.setParams(vp); a.noteOn(60, 0.8f);
        std::vector<float> l(9600); a.render(l.data(), r.data(), 9600);
        std::printf("engine additive: 1st %.4f 3rd %.4f\n", amplitude(l, c4, 0), amplitude(l, 3 * c4, 0));
        CHECK(amplitude(l, 3 * c4, 0) > 0.01 && amplitude(l, 3 * c4, 0) > 20 * amplitude(l, c4, 0));
        // additive.fm from ENV 1 (sustain 1) at level 1/12: one semitone up.
        Engine b; b.prepare(sr);
        b.addPin(In::AdditiveFm, Out::Env1, 1.0f / 12.0f);
        b.setModParams(m); b.setParams(vp); b.noteOn(60, 0.8f);
        std::vector<float> f(9600); b.render(f.data(), r.data(), 9600);
        const double up = 3 * c4 * std::exp2(1.0 / 12.0);
        CHECK(amplitude(f, up, 4800, 4800) > 3 * amplitude(f, 3 * c4, 4800, 4800));
        // additive.gate from SEQ gate (0 here): the sines never start while the keys gate the VCA.
        Engine g; g.prepare(sr);
        g.addPin(In::AdditiveGate, Out::SeqGate, 1.0f);
        g.setModParams(m); g.setParams(vp); g.noteOn(60, 0.8f);
        std::vector<float> s(9600); g.render(s.data(), r.data(), 9600);
        CHECK(rms(s, 0, 9600) == 0.0);
    }
    {   // Cost: 32 voices, 9 sines each with LFO, 1 s of audio: under 15 % of a core (150 ms) on top of the plain voices.
        auto timeFor = [](bool use) {
            Engine e; e.prepare(sr);
            ModParams m; m.mix2Level = {1.0f, 0.0f, use ? 1.0f : 0.0f, 0.0f};
            m.additive = flat();
            for (int k = 0; k < numSines; ++k) { cell(m.additive, AddRow::Level, k) = 0.5f; cell(m.additive, AddRow::LfoDepth, k) = 0.3f; }
            e.setModParams(m); e.setVoiceCount(32);
            for (int k = 0; k < 32; ++k) e.noteOn(36 + k, 0.8f);
            std::vector<float> l(512), r(512);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < 94; ++b) e.render(l.data(), r.data(), 512);
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        };
        double without = 1e9, with = 1e9;
        for (int k = 0; k < 5; ++k) { without = std::min(without, timeFor(false)); with = std::min(with, timeFor(true)); }
        std::printf("32 voices, 1 s: %.1f ms, with ADDITIVE %.1f ms (+%.1f ms)\n", without * 1000, with * 1000, (with - without) * 1000);
        CHECK(with - without < 0.15);
    }
    if (failures == 0) std::printf("T-S5.44-additive: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
