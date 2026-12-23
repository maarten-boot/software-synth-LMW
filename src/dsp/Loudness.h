// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.20 (Phase 97): perceptual loudness after ITU-R BS.1770 — the K-weighting (a high shelf of about +4 dB
// above 1.5 kHz, as the head does, and the RLB high-pass at about 38 Hz), mean square in 400 ms windows every
// 100 ms; the loudest window counts ("momentary loudness, max", in LUFS). Used by the host test to balance the
// instrument presets (S7.16). The filter coefficients follow BS.1770 for any sample rate (the pyloudnorm
// derivation: f0, gain and Q of the two stages, bilinear transform). Pure C++.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <deque>

namespace lmw::dsp::loudness
{

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    double process(double x) noexcept
    {  // transposed direct form II
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// Stage 1: the high shelf (the head's effect), BS.1770 f0 1681.97 Hz, +4.0 dB, Q 0.7072.
inline Biquad shelf(double sampleRate) noexcept
{
    constexpr double pi = 3.14159265358979323846;
    const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
    const double K = std::tan(pi * f0 / sampleRate);
    const double Vh = std::pow(10.0, G / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
    const double a0 = 1.0 + K / Q + K * K;
    Biquad b;
    b.b0 = (Vh + Vb * K / Q + K * K) / a0;
    b.b1 = 2.0 * (K * K - Vh) / a0;
    b.b2 = (Vh - Vb * K / Q + K * K) / a0;
    b.a1 = 2.0 * (K * K - 1.0) / a0;
    b.a2 = (1.0 - K / Q + K * K) / a0;
    return b;
}

// Stage 2: the RLB high-pass, BS.1770 f0 38.14 Hz, Q 0.5003.
inline Biquad highPass(double sampleRate) noexcept
{
    constexpr double pi = 3.14159265358979323846;
    const double f0 = 38.13547087602444, Q = 0.5003270373238773;
    const double K = std::tan(pi * f0 / sampleRate);
    const double a0 = 1.0 + K / Q + K * K;
    Biquad b;
    b.b0 = 1.0;
    b.b1 = -2.0;
    b.b2 = 1.0;
    b.a1 = 2.0 * (K * K - 1.0) / a0;
    b.a2 = (1.0 - K / Q + K * K) / a0;
    return b;
}

// Momentary loudness of a stereo signal, fed sample by sample; maxLufs() = the loudest window (BS.1770: 400 ms,
// a new one every 100 ms; S7.20: 100 ms for percussion, every 25 ms). Channel weights 1 (left, right), as BS.1770.
class Meter
{
public:
    explicit Meter(double sampleRate, double windowSeconds = 0.4) noexcept
        : step(static_cast<std::size_t>(std::max(1L, std::lround(windowSeconds / 4.0 * sampleRate))))
    {
        for (auto& c : stages)
        {
            c = {shelf(sampleRate), highPass(sampleRate)};
        }
    }

    void add(double left, double right) noexcept
    {
        const double l = stages[0][1].process(stages[0][0].process(left));
        const double r = stages[1][1].process(stages[1][0].process(right));
        sum += l * l + r * r;
        if (++count < step)
        {
            return;
        }
        blocks.push_back(sum /
                         static_cast<double>(step));  // the mean square of a quarter window (both channels summed)
        sum = 0.0;
        count = 0;
        if (blocks.size() > 4)
        {
            blocks.pop_front();
        }
        if (blocks.size() == 4)
        {
            double m = 0.0;
            for (const double b : blocks)
            {
                m += b;
            }
            best = std::max(best, m / 4.0);
        }
    }

    double maxPower() const noexcept
    {
        return best;
    }  // the loudest window's weighted mean square

    double maxLufs() const noexcept
    {
        return lufs(best);
    }

    static double lufs(double power) noexcept
    {
        return -0.691 + 10.0 * std::log10(power + 1e-20);
    }

private:
    std::array<std::array<Biquad, 2>, 2> stages{};
    std::size_t step;
    double sum = 0.0;
    std::size_t count = 0;
    std::deque<double> blocks;
    double best = 0.0;
};

}  // namespace lmw::dsp::loudness
