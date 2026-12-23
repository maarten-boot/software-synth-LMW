// SPDX-License-Identifier: AGPL-3.0-or-later
// VCO core (Spec S5.1). Band-limited saw/square/pulse via polyBLEP. RT-safe.
// Spec S5.28 (Phase 49): Shape 0..1 morphs every wave — square: pulse width 50 -> 5 %; triangle: the rise 50 -> 2 %
// of the cycle (towards a saw); saw: a second saw slides in up to half a cycle behind (at 1 an octave up); sine:
// phase distortion (towards a bright saw-like wave); pulse: 12.5 -> 2 %. Jumps band-limited with polyBLEP, corners
// with polyBLAMP. Shape 0 takes the original code path: the waves stay bit-identical.
// Spec S5.34 (Phase 61): wave Sines — 9 sines at the ratios of a set (organ drawbars, harmonic, odd, bell), their
// levels from the shared SINES panel (SineBank); Shape tilts them towards the high ones; Chain lets each sine
// phase-modulate the next. A sine at or above 0.45 x the sample rate is left out (no aliasing).
// Spec S5.46 (Phase 89): with Sines, Shape also phase-distorts each sine like the Sine wave (one sine brightens too).
// Spec S5.48 (Phase 98): wave Op FM — a sine carrier phase-modulated by its own sine modulator at Ratio (+ Fine) x the
// pitch, Index in radians, Feedback on the modulator (the mean of its last two values); Shape bends the modulator
// towards a half-sine. The Index is lowered so carrier + modulator x (Index + 1) stays below 0.45 x the sample rate.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace lmw::dsp
{

// Order = parameter choice order; Pulse (Spec S5.18), then Sines (S5.34) last, so saved states keep their waves.
enum class Waveform
{
    Sine = 0,
    Saw,
    Square,
    Triangle,
    Pulse,
    Sines,
    OpFm
};  // OpFm: S5.48

// Spec S5.48: the OPERATOR settings of one VCO (vcoN.ratio, fine, index, feedback).
inline constexpr std::array<float, 18> opFmRatios{0.5f, 1.0f, 1.5f, 2.0f,  3.0f,  3.5f,  4.0f,  5.0f,  6.0f,
                                                  7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 13.0f, 14.0f, 16.0f};
inline constexpr float opFmMaxIndex = 10.0f;
inline constexpr double opFmFeedbackCycles = 0.25;  // Feedback 100 %: the modulator bends its own phase by pi/2

struct OpFm
{
    float ratio = 1.0f;     // modulator / carrier (a choice of opFmRatios)
    float fine = 0.0f;      // -0.5 .. +0.5, added to the ratio
    float index = 0.0f;     // 0 .. 10 radians (the socket's CV already added)
    float feedback = 0.0f;  // 0 .. 1
};

// Spec S5.34: the sines' ratios to the VCO's pitch per set.
inline constexpr int numSines = 9;
enum class SinesSet
{
    Organ = 0,
    Harmonic,
    Odd,
    Bell
};
inline constexpr std::array<const char*, 4> sinesSetNames{"Organ", "Harmonic", "Odd", "Bell"};
inline constexpr std::array<std::array<double, numSines>, 4> sinesRatios{
    {{0.5, 1.5, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 8.0},  // drawbars 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1'
     {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0},
     {1.0, 3.0, 5.0, 7.0, 9.0, 11.0, 13.0, 15.0, 17.0},
     {0.5, 1.0, 1.19, 1.56, 2.0, 2.51, 2.66, 3.01, 4.1}}};  // hum, prime, tierce, quint, nominal, upper partials
inline constexpr std::array<const char*, numSines> organFootages{"16'", "5 1/3'", "8'",     "4'", "2 2/3'",
                                                                 "2'",  "1 3/5'", "1 1/3'", "1'"};

// The SINES panel (shared by every VCO set to Sines).
struct SineBank
{
    std::array<float, numSines> level{0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                      0.0f, 0.0f, 0.0f, 0.0f};  // sines.level1..9 [8' only]
    SinesSet set = SinesSet::Organ;                             // sines.set
    float chain = 0.0f;                                         // sines.chain 0..1
};

inline constexpr double sinesChainCycles = 0.3;  // at Chain 1: about 1.9 rad from the sine below

// A sine from a table (4096 points, linear): 1 cycle = t 0..1. Error below 1e-6.
inline const std::array<float, 4097> sineTable = []
{  // built once at start-up (no guard on each call): not for other start-up code
    std::array<float, 4097> a{};
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        a[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * static_cast<double>(i) / 4096.0));
    }
    return a;
}();

// t already in 0..1 (a wrapped phase): the same value as tableSine(t), without the floor.
inline float tableSineUnit(double t) noexcept
{
    const double x = t * 4096.0;
    const auto i = static_cast<std::size_t>(x);
    const float f = static_cast<float>(x - static_cast<double>(i));
    return sineTable[i] + (sineTable[i + 1] - sineTable[i]) * f;
}

inline float tableSine(double t) noexcept
{
    return tableSineUnit(t - std::floor(t));
}

// Spec S5.18: narrow pulse, high for 12.5 % of the cycle; DC removed and scaled to a peak of +1
// (-1/7 .. +1), like an AC-coupled analogue pulse: quieter than the square, rich in overtones.
inline constexpr double pulseWidth = 0.125;

class Oscillator
{
public:
    void setSampleRate(double sr) noexcept
    {
        sampleRate = sr;
        updateIncrement();
    }

    void setFrequency(double hz) noexcept
    {
        frequency = hz;
        updateIncrement();
    }

    void setWaveform(Waveform w) noexcept
    {
        wave = w;
    }

    void setShape(double s) noexcept
    {
        shape = s < 0.0 ? 0.0 : (s > 1.0 ? 1.0 : s);
    }  // Spec S5.28

    void reset() noexcept
    {
        phase = 0.0;
        sinePhase.fill(0.0);
        modPhase = 0.0;
        mod1 = mod2 = 0.0;
    }

    // Spec S5.20: `phaseOffset` in cycles (phase modulation); 0 = the plain oscillator, exactly.
    // Spec S5.34: `bank` the SINES panel for the wave Sines (without one: a plain sine).
    // Spec S5.48: `op` the OPERATOR settings for the wave Op FM (without: a plain sine).
    float next(double phaseOffset = 0.0, const SineBank* bank = nullptr, const OpFm* op = nullptr) noexcept
    {
        if (wave == Waveform::Sines)
        {
            return sines(phaseOffset, bank);
        }
        if (wave == Waveform::OpFm)
        {
            return opFm(phaseOffset, op);
        }
        double t = phase;
        if (phaseOffset < 0.0 || phaseOffset > 0.0)
        {
            t += phaseOffset;
            t -= std::floor(t);
        }
        const double dt = increment;
        double y = 0.0;
        if (shape > 0.0)
        {
            y = shaped(t, dt);
        }
        else
        {
            switch (wave)
            {
                case Waveform::Sine: y = std::sin(2.0 * std::numbers::pi * t); break;
                case Waveform::Saw: y = 2.0 * t - 1.0 - polyBlep(t, dt); break;
                case Waveform::Square:
                    y = (t < 0.5 ? 1.0 : -1.0) + polyBlep(t, dt) - polyBlep(std::fmod(t + 0.5, 1.0), dt);
                    break;
                case Waveform::Triangle: y = 4.0 * std::fabs(t - 0.5) - 1.0; break;
                case Waveform::Pulse:
                {
                    const double raw = (t < pulseWidth ? 1.0 : -1.0) + polyBlep(t, dt) -
                                       polyBlep(std::fmod(t + 1.0 - pulseWidth, 1.0), dt);
                    y = (raw + (1.0 - 2.0 * pulseWidth)) / (2.0 - 2.0 * pulseWidth);  // mean 0, peak +1
                    break;
                }
                case Waveform::Sines:
                case Waveform::OpFm: break;  // handled in next()
            }
        }
        phase += dt;
        if (phase >= 1.0)
        {
            phase -= 1.0;
        }
        return static_cast<float>(y);
    }

    double modulatorIncrement() const noexcept
    {
        return modInc;
    }  // for tests

private:
    // Spec S5.48: the carrier (this VCO's pitch, with PM from outside) and its modulator.
    float opFm(double phaseOffset, const OpFm* op) noexcept
    {
        const double dt = increment;
        double y;
        if (op == nullptr)
        {
            y = tableSine(phase + phaseOffset);
        }
        else
        {
            const double ratio = std::max(0.01, static_cast<double>(op->ratio) + static_cast<double>(op->fine));
            modInc = dt * ratio;
            double m = 0.0, index = std::clamp(static_cast<double>(op->index), 0.0, static_cast<double>(opFmMaxIndex));
            if (modInc > 0.0)
            {
                index = std::min(index, std::max(0.0, (0.45 - dt) / modInc - 1.0));  // no aliasing
            }
            if (index > 0.0)
            {
                const double fb = static_cast<double>(op->feedback) * opFmFeedbackCycles * 0.5 * (mod1 + mod2);
                m = static_cast<double>(tableSine(modPhase + fb));
                if (shape > 0.0)
                {
                    m = (1.0 - shape) * m + shape * std::max(m, 0.0);  // towards a half-sine
                }
            }
            mod2 = mod1;
            mod1 = m;
            y = tableSine(phase + phaseOffset + index * m / (2.0 * std::numbers::pi));
            modPhase += modInc;
            modPhase -= std::floor(modPhase);
        }
        phase += dt;
        if (phase >= 1.0)
        {
            phase -= 1.0;
        }
        return static_cast<float>(y);
    }

    // Spec S5.34: the sum of the sines, each level x (1 + 2 x Shape x ratio / highest ratio), divided by the sum of
    // those gains when above 1 (one sine at 100 % = the Sine wave; the peak never above 1). S5.46: Shape above 0
    // also phase-distorts each sine (distortedSine).
    float sines(double phaseOffset, const SineBank* bank) noexcept
    {
        const double dt = increment;
        phase += dt;
        if (phase >= 1.0)
        {
            phase -= 1.0;
        }
        if (bank == nullptr)
        {
            return static_cast<float>(std::sin(2.0 * std::numbers::pi * phase));
        }
        const auto& r = sinesRatios[static_cast<std::size_t>(bank->set)];
        const double top = r[static_cast<std::size_t>(std::max_element(r.begin(), r.end()) - r.begin())];
        double y = 0.0, total = 0.0, below = 0.0;
        const double chain = static_cast<double>(bank->chain) * sinesChainCycles;
        for (std::size_t k = 0; k < static_cast<std::size_t>(numSines); ++k)
        {
            const double inc = dt * r[k];
            const double gain = static_cast<double>(bank->level[k]) * (1.0 + 2.0 * shape * r[k] / top);
            if (gain > 0.0 && inc < 0.45)
            {
                total += gain;
                const double p = sinePhase[k] + phaseOffset + chain * below;
                const double v = shape > 0.0 ? distortedSine(p, inc) : tableSine(p);  // Spec S5.46
                y += gain * v;
                below = v;
            }
            sinePhase[k] += inc;
            sinePhase[k] -= std::floor(sinePhase[k]);
        }
        return static_cast<float>(total > 1.0 ? y / total : y);
    }

    // Spec S5.46: one sine of Sines at phase t (cycles, after Chain), phase-distorted with the Sine wave's curve
    // (S5.28); d limited by the sine's own increment, so high sines stay clean. Mean 0, peak at most 1.
    double distortedSine(double t, double inc) const noexcept
    {
        t -= std::floor(t);
        const double d = std::max(0.5 - 0.45 * shape, std::min(0.5, 6.0 * inc));
        const double u = t < d ? 0.5 * t / d : 0.5 + 0.5 * (t - d) / (1.0 - d);
        const double dc = (2.0 / std::numbers::pi) * (2.0 * d - 1.0);
        return (static_cast<double>(tableSine(u)) - dc) / (1.0 + std::fabs(dc));
    }

    // Spec S5.28: the waves with Shape above 0.
    double shaped(double t, double dt) const noexcept
    {
        const double s = shape;
        auto wrap = [](double x)
        {
            return x - std::floor(x);
        };
        switch (wave)
        {
            case Waveform::Square:
            case Waveform::Pulse:
            {  // width 50 -> 5 % (square), 12.5 -> 2 % (pulse); mean 0, peak +1
                // at least two samples wide: a narrower pulse cannot be band-limited (high notes keep a wider one)
                const double w = std::min(
                    0.5, std::max(wave == Waveform::Square ? 0.5 - 0.45 * s : pulseWidth - 0.105 * s, 2.0 * dt));
                const double raw = (t < w ? 1.0 : -1.0) + polyBlep(t, dt) - polyBlep(wrap(t + 1.0 - w), dt);
                return (raw + (1.0 - 2.0 * w)) / (2.0 - 2.0 * w);
            }
            case Waveform::Triangle:
            {  // falls from +1 over f of the cycle, rises over 1 - f
                const double f =
                    std::max(0.5, std::min(0.5 + 0.48 * s, 1.0 - 2.0 * dt));  // the rise at least two samples
                double y = t < f ? 1.0 - 2.0 * t / f : -1.0 + 2.0 * (t - f) / (1.0 - f);
                const double jump = 2.0 / f + 2.0 / (1.0 - f);  // the change of slope at each corner (per cycle)
                y += jump * dt * (polyBlamp(wrap(t - f), dt) - polyBlamp(t, dt));
                return y;
            }
            case Waveform::Saw:
            {  // a second saw, up to half a cycle behind; level kept
                const double o = 0.5 * s, t2 = wrap(t - o);
                const double sum = (2.0 * t - 1.0 - polyBlep(t, dt)) + (2.0 * t2 - 1.0 - polyBlep(t2, dt));
                return sum / (2.0 - 2.0 * o);
            }
            case Waveform::Sines:
            case Waveform::OpFm: return 0.0;  // handled in next()
            case Waveform::Sine:
            {  // phase distortion: the first half of the wave in d of the cycle
                const double d = std::max(0.5 - 0.45 * s, std::min(0.5, 6.0 * dt));  // limited: stays clean up high
                const double u = t < d ? 0.5 * t / d : 0.5 + 0.5 * (t - d) / (1.0 - d);
                const double dc = (2.0 / std::numbers::pi) * (2.0 * d - 1.0);  // the short positive half: mean below 0
                return (std::sin(2.0 * std::numbers::pi * u) - dc) / (1.0 + std::fabs(dc));  // mean 0, peak at most 1
            }
        }
        return 0.0;
    }

    // Integrated polyBLEP: rounds a corner (a jump in slope) over two samples. `jump x dt x polyBlamp` is added.
    static double polyBlamp(double t, double dt) noexcept
    {
        if (t < dt)
        {
            const double x = t / dt - 1.0;
            return -x * x * x / 3.0;
        }
        if (t > 1.0 - dt)
        {
            const double x = (t - 1.0) / dt + 1.0;
            return x * x * x / 3.0;
        }
        return 0.0;
    }

    static double polyBlep(double t, double dt) noexcept
    {
        if (t < dt)
        {
            t /= dt;
            return t + t - t * t - 1.0;
        }
        if (t > 1.0 - dt)
        {
            t = (t - 1.0) / dt;
            return t * t + t + t + 1.0;
        }
        return 0.0;
    }

    void updateIncrement() noexcept
    {
        increment = sampleRate > 0 ? frequency / sampleRate : 0.0;
    }

    double sampleRate = 48000.0, frequency = 440.0, increment = 0.0, phase = 0.0;
    Waveform wave = Waveform::Saw;
    double shape = 0.0;                                           // Spec S5.28
    std::array<double, numSines> sinePhase{};                     // Spec S5.34
    double modPhase = 0.0, modInc = 0.0, mod1 = 0.0, mod2 = 0.0;  // Spec S5.48: the Op FM modulator
};

}  // namespace lmw::dsp
