// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.7: the Schematic tab — the instrument drawn as a stylized schematic, updated live from the patch.
// Geometry and connections come from ui/Schematic.h. Symbols are black outlines filled with their unit
// colour (S6.9); connections are black: dashed = normalled (behind the blocks), solid with a white edge =
// cable (on top, with its level when below 100 %); thin dotted with an arrow into the module = internal
// link set by a fader (key tracking while Key > 0, velocity -> VCA). Hovering a port shows its connections,
// hovering a block also its internal links.
// Phase 12b: editable like the Synth tab (same rules, ui/CableEdit.h): drag from a port to a port of the
// other kind to add a cable; drag a plugged input's newest cable to another input to move it, anywhere else
// to remove it; Escape cancels. Keyboard: arrows move a port cursor; Enter, Shift+F10 or right-click opens
// the cable menu; Delete removes all cables of an input. Other keys (QWERTY notes) pass on.
// Phase 12c: drag a symbol by its body to move it (snapped to the grid; an outline shows where it lands,
// dashed where it does not fit, and the drop is then refused); Shift+arrows move the block that holds the
// port cursor. The layout is kept in the saved state and patch files (Layout::serialize()).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "dsp/Patch.h"
#include "ui/CableEdit.h"
#include "ui/Schematic.h"
#include "ui/Theme.h"
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class SchematicView final : public juce::Component, public juce::TooltipClient
{
public:
    // keyTrack(): the Key faders of VCF 1 and VCF 2 (0..1), for the internal key-tracking links, then the LFO 1 and
    // LFO 2 Delay faders (s, Spec S5.24: a label under the LFO symbol and a line in the hover texts while above 0),
    // then Spec S6.36 the sequencer links (SeqLinks: seq, seq2, chain as 0 / 1).
    // connect(input, output, level): as the editor's connect (level 0 removes, output Patch::none removes
    // all cables of the input); false when it does not fit (the editor tells the user).
    // showMenu(output, port, screenArea): the editor's cable menu for that port.
    SchematicView(std::function<const lmw::dsp::Patch&()> patch, std::function<std::array<float, 7>()> keyTrack,
                  std::function<bool(int, int, float)> connect,
                  std::function<void(bool, int, juce::Rectangle<int>)> showMenu);

    // Called by the editor's timer: repaints when a fader shown in the schematic changed.
    void poll();
    // Also picks up a layout changed elsewhere (patch file loaded, state restored).
    void poll(const juce::String& layoutText);

    // Phase 12c: the block positions as text (empty = default); onLayoutChange is called after a move or reset.
    void setLayout(const juce::String& text);
    void resetLayout();

    bool isLayoutDefault() const
    {
        return layout.isDefault(layout.page());
    }  // S6.31: this view's page

    std::function<void(const juce::String&)> onLayoutChange;

    // Spec S6.31 (Phase 54): the page this view shows — the synth (Schematic tab) or the effects (Effects tab).
    void setPage(lmw::ui::schematic::Page p);

    lmw::ui::schematic::Page page() const noexcept
    {
        return layout.page();
    }

    // The synth page's EFFECTS block: the effect names in their order, its hover lines (order, Mix 0), and a
    // double-click on it (the editor opens the Effects tab's Schematic).
    std::function<std::vector<juce::String>()> effectNames;
    std::function<juce::String()> effectsNote;
    std::function<void()> onOpenEffects;
    std::function<void(int track)> onOpenSteps;  // S5.49 (108): STEPS opened at a track (-1: the selected one)
    std::function<void()> onOpenSynth;           // S6.47: the effects page's SYNTH block double-clicked
    // Spec S6.35: a right-click on a block's body (or Enter with one block selected) asks for its panel.
    std::function<void(const juce::String& block)> onBlockPanel;
    void mouseDoubleClick(const juce::MouseEvent&) override;

    void setPalette(const lmw::ui::theme::Palette& p)
    {
        palette = p;
        repaint();
    }

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

    void focusGained(FocusChangeType) override
    {
        repaint();
    }

    void focusLost(FocusChangeType) override
    {
        repaint();
    }

    juce::String getTooltip() override;

private:
    using PortRef = lmw::ui::cables::PortRef;
    float scale() const noexcept;

public:
    // Spec S6.22 (Phase 39): drawn at the Synth tab's text size — names and port labels 15 px (compact 13 px) at
    // zoom 100 % — instead of filling the tab; zoom steps 75 / 100 / 125 / 150 % (Ctrl + wheel, Ctrl + / − / 0).
    // The editor shows it in a view: centred when smaller, scrolling when larger (drawingSize()).
    void setCompact(bool compact)
    {
        setTextSize(compact ? 13.0f : 15.0f);
    }

    // Spec S6.34: 13 px in every compact mode, 15 Normal, 19 Large.
    void setTextSize(float px)
    {
        textPx = px;
        if (onSizeChange)
        {
            onSizeChange();
        }
        updatePage();
        repaint();
    }

    static constexpr std::array<float, 4> zoomSteps{0.75f, 1.0f, 1.25f, 1.5f};

    void setZoom(int step)
    {
        zoomStep = std::clamp(step, 0, static_cast<int>(zoomSteps.size()) - 1);
        if (onSizeChange)
        {
            onSizeChange();
        }
        updatePage();
        repaint();
    }

    int zoomIndex() const noexcept
    {
        return zoomStep;
    }

    float zoomFactor() const noexcept
    {
        return zoomSteps[static_cast<std::size_t>(zoomStep)];
    }

    juce::Point<int> drawingSize() const noexcept;  // the drawing with a margin, at the current scale

    void resized() override
    {
        updatePage();
    }

    void updatePage();                   // 39b: the page the blocks may use = this component's size
    std::function<void()> onSizeChange;  // the editor lays out the view again
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void setRings(bool on)
    {
        rings = on;
        repaint();
    }  // Spec S6.20

    bool rings = true;
    // Spec S7.12: every block's name and its area in this component's pixels (for 9P /view).
    std::vector<std::pair<std::string, juce::Rectangle<int>>> blockAreas() const;

    // Spec S6.26: units without effect (outline and lines dashed) or passing their input unchanged (long dashes);
    // the hover note says why. The editor sets them when they change.
    void setUse(const lmw::dsp::UseResult& r, std::function<juce::String(std::string_view)> note)
    {
        use = r;
        useNote = std::move(note);
        repaint();
    }

    // Spec S6.33: Hide unused — these blocks (by index) are not drawn or hit, nor lines to them; while any is hidden
    // the blocks cannot be moved. Empty: all shown.
    void setHidden(std::vector<bool> h)
    {
        if (h.empty() && !layout.anyHidden())
        {
            return;
        }
        layout.setHidden(std::move(h));
        selected.clear();
        moving.reset();
        band.reset();
        const auto order = lmw::ui::schematic::portOrder(layout.page());  // the keyboard cursor off a hidden port
        for (std::size_t n = 0; n < order.size() && cursor < order.size() && !portShown(order[cursor]); ++n)
        {
            cursor = (cursor + 1) % order.size();
        }
        repaint();
    }

    bool portShown(const lmw::ui::schematic::PortHit& h) const
    {
        return h.input ? lmw::ui::schematic::portShown(static_cast<lmw::dsp::In>(h.index), layout)
                       : lmw::ui::schematic::portShown(static_cast<lmw::dsp::Out>(h.index), layout);
    }

    bool locked() const noexcept
    {
        return layout.anyHidden();
    }

private:
    float textPx = 15.0f;  // S6.22: label size at 100 %
    int zoomStep = 1;      // index into zoomSteps (100 %)
    juce::Point<float> toScreen(lmw::ui::schematic::Point p) const noexcept;
    lmw::ui::schematic::Point toCanvas(juce::Point<float> p) const noexcept;
    juce::Rectangle<float> toScreen(const lmw::ui::schematic::Rect& r) const noexcept;
    void drawBlock(juce::Graphics&, std::size_t block) const;
    void layoutChanged();
    lmw::ui::schematic::Point portPoint(PortRef p) const;
    std::optional<PortRef> portUnder(juce::Point<float> where, std::optional<bool> wantInput = std::nullopt) const;
    void openMenu(PortRef p);
    void cancelDrag();

    std::function<const lmw::dsp::Patch&()> patch;
    std::function<std::array<float, 7>()> keyTrack;
    std::function<bool(int, int, float)> connect;
    std::function<void(bool, int, juce::Rectangle<int>)> showMenu;
    std::array<float, 7> shownKeys{};  // VCF 1 / 2 Key, LFO 1 / 2 Delay, S6.36 SEQ / SEQ 2 / chain

    lmw::ui::schematic::SeqLinks seqLinks() const noexcept
    {
        return {static_cast<int>(shownKeys[4]), static_cast<int>(shownKeys[5]), shownKeys[6] > 0.5f};
    }

    std::optional<lmw::dsp::UseResult> use;  // S6.26 (none: all drawn solid)
    std::function<juce::String(std::string_view)> useNote;
    lmw::dsp::Use useOf(std::size_t block) const noexcept;

    lmw::ui::schematic::LfoDelays delays() const noexcept
    {
        return {shownKeys[2], shownKeys[3]};
    }

    lmw::ui::theme::Palette palette = lmw::ui::theme::palette(4.5);

    // Editing (Phase 12b).
    std::optional<PortRef> pressed;             // port the mouse went down on
    std::optional<lmw::ui::cables::Grab> grab;  // cable being dragged
    std::optional<PortRef> target;              // compatible port under the mouse
    std::optional<PortRef> hover;               // port under the mouse: its cables black (user 2026-11-22)
    juce::Point<float> loose;                   // loose end, component coordinates
    std::size_t cursor = 0;                     // keyboard port cursor (index into portOrder())

    // Moving blocks (Phase 12c).
    lmw::ui::schematic::Layout layout;
    juce::String shownLayout;  // the text `layout` came from / was saved as

    // Phase 12c, S6.23: the block under the mouse and the group that moves with it (the selection, or the block).
    struct BlockMove
    {
        std::size_t block;
        std::vector<std::size_t> group;
        lmw::ui::schematic::Point from, to;
    };

    std::optional<BlockMove> moving;  // block being dragged
    // Spec S6.23 (Phase 40): the selected blocks; a selection rectangle being drawn (canvas units) and whether it
    // adds to the selection (Ctrl / Shift held at its start).
    std::vector<std::size_t> selected;
    std::optional<std::pair<lmw::ui::schematic::Point, lmw::ui::schematic::Point>> band;
    bool bandAdds = false;

    bool isSelected(std::size_t b) const
    {
        return std::find(selected.begin(), selected.end(), b) != selected.end();
    }

public:
    void visibilityChanged() override
    {
        if (!isVisible())
        {
            selected.clear();
        }
    }  // S6.23: not kept across tabs

    std::size_t selectionSize() const noexcept
    {
        return selected.size();
    }

private:
    bool moved = false;  // dragged far enough to count as a move

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SchematicView)
};
