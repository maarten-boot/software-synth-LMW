// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.18 (Phase 88): a control names the parameter(s) it sets, so /modules can list every setting with the
// control's tooltip (the one "what it does" text of the app and docs/Modules.md). A family of numbered parameters
// is one tag with "#" for the number ("additive.level#": additive.level1 ... additive.level9). A view or panel root
// names its module ("lmw.module"), for the controls inside it.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace lmw::app {
inline const juce::Identifier kParamTag{"lmw.param"};
inline const juce::Identifier kModuleTag{"lmw.module"};

inline void tagParam(juce::Component& c, const juce::String& id) {
    auto& props = c.getProperties();
    const auto old = props[kParamTag].toString();
    if (old.isEmpty()) props.set(kParamTag, id);
    else if (!juce::StringArray::fromTokens(old, ",", "").contains(id)) props.set(kParamTag, old + "," + id);
}
inline void tagModule(juce::Component& c, const juce::String& name) { c.getProperties().set(kModuleTag, name); }
// S5.49 (Phase 102): an output socket outside the panels (the Steps tab's), by its lmw::dsp::Out index.
inline const juce::Identifier kOutSocketTag{"lmw.outsocket"};
inline void tagOutSocket(juce::Component& c, int port) { c.getProperties().set(kOutSocketTag, port); }
}  // namespace lmw::app
