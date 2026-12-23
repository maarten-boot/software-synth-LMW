// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.33 (Phase 60): LAYER — a second sound under the main one. Which engine a note goes to (Layer, Split low,
// Split high, Channel 2), remembered per channel and note so its note-off goes where its note-on went (a mode or
// split key changed while a key is held never leaves a note hanging). Pure C++, no JUCE; audio thread, no allocation.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>

namespace lmw::dsp
{

enum class LayerMode
{
    Layer = 0,
    SplitLow = 1,
    SplitHigh = 2,
    Channel2 = 3
};
inline constexpr std::array<const char*, 4> layerModeNames{"Layer", "Split low", "Split high", "Channel 2"};
inline constexpr int layerSplitLowest = 12, layerSplitHighest = 108;  // C0 .. C8 (MIDI notes; C4 = 60)
inline constexpr int layerSplitDefault = 60;

struct LayerRoute
{
    bool main = true, layer = false;
    int layerNote = 0;  // the layer's note (transposed)
};

// The engines a note-on goes to. layerOn: a layer sound is chosen. channel 1..16 (0 counts as 1).
constexpr LayerRoute routeNote(LayerMode mode, bool layerOn, int note, int channel, int split, int transpose) noexcept
{
    LayerRoute r;
    r.layerNote = std::clamp(note + transpose, 0, 127);
    if (!layerOn)
    {
        return r;
    }
    switch (mode)
    {
        case LayerMode::Layer: r.layer = true; break;
        case LayerMode::SplitLow:
            r.layer = note < split;
            r.main = !r.layer;
            break;
        case LayerMode::SplitHigh:
            r.layer = note >= split;
            r.main = !r.layer;
            break;
        case LayerMode::Channel2:
            r.layer = channel == 2;
            r.main = !r.layer;
            break;
    }
    return r;
}

// Remembers each held note's route (16 channels x 128 notes).
class LayerRouter
{
public:
    // target (Spec S5.36, a sequencer's Target): 0 the main sound only, 1 the layer only (the main sound without a
    // layer), 2 as routeNote.
    LayerRoute on(LayerMode mode, bool layerOn, int note, int channel, int split, int transpose,
                  int target = 2) noexcept
    {
        auto r = routeNote(mode, layerOn, note, channel, split, transpose);
        if (target == 0)
        {
            r.main = true;
            r.layer = false;
        }
        else if (target == 1)
        {
            r.layer = layerOn;
            r.main = !layerOn;
        }
        auto& h = held[index(channel, note)];
        h.bits = static_cast<std::uint8_t>(h.bits | (r.main ? 1 : 0) | (r.layer ? 2 : 0));
        if (r.layer)
        {
            h.layerNote = static_cast<std::uint8_t>(r.layerNote);
        }
        return r;
    }

    // The route its note-on took (nothing when it was never on); forgets it.
    LayerRoute off(int note, int channel) noexcept
    {
        auto& h = held[index(channel, note)];
        LayerRoute r{(h.bits & 1) != 0, (h.bits & 2) != 0, h.layerNote};
        h = {};
        return r;
    }

    void clear() noexcept
    {
        held.fill({});
    }

private:
    struct Held
    {
        std::uint8_t bits = 0, layerNote = 0;
    };

    static std::size_t index(int channel, int note) noexcept
    {
        return static_cast<std::size_t>(std::clamp(channel, 1, 16) - 1) * 128 +
               static_cast<std::size_t>(std::clamp(note, 0, 127));
    }

    std::array<Held, 16 * 128> held{};
};

// The split key's name ("C4", "F#3"), MIDI note 60 = C4.
inline const char* noteName(int note) noexcept
{
    static const std::array<std::array<char, 5>, 128> names = []
    {
        std::array<std::array<char, 5>, 128> n{};
        const char* pc[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        for (int i = 0; i < 128; ++i)
        {
            const int octave = i / 12 - 1;
            const char* p = pc[i % 12];
            std::size_t k = 0;
            for (; *p != '\0'; ++p)
            {
                n[static_cast<std::size_t>(i)][k++] = *p;
            }
            if (octave < 0)
            {
                n[static_cast<std::size_t>(i)][k++] = '-';
            }
            n[static_cast<std::size_t>(i)][k++] = static_cast<char>('0' + std::abs(octave));
            n[static_cast<std::size_t>(i)][k] = '\0';
        }
        return n;
    }();
    return names[static_cast<std::size_t>(std::clamp(note, 0, 127))].data();
}

}  // namespace lmw::dsp
