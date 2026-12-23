// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.44 (Phase 77): ADDITIVE — 9 sines per voice at the ratios of a Set (S5.34), each with its own DADSR
// (the ENV code, S5.43: a Delay per sine, curves shared) and its own amplitude LFO (depth, delay per sine; one Rate,
// the sines' phases spread). Phase 78 (S5.44 H): the macros Spread, Chiff, Key tilt, Velocity, Vary and Vibrato; each
// at 0 changes nothing (bit-identical). Phase 79 (S5.44 I): Breath (noise through a band filter at the pitch x Tone,
// its own envelope), Fill (harmonics above sine 9 on sine 9's envelope and LFO) and the CV inputs additive.bright and
// additive.mix; each at 0 / unpatched changes nothing. Phase 83 (S5.44 O): Custom ratios — additive.custom On plays the
// sines at their own ratios (additive.ratio1..9, 0.25-16, Init 1-9) instead of the Set's; Fill then adds nothing.
// Pure C++, no JUCE; audio thread, no allocation.
#pragma once
#include "dsp/Adsr.h"
#include "dsp/Oscillator.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace lmw::dsp
{

// The table's rows (Spec S5.44 C): 8 values per sine.
enum class AddRow
{
    Level = 0,
    Delay,
    Attack,
    Decay,
    Sustain,
    Release,
    LfoDepth,
    LfoDelay
};
inline constexpr int addRows = 8;
inline constexpr std::array<const char*, addRows> addRowNames{"Level",   "Delay",   "Attack",    "Decay",
                                                              "Sustain", "Release", "LFO depth", "LFO delay"};
inline constexpr std::array<const char*, addRows> addRowKeys{"level",   "delay",   "attack",   "decay",
                                                             "sustain", "release", "lfodepth", "lfodelay"};

// Each row's range (times in seconds) and its Init value (Spec S5.44 K: Init = the 1st sine only, organ-like gate).
struct AddRowRange
{
    float lo, hi, init;
    bool time;
};

inline constexpr std::array<AddRowRange, addRows> addRowRange{
    {{0.0f, 1.0f, 0.0f, false},   // Level (sine 1: 1, see addInitValue)
     {0.0f, 5.0f, 0.0f, true},    // Delay
     {0.0f, 5.0f, 0.01f, true},   // Attack
     {0.0f, 5.0f, 0.3f, true},    // Decay
     {0.0f, 1.0f, 1.0f, false},   // Sustain
     {0.0f, 10.0f, 0.3f, true},   // Release
     {0.0f, 1.0f, 0.0f, false},   // LFO depth
     {0.0f, 5.0f, 0.0f, true}}};  // LFO delay

inline constexpr float addInitValue(int row, int sine) noexcept
{
    return row == static_cast<int>(AddRow::Level) ? (sine == 0 ? 1.0f : 0.0f)
                                                  : addRowRange[static_cast<std::size_t>(row)].init;
}

// Spec S5.44 I Fill: how many harmonics above sine 9 a Set has (Bell none).
inline constexpr int fillMax = 15;

inline constexpr int fillCount(SinesSet s) noexcept
{
    return s == SinesSet::Bell ? 0 : fillMax;
}

struct AdditiveParams
{
    bool on = false;                                                   // additive.on [Off]: nothing computed
    float level = 1.0f;                                                // additive.level 0..1
    SinesSet set = SinesSet::Harmonic;                                 // additive.set [Harmonic]
    float lfoRate = 5.0f;                                              // additive.lforate (Hz)
    float attackCurve = 0.0f, decayCurve = 0.0f, releaseCurve = 0.0f;  // shared, -1..+1
    std::array<std::array<float, numSines>, addRows> table = []
    {
        std::array<std::array<float, numSines>, addRows> t{};
        for (int r = 0; r < addRows; ++r)
        {
            for (int k = 0; k < numSines; ++k)
            {
                t[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)] = addInitValue(r, k);
            }
        }
        return t;
    }();
    // Spec S5.44 H (Phase 78): the macros, all 0 = off.
    float spread = 0.0f;    // additive.spread 0..1: sine k starts k/8 x spreadMax later (higher sines later)
    float chiff = 0.0f;     // additive.chiff 0..1: a short burst on the upper sines at each note-on
    float keyTilt = 0.0f;   // additive.keytilt -1..+1: per octave from C4 the upper sines louder (+) or softer (-)
    float velocity = 0.0f;  // additive.velocity 0..1: soft notes darker and slower to start, hard ones brighter, faster
    float vary = 0.0f;      // additive.vary 0..1: per note A, D, R (as ENV Vary) and each sine's level a little random
    float vibDepth = 0.0f;  // additive.vibdepth 0..1: pitch of all nine, 100 % = +-vibMaxSemis
    float vibDelay = 0.0f;  // additive.vibdelay 0..5 s: faded in as the LFO Delay (S5.24)
    float vibRate = 5.5f;   // additive.vibrate (Hz)
    // Spec S5.44 I (Phase 79): Breath and Fill, 0 = off.
    float breath = 0.0f;       // additive.breath 0..1: band noise level
    float breathTone = 2.0f;   // additive.breathtone 1..8: the band's centre, x the pitch
    float breathWidth = 3.0f;  // additive.breathwidth 0.5..20: the band's Q
    float breathAttack = 0.02f, breathDecay = 0.3f, breathSustain = 0.3f, breathRelease = 0.2f;  // its own envelope
    float fill = 0.0f;  // additive.fill 0..1: harmonics above sine 9 (S5.44 I)
    // Spec S5.44 O (Phase 83): Custom ratios; Off = the Set's (as before).
    bool custom = false;                                           // additive.custom [Off]
    std::array<float, numSines> ratio{1, 2, 3, 4, 5, 6, 7, 8, 9};  // additive.ratio1..9, 0.25..16 [1..9]
    static constexpr float ratioLo = 0.25f, ratioHi = 16.0f;
    static constexpr float spreadMax = 0.25f;   // s, for sine 9 at Spread 100 %
    static constexpr float vibMaxSemis = 0.5f;  // Vibrato 100 % = +-50 cents

    float at(AddRow r, int k) const noexcept
    {
        return table[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)];
    }

    bool fills() const noexcept
    {
        return !custom && fillCount(set) > 0;
    }  // S5.44 I, O: Fill has harmonics to add
};

// Spec S5.44 I Fill: the harmonics above sine 9, as multiples of the Set's fundamental. Harmonic and Organ 10-24,
// Odd 19, 21 ... 47; Bell none (fillCount 0). Harmonic n sounds at Fill x (sine 9's ratio / n) on sine 9's envelope.
// For a given Set and highest harmonic (those at or above 0.45 x the sample rate left out) their sum is one fixed
// waveform: one cycle of it is a shared table (Harmonic / Organ and Odd, 15 lengths each; built once at prepare), read
// at the fundamental's phase, so the 15 partials cost about one table sine.
inline constexpr double fillRatio(SinesSet s, int j) noexcept
{
    return s == SinesSet::Odd ? 19.0 + 2.0 * j : 10.0 + j;
}

inline constexpr std::size_t fillTableSize = 4096;
// [odd][count - 1]: one cycle of sum over the first `count` harmonics n of the family of sin(n x) / n.
using FillTables = std::array<std::array<std::array<float, fillTableSize + 1>, fillMax>, 2>;

inline const FillTables& fillTables()
{
    static const auto tables = []
    {
        auto t = std::make_unique<FillTables>();
        for (int odd = 0; odd < 2; ++odd)
        {
            std::vector<double> acc(fillTableSize + 1, 0.0);
            for (int c = 0; c < fillMax; ++c)
            {
                const double n = fillRatio(odd != 0 ? SinesSet::Odd : SinesSet::Harmonic, c);
                auto& row = (*t)[static_cast<std::size_t>(odd)][static_cast<std::size_t>(c)];
                for (std::size_t i = 0; i <= fillTableSize; ++i)
                {
                    acc[i] += std::sin(2.0 * 3.14159265358979323846 * n * static_cast<double>(i) /
                                       static_cast<double>(fillTableSize)) /
                              n;
                    row[i] = static_cast<float>(acc[i]);
                }
            }
        }
        return t;
    }();
    return *tables;
}

// One voice's nine sines.
class AdditiveVoice
{
public:
    static constexpr double lfoPhaseSpread = 0.381966;  // 1 - 1/golden ratio: sine k's LFO starts k x this cycle later

    void prepare(double sr) noexcept
    {
        sampleRate = sr;
        const auto seed = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(this) >> 4) * 2246822519u;
        for (std::size_t k = 0; k < env.size(); ++k)
        {
            env[k].setSampleRate(sr);
            env[k].reset();
            env[k].setSeed(seed + static_cast<std::uint32_t>(k) * 0x9E3779B9u);
        }
        phase.fill(0.0);
        lfoPhase = 0.0;
        sinceOn = 0;
        lastSemitones = 1e9;
        lfoCountdown = 0;
        rng = seed ^ 0x85EBCA6Bu;
        if (rng == 0)
        {
            rng = 1;
        }
        chiffFastMul = static_cast<float>(std::exp(-1.0 / (0.001 * sr)));
        chiffSlowMul = static_cast<float>(std::exp(-1.0 / (0.025 * sr)));
        chiffA = chiffB = 0.0f;
        vibPhase = 0.0;
        vibMul = 1.0;
        gain.fill(1.0f);
        breathEnv.setSampleRate(sr);
        breathEnv.reset();
        bpS1 = bpS2 = 0.0f;
        breathRng = seed ^ 0x27D4EB2Fu;
        if (breathRng == 0)
        {
            breathRng = 1;
        }
        fillTab = &fillTables();
        fillRow = nullptr;
        fillPhase = 0.0;
        fillInc = 0.0;
        fillWSum = 0.0f;
        cvGain.fill(1.0f);
        cvOn = false;  // built here, not on the audio thread
    }

    // The table into the envelopes (each block; a sustain change glides as in the ENV).
    // S5.44 H: Spread adds to each sine's Delay, Velocity scales the attacks, Vary goes to the envelopes.
    void set(const AdditiveParams& p) noexcept
    {
        const float attackMul = p.velocity > 0.0f ? 1.0f + p.velocity * (1.0f - 2.0f * vel) * 0.75f : 1.0f;
        for (int k = 0; k < numSines; ++k)
        {
            auto& e = env[static_cast<std::size_t>(k)];
            const float spreadDelay =
                p.spread > 0.0f ? p.spread * AdditiveParams::spreadMax * static_cast<float>(k) / 8.0f : 0.0f;
            e.setShape(p.at(AddRow::Delay, k) + spreadDelay, p.vary, p.attackCurve, p.decayCurve, p.releaseCurve);
            e.setParameters(p.at(AddRow::Attack, k) * attackMul, p.at(AddRow::Decay, k), p.at(AddRow::Sustain, k),
                            p.at(AddRow::Release, k));
        }
        macros = p.chiff > 0.0f || p.keyTilt != 0.0f || p.velocity > 0.0f || p.vary > 0.0f || p.vibDepth > 0.0f;
        breathOn = p.breath > 0.0f;  // S5.44 I: its envelope only while Breath is up
        if (breathOn)
        {
            breathEnv.setShape(0.0f, p.vary, p.attackCurve, p.decayCurve, p.releaseCurve);
            breathEnv.setParameters(p.breathAttack * attackMul, p.breathDecay, p.breathSustain, p.breathRelease);
        }
        else if (breathEnv.isActive())
        {
            breathEnv.reset();
        }
        if (p.custom != lastCustom || (p.custom && p.ratio != lastRatio))
        {  // S5.44 O: the frequencies again
            lastCustom = p.custom;
            lastRatio = p.ratio;
            lastSemitones = 1e9;
        }
    }

    // velocity 0..1 (S5.44 H Velocity); a gate from another source plays with the voice's last key velocity.
    void noteOn(float velocity = 1.0f) noexcept
    {
        bool any = false;
        for (const auto& e : env)
        {
            any = any || e.isActive();
        }
        if (!any)
        {
            phase.fill(0.0);
            fillPhase = 0.0;
            lfoPhase = 0.0;
            vibPhase = 0.0;
            lfoCountdown = 0;
        }  // a fresh note starts in phase; a retrigger keeps it (no click)
        for (auto& e : env)
        {
            e.noteOn();
        }
        if (breathOn)
        {
            breathEnv.noteOn();  // S5.44 I
        }
        sinceOn = 0;
        lfoCountdown = 0;
        vel = std::clamp(velocity, 0.0f, 1.0f);
        for (auto& r : varyDraw)
        {
            r = random();  // S5.44 H Vary: this note's level offsets (used only with Vary > 0)
        }
        chiffA = chiffB = 1.0f;  // S5.44 H Chiff: the burst starts again
        lastSemitones = 1e9;     // the per-sine gains again (velocity, vary)
    }

    void noteOff() noexcept
    {
        for (auto& e : env)
        {
            e.noteOff();
        }
        if (breathOn)
        {
            breathEnv.noteOff();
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
        return breathOn && breathEnv.isActive();
    }

    const Adsr& breathEnvelope() const noexcept
    {
        return breathEnv;
    }

    const Adsr& envelope(int k) const noexcept
    {
        return env[static_cast<std::size_t>(k)];
    }

    // One sample. semitones: the pitch from C4 (keys.pitch x 12 plus FM). Sines with level 0 or a silent envelope,
    // and those at or above 0.45 x the sample rate, are not computed (Spec S5.44 M). The frequencies are worked out
    // again only when the pitch or the Set changes, the LFO gains every lfoBlock samples. bright and mix: the CV inputs
    // additive.bright and additive.mix (S5.44 I; 0 while unpatched), taken every lfoBlock samples.
    float next(const AdditiveParams& p, double semitones, float bright = 0.0f, float mix = 0.0f) noexcept
    {
        if (semitones != lastSemitones || p.set != lastSet || macros != gainsOn || (macros && p.keyTilt != lastTilt))
        {
            lastSemitones = semitones;
            lastSet = p.set;
            lastTilt = p.keyTilt;
            gainsOn = macros;
            f0 = 261.6255653005986 * std::exp2(semitones / 12.0);
            const auto& setRatio = sinesRatios[static_cast<std::size_t>(p.set)];
            std::array<double, numSines> ratio{};  // S5.44 O: the Custom ratios (clamped) or the Set's
            for (std::size_t i = 0; i < ratio.size(); ++i)
            {
                ratio[i] = p.custom ? static_cast<double>(
                                          std::isfinite(p.ratio[i])
                                              ? std::clamp(p.ratio[i], AdditiveParams::ratioLo, AdditiveParams::ratioHi)
                                              : 1.0f)
                                    : setRatio[i];
            }
            for (std::size_t i = 0; i < inc.size(); ++i)
            {
                const double hz = f0 * ratio[i];
                inc[i] = hz < 0.45 * sampleRate ? hz / sampleRate : 0.0;  // 0: left out
            }
            for (std::size_t i = 0; i < inc.size(); ++i)
            {
                incV[i] = inc[i] * vibMul;  // S5.44 H: vibrato (1 = exact)
            }
            {  // S5.44 I Fill: which table (how many harmonics fit), their levels' sum
                int count = 0;
                double sumW = 0.0;
                fillTop = ratio[8];
                while (p.fills() && count < fillCount(p.set) && f0 * fillRatio(p.set, count) < 0.45 * sampleRate)
                {
                    sumW += fillTop / fillRatio(p.set, count++);
                }
                fillRow = count > 0 && fillTab != nullptr
                              ? (*fillTab)[p.set == SinesSet::Odd ? 1 : 0][static_cast<std::size_t>(count - 1)].data()
                              : nullptr;
                fillWSum = static_cast<float>(sumW);
                fillInc = f0 / sampleRate;
            }
            breathHz = -1.0;  // the band again
            if (macros)
            {
                gains(p, semitones);
            }
            else
            {
                gain.fill(1.0f);
            }
        }
        if (lfoCountdown <= 0)
        {
            cvBright = bright;
            cvMix = mix;
            updateLfo(p);
        }
        --lfoCountdown;
        if (sinceOn < (std::int64_t{1} << 40))
        {
            ++sinceOn;
        }
        // S5.44 H Chiff: exp(-t / 25 ms) - exp(-t / 1 ms), a quick swell and a short fall (peak about 0.86 at 3.5 ms).
        float burst = 0.0f;
        if (p.chiff > 0.0f && chiffB > 1e-3f)
        {  // to -60 dB (170 ms)
            chiffA *= chiffFastMul;
            chiffB *= chiffSlowMul;
            burst = p.chiff * (chiffB - chiffA);
        }
        float sum = 0.0f, weight = 0.0f;
        if (burst <= 0.0f)
        {
            for (std::size_t i = 0; i < inc.size(); ++i)
            {
                const float e = env[i].next();
                const float level = p.table[0][i] * gain[i] * cvGain[i];
                weight += level;
                if (level <= 0.0f || e <= 0.0f || incV[i] <= 0.0)
                {
                    continue;
                }
                sum += level * e * lfoGain[i] * tableSineUnit(phase[i]);
                phase[i] += incV[i];
                if (phase[i] >= 1.0)
                {
                    phase[i] -= 1.0;
                }
            }
        }
        else
        {  // S5.44 H Chiff: the burst also sounds sines at Level 0
            for (std::size_t i = 0; i < inc.size(); ++i)
            {
                const float e = env[i].next();
                const float level = p.table[0][i] * gain[i] * cvGain[i];
                weight += level;
                const float b = burst * chiffWeight[i];
                const bool on = level > 0.0f && e > 0.0f;
                if ((!on && b <= 0.0f) || incV[i] <= 0.0)
                {
                    continue;
                }
                const float s = tableSineUnit(phase[i]);
                if (on)
                {
                    sum += level * e * lfoGain[i] * s;
                }
                sum += b * s;
                phase[i] += incV[i];
                if (phase[i] >= 1.0)
                {
                    phase[i] -= 1.0;
                }
            }
        }
        if (p.fill > 0.0f && p.fills())
        {
            sum += nextFill(p, weight);  // S5.44 I; none with Custom (O)
        }
        float out = p.level * (weight > 1.0f ? sum / weight : sum);  // as Sines: the peak never above Level
        if (breathOn)
        {
            out += p.level * nextBreath(p);  // S5.44 I: on top, not in the weight
        }
        return out;
    }

private:
    // S5.44 I Fill: harmonic n at Fill x (sine 9's ratio / n) x sine 9's macro gain, on sine 9's envelope and LFO
    // (its level adds to the weight, so the peak stays at Level). additive.bright moves Fill by (1 + v).
    float nextFill(const AdditiveParams& p, float& weight) noexcept
    {
        const float amount =
            p.fill * std::max(0.0f, 1.0f + (std::isfinite(cvBright) ? std::clamp(cvBright, -1.0f, 1.0f) : 0.0f)) *
            gain[8];
        if (!(amount > 0.0f) || fillRow == nullptr)
        {
            return 0.0f;
        }
        weight += amount * fillWSum;
        const float e = env[8].getLevel();
        const double x = fillPhase * static_cast<double>(fillTableSize);
        const auto i = std::min(static_cast<std::size_t>(x), fillTableSize - 1);
        const float f = static_cast<float>(x - static_cast<double>(i));
        const float wave = fillRow[i] + (fillRow[i + 1] - fillRow[i]) * f;
        fillPhase += fillInc * vibMul;  // the fundamental's phase, with the vibrato
        if (fillPhase >= 1.0)
        {
            fillPhase -= 1.0;
        }
        return e > 0.0f ? amount * static_cast<float>(fillTop) * wave * e * lfoGain[8] : 0.0f;
    }

    // S5.44 I Breath: white noise through a band filter (state variable, unity gain at the centre) at the pitch x Tone
    // with Q = Width, scaled by sqrt(Q) so a narrow band is not much softer, on its own envelope.
    float nextBreath(const AdditiveParams& p) noexcept
    {
        const float e = breathEnv.next();
        if (e <= 0.0f)
        {
            return 0.0f;
        }
        if (breathHz != static_cast<double>(p.breathTone) * f0 || p.breathWidth != lastWidth)
        {
            breathHz = static_cast<double>(p.breathTone) * f0;
            lastWidth = p.breathWidth;
            const double fc = std::clamp(breathHz, 20.0, 0.45 * sampleRate);
            bpG = static_cast<float>(std::tan(3.14159265358979323846 * fc / sampleRate));
            bpK = 1.0f / std::clamp(p.breathWidth, 0.5f, 20.0f);
            bpA1 = 1.0f / (1.0f + bpG * (bpG + bpK));
            bpNorm = std::sqrt(bpK);  // k (unity at the centre) x sqrt(Q)
        }
        breathRng ^= breathRng << 13;
        breathRng ^= breathRng >> 17;
        breathRng ^= breathRng << 5;
        const float white = static_cast<float>(breathRng) / 2147483648.0f - 1.0f;
        const float v1 = bpA1 * (bpS1 + bpG * (white - bpS2));  // TPT state variable filter (Zavalishin)
        const float v2 = bpS2 + bpG * v1;
        bpS1 = 2.0f * v1 - bpS1;
        bpS2 = 2.0f * v2 - bpS2;
        return p.breath * e * bpNorm * v1;
    }

    static constexpr int lfoBlock = 16;  // 3 kHz control rate at 48 kHz
    // S5.44 H Chiff: the burst's share per sine — none on the fundamental, most on sines 3-6.
    static constexpr std::array<float, numSines> chiffWeight{0.0f, 0.15f, 0.5f, 0.7f, 0.7f, 0.6f, 0.5f, 0.4f, 0.3f};

    // S5.44 H: per-sine gains from Key tilt (per octave from C4: sine 9 x 2 at +100 %, linear in dB over the sines,
    // within -24 / +12 dB), Velocity (soft notes lose the upper sines: sine k x (1 - amount x (1 - vel) x k / 8)) and
    // Vary (each level within +-20 % x Vary, drawn at the note-on).
    void gains(const AdditiveParams& p, double semitones) noexcept
    {
        const double oct = semitones / 12.0;
        for (std::size_t i = 0; i < gain.size(); ++i)
        {
            const double pos = static_cast<double>(i) / 8.0;
            double g =
                p.keyTilt != 0.0f ? std::exp2(std::clamp(static_cast<double>(p.keyTilt) * oct * pos, -4.0, 2.0)) : 1.0;
            if (p.velocity > 0.0f)
            {
                g *= std::max(0.0, 1.0 - static_cast<double>(p.velocity) * (1.0 - vel) * pos);
            }
            if (p.vary > 0.0f)
            {
                g *= 1.0 + 0.2 * static_cast<double>(p.vary) * varyDraw[i];
            }
            gain[i] = static_cast<float>(g);
        }
    }

    float random() noexcept
    {  // -1..+1, xorshift32
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return static_cast<float>(rng) / 2147483648.0f - 1.0f;
    }

    // S5.44 D: each sine's gain between 1 and 1 - depth, faded in as the LFO Delay (S5.24): nothing for the first
    // half, then a linear fade to full at the delay.
    void updateLfo(const AdditiveParams& p) noexcept
    {
        const double t = static_cast<double>(sinceOn) / sampleRate;
        for (std::size_t i = 0; i < lfoGain.size(); ++i)
        {
            const float depth = p.table[static_cast<std::size_t>(AddRow::LfoDepth)][i];
            if (!(depth > 0.0f))
            {
                lfoGain[i] = 1.0f;
                continue;
            }
            const double d = static_cast<double>(p.table[static_cast<std::size_t>(AddRow::LfoDelay)][i]);
            const float fade = !(d > 0.0) ? 1.0f : static_cast<float>(std::clamp((t - 0.5 * d) / (0.5 * d), 0.0, 1.0));
            double lp = lfoPhase + lfoPhaseSpread * static_cast<double>(i);
            lp -= std::floor(lp);
            lfoGain[i] = 1.0f - depth * fade * 0.5f * (1.0f - tableSine(lp));
        }
        lfoPhase += static_cast<double>(p.lfoRate) * lfoBlock / sampleRate;
        lfoPhase -= std::floor(lfoPhase);
        lfoCountdown = lfoBlock;
        // S5.44 I: additive.bright (sine k x 2^(v x 2 x k/8), within -1..+1) and additive.mix (sine k x
        // clamp(1 + v x (k/4 - 1), 0, 2)); both 0 = exactly 1.
        if (cvBright != 0.0f || cvMix != 0.0f)
        {
            const float b = std::isfinite(cvBright) ? std::clamp(cvBright, -1.0f, 1.0f) : 0.0f;
            const float m = std::isfinite(cvMix) ? std::clamp(cvMix, -1.0f, 1.0f) : 0.0f;
            for (std::size_t i = 0; i < cvGain.size(); ++i)
            {
                const float pos = static_cast<float>(i) / 8.0f;
                cvGain[i] = std::exp2(b * 2.0f * pos) *
                            std::clamp(1.0f + m * (static_cast<float>(i) / 4.0f - 1.0f), 0.0f, 2.0f);
            }
            cvOn = true;
        }
        else if (cvOn)
        {
            cvGain.fill(1.0f);
            cvOn = false;
        }
        // S5.44 H Vibrato: the pitch of all nine, faded in as the LFO Delay; Depth 0 = exactly 1.
        if (p.vibDepth > 0.0f)
        {
            const double d = static_cast<double>(p.vibDelay);
            const double fade = !(d > 0.0) ? 1.0 : std::clamp((t - 0.5 * d) / (0.5 * d), 0.0, 1.0);
            const double semis = static_cast<double>(p.vibDepth * AdditiveParams::vibMaxSemis) * fade *
                                 static_cast<double>(tableSine(vibPhase));
            vibMul = std::exp2(semis / 12.0);
            for (std::size_t i = 0; i < inc.size(); ++i)
            {
                incV[i] = inc[i] * vibMul;
            }
            vibPhase += static_cast<double>(p.vibRate) * lfoBlock / sampleRate;
            vibPhase -= std::floor(vibPhase);
        }
        else if (vibMul != 1.0)
        {
            vibMul = 1.0;
            incV = inc;
        }
    }

    std::array<Adsr, numSines> env;
    std::array<double, numSines> inc{}, incV{};  // incV: inc x the vibrato (S5.44 H)
    std::array<float, numSines> lfoGain{1, 1, 1, 1, 1, 1, 1, 1, 1};
    std::array<float, numSines> gain{1, 1, 1, 1, 1, 1, 1, 1, 1};  // S5.44 H: Key tilt x Velocity x Vary
    std::array<float, numSines> varyDraw{};
    float vel = 1.0f, lastTilt = 0.0f, chiffA = 0.0f, chiffB = 0.0f;
    float chiffFastMul = 1.0f, chiffSlowMul = 1.0f;
    double vibPhase = 0.0, vibMul = 1.0;
    bool macros = false, gainsOn = false;
    std::uint32_t rng = 0x9E3779B9u;
    double lastSemitones = 1e9;
    SinesSet lastSet = SinesSet::Harmonic;
    bool lastCustom = false;  // S5.44 O
    std::array<float, numSines> lastRatio{1, 2, 3, 4, 5, 6, 7, 8, 9};
    int lfoCountdown = 0;
    std::array<double, numSines> phase{};
    double lfoPhase = 0.0, sampleRate = 48000.0;
    // S5.44 I
    std::array<float, numSines> cvGain{1, 1, 1, 1, 1, 1, 1, 1, 1};  // additive.bright x additive.mix
    float cvBright = 0.0f, cvMix = 0.0f;
    bool cvOn = false, breathOn = false;
    const FillTables* fillTab = nullptr;
    const float* fillRow = nullptr;  // this pitch's table (nullptr: none fits, or Bell)
    float fillWSum = 0.0f;           // sum of its levels at Fill 100 % (sine 9's ratio / n)
    double fillPhase = 0.0, fillInc = 0.0, fillTop = 9.0;
    Adsr breathEnv;
    std::uint32_t breathRng = 0x27D4EB2Fu;
    double f0 = 261.6255653005986, breathHz = -1.0;
    float lastWidth = -1.0f, bpG = 0.0f, bpK = 1.0f, bpA1 = 1.0f, bpNorm = 1.0f, bpS1 = 0.0f, bpS2 = 0.0f;
    std::int64_t sinceOn = 0;
};

}  // namespace lmw::dsp
