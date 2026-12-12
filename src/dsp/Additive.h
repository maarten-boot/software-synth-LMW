// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.44 (Phase 77): ADDITIVE — 9 sines per voice at the ratios of a Set (S5.34), each with its own DADSR
// (the ENV code, S5.43: a Delay per sine, curves shared) and its own amplitude LFO (depth, delay per sine; one Rate,
// the sines' phases spread). Pure C++, no JUCE; audio thread, no allocation.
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
    }
    // The table into the envelopes (each block; a sustain change glides as in the ENV).
    void set(const AdditiveParams& p) noexcept {
        for (int k = 0; k < numSines; ++k) {
            auto& e = env[static_cast<std::size_t>(k)];
            e.setShape(p.at(AddRow::Delay, k), 0.0f, p.attackCurve, p.decayCurve, p.releaseCurve);
            e.setParameters(p.at(AddRow::Attack, k), p.at(AddRow::Decay, k), p.at(AddRow::Sustain, k), p.at(AddRow::Release, k));
        }
    }
    void noteOn() noexcept {
        bool any = false;
        for (const auto& e : env) any = any || e.isActive();
        if (!any) { phase.fill(0.0); lfoPhase = 0.0; lfoCountdown = 0; }   // a fresh note starts in phase; a retrigger keeps it (no click)
        for (auto& e : env) e.noteOn();
        sinceOn = 0; lfoCountdown = 0;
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
        if (semitones != lastSemitones || p.set != lastSet) {
            lastSemitones = semitones; lastSet = p.set;
            const double f0 = 261.6255653005986 * std::exp2(semitones / 12.0);
            const auto& ratio = sinesRatios[static_cast<std::size_t>(p.set)];
            for (std::size_t i = 0; i < inc.size(); ++i) {
                const double hz = f0 * ratio[i];
                inc[i] = hz < 0.45 * sampleRate ? hz / sampleRate : 0.0;   // 0: left out
            }
        }
        if (lfoCountdown <= 0) updateLfo(p);
        --lfoCountdown;
        if (sinceOn < (std::int64_t{1} << 40)) ++sinceOn;
        float sum = 0.0f, weight = 0.0f;
        for (std::size_t i = 0; i < inc.size(); ++i) {
            const float e = env[i].next();
            const float level = p.table[0][i];
            weight += level;
            if (level <= 0.0f || e <= 0.0f || inc[i] <= 0.0) continue;
            sum += level * e * lfoGain[i] * tableSine(phase[i]);
            phase[i] += inc[i];
            if (phase[i] >= 1.0) phase[i] -= 1.0;
        }
        return p.level * (weight > 1.0f ? sum / weight : sum);   // as Sines: the peak never above Level
    }

private:
    static constexpr int lfoBlock = 16;                  // 3 kHz control rate at 48 kHz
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
    }

    std::array<Adsr, numSines> env;
    std::array<double, numSines> inc{};
    std::array<float, numSines> lfoGain{1, 1, 1, 1, 1, 1, 1, 1, 1};
    double lastSemitones = 1e9;
    SinesSet lastSet = SinesSet::Harmonic;
    int lfoCountdown = 0;
    std::array<double, numSines> phase{};
    double lfoPhase = 0.0, sampleRate = 48000.0;
    std::int64_t sinceOn = 0;
};

} // namespace lmw::dsp
