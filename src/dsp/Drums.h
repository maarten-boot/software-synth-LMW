// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.39 (Phase 65): DRUMS — a drum machine of its own. 8 tracks of up to 64 steps (off / on / accent / ghost, a
// length per track: polymeter) on one clock (SEQ's tempo, its own Rate and Swing), and a drum voice per track: a
// resonator (S5.38) plus a filtered noise layer, from a recipe per Sound, with the track's Tune, Decay, Level, Pan.
// Live hits (MIDI channel 10, the General MIDI drum notes) play a track with that sound, else a spare voice.
// Pure C++, no JUCE; audio thread, no allocation (the text form: message thread).
#pragma once
#include "dsp/Resonator.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace lmw::dsp
{

inline constexpr int drumTracks = 8, drumMaxSteps = 64;
enum class DrumSound
{
    Kick = 0,
    Snare,
    Rimshot,
    Clap,
    ClosedHat,
    OpenHat,
    LowTom,
    MidTom,
    HighTom,
    Conga,
    Bongo,
    Tabla,
    Cowbell,
    Woodblock,
    Claves,
    Triangle,
    Cymbal,
    Gong
};
inline constexpr std::array<const char*, 18> drumSoundNames{
    "Kick",  "Snare", "Rimshot", "Clap",    "Closed hat", "Open hat", "Low tom",  "Mid tom", "High tom",
    "Conga", "Bongo", "Tabla",   "Cowbell", "Woodblock",  "Claves",   "Triangle", "Cymbal",  "Gong"};
inline constexpr std::array<DrumSound, drumTracks> defaultKit{
    DrumSound::Kick,   DrumSound::Snare,   DrumSound::ClosedHat, DrumSound::OpenHat,
    DrumSound::LowTom, DrumSound::HighTom, DrumSound::Clap,      DrumSound::Cowbell};

enum class NoiseFilter
{
    Low = 0,
    High,
    Band
};

struct DrumRecipe
{
    ResParams res;  // the tone (Level 0: none)
    double noise = 0.0, noiseDecay = 0.05, noiseHz = 5000.0;
    NoiseFilter filter = NoiseFilter::High;
};

inline DrumRecipe drumRecipe(DrumSound s)
{
    const auto r = [](ResModel m, double hz, double decay, double damping, double position, ResStrike strike,
                      double hard, double level)
    {
        ResParams p;
        p.model = m;
        p.tune = hz;
        p.decay = decay;
        p.damping = damping;
        p.position = position;
        p.strike = strike;
        p.hardness = hard;
        p.level = level;
        return p;
    };
    using M = ResModel;
    using S = ResStrike;
    using F = NoiseFilter;
    switch (s)
    {
        case DrumSound::Kick:
            return {r(M::Membrane, 55, 0.45, 0.7, 0.15, S::Mallet, 0.3, 1.6), 0.15, 0.012, 800, F::Low};
        case DrumSound::Snare:
            return {r(M::Membrane, 190, 0.2, 0.5, 0.4, S::Click, 0.8, 0.8), 0.9, 0.18, 1500, F::High};
        case DrumSound::Rimshot: return {r(M::Tube, 450, 0.06, 0.5, 0.3, S::Click, 1.0, 1.0), 0.3, 0.02, 2000, F::High};
        case DrumSound::Clap:
            return {r(M::Membrane, 100, 0.05, 0.5, 0.3, S::Click, 1.0, 0.0), 1.0, 0.25, 1200, F::Band};
        case DrumSound::ClosedHat:
            return {r(M::Bell, 4000, 0.05, 0.3, 0.3, S::Click, 1.0, 0.2), 1.0, 0.05, 7000, F::High};
        case DrumSound::OpenHat: return {r(M::Bell, 4000, 0.4, 0.3, 0.3, S::Click, 1.0, 0.2), 1.0, 0.45, 7000, F::High};
        case DrumSound::LowTom:
            return {r(M::Membrane, 90, 0.5, 0.5, 0.25, S::Mallet, 0.5, 1.2), 0.1, 0.03, 1000, F::Low};
        case DrumSound::MidTom:
            return {r(M::Membrane, 130, 0.45, 0.5, 0.25, S::Mallet, 0.5, 1.2), 0.1, 0.03, 1200, F::Low};
        case DrumSound::HighTom:
            return {r(M::Membrane, 180, 0.4, 0.5, 0.25, S::Mallet, 0.5, 1.2), 0.1, 0.03, 1500, F::Low};
        case DrumSound::Conga:
            return {r(M::Membrane, 220, 0.45, 0.4, 0.15, S::Mallet, 0.6, 1.2), 0.0, 0.01, 1000, F::Low};
        case DrumSound::Bongo:
            return {r(M::Membrane, 380, 0.25, 0.4, 0.2, S::Click, 0.7, 1.2), 0.0, 0.01, 1000, F::Low};
        case DrumSound::Tabla: return {r(M::Membrane, 300, 0.9, 0.2, 0.1, S::Click, 0.8, 1.2), 0.0, 0.01, 1000, F::Low};
        case DrumSound::Cowbell: return {r(M::Bell, 560, 0.35, 0.4, 0.3, S::Click, 0.9, 1.0), 0.0, 0.01, 1000, F::Low};
        case DrumSound::Woodblock: return {r(M::Tube, 800, 0.3, 0.5, 0.3, S::Click, 1.0, 1.0), 0.0, 0.01, 1000, F::Low};
        case DrumSound::Claves: return {r(M::Bar, 2500, 0.2, 0.5, 0.25, S::Click, 1.0, 1.0), 0.0, 0.01, 1000, F::Low};
        case DrumSound::Triangle: return {r(M::Bell, 1500, 3.0, 0.1, 0.2, S::Click, 1.0, 0.7), 0.0, 0.01, 1000, F::Low};
        case DrumSound::Cymbal: return {r(M::Bell, 3000, 2.5, 0.3, 0.3, S::Click, 1.0, 0.3), 0.8, 2.0, 5000, F::High};
        case DrumSound::Gong: return {r(M::Bell, 90, 6.0, 0.2, 0.4, S::Mallet, 0.2, 1.2), 0.0, 0.01, 1000, F::Low};
    }
    return {};
}

// General MIDI drum notes (channel 10) to the sound.
inline std::optional<DrumSound> gmDrum(int note)
{
    switch (note)
    {
        case 35:
        case 36: return DrumSound::Kick;
        case 37: return DrumSound::Rimshot;
        case 38:
        case 40: return DrumSound::Snare;
        case 39: return DrumSound::Clap;
        case 42:
        case 44:
        case 54: return DrumSound::ClosedHat;
        case 46: return DrumSound::OpenHat;
        case 41:
        case 43: return DrumSound::LowTom;
        case 45:
        case 47: return DrumSound::MidTom;
        case 48:
        case 50: return DrumSound::HighTom;
        case 49:
        case 51:
        case 52:
        case 55:
        case 57:
        case 59: return DrumSound::Cymbal;
        case 56: return DrumSound::Cowbell;
        case 60:
        case 61: return DrumSound::Bongo;
        case 62:
        case 63:
        case 64: return DrumSound::Conga;
        case 75: return DrumSound::Claves;
        case 76:
        case 77: return DrumSound::Woodblock;
        case 80:
        case 81: return DrumSound::Triangle;
        default: return std::nullopt;
    }
}

// A track's settings (the parameters).
struct DrumTrackSettings
{
    DrumSound sound = DrumSound::Kick;
    double tune = 0.0;   // semitones
    double decay = 1.0;  // x the sound's
    double level = 0.8;
    double pan = 0.0;  // -1 .. +1
    bool mute = false;
};

class DrumVoice
{
public:
    void prepare(double sr) noexcept
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        res.prepare(sampleRate);
        noiseEnv = 0.0;
        lp = hp = 0.0;
    }

    void hit(const DrumTrackSettings& t, float velocity) noexcept
    {
        const auto rec = drumRecipe(t.sound);
        auto p = rec.res;
        p.tune = std::clamp(p.tune * std::exp2(t.tune / 12.0), 20.0, 8000.0);
        p.decay = std::max(0.02, p.decay * t.decay);
        toneLevel = p.level;
        p.level = 1.0;
        res.tune(p, 0.0);
        res.strike(p, velocity);
        noiseLevel = rec.noise * velocity;
        noiseEnv = noiseLevel > 0.0 ? 1.0 : 0.0;
        noiseStep = std::exp(-6.907755 / (std::max(0.005, rec.noiseDecay * t.decay) * sampleRate));
        const double c = std::exp(-2.0 * std::numbers::pi * std::min(rec.noiseHz, 0.45 * sampleRate) / sampleRate);
        coef = c;
        filter = rec.filter;
        gain = t.level;
        const double angle = (std::clamp(t.pan, -1.0, 1.0) + 1.0) * std::numbers::pi / 4.0;
        gl = std::cos(angle) * std::numbers::sqrt2;
        gr = std::sin(angle) * std::numbers::sqrt2;
        active = true;
    }

    bool sounding() const noexcept
    {
        return active;
    }

    // Adds one sample to l / r.
    void process(float& l, float& r) noexcept
    {
        if (!active)
        {
            return;
        }
        double y = toneLevel > 0.0 ? toneLevel * res.process(0.0f, false) : 0.0;
        if (noiseEnv > 1e-5)
        {
            seed = seed * 1664525u + 1013904223u;
            const double n = (static_cast<double>(seed >> 8) / 8388608.0 - 1.0) * noiseEnv * noiseLevel;
            lp = n + (lp - n) * coef;    // one-pole lowpass at the noise's frequency
            const double high = n - lp;  // what is above it
            hp = high + (hp - high) * coef;
            y += filter == NoiseFilter::Low ? lp : filter == NoiseFilter::High ? high : (high - hp) * 2.0;
            noiseEnv *= noiseStep;
        }
        y *= gain;
        l += static_cast<float>(y * gl);
        r += static_cast<float>(y * gr);
        if (noiseEnv <= 1e-5 && (toneLevel <= 0.0 || !res.ringing()))
        {
            active = false;  // (a Clap has no tone)
        }
    }

private:
    Resonator res;
    double sampleRate = 48000.0, toneLevel = 1.0, noiseLevel = 0.0, noiseEnv = 0.0, noiseStep = 0.0, coef = 0.0,
           lp = 0.0, hp = 0.0, gain = 0.8, gl = 1.0, gr = 1.0;
    NoiseFilter filter = NoiseFilter::High;
    bool active = false;
    std::uint32_t seed = 0x2468ACEu;
};

// The pattern: per track up to 64 steps, 0 off, 1 on, 2 accent, 3 ghost; a length each.
enum : std::uint8_t
{
    drumOff = 0,
    drumOn = 1,
    drumAccent = 2,
    drumGhost = 3
};

inline constexpr float drumVelocity(std::uint8_t s) noexcept
{
    return s == drumAccent ? 1.0f : s == drumGhost ? 0.35f : 0.8f;
}

struct DrumPattern
{
    std::array<std::array<std::uint8_t, drumMaxSteps>, drumTracks> steps{};
    std::array<int, drumTracks> length{16, 16, 16, 16, 16, 16, 16, 16};
    bool operator==(const DrumPattern&) const = default;
};

// Text: one line per track, "t1 = x...X...o..." ('.' off, 'x' on, 'X' accent, 'o' ghost; its length the track's).
inline std::string drumPatternText(const DrumPattern& p)
{
    std::string out;
    for (int t = 0; t < drumTracks; ++t)
    {
        out += "t" + std::to_string(t + 1) + " = ";
        const auto ti = static_cast<std::size_t>(t);
        for (int k = 0; k < std::clamp(p.length[ti], 1, drumMaxSteps); ++k)
        {
            const auto v = p.steps[ti][static_cast<std::size_t>(k)];
            out += v == drumOn ? 'x' : v == drumAccent ? 'X' : v == drumGhost ? 'o' : '.';
        }
        out += "\n";
    }
    return out;
}

// Reads such lines (others are skipped); tracks not named keep `base`'s.
inline DrumPattern parseDrumPattern(std::string_view text, DrumPattern base = {})
{
    while (!text.empty())
    {
        const auto nl = text.find('\n');
        auto line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        const auto eq = line.find('=');
        if (eq == std::string_view::npos)
        {
            continue;
        }
        auto key = line.substr(0, eq), value = line.substr(eq + 1);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t'))
        {
            key.remove_suffix(1);
        }
        while (!key.empty() && (key.front() == ' ' || key.front() == '\t'))
        {
            key.remove_prefix(1);
        }
        while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
        {
            value.remove_prefix(1);
        }
        while (!value.empty() && (value.back() == ' ' || value.back() == '\r' || value.back() == '\t'))
        {
            value.remove_suffix(1);
        }
        if (key.size() < 2 || key[0] != 't')
        {
            continue;
        }
        int t = 0;
        for (char c : key.substr(1))
        {
            if (c < '0' || c > '9')
            {
                t = 0;
                break;
            }
            t = t * 10 + (c - '0');
        }
        if (t < 1 || t > drumTracks || value.empty())
        {
            continue;
        }
        const auto ti = static_cast<std::size_t>(t - 1);
        base.steps[ti].fill(drumOff);
        const int n = std::min(static_cast<int>(value.size()), drumMaxSteps);
        for (int k = 0; k < n; ++k)
        {
            const char c = value[static_cast<std::size_t>(k)];
            base.steps[ti][static_cast<std::size_t>(k)] = c == 'x'   ? drumOn
                                                          : c == 'X' ? drumAccent
                                                          : c == 'o' ? drumGhost
                                                                     : drumOff;
        }
        base.length[ti] = n;
    }
    return base;
}

// The clock: one beat position, steps in pairs (Swing as SEQ), each track at step k % its length.
// Spec S5.41 (choice B a): one beat clock for SEQ and DRUMS. A clock started while the other runs joins at the other's
// next bar: it starts at a negative beat (other's beat - its next bar) and stays silent until 0. barBeats: 4 (4/4).
inline double joinBeat(double otherBeat, double barBeats = 4.0) noexcept
{
    const double next = std::ceil((otherBeat - 1e-9) / barBeats) * barBeats;
    return otherBeat - next;  // <= 0; 0 when the other is exactly at a bar
}

class DrumSequencer
{
public:
    void prepare(double sr) noexcept
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
    }

    bool running() const noexcept
    {
        return run;
    }

    void start(double fromBeat = 0.0) noexcept
    {
        run = true;
        beatPos = fromBeat;
        lastStep = -1;
    }

    void stop() noexcept
    {
        run = false;
        lastStep = -1;
        shown.fill(-1);
    }

    void setBeat(double b) noexcept
    {
        beatPos = b;
    }

    double beat() const noexcept
    {
        return beatPos;
    }

    int step(int track) const noexcept
    {
        return shown[static_cast<std::size_t>(track)];
    }

    // emit(offset, track, velocity) for every step that sounds.
    // from: the first sample to run (S5.41 Key start: the note's sample; the clock stands still before it).
    template <typename Emit>
    void process(int n, const DrumPattern& p, double bpm, double stepBeats, double swing, Emit&& emit,
                 int from = 0) noexcept
    {
        if (!run)
        {
            return;
        }
        const double perSample = std::clamp(bpm, 20.0, 400.0) / 60.0 / sampleRate;
        const double split = 0.5 + std::clamp(swing, 0.0, 0.75) / 3.0;
        for (int i = std::max(0, from); i < n; ++i)
        {
            const double pair = 2.0 * stepBeats, b = beatPos + 1e-9;
            if (b < 0.0)
            {
                beatPos += perSample;
                continue;
            }  // S5.41: waiting for the bar to join
            const double pairIndex = std::floor(b / pair);
            const bool second = (b - pairIndex * pair) / pair >= split;
            const long long k = static_cast<long long>(pairIndex) * 2 + (second ? 1 : 0);
            if (k != lastStep)
            {
                lastStep = k;
                for (int t = 0; t < drumTracks; ++t)
                {
                    const auto ti = static_cast<std::size_t>(t);
                    const int len = std::clamp(p.length[ti], 1, drumMaxSteps);
                    const auto idx = static_cast<int>(((k % len) + len) % len);
                    shown[ti] = idx;
                    if (const auto v = p.steps[ti][static_cast<std::size_t>(idx)]; v != drumOff)
                    {
                        emit(i, t, drumVelocity(v));
                    }
                }
            }
            beatPos += perSample;
        }
    }

private:
    double sampleRate = 48000.0, beatPos = 0.0;
    long long lastStep = -1;
    bool run = false;
    std::array<int, drumTracks> shown{-1, -1, -1, -1, -1, -1, -1, -1};
};

}  // namespace lmw::dsp
