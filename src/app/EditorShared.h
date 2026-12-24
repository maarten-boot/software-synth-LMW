// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S2.5: what the PluginEditor*.cpp files share (moved from PluginEditor.cpp).
#pragma once
#include "PluginEditor.h"
#include "ThemeInk.h"
#include "RoutingView.h"  // Spec S6.39
#include "ParamTag.h"     // Spec S7.18

namespace
{
using lmw::app::toJuce;  // Spec S6.29: kFg / kBg follow the theme (ThemeInk.h)
using lmw::app::kBg;
using lmw::app::kFg;
}

namespace
{
const juce::Identifier kCompactProp{"uiCompact"};    // stored in the plugin/standalone state (S6.4, a bool; read only)
const juce::Identifier kViewProp{"uiView"};          // Spec S6.34: the view size 0..4 (ViewSize), replaces uiCompact
const juce::Identifier kKeyboardProp{"uiKeyboard"};  // Spec S6.12: on-screen keyboard shown
const juce::Identifier kLayoutProp{"uiLayout"};      // rack layout (Spec S6.5), RackLayout::serialize()
const juce::Identifier kWindowProp{"uiWindow"};      // Spec S6.49: the plugin window's size as dragged, "w h"
constexpr int kMaxRows = 10;                         // Spec S6.44 (was 6, S6.21; 4 before): more rows, the rack scrolls
constexpr int kSmallestW = lmw::ui::smallestWindow.w,
              kSmallestH = lmw::ui::smallestWindow.h;  // Spec S6.21: the smallest window

inline juce::String pct(float v)
{
    return juce::String(juce::roundToInt(v * 100.0f)) + " %";
}

constexpr std::array<const char*, 14> tabNames{
    "Synth",    "Effects",     "Matrix",        "Notes",    "Schematic", "Assistant", "Drums", "Synth 2",
    "Matrix 2", "Schematic 2", "Sound routing", "Additive", "Steps",     "FM 6"};  // S5.49: Steps (12)   // S5.44:
                                                                                   // Additive (11)   // showTab order
                                                                                   // // also the tab box (S6.37)
}
