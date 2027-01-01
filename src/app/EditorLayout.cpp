// SPDX-License-Identifier: AGPL-3.0-or-later
// LMWSynthEditor: faders, view size, panel pop-up, effect and panel moves, paint, layout (Spec S2.5: split from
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
#include "app/InstrumentPresets.h"
#include "app/Tutorial.h"
#include "ui/Theme.h"
#include "ui/CableEdit.h"
#include "LMWVersion.h"
#include "NinePService.h"
#include "EditorShared.h"
#include "dsp/Adsr.h"

LMWSynthEditor::Item LMWSynthEditor::addFader(const char* paramId, const juce::String& text,
                                              std::function<juce::String()> tip)
{
    if (usedFaders >= faders.size())
    {
        std::fprintf(stderr, "LMW-Synth: faders[] too small\n");
        std::abort();
    }  // found 2026-11-27
    Fader& k = faders[usedFaders++];
    k.slider.setSliderSnapsToMousePosition(false);  // drag moves relative; a click does not jump the value
    // Spec S6.1, S6.17: every fader's hover text ends with its scale (linear, linear around 0, logarithmic or
    // curved, with the value at half way); ticks beside the track and a tag under the name show it too.
    juce::String scale;
    if (const auto s = processor.scaleOf(paramId))
    {
        namespace fs = lmw::ui::scale;
        std::optional<double> centre;
        if (s->centre)
        {
            centre = *s->centre;
        }
        const auto* p = processor.state().getParameter(paramId);
        scale = juce::String(fs::describe(s->kind, p->getText(0.5f, 32).toStdString()));
        k.slider.ticks = fs::ticks(s->kind, s->unit, s->lo, s->hi, centre);
        k.tagText = juce::String::fromUTF8(fs::tag(s->kind).data(), static_cast<int>(fs::tag(s->kind).size()));
        k.tag.setText(settings.showScales ? k.tagText : juce::String(), juce::dontSendNotification);  // S6.20
        k.slider.showTicks = settings.showScales;
    }
    k.slider.tip = [inner = std::move(tip), scale]
    {
        const auto t = inner ? inner() : juce::String();
        return t.isEmpty() ? scale : scale.isEmpty() ? t : t + "\n" + scale;
    };
    k.attachment = std::make_unique<SliderAttachment>(processor.state(), paramId, k.slider);
    k.paramId = paramId;
    lmw::app::tagParam(k.slider, paramId);  // Spec S7.18
    k.label.setText(text, juce::dontSendNotification);
    k.label.setJustificationType(juce::Justification::centred);
    k.tag.setJustificationType(juce::Justification::centred);
    k.tag.setInterceptsMouseClicks(false, false);
    rackArea->addAndMakeVisible(k.slider);
    rackArea->addAndMakeVisible(k.label);
    rackArea->addAndMakeVisible(k.tag);
    return {&k, nullptr};
}

// Spec S5.42: a choice box that is a view setting, not a parameter (no attachment, empty paramId).
LMWSynthEditor::Item LMWSynthEditor::addViewChoice(const juce::String& text, const juce::StringArray& options,
                                                   const juce::String& tip)
{
    if (usedChoices >= choices.size())
    {
        std::fprintf(stderr, "LMW-Synth: choices[] too small\n");
        std::abort();
    }
    Choice& c = choices[usedChoices++];
    c.box.addItemList(options, 1);
    c.box.setTooltip(tip);
    c.label.setText(text, juce::dontSendNotification);
    c.label.setJustificationType(juce::Justification::centred);
    rackArea->addAndMakeVisible(c.box);
    rackArea->addAndMakeVisible(c.label);
    return {nullptr, &c, nullptr};
}

LMWSynthEditor::Item LMWSynthEditor::addChoice(const char* paramId, const juce::String& text,
                                               const juce::StringArray& options, const juce::String& tip)
{
    if (usedChoices >= choices.size())
    {
        std::fprintf(stderr, "LMW-Synth: choices[] too small\n");
        std::abort();
    }
    Choice& c = choices[usedChoices++];
    c.box.addItemList(options, 1);
    c.box.setTooltip(tip);
    c.attachment = std::make_unique<ComboAttachment>(processor.state(), paramId, c.box);
    c.paramId = paramId;
    lmw::app::tagParam(c.box, paramId);  // Spec S7.18
    c.label.setText(text, juce::dontSendNotification);
    c.label.setJustificationType(juce::Justification::centred);
    rackArea->addAndMakeVisible(c.box);
    rackArea->addAndMakeVisible(c.label);
    return {nullptr, &c, nullptr};
}

void LMWSynthEditor::setViewSize(lmw::ui::ViewSize v)
{
    viewSize = v;
    m = lmw::ui::viewMetrics(v);
    const bool compact = !wideCols();  // narrow columns: the short texts
    if (routingChoice != nullptr)
    {  // Spec S5.17: short texts where the box is narrow
        routingChoice->box.changeItemText(1, compact ? "Ser" : "Serial");
        routingChoice->box.changeItemText(2, compact ? "Par" : "Parallel");
        // The box shows the old text until reselected; the selection comes from the parameter.
        const int id = processor.vcfRouting() == lmw::dsp::VcfRouting::Parallel ? 2 : 1;
        routingChoice->box.setSelectedId(0, juce::dontSendNotification);
        routingChoice->box.setSelectedId(id, juce::dontSendNotification);
    }
    for (std::size_t i = 0; i < usedFaders; ++i)
    {
        faders[i].slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, m.boxW, m.boxH);
        faders[i].label.setFont(juce::FontOptions(m.labelFont));
        faders[i].tag.setFont(lmw::app::smallFont(static_cast<float>(tagH()) - 1.0f));  // Spec S6.17, S6.29
        faders[i].tag.setBorderSize({});
        faders[i].slider.tickLabels = wideCols();  // value texts only with wide columns
    }
    for (std::size_t i = 0; i < usedChoices; ++i)
    {
        choices[i].label.setFont(juce::FontOptions(m.labelFont));
    }
    notesEditor.applyFontToAllText(juce::FontOptions(m.labelFont + 3.0f));  // Spec S7: notes, readable size
    notesEditor.setFont(juce::FontOptions(m.labelFont + 3.0f));
    if (rack)
    {
        rack->setMaxColumns(std::max(defaultMaxColumns, screenColumns(m)));
    }
    if (schematic)
    {
        schematic->setTextSize(lmw::ui::schematicTextPx(v));  // Spec S6.7, S6.34: per view size
    }
    reopenPanelPopup();  // Spec S6.35: at the new size
    if (fxSchematic)
    {
        fxSchematic->setTextSize(lmw::ui::schematicTextPx(v));
    }
    updateSize(!standalone());  // S6.16: the standalone keeps its size, a plugin fits the view
}

void LMWSynthEditor::setPanelGap(int px)
{  // Spec S6.34: Menu > Panel gap, config gap
    if (!lmw::ui::validPanelGap(px))
    {
        return;
    }
    settings.gap = px;
    saveConfig();
    if (px == panelGap)
    {
        return;
    }
    panelGap = px;
    updateSize(!standalone());
    resized();
    repaint();
}

bool LMWSynthEditor::standalone() const
{
    return processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
}

int LMWSynthEditor::screenColumns(const Metrics& metrics) const
{
    int widest = 0;
    for (const auto& d : juce::Desktop::getInstance().getDisplays().displays)
    {
        widest = std::max(widest, d.userBounds.toNearestInt().getWidth());
    }
    // Room for the margins and up to six gaps between the panels of a row.
    return widest > 0 ? (widest - 2 * (metrics.gap + 2) - 6 * metrics.gap) / metrics.colW : 0;
}

// Spec S6.49: the work area of the display the window is on, before it is shown the main one; 0 x 0 without a display.
lmw::ui::WindowPx LMWSynthEditor::screenSize() const
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* d = getPeer() != nullptr ? displays.getDisplayForRect(getScreenBounds()) : displays.getPrimaryDisplay();
    if (d == nullptr)
    {
        return {};
    }
    const auto area = d->userBounds.toNearestInt();
    return {area.getWidth(), area.getHeight()};
}

void LMWSynthEditor::updateSize(bool shrink)
{
    // Width of the widest row, at least that of the default layout, so moving panels never makes
    // the window narrower (Spec S6.5).
    int width = 0;
    for (const auto* rows : {&rack->rows(), &rack->defaultRows()})
    {
        for (const auto& row : *rows)
        {
            int w = (static_cast<int>(row.size()) - 1) * panelGap;
            for (const int i : row)
            {
                w += groups[static_cast<std::size_t>(i)].columns() * m.colW;  // S6.49: a folded one as folded
            }
            width = std::max(width, w);
        }
    }
    const int rows = static_cast<int>(rack->rows().size());
    const int pad = m.gap + 2;
    // title, gap, rows with gaps between, gap, keyboard
    // Spec S6.21: the size that shows the whole rack (a first window, "shrink"); the window may be smaller
    // (down to 1280 x 720): the rack then scrolls in its view.
    const int fitW = pad + width + pad;
    const int fitH = pad + m.titleH + m.gap + rows * m.rowH + (rows - 1) * panelGap + m.gap + keyStripH() +
                     (keyboardShown ? m.keysH : 0) + pad;
    const int minW = std::min(fitW, kSmallestW), minH = std::min(fitH, kSmallestH);
    setResizeLimits(minW, minH, 32768, 32768);
#if JUCE_LINUX
    // The standalone window (S6.16) takes its limits from these (JUCE's decorator constrainer), but on Linux the
    // window manager hears of a new minimum only with new bounds (equal bounds are not sent): when the
    // minimum changed, resize by one pixel and back.
    if (auto* top = getTopLevelComponent(); top != nullptr && top != static_cast<juce::Component*>(this) &&
                                            juce::Point<int>(minW, minH) != sentMinimum && top->getPeer() != nullptr)
    {
        sentMinimum = {minW, minH};
        const auto b = top->getBounds();
        top->setBounds(b.withHeight(b.getHeight() + 1));
        top->setBounds(b);
    }
#endif
    const bool first = getWidth() == 0 || getHeight() == 0;
    lmw::ui::WindowPx size{std::max(getWidth(), minW), std::max(getHeight(), minH)};
    if (standalone())
    {
        if (shrink || first)
        {
            size = {fitW, fitH};
        }
    }
    else if (shrink || first)
    {  // Spec S6.49: in a DAW the size the user dragged, else what fits the screen
        const auto screen = screenSize();
        const auto kept =
            lmw::ui::parseWindow(processor.state().state.getProperty(kWindowProp).toString().toStdString());
        size = kept ? lmw::ui::keptWindow(*kept, screen) : lmw::ui::firstWindow({fitW, fitH}, screen);
    }
    {
        const juce::ScopedValueSetter<bool> own(ownSize, true);
        setSize(size.w, size.h);
    }
    resized();
    repaint();
}

// ---- Spec S6.5: rack (movable module panels) ----

LMWSynthEditor::PanelHeader::PanelHeader(LMWSynthEditor& e, int panelIndex) : editor(e), panel(panelIndex)
{
    const auto& title = editor.groups[static_cast<std::size_t>(panel)].title;
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setTitle(title + " panel");
    setDescription("Drag to move. Arrow keys move the panel; Enter opens the move menu.");
    baseTip = "Drag to move this panel.\nArrow keys (when selected) or right-click: move menu.";
    setTooltip(baseTip);
    const auto module = presetModuleOf(title);
    if (module.isNotEmpty())
    {
        presets = std::make_unique<PresetButton>(editor, module, title);
        addAndMakeVisible(*presets);
    }
    if (const int env = editor.envOfGroup(panel); env >= 0)
    {  // Spec S5.43
        pageButton = std::make_unique<PageButton>(editor, env);
        addAndMakeVisible(*pageButton);
    }
    if (title == "OUT")
    {  // Spec S5.47
        modularButton = std::make_unique<ModularButton>(editor);
        addAndMakeVisible(*modularButton);
    }
}

// ---- Spec S5.47: modular mode ----

LMWSynthEditor::ModularButton::ModularButton(LMWSynthEditor& e) : juce::Button("Modular"), editor(e)
{
    setTitle("Modular mode");
    setDescription("Switches modular mode: on, the default paths become cables and nothing else is connected.");
    setTooltip(
        "Modular mode. On: the default paths that carry sound now become real cables (the sound stays the same);\n"
        "after that an input without a cable gets nothing. Off: the cables that are exactly a default path go,\n"
        "the default paths are back. The effect chain keeps its default paths. One undo step.");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus(true);
    lmw::app::tagParam(*this, lmw::param::patchModular);  // Spec S7.18
}

int LMWSynthEditor::ModularButton::preferredWidth() const
{
    const float h = editor.m.titleFont * 0.85f;
    return juce::roundToInt(juce::GlyphArrangement::getStringWidth(juce::FontOptions(h), "Modular") + h * 1.8f) + 4;
}

void LMWSynthEditor::ModularButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{  // like the Presets button
    const auto b = getLocalBounds();
    if (down)
    {
        g.fillAll(kFg);
    }
    g.setColour(down ? kBg : kFg);
    g.drawRect(b, highlighted || hasKeyboardFocus(false) ? 2 : 1);
    const float h = editor.m.titleFont * 0.85f;
    auto area = b.toFloat().reduced(4.0f, 0.0f);
    const auto boxArea = area.removeFromLeft(h * 1.1f);
    const auto box = juce::Rectangle<float>(h * 0.7f, h * 0.7f).withCentre(boxArea.getCentre());
    g.drawRect(box, 1.0f);
    if (editor.processor.modular())
    {  // a check mark
        juce::Path tick;
        tick.startNewSubPath(box.getX() + box.getWidth() * 0.18f, box.getCentreY());
        tick.lineTo(box.getX() + box.getWidth() * 0.42f, box.getBottom() - box.getHeight() * 0.18f);
        tick.lineTo(box.getRight() - box.getWidth() * 0.12f, box.getY() + box.getHeight() * 0.15f);
        g.strokePath(tick, juce::PathStrokeType(std::max(1.5f, h * 0.12f)));
    }
    g.setFont(juce::FontOptions(h));
    g.drawText("Modular", area, juce::Justification::centred, false);
}

void LMWSynthEditor::ModularButton::clicked()
{
    editor.processor.setModular(!editor.processor.modular());
    editor.showModular();
}

void LMWSynthEditor::showModular()
{
    shownModular = processor.modular();
    if (routingChoice != nullptr)
    {
        // Greyed, not disabled: a disabled box draws its text at half strength (below 4.5:1); the quiet ink is >= 7:1.
        routingChoice->box.setInterceptsMouseClicks(!shownModular, !shownModular);
        routingChoice->box.setWantsKeyboardFocus(!shownModular);
        if (shownModular)
        {
            routingChoice->box.setColour(juce::ComboBox::textColourId, lmw::app::kQuiet.colour());
        }
        else
        {
            routingChoice->box.removeColour(juce::ComboBox::textColourId);
        }
        routingChoice->box.setTooltip(
            shownModular ? "Modular mode: cables decide (the VCF routing counts again when it is off)."
                         : "VCF routing. Serial: mixer -> VCF 1 -> VCF 2.\n"
                           "Parallel: the mixer feeds both VCFs; FORMANT gets their average (50 % each).");
    }
    if (schematic)
    {
        schematic->repaint();
    }
    if (fxSchematic)
    {
        fxSchematic->repaint();
    }
    if (matrix)
    {
        matrix->refresh();
    }
    if (panelPopup)
    {
        panelPopup->repaint();  // S6.45 (D a): its Modular box too
    }
    repaint();
}

// ---- Spec S5.43: ENV pages and the drawing ----

LMWSynthEditor::PageButton::PageButton(LMWSynthEditor& e, int envIndex) : juce::Button("Page"), editor(e), env(envIndex)
{
    setTitle("ENV " + juce::String(env + 1) + " page");
    setDescription("Shows the next page of the panel: Basic, Shape, Time.");
    setTooltip(
        "Page: Basic (A D S R), Shape (curves and a drawing), Time (Delay, Vary).\nClick: the next page; right-click the title: Page.");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus(true);
}

int LMWSynthEditor::PageButton::preferredWidth() const
{
    return juce::roundToInt(
               juce::GlyphArrangement::getStringWidth(juce::FontOptions(editor.m.titleFont * 0.85f), "Shape") +
               editor.m.titleFont * 1.6f) +
           4;
}

void LMWSynthEditor::PageButton::paintButton(juce::Graphics& g, bool highlighted, bool down)
{  // like the Presets button
    const auto b = getLocalBounds();
    if (down)
    {
        g.fillAll(kFg);
    }
    g.setColour(down ? kBg : kFg);
    g.drawRect(b, highlighted || hasKeyboardFocus(false) ? 2 : 1);
    const float h = editor.m.titleFont * 0.85f;
    auto area = b.toFloat().reduced(4.0f, 0.0f);
    const auto arrowArea = area.removeFromRight(h * 0.7f);
    g.setFont(juce::FontOptions(h));
    const int page = editor.groups[static_cast<std::size_t>(editor.envGroups[static_cast<std::size_t>(env)])].page;
    g.drawText(envPageTitles[static_cast<std::size_t>(page)], area, juce::Justification::centred, false);
    juce::Path triangle;  // pointing right: the next page
    const float cx = arrowArea.getCentreX(), cy = arrowArea.getCentreY(), w = h * 0.28f;
    triangle.addTriangle(cx - w * 0.5f, cy - w, cx - w * 0.5f, cy + w, cx + w * 0.6f, cy);
    g.fillPath(triangle);
}

void LMWSynthEditor::PageButton::clicked()
{
    const int page = editor.groups[static_cast<std::size_t>(editor.envGroups[static_cast<std::size_t>(env)])].page;
    editor.setEnvPage(env, (page + 1) % 3);
}

void LMWSynthEditor::setEnvPage(int env, int page)
{
    if (env < 0 || env >= static_cast<int>(envGroups.size()))
    {
        return;
    }
    auto& grp = groups[static_cast<std::size_t>(envGroups[static_cast<std::size_t>(env)])];
    grp.page = std::clamp(page, 0, 2);
    settings.envPage[static_cast<std::size_t>(env)] = grp.page;
    saveConfig();
    resized();  // places the page's controls
    showGroups();
    if (envDrawings[static_cast<std::size_t>(env)])
    {
        envDrawings[static_cast<std::size_t>(env)]->update();
    }
    headers[static_cast<std::size_t>(envGroups[static_cast<std::size_t>(env)])]->repaint();
    if (panelPopup && panelPopup->group == envGroups[static_cast<std::size_t>(env)])  // S6.45 (C a): one page setting;
    {
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<LMWSynthEditor>(this)]
                                        {  // after the click
                                            if (safe != nullptr)
                                            {
                                                safe->reopenPanelPopup(true);
                                            }
                                        });
    }
}

LMWSynthEditor::EnvDrawing::EnvDrawing(LMWSynthEditor& e, int envIndex) : editor(e), env(envIndex)
{
    setTitle("ENV " + juce::String(env + 1) + " drawing");
    setTooltip("The envelope as set: Delay, Attack, Decay, Sustain, Release (with their curves).");
    setInterceptsMouseClicks(true, false);
    setOpaque(false);  // only the box is painted
}

void LMWSynthEditor::EnvDrawing::update()
{
    namespace P = lmw::param;
    const auto k = static_cast<std::size_t>(env);
    const std::array<const char*, 8> ids{P::envDelay[k],      P::envAttack[k],      P::envDecay[k],
                                         P::envSustain[k],    P::envRelease[k],     P::envAttackCurve[k],
                                         P::envDecayCurve[k], P::envReleaseCurve[k]};
    std::array<float, 8> now{};
    for (std::size_t i = 0; i < ids.size(); ++i)
    {
        if (auto* v = editor.processor.state().getRawParameterValue(ids[i]))
        {
            now[i] = v->load();
        }
    }
    if (now != values)
    {
        values = now;
        repaint();
    }
}

void LMWSynthEditor::EnvDrawing::paint(juce::Graphics& g)
{
    // Half the column's height, centred (user 2026-12-12: a tall narrow drawing hid the change near the top); only
    // the box is painted, the panel's background shows above and below it.
    const auto box = getLocalBounds().withSizeKeepingCentre(getWidth(), getHeight() / 2);
    g.setColour(kBg);
    g.fillRect(box);
    g.setColour(kFg);
    g.drawRect(box, 1);
    const auto [delay, a, d, sustain, r, ca, cd, cr] = values;
    const float s = 0.75f * sustain;  // user 2026-12-12: 100 % sustain at 3/4, so the decay always shows
    // User 2026-12-12: the peak always at a quarter of the width — Delay and Attack share that quarter by their times;
    // Decay and Release share half the width by their times; the held sustain the last quarter.
    const auto area = box.toFloat().reduced(4.0f, 6.0f);
    const float w = area.getWidth(), x0 = area.getX();
    const float before = delay + a, fall = d + r;
    const float delayEnd = x0 + (before > 0.0f ? 0.25f * w * delay / before : 0.0f);
    const float peak = x0 + 0.25f * w;
    const float decayEnd = peak + (fall > 0.0f ? 0.5f * w * d / fall : 0.0f);
    const float holdEnd = decayEnd + 0.25f * w;
    const float releaseW = fall > 0.0f ? 0.5f * w * r / fall : 0.0f;
    const auto y = [&](float level)
    {
        return area.getBottom() - area.getHeight() * level;
    };
    juce::Path p;
    p.startNewSubPath(x0, y(0.0f));
    p.lineTo(delayEnd, y(0.0f));
    constexpr int n = 32;
    for (int i = 1; i <= n; ++i)
    {  // attack 0 -> 1
        const float q = static_cast<float>(i) / n;
        p.lineTo(delayEnd + (peak - delayEnd) * q, y(ca == 0.0f ? q : lmw::dsp::Adsr::shape(q, ca)));
    }
    for (int i = 1; i <= n; ++i)
    {  // decay 1 -> sustain
        const float q = static_cast<float>(i) / n;
        p.lineTo(peak + (decayEnd - peak) * q, y(1.0f - (1.0f - s) * (cd == 0.0f ? q : lmw::dsp::Adsr::shape(q, cd))));
    }
    p.lineTo(holdEnd, y(s));
    for (int i = 1; i <= n; ++i)
    {  // release sustain -> 0
        const float q = static_cast<float>(i) / n;
        p.lineTo(holdEnd + releaseW * q, y(s * (1.0f - (cr == 0.0f ? q : lmw::dsp::Adsr::shape(q, cr)))));
    }
    g.strokePath(p, juce::PathStrokeType(2.0f));
    if (delay > 0.0f)
    {  // the delay marked by a short tick
        g.drawVerticalLine(juce::roundToInt(delayEnd), y(0.0f) - 4.0f, y(0.0f) + 2.0f);
    }
}

// ---- Spec S6.35 (Phase 59): a module's panel from the Schematic ----

LMWSynthEditor::PanelPopup::PanelPopup(LMWSynthEditor& e, int groupIndex) : group(groupIndex), editor(e)
{
    const auto& grp = editor.groups[static_cast<std::size_t>(group)];
    setTitle(grp.title + " panel");
    setWantsKeyboardFocus(true);
    for (const auto& item : grp.shown())
    {
        copyItem(item);  // S5.43: the page shown
    }
    if (const auto module = editor.panelPresetModule(group); module.isNotEmpty())
    {  // S5.42: SINES per shown VCO
        presets = std::make_unique<PresetButton>(editor, module, grp.title);
        addAndMakeVisible(*presets);
    }
    if (const int env = editor.envOfGroup(group); env >= 0)
    {  // Spec S6.45 (A a): the title-bar buttons too
        pageButton = std::make_unique<PageButton>(editor, env);
        addAndMakeVisible(*pageButton);
    }
    if (grp.title == "OUT")
    {
        modularButton = std::make_unique<ModularButton>(editor);
        addAndMakeVisible(*modularButton);
    }
    if (group == editor.scopeGroup)
    {  // Spec S6.32: its own screen on the same buffer
        auto& p = editor.processor;
        scope = std::make_unique<ScopeView>(
            p.scopeBuffer(),
            [&p]
            {
                const double sr = p.getSampleRate();
                return sr > 0.0 ? sr : 48000.0;
            },
            [&p]
            {
                const auto i = juce::roundToInt(p.state().getRawParameterValue(lmw::param::scopeTime)->load());
                return lmw::dsp::scopeTimes[static_cast<std::size_t>(
                    std::clamp(i, 0, static_cast<int>(lmw::dsp::scopeTimes.size()) - 1))];
            },
            [&p]
            {
                return p.currentPatch().isPatched(lmw::dsp::In::ScopeIn);
            },
            [this]
            {
                return editor.settings.scope;
            });
        addAndMakeVisible(*scope);
        scopeOn.setColour(juce::ToggleButton::textColourId, kFg);
        scopeOn.setColour(juce::ToggleButton::tickColourId, kFg);
        scopeOn.setToggleState(editor.settings.scope, juce::dontSendNotification);
        scopeOn.setTooltip(editor.scopeOnButton.getTooltip());
        scopeOn.onClick = [this]
        {
            editor.setScope(scopeOn.getToggleState());
        };
        addAndMakeVisible(scopeOn);
    }
    synthTab.setTooltip("Show this panel on the Synth tab");
    synthTab.onClick = [this]
    {
        auto& ed = editor;
        const int g = group;
        juce::MessageManager::callAsync(
            [safe = juce::Component::SafePointer<LMWSynthEditor>(&ed), g]
            {
                if (safe == nullptr)
                {
                    return;
                }
                safe->closePanelPopup();
                safe->showTab(safe->processor.editingLayer() ? 7 : 0);  // S6.38: Synth 2's panel
                safe->scrollIntoView(*safe->headers[static_cast<std::size_t>(g)]);
                safe->headers[static_cast<std::size_t>(g)]->grabKeyboardFocus();
                // Spec S6.45 (H): the mouse pointer to the panel's centre (where the system lets a program move it)
                if (const auto b = safe->groups[static_cast<std::size_t>(g)].bounds;
                    !b.isEmpty() && safe->rackArea->isShowing())
                {
                    juce::Desktop::setMousePosition(safe->rackArea->localPointToGlobal(b.getCentre()));
                }
            });
    };
    close.setTooltip("Close (Esc)");
    close.setTitle("Close");
    close.onClick = [this]
    {
        juce::MessageManager::callAsync(
            [safe = juce::Component::SafePointer<LMWSynthEditor>(&editor)]
            {
                if (safe != nullptr)
                {
                    safe->closePanelPopup();
                }
            });
    };
    addAndMakeVisible(synthTab);
    addAndMakeVisible(close);
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setSize(preferredSize().getWidth(), preferredSize().getHeight());
}

void LMWSynthEditor::PanelPopup::copyItem(const Item& src)
{
    const auto& m = editor.m;
    const auto copyFader = [&](const Fader* f) -> Fader*
    {
        if (f == nullptr)
        {
            return nullptr;
        }
        auto& k = *faders.emplace_back(std::make_unique<Fader>());
        k.paramId = f->paramId;
        k.slider.setSliderSnapsToMousePosition(false);
        k.slider.ticks = f->slider.ticks;
        k.slider.showTicks = f->slider.showTicks;
        k.slider.tickLabels = f->slider.tickLabels;
        k.slider.tip = f->slider.tip;
        k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, m.boxW, m.boxH);
        k.attachment = std::make_unique<SliderAttachment>(editor.processor.state(), k.paramId, k.slider);
        k.tagText = f->tagText;
        k.tag.setText(f->tag.getText(), juce::dontSendNotification);
        k.tag.setFont(lmw::app::smallFont(static_cast<float>(editor.tagH()) - 1.0f));
        k.tag.setBorderSize({});
        k.tag.setJustificationType(juce::Justification::centred);
        k.tag.setInterceptsMouseClicks(false, false);
        k.label.setText(f->label.getText(), juce::dontSendNotification);
        k.label.setFont(juce::FontOptions(m.labelFont));
        k.label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(k.slider);
        addAndMakeVisible(k.label);
        addAndMakeVisible(k.tag);
        return &k;
    };
    const auto copyChoice = [&](const Choice* c) -> Choice*
    {
        if (c == nullptr)
        {
            return nullptr;
        }
        auto& k = *choices.emplace_back(std::make_unique<Choice>());
        k.paramId = c->paramId;
        for (int i = 0; i < c->box.getNumItems(); ++i)
        {
            k.box.addItem(c->box.getItemText(i), c->box.getItemId(i));
        }
        k.box.setTooltip(const_cast<juce::ComboBox&>(c->box).getTooltip());
        if (k.paramId.isNotEmpty())
        {
            k.attachment = std::make_unique<ComboAttachment>(editor.processor.state(), k.paramId, k.box);
        }
        else
        {  // S5.42: a view box (SINES VCO): shows the panel's choice
            k.box.setSelectedId(c->box.getSelectedId(), juce::dontSendNotification);
            k.box.setEnabled(false);
        }
        k.label.setText(c->label.getText(), juce::dontSendNotification);
        k.label.setFont(juce::FontOptions(m.labelFont));
        k.label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(k.box);
        addAndMakeVisible(k.label);
        return &k;
    };
    Item i;
    i.fader = copyFader(src.fader);
    i.choice = copyChoice(src.choice);
    i.choice2 = copyChoice(src.choice2);
    i.choice3 = copyChoice(src.choice3);
    i.boxOnTop = src.boxOnTop;
    if (src.custom != nullptr && src.custom == editor.scaleButton.get())
    {  // Spec S5.55
        scale = std::make_unique<ScaleButton>(editor);
        addAndMakeVisible(*scale);
        i.custom = scale.get();
    }
    items.push_back(i);
}

juce::Rectangle<int> LMWSynthEditor::PanelPopup::preferredSize() const
{
    const auto& m = editor.m;
    const auto& grp = editor.groups[static_cast<std::size_t>(group)];
    const int w = std::max(grp.columns() * m.colW, editor.byW(150, 120)) + 4;
    return {0, 0, w, editor.strip() + m.rowH - m.jackH + 4};
}

void LMWSynthEditor::PanelPopup::resized()
{
    const auto& m = editor.m;
    const auto& grp = editor.groups[static_cast<std::size_t>(group)];
    auto r = getLocalBounds().reduced(2);
    auto top = r.removeFromTop(editor.strip());
    close.setBounds(top.removeFromRight(top.getHeight() + 6).reduced(1, 2));
    top.removeFromRight(4);
    synthTab.setBounds(top.removeFromRight(editor.byW(84, 70)).reduced(0, 2));
    panel = r.withSizeKeepingCentre(grp.columns() * m.colW, r.getHeight());
    const auto bar = juce::Rectangle<int>(panel.getX() + 1, panel.getY() + 1, panel.getWidth() - 2, m.header - 5);
    if (presets)
    {
        presets->setBounds(bar.withTrimmedLeft(bar.getWidth() - presets->preferredWidth()).reduced(2));
    }
    if (pageButton)
    {
        pageButton->setBounds(bar.withWidth(pageButton->preferredWidth()).reduced(2));  // S6.45 (B a): as on
    }
    if (modularButton)
    {
        modularButton->setBounds(bar.withWidth(modularButton->preferredWidth()).reduced(2));  // the Synth tab
    }
    auto inner = panel.reduced(0, 3).withTrimmedTop(m.header);
    if (scope)
    {  // as on the Synth tab: the screen, Time and On under it
        auto bottom = inner.removeFromBottom(m.boxH + 6).reduced(editor.byW(4, 2), 2);
        auto* c = items.front().choice;
        c->label.setBounds({});
        c->box.setBounds(bottom.removeFromLeft(bottom.getWidth() / 2).reduced(2, 0));
        scopeOn.setBounds(bottom.reduced(4, 0));
        scope->setBounds(inner.reduced(editor.byW(6, 3), 4));
        return;
    }
    for (const auto& item : items)
    {
        editor.layoutItem(item, inner.removeFromLeft(m.colW));
    }
}

void LMWSynthEditor::PanelPopup::paint(juce::Graphics& g)
{
    const auto& m = editor.m;
    const auto& title = editor.groups[static_cast<std::size_t>(group)].title;
    g.fillAll(kBg);
    g.setColour(toJuce(editor.palette.rack));  // the strip: something to hold while moving it
    g.fillRect(getLocalBounds().reduced(2).removeFromTop(editor.strip()));
    g.setColour(kFg);
    g.setFont(juce::FontOptions(m.labelFont - 2.0f));
    g.drawText(juce::String::fromUTF8("\xe2\x9c\xa5 move"),
               getLocalBounds().reduced(8, 2).removeFromTop(editor.strip()), juce::Justification::centredLeft, true);
    const auto bar = juce::Rectangle<int>(panel.getX(), panel.getY(), panel.getWidth(), m.header - 3);
    g.setColour(toJuce(editor.palette.unitColour(lmw::ui::theme::unitOf(title.toStdString()))));  // S6.9
    g.fillRect(bar);
    g.setColour(kFg);
    const juce::FontOptions titleFont(m.titleFont, juce::Font::bold);
    g.setFont(titleFont);
    g.drawText(title, bar, juce::Justification::centred);
    if (const auto label = editor.presetLabel(editor.panelPresetModule(group)); label.isNotEmpty())
    {                                                                               // S7.5, S5.42
        const int left = pageButton ? pageButton->getRight() + 3 : bar.getX() + 5;  // S6.45: right of the page button
        const int room =
            (bar.getWidth() - juce::roundToInt(juce::GlyphArrangement::getStringWidth(titleFont, title))) / 2 - 5 -
            (left - bar.getX());
        if (room > 16)
        {
            g.setFont(juce::FontOptions(m.titleFont * 0.85f));
            g.drawText(label, bar.withX(left).withWidth(room), juce::Justification::centredLeft, true);
        }
    }
    g.drawHorizontalLine(bar.getBottom(), static_cast<float>(panel.getX()), static_cast<float>(panel.getRight()));
    g.drawRect(panel, 1);
    g.drawRect(getLocalBounds(), 2);  // the pop-up's own frame
}

void LMWSynthEditor::PanelPopup::mouseDown(const juce::MouseEvent& e)
{
    toFront(false);
    dragger.startDraggingComponent(this, e);
}

void LMWSynthEditor::PanelPopup::mouseDrag(const juce::MouseEvent& e)
{
    keepInside.setMinimumOnscreenAmounts(getHeight(), getWidth(), getHeight(), getWidth());  // wholly in the window
    dragger.dragComponent(this, e, &keepInside);
}

bool LMWSynthEditor::PanelPopup::keyPressed(const juce::KeyPress& key)
{
    if (key.isKeyCode(juce::KeyPress::escapeKey))
    {
        juce::MessageManager::callAsync(
            [safe = juce::Component::SafePointer<LMWSynthEditor>(&editor)]
            {
                if (safe != nullptr)
                {
                    safe->closePanelPopup();
                }
            });
        return true;
    }
    return false;  // notes and the rest: the editor
}

void LMWSynthEditor::openPanelPopup(const juce::String& title)
{
    const auto it = std::find_if(groups.begin(), groups.end(),
                                 [&](const Group& g)
                                 {
                                     return g.title == title;
                                 });
    if (it == groups.end())
    {
        return;
    }
    const int index = static_cast<int>(it - groups.begin());
    closePanelPopup();
    panelPopup = std::make_unique<PanelPopup>(*this, index);
    addAndMakeVisible(*panelPopup);
    panelPopup->sendLookAndFeelChange();
    // Next to its block: right of it when there is room, else left; wholly inside the Schematic's area.
    auto area = schematicView.getBounds();
    juce::Rectangle<int> block = area.withSizeKeepingCentre(0, 0);
    if (schematic)
    {
        for (const auto& [name, r] : schematic->blockAreas())
        {
            if (juce::String(lmw::ui::schematic::panelOfBlock(name)) == title)
            {
                block = getLocalArea(schematic.get(), r);
            }
        }
    }
    auto b = panelPopup->getBounds();
    int x = block.getRight() + 8;
    if (x + b.getWidth() > area.getRight())
    {
        x = block.getX() - 8 - b.getWidth();
    }
    x = std::clamp(x, area.getX(), std::max(area.getX(), area.getRight() - b.getWidth()));
    const int y = std::clamp(block.getCentreY() - b.getHeight() / 2, area.getY(),
                             std::max(area.getY(), area.getBottom() - b.getHeight()));
    panelPopup->setTopLeftPosition(x, y);
    panelPopup->grabKeyboardFocus();
}

void LMWSynthEditor::reopenPanelPopup(bool keepPlace)
{
    if (!panelPopup)
    {
        return;
    }
    const auto title = groups[static_cast<std::size_t>(panelPopup->group)].title;
    const auto place = panelPopup->getPosition();
    openPanelPopup(title);
    if (keepPlace && panelPopup)
    {  // S6.45: a new page in the same place, inside the window
        const auto b = panelPopup->getBounds();
        panelPopup->setTopLeftPosition(std::clamp(place.x, 0, std::max(0, getWidth() - b.getWidth())),
                                       std::clamp(place.y, 0, std::max(0, getHeight() - b.getHeight())));
    }
}

std::string LMWSynthEditor::PanelPopup::buttonsText() const
{  // S6.45: "presets page=Basic modular=off"
    std::string s;
    const auto add = [&s](const std::string& w)
    {
        s += (s.empty() ? "" : " ") + w;
    };
    if (presets)
    {
        add("presets");
    }
    if (pageButton)
    {
        add("page=" +
            std::string(envPageTitles[static_cast<std::size_t>(editor.groups[static_cast<std::size_t>(group)].page)]));
    }
    if (modularButton)
    {
        add(std::string("modular=") + (editor.processor.modular() ? "on" : "off"));
    }
    return s.empty() ? "none" : s;
}

void LMWSynthEditor::closePanelPopup()
{
    if (!panelPopup)
    {
        return;
    }
    const bool hadFocus = panelPopup->hasKeyboardFocus(true);
    removeChildComponent(panelPopup.get());
    panelPopup.reset();
    if (hadFocus && schematic && schematic->isShowing())
    {
        schematic->grabKeyboardFocus();
    }
}

void LMWSynthEditor::PanelHeader::resized()
{
    if (presets)
    {
        presets->setBounds(getLocalBounds().withTrimmedBottom(1).removeFromRight(presets->preferredWidth()).reduced(2));
    }
    if (pageButton)
    {
        pageButton->setBounds(
            getLocalBounds().withTrimmedBottom(1).removeFromLeft(pageButton->preferredWidth()).reduced(2));  // S5.43
    }
    if (modularButton)
    {
        modularButton->setBounds(getLocalBounds()
                                     .withTrimmedBottom(1)
                                     .removeFromLeft(modularButton->preferredWidth())
                                     .reduced(2));  // S5.47 (the limiter lamp is at the right)
    }
}

void LMWSynthEditor::PanelHeader::paint(juce::Graphics& g)
{
    // Spec S6.9: the title bar in the unit's colour (raised to the contrast preset; white at Max).
    const auto& title = editor.groups[static_cast<std::size_t>(panel)].title;
    g.fillAll(toJuce(editor.palette.unitColour(lmw::ui::theme::unitOf(title.toStdString()))));
    g.setColour(kFg);
    if (editor.draggedPanel == panel)
    {
        g.drawRect(getLocalBounds(), 2);  // keep the thick drag frame visible
    }
    const juce::FontOptions titleFont(editor.m.titleFont, juce::Font::bold);
    g.setFont(titleFont);
    g.drawText(title, getLocalBounds(), juce::Justification::centred);
    // Spec S7.5: the module's preset ("Flute", "Flute*" when changed since) in the space left of the title.
    if (const auto label = editor.presetLabel(editor.panelPresetModule(panel)); label.isNotEmpty())
    {  // S5.42
        const int titleWidth = juce::roundToInt(juce::GlyphArrangement::getStringWidth(titleFont, title));
        const int left = pageButton ? pageButton->getRight() + 3 : 5;  // S5.43: right of the page button
        const int room = (getWidth() - titleWidth) / 2 - 5 - left;
        if (room > 16)
        {
            g.setFont(juce::FontOptions(editor.m.titleFont * 0.85f));
            g.drawText(label, juce::Rectangle<int>(left, 0, room, getHeight() - 1), juce::Justification::centredLeft,
                       true);
        }
    }
    g.fillRect(0, getHeight() - 1, getWidth(), 1);
    if (hasKeyboardFocus(false))
    {
        g.drawRect(getLocalBounds().withTrimmedBottom(1), 2);  // focus ring
    }
}

void LMWSynthEditor::PanelHeader::mouseDown(const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (collapsed && !e.mods.isPopupMenu())
    {
        editor.openSeqPanel(panel);
        return;
    }  // Spec S5.36, S5.42 (SINES)
    if (e.mods.isPopupMenu())
    {
        editor.showPanelMenu(panel);
    }
}

void LMWSynthEditor::PanelHeader::mouseDoubleClick(const juce::MouseEvent& e)
{  // Spec S5.49 (108)
    if (panel == editor.stepsGroup && !e.mods.isPopupMenu())
    {
        editor.openStepsTab(-1);
    }
}

void LMWSynthEditor::PanelHeader::mouseDrag(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || (!dragging && e.getDistanceFromDragStart() < 4))
    {
        return;
    }
    dragging = true;
    editor.autoScrollRack(e.getEventRelativeTo(editor.rackArea.get()).getPosition());  // S6.21
    editor.dragPanel(panel, e.getEventRelativeTo(editor.rackArea.get()).getPosition());
}

void LMWSynthEditor::PanelHeader::mouseUp(const juce::MouseEvent& e)
{
    if (!dragging)
    {
        return;
    }
    dragging = false;
    editor.dropPanel(panel, e.getEventRelativeTo(editor.rackArea.get()).getPosition());
}

bool LMWSynthEditor::PanelHeader::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && dragging)
    {
        dragging = false;
        editor.cancelDrag();
        return true;
    }
    if (key.getModifiers().isAnyModifierKeyDown() && !key.getModifiers().isShiftDown())
    {
        return false;
    }
    const int code = key.getKeyCode();
    if (code == juce::KeyPress::leftKey)
    {
        editor.movePanel(panel, 0);
        return true;
    }
    if (code == juce::KeyPress::rightKey)
    {
        editor.movePanel(panel, 1);
        return true;
    }
    if (code == juce::KeyPress::upKey)
    {
        editor.movePanel(panel, 2);
        return true;
    }
    if (code == juce::KeyPress::downKey)
    {
        editor.movePanel(panel, 3);
        return true;
    }
    if (code == juce::KeyPress::returnKey || (code == juce::KeyPress::F10Key && key.getModifiers().isShiftDown()))
    {
        editor.showPanelMenu(panel);
        return true;
    }
    return false;  // e.g. QWERTY note keys: handled by the editor
}

// Spec S7.14: moving the effects.
LMWSynthEditor::EffectHeader::EffectHeader(LMWSynthEditor& e, int effectIndex) : editor(e), effect(effectIndex)
{
    const auto& title = editor.effectGroups[static_cast<std::size_t>(effect + 1)].title;
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setTitle(title + " panel");
    setDescription(
        "Drag left or right to move the effect in the chain. Left and Right arrow keys move it; Enter opens the move menu.");
    baseTip = "Drag left or right to move " + title +
              " in the effects chain (the connections follow).\n"
              "Arrow keys (when selected) or right-click: move menu.";
    setTooltip(baseTip);
}

void LMWSynthEditor::EffectHeader::paint(juce::Graphics& g)
{  // the tab draws the title; here only the frames
    g.setColour(kFg);
    if (editor.draggedEffect == effect || hasKeyboardFocus(false))
    {
        g.drawRect(getLocalBounds(), 2);
    }
}

void LMWSynthEditor::EffectHeader::mouseDown(const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (e.mods.isPopupMenu())
    {
        editor.showEffectMenu(effect);
    }
}

void LMWSynthEditor::EffectHeader::mouseDrag(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || (!dragging && e.getDistanceFromDragStart() < 4))
    {
        return;
    }
    dragging = true;
    editor.autoScrollRack(e.getEventRelativeTo(editor.rackArea.get()).getPosition());
    editor.dragEffect(effect, e.getEventRelativeTo(editor.rackArea.get()).getPosition());
}

void LMWSynthEditor::EffectHeader::mouseUp(const juce::MouseEvent& e)
{
    if (!dragging)
    {
        return;
    }
    dragging = false;
    editor.dropEffect(effect, e.getEventRelativeTo(editor.rackArea.get()).getPosition());
}

bool LMWSynthEditor::EffectHeader::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && dragging)
    {
        dragging = false;
        editor.draggedEffect = -1;
        editor.effectDrop.reset();
        editor.rackArea->repaint();
        repaint();
        return true;
    }
    if (key.getModifiers().isAnyModifierKeyDown() && !key.getModifiers().isShiftDown())
    {
        return false;
    }
    const int code = key.getKeyCode();
    const int at = editor.effectPosition(effect);
    if (code == juce::KeyPress::leftKey)
    {
        editor.moveEffect(effect, at - 1);
        return true;
    }
    if (code == juce::KeyPress::rightKey)
    {
        editor.moveEffect(effect, at + 1);
        return true;
    }
    if (code == juce::KeyPress::returnKey || (code == juce::KeyPress::F10Key && key.getModifiers().isShiftDown()))
    {
        editor.showEffectMenu(effect);
        return true;
    }
    return false;  // e.g. QWERTY note keys: handled by the editor
}

std::vector<int> LMWSynthEditor::effectPanelOrder() const
{
    std::vector<int> v{0};  // SYNTH
    if (layerGroup >= 0)
    {
        v.push_back(layerGroup);  // Spec S5.33: LAYER, where both sounds meet
    }
    for (const int e : lmw::dsp::effectOrder(shownEffectOrder))
    {
        v.push_back(e + 1);
    }
    v.push_back(lmw::dsp::numEffects + 1);  // MAIN
    return v;
}

int LMWSynthEditor::effectPosition(int effect) const
{
    const auto o = lmw::dsp::effectOrder(shownEffectOrder);
    for (int p = 0; p < lmw::dsp::numEffects; ++p)
    {
        if (o[static_cast<std::size_t>(p)] == effect)
        {
            return p;
        }
    }
    return 0;
}

// The position the dragged effect would take at `where` (rack coordinates): before the first other effect whose
// middle is right of it in its row (a later row counts as right); nothing when that is where it is.
std::optional<int> LMWSynthEditor::findEffectDrop(int effect, juce::Point<int> where,
                                                  juce::Rectangle<int>* marker) const
{
    const auto order = lmw::dsp::effectOrder(shownEffectOrder);
    int position = 0;
    juce::Rectangle<int> left =
        effectGroups[static_cast<std::size_t>(layerGroup >= 0 ? layerGroup : 0)].bounds;  // SYNTH, LAYER first
    for (const int e : order)
    {
        if (e == effect)
        {
            continue;
        }
        const auto& b = effectGroups[static_cast<std::size_t>(e + 1)].bounds;
        const bool before =
            where.y >= b.getBottom() + panelGap || (where.y >= b.getY() - panelGap && where.x > b.getCentreX());
        if (!before)
        {
            break;
        }
        ++position;
        left = b;
    }
    if (position == effectPosition(effect))
    {
        return std::nullopt;
    }
    if (marker != nullptr)
    {
        *marker = {left.getRight() + panelGap / 2 - 2, left.getY(), 4, left.getHeight()};
    }
    return position;
}

void LMWSynthEditor::dragEffect(int effect, juce::Point<int> where)
{
    draggedEffect = effect;
    juce::Rectangle<int> marker;
    effectDrop.reset();
    if (findEffectDrop(effect, where, &marker))
    {
        effectDrop = marker;
    }
    rackArea->repaint();
    effectHeaders[static_cast<std::size_t>(effect)]->repaint();
}

void LMWSynthEditor::dropEffect(int effect, juce::Point<int> where)
{
    const auto position = findEffectDrop(effect, where, nullptr);
    draggedEffect = -1;
    effectDrop.reset();
    rackArea->repaint();
    effectHeaders[static_cast<std::size_t>(effect)]->repaint();
    if (position)
    {
        moveEffect(effect, *position);
    }
}

bool LMWSynthEditor::moveEffect(int effect, int position)
{
    if (position < 0 || position >= lmw::dsp::numEffects || position == effectPosition(effect))
    {
        return false;
    }
    auto order = lmw::dsp::effectOrder(shownEffectOrder);
    std::vector<int> v(order.begin(), order.end());
    v.erase(std::find(v.begin(), v.end(), effect));
    v.insert(v.begin() + position, effect);
    std::copy(v.begin(), v.end(), order.begin());
    processor.setEffectOrder(lmw::dsp::effectOrderIndex(order));  // one undo step, the Schematic follows
    shownEffectOrder = processor.effectOrder();
    resized();
    repaint();
    if (auto& h = *effectHeaders[static_cast<std::size_t>(effect)]; h.isShowing())
    {
        h.grabKeyboardFocus();
    }
    return true;
}

void LMWSynthEditor::resetEffectOrder()
{  // one undo step; the Schematic blocks go back too
    processor.setEffectOrder(0);
    shownEffectOrder = processor.effectOrder();
    resized();
    repaint();
}

void LMWSynthEditor::showEffectMenu(int effect)
{
    const int at = effectPosition(effect);
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);  // black on white (Spec S6.2)
    menu.addSectionHeader(effectGroups[static_cast<std::size_t>(effect + 1)].title);
    if (at > 0)
    {
        menu.addItem(1, "Move left");  // only possible moves (greyed items: < 4.5:1)
    }
    if (at < lmw::dsp::numEffects - 1)
    {
        menu.addItem(2, "Move right");
    }
    if (shownEffectOrder != 0)
    {
        menu.addSeparator();
        menu.addItem(3, "Reset order");
    }
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(effectHeaders[static_cast<std::size_t>(effect)].get()),
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this), effect, at, focus = focusNow()](int result)
        {
            if (safe == nullptr)
            {
                return;
            }
            safe->restoreFocus(focus);
            if (result == 1)
            {
                safe->moveEffect(effect, at - 1);
            }
            else if (result == 2)
            {
                safe->moveEffect(effect, at + 1);
            }
            else if (result == 3)
            {
                safe->resetEffectOrder();
            }
        });
}

std::optional<LMWSynthEditor::DropTarget> LMWSynthEditor::findDrop(int panel, juce::Point<int> p) const
{
    if (rowBounds.empty())
    {
        return std::nullopt;
    }
    const auto& rows = rack->rows();
    const int nRows = static_cast<int>(rows.size());
    const auto& first = rowBounds.front();
    DropTarget t;
    if (p.y < first.getY())
    {  // above the first row: new top row
        t.newRow = true;
        t.row = 0;
    }
    else if (p.y >= rowBounds.back().getBottom())
    {  // below the last row: new bottom row
        t.newRow = true;
        t.row = nRows;
    }
    else
    {
        for (int r = 0; r < nRows; ++r)
        {
            if (p.y < rowBounds[static_cast<std::size_t>(r)].getBottom() + panelGap)
            {
                t.row = r;
                break;
            }
        }
    }
    if (t.newRow && t.row == nRows)
    {
        // Spec S6.44: the whole empty area below the last row is the target, shown as a full-width "new row" band
        // (a row high, or what is left of the rack; at least 24 px).
        const int top = std::max(0, std::min(rowBounds.back().getBottom() + panelGap / 2, rackArea->getHeight() - 24));
        const int h = std::max(24, std::min(m.rowH, rackArea->getHeight() - top));
        t.marker = {first.getX(), top, rackArea->getWidth() - 2 * first.getX(), h};
        t.band = true;
    }
    else if (t.newRow)
    {
        const int y = first.getY() - panelGap / 2;
        t.marker = {first.getX(), y - 2, rackArea->getWidth() - 2 * first.getX(), 4};
    }
    else
    {
        const auto& rowArea = rowBounds[static_cast<std::size_t>(t.row)];
        int x = rowArea.getX() - panelGap / 2;
        for (int q : rows[static_cast<std::size_t>(t.row)])
        {  // insert before the first panel right of p
            if (q == panel)
            {
                continue;
            }
            const auto& b = groups[static_cast<std::size_t>(q)].bounds;
            if (p.x <= b.getCentreX())
            {
                break;
            }
            ++t.index;
            x = b.getRight() + panelGap / 2;
        }
        t.marker = {x - 2, rowArea.getY(), 4, rowArea.getHeight()};
    }
    const auto result = rack->preview(panel, t.row, t.index, t.newRow);
    if (!result || *result == rows)
    {
        return std::nullopt;  // not allowed (row full) or no change
    }
    return t;
}

void LMWSynthEditor::dragPanel(int panel, juce::Point<int> where)
{
    if (hideUnused)
    {
        return;  // Spec S6.33: no moving while hiding
    }
    draggedPanel = panel;
    drop = findDrop(panel, where);
    repaint();
}

void LMWSynthEditor::dropPanel(int panel, juce::Point<int> where)
{
    if (hideUnused)
    {
        cancelDrag();
        return;
    }  // Spec S6.33
    const auto t = findDrop(panel, where);
    draggedPanel = -1;
    drop.reset();
    if (t && rack->move(panel, t->row, t->index, t->newRow))
    {
        layoutChanged(panel);
    }
    else
    {
        repaint();
    }
}

void LMWSynthEditor::cancelDrag()
{
    draggedPanel = -1;
    drop.reset();
    repaint();
}

bool LMWSynthEditor::movePanel(int panel, int direction)
{
    if (hideUnused)
    {
        return false;  // Spec S6.33
    }
    bool moved = false;
    switch (direction)
    {
        case 0: moved = rack->moveLeft(panel); break;
        case 1: moved = rack->moveRight(panel); break;
        case 2: moved = rack->moveUp(panel); break;
        case 3: moved = rack->moveDown(panel); break;
        default: break;
    }
    if (moved)
    {
        layoutChanged(panel);
    }
    return moved;
}

void LMWSynthEditor::showPanelMenu(int panel)
{
    const auto can = [this, panel](int direction)
    {
        auto copy = *rack;
        switch (direction)
        {
            case 0: return copy.moveLeft(panel);
            case 1: return copy.moveRight(panel);
            case 2: return copy.moveUp(panel);
            default: return copy.moveDown(panel);
        }
    };
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);  // black on white like the panel (Spec S6.2)
    menu.addSectionHeader(groups[static_cast<std::size_t>(panel)].title);
    // Only possible moves are listed: greyed-out items would fall below the 4.5:1 contrast minimum.
    const char* names[] = {"Move left", "Move right", "Move up", "Move down"};
    if (const int env = envOfGroup(panel); env >= 0)
    {  // Spec S5.43 (F a): the page
        juce::PopupMenu pages;
        for (int q = 0; q < 3; ++q)
        {
            pages.addItem(20 + q, envPageTitles[static_cast<std::size_t>(q)], true,
                          groups[static_cast<std::size_t>(panel)].page == q);
        }
        menu.addSubMenu("Page", pages);
        menu.addSeparator();
    }
    if (hideUnused)
    {
        menu.addItem(6, "Show all (to move panels)");  // Spec S6.33
    }
    else
    {
        for (int i = 0; i < 4; ++i)
        {
            if (can(i))
            {
                menu.addItem(i + 1, names[i]);
            }
        }
        menu.addSeparator();
        menu.addItem(5, "Reset layout");
    }
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(headers[static_cast<std::size_t>(panel)].get()),
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this), panel, focus = focusNow()](int result)
        {
            if (safe == nullptr)
            {
                return;
            }
            safe->restoreFocus(focus);
            if (result >= 1 && result <= 4)
            {
                safe->movePanel(panel, result - 1);
            }
            else if (result == 5)
            {
                safe->rack->reset();
                safe->layoutChanged(panel);
            }
            else if (result == 6)
            {
                safe->setHideUnused(false);
            }
            else if (result >= 20 && result <= 22)
            {  // S5.43
                safe->setEnvPage(safe->envOfGroup(panel), result - 20);
            }
        });
}

void LMWSynthEditor::layoutChanged(int focusPanel)
{
    {
        const LMWSynthProcessor::ScopedStep step(processor, "Rack layout");  // Spec S7.19 S: undo, session recorder
        processor.setRackLayout(juce::String(rack->serialize()));
    }
    shownRackLayout = processor.rackLayout();
    updateSize();
    if (focusPanel >= 0)
    {
        auto& h = *headers[static_cast<std::size_t>(focusPanel)];
        if (h.isShowing())
        {
            h.grabKeyboardFocus();
        }
    }
}

// Spec S7.19 U: a stored rack layout changed by undo, a replay or a restored state: the rack follows.
void LMWSynthEditor::pollRackLayout()
{
    const auto stored = processor.rackLayout();
    if (!rack || stored == shownRackLayout)
    {
        return;
    }
    shownRackLayout = stored;
    if (!rack->parse(stored.toStdString()))
    {
        rack->reset();
    }
    updateSize();
}

void LMWSynthEditor::paint(juce::Graphics& g)
{
    g.fillAll(kBg);
    g.setColour(kFg);
    const int pad = m.gap + 2;
    g.setFont(juce::FontOptions(m.titleH * 0.6f, juce::Font::bold));
    const float lineY = static_cast<float>(pad + m.titleH + m.gap / 2);  // between title row and modules
    g.drawLine(static_cast<float>(pad), lineY, static_cast<float>(getWidth() - pad), lineY, 1.0f);
    if (currentTab == 0 || currentTab == 1)
    {  // Spec S6.2: light grey around the rack view too
        const int top = juce::roundToInt(lineY) + 1;
        g.setColour(toJuce(palette.rack));
        g.fillRect(0, top, getWidth(), keyboardButton.getY() - 1 - top);  // down to the keyboard strip (S6.12)
    }
}

// Spec S6.21: the rack surface (rack coordinates; it scrolls in rackView). Spec S6.2: light grey around the
// panels, panels white; S6.16: rack rails at the row pitch over the whole surface.
void LMWSynthEditor::paintRack(juce::Graphics& g)
{
    const auto& area = *rackArea;
    g.fillAll(toJuce(palette.rack));
    {
        int y = currentTab == 0 ? (rowBounds.empty() ? 0 : rowBounds.front().getY())
                                : (effectGroups.empty() ? 0 : effectGroups.front().bounds.getY());
        g.setColour(toJuce(palette.cable));
        for (y += m.rowH + panelGap / 2; y < area.getHeight(); y += m.rowH + panelGap)
        {
            g.fillRect(0, y - 1, area.getWidth(), 2);
        }
    }
    // Spec S6.30: with Panel gradient, a coloured unit's panel fades from (about) its title colour under the title
    // bar to the page at the line above the sockets; the socket row stays the page colour.
    const auto fillPanel = [&](const Group& grp, bool jacks)
    {
        g.setColour(kBg);
        g.fillRect(grp.bounds);
        if (!settings.panelGradient)
        {
            return;
        }
        const auto top = palette.gradientTop(lmw::ui::theme::unitOf(grp.title.toStdString()));
        if (!top)
        {
            return;
        }
        const auto& b = grp.bounds;
        const int y0 = b.getY() + m.header - 2, y1 = jacks ? b.getBottom() - 3 - m.jackH : b.getBottom();
        if (y1 <= y0)
        {
            return;
        }
        g.setGradientFill(
            juce::ColourGradient(toJuce(*top), 0.0f, static_cast<float>(y0), kBg, 0.0f, static_cast<float>(y1), false));
        g.fillRect(b.getX(), y0, b.getWidth(), y1 - y0);
    };
    if (currentTab == 0)
    {
        for (std::size_t i = 0; i < groups.size(); ++i)
        {
            if (!groupHidden(i))
            {
                fillPanel(groups[i], !groupJacks[i].empty());  // S6.33: not the hidden ones
            }
        }
    }
    else
    {
        for (const auto& grp : effectGroups)
        {
            fillPanel(grp, true);
        }
    }
    g.setColour(kFg);

    if (currentTab == 1)
    {  // Effects tab: fixed panels, titles drawn here
        g.setFont(juce::FontOptions(m.titleFont, juce::Font::bold));
        for (const auto& grp : effectGroups)
        {
            const auto& b = grp.bounds;
            g.setColour(toJuce(palette.unitColour(lmw::ui::theme::unitOf(grp.title.toStdString()))));  // S6.9
            g.fillRect(b.withHeight(m.header - 3));
            g.setColour(kFg);
            drawPanelFrame(g, b, effectGroupJacks[static_cast<std::size_t>(&grp - effectGroups.data())], 1);  // S6.26
            g.drawText(grp.title, b.getX(), b.getY(), b.getWidth(), m.header - 3, juce::Justification::centred);
            if (const auto label = grp.title == "LAYER" ? layerLabel() : presetLabel(presetModuleOf(grp.title));
                label.isNotEmpty())
            {  // S7.5, S5.33
                const juce::FontOptions titleFont(m.titleFont, juce::Font::bold);
                const int room =
                    (b.getWidth() - juce::roundToInt(juce::GlyphArrangement::getStringWidth(titleFont, grp.title))) /
                        2 -
                    10;
                if (room > 16)
                {
                    g.setFont(juce::FontOptions(m.titleFont * 0.85f));
                    g.drawText(label, b.getX() + 5, b.getY(), room, m.header - 3, juce::Justification::centredLeft,
                               true);
                    g.setFont(titleFont);
                }
            }
            g.drawHorizontalLine(b.getY() + m.header - 3, static_cast<float>(b.getX()),
                                 static_cast<float>(b.getRight()));
            g.drawHorizontalLine(b.getBottom() - 3 - m.jackH, static_cast<float>(b.getX()),
                                 static_cast<float>(b.getRight()));  // S7.6
        }
        if (effectDrop)
        {
            g.setColour(kFg);
            g.fillRect(*effectDrop);
        }  // S7.14: where the dragged effect lands
    }
    if (currentTab != 0)
    {
        return;  // other tabs: no rack panel frames
    }
    for (std::size_t i = 0; i < groups.size(); ++i)
    {  // titles are drawn by the PanelHeaders
        if (groupHidden(i))
        {
            continue;  // S6.33
        }
        const auto& b = groups[i].bounds;
        drawPanelFrame(g, b, groupJacks[i],
                       static_cast<int>(i) == draggedPanel ? 3 : 1);  // S6.26: dashed without effect
        if (groups[i].collapsed)
        {  // S5.36: a collapsed sequencer, its hint written upwards
            auto body = b.reduced(2).withTrimmedTop(m.header + m.boxH + 10);
            juce::Graphics::ScopedSaveState save(g);
            g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi,
                                                           body.toFloat().getCentreX(), body.toFloat().getCentreY()));
            g.setFont(juce::FontOptions(m.labelFont));
            g.drawText("click to open", body.withSizeKeepingCentre(body.getHeight(), body.getWidth()),
                       juce::Justification::centred);
            continue;
        }
        if (!groupJacks[i].empty() &&
            static_cast<int>(i) != stepsGroup)  // line above the patch points (STEPS: in its boxes)
        {
            g.drawHorizontalLine(b.getBottom() - 3 - m.jackH, static_cast<float>(b.getX()),
                                 static_cast<float>(b.getRight()));
        }
    }
    if (drop && drop->band)
    {  // Spec S6.44: the "new row" band, text colours of the theme
        g.setColour(kBg);
        g.fillRect(drop->marker);
        g.setColour(kFg);
        g.drawRect(drop->marker, 2);
        g.setFont(juce::FontOptions(m.labelFont * 1.2f, juce::Font::bold));
        g.drawText("new row", drop->marker, juce::Justification::centred);
    }
    else if (drop)
    {
        g.fillRect(drop->marker);  // drop marker (Spec S6.5)
    }
}

// Sockets per fader column (Spec S6.6); sockets sharing a column split it evenly.
void LMWSynthEditor::layoutJacks(const std::vector<Jack*>& js, int columns, juce::Rectangle<int> jackRow) const
{
    for (int c = 0; c < columns; ++c)
    {
        std::vector<Jack*> col;
        for (auto* j : js)
        {
            if (j->column == c)
            {
                col.push_back(j);
            }
        }
        const int left = jackRow.getX() + c * m.colW, n = static_cast<int>(col.size());
        for (int k = 0; k < n; ++k)
        {
            col[static_cast<std::size_t>(k)]->setBounds(left + m.colW * k / n, jackRow.getY(),
                                                        m.colW * (k + 1) / n - m.colW * k / n, jackRow.getHeight());
        }
    }
}

void LMWSynthEditor::layoutItem(const Item& item, juce::Rectangle<int> column) const
{
    column.reduce(byW(4, 2), 0);
    if (item.custom != nullptr)
    {
        // S5.55: the Scale button's label at the height of the faders' labels
        item.custom->setBounds(item.custom->getTitle() == "Scale" ? column : column.reduced(0, m.gap / 2));
        return;
    }  // S5.43
    if (item.fader != nullptr && item.choice != nullptr && item.boxOnTop)
    {  // S5.28: the box with its label, then the fader
        item.choice->label.setBounds(column.removeFromTop(m.labelH));
        item.choice->box.setBounds(column.removeFromTop(m.boxH + 2).reduced(2, 0));
        column.removeFromTop(m.gap / 2);
    }
    else if (item.fader != nullptr && item.choice != nullptr)
    {  // S5.25: a box under the fader, its text says it
        item.choice->label.setBounds({});
        item.choice->box.setBounds(column.removeFromBottom(m.boxH + 2).reduced(2, 0));
        column.removeFromBottom(m.gap / 2);
    }
    if (item.fader != nullptr)
    {
        item.fader->label.setBounds(column.removeFromTop(m.labelH));
        item.fader->tag.setBounds(column.removeFromTop(tagH()));  // Spec S6.17 (also kept free without a tag)
        item.fader->slider.setBounds(column);
    }
    else if (item.choice != nullptr)
    {
        column.reduce(2, 0);
        item.choice->label.setBounds(column.removeFromTop(m.labelH));
        item.choice->box.setBounds(column.removeFromTop(m.boxH + 2));
        if (item.choice2 != nullptr)
        {
            column.removeFromTop(m.gap);
            item.choice2->label.setBounds(column.removeFromTop(m.labelH));
            item.choice2->box.setBounds(column.removeFromTop(m.boxH + 2));
        }
        if (item.choice3 != nullptr)
        {  // no label: the box text says it (Serial / Parallel)
            column.removeFromTop(m.gap / 2);
            item.choice3->label.setBounds({});
            item.choice3->box.setBounds(column.removeFromTop(m.boxH + 2));
        }
    }
}

void LMWSynthEditor::resized()
{
    if (!rack)
    {
        return;
    }
    if (sizeReady && !ownSize && !standalone())
    {  // Spec S6.49: dragged (or /view size): kept with the DAW project
        processor.state().state.setProperty(kWindowProp, juce::String(lmw::ui::windowText({getWidth(), getHeight()})),
                                            nullptr);
    }
    const int pad = m.gap + 2;
    auto area = getLocalBounds().reduced(pad);
    auto title = area.removeFromTop(m.titleH);
    // Compact, or a window narrower than the full header (S6.21: down to 1280 px): shorter texts and buttons.
    const bool wide = wideCols() && getWidth() >= 1520;
    // Spec S6.46: left Menu, the tab box, Effects, Sound routing, the patch name; right the lamp, CPU, Undo, Redo,
    // Presets, Load, Save, View size (no title, Hide unused or Reset layout button: About, Hide unused and Reset
    // layout are in the Menu).
    menuButton.setBounds(title.removeFromLeft(wide ? 70 : 60).reduced(0, 2));  // Spec S6.11
    title.removeFromLeft(m.gap);
    tabBox.setBounds(title.removeFromLeft(wide ? 130 : 112).reduced(0, 2));  // Spec S6.37: the tabs as one box
    title.removeFromLeft(m.gap / 2);
    effectsTabButton.setButtonText(wide ? "Effects" : "FX");
    effectsTabButton.setBounds(title.removeFromLeft(wide ? 76 : 40).reduced(0, 2));
    title.removeFromLeft(m.gap / 2);
    routingTabButton.setButtonText(wide ? "Sound routing" : "Routing");
    routingTabButton.setBounds(title.removeFromLeft(wide ? 120 : 70).reduced(0, 2));
    title.removeFromLeft(m.gap);
    viewBox.setBounds(title.removeFromRight(wide ? 116 : 100).reduced(0, 2));  // Spec S6.34: "Compact H" fits
    title.removeFromRight(m.gap);
    saveButton.setBounds(title.removeFromRight(wide ? 76 : 64).reduced(0, 2));
    title.removeFromRight(m.gap / 2);
    loadButton.setBounds(title.removeFromRight(wide ? 76 : 64).reduced(0, 2));
    title.removeFromRight(m.gap / 2);
    instrumentButton.setBounds(title.removeFromRight(wide ? 76 : 64).reduced(0, 2));  // Spec S7.7
    title.removeFromRight(m.gap);
    // Spec S6.14: "↶ Undo" / "Redo ↷"; compact view only the arrows (the hover text names the step).
    undoButton.setButtonText(juce::String::fromUTF8(wide ? "\xe2\x86\xb6 Undo" : "\xe2\x86\xb6"));
    redoButton.setButtonText(juce::String::fromUTF8(wide ? "Redo \xe2\x86\xb7" : "\xe2\x86\xb7"));
    redoButton.setBounds(title.removeFromRight(wide ? 76 : 34).reduced(0, 2));
    title.removeFromRight(m.gap / 2);
    undoButton.setBounds(title.removeFromRight(wide ? 76 : 34).reduced(0, 2));
    title.removeFromRight(m.gap / 2);
    loadLabel.setBounds(title.removeFromRight(wide ? 90 : 76).reduced(0, 3));  // Spec S6.28: left of Undo
    title.removeFromRight(m.gap / 2);
    if (sessionButton.isVisible())
    {                                          // Spec S7.19 AK: left of the load meter
        sessionButton.arrowW = wide ? 22 : 0;  // AN: compact without the ▾ (right-click still opens the menu)
        sessionButton.setBounds(title.removeFromRight(wide ? 128 : 76).reduced(0, 2));
        title.removeFromRight(m.gap / 2);
    }
    patchLabel.setBounds(title);
    area.removeFromTop(m.gap);
    if (editStrip.isVisible())
    {  // Spec S6.38: under the header while Synth 2 is edited
        editStrip.setBounds(area.removeFromTop(juce::roundToInt(m.titleH * 0.75f)));
        area.removeFromTop(m.gap);
    }
    if (replayBar.isVisible())
    {  // Spec S7.19: under the header while a replay runs
        replayBar.setBounds(area.removeFromTop(m.titleH * ReplayBar::rows() + 8));  // S7.19 AB: two rows, the ticks
        area.removeFromTop(m.gap);
        replayCover.setBounds(area.withBottom(getHeight()));
    }
    // Spec S6.12, S6.16: the 88 keys (52 white) at their normal width — as wide as the default rack layout (in
    // compact view at least 16 px, then the keyboard scrolls) — at the right; the free space on the left is
    // kept for later controls (user 2026-11-24: a mod wheel, glissando / portamento).
    // Spec S6.24: the keys at their normal width again (28 px, compact 21 px), the playing controls on the left.
    for (juce::Component* c :
         {static_cast<juce::Component*>(&bendWheel), static_cast<juce::Component*>(&modWheelCtl),
          static_cast<juce::Component*>(&glideSlider), static_cast<juce::Component*>(&glideModeBox),
          static_cast<juce::Component*>(&bendRangeBox), static_cast<juce::Component*>(&bendLabel),
          static_cast<juce::Component*>(&modLabel), static_cast<juce::Component*>(&glideLabel),
          static_cast<juce::Component*>(&bendRangeLabel)})
    {
        c->setVisible(keyboardShown);
    }
    if (keyboardShown)
    {
        const float keyW = byWf(28.0f, 21.0f);  // Spec S6.34: Large 35
        auto keys = area.removeFromBottom(m.keysH);
        // S6.34: the playing controls keep their room (Large: the keys then scroll).
        const int stripW = 2 * (byW(34, 28) + 10 + m.gap) + byW(170, 140) + m.gap + byW(72, 60) + 2 * m.gap;
        keyboard.setBounds(keys.removeFromRight(
            std::clamp(keys.getWidth() - stripW, std::min(keys.getWidth(), 200), juce::roundToInt(keyW * 52.0f))));
        keyboard.setKeyWidth(keyW);
        layoutPlayStrip(keys.withTrimmedRight(m.gap));
    }
    {
        auto strip = area.removeFromBottom(keyStripH());
        keyboardButton.setBounds(strip.removeFromRight(byW(96, 84)).reduced(0, 1));
    }
    area.removeFromBottom(m.gap);
    notesArea = area;  // Notes tab: the area of the panels
    showRangeLine();
    if (drumsView)
    {
        drumsView->setBounds(area);
        drumsView->setFontSize(m.labelFont - 1.0f);
    }  // Spec S5.39
    if (fm6View)
    {
        using lmw::ui::ViewSize;  // Phase 121: Compact / Compact H narrow, Compact / Compact V short
        fm6View->setViewMode(viewSize == ViewSize::Compact || viewSize == ViewSize::CompactH,
                             viewSize == ViewSize::Compact || viewSize == ViewSize::CompactV);
        fm6View->setFontSize(m.labelFont - 1.0f);
        fm6View->setBounds(area);
    }  // Spec S5.50
    if (stepsView)
    {
        stepsView->setBounds(area);
        stepsView->setFontSize(m.labelFont - 1.0f);
    }  // Spec S5.49
    if (additiveView)
    {
        additiveView->setBounds(area);
        additiveView->setFontSize(m.labelFont - 1.0f);
    }  // Spec S5.44
    if (matrix)
    {
        matrix->setBounds(area);
        matrix->setFontSize(m.labelFont - 2.0f);
    }  // Matrix tab
    if (routingView)
    {
        routingView->setBounds(area);  // Spec S6.39
    }
    schematicView.setBounds(area);  // Schematic tab (S6.22: in its view)
    layoutSchematic();
    if (assistant)
    {
        assistant->setBounds(area);
        assistant->setFontSize(m.labelFont + 3.0f);
    }  // Assistant tab
    // Spec S6.21: the rack in rackView at `area`; the rack surface is as large as the rows need (at least the view),
    // laid out in its own coordinates from (0, 0). A scroll bar appears where it is larger than the view.
    rackView.setBounds(area);
    {
        int needW = 0, effectsW = 0;
        int shownRows = 0;
        for (const auto& row : rack->rows())
        {  // Spec S6.33: only the shown panels and rows
            int w = -panelGap, n = 0;
            for (const int i : row)
            {
                if (!groupHidden(static_cast<std::size_t>(i)))
                {
                    w += groups[static_cast<std::size_t>(i)].columns() * m.colW + panelGap;
                    ++n;
                }
            }
            if (n > 0)
            {
                needW = std::max(needW, w);
                ++shownRows;
            }
        }
        for (const auto& grp : effectGroups)
        {
            effectsW = std::max(effectsW, grp.columns() * m.colW);  // wraps: one panel at least
        }
        needW = std::max(needW, effectsW);
        const int rows = std::max(1, shownRows);
        int needH = rows * m.rowH + (rows - 1) * panelGap;
        if (fxMatrix)
        {  // Spec S6.25: the Effects tab — its panel rows and the matrix
            fxMatrix->setFontSize(m.labelFont - 2.0f);
            const auto fx = fxMatrix->preferredSize(5.5f, 2.2f);
            int effectRows = 1, x = 0;
            for (const int gi : effectPanelOrder())
            {
                const int w = effectGroups[static_cast<std::size_t>(gi)].columns() * m.colW;
                if (x > 0 && x + w > std::max(area.getWidth(), effectsW))
                {
                    ++effectRows;
                    x = 0;
                }
                x += w + panelGap;
            }
            const bool besides =
                std::max(area.getWidth(), effectsW) - x >= fx.x && fx.y <= m.rowH;  // right of the last panel
            int fxH =
                besides ? effectRows * m.rowH + (effectRows - 1) * panelGap : effectRows * (m.rowH + panelGap) + fx.y;
            needW = std::max(needW, fx.x);
            if (fxSchematic)
            {  // Spec S6.31: the effects Schematic below
                const auto d = fxSchematic->drawingSize();
                fxH += panelGap + d.y;
                needW = std::max(needW, d.x);
            }
            needH = std::max(needH, fxH);
        }
        const int bar = rackView.getScrollBarThickness();
        const bool horz = needW > area.getWidth();
        const bool vert = needH > area.getHeight() - (horz ? bar : 0);
        const bool horz2 = needW > area.getWidth() - (vert ? bar : 0);
        rackArea->setSize(std::max(needW, area.getWidth() - (vert ? bar : 0)),
                          std::max(needH, area.getHeight() - (horz2 ? bar : 0)));
    }
    const auto rackRect = rackArea->getLocalBounds();
    const int viewW = area.getWidth();
    const auto effectsMinW = [this]
    {
        int w = 0;
        for (const auto& grp : effectGroups)
        {
            w = std::max(w, grp.columns() * m.colW);
        }
        return w;
    };
    {  // Effects tab: panels side by side; one that does not fit the view's width starts a second row (S7.11)
        auto row = rackRect.withHeight(m.rowH).withWidth(std::max(viewW, effectsMinW()));
        for (const int gi : effectPanelOrder())
        {  // Spec S7.14: in the chain's order
            auto& grp = effectGroups[static_cast<std::size_t>(gi)];
            const int w = grp.columns() * m.colW;
            if (w > row.getWidth() && row.getX() > rackRect.getX())
            {
                row = rackRect.withHeight(m.rowH).withWidth(viewW).withY(row.getY() + m.rowH + panelGap);
            }
            grp.bounds = row.removeFromLeft(w);
            row.removeFromLeft(panelGap);
            if (const auto it = effectPresets.find(presetModuleOf(grp.title)); it != effectPresets.end())  // Spec S7.5
            {
                it->second->setBounds(grp.bounds.withHeight(m.header - 3)
                                          .reduced(1)
                                          .removeFromRight(it->second->preferredWidth())
                                          .reduced(2));
            }
            if (gi >= 1 && gi <= lmw::dsp::numEffects)  // S7.14: the title, left of a preset button
            {
                effectHeaders[static_cast<std::size_t>(gi - 1)]->setBounds(grp.bounds.withHeight(m.header - 3));
            }
            if (grp.title == "MAIN")  // Spec S5.31: its lamp under the title (the title fills the bar)
            {
                mainLamp.setBounds(grp.bounds.getCentreX() - lampWidth() / 2, grp.bounds.getY() + m.header + 4,
                                   lampWidth(), m.header - 6);
            }
            auto inner = grp.bounds.reduced(0, 3).withTrimmedTop(m.header);
            auto jackRow = inner.removeFromBottom(m.jackH).withTrimmedTop(2);  // same fader height as on the Synth tab
            layoutJacks(effectGroupJacks[static_cast<std::size_t>(&grp - effectGroups.data())], grp.columns(), jackRow);
            for (const auto& item : grp.shown())
            {
                layoutItem(item, inner.removeFromLeft(m.colW));
            }
        }
        if (fxMatrix)
        {  // Spec S6.25: right of the last panel, else below
            fxMatrix->setPorts(MatrixView::effectInputs(shownEffectOrder), MatrixView::effectOutputs(shownEffectOrder));
            const auto fx = fxMatrix->preferredSize(5.5f, 2.2f);
            if (row.getWidth() >= fx.x && fx.y <= m.rowH)  // right of the last panel when it fits, else below
            {
                fxMatrix->setBounds(row.getX(), row.getY(), fx.x, fx.y);
            }
            else
            {
                fxMatrix->setBounds(rackRect.getX(), row.getY() + m.rowH + panelGap, fx.x, fx.y);
            }
            if (fxSchematic)
            {  // Spec S6.31 (user 2026-11-28: one view): below panels and matrix
                const auto d = fxSchematic->drawingSize();
                const int top = std::max(row.getY() + m.rowH, fxMatrix->getBottom()) + panelGap;
                fxSchematic->setBounds(rackRect.getX(), top, std::max(d.x, viewW - 12), d.y);
            }
        }
    }

    // Spec S6.5: panels in the order of the rack layout.
    rowBounds.clear();
    auto rackRows = rackRect;
    for (const auto& rowPanels : rack->rows())
    {
        // Spec S6.33: hidden panels take no room (the others close up); a row of hidden panels only disappears.
        for (int index : rowPanels)
        {
            if (groupHidden(static_cast<std::size_t>(index)))
            {
                groups[static_cast<std::size_t>(index)].bounds = {};
            }
        }
        if (std::all_of(rowPanels.begin(), rowPanels.end(),
                        [this](int i)
                        {
                            return groupHidden(static_cast<std::size_t>(i));
                        }))
        {
            continue;
        }
        if (!rowBounds.empty())
        {
            rackRows.removeFromTop(panelGap);
        }
        auto row = rackRows.removeFromTop(m.rowH);
        rowBounds.push_back(row);
        for (int index : rowPanels)
        {
            if (groupHidden(static_cast<std::size_t>(index)))
            {
                continue;
            }
            auto& grp = groups[static_cast<std::size_t>(index)];
            grp.bounds = row.removeFromLeft(grp.columns() * m.colW);
            row.removeFromLeft(panelGap);
            headers[static_cast<std::size_t>(index)]->setBounds(grp.bounds.getX() + 1, grp.bounds.getY() + 1,
                                                                grp.bounds.getWidth() - 2, m.header - 4);
            if (index == outGroup)  // Spec S5.31: the lamp at the right of OUT's title bar
            {
                outLamp.setBounds(grp.bounds.getRight() - 4 - lampWidth(), grp.bounds.getY() + 2, lampWidth(),
                                  m.header - 6);
            }
            auto inner = grp.bounds.reduced(0, 3).withTrimmedTop(m.header);
            auto jackRow = inner.removeFromBottom(m.jackH).withTrimmedTop(2);  // Spec S6.6
            layoutJacks(groupJacks[static_cast<std::size_t>(index)], grp.columns(), jackRow);
            if (index == playerGroup)
            {  // Spec S5.37: info, Load / Play, the bar; then the items
                if (grp.collapsed)
                {
                    playerLoadButton.setBounds(inner.removeFromTop(m.boxH + 8).reduced(byW(4, 2), 3));
                    continue;
                }
                auto left = inner.removeFromLeft(5 * m.colW).reduced(byW(6, 3), 2);
                auto buttons2 = left.removeFromBottom(m.boxH + 6);  // S5.45: Save take... | Quantise
                left.removeFromBottom(2);
                auto buttons = left.removeFromBottom(m.boxH + 6);  // Load... | Play | Rec
                const int third = buttons.getWidth() / 3;
                playerLoadButton.setBounds(buttons.removeFromLeft(third).reduced(2, 1));
                playerPlayButton.setBounds(buttons.removeFromLeft(third).reduced(2, 1));
                playerRecButton.setBounds(buttons.reduced(2, 1));
                playerSaveButton.setBounds(buttons2.removeFromLeft(buttons2.getWidth() * 3 / 5).reduced(2, 1));
                playerQuantiseButton.setBounds(buttons2.reduced(2, 1));
                left.removeFromBottom(4);
                playerBar->setBounds(left.removeFromBottom(byH(24, 18)));
                left.removeFromBottom(4);
                playerInfo.setFont(juce::FontOptions(m.labelFont - 1.0f));
                playerInfo.setBounds(left);
                for (const auto& item : grp.shown())
                {
                    layoutItem(item, inner.removeFromLeft(m.colW));
                }
                continue;
            }
            if (index == stepsGroup)
            {  // Spec S5.49 (108): no socket row, the sockets in the track boxes
                stepsPanel.setBounds(grp.bounds.reduced(byW(4, 2), 3).withTrimmedTop(m.header));
                const auto& js = groupJacks[static_cast<std::size_t>(index)];
                for (std::size_t j = 0; j < js.size(); ++j)
                {
                    js[j]->setBounds(stepsPanel.socketArea(static_cast<int>(j / 4), static_cast<int>(j % 4)) +
                                     stepsPanel.getPosition());
                }
                continue;
            }
            if (index == sinesGroup && grp.collapsed)
            {
                continue;  // S5.42: one column, only the title and the hint
            }
            if (index == seqGroup || index == seq2Group)
            {  // Spec S5.35, S5.36: 16 half-column steps, then the settings
                const auto qi = static_cast<std::size_t>(index == seq2Group ? 1 : 0);
                if (grp.collapsed)
                {  // S5.36: one column — Run (SEQ) or On (SEQ 2) at the top
                    auto top = inner.removeFromTop(m.boxH + 8).reduced(byW(4, 2), 3);
                    if (qi == 0)
                    {
                        seqRunButton.setBounds(top);
                    }
                    else
                    {
                        auto* on = grp.items.back().choice;
                        on->label.setBounds({});
                        on->box.setBounds(top);
                    }
                    continue;
                }
                auto steps = inner.removeFromLeft(8 * m.colW);
                if (qi == 0)
                {
                    seqRunButton.setBounds(jackRow.withWidth(8 * m.colW)
                                               .removeFromLeft(byW(96, 76))
                                               .reduced(byW(6, 3), 3));  // the socket row
                }
                const int w = m.colW / 2, buttonH = byH(20, 16);
                for (std::size_t k = 0; k < 16; ++k)
                {
                    auto col = steps.removeFromLeft(w).reduced(1, 0);
                    seqAccentButtons[qi][k]->setBounds(col.removeFromBottom(buttonH));
                    col.removeFromBottom(1);
                    seqGateButtons[qi][k]->setBounds(col.removeFromBottom(buttonH));
                    col.removeFromBottom(2);
                    auto* f = seqNoteFaders[qi][k];
                    f->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, w - 2, m.boxH);
                    f->label.setBounds(col.removeFromTop(m.labelH));
                    f->tag.setBounds({});
                    f->slider.setBounds(col);
                }
                for (const auto& item : grp.shown())
                {
                    layoutItem(item, inner.removeFromLeft(m.colW));
                }
                continue;
            }
            if (index == scopeGroup && scopeView)
            {  // Spec S6.32: the screen over both columns, Time and On under it
                auto strip = inner.removeFromBottom(m.boxH + 6).reduced(byW(4, 2), 2);
                auto* c = grp.items.front().choice;
                c->label.setBounds({});
                c->box.setBounds(strip.removeFromLeft(strip.getWidth() / 2).reduced(2, 0));
                scopeOnButton.setBounds(strip.reduced(4, 0));
                scopeView->setBounds(inner.reduced(byW(6, 3), 4));
                continue;
            }
            for (const auto& item : grp.shown())
            {
                layoutItem(item, inner.removeFromLeft(m.colW));
            }
        }
    }
    if (cables)
    {
        cables->setBounds(rackArea->getLocalBounds());
    }
}
