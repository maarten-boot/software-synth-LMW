// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.44 (Phase 77): ADDITIVE — 9 sines per voice at the ratios of a Set (S5.34), each with its own DADSR
// (the ENV code, S5.43: a Delay per sine, curves shared) and its own amplitude LFO (depth, delay per sine; one Rate,
// the sines' phases spread). Phase 78 (S5.44 H): the macros Spread, Chiff, Key tilt, Velocity, Vary and Vibrato; each
// at 0 changes nothing (bit-identical). Pure C++, no JUCE; audio thread, no allocation.
#pragma once
#include "dsp/Adsr.h"
#include "dsp/Oscillator.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace lmw::dsp {

// The table's rows (Spec S5.44 C): 8 values per sine.
enum class AddRow { Level = 0, Delay, Attack, Decay, Sustain, Release, LfoDepth, LfoDelay };
inline constexpr int addRows = 8;
inline constexpr std::array<const char*, addRows> addRowNames{"Level", "Delay", "Attack", "Decay", "Sustain", "Release",
                                                              "LFO depth", "LFO delay"};
inline constexpr std::array<const char*, addRows> addRowKeys{"level", "delay", "attack", "decay", "sustain", "release",
                                                             "lfodepth", "lfodelay"};
// Each row's range (times in seconds) and its Init value (Spec S5.44 K: Init = the 1st sine only, organ-like gate).
struct AddRowRange { float lo, hi, init; bool time; };
inline constexpr std::array<AddRowRange, addRows> addRowRange{{
    {0.0f, 1.0f, 0.0f, false},   // Level (sine 1: 1, see addInitValue)
    {0.0f, 5.0f, 0.0f, true},    // Delay
    {0.0f, 5.0f, 0.01f, true},   // Attack
    {0.0f, 5.0f, 0.3f, true},    // Decay
    {0.0f, 1.0f, 1.0f, false},   // Sustain
    {0.0f, 10.0f, 0.3f, true},   // Release
    {0.0f, 1.0f, 0.0f, false},   // LFO depth
    {0.0f, 5.0f, 0.0f, true}}};  // LFO delay
inline constexpr float addInitValue(int row, int sine) noexcept {
    return row == static_cast<int>(AddRow::Level) ? (sine == 0 ? 1.0f : 0.0f) : addRowRange[static_cast<std::size_t>(row)].init;
}

struct AdditiveParams {
    bool on = false;                                     // additive.on [Off]: nothing computed
    float level = 1.0f;                                  // additive.level 0..1
    SinesSet set = SinesSet::Harmonic;                   // additive.set [Harmonic]
    float lfoRate = 5.0f;                                // additive.lforate (Hz)
    float attackCurve = 0.0f, decayCurve = 0.0f, releaseCurve = 0.0f;   // shared, -1..+1
    std::array<std::array<float, numSines>, addRows> table = [] {
        std::array<std::array<float, numSines>, addRows> t{};
        for (int r = 0; r < addRows; ++r)
            for (int k = 0; k < numSines; ++k) t[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)] = addInitValue(r, k);
        return t;
    }();
    // Spec S5.44 H (Phase 78): the macros, all 0 = off.
    float spread = 0.0f;      // additive.spread 0..1: sine k starts k/8 x spreadMax later (higher sines later)
    float chiff = 0.0f;       // additive.chiff 0..1: a short burst on the upper sines at each note-on
    float keyTilt = 0.0f;     // additive.keytilt -1..+1: per octave from C4 the upper sines louder (+) or softer (-)
    float velocity = 0.0f;    // additive.velocity 0..1: soft notes darker and slower to start, hard ones brighter, faster
    float vary = 0.0f;        // additive.vary 0..1: per note A, D, R (as ENV Vary) and each sine's level a little random
    float vibDepth = 0.0f;    // additive.vibdepth 0..1: pitch of all nine, 100 % = +-vibMaxSemis
    float vibDelay = 0.0f;    // additive.vibdelay 0..5 s: faded in as the LFO Delay (S5.24)
    float vibRate = 5.5f;     // additive.vibrate (Hz)
    static constexpr float spreadMax = 0.25f;    // s, for sine 9 at Spread 100 %
    static constexpr float vibMaxSemis = 0.5f;   // Vibrato 100 % = +-50 cents
    float at(AddRow r, int k) const noexcept { return table[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)]; }
};

// One voice's nine sines.
class AdditiveVoice {
public:
    static constexpr double lfoPhaseSpread = 0.381966;   // 1 - 1/golden ratio: sine k's LFO starts k x this cycle later

    void prepare(double sr) noexcept {
        sampleRate = sr;
        const auto seed = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(this) >> 4) * 2246822519u;
        for (std::size_t k = 0; k < env.size(); ++k) {
            env[k].setSampleRate(sr); env[k].reset(); env[k].setSeed(seed + static_cast<std::uint32_t>(k) * 0x9E3779B9u);
        }
        phase.fill(0.0); lfoPhase = 0.0; sinceOn = 0; lastSemitones = 1e9; lfoCountdown = 0;
        rng = seed ^ 0x85EBCA6Bu; if (rng == 0) rng = 1;
        chiffFastMul = static_cast<float>(std::exp(-1.0 / (0.001 * sr)));
        chiffSlowMul = static_cast<float>(std::exp(-1.0 / (0.025 * sr)));
        chiffA = chiffB = 0.0f; vibPhase = 0.0; vibMul = 1.0; gain.fill(1.0f);
    }
    // The table into the envelopes (each block; a sustain change glides as in the ENV).
    // S5.44 H: Spread adds to each sine's Delay, Velocity scales the attacks, Vary goes to the envelopes.
    void set(const AdditiveParams& p) noexcept {
        const float attackMul = p.velocity > 0.0f ? 1.0f + p.velocity * (1.0f - 2.0f * vel) * 0.75f : 1.0f;
        for (int k = 0; k < numSines; ++k) {
            auto& e = env[static_cast<std::size_t>(k)];
            const float spreadDelay = p.spread > 0.0f ? p.spread * AdditiveParams::spreadMax * static_cast<float>(k) / 8.0f : 0.0f;
            e.setShape(p.at(AddRow::Delay, k) + spreadDelay, p.vary, p.attackCurve, p.decayCurve, p.releaseCurve);
            e.setParameters(p.at(AddRow::Attack, k) * attackMul, p.at(AddRow::Decay, k), p.at(AddRow::Sustain, k), p.at(AddRow::Release, k));
        }
        macros = p.chiff > 0.0f || p.keyTilt != 0.0f || p.velocity > 0.0f || p.vary > 0.0f || p.vibDepth > 0.0f;
    }
    // velocity 0..1 (S5.44 H Velocity); a gate from another source plays with the voice's last key velocity.
    void noteOn(float velocity = 1.0f) noexcept {
        bool any = false;
        for (const auto& e : env) any = any || e.isActive();
        if (!any) { phase.fill(0.0); lfoPhase = 0.0; vibPhase = 0.0; lfoCountdown = 0; }   // a fresh note starts in phase; a retrigger keeps it (no click)
        for (auto& e : env) e.noteOn();
        sinceOn = 0; lfoCountdown = 0;
        vel = std::clamp(velocity, 0.0f, 1.0f);
        for (auto& r : varyDraw) r = random();       // S5.44 H Vary: this note's level offsets (used only with Vary > 0)
        chiffA = chiffB = 1.0f;                      // S5.44 H Chiff: the burst starts again
        lastSemitones = 1e9;                         // the per-sine gains again (velocity, vary)
    }
    void noteOff() noexcept { for (auto& e : env) e.noteOff(); }
    bool isActive() const noexcept {
        for (const auto& e : env) if (e.isActive()) return true;
        return false;
    }
    const Adsr& envelope(int k) const noexcept { return env[static_cast<std::size_t>(k)]; }

    // One sample. semitones: the pitch from C4 (keys.pitch x 12 plus FM). Sines with level 0 or a silent envelope,
    // and those at or above 0.45 x the sample rate, are not computed (Spec S5.44 M). The frequencies are worked out
    // again only when the pitch or the Set changes, the LFO gains every lfoBlock samples.
    float next(const AdditiveParams& p, double semitones) noexcept {
        if (semitones != lastSemitones || p.set != lastSet || macros != gainsOn || (macros && p.keyTilt != lastTilt)) {
            lastSemitones = semitones; lastSet = p.set; lastTilt = p.keyTilt; gainsOn = macros;
            const double f0 = 261.6255653005986 * std::exp2(semitones / 12.0);
            const auto& ratio = sinesRatios[static_cast<std::size_t>(p.set)];
            for (std::size_t i = 0; i < inc.size(); ++i) {
                const double hz = f0 * ratio[i];
                inc[i] = hz < 0.45 * sampleRate ? hz / sampleRate : 0.0;   // 0: left out
            }
            for (std::size_t i = 0; i < inc.size(); ++i) incV[i] = inc[i] * vibMul;   // S5.44 H: vibrato (1 = exact)
            if (macros) gains(p, semitones);
            else gain.fill(1.0f);
        }
        if (lfoCountdown <= 0) updateLfo(p);
        --lfoCountdown;
        if (sinceOn < (std::int64_t{1} << 40)) ++sinceOn;
        // S5.44 H Chiff: exp(-t / 25 ms) - exp(-t / 1 ms), a quick swell and a short fall (peak about 0.86 at 3.5 ms).
        float burst = 0.0f;
        if (p.chiff > 0.0f && chiffB > 1e-3f) {   // to -60 dB (170 ms)
            chiffA *= chiffFastMul; chiffB *= chiffSlowMul;
            burst = p.chiff * (chiffB - chiffA);
        }
        float sum = 0.0f, weight = 0.0f;
        if (burst <= 0.0f) {
            for (std::size_t i = 0; i < inc.size(); ++i) {
                const float e = env[i].next();
                const float level = p.table[0][i] * gain[i];
                weight += level;
                if (level <= 0.0f || e <= 0.0f || incV[i] <= 0.0) continue;
                sum += level * e * lfoGain[i] * tableSine(phase[i]);
                phase[i] += incV[i];
                if (phase[i] >= 1.0) phase[i] -= 1.0;
            }
        } else {                                         // S5.44 H Chiff: the burst also sounds sines at Level 0
            for (std::size_t i = 0; i < inc.size(); ++i) {
                const float e = env[i].next();
                const float level = p.table[0][i] * gain[i];
                weight += level;
                const float b = burst * chiffWeight[i];
                const bool on = level > 0.0f && e > 0.0f;
                if ((!on && b <= 0.0f) || incV[i] <= 0.0) continue;
                const float s = tableSine(phase[i]);
                if (on) sum += level * e * lfoGain[i] * s;
                sum += b * s;
                phase[i] += incV[i];
                if (phase[i] >= 1.0) phase[i] -= 1.0;
            }
        }
        return p.level * (weight > 1.0f ? sum / weight : sum);   // as Sines: the peak never above Level
    }

private:
    static constexpr int lfoBlock = 16;                  // 3 kHz control rate at 48 kHz
    // S5.44 H Chiff: the burst's share per sine — none on the fundamental, most on sines 3-6.
    static constexpr std::array<float, numSines> chiffWeight{0.0f, 0.15f, 0.5f, 0.7f, 0.7f, 0.6f, 0.5f, 0.4f, 0.3f};
    // S5.44 H: per-sine gains from Key tilt (per octave from C4: sine 9 x 2 at +100 %, linear in dB over the sines,
    // within -24 / +12 dB), Velocity (soft notes lose the upper sines: sine k x (1 - amount x (1 - vel) x k / 8)) and
    // Vary (each level within +-20 % x Vary, drawn at the note-on).
    void gains(const AdditiveParams& p, double semitones) noexcept {
        const double oct = semitones / 12.0;
        for (std::size_t i = 0; i < gain.size(); ++i) {
            const double pos = static_cast<double>(i) / 8.0;
            double g = p.keyTilt != 0.0f ? std::exp2(std::clamp(static_cast<double>(p.keyTilt) * oct * pos, -4.0, 2.0)) : 1.0;
            if (p.velocity > 0.0f) g *= std::max(0.0, 1.0 - static_cast<double>(p.velocity) * (1.0 - vel) * pos);
            if (p.vary > 0.0f) g *= 1.0 + 0.2 * static_cast<double>(p.vary) * varyDraw[i];
            gain[i] = static_cast<float>(g);
        }
    }
    float random() noexcept {                            // -1..+1, xorshift32
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return static_cast<float>(rng) / 2147483648.0f - 1.0f;
    }
    // S5.44 D: each sine's gain between 1 and 1 - depth, faded in as the LFO Delay (S5.24): nothing for the first
    // half, then a linear fade to full at the delay.
    void updateLfo(const AdditiveParams& p) noexcept {
        const double t = static_cast<double>(sinceOn) / sampleRate;
        for (std::size_t i = 0; i < lfoGain.size(); ++i) {
            const float depth = p.table[static_cast<std::size_t>(AddRow::LfoDepth)][i];
            if (!(depth > 0.0f)) { lfoGain[i] = 1.0f; continue; }
            const double d = static_cast<double>(p.table[static_cast<std::size_t>(AddRow::LfoDelay)][i]);
            const float fade = !(d > 0.0) ? 1.0f : static_cast<float>(std::clamp((t - 0.5 * d) / (0.5 * d), 0.0, 1.0));
            double lp = lfoPhase + lfoPhaseSpread * static_cast<double>(i);
            lp -= std::floor(lp);
            lfoGain[i] = 1.0f - depth * fade * 0.5f * (1.0f - tableSine(lp));
        }
        lfoPhase += static_cast<double>(p.lfoRate) * lfoBlock / sampleRate;
        lfoPhase -= std::floor(lfoPhase);
        lfoCountdown = lfoBlock;
        // S5.44 H Vibrato: the pitch of all nine, faded in as the LFO Delay; Depth 0 = exactly 1.
        if (p.vibDepth > 0.0f) {
            const double d = static_cast<double>(p.vibDelay);
            const double fade = !(d > 0.0) ? 1.0 : std::clamp((t - 0.5 * d) / (0.5 * d), 0.0, 1.0);
            const double semis = static_cast<double>(p.vibDepth * AdditiveParams::vibMaxSemis) * fade * static_cast<double>(tableSine(vibPhase));
            vibMul = std::exp2(semis / 12.0);
            for (std::size_t i = 0; i < inc.size(); ++i) incV[i] = inc[i] * vibMul;
            vibPhase += static_cast<double>(p.vibRate) * lfoBlock / sampleRate;
            vibPhase -= std::floor(vibPhase);
        } else if (vibMul != 1.0) {
            vibMul = 1.0;
            incV = inc;
        }
    }

    std::array<Adsr, numSines> env;
    std::array<double, numSines> inc{}, incV{};      // incV: inc x the vibrato (S5.44 H)
    std::array<float, numSines> lfoGain{1, 1, 1, 1, 1, 1, 1, 1, 1};
    std::array<float, numSines> gain{1, 1, 1, 1, 1, 1, 1, 1, 1};   // S5.44 H: Key tilt x Velocity x Vary
    std::array<float, numSines> varyDraw{};
    float vel = 1.0f, lastTilt = 0.0f, chiffA = 0.0f, chiffB = 0.0f;
    float chiffFastMul = 1.0f, chiffSlowMul = 1.0f;
    double vibPhase = 0.0, vibMul = 1.0;
    bool macros = false, gainsOn = false;
    std::uint32_t rng = 0x9E3779B9u;
    double lastSemitones = 1e9;
    SinesSet lastSet = SinesSet::Harmonic;
    int lfoCountdown = 0;
    std::array<double, numSines> phase{};
    double lfoPhase = 0.0, sampleRate = 48000.0;
    std::int64_t sinceOn = 0;
};

} // namespace lmw::dsp
