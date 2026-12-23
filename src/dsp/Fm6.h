// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.50 (Phase 109): FM 6 — six sine operators per voice, connected by one of the 32 classic plans (algorithms).
// An operator that nothing modulates further is a carrier (heard); the others bend the phase of the ones they feed, at
// 100 % level by 10 radians as OPERATOR's Index (S5.48). Each has its own DADSR (S5.43, curves shared), Ratio + Fine or
// a Fixed frequency, Velocity and Key scale; one operator per plan has the Feedback. Against aliasing the depths are
// lowered so the partials that would fold back stay below -60 dB (stricter than Op FM: up to -40 dB there on C7).
// Pure C++, no JUCE; audio thread, no allocation.
#pragma once
#include "dsp/Adsr.h"
#include "dsp/Oscillator.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace lmw::dsp
{

// The 32 fixed plans; algorithm fm6Custom (0-based, after them) is the user's own (Spec S5.52, Phase 113).
inline constexpr int fm6Ops = 6, fm6Algorithms = 32, fm6Custom = fm6Algorithms;

// One plan: feeds[k] = the operators that operator k + 1 modulates, as bits (bit 0 = operator 1); heard = the ones that
// go to Out, as bits (in the 32: those that feed nothing; in Custom a modulator may be heard too). A
// modulator's number is always above its targets', so computing 6 ... 1 has every input ready. The feedback goes from
// fbFrom to fbTo (the same operator, except the loops over a chain in plans 4 and 6), 1-based; 0 = none (Custom).
struct Fm6Plan
{
    std::array<std::uint8_t, fm6Ops> feeds{};
    int fbTo = 6, fbFrom = 6;
    std::uint8_t heard = 0x3F;

    bool operator==(const Fm6Plan&) const = default;
};

namespace detail
{
struct Fm6Edge
{
    int from, to;
};

template <std::size_t N>
constexpr Fm6Plan fm6Plan(int fbTo, int fbFrom, const Fm6Edge (&edges)[N])
{
    Fm6Plan p;
    p.fbTo = fbTo;
    p.fbFrom = fbFrom;
    for (const auto& e : edges)
    {
        p.feeds[static_cast<std::size_t>(e.from - 1)] =
            static_cast<std::uint8_t>(p.feeds[static_cast<std::size_t>(e.from - 1)] | (1u << (e.to - 1)));
        p.heard = static_cast<std::uint8_t>(p.heard & ~(1u << (e.from - 1)));
    }
    return p;
}
}

// Numbered as on the classic six-operator synths.
inline constexpr std::array<Fm6Plan, fm6Algorithms> fm6Plans{
    detail::fm6Plan(6, 6, {{2, 1}, {4, 3}, {5, 4}, {6, 5}}),          //  1
    detail::fm6Plan(2, 2, {{2, 1}, {4, 3}, {5, 4}, {6, 5}}),          //  2
    detail::fm6Plan(6, 6, {{2, 1}, {3, 2}, {5, 4}, {6, 5}}),          //  3
    detail::fm6Plan(6, 4, {{2, 1}, {3, 2}, {5, 4}, {6, 5}}),          //  4: the loop 4 -> 6
    detail::fm6Plan(6, 6, {{2, 1}, {4, 3}, {6, 5}}),                  //  5
    detail::fm6Plan(6, 5, {{2, 1}, {4, 3}, {6, 5}}),                  //  6: the loop 5 -> 6
    detail::fm6Plan(6, 6, {{2, 1}, {4, 3}, {5, 3}, {6, 5}}),          //  7
    detail::fm6Plan(4, 4, {{2, 1}, {4, 3}, {5, 3}, {6, 5}}),          //  8
    detail::fm6Plan(2, 2, {{2, 1}, {4, 3}, {5, 3}, {6, 5}}),          //  9
    detail::fm6Plan(3, 3, {{2, 1}, {3, 2}, {5, 4}, {6, 4}}),          // 10
    detail::fm6Plan(6, 6, {{2, 1}, {3, 2}, {5, 4}, {6, 4}}),          // 11
    detail::fm6Plan(2, 2, {{2, 1}, {4, 3}, {5, 3}, {6, 3}}),          // 12
    detail::fm6Plan(6, 6, {{2, 1}, {4, 3}, {5, 3}, {6, 3}}),          // 13
    detail::fm6Plan(6, 6, {{2, 1}, {4, 3}, {5, 4}, {6, 4}}),          // 14
    detail::fm6Plan(2, 2, {{2, 1}, {4, 3}, {5, 4}, {6, 4}}),          // 15
    detail::fm6Plan(6, 6, {{2, 1}, {3, 1}, {5, 1}, {4, 3}, {6, 5}}),  // 16
    detail::fm6Plan(2, 2, {{2, 1}, {3, 1}, {5, 1}, {4, 3}, {6, 5}}),  // 17
    detail::fm6Plan(3, 3, {{2, 1}, {3, 1}, {4, 1}, {5, 4}, {6, 5}}),  // 18
    detail::fm6Plan(6, 6, {{2, 1}, {3, 2}, {6, 4}, {6, 5}}),          // 19
    detail::fm6Plan(3, 3, {{3, 1}, {3, 2}, {5, 4}, {6, 4}}),          // 20
    detail::fm6Plan(3, 3, {{3, 1}, {3, 2}, {6, 4}, {6, 5}}),          // 21
    detail::fm6Plan(6, 6, {{2, 1}, {6, 3}, {6, 4}, {6, 5}}),          // 22
    detail::fm6Plan(6, 6, {{3, 2}, {6, 4}, {6, 5}}),                  // 23
    detail::fm6Plan(6, 6, {{6, 3}, {6, 4}, {6, 5}}),                  // 24
    detail::fm6Plan(6, 6, {{6, 4}, {6, 5}}),                          // 25
    detail::fm6Plan(6, 6, {{3, 2}, {5, 4}, {6, 4}}),                  // 26
    detail::fm6Plan(3, 3, {{3, 2}, {5, 4}, {6, 4}}),                  // 27
    detail::fm6Plan(5, 5, {{2, 1}, {4, 3}, {5, 4}}),                  // 28
    detail::fm6Plan(6, 6, {{4, 3}, {6, 5}}),                          // 29
    detail::fm6Plan(5, 5, {{4, 3}, {5, 4}}),                          // 30
    detail::fm6Plan(6, 6, {{6, 5}}),                                  // 31
    Fm6Plan{}};                                                       // 32: six carriers

inline constexpr const Fm6Plan& fm6PlanOf(int algorithm) noexcept
{  // 0-based, clamped
    return fm6Plans[static_cast<std::size_t>(algorithm < 0                ? 0
                                             : algorithm >= fm6Algorithms ? fm6Algorithms - 1
                                                                          : algorithm)];
}

inline constexpr bool fm6Carrier(const Fm6Plan& p, int op) noexcept
{
    return ((p.heard >> op) & 1u) != 0;
}  // op 0-based: goes to Out

// Spec S5.52: a plan as parameters. fm6.routeN counts Out as 1 and operator i as 2^i: "none", "Out", "to 1", "to 1 Out"
// ... (operator N feeds only lower ones); fm6.feedbackfrom 0 = none, fm6.feedbackto 1 .. 6 (never below `from`).
inline constexpr int fm6Route(const Fm6Plan& p, int op) noexcept
{
    return (p.feeds[static_cast<std::size_t>(op)] << 1) | ((p.heard >> op) & 1);
}

inline constexpr int fm6Routes(int op) noexcept
{  // how many settings fm6.routeN has (op 0-based)
    return 2 << op;
}

inline constexpr Fm6Plan fm6CustomPlan(const std::array<int, fm6Ops>& route, int fbFrom, int fbTo) noexcept
{
    Fm6Plan p;
    p.heard = 0;
    for (int k = 0; k < fm6Ops; ++k)
    {
        const int r = route[static_cast<std::size_t>(k)] & (fm6Routes(k) - 1);
        p.feeds[static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(r >> 1);
        p.heard = static_cast<std::uint8_t>(p.heard | ((r & 1) << k));
    }
    p.fbFrom = std::clamp(fbFrom, 0, fm6Ops);
    p.fbTo = p.fbFrom == 0 ? 0 : std::clamp(fbTo, p.fbFrom, fm6Ops);
    return p;
}

// The operators that reach Out, as bits: heard, or feeding (also by the feedback) one that does. The others are not
// computed.
inline constexpr unsigned fm6Reaching(const Fm6Plan& p) noexcept
{
    unsigned r = p.heard;
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int k = 0; k < fm6Ops; ++k)
        {
            r |= (p.feeds[static_cast<std::size_t>(k)] & r) != 0 ? 1u << k : 0u;
        }
        if (p.fbTo > 0 && ((r >> (p.fbTo - 1)) & 1u) != 0)
        {
            r |= 1u << (p.fbFrom - 1);
        }
    }
    return r;
}

// The largest index whose partials above the n-th stay below -60 dB (Bessel: |J(n+1, index)| <= 0.001), n = 0, 1, ...
inline constexpr std::array<float, 29> fm6IndexFor{
    0.00f, 0.08f,  0.36f,  0.79f,  1.32f,  1.93f,  2.59f,  3.29f,  4.03f,  4.78f,  5.56f,  6.35f,  7.16f,  7.98f, 8.81f,
    9.65f, 10.50f, 11.36f, 12.22f, 13.09f, 13.96f, 14.84f, 15.72f, 16.61f, 17.50f, 18.39f, 19.29f, 20.19f, 20.99f};

// For `room` partials (a fraction: between the two whole numbers below it, so it moves without steps and never above).
inline float fm6MaxIndex(double room) noexcept
{
    if (!(room > 0.0))
    {
        return 0.0f;
    }
    const double last = static_cast<double>(fm6IndexFor.size() - 1);
    if (room >= last)
    {
        return 1e9f;  // no limit: 20 radians (100 % and fm6.index at +1) fit
    }
    const auto n = static_cast<std::size_t>(room);
    const float lo = n > 0 ? fm6IndexFor[n - 1] : 0.0f;
    return lo + (fm6IndexFor[n] - lo) * static_cast<float>(room - static_cast<double>(n));
}

struct Fm6Op
{
    float ratio = 1.0f, fine = 0.0f;  // fm6.ratioN (a choice of opFmRatios), fm6.fineN -0.5 .. +0.5
    bool fixed = false;
    float freq = 440.0f;  // fm6.fixedN, fm6.freqN (Hz): ignores the key, bend and fm6.fm
    float level = 0.0f;   // fm6.levelN 0..1: a carrier's volume, a modulator's depth (1 = 10 radians)
    float delay = 0.0f, attack = 0.005f, decay = 0.5f, sustain = 1.0f, release = 0.2f;
    float velocity = 0.0f;  // fm6.velocityN 0..1: soft notes lower its level
    float keyScale = 0.0f;  // fm6.keyscaleN -1..+1: its level per octave from C4 (x 2 or / 2 at 100 %)
};

struct Fm6Params
{
    bool on = false;               // fm6.on [Off]: nothing is computed
    float level = 1.0f;            // fm6.level
    int algorithm = 0;             // fm6.algorithm, 0-based
    float feedback = 0.0f;         // fm6.feedback 0..1
    Fm6Plan custom = fm6Plans[0];  // fm6.route1..6, feedbackfrom, feedbackto: the plan of algorithm Custom
    float attackCurve = 0.0f, decayCurve = 0.0f, releaseCurve = 0.0f;
    std::array<Fm6Op, fm6Ops> op = []
    {
        std::array<Fm6Op, fm6Ops> a{};
        a[0].level = 1.0f;
        return a;
    }();  // Init: a sine
};

inline constexpr const Fm6Plan& fm6PlanOf(const Fm6Params& p) noexcept
{
    return p.algorithm == fm6Custom ? p.custom : fm6PlanOf(p.algorithm);
}

// One voice's six operators.
class Fm6Voice
{
public:
    static constexpr int block = 16;  // the depths, limits and CV every 16 samples

    void prepare(double sr) noexcept
    {
        sampleRate = sr;
        for (auto& e : env)
        {
            e.setSampleRate(sr);
            e.reset();
        }
        phase.fill(0);
        inc.fill(0.0);
        amp.fill(0.0f);
        step.fill(0.0f);
        loud.fill(0.0f);
        loudStep.fill(0.0f);
        sine.fill(0.0f);
        fb1 = fb2 = 0.0f;
        countdown = 0;
        fresh = true;
        lastSemitones = 1e9;
    }

    // The settings into the envelopes (each block).
    void set(const Fm6Params& p) noexcept
    {
        for (std::size_t k = 0; k < env.size(); ++k)
        {
            const auto& o = p.op[k];
            env[k].setShape(o.delay, 0.0f, p.attackCurve, p.decayCurve, p.releaseCurve);
            env[k].setParameters(o.attack, o.decay, o.sustain, o.release);
        }
        lastSemitones = 1e9;  // the frequencies again
    }

    void noteOn(float velocity = 1.0f) noexcept
    {
        if (!isActive())
        {
            phase.fill(0);
            fb1 = fb2 = 0.0f;
            fresh = true;
        }  // a retrigger keeps the phase (no click)
        for (auto& e : env)
        {
            e.noteOn();
        }
        vel = std::clamp(velocity, 0.0f, 1.0f);
        countdown = 0;
    }

    void noteOff() noexcept
    {
        for (auto& e : env)
        {
            e.noteOff();
        }
    }

    bool isActive() const noexcept
    {
        for (const auto& e : env)
        {
            if (e.isActive())
            {
                return true;
            }
        }
        return false;
    }

    const Adsr& envelope(int k) const noexcept
    {
        return env[static_cast<std::size_t>(k)];
    }

    float amplitude(int k) const noexcept
    {
        return amp[static_cast<std::size_t>(k)];
    }  // for tests: the level (index / 10 of a modulator)

    // One sample. semitones: the pitch from C4 (keys.pitch x 12 plus FM); index: the CV at fm6.index (0 while
    // unpatched).
    float next(const Fm6Params& p, double semitones, float index = 0.0f) noexcept
    {
        const auto& plan = fm6PlanOf(p);
        if (semitones != lastSemitones)
        {
            lastSemitones = semitones;
            const double f0 = 261.6255653005986 * std::exp2(semitones / 12.0);
            for (std::size_t k = 0; k < inc.size(); ++k)
            {
                const auto& o = p.op[k];
                const double hz = o.fixed
                                      ? static_cast<double>(o.freq)
                                      : f0 * std::max(0.01, static_cast<double>(o.ratio) + static_cast<double>(o.fine));
                inc[k] = hz / sampleRate;
                step32[k] = static_cast<std::uint32_t>(static_cast<std::int64_t>(std::llround(inc[k] * cycle)));
            }
        }
        if (countdown <= 0)
        {
            update(p, plan, semitones, index);
        }
        --countdown;

        // Phases and bends as 32-bit fractions of a cycle: wrapping is free (this loop is most of FM 6's cost).
        std::array<std::uint32_t, fm6Ops> bend{};
        float sum = 0.0f;
        for (int k = fm6Ops - 1; k >= 0; --k)
        {
            const auto i = static_cast<std::size_t>(k);
            const float e = env[i].next();
            if (!running[i])
            {
                sine[i] = 0.0f;
                continue;
            }
            std::uint32_t at = phase[i] + bend[i];
            if (k == plan.fbTo - 1)
            {
                at += toPhase(p.feedback * feedbackPhase * (fb1 + fb2));
            }
            const float y = e * sineAt(at);
            sine[i] = y;
            phase[i] += step32[i];
            const float a = amp[i];
            amp[i] = a + step[i];
            if (plan.feeds[i] == 0)
            {
                sum += fm6Carrier(plan, k) ? a * y : 0.0f;
                continue;
            }
            if (fm6Carrier(plan, k))
            {  // S5.52: a modulator that is heard too, at its own level (without fm6.index and the limit)
                sum += loud[i] * y;
                loud[i] += loudStep[i];
            }
            const std::uint32_t m = toPhase(a * y * depthPhase);
            for (unsigned t = plan.feeds[i]; t != 0; t &= t - 1)
            {
                bend[static_cast<std::size_t>(std::countr_zero(t))] += m;
            }
        }
        fb2 = fb1;
        fb1 = plan.fbFrom > 0 ? sine[static_cast<std::size_t>(plan.fbFrom - 1)] : 0.0f;
        return p.level * sum * norm;
    }

private:
    static constexpr double cycle = 4294967296.0;  // 2^32: one cycle of a phase
    static constexpr float depthPhase =
        static_cast<float>(static_cast<double>(opFmMaxIndex) / (2.0 * std::numbers::pi) * cycle);
    static constexpr float feedbackPhase = static_cast<float>(opFmFeedbackCycles * 0.5 * cycle);

    static std::uint32_t toPhase(float v) noexcept
    {
        return static_cast<std::uint32_t>(static_cast<std::int64_t>(v));
    }

    static float sineAt(std::uint32_t at) noexcept
    {  // sineTable (4096 points, linear)
        const std::size_t i = at >> 20;
        const float f = static_cast<float>(static_cast<std::int32_t>(at & 0xFFFFFu)) * (1.0f / 1048576.0f);
        return sineTable[i] + (sineTable[i + 1] - sineTable[i]) * f;
    }

    // `now` to `target` over the next block.
    void move(float& now, float& by, float target) const noexcept
    {
        if (fresh || std::fabs(target - now) < 1e-6f)
        {
            now = target;
            by = 0.0f;
        }
        else
        {
            by = (target - now) / static_cast<float>(block);
        }
    }

    // Each operator's level now (Velocity, Key scale, fm6.index on the modulators), which ones run, and the limit
    // against aliasing: from operator 6 down, top[k] = the highest strong partial (cycles per sample) — its own
    // frequency plus (index + 1) x top of each modulator. Each modulator has room for (0.48 - own frequency) / its top
    // partials; the indexes are scaled so together they use no more than fm6MaxIndex of that.
    void update(const Fm6Params& p, const Fm6Plan& plan, double semitones, float cv) noexcept
    {
        countdown = block;
        const double oct = semitones / 12.0;
        const float indexGain = cv != 0.0f && std::isfinite(cv) ? std::clamp(1.0f + cv, 0.0f, 2.0f) : 1.0f;
        std::array<float, fm6Ops> to{}, out{};  // out: a heard modulator's volume
        float weight = 0.0f;
        for (std::size_t k = 0; k < to.size(); ++k)
        {
            const auto& o = p.op[k];
            float g = o.level;
            if (o.keyScale != 0.0f)
            {
                g *= static_cast<float>(std::exp2(std::clamp(static_cast<double>(o.keyScale) * oct, -4.0, 1.0)));
            }
            const float soft = o.velocity > 0.0f ? 1.0f - o.velocity * (1.0f - vel) : 1.0f;
            if (fm6Carrier(plan, static_cast<int>(k)))
            {
                weight += g;  // before Velocity: soft notes stay softer
                out[k] = plan.feeds[k] != 0 ? g * soft : 0.0f;
            }
            if (plan.feeds[k] != 0)
            {
                g *= indexGain;
            }
            to[k] = g * soft;
        }
        const auto plays = [&](std::size_t k)
        {
            return inc[k] < 0.45 && (to[k] > 0.0f || amp[k] > 0.0f || out[k] > 0.0f || loud[k] > 0.0f);
        };
        std::array<bool, fm6Ops> run{};
        for (std::size_t k = 0; k < run.size(); ++k)
        {  // 1 -> 6: the targets are decided first
            bool heard = fm6Carrier(plan, static_cast<int>(k));
            for (std::size_t t = 0; t < k; ++t)
            {
                heard = heard || ((plan.feeds[k] & (1u << t)) != 0 && run[t]);
            }
            run[k] = heard && plays(k);
        }
        if (plan.fbTo > 0 && run[static_cast<std::size_t>(plan.fbTo - 1)] &&
            !run[static_cast<std::size_t>(plan.fbFrom - 1)])
        {  // S5.52: heard only through the feedback, and what feeds it (never in the 32)
            const auto from = static_cast<std::size_t>(plan.fbFrom - 1);
            run[from] = plays(from);
            for (std::size_t k = from + 1; k < run.size(); ++k)
            {
                for (std::size_t t = from; t < k; ++t)
                {
                    run[k] = run[k] || ((plan.feeds[k] & (1u << t)) != 0 && run[t] && plays(k));
                }
            }
        }
        std::array<double, fm6Ops> top{};
        std::array<double, fm6Ops> keep;
        keep.fill(1.0);
        for (int k = fm6Ops - 1; k >= 0; --k)
        {
            const auto i = static_cast<std::size_t>(k);
            top[i] = inc[i];
            double plain = 0.0, bent = 0.0, used = 0.0;  // sums of top, index x top and index / its largest
            for (std::size_t m = i + 1; m < top.size(); ++m)
            {
                if ((plan.feeds[m] & (1u << k)) != 0 && run[m] && to[m] > 0.0f)
                {
                    plain += top[m];
                    bent += static_cast<double>(to[m] * opFmMaxIndex) * top[m];
                    const float most = fm6MaxIndex((0.48 - inc[i]) / top[m]);
                    used += most > 0.0f ? static_cast<double>(to[m] * opFmMaxIndex / most) : 1e9;
                }
            }
            if (bent <= 0.0)
            {
                continue;
            }
            const double scale = used > 1.0 ? (used < 1e8 ? 1.0 / used : 0.0) : 1.0;
            for (std::size_t m = i + 1; m < top.size(); ++m)
            {
                if ((plan.feeds[m] & (1u << k)) != 0)
                {
                    keep[m] = std::min(keep[m], scale);
                }
            }
            top[i] += scale * bent + (scale > 0.0 ? plain : 0.0);
        }
        for (std::size_t k = 0; k < to.size(); ++k)
        {
            move(amp[k], step[k], run[k] ? static_cast<float>(static_cast<double>(to[k]) * keep[k]) : 0.0f);
            move(loud[k], loudStep[k], run[k] ? out[k] : 0.0f);
        }
        running = run;
        norm = weight > 1.0f ? 1.0f / weight : 1.0f;  // the peak never above Level
        fresh = false;
    }

    std::array<Adsr, fm6Ops> env;
    std::array<std::uint32_t, fm6Ops> phase{}, step32{};
    std::array<double, fm6Ops> inc{};                 // cycles per sample
    std::array<float, fm6Ops> amp{}, step{}, sine{};  // the level now and its step per sample
    std::array<float, fm6Ops> loud{}, loudStep{};     // S5.52: a heard modulator's volume, likewise
    std::array<bool, fm6Ops> running{};
    double sampleRate = 48000.0, lastSemitones = 1e9;
    float vel = 1.0f, norm = 1.0f, fb1 = 0.0f, fb2 = 0.0f;
    int countdown = 0;
    bool fresh = true;
};

}  // namespace lmw::dsp
