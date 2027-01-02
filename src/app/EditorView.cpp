// SPDX-License-Identifier: AGPL-3.0-or-later
// LMWSynthEditor: tabs, Schematic layout, play strip, scrolling, 9P /preset /view /snapshot, use (Spec S2.5: split from
// PluginEditor.cpp, code unchanged).
#include "ChangesText.h"  // generated from architecture/Changes.md
#include "TermsView.h"
#include "SocketRing.h"
#include "PluginEditor.h"
#include "ThemeInk.h"
#include "ProcessMemory.h"
#include "AssistantView.h"
#include "AssistantSettings.h"
#include "KeyStore.h"
#if JUCE_LINUX || JUCE_MAC || JUCE_BSD
#include <sys/stat.h>
#endif
#include "ThemeDialog.h"
#include "app/InstrumentInfo.h"
#include "app/InstrumentPresets.h"
#include "app/Tutorial.h"
#include "ui/Theme.h"
#include "ui/CableEdit.h"
#include "LMWVersion.h"
#include "NinePService.h"
#include "EditorShared.h"
#include "dsp/PortUse.h"  // Spec S7.18
#include <functional>
#include <map>
#include <set>

// Spec S6.38: Synth 2 / Matrix 2 / Schematic 2 show the LAYER sound in the normal pages (the processor swaps the data,
// what you hear stays); every other page shows the true main sound, so choosing one swaps back first.
void LMWSynthEditor::showTab(int tab)
{
    // S6.39: 10 (Sound routing) shows the true order; S6.51: Additive / FM 6 the sound edited
    const bool two = (tab >= 7 && tab <= 9) || (followsSound(tab) && processor.editingLayer());
    if (followsSound(tab) && !followsSound(shownTab))
    {  // S6.51: Back goes to the page Edit… was pressed on (Synth, Matrix, Schematic or their 2)
        editBack = (shownTab == 0 || shownTab == 2 || shownTab == 4 || (shownTab >= 7 && shownTab <= 9)) ? shownTab
                   : two                                                                                 ? 7
                                                                                                         : 0;
    }
    if (two != processor.editingLayer())
    {
        juce::String error;
        const LMWSynthProcessor::ScopedStep step(processor, two ? "Edit Synth 2" : "Back to Synth 1");
        if (!processor.setEditingLayer(two, error))
        {
            tabBox.setSelectedId(shownTab + 1, juce::dontSendNotification);
            return;  // no LAYER sound (the items are greyed then)
        }
        refreshPatchInfo();
    }
    shownTab = tab;
    showPage(pageOf(tab));
}

// Spec S6.46: the Effects / Sound routing buttons — show that tab, or (already shown) go back to the one before.
void LMWSynthEditor::quickTab(int tab)
{
    int& before = tab == 1 ? effectsBefore : routingBefore;
    if (shownTab == tab)
    {
        showTab(before == tab ? 0 : before);
        return;
    }
    before = shownTab;
    showTab(tab);
}

void LMWSynthEditor::backFromEdit()
{
    const bool two = editBack >= 7 && editBack <= 9;
    showTab(two && !processor.editingLayer() && !processor.layerSound() ? pageOf(editBack) : editBack);
}

void LMWSynthEditor::syncSynth2()
{
    const bool editing = processor.editingLayer();
    const bool two = (shownTab >= 7 && shownTab <= 9) || (followsSound(shownTab) && editing);
    const bool layer = processor.layerSound().has_value() || editing;
    for (int id = 8; id <= 10; ++id)
    {
        tabBox.setItemEnabled(id, layer);
    }
    if (two == editing)
    {
        return;
    }
    if (editing)
    {
        showTab(currentTab == 2 ? 8 : currentTab == 4 ? 9 : 7);  // undo / 9P entered: show Synth 2
    }
    else
    {
        showTab(currentTab);  // left: the same page of the main sound
    }
}

// Spec S6.50: tab buttons at the right end of the strip.
LMWSynthEditor::EditStrip::EditStrip(LMWSynthEditor& e) : editor(e)
{
    for (std::size_t i = 0; i < buttons.size(); ++i)
    {
        buttons[i].setClickingTogglesState(false);
        buttons[i].onClick = [this, i]
        {
            editor.showTab(tabOf[i]);
        };
        addChildComponent(buttons[i]);
    }
    backButton.onClick = [this]
    {
        editor.backFromEdit();
    };
    addChildComponent(backButton);  // S6.51
}

void LMWSynthEditor::EditStrip::setTabs(bool two, bool layer, int shown, int back)
{
    const int key = (back + 1) * 10000 + (two ? 1000 : 0) + (layer ? 100 : 0) + shown;
    if (key == shownKey)
    {
        return;
    }
    shownKey = key;
    const std::vector<int> tabs = two     ? std::vector<int>{0, 7, 9, 8, 3}
                                  : layer ? std::vector<int>{0, 7, 4, 2, 3}
                                          : std::vector<int>{0, 4, 2, 3};
    const auto order = editor.tabsHere();
    int n = 0;
    const auto add = [&](int tab, const char* name)
    {
        auto& b = buttons[static_cast<std::size_t>(n)];
        tabOf[static_cast<std::size_t>(n)] = tab;
        b.setButtonText(name);
        b.setToggleState(tab == shown, juce::dontSendNotification);
        const auto at = std::find(order.begin(), order.end(), tab);
        const int k = static_cast<int>(at - order.begin());
        juce::String tip = "Show the " + juce::String(tabNames[static_cast<std::size_t>(tab)]) + " tab";
        if (tab == 0 && two)
        {
            tip = "Back to Synth 1: the main sound";
        }
        if (at != order.end() && k < 10)
        {
            tip << " (Ctrl+" << (k == 9 ? 0 : k + 1) << ")";
        }
        b.setTooltip(tip + "; Ctrl+PgUp / PgDn: the next or previous tab");
        b.setVisible(true);
        ++n;
    };
    for (const int t : tabs)
    {
        add(t, t == 0 && two ? "Synth 1" : tabNames[static_cast<std::size_t>(t)]);
    }
    for (int i = n; i < static_cast<int>(buttons.size()); ++i)
    {
        buttons[static_cast<std::size_t>(i)].setVisible(false);
    }
    backTab = back;
    if (back >= 0)
    {
        backButton.setButtonText(juce::String::fromUTF8("\xe2\x97\x80 ") +
                                 (back == 0 && two ? "Synth 1" : tabNames[static_cast<std::size_t>(back)]));
        backButton.setTooltip("Back to the page you came from (Esc)");
    }
    backButton.setVisible(back >= 0);
    count = n;
    resized();
    repaint();
}

void LMWSynthEditor::EditStrip::resized()
{
    auto r = getLocalBounds().reduced(3, 2);
    const int h = r.getHeight();
    for (int i = count - 1; i >= 0; --i)
    {
        auto& b = buttons[static_cast<std::size_t>(i)];
        const int w = std::max(
            h * 2,
            juce::roundToInt(static_cast<float>(h) * 0.5f * static_cast<float>(b.getButtonText().length())) + 12);
        b.setBounds(r.removeFromRight(w));
        r.removeFromRight(3);
    }
    if (backTab >= 0)
    {
        const int w = std::max(h * 3, juce::roundToInt(static_cast<float>(h) * 0.5f *
                                                       static_cast<float>(backButton.getButtonText().length())) +
                                          14);
        backButton.setBounds(r.removeFromLeft(w));
    }
}

void LMWSynthEditor::EditStrip::paint(juce::Graphics& g)
{
    // S6.41: Synth 2 in the theme's highlight (gold), Synth 1 in its Sound routing colour (the VCO tint).
    const auto h = synth2 ? editor.palette.highlight : editor.palette.unitColour(lmw::ui::theme::Unit::Vco);
    const bool edgeOnly = h == editor.palette.background;  // Max contrast: no fill to see
    g.fillAll(toJuce(h));                                  // as the socket highlight (S6.15): the theme's pair
    g.setColour(kFg);
    g.drawRect(getLocalBounds(), edgeOnly ? 3 : 2);
    g.setColour(toJuce(editor.palette.textOn(h)));
    g.setFont(juce::FontOptions(static_cast<float>(getHeight()) * 0.62f, juce::Font::bold));
    g.drawText(text, getLocalBounds().withRight(textRight()).withTrimmedLeft(textLeft()).reduced(10, 0),
               juce::Justification::centredLeft,
               true);  // S6.50: cut shorter (…) left of the buttons
}

void LMWSynthEditor::updateStripText()
{
    const bool two = processor.editingLayer();
    const juce::String dash = juce::String::fromUTF8(" \xe2\x80\x94 ");
    const auto name = processor.patchName().isNotEmpty() ? processor.patchName() : juce::String("(no name)");
    const auto t =
        two ? "Editing Synth 2" + dash + "the LAYER sound: " + name  // S6.50: the Synth 1 button, no hint
            : "Editing Synth 1" + dash + "the main sound: " + name;  // S6.50: a Synth 2 button instead of a hint
    editStrip.setTabs(two, processor.layerSound().has_value(), shownTab, followsSound(shownTab) ? editBack : -1);
    if (t == editStrip.text && two == editStrip.synth2)
    {
        return;
    }
    editStrip.text = t;
    editStrip.synth2 = two;
    editStrip.setTitle(two ? "Editing Synth 2" : "Editing Synth 1");
    editStrip.repaint();
}

void LMWSynthEditor::showPage(int tab)
{
    closePanelPopup();  // Spec S6.35: it belongs to the Schematic tab
    if (currentTab == 0 || currentTab == 1)
    {
        tabScroll[static_cast<std::size_t>(currentTab)] = rackView.getViewPosition();  // S6.21
    }
    currentTab = tab;
    tabBox.setSelectedId(shownTab + 1,
                         juce::dontSendNotification);  // Spec S6.37: the box shows the tab, however chosen
    // S6.38; S6.41: also on Synth / Matrix / Schematic (Synth 1); S6.50: on every tab (its tab buttons).
    const bool strip = true;
    updateStripText();
    if (strip != editStrip.isVisible())
    {
        editStrip.setVisible(strip);
        resized();
    }
    const juce::Component* alwaysShown[] = {
        &effectsTabButton, &routingTabButton, &instrumentButton, &tabBox, &editStrip, &patchLabel, &loadLabel,
        &loadButton, &saveButton, &menuButton, &undoButton, &redoButton, &viewBox, &keyboard, &keyboardButton,
        &sessionButton,  // S7.19 AI: hidden only without a recorder
        // Spec S6.24 (found 2026-11-26: they vanished on the other tabs): the playing controls follow
        // the keyboard (shown / hidden in resized()), not the tab
        &bendWheel, &modWheelCtl, &glideSlider, &glideModeBox, &bendRangeBox, &bendLabel, &modLabel, &glideLabel,
        &bendRangeLabel};
    for (auto* child : getChildren())
    {
        if (child == &notesEditor || child == matrix.get() || child == schematic.get() || child == assistant.get() ||
            child == drumsView.get() || child == additiveView.get() || child == stepsView.get() ||
            child == fm6View.get() || child == routingView.get() || child == &rackView || child == &schematicView ||
            std::find(std::begin(alwaysShown), std::end(alwaysShown), child) != std::end(alwaysShown))
        {
            continue;
        }
        child->setVisible(false);
    }
    rackView.setVisible(tab == 0 || tab == 1);  // Spec S6.21: the rack scrolls in its view
    for (auto* child : rackArea->getChildren())
    {
        if (child == cables.get())
        {
            continue;
        }
        const bool effect =
            std::find(effectComponents.begin(), effectComponents.end(), child) != effectComponents.end();
        child->setVisible(effect ? tab == 1 : tab == 0);  // hidden controls take no Tab focus either
    }
    showGroups();  // Spec S6.33: hidden panels stay hidden
    if (cables)
    {
        cables->setVisible(tab == 0 || tab == 1);  // Spec S7.6: cables on the Effects tab too
    }
    matrix->setVisible(tab == 2);
    schematicView.setVisible(tab == 4);
    notesEditor.setVisible(tab == 3);
    showRangeLine();
    if (drumsView)
    {
        drumsView->setVisible(tab == 6);  // Spec S5.39
    }
    if (additiveView)
    {
        additiveView->setVisible(tab == additiveTab);  // Spec S5.44
    }
    if (fm6View)
    {
        fm6View->setVisible(tab == fm6Tab);  // Spec S5.50 (Phase 110)
    }
    if (stepsView)
    {
        stepsView->setVisible(tab == stepsTab);  // Spec S5.49 (Phase 102)
    }
    if (routingView)
    {
        routingView->setVisible(tab == 10);
        if (tab == 10)
        {
            routingView->refresh();
        }
    }  // Spec S6.39
    if (assistant)
    {
        assistant->setVisible(tab == 5);
    }
    effectsTabButton.setToggleState(shownTab == 1, juce::dontSendNotification);  // Spec S6.46: pressed while shown
    routingTabButton.setToggleState(shownTab == 10, juce::dontSendNotification);
    if (tab == 2)
    {
        matrix->grabKeyboardFocus();
    }
    if (tab == 3)
    {
        notesEditor.grabKeyboardFocus();
    }
    if (tab == 4)
    {
        schematic->grabKeyboardFocus();
    }
    if (tab == 5 && assistant)
    {
        assistant->focusInput();
    }
    if (tab == 0 || tab == 1)
    {
        rackView.setViewPosition(tabScroll[static_cast<std::size_t>(tab)]);  // S6.21
    }
    rackArea->repaint();
    repaint();
}

// Spec S6.22: the Schematic surface is its drawing (with a margin) or the view, whichever is larger: centred
// when it fits, scroll bars when it does not.
void LMWSynthEditor::layoutSchematic()
{
    for (auto [view, port] : {std::pair{schematic.get(), &schematicView}})
    {
        if (!view)
        {
            continue;
        }
        const auto need = view->drawingSize();
        const auto area = port->getBounds();
        const int bar = port->getScrollBarThickness();
        const bool horz = need.x > area.getWidth();
        const bool vert = need.y > area.getHeight() - (horz ? bar : 0);
        const bool horz2 = need.x > area.getWidth() - (vert ? bar : 0);
        view->setSize(std::max(need.x, area.getWidth() - (vert ? bar : 0)),
                      std::max(need.y, area.getHeight() - (horz2 ? bar : 0)));
    }
}

// Spec S6.31: one stored layout for both pages; a change on one page keeps the other page's places.
void LMWSynthEditor::schematicLayoutChanged(const juce::String& text, lmw::ui::schematic::Page page)
{
    namespace sc = lmw::ui::schematic;
    const auto stored = processor.schematicLayout().toStdString();
    auto merged = sc::Layout::parse(stored).value_or(sc::Layout());
    merged.takePage(sc::Layout::parse(text.toStdString()).value_or(sc::Layout()), page);
    const LMWSynthProcessor::ScopedStep step(processor, "Schematic layout");  // Spec S6.14
    processor.setSchematicLayout(merged.isDefault() ? juce::String() : juce::String(merged.serialize()));
}

// ---- Spec S6.24 (Phase 41): playing controls left of the keyboard ----

LMWSynthEditor::Wheel::Wheel(bool springsBack)
    : juce::Slider(juce::Slider::LinearVertical, juce::Slider::NoTextBox), springBack(springsBack)
{
    setTitle(springsBack ? "Pitch bend wheel" : "Mod wheel");
    setVelocityBasedMode(false);
}

void LMWSynthEditor::Wheel::paint(juce::Graphics& g)
{
    // A wheel seen from the front: a rounded black frame, grey ridges, the position as a thick black bar (S6.2).
    const auto r = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(kBg);
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(lmw::app::kQuiet);  // ridges (decoration only; S6.29: either theme)
    for (float y = r.getY() + 6.0f; y < r.getBottom() - 4.0f; y += 6.0f)
    {
        g.drawHorizontalLine(juce::roundToInt(y), r.getX() + 6.0f, r.getRight() - 6.0f);
    }
    const double p = (getValue() - getMinimum()) / (getMaximum() - getMinimum());
    const float y = r.getBottom() - 6.0f - static_cast<float>(p) * (r.getHeight() - 12.0f);
    g.setColour(kFg);
    if (springBack)
    {
        g.fillRect(r.getX() + 2.0f, r.getCentreY() - 0.5f, r.getWidth() - 4.0f, 1.0f);  // the centre
    }
    g.fillRoundedRectangle(r.getX() + 3.0f, y - 3.0f, r.getWidth() - 6.0f, 6.0f, 2.0f);
    g.drawRoundedRectangle(r, 6.0f, hasKeyboardFocus(false) ? 3.0f : 1.5f);
}

void LMWSynthEditor::Wheel::mouseUp(const juce::MouseEvent& e)
{
    juce::Slider::mouseUp(e);
    if (springBack)
    {
        setValue(0.0, juce::sendNotificationSync);  // a bend wheel returns to the centre
    }
}

void LMWSynthEditor::layoutPlayStrip(juce::Rectangle<int> a)
{
    const int labelH = byH(16, 13), wheelW = byW(34, 28), gap = m.gap;
    const auto column = [&](int w)
    {
        auto c = a.removeFromLeft(w);
        a.removeFromLeft(gap);
        return c;
    };
    for (auto [wheel, label] :
         {std::pair<juce::Component*, juce::Label*>{&bendWheel, &bendLabel}, {&modWheelCtl, &modLabel}})
    {
        auto c = column(wheelW + 10);
        label->setBounds(c.removeFromTop(labelH));
        wheel->setBounds(c.withSizeKeepingCentre(wheelW, c.getHeight()));
    }
    {  // Glide: a horizontal slider with its time on the right, the mode box below
        auto c = column(byW(170, 140));
        glideLabel.setBounds(c.removeFromTop(labelH));
        glideSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, byW(64, 54), m.boxH - 4);
        glideSlider.setBounds(c.removeFromTop(m.boxH));
        c.removeFromTop(4);
        glideModeBox.setBounds(c.removeFromTop(m.boxH).withWidth(byW(90, 76)));
    }
    {
        auto c = column(byW(72, 60));
        bendRangeLabel.setBounds(c.removeFromTop(labelH));
        bendRangeBox.setBounds(c.removeFromTop(m.boxH));
    }
}

// ---- Spec S6.21 (Phase 38): panning the rack ----

void LMWSynthEditor::RackArea::mouseDown(const juce::MouseEvent& e)
{
    if (e.eventComponent == this && !e.mods.isPopupMenu() &&
        editor.currentTab == 0)  // Spec S5.36: a collapsed sequencer
    {
        for (std::size_t i = 0; i < editor.groups.size(); ++i)
        {
            if (editor.groups[i].collapsed && editor.groups[i].bounds.contains(e.getPosition()))
            {
                editor.openSeqPanel(static_cast<int>(i));
                return;
            }
        }
    }
    // Spec S6.47: a click on the Effects tab's SYNTH panel opens the Synth tab (its socket is a component of its own).
    if (e.eventComponent == this && !e.mods.isPopupMenu() && onSynthPanel(e.getPosition()))
    {
        editor.showTab(0);
        return;
    }
    // Only on the empty surface (the grey between and beside the panels): a hand that moves the view.
    panning = e.eventComponent == this && !e.mods.isPopupMenu();
    viewAtStart = editor.rackView.getViewPosition();
    if (panning)
    {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }
}

void LMWSynthEditor::RackArea::mouseDrag(const juce::MouseEvent& e)
{
    if (!panning)
    {
        return;
    }
    // The view moves the other way than the hand; offsets on screen, as the surface itself moves under the mouse.
    const auto moved = e.getScreenPosition() - e.getMouseDownScreenPosition();
    editor.rackView.setViewPosition(viewAtStart - moved);
}

void LMWSynthEditor::RackArea::mouseUp(const juce::MouseEvent&)
{
    panning = false;
    setMouseCursor(juce::MouseCursor::NormalCursor);
}

bool LMWSynthEditor::RackArea::onSynthPanel(juce::Point<int> p) const
{
    return editor.currentTab == 1 && !editor.effectGroups.empty() && editor.effectGroups.front().title == "SYNTH" &&
           editor.effectGroups.front().bounds.contains(p);
}

void LMWSynthEditor::RackArea::mouseMove(const juce::MouseEvent& e)
{  // S6.47: a hand over SYNTH
    if (!panning)
    {
        setMouseCursor(onSynthPanel(e.getPosition()) ? juce::MouseCursor::PointingHandCursor
                                                     : juce::MouseCursor::NormalCursor);
    }
}

juce::String LMWSynthEditor::RackArea::getTooltip()
{
    return onSynthPanel(getMouseXYRelative())
               ? juce::String("SYNTH: the synth's sound before the effects. Click: the Synth tab")
               : juce::String();
}

void LMWSynthEditor::scrollIntoView(const juce::Component& c)
{
    if (!rackView.isVisible() || !rackArea->isParentOf(&c))
    {
        return;
    }
    const auto r = rackArea->getLocalArea(&c, c.getLocalBounds());
    const auto view = rackView.getViewArea();
    if (view.contains(r))
    {
        return;
    }
    auto pos = view.getPosition();
    if (r.getX() < view.getX())
    {
        pos.x = r.getX() - m.gap;
    }
    else if (r.getRight() > view.getRight())
    {
        pos.x = r.getRight() - view.getWidth() + m.gap;
    }
    if (r.getY() < view.getY())
    {
        pos.y = r.getY() - m.gap;
    }
    else if (r.getBottom() > view.getBottom())
    {
        pos.y = r.getBottom() - view.getHeight() + m.gap;
    }
    rackView.setViewPosition(pos);
}

void LMWSynthEditor::globalFocusChanged(juce::Component* focused)
{
    if (focused != nullptr && rackArea != nullptr && rackArea->isParentOf(focused))
    {
        scrollIntoView(*focused);
    }
}

void LMWSynthEditor::autoScrollRack(juce::Point<int> inRack)
{
    const auto inView = inRack - rackView.getViewPosition();
    rackView.autoScroll(inView.x, inView.y, 24, 12);
}

void LMWSynthEditor::refreshPatchInfo()
{
    shownPatchFile = processor.patchFileVersion();
    const auto name = processor.patchName();
    juce::ignoreUnused(name);
    updatePatchLabel();
    if (notesEditor.getText() != processor.notes())
    {
        notesEditor.setText(processor.notes(), false);
    }
    showRangeLine();
}

// Spec S7.21: one line above the notes while a built-in instrument is loaded; the notes themselves are the user's.
void LMWSynthEditor::showRangeLine()
{
    const auto name = processor.patchName().toStdString();
    auto text = lmw::instruments::rangeText(name);
    if (!text.empty())
    {  // S7.21 B: origin, history, how played
        if (const auto info = lmw::instruments::infoText(name); !info.empty())
        {
            text += "\n" + info;
        }
    }
    rangeLine.setFont(juce::FontOptions(m.labelFont + 1.0f));
    rangeLine.applyFontToAllText(juce::FontOptions(m.labelFont + 1.0f));
    for (const auto id : {juce::TextEditor::textColourId, juce::TextEditor::backgroundColourId,
                          juce::TextEditor::outlineColourId, juce::TextEditor::focusedOutlineColourId})
    {
        rangeLine.setColour(id, notesEditor.findColour(id));
    }
    if (rangeLine.getText().toStdString() != text)
    {
        rangeLine.setText(juce::String::fromUTF8(text.c_str()), false);
    }
    rangeLine.setVisible(currentTab == 3 && !text.empty());
    auto area = notesArea;
    if (!text.empty())
    {  // as high as its text, at most half the notes area (then it scrolls)
        juce::AttributedString as;
        as.append(juce::String::fromUTF8(text.c_str()), juce::FontOptions(m.labelFont + 1.0f));
        juce::TextLayout layout;
        layout.createLayout(as, static_cast<float>(area.getWidth() - 24));  // less the margins and a scroll bar
        const int h = juce::jmin(area.getHeight() / 2, juce::roundToInt(layout.getHeight()) + 14);
        rangeLine.setBounds(area.removeFromTop(h));
        area.removeFromTop(4);
    }
    notesEditor.setBounds(area);
}

// ---- Spec S7.5: module presets ----

LMWSynthEditor::PresetButton::PresetButton(LMWSynthEditor& e, juce::String m, juce::String t)
    : juce::Button(t + " presets"), module(std::move(m)), panelTitle(std::move(t)), editor(e)
{
    setTitle(panelTitle + " presets");
    setDescription("Opens the preset menu of this panel.");
    setTooltip("Presets for " + panelTitle + ": instrument starting points, Default, your own; Save as preset...");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus(true);
}

int LMWSynthEditor::PresetButton::preferredWidth() const
{
    return juce::roundToInt(
               juce::GlyphArrangement::getStringWidth(juce::FontOptions(editor.m.titleFont * 0.85f), "Presets") +
               editor.m.titleFont * 1.6f) +
           4;
}

// Black text, a black frame and a black triangle on the title colour (no fill: the bar shows through);
// pressed: white on black. Hover or focus: a thicker frame.
void LMWSynthEditor::PresetButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds();
    if (down)
    {
        g.fillAll(kFg);
    }
    g.setColour(down ? kBg : kFg);
    g.drawRect(b, highlighted || hasKeyboardFocus(false) ? 2 : 1);
    const float h = editor.m.titleFont * 0.85f;
    auto area = b.toFloat().reduced(4.0f, 0.0f);
    const auto arrowArea = area.removeFromRight(h * 0.8f);
    g.setFont(juce::FontOptions(h));
    g.drawText("Presets", area, juce::Justification::centred, false);
    juce::Path triangle;
    const float cx = arrowArea.getCentreX(), cy = arrowArea.getCentreY(), w = h * 0.3f;
    triangle.addTriangle(cx - w, cy - w * 0.5f, cx + w, cy - w * 0.5f, cx, cy + w * 0.6f);
    g.fillPath(triangle);
}

void LMWSynthEditor::PresetButton::clicked()
{
    editor.showPresetMenu(*this);
}

juce::String LMWSynthEditor::PresetButton::getTooltip()
{
    const auto label = editor.presetLabel(module);
    return (label.isEmpty() ? juce::String()
                            : "Preset: " + label + (label.endsWith("*") ? " (changed since)" : "") + "\n") +
           juce::Button::getTooltip();
}

juce::String LMWSynthEditor::presetModuleOf(const juce::String& panelTitle)
{
    const auto words = juce::StringArray::fromTokens(panelTitle, " ", "");
    if (words.isEmpty())
    {
        return {};
    }
    const auto first = words[0].toLowerCase();
    const auto module = first == "resonator" ? juce::String("res")  // S5.38: its parameters are res.*
                        : words.size() > 1 && words[1].containsOnly("0123456789") ? first + words[1]
                                                                                  : first;
    return lmw::presets::kindOf(module.toStdString()) ? module : juce::String();
}

juce::File LMWSynthEditor::presetFolder(lmw::presets::Kind kind)
{
    const auto k = lmw::presets::folderName(kind);
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("LMW-Synth Presets")
        .getChildFile(juce::String(k.data(), k.size()));
}

void LMWSynthEditor::showPresetMenu(PresetButton& button)
{
    const auto kind = lmw::presets::kindOf(button.module.toStdString());
    if (!kind)
    {
        return;
    }
    const auto& builtIn = lmw::presets::builtIn(*kind);
    const auto folder = presetFolder(*kind);
    auto own = folder.findChildFiles(juce::File::findFiles, false, "*.lmwpreset");
    std::sort(own.begin(), own.end(),
              [](const juce::File& a, const juce::File& b)
              {
                  return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension()) < 0;
              });
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);  // black on white (Spec S6.2); no greyed-out items
    menu.addSectionHeader(button.panelTitle + " presets");
    menu.addItem(1, "Default");
    for (const auto i : lmw::presetorder::sorted(builtIn))  // S7.22: A–Z
    {
        menu.addItem(100 + static_cast<int>(i), juce::String::fromUTF8(builtIn[i].name.c_str()));
    }
    if (!own.isEmpty())
    {
        menu.addSectionHeader("Your presets");
        for (int i = 0; i < own.size(); ++i)
        {
            menu.addItem(1000 + i, own[i].getFileNameWithoutExtension());
        }
    }
    menu.addSeparator();
    menu.addItem(2, "Save as preset...");
    if (folder.isDirectory())
    {
        menu.addItem(3, "Show presets folder");
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&button),
                       [safe = juce::Component::SafePointer<LMWSynthEditor>(this), module = button.module,
                        title = button.panelTitle, kind = *kind, own, folder, focus = focusNow()](int result)
                       {
                           if (safe != nullptr)
                           {
                               safe->restoreFocus(focus);
                           }
                           if (safe == nullptr || result == 0)
                           {
                               return;
                           }
                           const auto& list = lmw::presets::builtIn(kind);
                           if (result == 1)
                           {
                               safe->applyDefaults(module);
                           }
                           else if (result == 2)
                           {
                               safe->savePresetAs(module, title);
                           }
                           else if (result == 3)
                           {
                               folder.revealToUser();
                           }
                           else if (result >= 100 && result < 100 + static_cast<int>(list.size()))
                           {
                               safe->applyPreset(module, list[static_cast<std::size_t>(result - 100)]);
                           }
                           else if (result >= 1000 && result < 1000 + own.size())
                           {
                               const auto file = own[result - 1000];
                               safe->processor.renameStep("preset " + file.getFileNameWithoutExtension().toStdString());
                               std::string error;
                               auto preset = lmw::presets::parse(kind, file.loadFileAsString().toStdString(), &error);
                               if (!preset)
                               {
                                   safe->showError("Cannot use this preset",
                                                   file.getFileName() + ": " + juce::String(error));
                                   return;
                               }
                               safe->applyPreset(module, *preset);
                           }
                       });
}

// ---- Spec S7.12 (Phase 31): 9P /preset, /view, /snapshot ----

namespace
{
std::string trimmedText(std::string_view s)
{
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())) != 0)
    {
        s.remove_suffix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())) != 0)
    {
        s.remove_prefix(1);
    }
    return std::string(s);
}

bool sameText(std::string_view a, std::string_view b)
{
    return juce::String::fromUTF8(a.data(), static_cast<int>(a.size()))
        .equalsIgnoreCase(juce::String::fromUTF8(b.data(), static_cast<int>(b.size())));
}
}  // namespace

// Spec S10.15 (Phase 20): /presets lists every name /preset takes, one per line, tab separated:
// "instrument<TAB><family><TAB><name>" (own files: family "Own"), "module<TAB><module><TAB><name>" for each
// parameter prefix with presets (built-in, "Default", own files), "drums<TAB><TAB><name>", "steps<TAB><TAB><name>",
// "fm6<TAB><TAB><name>" (own files: group "Own"). Any thread: no window needed.
std::string LMWSynthEditor::presetsText(const std::vector<std::string>& modules)
{
    std::string s = "instrument\t\tDefault\n";
    for (const auto& ins : lmw::instruments::builtIn())
    {
        s += "instrument\t" + ins.family + "\t" + ins.name + "\n";
    }
    for (const auto& f : instrumentFolder().findChildFiles(juce::File::findFiles, false, "*.lmwpatch"))
    {
        s += "instrument\tOwn\t" + f.getFileNameWithoutExtension().toStdString() + "\n";
    }
    for (const auto& m : modules)
    {
        const auto kind = lmw::presets::kindOf(m);
        if (!kind)
        {
            continue;
        }
        s += "module\t" + m + "\tDefault\n";
        for (const auto& p : lmw::presets::builtIn(*kind))
        {
            s += "module\t" + m + "\t" + p.name + "\n";
        }
        for (const auto& f : presetFolder(*kind).findChildFiles(juce::File::findFiles, false, "*.lmwpreset"))
        {
            s += "module\t" + m + "\t" + f.getFileNameWithoutExtension().toStdString() + "\n";
        }
    }
    for (const auto& r : lmw::drumpresets::rhythms())
    {
        s += "drums\t\t" + r.name + "\n";
    }
    for (const auto& r : lmw::stepspresets::builtIn())
    {
        s += "steps\t\t" + r.name + "\n";  // S5.49 103-G
    }
    for (const auto& f : lmw::tabpresets::ownFiles(lmw::tabpresets::folder("STEPS")))
    {
        s += "steps\tOwn\t" + f.getFileNameWithoutExtension().toStdString() + "\n";
    }
    for (const auto& p : lmw::fm6presets::presets())
    {
        s += "fm6\t\t" + std::string(p.name) + "\n";  // S5.50 (Phase 111)
    }
    for (const auto& f : lmw::tabpresets::ownFiles(lmw::tabpresets::folder("FM 6")))
    {
        s += "fm6\tOwn\t" + f.getFileNameWithoutExtension().toStdString() + "\n";
    }
    for (const auto& b : lmw::dsp::builtInScales())
    {
        s += "scale\t" + std::string(b.group) + "\t" + std::string(b.name) + "\n";  // S5.55
    }
    return s;
}

std::string LMWSynthEditor::runPreset(const std::string& text)
{
    const auto t = trimmedText(text);
    if (t.empty())
    {
        return "no preset name";
    }
    juce::String error;
    bool ok = true;
    const auto space = t.find(' ');
    const auto first = t.substr(0, space),
               rest = space == std::string::npos ? std::string() : trimmedText(t.substr(space + 1));
    if (sameText(first, "drums") && drumsView)
    {  // Spec S5.39: a classic rhythm on the Drums tab
        for (const auto& r : lmw::drumpresets::rhythms())
        {
            if (sameText(r.name, rest))
            {
                drumsView->applyRhythm(r);
                return {};
            }
        }
        return "no drum rhythm named " + rest;
    }
    if (sameText(first, "steps") && stepsView)
    {  // Spec S5.49 (103-G): a STEPS preset (built-in or own)
        for (const auto& pr : lmw::stepspresets::builtIn())
        {
            if (sameText(pr.name, rest))
            {
                stepsView->applyPreset(pr);
                return {};
            }
        }
        for (const auto& f : lmw::tabpresets::ownFiles(lmw::tabpresets::folder("STEPS")))
        {
            if (sameText(f.getFileNameWithoutExtension().toStdString(), rest))
            {
                std::string why;
                auto pr = lmw::tabpresets::parse("steps", f.loadFileAsString().toStdString(), &why);
                if (!pr)
                {
                    return f.getFileName().toStdString() + ": " + why;
                }
                if (pr->name.empty())
                {
                    pr->name = rest;
                }
                stepsView->applyOwn(*pr);
                return {};
            }
        }
        return "no steps preset named " + rest;
    }
    if (sameText(first, "scale"))
    {  // Spec S5.55: a built-in scale with its Root, or off
        if (sameText(rest, "off"))
        {
            const LMWSynthProcessor::ScopedStep step(processor, "scale off");
            processor.setScaleParameter(lmw::param::scaleOn, 0.0f);
            return {};
        }
        const auto* b = LMWSynthProcessor::scaleNamed(rest);
        if (b == nullptr)
        {
            return "no scale named " + rest;
        }
        std::string why;
        return processor.chooseScale(lmw::dsp::makeScale(*b), b->root, &why) ? std::string() : why;
    }
    if (sameText(first, "fm6") && fm6View)
    {  // Spec S5.50 (Phase 111): an FM 6 preset (built-in or own); fm6.on stays
        for (const auto& pr : lmw::fm6presets::presets())
        {
            if (sameText(pr.name, rest))
            {
                fm6View->applyValues(pr.name, pr.values);
                return {};
            }
        }
        for (const auto& f : lmw::tabpresets::ownFiles(lmw::tabpresets::folder("FM 6")))
        {
            if (sameText(f.getFileNameWithoutExtension().toStdString(), rest))
            {
                std::string why;
                const auto pr = lmw::tabpresets::parse("fm6", f.loadFileAsString().toStdString(), &why);
                if (!pr)
                {
                    return f.getFileName().toStdString() + ": " + why;
                }
                fm6View->applyValues(juce::String::fromUTF8(pr->name.empty() ? rest.c_str() : pr->name.c_str()),
                                     pr->values);
                return {};
            }
        }
        return "no fm6 preset named " + rest;
    }
    if ((sameText(first, "tutorial") || sameText(first, "lesson")) && !rest.empty())
    {  // Spec S7.9
        const int n = std::atoi(rest.c_str());
        const LMWSynthProcessor::ScopedStep step(processor, "Lesson " + juce::String(n));
        ok = applyLesson(n, error);
        if (!ok && error.isEmpty())
        {
            error = "no tutorial lesson " + juce::String(rest);
        }
    }
    else if (const auto kind = lmw::presets::kindOf(juce::String(first).toLowerCase().toStdString());
             kind && !rest.empty())
    {
        const auto module = juce::String(first).toLowerCase();  // Spec S7.5
        if (sameText(rest, "Default"))
        {
            applyDefaults(module);
            refreshPatchInfo();
            repaint();
            return {};
        }
        for (const auto& p : lmw::presets::builtIn(*kind))
        {
            if (sameText(p.name, rest))
            {
                applyPreset(module, p);
                refreshPatchInfo();
                repaint();
                return {};
            }
        }
        for (const auto& f : presetFolder(*kind).findChildFiles(juce::File::findFiles, false, "*.lmwpreset"))
        {
            if (sameText(f.getFileNameWithoutExtension().toStdString(), rest))
            {
                std::string why;
                auto preset = lmw::presets::parse(*kind, f.loadFileAsString().toStdString(), &why);
                if (!preset)
                {
                    return f.getFileName().toStdString() + ": " + why;
                }
                applyPreset(module, *preset);
                refreshPatchInfo();
                repaint();
                return {};
            }
        }
        return "no " + module.toStdString() + " preset named " + rest;
    }
    else
    {  // Spec S7.7
        const LMWSynthProcessor::ScopedStep step(processor, "instrument preset");
        bool found = false;
        if (sameText(t, "Default"))
        {
            processor.renameStep("preset Default");
            ok = processor.applyInstrument("Default", {}, {}, {}, error);
            found = true;
        }
        for (const auto& ins : lmw::instruments::builtIn())
        {
            if (!found && sameText(ins.name, t))
            {
                processor.renameStep("preset " + ins.name);
                std::map<std::string, std::string> values;
                for (const auto& [id, value] : ins.values)
                {
                    values[id] = value;
                }
                ok = processor.applyInstrument(juce::String::fromUTF8(ins.name.c_str()), values, ins.cables, ins.scale,
                                               error);
                found = true;
            }
        }
        for (const auto& f : instrumentFolder().findChildFiles(juce::File::findFiles, false, "*.lmwpatch"))
        {
            if (!found && sameText(f.getFileNameWithoutExtension().toStdString(), t))
            {
                ok = processor.loadPatchText(f.loadFileAsString(), error, true);
                found = true;
            }
        }
        if (!found)
        {
            return "no instrument preset named " + t;
        }
    }
    refreshPatchInfo();
    repaint();
    return ok ? std::string() : error.toStdString();
}

std::string LMWSynthEditor::viewText() const
{
    const auto rect = [](juce::Rectangle<int> r)
    {
        return std::to_string(r.getX()) + " " + std::to_string(r.getY()) + " " + std::to_string(r.getWidth()) + " " +
               std::to_string(r.getHeight());
    };
    std::string s =
        "tab " +
        std::string(
            tabNames[static_cast<std::size_t>(std::clamp(shownTab, 0, static_cast<int>(tabNames.size()) - 1))]) +
        "\n";
    s += "size " + std::to_string(getWidth()) + " " + std::to_string(getHeight()) + "\n";
    s += std::string("compact ") + lmw::ui::viewSizeViewName(viewSize) + "\n";  // Spec S6.34: off|h|v|on|large
    s += "gap " + std::to_string(panelGap) + "\n";
    s += std::string("keyboard ") + (keyboardShown ? "on" : "off") + "\n";
    s += std::string("scales ") + (settings.showScales ? "on" : "off") + "\n";  // Spec S6.20
    s += std::string("rings ") + (settings.socketRings ? "on" : "off") + "\n";
    s += std::string("gradient ") + (settings.panelGradient ? "on" : "off") + "\n";  // Spec S6.30
    s += std::string("scope ") + (settings.scope ? "on" : "off") + "\n";             // Spec S6.32
    s += std::string("keep_scale ") + (settings.keepScale ? "on" : "off") + "\n";    // Spec S5.55
    s += std::string("unused ") + (hideUnused ? "hide" : "show") + "\n";             // Spec S6.33
    if (matrix)
    {  // Spec S6.48
        const auto c = lmw::ui::matrix::text(matrix->collapsedGroups());
        s += "matrix collapsed " + (c.empty() ? std::string("none") : c) + "\n";
    }
    s += std::string("layout_default ") + (rack->hasOwnDefault() ? "own" : "factory") + "\n";  // Spec S6.44 (read only)
    s += "edit " +
         (panelPopup ? groups[static_cast<std::size_t>(panelPopup->group)].title.toStdString() : std::string("none")) +
         "\n";                                                    // S6.35
    s += "sines " + std::to_string(sinesShown + 1) + "\n";        // Spec S5.42 / S7.18: the VCO SINES shows
    s += "operator " + std::to_string(operatorShown + 1) + "\n";  // Spec S5.48: the VCO OPERATOR shows
    s += "scroll " + std::to_string(rackView.getViewPositionX()) + " " + std::to_string(rackView.getViewPositionY()) +
         "\n";  // S6.21
    if (currentTab == 3 && rangeLine.isVisible())
    {
        auto lines = juce::StringArray::fromLines(rangeLine.getText());  // Spec S7.21 (read only); B: origin ...
        s += "instrument " + lines[0].toStdString() + "\n";
        for (int i = 1; i < lines.size(); ++i)
        {  // "Origin: x" -> "instrument_origin x"
            s += "instrument_" + lines[i].upToFirstOccurrenceOf(":", false, false).toLowerCase().toStdString() + " " +
                 lines[i].fromFirstOccurrenceOf(": ", false, false).toStdString() + "\n";
        }
    }
    if (currentTab == 0 || currentTab == 1)
    {
        for (const auto& g : currentTab == 0 ? groups : effectGroups)
        {
            if (!g.bounds.isEmpty())  // S6.33: hidden panels are not listed
            {
                s += "panel " + rect(getLocalArea(rackArea.get(), g.bounds)) + " " + g.title.toStdString() +
                     "\n";  // editor pixels (S6.21)
            }
        }
    }
    if (currentTab == 4 && schematic != nullptr)
    {
        s += "area " + rect(schematicView.getBounds()) + " schematic\n";
        for (const auto& [name, r] : schematic->blockAreas())
        {
            s += "panel " + rect(getLocalArea(schematic.get(), r)) + " " + name + "\n";
        }
        if (panelPopup)  // Spec S6.35
        {
            s += "area " + rect(panelPopup->getBounds()) + " edit " +
                 groups[static_cast<std::size_t>(panelPopup->group)].title.toStdString() + "\n";
            s += "edit_buttons " + panelPopup->buttonsText() + "\n";  // Spec S6.45 (read only)
        }
    }
    if (currentTab == 2 && matrix != nullptr)
    {
        s += "area " + rect(matrix->getBounds()) + " matrix\n";
    }
    if (currentTab == 6 && drumsView != nullptr)
    {
        s += "area " + rect(drumsView->getBounds()) + " drums\n";  // S5.39
    }
    if (currentTab == 10 && routingView != nullptr)
    {
        s += "area " + rect(routingView->getBounds()) + " routing\n";  // S6.39
    }
    if (currentTab == fm6Tab && fm6View != nullptr)  // S5.50: the tab and the selected operator
    {
        s += "area " + rect(fm6View->getBounds()) + " fm6\nfm6_operator " +
             std::to_string(fm6View->selectedOperator() + 1) + "\nfm6 route " +
             lmw::ui::fm6::routeText(fm6View->plan()) + "\n";  // S5.52: the algorithm as connections
        s += "fm6_page " + std::to_string(fm6View->pageMinimum().x) + " " + std::to_string(fm6View->pageMinimum().y) +
             "\n";  // S5.50 Phase 121: below it the tab scrolls
        s += "fm6_feedback " + std::to_string(fm6View->feedbackPath().x) + " " +
             std::to_string(fm6View->feedbackPath().y) + "\n";  // S5.50 Phase 124: from -> to, 0 0 none
    }
    if (currentTab == stepsTab && stepsView != nullptr)  // S5.49 102-G: the tab and the selected step
    {
        s += "area " + rect(stepsView->getBounds()) + " steps\n" + stepsView->viewText() + "\n";
    }
    if (currentTab == additiveTab && additiveView != nullptr)
    {
        s += "area " + rect(additiveView->getBounds()) + " additive row " + std::to_string(additiveView->shownRow()) +
             "\n";  // S5.44
    }
    if (currentTab == 1 && fxSchematic != nullptr)  // Spec S6.31: the effects Schematic, editor pixels
    {
        s += "area " + rect(getLocalArea(rackArea.get(), fxSchematic->getBounds())) + " fxschematic\n";
    }
    if (currentTab == 1 && fxMatrix != nullptr)  // Spec S6.25: the effects matrix, editor pixels
    {
        s += "area " + rect(getLocalArea(rackArea.get(), fxMatrix->getBounds())) + " fxmatrix\n";
    }
    if (keyboardShown)
    {
        s += "area " + rect(keyboard.getBounds()) + " keyboard\n";
    }
    {  // Spec S6.46 (read only): the header's items, left to right
        std::vector<std::pair<int, std::string>> items;
        const std::pair<const juce::Component*, const char*> header[] = {{&menuButton, "Menu"},
                                                                         {&tabBox, "Tab"},
                                                                         {&effectsTabButton, "Effects"},
                                                                         {&routingTabButton, "Routing"},
                                                                         {&patchLabel, "Patch"},
                                                                         {&sessionButton, "Session"},
                                                                         {&loadLabel, "CPU"},
                                                                         {&undoButton, "Undo"},
                                                                         {&redoButton, "Redo"},
                                                                         {&instrumentButton, "Presets"},
                                                                         {&loadButton, "Load"},
                                                                         {&saveButton, "Save"},
                                                                         {&viewBox, "View"}};
        for (const auto& [c, name] : header)
        {
            if (c->isVisible() && !c->getBounds().isEmpty())
            {
                items.emplace_back(c->getX(), name);
            }
        }
        std::stable_sort(items.begin(), items.end());
        s += "header";
        for (const auto& [x, name] : items)
        {
            s += " " + name +
                 (name == std::string("Effects") && effectsTabButton.getToggleState()   ? "*"
                  : name == std::string("Routing") && routingTabButton.getToggleState() ? "*"
                                                                                        : "");
        }
        s += "\n";
    }
    if (editStrip.isVisible())
    {  // Spec S6.50 (read only): the strip's tab buttons, the pressed one with *
        s += "area " + rect(editStrip.getBounds()) + " strip\nstrip_tabs";
        for (int i = 0; i < editStrip.count; ++i)
        {
            const auto& b = editStrip.buttons[static_cast<std::size_t>(i)];
            s += " " + b.getButtonText().replace(" ", "_").toStdString() + (b.getToggleState() ? "*" : "");
        }
        s += "\n";
        if (editStrip.backButton.isVisible())
        {  // S6.51
            s += "strip_back " +
                 editStrip.backButton.getButtonText()
                     .fromFirstOccurrenceOf(" ", false, false)
                     .replace(" ", "_")
                     .toStdString() +
                 "\n";
        }
    }
    if (replayBar.isVisible())
    {
        s += "area " + rect(replayBar.getBounds()) + " replay\n";  // S7.19 AE (pictures)
    }
    if (sessionButton.isVisible())
    {  // S7.19 AO: for the pictures and the host test (read only)
        s += "area " + rect(sessionButton.getBounds()) + " session\n";
        s += "session_button " + sessionButton.getButtonText().toStdString() + "\n";
    }
    return s;
}

// Spec S7.18 (Phase 88): what docs/Modules.md is generated from — each panel of the Synth and Effects tabs (title,
// tab, default row) with its settings (parameter ids in column order, the label, the tooltip) and its sockets (port
// name, in / out, tooltip); then the views (DRUMS, Additive tab, Sound routing, the keyboard bar, the effect order)
// with the settings found in them. A setting is any control tagged with its parameter(s) (ParamTag.h); "#" in a tag
// stands for 1, 2, ... Tooltips are read now, so with the Default sound the text is the same on every run.
std::string LMWSynthEditor::modulesJson()
{
    docTips = true;

    const struct Reset
    {
        bool& b;

        ~Reset()
        {
            b = false;
        }
    } reset{docTips};

    const auto esc = [](const juce::String& t)
    {
        std::string o = "\"";
        for (const char c : t.toStdString())
        {
            switch (c)
            {
                case '"': o += "\\\""; break;
                case '\\': o += "\\\\"; break;
                case '\n': o += "\\n"; break;
                case '\t': o += "\\t"; break;
                default:
                    if (static_cast<unsigned char>(c) < 0x20)
                    {
                        char b[8];
                        std::snprintf(b, sizeof b, "\\u%04x", c);
                        o += b;
                    }
                    else
                    {
                        o += c;
                    }
            }
        }
        return o + "\"";
    };
    const auto tipOf = [](juce::Component* c)
    {
        auto* t = dynamic_cast<juce::TooltipClient*>(c);
        return t != nullptr ? t->getTooltip() : juce::String();
    };
    std::set<juce::String> seen;
    // The ids a control's tag names, "#" expanded while such a parameter exists.
    const auto idsOf = [this](juce::Component* c)
    {
        std::vector<juce::String> out;
        if (c == nullptr)
        {
            return out;
        }
        for (const auto& t : juce::StringArray::fromTokens(c->getProperties()[lmw::app::kParamTag].toString(), ",", ""))
        {
            if (!t.contains("#"))
            {
                out.push_back(t);
                continue;
            }
            for (int n = 1; n <= 64; ++n)
            {
                const auto id = t.replace("#", juce::String(n));
                if (processor.state().getParameter(id) == nullptr)
                {
                    break;
                }
                out.push_back(id);
            }
        }
        return out;
    };
    const auto setting = [&](juce::Component* c, const juce::String& label, std::string& list)
    {
        for (const auto& id : idsOf(c))
        {
            if (!seen.insert(id).second)
            {
                continue;
            }
            // A control of several settings may describe each: property "doc:<id without its number>" = "label|text".
            const auto own = c->getProperties()["doc:" + id.trimCharactersAtEnd("0123456789")].toString();
            const bool described = own.isNotEmpty();
            list += std::string(list.empty() ? "" : ",") + "\n    {\"id\": " + esc(id) +
                    ", \"label\": " + esc(described ? own.upToFirstOccurrenceOf("|", false, false) : label) +
                    ", \"tip\": " + esc(described ? own.fromFirstOccurrenceOf("|", false, false) : tipOf(c)) + "}";
        }
    };
    const auto itemSettings = [&](const Item& it, std::string& list)
    {
        if (it.fader != nullptr)
        {
            setting(&it.fader->slider, it.fader->label.getText(), list);
        }
        for (auto* ch : {it.choice, it.choice2, it.choice3})
        {
            if (ch != nullptr)
            {
                setting(&ch->box, ch->label.getText(), list);
            }
        }
        if (it.custom != nullptr)
        {
            setting(it.custom, {}, list);
        }
    };
    std::string out = "{\"panels\": [";
    bool firstPanel = true;
    const auto panels = [&](std::vector<Group>& gs, const std::vector<std::vector<Jack*>>& jacks, const char* tab)
    {
        for (std::size_t g = 0; g < gs.size(); ++g)
        {
            auto& grp = gs[g];
            std::string list;
            for (const auto& it : grp.items)
            {
                itemSettings(it, list);
            }
            for (const auto& page : grp.morePages)
            {
                for (const auto& it : page)
                {
                    itemSettings(it, list);
                }
            }
            if (&gs == &groups && g < headers.size())  // S5.47: Modular in the OUT title bar
            {
                if (auto* mc = headers[g]->modularControl())
                {
                    setting(mc, "Modular", list);
                }
            }
            if (grp.title == "SEQ" || grp.title == "SEQ 2")
            {  // the step buttons under the note faders
                const auto q = static_cast<std::size_t>(grp.title == "SEQ" ? 0 : 1);
                for (std::size_t k = 0; k < seqGateButtons[q].size(); ++k)
                {
                    if (seqNoteFaders[q][k] != nullptr)
                    {
                        setting(&seqNoteFaders[q][k]->slider, "Note " + juce::String(static_cast<int>(k) + 1), list);
                    }
                    setting(seqGateButtons[q][k].get(), "Gate " + juce::String(static_cast<int>(k) + 1), list);
                    setting(seqAccentButtons[q][k].get(), "Accent " + juce::String(static_cast<int>(k) + 1), list);
                }
            }
            std::string sockets;
            if (g < jacks.size())
            {
                for (auto* j : jacks[g])
                {
                    const std::string_view name = j->output ? lmw::dsp::outputNames[static_cast<std::size_t>(j->port)]
                                                            : lmw::dsp::inputNames[static_cast<std::size_t>(j->port)];
                    sockets += std::string(sockets.empty() ? "" : ",") +
                               "\n    {\"name\": " + esc(juce::String(std::string(name))) +
                               ", \"dir\": " + (j->output ? "\"out\"" : "\"in\"") + ", \"use\": " +
                               esc(juce::String(
                                   std::string(j->output ? lmw::dsp::useOf(static_cast<lmw::dsp::Out>(j->port))
                                                         : lmw::dsp::useOf(static_cast<lmw::dsp::In>(j->port))))) +
                               ", \"tip\": " + esc(j->getTooltip()) + "}";
                }
            }
            out += std::string(firstPanel ? "" : ",") + "\n {\"title\": " + esc(grp.title) + ", \"tab\": " + esc(tab) +
                   ", \"row\": " + std::to_string(grp.row) + ", \"settings\": [" + list + "], \"sockets\": [" +
                   sockets + "]}";
            firstPanel = false;
        }
    };
    panels(groups, groupJacks, "Synth");
    panels(effectGroups, effectGroupJacks, "Effects");
    out += "],\n\"views\": [";
    // The views: every tagged control not in a panel, by the nearest parent that names its module.
    std::map<juce::String, std::string> views;
    std::vector<juce::String> order;
    std::function<void(juce::Component*, const juce::String&)> walk =
        [&](juce::Component* c, const juce::String& module)
    {
        const auto mod = c->getProperties().contains(lmw::app::kModuleTag)
                             ? c->getProperties()[lmw::app::kModuleTag].toString()
                             : module;
        if (c->getProperties().contains(lmw::app::kParamTag))
        {
            if (views.find(mod) == views.end())
            {
                order.push_back(mod);
            }
            setting(c, c->getTitle(), views[mod]);
        }
        for (auto* child : c->getChildren())
        {
            walk(child, mod);
        }
    };
    walk(this, "Keyboard bar");
    if (views.find("Effect order") == views.end())
    {
        order.push_back("Effect order");
    }
    if (seen.insert(lmw::param::effectsOrder).second)
    {
        views["Effect order"] +=
            "\n    {\"id\": " + esc(lmw::param::effectsOrder) + ", \"label\": \"Order\", \"tip\": " +
            esc("The order of COMB, ENSEMBLE, DELAY and REVERB in the effects chain: drag an effect's "
                "panel left or right on the Effects tab (or arrow keys, or right-click its title: move menu)") +
            "}";
    }
    bool firstView = true;
    for (const auto& v : order)
    {
        if (views[v].empty())
        {
            continue;
        }
        out += std::string(firstView ? "" : ",") + "\n {\"title\": " + esc(v) + ", \"settings\": [" + views[v] + "]}";
        firstView = false;
    }
    return out + "]}\n";
}

std::string LMWSynthEditor::applyView(const std::string& text)
{
    std::string_view rest(text);
    while (!rest.empty())
    {
        const auto nl = rest.find('\n');
        const auto line = trimmedText(rest.substr(0, nl));
        rest = nl == std::string_view::npos ? std::string_view{} : rest.substr(nl + 1);
        if (line.empty())
        {
            continue;
        }
        const auto space = line.find(' ');
        const auto key = line.substr(0, space),
                   value = space == std::string::npos ? std::string() : trimmedText(line.substr(space + 1));
        if (key == "tab")
        {
            const auto it = std::find_if(tabNames.begin(), tabNames.end(),
                                         [&](const char* n)
                                         {
                                             return sameText(n, value);
                                         });
            if (it == tabNames.end())
            {
                return "unknown tab: " + value +
                       " (Synth, Effects, Matrix, Notes, Schematic, Assistant, Drums, Synth 2, Matrix 2, Schematic 2, Sound routing, Additive, Steps, FM 6)";
            }
            if (it - tabNames.begin() >= 7 && it - tabNames.begin() <= 9 && !processor.layerSound() &&
                !processor.editingLayer())
            {
                return "choose a Synth 2 sound first (Sound routing > Synth 2 > Sound)";  // S6.38, S6.39
            }
            if (it - tabNames.begin() == 5 && assistant == nullptr)
            {
                return "no Assistant tab here";
            }
            const int tab = static_cast<int>(it - tabNames.begin());
            showTab(tab);
        }
        else if (key == "fm6_operator")
        {  // Spec S5.50: the operator selected on the FM 6 tab
            const int n = std::atoi(value.c_str());
            if (n < 1 || n > lmw::dsp::fm6Ops || fm6View == nullptr)
            {
                return "bad fm6_operator: " + value + " (1 to 6)";
            }
            fm6View->select(n - 1);
        }
        else if (key == "fm6_env")
        {  // Spec S5.50 (Phase 120): "fm6_env 2 Piano": an ENV preset onto operator 2's Delay … Release
            const int n = std::atoi(value.c_str());
            const auto space = value.find(' ');
            const auto name = space == std::string::npos ? std::string() : value.substr(space + 1);
            if (n < 1 || n > lmw::dsp::fm6Ops || fm6View == nullptr || name.empty())
            {
                return "bad fm6_env: " + value + " (operator 1 to 6, then an ENV preset name)";
            }
            if (!fm6View->applyEnvPresetNamed(n - 1, juce::String::fromUTF8(name.c_str())))
            {
                return "no ENV preset " + name;
            }
        }
        else if (key == "fm6")
        {  // Spec S5.52: "fm6 route 6>5 5>3 3>out fb 6>6": the algorithm Custom, wired so
            const auto p = value.rfind("route ", 0) == 0 ? lmw::ui::fm6::parseRoute(value.substr(6)) : std::nullopt;
            if (!p || fm6View == nullptr)
            {
                return "bad fm6: " + value +
                       " (route 6>5 5>3 3>out fb 6>6: a higher operator to a lower one or out; fb: one to itself or a "
                       "higher one; route none)";
            }
            fm6View->setPlan(*p, "FM 6 algorithm");
        }
        else if (key == "size")
        {
            int w = 0, h = 0;
            if (std::sscanf(value.c_str(), "%d %d", &w, &h) != 2 || w < 100 || h < 100)
            {
                return "bad size: " + value + " (width height)";
            }
            setSize(w, h);
        }
        else if (key == "compact")
        {  // Spec S6.34 (also saved to config.ini)
            const auto v = lmw::ui::parseViewSize(value);
            if (!v)
            {
                return "bad compact: " + value + " (off, h, v, on or large)";
            }
            viewBox.setSelectedId(static_cast<int>(*v) + 1, juce::sendNotificationSync);
        }
        else if (key == "gap")
        {  // Spec S6.34 (also saved to config.ini)
            int px = 0;
            if (std::sscanf(value.c_str(), "%d", &px) != 1 || !lmw::ui::validPanelGap(px))
            {
                return "bad gap: " + value + " (0, 2, 5 or 10)";
            }
            setPanelGap(px);
        }
        else if (key == "keyboard")
        {
            if (value != "on" && value != "off")
            {
                return "bad " + key + ": " + value + " (on or off)";
            }
            setKeyboardShown(value == "on");
        }
        else if (key == "scales" || key == "rings")
        {  // Spec S6.20 (also saved to config.ini)
            if (value != "on" && value != "off")
            {
                return "bad " + key + ": " + value + " (on or off)";
            }
            (key == "scales" ? settings.showScales : settings.socketRings) = value == "on";
            saveConfig();
            applyAids();
        }
        else if (key == "keep_scale")
        {  // Spec S5.55 J (also saved to config.ini)
            if (value != "on" && value != "off")
            {
                return "bad keep_scale: " + value + " (on or off)";
            }
            settings.keepScale = value == "on";
            saveConfig();
            processor.setKeepScale(settings.keepScale);
        }
        else if (key == "gradient")
        {  // Spec S6.30 (also saved to config.ini)
            if (value != "on" && value != "off")
            {
                return "bad gradient: " + value + " (on or off)";
            }
            settings.panelGradient = value == "on";
            saveConfig();
            repaint();
            if (rackArea)
            {
                rackArea->repaint();
            }
        }
        else if (key == "edit")
        {  // Spec S6.35: the Schematic tab's panel pop-up
            if (sameText("none", value))
            {
                closePanelPopup();
            }
            else
            {
                const auto title = juce::String::fromUTF8(value.c_str());
                const auto it = std::find_if(groups.begin(), groups.end(),
                                             [&](const Group& g)
                                             {
                                                 return g.title.equalsIgnoreCase(title);
                                             });
                if (it == groups.end())
                {
                    return "unknown panel: " + value;
                }
                if (it->title == "STEPS")
                {
                    return "edit: STEPS has its own tab (tab Steps)";  // S5.49 (108)
                }
                if (currentTab != 4)
                {
                    return "edit: the Schematic tab only (tab schematic first)";
                }
                openPanelPopup(it->title);
            }
        }
        else if (key == "matrix")
        {  // Spec S6.48: expand <group> | all, collapse <group> | unused
            const auto sp = value.find(' ');
            const auto verb = value.substr(0, sp),
                       what = sp == std::string::npos ? std::string() : value.substr(sp + 1);
            if (verb == "expand" && what == "all")
            {
                matrix->expandAll();
            }
            else if (verb == "collapse" && what == "unused")
            {
                matrix->collapseUnused();
            }
            else if (verb == "expand" && !what.empty())
            {
                if (!matrix->expand(what))
                {
                    return "matrix: " + what + " is not collapsed";
                }
            }
            else if (verb == "collapse" && !what.empty())
            {
                if (!matrix->collapse(what))
                {
                    return "matrix: cannot collapse " + what + " (a cable, or not a group)";
                }
            }
            else
            {
                return "bad matrix: " + value + " (expand <group> | all, collapse <group> | unused)";
            }
        }
        else if (key == "unused")
        {  // Spec S6.33 (not saved)
            if (value != "hide" && value != "show")
            {
                return "bad unused: " + value + " (hide or show)";
            }
            setHideUnused(value == "hide");
        }
        else if (key == "scope")
        {  // Spec S6.32 (also saved to config.ini)
            if (value != "on" && value != "off")
            {
                return "bad scope: " + value + " (on or off)";
            }
            setScope(value == "on");
        }
        else if (key == "scroll")
        {  // Spec S6.21: the rack view position
            int x = 0, y = 0;
            if (std::sscanf(value.c_str(), "%d %d", &x, &y) != 2)
            {
                return "bad scroll: " + value + " (x y)";
            }
            rackView.setViewPosition(x, y);
        }
        else if (key == "move")
        {  // Spec S7.19 V: a rack panel, as its title bar's arrow keys
            const auto sp = value.rfind(' ');
            const auto name = sp == std::string::npos ? std::string() : trimmedText(value.substr(0, sp));
            const auto dir = sp == std::string::npos ? std::string() : value.substr(sp + 1);
            static constexpr std::array<const char*, 4> dirs{"left", "right", "up", "down"};
            const auto d = std::find_if(dirs.begin(), dirs.end(),
                                        [&](const char* n)
                                        {
                                            return sameText(n, dir);
                                        });
            if (d == dirs.end())
            {
                return "bad move: " + value + " (<panel> left|right|up|down)";
            }
            const auto title = juce::String::fromUTF8(name.c_str());
            const auto it = std::find_if(groups.begin(), groups.end(),
                                         [&](const Group& g)
                                         {
                                             return g.title.equalsIgnoreCase(title);
                                         });
            if (it == groups.end())
            {
                return "unknown panel: " + name;
            }
            if (!movePanel(static_cast<int>(it - groups.begin()), static_cast<int>(d - dirs.begin())))
            {
                return "cannot move " + name + " " + dir;
            }
        }
        else if (key == "env")
        {  // Spec S7.18: an ENV panel's page (pictures)
            int n = 0;
            char page[16] = {};
            if (std::sscanf(value.c_str(), "%d %15s", &n, page) != 2 || n < 1 || n > 4)
            {
                return "bad env: " + value + " (1|2|3|4 basic|shape|time)";
            }
            const auto it = std::find_if(envPageTitles.begin(), envPageTitles.end(),
                                         [&](const char* t)
                                         {
                                             return sameText(t, page);
                                         });
            if (it == envPageTitles.end())
            {
                return "bad env: " + value + " (1|2|3|4 basic|shape|time)";
            }
            setEnvPage(n - 1, static_cast<int>(it - envPageTitles.begin()));
        }
        else if (key == "operator")
        {  // Spec S5.48: the VCO whose operator OPERATOR shows
            int n = 0;
            if (std::sscanf(value.c_str(), "%d", &n) != 1 || n < 1 || n > 3)
            {
                return "bad operator: " + value + " (1, 2 or 3)";
            }
            showOperator(n - 1);
        }
        else if (key == "sines")
        {  // Spec S7.18: the VCO whose sines SINES shows
            int n = 0;
            if (std::sscanf(value.c_str(), "%d", &n) != 1 || n < 1 || n > 3)
            {
                return "bad sines: " + value + " (1, 2 or 3)";
            }
            showSinesBank(n - 1);
        }
        else if (key == "pointer" && value == "away")
        {
            // Pictures: no hover band, hover box or tooltip — the pointer just above the editor (a title bar).
            juce::Desktop::getInstance().setMousePosition(getScreenPosition() - juce::Point<int>(0, 8));
        }
        else if (key == "focus" && value == "none")
        {
            unfocusAllComponents();  // no keyboard cursor (Matrix, Schematic) in a picture
        }
        else if (key == "press")
        {  // Spec S6.46: the header's Effects / Sound routing
            if (value == "effects")
            {
                effectsTabButton.triggerClick();
            }
            else if (value == "routing")
            {
                routingTabButton.triggerClick();
            }
            else if (value == "strip back" && editStrip.backButton.isVisible())
            {
                editStrip.backButton.triggerClick();  // S6.51
            }
            else if (value.rfind("strip ", 0) == 0)
            {  // Spec S6.50: "press strip Schematic_2"
                const auto name = juce::String(value.substr(6)).replace("_", " ");
                int i = 0;
                while (i < editStrip.count && editStrip.buttons[static_cast<std::size_t>(i)].getButtonText() != name)
                {
                    ++i;
                }
                if (i == editStrip.count)
                {
                    return "bad press: " + value + " (not in the strip)";
                }
                editStrip.buttons[static_cast<std::size_t>(i)].triggerClick();
            }
            else
            {
                return "bad press: " + value + " (effects, routing, strip <button>)";
            }
        }
        else
        {
            return "bad view line: " + line +
                   " (tab, size, compact, gap, keyboard, scales, rings, gradient, scope, unused, matrix, edit, move, env, sines, operator, scroll, press, pointer away, focus none)";
        }
    }
    return {};
}

std::string LMWSynthEditor::snapshotPng()
{
    const auto image = createComponentSnapshot(getLocalBounds(), true, 1.0f);
    juce::MemoryOutputStream out;
    juce::PNGImageFormat png;
    if (!png.writeImageToStream(image, out))
    {
        return {};
    }
    return std::string(static_cast<const char*>(out.getData()), out.getDataSize());
}

// ---- Spec S6.26: units without effect ----

namespace
{
std::string gainName(lmw::dsp::In i)
{  // the fader that scales an input (PluginProcessor::useParams)
    using lmw::dsp::In;
    switch (i)
    {
        case In::MixIn1:
        case In::MixIn2:
        case In::MixIn3:
        case In::MixIn4: return "MIXER level";
        case In::Mix2In1:
        case In::Mix2In2:
        case In::Mix2In3:
        case In::Mix2In4: return "MIX 2 level";
        case In::Vco1Fm:
        case In::Vco2Fm:
        case In::Vco3Fm: return "FM";
        case In::Vco1Pm:
        case In::Vco2Pm:
        case In::Vco3Pm: return "PM";
        case In::Vcf1Cutoff:
        case In::Vcf2Cutoff: return "Env";
        case In::FormantVowel:
        case In::FormantRes: return "FORMANT Mix";
        case In::Mvca1In:
        case In::Mvca2In:
        case In::Mvca3In: return "MVCA Level";  // S5.32: and nothing at CV
        case In::Mvca1Cv:
        case In::Mvca2Cv:
        case In::Mvca3Cv: return "MVCA In cables or Level";  // S5.32: nothing to scale
        case In::VcaMod: return "Tremolo";
        case In::VcaVel: return "Velocity";
        case In::Vca2Cv: return "VCA 2 In cable";  // S5.54: nothing to scale
        case In::Vca2Mod: return "VCA 2 In cable or Tremolo";
        case In::Vca2Vel: return "VCA 2 In cable or Velocity";
        default: return "level";
    }
}
}

std::string LMWSynthEditor::panelUnit(const std::vector<Jack*>& jacks)
{
    for (const auto* j : jacks)
    {
        if (j->output)
        {
            return std::string(lmw::dsp::moduleUnit(static_cast<lmw::dsp::Out>(j->port)));
        }
    }
    for (const auto* j : jacks)
    {
        return std::string(lmw::dsp::portUnit(static_cast<lmw::dsp::In>(j->port)));
    }
    return {};
}

juce::String LMWSynthEditor::useNote(std::string_view unit) const
{
    if (unit == "seq" || unit == "seq2")
    {
        return {};  // Spec S5.35: it plays notes without cables
    }
    if (unit == "steps")  // S5.49 (108): it plays notes too, without cables
    {
        return shownUse.unit(unit) == lmw::dsp::Use::Unused
                   ? juce::String("No effect on the sound: it does not run and no cable from it reaches MAIN.")
                   : juce::String();
    }
    switch (shownUse.unit(unit))
    {
        case lmw::dsp::Use::Unused:
        {
            const auto why = lmw::dsp::unusedReason(processor.currentPatch(), shownUseParams, shownUse, unit, gainName);
            if (why.starts_with("silent: "))  // S6.27: "Silent: no sound reaches it (...)."
            {
                return juce::String::fromUTF8(("Silent: " + why.substr(8) + ".").c_str());
            }
            return juce::String::fromUTF8(("No effect on the sound: " + why + ".").c_str());
        }
        case lmw::dsp::Use::Passing: return "Passes the sound unchanged: Mix 0.";
        case lmw::dsp::Use::Used: break;
    }
    return {};
}

void LMWSynthEditor::updateUse(bool force)
{
    auto up = processor.useParams();
    auto r = lmw::dsp::unitUse(processor.currentPatch(), up);
    r.seqPlays = processor.seqRunning();  // S5.35, S5.36: playing notes is an effect
    r.seq2Plays = r.seqPlays && processor.state().getRawParameterValue(lmw::param::seq2On)->load() >= 0.5f;
    r.stepsPlays = processor.stepsRunning() || processor.stepsPlaying();  // S5.49 (108)
    bool same = r == shownUse && processor.patchVersion() == shownPatchVersion;
    for (std::size_t i = 0; same && i < up.gain.size(); ++i)
    {
        same = (up.gain[i] == 0.0f) == (shownUseParams.gain[i] == 0.0f);
    }
    if (same && !force)
    {
        return;
    }
    const bool repaintNeeded = force || !(r == shownUse);
    shownUse = r;
    shownUseParams = up;
    for (std::size_t i = 0; i < headers.size(); ++i)
    {
        headers[i]->setNote(static_cast<int>(i) != operatorGroup ? useNote(panelUnit(groupJacks[i]))  // Spec S5.48
                            : operatorInUse()                    ? juce::String()
                                              : juce::String("No effect on the sound: no VCO in use plays Op FM."));
    }
    for (std::size_t e = 0; e < effectHeaders.size(); ++e)
    {
        effectHeaders[e]->setNote(useNote(panelUnit(effectGroupJacks[e + 1])));
    }
    if (schematic)
    {
        schematic->setUse(shownUse,
                          [this](std::string_view u)
                          {
                              return useNote(u);
                          });
    }
    if (fxSchematic)
    {
        fxSchematic->setUse(shownUse,
                            [this](std::string_view u)
                            {
                                return useNote(u);
                            });
    }
    if (repaintNeeded)
    {
        rackArea->repaint();
    }
}

// A panel's frame: solid when its unit has an effect, short dashes without effect, long dashes while it passes its
// input unchanged (S6.26). 2 px when dashed, so the gaps show.
void LMWSynthEditor::drawPanelFrame(juce::Graphics& g, juce::Rectangle<int> b, const std::vector<Jack*>& jacks,
                                    int thickness) const
{
    const auto unit = panelUnit(jacks);
    auto use = unit == "seq" || unit == "seq2" ? lmw::dsp::Use::Used
                                               : shownUse.unit(unit);  // S5.35: it plays notes without cables
    if (operatorGroup >= 0 &&
        &jacks == &groupJacks[static_cast<std::size_t>(operatorGroup)])  // Spec S5.48: Op FM in use
    {
        use = operatorInUse() ? lmw::dsp::Use::Used : lmw::dsp::Use::Unused;
    }
    g.setColour(kFg);
    if (use == lmw::dsp::Use::Used)
    {
        g.drawRect(b, thickness);
        return;
    }
    const float shortDash[] = {6.0f, 5.0f}, longDash[] = {16.0f, 6.0f};
    const float* dash = use == lmw::dsp::Use::Unused ? shortDash : longDash;
    const float t = static_cast<float>(std::max(2, thickness)), h = t / 2;
    const auto r = b.toFloat();
    g.drawDashedLine({r.getX(), r.getY() + h, r.getRight(), r.getY() + h}, dash, 2, t);
    g.drawDashedLine({r.getRight() - h, r.getY(), r.getRight() - h, r.getBottom()}, dash, 2, t);
    g.drawDashedLine({r.getRight(), r.getBottom() - h, r.getX(), r.getBottom() - h}, dash, 2, t);
    g.drawDashedLine({r.getX() + h, r.getBottom(), r.getX() + h, r.getY()}, dash, 2, t);
}

// ---- Spec S6.28: the load meter in the header ----

void LMWSynthEditor::updateLoadLabel()
{
    auto l = processor.loadInfo();
    l.memoryMB = lmw::app::residentMemoryMB();
    const bool warn = processor.loadWarning();
    loadLabel.setText("CPU " + juce::String(juce::roundToInt(l.cpu * 100.0)) + " %", juce::dontSendNotification);
    // The theme's text on its page; a warning white on dark red (#B00020, 7.4:1 with white, either theme); at the Max
    // preset the page on the text (21:1).
    const bool maxContrast = palette.minRatio >= 21.0;
    const juce::Colour red = maxContrast ? juce::Colour(kFg) : juce::Colour(0xffb00020);
    const juce::Colour onRed =
        maxContrast ? juce::Colour(kBg) : juce::Colour(0xffffffff);  // fixed on purpose (scan: allowed)
    loadLabel.setColour(juce::Label::backgroundColourId, warn ? red : juce::Colour(kBg));
    loadLabel.setColour(juce::Label::textColourId, warn ? onRed : juce::Colour(kFg));
    loadLabel.setColour(juce::Label::outlineColourId, warn ? red : juce::Colour(kFg));
    juce::String tip =
        "Audio load: " + juce::String(l.cpu * 100.0, 1) + " % of the time each audio block may take " + "(peak " +
        juce::String(l.peak * 100.0, 1) + " % in the last 5 s).\n" + "Voices playing: " + juce::String(l.voices) +
        ".\n" +
        juce::String::fromUTF8("Overruns (a block took longer than it may \xe2\x80\x94 a dropout is likely): ") +
        juce::String(static_cast<int>(l.overruns));
    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        tip += "; audio device dropouts: " + juce::String(static_cast<int>(l.xruns));
    }
    tip += ".\n";
    if (l.memoryMB > 0.0)
    {
        tip += "Memory: " + juce::String(l.memoryMB, 1) + " MB.\n";
    }
    tip +=
        warn
            ? juce::String::fromUTF8(
                  "Too heavy? Lower KEYS \xe2\x80\xba Voices or switch off effects (red: above 70 % or a dropout in the last 5 s).")
            : juce::String("Red above 70 % or after a dropout.");
    if (!loadLabel.isMouseOver())
    {
        loadLabel.setTooltip(tip);  // frozen while hovered: a changing text restarts the tooltip
    }
}

// Spec S6.37: the tabs in the box's order; the Assistant only where there is one (standalone).
std::vector<int> LMWSynthEditor::tabsHere() const
{
    std::vector<int> t;
    for (const int k : tabOrder)
    {
        if (k != 5 || assistant != nullptr)
        {
            t.push_back(k);
        }
    }
    return t;
}
