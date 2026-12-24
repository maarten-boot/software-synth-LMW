// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.38 (Phase 64): RESONATOR — a struck object as 8 tuned modes (two-pole resonators) at a model's ratios
// (membrane, bar, bell / plate, tube, string), excited by a strike at the note-on (Click, Mallet, Noise; velocity the
// strength) or by any audio at res.in. Tune is the pitch at C4, Key how far it follows the keys; Decay the ring of the
// lowest mode (Damping shortens the higher ones), Spread stretches the ratios, Position weighs the modes by where it is
// struck. Each mode y[n] = 2 r cos(w) y[n-1] - r^2 y[n-2] + sin(w) x[n]: a unit impulse rings at amplitude 1.
// Pure C++, no JUCE; audio thread, no allocation.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace lmw::dsp
{

inline constexpr int resModes = 8;
enum class ResModel
{
    Membrane = 0,
    Bar,
    Bell,
    Tube,
    String
};
inline constexpr std::array<const char*, 5> resModelNames{"Membrane", "Bar", "Bell", "Tube", "String"};
inline constexpr std::array<std::array<double, resModes>, 5> resRatios{
    {{1.0, 1.594, 2.136, 2.296, 2.653, 2.918, 3.156, 3.501},      // circular membrane (Bessel zeros)
     {1.0, 2.756, 5.404, 8.933, 13.344, 18.638, 24.814, 31.872},  // free bar (marimba, xylophone, glockenspiel)
     {1.0, 2.0, 2.4, 3.0, 4.0, 5.33, 6.0, 8.0},                   // bell / plate (hum, prime, tierce, quint, nominal …)
     {1.0, 3.0, 5.0, 7.0, 9.0, 11.0, 13.0, 15.0},                 // tube (odd harmonics)
     {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0}}};                  // string (harmonic)
inline constexpr std::array<std::array<double, resModes>, 5> resWeights{
    {{1.0, 0.7, 0.55, 0.5, 0.4, 0.35, 0.3, 0.25},
     {1.0, 0.45, 0.25, 0.15, 0.1, 0.07, 0.05, 0.04},
     {0.8, 1.0, 0.7, 0.6, 0.5, 0.35, 0.3, 0.2},
     {1.0, 0.5, 0.33, 0.25, 0.2, 0.17, 0.14, 0.12},
     {1.0, 0.5, 0.33, 0.25, 0.2, 0.17, 0.14, 0.12}}};
enum class ResStrike
{
    Click = 0,
    Mallet,
    Noise
};
inline constexpr std::array<const char*, 3> resStrikeNames{"Click", "Mallet", "Noise"};

struct ResParams
{
    ResModel model = ResModel::Membrane;
    double tune = 200.0;    // Hz at C4
    double key = 0.0;       // 0 .. 1
    double decay = 0.6;     // seconds (T60 of the lowest mode)
    double damping = 0.3;   // 0 .. 1
    double spread = 0.5;    // 0 .. 1 (0.5 = the model's ratios)
    double position = 0.3;  // 0 .. 1
    ResStrike strike = ResStrike::Mallet;
    double hardness = 0.5;  // 0 .. 1
    double level = 1.0;
};

class Resonator
{
public:
    void prepare(double sr) noexcept
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        reset();
    }

    void reset() noexcept
    {
        y1.fill(0.0);
        y2.fill(0.0);
        excite = 0;
    }

    // The coefficients for this pitch in semitones from C4 (call at the note-on and when the parameters change).
    void tune(const ResParams& p, double semitones) noexcept
    {
        const double hz = std::clamp(p.tune, 20.0, 2000.0) * std::exp2(std::clamp(p.key, 0.0, 1.0) * semitones / 12.0);
        const auto m = static_cast<std::size_t>(std::clamp(static_cast<int>(p.model), 0, 4));
        const double stretch =
            0.85 + 0.3 * std::clamp(p.spread, 0.0, 1.0);  // ratio^stretch: 0.5 -> exactly the model's
        level = p.level;
        for (std::size_t k = 0; k < static_cast<std::size_t>(resModes); ++k)
        {
            const double f = hz * std::pow(resRatios[m][k], stretch);  // pow(r, 1) is r exactly
            const double w = 2.0 * std::numbers::pi * f / sampleRate;
            if (w >= 0.95 * std::numbers::pi)
            {
                a1[k] = a2[k] = gain[k] = 0.0;
                continue;
            }  // above Nyquist: left out
            const double t60 =
                std::max(0.01, p.decay / (1.0 + 4.0 * p.damping * (resRatios[m][k] - 1.0) / resRatios[m].back()));
            const double r = std::exp(-6.907755 / (t60 * sampleRate));
            a1[k] = 2.0 * r * std::cos(w);
            a2[k] = -r * r;
            const double where = 0.3 + 0.7 * std::fabs(std::sin(std::numbers::pi * static_cast<double>(k + 1) *
                                                                std::clamp(p.position, 0.02, 0.98)));
            gain[k] = std::sin(w) * resWeights[m][k] * where;
        }
    }

    // A strike at the note-on: velocity 0 .. 1.
    void strike(const ResParams& p, float velocity) noexcept
    {
        kind = p.strike;
        strength = velocity;
        const double h = std::clamp(p.hardness, 0.0, 1.0);
        excite = kind == ResStrike::Click ? 1
                 : kind == ResStrike::Mallet
                     ? std::max(2, static_cast<int>((0.006 - 0.0055 * h) * sampleRate))  // 6 .. 0.5 ms
                     : std::max(2, static_cast<int>((0.05 - 0.049 * h) * sampleRate));   // 50 .. 1 ms
        exciteLength = excite;
    }

    bool ringing() const noexcept
    {
        return excite > 0 || std::fabs(last) > 1e-6f || std::fabs(y1[0]) > 1e-6 || std::fabs(y1[1]) > 1e-6;
    }

    // One sample: `in` excites it when `external` (res.in patched), else the strike.
    float process(float in, bool external) noexcept
    {
        double x = 0.0;
        if (external)
        {
            x = in;
        }
        else if (excite > 0)
        {
            const int i = exciteLength - excite;
            switch (kind)
            {
                case ResStrike::Click: x = 1.0; break;
                case ResStrike::Mallet:
                {  // a raised cosine with unit area
                    const double u = (i + 0.5) / exciteLength;
                    x = (1.0 - std::cos(2.0 * std::numbers::pi * u)) / exciteLength;
                    break;
                }
                case ResStrike::Noise:
                {  // a fading noise burst
                    seed = seed * 1664525u + 1013904223u;
                    const double n = static_cast<double>(seed >> 8) / 8388608.0 - 1.0;
                    x = n * (1.0 - static_cast<double>(i) / exciteLength) * 3.0 /
                        std::sqrt(static_cast<double>(exciteLength));
                    break;
                }
            }
            x *= strength;
            --excite;
        }
        double y = 0.0;
        for (std::size_t k = 0; k < static_cast<std::size_t>(resModes); ++k)
        {
            const double v = a1[k] * y1[k] + a2[k] * y2[k] + gain[k] * x;
            y2[k] = y1[k];
            y1[k] = v;
            y += v;
        }
        last = static_cast<float>(y * level * 0.6);  // about as loud as a VCO (measured with the presets)
        return last;
    }

private:
    double sampleRate = 48000.0, level = 1.0;
    std::array<double, resModes> a1{}, a2{}, gain{}, y1{}, y2{};
    ResStrike kind = ResStrike::Mallet;
    float strength = 1.0f, last = 0.0f;
    int excite = 0, exciteLength = 1;
    std::uint32_t seed = 0x12345678u;
};

}  // namespace lmw::dsp
