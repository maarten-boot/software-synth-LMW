// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.43 (Phase 80): a thin box around related controls — a 1 px frame in the text colour, its title in the top
// edge on the background (as a group box), black on white like the text (S6.2).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "app/ThemeInk.h"
#include <vector>

namespace lmw::app
{

struct Box
{
    juce::Rectangle<int> area;
    juce::String title;
};

inline constexpr int boxTitleH = 14, boxPad = 4;  // room for the title above the controls, and inside the frame

// The area for a box's controls: `area` less the title line and the padding.
inline juce::Rectangle<int> boxInner(juce::Rectangle<int> area)
{
    return area.withTrimmedTop(boxTitleH).reduced(boxPad, 0).withTrimmedBottom(boxPad);
}

inline void drawBoxes(juce::Graphics& g, const std::vector<Box>& boxes, float fontPx)
{
    g.setFont(juce::FontOptions(fontPx));
    for (const auto& b : boxes)
    {
        const auto frame = b.area.toFloat().withTrimmedTop(boxTitleH / 2.0f).reduced(0.5f);
        g.setColour(kFg);
        g.drawRect(frame, 1.0f);
        const int w = juce::roundToInt(juce::GlyphArrangement::getStringWidth(juce::FontOptions(fontPx), b.title)) + 8;
        const auto titleArea = juce::Rectangle<int>(b.area.getX() + 8, b.area.getY(), w, boxTitleH);
        g.setColour(kBg);
        g.fillRect(titleArea);
        g.setColour(kFg);
        g.drawText(b.title, titleArea, juce::Justification::centred, false);
    }
}

}  // namespace lmw::app
