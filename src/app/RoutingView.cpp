// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.39 (Phase 69): the Sound routing page (see RoutingView.h).
#include "RoutingView.h"
#include "PluginEditor.h"
#include "ThemeInk.h"
#include "ParamTag.h"  // Spec S7.18
#include "dsp/Layer.h"

namespace
{
using lmw::app::kFg;
using lmw::app::kBg;
using lmw::app::toJuce;
namespace P = lmw::param;
using Unit = lmw::ui::theme::Unit;
constexpr Unit kSynth1 = Unit::Vco, kSynth2 = Unit::Env;  // the two sounds' tints (with their names on them)

juce::String noteText(int n)
{
    return juce::String(lmw::dsp::noteName(n));
}
}

RoutingView::RoutingView(LMWSynthEditor& e) : editor(e)
{
    setTitle("Sound routing");
    setDescription(
        "Synth 1 (the main sound) and Synth 2 (the LAYER sound): their sounds, levels and which keys play them");
    intro.setText("Which keys and MIDI channels play Synth 1, Synth 2 or both. Synth 2 is added to Synth 1 before the "
                  "effects; the effects are shared.",
                  juce::dontSendNotification);
    addAndMakeVisible(intro);
    for (auto* t : {&title1, &title2})
    {
        t->setInterceptsMouseClicks(false, false);
        addAndMakeVisible(*t);
    }
    title1.setText("Synth 1 (main)", juce::dontSendNotification);
    title2.setText("Synth 2 (layer)", juce::dontSendNotification);
    for (auto* n : {&name1, &name2})
    {
        n->setFont(juce::FontOptions(20.0f, juce::Font::bold));
        n->setMinimumHorizontalScale(0.7f);
        addAndMakeVisible(*n);
    }
    name1.setTooltip("Synth 1's sound: the one on the Synth, Matrix and Schematic pages (the patch name)");
    name2.setTooltip("Synth 2's sound: the LAYER, played together with Synth 1 (Off: none, nothing extra runs)");

    sound1.setTooltip("Synth 1's sound: a built-in instrument preset or one of yours (as the header's Presets)");
    sound1.onClick = [this]
    {
        editor.showInstrumentMenu(&sound1);
    };
    sound2.setTooltip(
        "Synth 2's sound: Off, a built-in instrument preset, your presets, a patch file or a copy of Synth 1");
    sound2.onClick = [this]
    {
        editor.showLayerMenu(&sound2);
    };
    edit1.setTooltip("Edit Synth 1: the Synth page");
    edit1.onClick = [this]
    {
        editor.showTab(0);
    };
    edit2.setTooltip(
        "Edit Synth 2: the Synth 2 page (the same panels with Synth 2's sound; what you hear stays the same)");
    edit2.onClick = [this]
    {
        editor.showTab(7);
    };
    swap.setTooltip("Swap: Synth 2's sound becomes Synth 1's and the other way round, for good (an undo step). "
                    "To only edit Synth 2, use Edit Synth 2.");
    swap.onClick = [this]
    {
        editor.swapLayer();
        refresh();
    };
    for (auto* b : {&sound1, &sound2, &edit1, &edit2, &swap})
    {
        addAndMakeVisible(*b);
    }

    addRow(volume1, P::gain, "Volume", "Synth 1's OUT Volume (the same fader as on the Synth page)");
    addRow(level2, P::layerLevel, "Level", "How loud Synth 2 is next to Synth 1");
    addRow(transpose2, P::layerTranspose, "Transpose",
           "Synth 2's notes this many semitones up or down (12 = an octave)");
    addRow(detune2, P::layerDetune, "Detune", "Synth 2 a few cents off: a fuller, chorus-like sound");

    for (const auto* md : lmw::dsp::layerModeNames)
    {
        mode.addItem(md, mode.getNumItems() + 1);
    }
    for (int k = lmw::dsp::layerSplitLowest; k <= lmw::dsp::layerSplitHighest; ++k)
    {
        split.addItem(noteText(k), split.getNumItems() + 1);
    }
    mode.setTooltip(
        "Layer: every key plays both. Split low: below the split key Synth 2, from it Synth 1. Split high: "
        "the other way round. Channel 2: MIDI channel 2 plays Synth 2, every other channel (and the on-screen "
        "and computer keys) Synth 1.");
    split.setTooltip("The split key (Split low / high): also by dragging on the bar below, and marked on the keyboard");
    modeAttachment = std::make_unique<ComboAttachment>(editor.processor.state(), P::layerMode, mode);
    splitAttachment = std::make_unique<ComboAttachment>(editor.processor.state(), P::layerSplit, split);
    lmw::app::tagParam(mode, P::layerMode);  // Spec S7.18
    lmw::app::tagParam(split, P::layerSplit);
    lmw::app::tagModule(*this, "Sound routing");
    mode.onChange = [this]
    {
        refresh();
    };
    split.onChange = [this]
    {
        refresh();
    };
    modeLabel.setText("Mode", juce::dontSendNotification);
    splitLabel.setText("Split key", juce::dontSendNotification);
    for (auto* c : {static_cast<juce::Component*>(&mode), static_cast<juce::Component*>(&split),
                    static_cast<juce::Component*>(&modeLabel), static_cast<juce::Component*>(&splitLabel),
                    static_cast<juce::Component*>(&routeText)})
    {
        addAndMakeVisible(*c);
    }
    routeText.setJustificationType(juce::Justification::topLeft);
    bar.setTitle("Keys");
    bar.setTooltip("Which sound each key plays. In Split low / high drag to move the split key.");
    addAndMakeVisible(bar);
    refresh();
}

RoutingView::~RoutingView() = default;

void RoutingView::addRow(Row& r, const char* paramId, const juce::String& text, const juce::String& tip)
{
    r.label.setText(text, juce::dontSendNotification);
    r.slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 86, 24);
    r.slider.setTooltip(tip);
    r.label.setTooltip(tip);
    r.slider.setTitle(text);
    r.attachment = std::make_unique<SliderAttachment>(editor.processor.state(), paramId, r.slider);
    lmw::app::tagParam(r.slider, paramId);  // Spec S7.18
    addAndMakeVisible(r.label);
    addAndMakeVisible(r.slider);
}

void RoutingView::refresh()
{
    const bool layer = editor.processor.layerSound().has_value();
    const auto now = juce::String(static_cast<int>(layer)) + "|" + editor.processor.patchName() + "|" +
                     editor.layerLabel() + "|" + juce::String(static_cast<int>(editor.processor.layerMode())) + "|" +
                     juce::String(editor.processor.layerSplitNote());
    if (now == shown)
    {
        return;
    }
    shown = now;
    name1.setText(editor.processor.patchName().isNotEmpty() ? editor.processor.patchName() : juce::String("(no name)"),
                  juce::dontSendNotification);
    name2.setText(editor.layerLabel(), juce::dontSendNotification);
    for (juce::Component* c :
         {static_cast<juce::Component*>(&edit2), static_cast<juce::Component*>(&swap),
          static_cast<juce::Component*>(&level2.slider), static_cast<juce::Component*>(&transpose2.slider),
          static_cast<juce::Component*>(&detune2.slider)})
    {
        c->setEnabled(layer);
    }
    const auto m = editor.processor.layerMode();
    const bool splitMode = m == lmw::dsp::LayerMode::SplitLow || m == lmw::dsp::LayerMode::SplitHigh;
    split.setEnabled(splitMode);
    const auto key = noteText(editor.processor.layerSplitNote());
    juce::String t;
    if (!layer)
    {
        t = "Synth 2 is Off: every key plays Synth 1. Choose a sound for Synth 2 to play two sounds.";
    }
    else if (m == lmw::dsp::LayerMode::Layer)
    {
        t = "Every key plays both sounds.";
    }
    else if (m == lmw::dsp::LayerMode::SplitLow)
    {
        t = "Below " + key + ": Synth 2. From " + key + ": Synth 1.";
    }
    else if (m == lmw::dsp::LayerMode::SplitHigh)
    {
        t = "Below " + key + ": Synth 1. From " + key + ": Synth 2.";
    }
    else
    {
        t = "MIDI channel 2: Synth 2. Every other channel, the on-screen and the computer keys: Synth 1.";
    }
    routeText.setText(t, juce::dontSendNotification);
    bar.repaint();
    repaint();
}

void RoutingView::resized()
{
    auto area = getLocalBounds().reduced(12);
    intro.setBounds(area.removeFromTop(26));
    area.removeFromTop(8);
    auto top = area.removeFromTop(juce::jmin(300, area.getHeight() - 140));
    const int colW = juce::jmin(460, (top.getWidth() - 24) * 2 / 5);
    column1 = top.removeFromLeft(colW);
    column2 = top.removeFromRight(colW);
    middle = top.reduced(16, 0);
    auto lay = [&](juce::Rectangle<int> c, juce::Label& title, juce::Label& name, juce::TextButton& sound,
                   juce::TextButton& edit, std::initializer_list<Row*> rows)
    {
        title.setBounds(c.removeFromTop(30).reduced(8, 2));
        c.reduce(10, 6);
        name.setBounds(c.removeFromTop(32));
        c.removeFromTop(6);
        auto buttons = c.removeFromTop(30);
        sound.setBounds(buttons.removeFromLeft(110));
        buttons.removeFromLeft(8);
        edit.setBounds(buttons.removeFromLeft(150));
        c.removeFromTop(12);
        for (auto* r : rows)
        {
            auto row = c.removeFromTop(32);
            r->label.setBounds(row.removeFromLeft(90));
            r->slider.setBounds(row);
            c.removeFromTop(4);
        }
    };
    lay(column1, title1, name1, sound1, edit1, {&volume1});
    lay(column2, title2, name2, sound2, edit2, {&level2, &transpose2, &detune2});
    auto mid = middle.withTrimmedTop(30);
    swap.setBounds(mid.removeFromTop(32).withSizeKeepingCentre(juce::jmin(160, mid.getWidth()), 32));
    mid.removeFromTop(14);
    auto row = mid.removeFromTop(28);
    modeLabel.setBounds(row.removeFromLeft(80));
    mode.setBounds(row.removeFromLeft(juce::jmin(160, row.getWidth())));
    mid.removeFromTop(6);
    row = mid.removeFromTop(28);
    splitLabel.setBounds(row.removeFromLeft(80));
    split.setBounds(row.removeFromLeft(juce::jmin(160, row.getWidth())));
    mid.removeFromTop(10);
    routeText.setBounds(mid.removeFromTop(80));
    area.removeFromTop(14);
    bar.setBounds(area.removeFromTop(juce::jmin(110, area.getHeight())));
}

void RoutingView::paint(juce::Graphics& g)
{
    g.fillAll(kBg);
    const auto& pal = editor.palette;
    for (const auto& [c, unit, title] : {std::tuple{column1, kSynth1, &title1}, std::tuple{column2, kSynth2, &title2}})
    {
        const auto fill = pal.unitColour(unit);
        g.setColour(toJuce(fill));
        g.fillRect(c.withHeight(30));
        title->setColour(juce::Label::textColourId, toJuce(pal.textOn(fill)));
        title->setFont(juce::FontOptions(17.0f, juce::Font::bold));
        g.setColour(kFg);
        g.drawRect(c, 2);
    }
}

// ---- the key bar ----

float RoutingView::KeyBar::xOf(int note) const noexcept
{
    const int lo = lmw::dsp::layerSplitLowest, hi = lmw::dsp::layerSplitHighest + 1;
    return 6.0f + static_cast<float>(getWidth() - 12) * static_cast<float>(note - lo) / static_cast<float>(hi - lo);
}

int RoutingView::KeyBar::noteAt(float x) const noexcept
{
    const int lo = lmw::dsp::layerSplitLowest, hi = lmw::dsp::layerSplitHighest;
    const float f = (x - 6.0f) / static_cast<float>(std::max(1, getWidth() - 12));
    return std::clamp(lo + juce::roundToInt(f * static_cast<float>(hi + 1 - lo)), lo, hi);
}

void RoutingView::KeyBar::paint(juce::Graphics& g)
{
    auto& ed = view.editor;
    const auto& pal = ed.palette;
    const bool layer = ed.processor.layerSound().has_value();
    const auto m = ed.processor.layerMode();
    const int lo = lmw::dsp::layerSplitLowest, hi = lmw::dsp::layerSplitHighest + 1, sp = ed.processor.layerSplitNote();
    const float laneH = (static_cast<float>(getHeight()) - 22.0f) / 2.0f;
    auto lane = [&](int k, int from, int to, Unit unit, const juce::String& text)
    {
        const float y = 2.0f + static_cast<float>(k) * laneH;
        const juce::Rectangle<float> r(xOf(from), y, xOf(to) - xOf(from), laneH - 4.0f);
        if (r.getWidth() <= 0.0f)
        {
            return;
        }
        const auto fill = pal.unitColour(unit);
        g.setColour(toJuce(fill));
        g.fillRect(r);
        g.setColour(kFg);
        g.drawRect(r, 1.5f);
        g.setColour(toJuce(pal.textOn(fill)));
        g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
        g.drawText(text, r.reduced(6, 0), juce::Justification::centred, true);
    };
    const auto range = [](int a, int b)
    {
        return noteText(a) + juce::String::fromUTF8(" \xe2\x80\x93 ") + noteText(b - 1);
    };
    if (!layer)
    {
        lane(0, lo, hi, kSynth1, "Synth 1: every key");
        g.setColour(kFg);
        g.setFont(juce::FontOptions(14.0f));
        g.drawText("Synth 2: Off", juce::Rectangle<float>(xOf(lo), 2.0f + laneH, xOf(hi) - xOf(lo), laneH - 4.0f),
                   juce::Justification::centred);
    }
    else if (m == lmw::dsp::LayerMode::Layer)
    {
        lane(0, lo, hi, kSynth1, "Synth 1: every key");
        lane(1, lo, hi, kSynth2, "Synth 2: every key");
    }
    else if (m == lmw::dsp::LayerMode::Channel2)
    {
        lane(0, lo, hi, kSynth1, "Synth 1: every key (all channels but 2)");
        lane(1, lo, hi, kSynth2, "Synth 2: MIDI channel 2");
    }
    else
    {
        const bool low2 = m == lmw::dsp::LayerMode::SplitLow;
        lane(0, low2 ? sp : lo, low2 ? hi : sp, kSynth1, "Synth 1: " + (low2 ? range(sp, hi) : range(lo, sp)));
        lane(1, low2 ? lo : sp, low2 ? sp : hi, kSynth2, "Synth 2: " + (low2 ? range(lo, sp) : range(sp, hi)));
        const float x = xOf(sp);
        g.setColour(kFg);
        g.fillRect(juce::Rectangle<float>(x - 1.5f, 0.0f, 3.0f, laneH * 2.0f));
        juce::Path handle;
        handle.addTriangle(x - 7.0f, laneH * 2.0f + 8.0f, x + 7.0f, laneH * 2.0f + 8.0f, x, laneH * 2.0f - 2.0f);
        g.fillPath(handle);
    }
    g.setColour(kFg);  // octave marks: C0 .. C8
    g.setFont(juce::FontOptions(12.0f));
    for (int n = lo; n < hi; n += 12)
    {
        const float x = xOf(n);
        g.drawLine(x, laneH * 2.0f, x, laneH * 2.0f + 4.0f);
        g.drawText(noteText(n), juce::Rectangle<float>(x - 20.0f, laneH * 2.0f + 4.0f, 40.0f, 16.0f),
                   juce::Justification::centred);
    }
}

void RoutingView::KeyBar::mouseDown(const juce::MouseEvent& e)
{
    const auto m = view.editor.processor.layerMode();
    if (m != lmw::dsp::LayerMode::SplitLow && m != lmw::dsp::LayerMode::SplitHigh)
    {
        return;
    }
    if (auto* p = view.editor.processor.state().getParameter(P::layerSplit))
    {
        p->beginChangeGesture();  // one undo step per drag (S6.14)
        dragging = true;
        mouseDrag(e);
    }
}

void RoutingView::KeyBar::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging)
    {
        return;
    }
    if (auto* p = view.editor.processor.state().getParameter(P::layerSplit))
    {
        const int index = noteAt(e.position.x) - lmw::dsp::layerSplitLowest;
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(index)));
        view.refresh();
    }
}

void RoutingView::KeyBar::mouseUp(const juce::MouseEvent&)
{
    if (!dragging)
    {
        return;
    }
    dragging = false;
    if (auto* p = view.editor.processor.state().getParameter(P::layerSplit))
    {
        p->endChangeGesture();
    }
}
