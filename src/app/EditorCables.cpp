// SPDX-License-Identifier: AGPL-3.0-or-later
// LMWSynthEditor: sockets, cables, socket menus (Spec S2.5: split from PluginEditor.cpp, code unchanged).
#include "dsp/PortUse.h"  // Spec S7.18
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

// ---- Spec S6.6: patch points and cables ----

namespace
{
juce::String portName(bool output, int port)
{
    const auto n = output ? lmw::dsp::outputNames[static_cast<std::size_t>(port)]
                          : lmw::dsp::inputNames[static_cast<std::size_t>(port)];
    return juce::String(n.data(), n.size());
}
}

LMWSynthEditor::Jack::Jack(LMWSynthEditor& e, bool isOutput, int portIndex, juce::String shortName)
    : output(isOutput), port(portIndex), editor(e), name(std::move(shortName))
{
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTitle((output ? "Output " : "Input ") + portName(output, port));
}

// Spec S6.19: 2 px smaller than before, so the type ring (1 px gap, 2 px line) fits above the label.
juce::Rectangle<float> LMWSynthEditor::Jack::socket() const
{
    const float d = editor.byMinf(14.0f, 12.0f);  // S6.34: in the column and the socket row
    return juce::Rectangle<float>(d, d).withCentre({getWidth() * 0.5f, 1.0f + 3.0f + d * 0.5f});
}

juce::Point<float> LMWSynthEditor::Jack::centreInEditor() const
{
    return editor.rackArea->getLocalPoint(this, socket().getCentre());  // S6.21: rack coordinates
}

void LMWSynthEditor::Jack::paint(juce::Graphics& g)
{
    const auto c = socket();
    const auto& patch = editor.processor.currentPatch();
    // Spec S6.15: the selected socket (keyboard focus, under the mouse, drop target) and its label on a box in
    // the highlight colour with a 2 px black edge; at Max 21:1 the fill is white and the edge 3 px.
    if (hasKeyboardFocus(false) || editor.hoverJack == this || (editor.drag && editor.drag->target == this))
    {
        const auto& h = editor.palette.highlight;
        const bool edgeOnly = h == editor.palette.background;  // Max: no fill to see (S6.29: either page)
        const auto box = getLocalBounds().toFloat();
        g.setColour(toJuce(h));
        g.fillRect(box);
        g.setColour(kFg);
        g.drawRect(box, edgeOnly ? 3.0f : 2.0f);
    }
    if (output)
    {  // black socket, white ring
        g.setColour(kFg);
        g.fillEllipse(c);
        g.setColour(kBg);
        g.drawEllipse(c.reduced(3.5f), 1.5f);
    }
    else
    {  // white socket, black ring; black centre = cable
        g.setColour(kBg);
        g.fillEllipse(c);
        g.setColour(kFg);
        g.drawEllipse(c.reduced(1.0f), 2.0f);
        if (patch.isPatched(static_cast<lmw::dsp::In>(port)))
        {
            g.fillEllipse(c.reduced(4.0f));
        }
    }
    if (editor.settings.socketRings)
    {  // Spec S6.19: the type ring (audio solid, CV double, gate dashed); S6.20: on / off
        const auto t = output ? lmw::dsp::typeOf(static_cast<lmw::dsp::Out>(port))
                              : lmw::dsp::typeOf(static_cast<lmw::dsp::In>(port));
        const auto col = editor.palette.socket[static_cast<std::size_t>(t)];
        lmw::ui::drawTypeRing(g, c.getCentre(), c.getWidth() * 0.5f + 2.0f, 2.0f, t, toJuce(col));
    }
    g.setColour(kFg);
    // Label shrinks to fit a narrow slot (several sockets under one fader column).
    float size = editor.byMinf(12.0f, 11.0f);
    juce::Font font{lmw::app::smallFont(size)};  // S6.29: bold in a dark theme
    while (size > 8.0f && juce::GlyphArrangement::getStringWidth(font, name) > static_cast<float>(getWidth() - 2))
    {
        size -= 0.5f;
        font = juce::Font(lmw::app::smallFont(size));
    }
    g.setFont(font);
    g.drawText(name, getLocalBounds().withTrimmedTop(static_cast<int>(c.getBottom()) + 4),
               juce::Justification::centredTop, false);  // below the ring
}

juce::String LMWSynthEditor::Jack::getTooltip()
{
    // Spec S7.18: the socket's use (PortUse.h) under its type.
    if (output)
    {
        return lmw::ui::typeLine(false, port) + "\n" +
               juce::String(std::string(lmw::dsp::useOf(static_cast<lmw::dsp::Out>(port)))) + "\n" +
               editor.describeOutput(static_cast<lmw::dsp::Out>(port)) +
               "\nDrag to an input to patch a cable. Enter: cable menu.";
    }
    const auto in = static_cast<lmw::dsp::In>(port);
    return lmw::ui::typeLine(true, port) + "\n" + juce::String(std::string(lmw::dsp::useOf(in))) + "\n" +
           editor.describeInput(in) + "\nDrag to an output to add a cable (up to 4 per input)" +
           (editor.processor.currentPatch().isPatched(in)
                ? "; drag the newest cable away to remove it. Delete: remove all."
                : ".") +
           "\nEnter: cable menu.";
}

void LMWSynthEditor::Jack::mouseDown(const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (e.mods.isPopupMenu())
    {
        editor.showPortMenu(output, port, getScreenBounds());
    }
}

void LMWSynthEditor::Jack::mouseDrag(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || (!dragging && e.getDistanceFromDragStart() < 3))
    {
        return;
    }
    dragging = true;
    editor.autoScrollRack(e.getEventRelativeTo(editor.rackArea.get()).getPosition());  // S6.21
    editor.cableDrag(*this, e.getEventRelativeTo(editor.rackArea.get()).position);
}

void LMWSynthEditor::Jack::mouseUp(const juce::MouseEvent& e)
{
    if (!dragging)
    {
        return;
    }
    dragging = false;
    editor.cableDrop(*this, e.getEventRelativeTo(editor.rackArea.get()).position);
}

bool LMWSynthEditor::Jack::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && dragging)
    {
        dragging = false;
        editor.cancelCableDrag();
        return true;
    }
    const int code = key.getKeyCode();
    if (code == juce::KeyPress::returnKey || (code == juce::KeyPress::F10Key && key.getModifiers().isShiftDown()))
    {
        editor.showPortMenu(output, port, getScreenBounds());
        return true;
    }
    if (!output && (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey))
    {
        editor.connect(port, lmw::dsp::Patch::none);
        return true;
    }
    return false;  // e.g. QWERTY note keys: handled by the editor
}

void LMWSynthEditor::CableLayer::paint(juce::Graphics& g)
{
    using lmw::dsp::In;
    // A cable hangs down a little between its ends; drawn with a white edge so it stays visible where it
    // crosses black faders (Spec S6.2). Grey at rest; black, 1 px thicker and on top when one of its ends
    // is the socket under the mouse or with keyboard focus (user 2026-11-22), and while it is dragged.
    // Phase 21a: at rest see-through — black in one transparency layer at cableAlpha() (looks like the
    // cable grey on white); from AAA up the cable grey itself, opaque.
    const float alpha = editor.palette.cableAlpha();
    const auto rest = toJuce(editor.palette.cableDrawn());  // S6.13: the theme's cable colour
    const bool restEdge = editor.palette.minRatio >= 4.5;   // Spec S6.42: below AA no white edge at rest (see-through)
    const auto draw = [&g, restEdge](juce::Point<float> a, juce::Point<float> b, juce::Colour colour, bool hot)
    {
        const float sag = 15.0f + 0.2f * a.getDistanceFrom(b);  // the middle hangs lowest
        juce::Path path;
        path.startNewSubPath(a);
        path.quadraticTo((a + b) * 0.5f + juce::Point<float>(0.0f, sag), b);
        const float w = hot ? 4.0f : 3.0f;
        const juce::PathStrokeType edge(w + 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        const juce::PathStrokeType core(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        if (hot || restEdge)
        {
            g.setColour(kBg);
            g.strokePath(path, edge);
        }
        g.setColour(colour);
        g.strokePath(path, core);
        for (auto p : {a, b})
        {
            g.fillEllipse(juce::Rectangle<float>(w + 6.0f, w + 6.0f).withCentre(p));  // plugs
        }
    };
    const auto* focused = dynamic_cast<const Jack*>(juce::Component::getCurrentlyFocusedComponent());
    const auto isHot = [&](const Jack* j)
    {
        return j != nullptr && (j == editor.hoverJack || j == focused);
    };

    struct Line
    {
        juce::Point<float> a, b;
    };

    std::vector<Line> hot, calm;
    const auto& patch = editor.processor.currentPatch();
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {  // one cable per pin (Spec S5.14)
        const auto in = static_cast<In>(i);
        for (int k = 0; k < patch.pinCount(in); ++k)
        {
            const int src = patch.pin(in, k).source;
            if (editor.drag && editor.drag->detachedInput == i && editor.drag->detachedSource == src)
            {
                continue;
            }
            auto* from = editor.jackFor(true, src);
            auto* to = editor.jackFor(false, i);
            if (from == nullptr || to == nullptr || !from->isVisible() || !to->isVisible())
            {
                continue;  // this tab's sockets
            }
            if (isHot(from) || isHot(to))
            {
                hot.push_back({from->centreInEditor(), to->centreInEditor()});
            }
            else
            {
                calm.push_back({from->centreInEditor(), to->centreInEditor()});
            }
        }
    }
    if (!calm.empty())
    {
        if (alpha < 1.0f)
        {
            g.beginTransparencyLayer(alpha);
        }
        for (const auto& l : calm)
        {
            draw(l.a, l.b, rest, false);
        }
        if (alpha < 1.0f)
        {
            g.endTransparencyLayer();
        }
    }
    for (const auto& l : hot)
    {
        draw(l.a, l.b, kFg, true);
    }
    if (const auto& d = editor.drag)
    {
        draw(d->fixed->centreInEditor(), d->target != nullptr ? d->target->centreInEditor() : d->loose, kFg, true);
    }
}

// The cables of the socket under the mouse or with keyboard focus are drawn black (user 2026-11-22).
void LMWSynthEditor::Jack::focusGained(FocusChangeType)
{
    repaint();
    if (editor.cables)
    {
        editor.cables->repaint();
    }
}

void LMWSynthEditor::Jack::focusLost(FocusChangeType)
{
    repaint();
    if (editor.cables)
    {
        editor.cables->repaint();
    }
}

void LMWSynthEditor::Jack::mouseEnter(const juce::MouseEvent&)
{
    editor.hoverJack = this;
    repaint();  // S6.15 highlight
    if (editor.cables)
    {
        editor.cables->repaint();
    }
}

void LMWSynthEditor::Jack::mouseExit(const juce::MouseEvent&)
{
    if (editor.hoverJack == this)
    {
        editor.hoverJack = nullptr;
    }
    repaint();
    if (editor.cables)
    {
        editor.cables->repaint();
    }
}

LMWSynthEditor::Jack* LMWSynthEditor::jackFor(bool output, int port) const
{
    for (const auto& j : jacks)
    {
        if (j->output == output && j->port == port)
        {
            return j.get();
        }
    }
    return nullptr;
}

LMWSynthEditor::Jack* LMWSynthEditor::findJack(juce::Point<float> where, const Jack& from) const
{
    for (const auto& j : jacks)
    {
        if (j->output != from.output && j->isVisible() &&
            rackArea->getLocalArea(j.get(), j->getLocalBounds()).toFloat().expanded(4.0f).contains(where))
        {
            return j.get();
        }
    }
    return nullptr;
}

void LMWSynthEditor::cableDrag(Jack& from, juce::Point<float> where)
{
    using lmw::dsp::In;
    if (!drag)
    {  // same rules as the Schematic tab (CableEdit.h)
        const auto g = lmw::ui::cables::grab(processor.currentPatch(), {from.output, from.port});
        CableDrag d;
        d.detachedInput = g.detachedInput;
        d.detachedSource = g.detachedSource;
        d.detachedLevel = g.detachedLevel;
        d.fixed = jackFor(g.fixed.output, g.fixed.index);
        if (d.fixed == nullptr)
        {
            return;
        }
        drag = d;
    }
    drag->loose = where;
    if (auto* t = findJack(where, *drag->fixed); t != drag->target)
    {
        if (drag->target != nullptr)
        {
            drag->target->repaint();
        }
        drag->target = t;
        if (t != nullptr)
        {
            t->repaint();
        }
    }
    cables->repaint();
}

void LMWSynthEditor::cableDrop(Jack& from, juce::Point<float> where)
{
    if (!drag)
    {
        return;
    }
    cableDrag(from, where);
    const CableDrag d = *drag;
    drag.reset();
    namespace ce = lmw::ui::cables;
    ce::Grab g;
    g.fixed = {d.fixed->output, d.fixed->port};
    g.detachedInput = d.detachedInput;
    g.detachedSource = d.detachedSource;
    g.detachedLevel = d.detachedLevel;
    const auto target =
        d.target != nullptr ? std::optional<ce::PortRef>(ce::PortRef{d.target->output, d.target->port}) : std::nullopt;
    for (const auto& op : ce::drop(g, target))
    {
        if (!connect(op.input, op.output, op.level))
        {
            break;  // e.g. a full input: a moved cable stays
        }
    }
    repaint();
}

void LMWSynthEditor::cancelCableDrag()
{
    drag.reset();
    repaint();
}

bool LMWSynthEditor::connect(int input, int output, float level)
{
    const bool adding = output != lmw::dsp::Patch::none && !lmw::dsp::removes(level);  // a level, or removing
    if (adding && !lmw::dsp::canConnect(static_cast<lmw::dsp::In>(input), static_cast<lmw::dsp::Out>(output)))
    {  // Spec S7.6
        showError("Not possible",
                  "Effect sockets (Effects tab) connect only to effect sockets, synth sockets only to synth sockets.");
        return false;
    }
    if (adding && level < lmw::dsp::minLevel(static_cast<lmw::dsp::In>(input)))
    {  // Spec S5.21
        showError("Not possible", portName(false, input) + " is an audio or gate input: its cables take 0 to 100 %. "
                                                           "Only modulation inputs take a negative (inverted) level.");
        return false;
    }
    const juce::String inName(lmw::dsp::inputNames[static_cast<std::size_t>(input)].data());
    cableStep(adding ? "cable " + inName + juce::String::fromUTF8(" \xe2\x86\x90 ") +
                           juce::String(lmw::dsp::outputNames[static_cast<std::size_t>(output)].data())
                     : "remove cable " + inName,
              adding);
    const bool ok = processor.requestPatch(static_cast<lmw::dsp::In>(input), static_cast<std::int8_t>(output), level);
    if (!ok && adding)
    {
        showError("Input full", portName(false, input) + " already has " + juce::String(lmw::dsp::Patch::maxPins) +
                                    " cables. Remove one first.");
    }
    shownPatchVersion = processor.patchVersion();
    if (matrix)
    {
        matrix->refresh();
    }
    if (fxMatrix)
    {
        fxMatrix->refresh();
    }
    repaint();
    return ok;
}

void LMWSynthEditor::cableStep(const juce::String& name, bool adding)
{
    if (cableStepOpen)
    {  // the same event: one step, named for the new cable
        if (adding)
        {
            processor.renameStep(name.toStdString());
        }
        return;
    }
    processor.beginStep(name.toStdString());
    cableStepOpen = true;
    juce::MessageManager::callAsync(
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this)]
        {
            if (safe == nullptr || !safe->cableStepOpen)
            {
                return;
            }
            safe->cableStepOpen = false;
            safe->processor.endStep();
        });
}

// Spec S6.14: undo / redo one step; the panels, labels and cables follow.
void LMWSynthEditor::undoStep()
{
    if (sessionReplaying() || !processor.undo())
    {
        return;  // S7.19: not during a replay
    }
    refreshPatchInfo();
    updatePresetLabels();
    if (matrix)
    {
        matrix->refresh();
    }
    if (fxMatrix)
    {
        fxMatrix->refresh();
    }
    repaint();
}

void LMWSynthEditor::redoStep()
{
    if (sessionReplaying() || !processor.redo())
    {
        return;
    }
    refreshPatchInfo();
    updatePresetLabels();
    if (matrix)
    {
        matrix->refresh();
    }
    if (fxMatrix)
    {
        fxMatrix->refresh();
    }
    repaint();
}

void LMWSynthEditor::removeAllCables()
{
    const LMWSynthProcessor::ScopedStep step(processor, "remove all cables");
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {
        if (processor.currentPatch().isPatched(static_cast<lmw::dsp::In>(i)))
        {
            connect(i, lmw::dsp::Patch::none);
        }
    }
}

juce::String LMWSynthEditor::describeOutput(lmw::dsp::Out out) const
{
    const auto& patch = processor.currentPatch();
    juce::StringArray fed;
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {
        const auto in = static_cast<lmw::dsp::In>(i);
        if (!patch.isPatched(in))
        {
            if (const float n = patch.normalLevel(in, out); n > 0.0f)  // Spec S5.17: 50 % each when parallel
            {
                fed.add(portName(false, i) + (n < 1.0f
                                                  ? " (normalled " + juce::String(juce::roundToInt(n * 100.0f)) + " %)"
                                                  : " (normalled)"));
            }
        }
        else if (patch.hasPin(in, out))
        {
            const float l = patch.level(in, out);
            fed.add(portName(false, i) +
                    (l != 1.0f ? " (cable " + juce::String(juce::roundToInt(l * 100.0f)) + " %)" : " (cable)"));
        }
    }
    const auto delayNote = lmw::ui::schematic::lfoDelayOutputNote(out, lfoDelays());  // S5.24
    return portName(true, static_cast<int>(out)) + " " + juce::String::fromUTF8("\xe2\x86\x92") + " " +
           (fed.isEmpty() ? juce::String("(not connected)") : fed.joinIntoString(", ")) +
           (delayNote.empty() ? juce::String() : "\n" + juce::String::fromUTF8(delayNote.c_str()));
}

namespace
{
// Spec S6.18 (Phase 25b): one connection of a socket as a row at the bottom of its menu — the output name, a
// horizontal fader for the level, the input name, the level as text. A modulation input's fader runs -100..+100 %
// (S5.21), others 0..100 %; a gate input has no level (on/off). The row follows the patch (10 times a second), so
// it shows changes made elsewhere and a normalled connection that became a cable.
class CableRow final : public juce::PopupMenu::CustomComponent, private juce::Timer
{
public:
    struct Link
    {
        std::function<const lmw::dsp::Patch&()> patch;
        std::function<void(float)> set;                   // the new level (makes the cable(s) when normalled)
        std::function<void(bool)> drag;                   // drag started / ended (one undo step)
        juce::Colour sourceFill = kBg, targetFill = kBg;  // the units' colours (S6.9, user 2026-11-24)
        juce::KeyListener* noteKeys = nullptr;            // S3.2: the computer keys play while the menu is open
    };

    CableRow(int input, int output, Link l)
        : juce::PopupMenu::CustomComponent(false), in(input), out(output), link(std::move(l))
    {
        const auto inName = lmw::dsp::inputNames[static_cast<std::size_t>(in)];
        const auto outName = lmw::dsp::outputNames[static_cast<std::size_t>(out)];
        source.setText(juce::String(outName.data(), outName.size()), juce::dontSendNotification);
        target.setText(juce::String(inName.data(), inName.size()), juce::dontSendNotification);
        for (auto* lab : {&source, &target, &value})
        {
            lab->setColour(juce::Label::textColourId, kFg);
            lab->setFont(juce::FontOptions(14.0f));
            lab->setInterceptsMouseClicks(false, false);
            addAndMakeVisible(*lab);
        }
        source.setColour(juce::Label::backgroundColourId, link.sourceFill);  // black text on the unit colour (S6.3)
        target.setColour(juce::Label::backgroundColourId, link.targetFill);
        source.setJustificationType(juce::Justification::centredRight);
        value.setJustificationType(juce::Justification::centredRight);
        const auto i = static_cast<lmw::dsp::In>(in);
        gate = i == lmw::dsp::In::Env1Gate || i == lmw::dsp::In::Env2Gate || i == lmw::dsp::In::Env3Gate ||
               i == lmw::dsp::In::Env4Gate;
        fader.setSliderStyle(juce::Slider::LinearHorizontal);
        fader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        fader.setRange(lmw::dsp::bipolar(i) ? -100.0 : 0.0, 100.0, 1.0);
        fader.setDoubleClickReturnValue(true, 100.0);
        fader.setTitle("Level " + source.getText() + " to " + target.getText());
        fader.setTooltip(lmw::dsp::bipolar(i)
                             ? "Cable level, -100 to +100 % (below 0 the source is inverted). Double-click: 100 %."
                             : "Cable level, 0 to 100 %. Double-click: 100 %.");
        fader.onDragStart = [this]
        {
            dragging = true;
            if (link.drag)
            {
                link.drag(true);
            }
        };
        fader.onDragEnd = [this]
        {
            dragging = false;
            if (link.drag)
            {
                link.drag(false);
            }
        };
        fader.onValueChange = [this]
        {
            if (syncing)
            {
                return;
            }
            link.set(static_cast<float>(fader.getValue()) / 100.0f);
            sync();
        };
        if (!gate)
        {
            addAndMakeVisible(fader);
        }
        sync();
        startTimerHz(10);
    }

    ~CableRow() override
    {
        if (window != nullptr && link.noteKeys != nullptr)
        {
            window->removeKeyListener(link.noteKeys);
        }
    }

    // S3.2: the menu window gets the note-key listener (every row adds the same one; JUCE keeps it once).
    void parentHierarchyChanged() override
    {
        auto* top = getTopLevelComponent();
        if (link.noteKeys == nullptr || top == this || top == window.getComponent())
        {
            return;
        }
        if (window != nullptr)
        {
            window->removeKeyListener(link.noteKeys);
        }
        window = top;
        window->addKeyListener(link.noteKeys);
    }

    void getIdealSize(int& w, int& h) override
    {
        w = 470;
        h = 30;
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(6, 3);
        source.setBounds(r.removeFromLeft(100));
        value.setBounds(r.removeFromRight(54));
        target.setBounds(r.removeFromRight(gate ? 260 : 160));
        fader.setBounds(r.reduced(8, 0));
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(kBg);
    }

private:
    void timerCallback() override
    {
        if (!dragging)
        {
            sync();
        }
    }

    void sync()
    {
        const auto& p = link.patch();
        const auto i = static_cast<lmw::dsp::In>(in);
        const auto o = static_cast<lmw::dsp::Out>(out);
        const bool cable = p.hasPin(i, o);
        const float level = cable ? p.level(i, o) : p.isPatched(i) ? 0.0f : p.normalLevel(i, o);
        const auto inName = lmw::dsp::inputNames[static_cast<std::size_t>(in)];
        target.setText(juce::String(inName.data(), inName.size()) +
                           (cable            ? ""
                            : p.isPatched(i) ? " (removed)"
                                             : " (normalled)") +
                           (gate ? " (on/off)" : ""),
                       juce::dontSendNotification);
        value.setText(gate ? juce::String(cable || !p.isPatched(i) ? "on" : "off")
                           : juce::String(juce::roundToInt(level * 100.0f)) + " %",
                      juce::dontSendNotification);
        const juce::ScopedValueSetter<bool> s(syncing, true);
        fader.setValue(std::round(level * 100.0f), juce::dontSendNotification);
    }

    int in, out;
    Link link;
    bool gate = false, dragging = false, syncing = false;
    juce::Label source, target, value;
    juce::Slider fader;
    juce::Component::SafePointer<juce::Component> window;  // the menu window holding the listener
};
}

// Spec S6.18: the level of one connection; a normalled input's normal connection becomes cables first (all its
// normal sources at their normal levels, e.g. formant.in in Parallel: both VCFs at 50 %), then this one is set.
void LMWSynthEditor::setCableLevel(int input, int output, float level)
{
    const auto in = static_cast<lmw::dsp::In>(input);
    const auto& p = processor.currentPatch();
    if (!p.isPatched(in))
    {
        const auto ns = p.normals(in);
        for (int k = 0; k < ns.n; ++k)
        {
            if (const auto& x = ns.s[static_cast<std::size_t>(k)]; x.source != lmw::dsp::noSource)
            {
                connect(input, static_cast<int>(x.source), x.level);
            }
        }
    }
    connect(input, output, level);
}

// Spec S6.18: a level typed for one connection (Enter on its row in the socket menu); a normalled one becomes cables.
void LMWSynthEditor::typeCableLevel(int input, int output)
{
    using lmw::dsp::In;
    const auto in = static_cast<In>(input);
    const auto& p = processor.currentPatch();
    const float now = p.hasPin(in, static_cast<lmw::dsp::Out>(output)) ? p.level(in, static_cast<lmw::dsp::Out>(output))
                      : p.isPatched(in)                                ? 0.0f
                                        : p.normalLevel(in, static_cast<lmw::dsp::Out>(output));
    const bool inverts = lmw::dsp::bipolar(in);
    auto* w = new juce::AlertWindow(
        "Cable level",
        portName(true, output) + " " + juce::String::fromUTF8("\xe2\x86\x92") + " " + portName(false, input) +
            (inverts ? "\nLevel in percent, -100 to 100 (below 0: inverted):" : "\nLevel in percent, 0 to 100:"),
        juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("level", juce::String(juce::roundToInt(now * 100.0f)));
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safe = juce::Component::SafePointer<LMWSynthEditor>(this), w, input, output, inverts](int result)
            {
                if (safe == nullptr || result != 1)
                {
                    return;
                }
                const auto text = w->getTextEditorContents("level").trim().trimCharactersAtEnd("% ");
                if (text.isEmpty() || !text.containsOnly("-0123456789."))
                {
                    return;
                }
                const float l =
                    juce::jlimit(inverts ? -1.0f : 0.0f, 1.0f, static_cast<float>(text.getDoubleValue()) / 100.0f);
                const LMWSynthProcessor::ScopedStep step(safe->processor, "cable level");  // Spec S6.14
                safe->setCableLevel(input, output, l);
            }),
        true);
    if (auto* field = w->getTextEditor("level"))
    {
        field->grabKeyboardFocus();
        field->selectAll();
    }
}

void LMWSynthEditor::showPortMenu(bool output, int port, juce::Rectangle<int> screenArea)
{
    using lmw::dsp::In;
    using lmw::dsp::Out;
    const auto& patch = processor.currentPatch();
    bool anyCable = false;
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {
        anyCable = anyCable || patch.isPatched(static_cast<In>(i));
    }

    juce::PopupMenu menu, sub;
    menu.setLookAndFeel(&lookAndFeel);  // black on white (Spec S6.2)
    sub.setLookAndFeel(&lookAndFeel);
    if (!output)
    {
        const auto in = static_cast<In>(port);
        menu.addSectionHeader(describeInput(in));
        const bool full = patch.pinCount(in) >= lmw::dsp::Patch::maxPins;
        for (int o = 0; o < lmw::dsp::numOutputs; ++o)
        {  // only possible items (no greyed ones, contrast)
            const bool cabled = patch.hasPin(in, static_cast<Out>(o));
            if (!lmw::dsp::canConnect(in, static_cast<Out>(o)))
            {
                continue;  // Spec S7.6: the other domain
            }
            if (cabled || !full)
            {
                sub.addItem(100 + o, portName(true, o), true, cabled);
            }
        }
        menu.addSubMenu("Connect from (ticked = cable; choose again to remove)", sub);
        if (patch.isPatched(in))
        {
            menu.addItem(1, patch.pinCount(in) > 1 ? "Remove all cables here" : "Remove cable");
        }
    }
    else
    {
        const auto out = static_cast<Out>(port);
        bool feeds = false;
        menu.addSectionHeader("Output " + portName(true, port));
        for (int i = 0; i < lmw::dsp::numInputs; ++i)
        {
            const auto in = static_cast<In>(i);
            const bool cabled = patch.hasPin(in, out);
            feeds = feeds || cabled;
            if (!lmw::dsp::canConnect(in, out))
            {
                continue;  // Spec S7.6: the other domain
            }
            if (cabled || patch.pinCount(in) < lmw::dsp::Patch::maxPins)
            {
                sub.addItem(200 + i, portName(false, i), true, cabled);
            }
        }
        menu.addSubMenu("Connect to (ticked = cable; choose again to remove)", sub);
        if (feeds)
        {
            menu.addItem(2, "Remove cables from here");
        }
    }
    if (anyCable)
    {
        menu.addSeparator();
        menu.addItem(3, "Remove all cables");
    }
    if ((currentTab == 4 && !schematic->isLayoutDefault())  // Phase 12c; S6.31: the effects Schematic too
        || (currentTab == 1 && !fxSchematic->isLayoutDefault()))
    {
        menu.addSeparator();
        menu.addItem(4, "Reset schematic layout");
    }
    // Spec S6.18: a fader row per connection of this socket — its cables, or the normalled connections they replace.
    {
        std::vector<std::pair<int, int>> rows;  // (input, output)
        const auto addInput = [&](In in, std::optional<Out> only)
        {
            if (patch.isPatched(in))
            {
                for (int k = 0; k < patch.pinCount(in); ++k)
                {
                    const auto o = static_cast<Out>(patch.pin(in, k).source);
                    if (!only || o == *only)
                    {
                        rows.push_back({static_cast<int>(in), static_cast<int>(o)});
                    }
                }
            }
            else
            {
                const auto ns = patch.normals(in);
                for (int k = 0; k < ns.n; ++k)
                {
                    const auto o = ns.s[static_cast<std::size_t>(k)].source;
                    if (o != lmw::dsp::noSource && (!only || o == *only))
                    {
                        rows.push_back({static_cast<int>(in), static_cast<int>(o)});
                    }
                }
            }
        };
        if (!output)
        {
            addInput(static_cast<In>(port), std::nullopt);
        }
        else
        {
            for (int i = 0; i < lmw::dsp::numInputs; ++i)
            {
                addInput(static_cast<In>(i), static_cast<Out>(port));
            }
        }
        if (!rows.empty())
        {
            menu.addSeparator();
            menu.addSectionHeader(rows.size() == 1 ? "Level" : "Levels");
            const auto safe = juce::Component::SafePointer<LMWSynthEditor>(this);
            // Without a mouse (a menu does not pass keys to its rows): Type a level ▸ one item per connection.
            juce::PopupMenu typed;
            typed.setLookAndFeel(&lookAndFeel);
            for (const auto& [in, out] : rows)
            {
                typed.addItem(1000 + in * 100 + out, portName(true, out) + " " +
                                                         juce::String::fromUTF8("\xe2\x86\x92") + " " +
                                                         portName(false, in));
            }
            menu.addSubMenu("Type a level", typed);
            for (const auto& [in, out] : rows)
            {
                CableRow::Link link;
                link.patch = [safe]() -> const lmw::dsp::Patch&
                {
                    static const lmw::dsp::Patch none;  // the editor closed while the menu was open
                    return safe != nullptr ? safe->processor.currentPatch() : none;
                };
                link.set = [safe, in = in, out = out](float level)
                {
                    if (safe != nullptr)
                    {
                        safe->setCableLevel(in, out, level);
                    }
                };
                // User 2026-11-24: the names on their unit's colour, as in the panel titles and the Matrix (S6.9).
                link.sourceFill = toJuce(
                    palette.unitColour(lmw::ui::theme::unitOf(lmw::dsp::outputNames[static_cast<std::size_t>(out)])));
                link.noteKeys = &menuNoteKeys;  // S3.2
                link.targetFill = toJuce(
                    palette.unitColour(lmw::ui::theme::unitOf(lmw::dsp::inputNames[static_cast<std::size_t>(in)])));
                link.drag = [safe](bool started)
                {  // Spec S6.14: one drag, one step
                    if (safe == nullptr)
                    {
                        return;
                    }
                    if (started)
                    {
                        safe->processor.beginStep("cable level");
                    }
                    else
                    {
                        safe->processor.endStep();
                    }
                };
                menu.addCustomItem(5000 + in * 100 + out, std::make_unique<CableRow>(in, out, std::move(link)), nullptr,
                                   "Level " + portName(true, out) + " to " + portName(false, in));
            }
        }
    }
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetScreenArea(screenArea),
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this), output, port, focus = focusNow()](int r)
        {
            if (safe != nullptr)
            {
                safe->restoreFocus(focus);
            }
            if (safe == nullptr || r == 0)
            {
                return;
            }
            const auto& p = safe->processor.currentPatch();
            if (r == 1)
            {
                safe->connect(port, lmw::dsp::Patch::none);
            }
            else if (r == 2)
            {
                for (int i = 0; i < lmw::dsp::numInputs; ++i)
                {
                    if (p.hasPin(static_cast<In>(i), static_cast<lmw::dsp::Out>(port)))
                    {
                        safe->connect(i, port, lmw::dsp::removePin);
                    }
                }
            }
            else if (r == 4)
            {
                (safe->currentTab == 1 ? safe->fxSchematic : safe->schematic)->resetLayout();
            }
            else if (r == 3)
            {
                safe->removeAllCables();
            }
            else if (!output && r >= 100 && r < 100 + lmw::dsp::numOutputs)
            {  // toggle that cable
                const bool cabled = p.hasPin(static_cast<In>(port), static_cast<lmw::dsp::Out>(r - 100));
                safe->connect(port, r - 100, cabled ? lmw::dsp::removePin : 1.0f);
            }
            else if (output && r >= 200 && r < 200 + lmw::dsp::numInputs)
            {
                const bool cabled = p.hasPin(static_cast<In>(r - 200), static_cast<lmw::dsp::Out>(port));
                safe->connect(r - 200, port, cabled ? lmw::dsp::removePin : 1.0f);
            }
            else if (r >= 1000 && r < 5000)
            {  // Spec S6.18: Type a level ▸ a connection
                safe->typeCableLevel((r - 1000) / 100, (r - 1000) % 100);
            }
        });
}
