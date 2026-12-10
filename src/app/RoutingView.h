// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.39 (Phase 69): the Sound routing page — Synth 1 (the main sound) and Synth 2 (the LAYER sound) side by
// side: each with its name, a Sound menu and Edit (to Synth / Synth 2), Synth 1's Volume, Synth 2's Level,
// Transpose and Detune; between them Swap, Mode and the split key; below, a bar over the keys that shows which
// sound each key plays (the split key draggable). Colours from the theme (Synth 1 the VCO tint, Synth 2 the ENV
// tint), text always on them, never colour alone.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

class LMWSynthEditor;

class RoutingView final : public juce::Component {
public:
    explicit RoutingView(LMWSynthEditor& editor);
    ~RoutingView() override;
    void resized() override;
    void paint(juce::Graphics& g) override;
    void refresh();                                       // names, enabled states, the bar (the editor's timer)

    // The key bar: lowest to highest split key, the ranges by the LAYER mode; drag sets layer.split.
    class KeyBar final : public juce::Component, public juce::SettableTooltipClient {
    public:
        explicit KeyBar(RoutingView& v) : view(v) {}
        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseDrag(const juce::MouseEvent& e) override;
        void mouseUp(const juce::MouseEvent& e) override;
        int noteAt(float x) const noexcept;
        float xOf(int note) const noexcept;
    private:
        RoutingView& view;
        bool dragging = false;
    };

private:
    friend class KeyBar;
    LMWSynthEditor& editor;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    struct Row {
        juce::Label label;
        juce::Slider slider{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
        std::unique_ptr<SliderAttachment> attachment;
    };
    void addRow(Row& r, const char* paramId, const juce::String& text, const juce::String& tip);
    juce::Label title1, title2, name1, name2, intro, routeText, modeLabel, splitLabel;
    juce::TextButton sound1{juce::String::fromUTF8("Sound \xe2\x96\xbe")}, edit1{juce::String::fromUTF8("Edit Synth 1 \xe2\x80\xba")},
                     sound2{juce::String::fromUTF8("Sound \xe2\x96\xbe")}, edit2{juce::String::fromUTF8("Edit Synth 2 \xe2\x80\xba")},
                     swap{juce::String::fromUTF8("\xe2\x87\x84 Swap")};
    Row volume1, level2, transpose2, detune2;
    juce::ComboBox mode, split;
    std::unique_ptr<ComboAttachment> modeAttachment, splitAttachment;
    KeyBar bar{*this};
    juce::Rectangle<int> column1, column2, middle;
    juce::String shown;                                   // what refresh() last showed (repaint only on a change)
};
