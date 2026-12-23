// SPDX-License-Identifier: AGPL-3.0-or-later
// Linear ADSR envelope (Spec S5.1). Times in seconds, sustain 0..1. RT-safe.
// Spec S5.43: a Delay before the attack, Vary (random A, D, R per note) and a curve per segment; with Delay 0,
// Vary 0 and the curves 0 the code below runs as before (bit-identical).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lmw::dsp
{

class Adsr
{
public:
    enum class Stage
    {
        Idle,
        Attack,
        Decay,
        Sustain,
        Release,
        Delay
    };

    // Spec S5.43: the curve of a segment at progress p (0..1): p ^ 2^(-3c), c -1..+1 (from -100..+100 %):
    // + fast then slow, - slow then fast; 0 straight. Rising segments use it as is, falling ones as 1 - level.
    static float shape(float p, float c) noexcept
    {
        return std::pow(std::clamp(p, 0.0f, 1.0f), std::exp2(-3.0f * std::clamp(c, -1.0f, 1.0f)));
    }

    static constexpr float varyRange = 0.25f;  // Vary 100 %: A, D, R each within +-25 %

    void setSampleRate(double sr) noexcept
    {
        sampleRate = sr;
        sustainStep = 1.0f / static_cast<float>(0.02 * sr);
    }

    // Spec S5.43: delay in seconds, vary 0..1, curves -1..+1 (attack, decay, release).
    void setShape(float delaySec, float varyAmount, float attackCurve, float decayCurve, float releaseCurve) noexcept
    {
        delay = std::max(0.0f, delaySec);
        vary = std::clamp(varyAmount, 0.0f, 1.0f);
        curveA = attackCurve;
        curveD = decayCurve;
        curveR = releaseCurve;
    }

    void setSeed(std::uint32_t s) noexcept
    {
        rng = s != 0 ? s : 0x9E3779B9u;
    }  // per voice: different Vary draws

    void setParameters(float a, float d, float s, float r) noexcept
    {
        attack = a;
        decay = d;
        sustain = std::clamp(s, 0.0f, 1.0f);
        release = r;
        // A sustain change on a held note glides in next() (Spec S5a.3) instead of jumping.
    }

    // Retriggers from the current level (no jump to 0 -> no click).
    void noteOn() noexcept
    {
        if (vary > 0.0f)
        {  // S5.43: this note's own A, D, R
            varyA = 1.0f + varyRange * vary * random();
            varyD = 1.0f + varyRange * vary * random();
            varyR = 1.0f + varyRange * vary * random();
        }
        else
        {
            varyA = varyD = varyR = 1.0f;
        }
        segStart = level;
        progress = 0.0f;
        if (delay > 0.0f)
        {
            stage = Stage::Delay;
            delayLeft = static_cast<long long>(std::llround(delay * sampleRate));
            return;
        }
        stage = Stage::Attack;
    }

    void noteOff() noexcept
    {
        if (stage == Stage::Idle)
        {
            return;
        }
        if (stage == Stage::Delay && level <= 0.0f)
        {
            stage = Stage::Idle;
            return;
        }  // S5.43: released in the delay: silent
        stage = Stage::Release;
        const float r = release * varyR;
        releaseStep = r > 0.0f ? level / static_cast<float>(r * sampleRate) : level;
        segStart = level;
        progress = 0.0f;
    }

    void reset() noexcept
    {
        stage = Stage::Idle;
        level = 0.0f;
    }

    float next() noexcept
    {
        switch (stage)
        {
            case Stage::Idle: return 0.0f;
            case Stage::Delay:  // S5.43: hold the level, then the attack
                if (--delayLeft <= 0)
                {
                    stage = Stage::Attack;
                    segStart = level;
                    progress = 0.0f;
                }
                break;
            case Stage::Attack:
            {
                const float a = attack * varyA;
                if (curveA == 0.0f)
                {
                    level += a > 0.0f ? 1.0f / static_cast<float>(a * sampleRate) : 1.0f;
                }
                else
                {  // S5.43: curved, the rest of the way in the same time as straight
                    const float span = 1.0f - segStart;
                    progress += a > 0.0f && span > 0.0f ? 1.0f / static_cast<float>(a * span * sampleRate) : 1.0f;
                    level = segStart + span * shape(progress, curveA);
                    if (progress >= 1.0f)
                    {
                        level = 1.0f;
                    }
                }
                if (level >= 1.0f)
                {
                    level = 1.0f;
                    stage = Stage::Decay;
                    segStart = 1.0f;
                    progress = 0.0f;
                }
                break;
            }
            case Stage::Decay:
            {
                const float d = decay * varyD;
                if (curveD == 0.0f)
                {
                    level -= d > 0.0f ? (1.0f - sustain) / static_cast<float>(d * sampleRate) : 1.0f;
                }
                else
                {
                    progress += d > 0.0f ? 1.0f / static_cast<float>(d * sampleRate) : 1.0f;
                    level = 1.0f - (1.0f - sustain) * shape(progress, curveD);
                    if (progress >= 1.0f)
                    {
                        level = sustain;
                    }
                }
                if (level <= sustain)
                {
                    level = sustain;
                    stage = Stage::Sustain;
                }
                break;
            }
            case Stage::Sustain:
            {  // glide to a changed sustain level over 20 ms
                level += std::clamp(sustain - level, -sustainStep, sustainStep);
                break;
            }
            case Stage::Release:
                if (curveR == 0.0f)
                {
                    level -= releaseStep;
                }
                else
                {
                    const float r = release * varyR;
                    progress += r > 0.0f ? 1.0f / static_cast<float>(r * sampleRate) : 1.0f;
                    level = progress >= 1.0f ? 0.0f : segStart * (1.0f - shape(progress, curveR));
                }
                if (level <= 0.0f)
                {
                    level = 0.0f;
                    stage = Stage::Idle;
                }
                break;
        }
        return level;
    }

    bool isActive() const noexcept
    {
        return stage != Stage::Idle;
    }

    Stage getStage() const noexcept
    {
        return stage;
    }

    float getLevel() const noexcept
    {
        return level;
    }

private:
    double sampleRate = 48000.0;
    float sustainStep = 1.0f / static_cast<float>(0.02 * 48000.0);  // once per rate, not a division per sample (S5.50)
    float attack = 0.01f, decay = 0.1f, sustain = 0.8f, release = 0.2f;
    float level = 0.0f, releaseStep = 0.0f;
    Stage stage = Stage::Idle;
    // Spec S5.43
    float delay = 0.0f, vary = 0.0f, curveA = 0.0f, curveD = 0.0f, curveR = 0.0f;
    float varyA = 1.0f, varyD = 1.0f, varyR = 1.0f, segStart = 0.0f, progress = 0.0f;
    long long delayLeft = 0;
    std::uint32_t rng = 0x9E3779B9u;

    float random() noexcept
    {  // -1..+1, xorshift32
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return static_cast<float>(rng) / 2147483648.0f - 1.0f;
    }
};

}  // namespace lmw::dsp
