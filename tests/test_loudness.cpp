// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S7.20-loudness: the BS.1770 K-weighting and momentary maximum (src/dsp/Loudness.h); every instrument has a
// playing range (InstrumentPresets.h rangeOf) for the host test's three notes.
#include "dsp/Loudness.h"
#include "app/InstrumentPresets.h"
#include <cmath>
#include <cstdio>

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

namespace
{
constexpr double pi = 3.14159265358979323846;

// A sine of `hz` in the left channel (right silent) for `seconds`, then `silence` seconds; the meter's maximum.
double lufsOf(double hz, double sr, double seconds, double silence = 0.0, double amp = 1.0)
{
    lmw::dsp::loudness::Meter m(sr);
    const long n = std::lround(seconds * sr), quiet = std::lround(silence * sr);
    for (long i = 0; i < n; ++i)
    {
        m.add(amp * std::sin(2.0 * pi * hz * static_cast<double>(i) / sr), 0.0);
    }
    for (long i = 0; i < quiet; ++i)
    {
        m.add(0.0, 0.0);
    }
    return m.maxLufs();
}
}  // namespace

int main()
{
    for (const double sr : {44100.0, 48000.0, 96000.0})
    {
        const double k1 = lufsOf(1000.0, sr, 3.0);
        const double k100 = lufsOf(100.0, sr, 3.0), k10k = lufsOf(10000.0, sr, 3.0), k20 = lufsOf(20.0, sr, 3.0);
        std::printf("sr %.0f: 1 kHz %.2f LUFS; 100 Hz %+.2f, 10 kHz %+.2f, 20 Hz %+.2f dB against 1 kHz\n", sr, k1,
                    k100 - k1, k10k - k1, k20 - k1);
        CHECK(std::fabs(k1 - (-3.01)) < 0.1);         // BS.1770: a full-scale 1 kHz sine in one channel
        CHECK(k10k - k1 > 3.0 && k10k - k1 < 4.0);    // the head's shelf: highs count more
        CHECK(k100 - k1 > -2.2 && k100 - k1 < -1.5);  // 100 Hz: high-pass -1.2 dB, the shelf +0.7 dB at 1 kHz
        CHECK(k20 - k1 < -8.0);                       // the deep bass counts less (RLB high-pass)
        CHECK(std::fabs(lufsOf(1000.0, sr, 3.0, 0.0, 0.5) - (k1 - 6.02)) < 0.05);  // half the level: −6 dB
        // A 200 ms burst fills half of the loudest 400 ms window: 3 dB below the steady tone.
        CHECK(std::fabs(lufsOf(1000.0, sr, 0.2, 1.0) - (k1 - 3.01)) < 0.3);
        {  // S7.20: a 50 ms hit fills half of a 100 ms window (3 dB below the tone), an eighth of 400 ms (9 dB below).
            lmw::dsp::loudness::Meter shortWindow(sr, 0.1), longWindow(sr);
            for (long i = 0; i < std::lround(1.0 * sr); ++i)
            {
                const double x =
                    i < std::lround(0.05 * sr) ? std::sin(2.0 * pi * 1000.0 * static_cast<double>(i) / sr) : 0.0;
                shortWindow.add(x, 0.0);
                longWindow.add(x, 0.0);
            }
            CHECK(std::fabs(shortWindow.maxLufs() - (k1 - 3.01)) < 0.3 &&
                  std::fabs(longWindow.maxLufs() - (k1 - 9.03)) < 0.3);
        }
    }
    // Every instrument: a range on the keyboard (21-108), at least an octave unless a drone, three distinct notes.
    for (const auto& i : lmw::instruments::builtIn())
    {
        const auto r = lmw::instruments::rangeOf(i.name, i.family);
        const auto n = lmw::instruments::loudnessNotes(r);
        CHECK(!i.family.empty() && r.low >= 21 && r.high <= 108 && r.high - r.low >= 12);
        CHECK(n[0] < n[1] && n[1] < n[2] && n[0] >= r.low && n[2] <= r.high);
    }
    std::printf("Violin notes %d %d %d\n",
                lmw::instruments::loudnessNotes(lmw::instruments::rangeOf("Violin", "Strings"))[0],
                lmw::instruments::loudnessNotes(lmw::instruments::rangeOf("Violin", "Strings"))[1],
                lmw::instruments::loudnessNotes(lmw::instruments::rangeOf("Violin", "Strings"))[2]);
    if (failures == 0)
    {
        std::printf("T-S7.20-loudness: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
