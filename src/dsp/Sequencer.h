// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.35 (Phase 62): SEQ — a classic 16-step sequencer. A clock in beats (the host's position in a DAW, its own
// tempo in the standalone); steps two by two in pairs, Swing moving the second of each pair later (0 = straight,
// 50 % = triplet feel, 75 % = the second at three quarters of the pair). A step plays its note (On: released after
// Gate length; Tie: held into the next step, legato — the new note starts before the old one ends, so glide works;
// the same note tied is not played again), Off is a rest. Accent: velocity 127, else 80. Every note-on gets its
// note-off (also at Stop). Humanize (user 2026-11-29: "slightly randomise the step beat to give it a more human
// dimension"): each step starts a random 0 .. 15 ms x Humanize late (never early) and its velocity varies up to
// +-15 % x Humanize; 0 = exactly as written. Pure C++, no JUCE; audio thread, no allocation.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace lmw::dsp
{

inline constexpr int seqSteps = 16;
inline constexpr int seqMaxSteps = 32;                         // Spec S5.36: SEQ 1 and SEQ 2 chained
inline constexpr int seqNoteLowest = 24, seqNoteHighest = 96;  // C1 .. C7
enum class SeqGate
{
    On = 0,
    Tie,
    Off
};
inline constexpr std::array<const char*, 3> seqGateNames{"On", "Tie", "Off"};
enum class SeqRate
{
    Eighth = 0,
    Sixteenth,
    ThirtySecond,
    EighthTriplet,
    SixteenthTriplet
};
inline constexpr std::array<const char*, 5> seqRateNames{"1/8", "1/16", "1/32", "1/8T", "1/16T"};
inline constexpr std::array<double, 5> seqRateBeats{0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0};
enum class SeqMode
{
    Free = 0,
    Key
};
inline constexpr std::array<const char*, 2> seqModeNames{"Free", "Key"};
inline constexpr float seqAccentVelocity = 127.0f / 127.0f, seqVelocity = 80.0f / 127.0f;
inline constexpr int seqKeyCentre = 60;  // Key mode: C4 plays the pattern as written

struct SeqStep
{
    int note = 48;  // C3
    SeqGate gate = SeqGate::On;
    bool accent = false;
    int part = 0;  // Spec S5.36: 0 = SEQ 1, 1 = SEQ 2 (chained)
};

struct SeqSettings
{
    std::array<SeqStep, seqMaxSteps> steps{};
    int length = seqSteps;  // 1 .. 16 (32 chained)
    double bpm = 120.0;
    SeqRate rate = SeqRate::Sixteenth;
    double swing = 0.0;       // 0 .. 0.75
    double gateLength = 0.5;  // 0.1 .. 1 of the step
    double humanize = 0.0;    // 0 .. 1
};

inline constexpr double seqHumanizeSeconds = 0.015, seqHumanizeVelocity = 0.15;

// An event at `offset` samples into the block, with the outputs after it (seq.pitch 1.0 per octave from C4, gate,
// accent).
struct SeqEvent
{
    enum class Kind
    {
        On,
        Off,
        Cv,
        Control,
        Bend
    } kind = Kind::Cv;  // S5.45: the PLAYER's controllers and bend (part 2)
    int offset = 0;
    int note = 0;
    float velocity = 0.0f;
    float pitch = 0.0f, gate = 0.0f, accent = 0.0f;
    int part = 0;     // Spec S5.36: whose step (its outputs, its target)
    int channel = 0;  // Spec S5.37: the PLAYER's (part 2) MIDI channel
    float cv = 0.0f;  // Spec S5.49: a STEPS track's CV (parts 4 .. 7)
};

class Sequencer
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

    int step() const noexcept
    {
        return shownStep;
    }  // the step playing (0 .. 31), -1 when stopped

    double beat() const noexcept
    {
        return beatPos;
    }

    float pitchOut() const noexcept
    {
        return pitch;
    }

    float gateOut() const noexcept
    {
        return sounding >= 0 ? 1.0f : 0.0f;
    }

    float accentOut() const noexcept
    {
        return sounding >= 0 && accented ? 1.0f : 0.0f;
    }

    // Starts at `beat` (0: from step 1); the first step plays at once.
    void start(double fromBeat = 0.0) noexcept
    {
        run = true;
        beatPos = fromBeat;
        lastStep = -1;
        waiting = 0;
        seed = seed * 1664525u + 1013904223u + static_cast<unsigned>(fromBeat * 1000.0);  // a new random run each start
    }

    void setSeed(unsigned s) noexcept
    {
        seed = s == 0 ? 1u : s;
    }  // tests

    // Moves the clock (host position) without playing anything by itself.
    void setBeat(double b) noexcept
    {
        beatPos = b;
    }

    // Stops; a sounding note gets its note-off (at `offset`).
    template <typename Emit>
    void stop(int offset, Emit&& emit) noexcept
    {
        if (sounding >= 0)
        {
            emitOff(offset, emit);
        }
        run = false;
        lastStep = -1;
        shownStep = -1;
        waiting = 0;
    }

    // Runs `n` samples; events in time order through emit(SeqEvent). transpose: semitones (Key mode).
    template <typename Emit>
    void process(int n, const SeqSettings& s, int transpose, Emit&& emit) noexcept
    {
        if (!run)
        {
            return;
        }
        const double perSample = std::clamp(s.bpm, 20.0, 400.0) / 60.0 / sampleRate;
        const double stepBeats = seqRateBeats[static_cast<std::size_t>(std::clamp(static_cast<int>(s.rate), 0, 4))];
        const double split = 0.5 + std::clamp(s.swing, 0.0, 0.75) / 3.0;  // the first step's share of a pair
        const int length = std::clamp(s.length, 1, seqMaxSteps);
        for (int i = 0; i < n; ++i)
        {
            const double pair = 2.0 * stepBeats;
            const double b = beatPos + 1e-9;  // the sum of per-sample steps lands a hair early
            if (b < 0.0)
            {
                beatPos += perSample;
                continue;
            }  // S5.41: waiting for the drums' next bar
            const double pairIndex = std::floor(b / pair);
            const double u = (b - pairIndex * pair) / pair;
            const bool second = u >= split;
            const double frac = second ? (u - split) / (1.0 - split) : u / split;
            const long long k = static_cast<long long>(pairIndex) * 2 + (second ? 1 : 0);
            if (k != lastStep)
            {
                lastStep = k;
                const auto index = static_cast<int>(((k % length) + length) % length);
                pending = s.steps[static_cast<std::size_t>(index)];
                shownStep = index;
                const double h = std::clamp(s.humanize, 0.0, 1.0);
                lateFrac = 0.0;
                velocityScale = 1.0;
                waiting = 0;
                if (h > 0.0)
                {  // Humanize: late by a random amount, velocity varied
                    const double stepSamples = (second ? 1.0 - split : split) * pair / perSample;
                    waiting = static_cast<int>(random() * h * seqHumanizeSeconds * sampleRate);
                    lateFrac = stepSamples > 0.0 ? static_cast<double>(waiting) / stepSamples : 0.0;
                    velocityScale = 1.0 + h * seqHumanizeVelocity * (2.0 * random() - 1.0);
                }
                if (waiting == 0)
                {
                    enterStep(i, pending, transpose, emit);
                }
            }
            else if (waiting > 0)
            {
                if (--waiting == 0)
                {
                    enterStep(i, pending, transpose, emit);
                }
            }
            else if (sounding >= 0 && !tied && frac >= std::clamp(s.gateLength, 0.1, 1.0) + lateFrac)
            {
                emitOff(i, emit);  // the gate length is over
            }
            beatPos += perSample;
        }
    }

private:
    template <typename Emit>
    void enterStep(int offset, const SeqStep& st, int transpose, Emit&& emit) noexcept
    {
        if (st.gate == SeqGate::Off)
        {  // a rest (a tied note ends here)
            if (sounding >= 0)
            {
                emitOff(offset, emit);
            }
            tied = false;
            return;
        }
        const int oldPart = soundingPart;
        const int note = std::clamp(st.note + transpose, 0, 127);
        const bool continues = tied && sounding == note;  // tied into the same note: not played again
        if (!continues)
        {
            const int old = sounding;
            sounding = note;
            accented = st.accent;
            pitch = static_cast<float>(note - seqKeyCentre) / 12.0f;
            const float velocity = std::clamp(
                static_cast<float>((st.accent ? seqAccentVelocity : seqVelocity) * velocityScale), 0.05f, 1.0f);
            soundingPart = st.part;
            emit(SeqEvent{SeqEvent::Kind::On, offset, note, velocity, pitch, 1.0f, st.accent ? 1.0f : 0.0f, st.part});
            if (old >= 0)
            {
                emit(SeqEvent{SeqEvent::Kind::Off, offset, old, 0.0f, pitch, oldPart == st.part ? 1.0f : 0.0f,
                              oldPart == st.part ? accentOut() : 0.0f, oldPart});  // legato
            }
        }
        tied = st.gate == SeqGate::Tie;
    }

    template <typename Emit>
    void emitOff(int offset, Emit&& emit) noexcept
    {
        const int note = sounding;
        sounding = -1;
        tied = false;
        emit(SeqEvent{SeqEvent::Kind::Off, offset, note, 0.0f, pitch, 0.0f, 0.0f, soundingPart});
    }

    double random() noexcept
    {  // 0 .. 1 (xorshift32)
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return static_cast<double>(seed) / 4294967296.0;
    }

    double sampleRate = 48000.0, beatPos = 0.0, lateFrac = 0.0, velocityScale = 1.0;
    SeqStep pending{};
    int waiting = 0;
    unsigned seed = 0x9E3779B9u;
    long long lastStep = -1;
    int shownStep = -1, sounding = -1, soundingPart = 0;
    bool run = false, tied = false, accented = false;
    float pitch = 0.0f;
};

}  // namespace lmw::dsp
