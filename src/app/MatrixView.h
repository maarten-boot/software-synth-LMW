// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.8: the Matrix tab — a VCS3-like pin matrix of the patch (S5.14). Rows are the inputs, columns
// the outputs; every crossing shows the pin level (empty = no cable, a black bar filled to the level with
// the % as text). The normalled source of an input without cables is marked with a ring.
//   Mouse (user 2026-11-21, Phase 17f): a click selects a cell — the level slider shows its level and a
//          cable keeps it; a click on an empty cell makes a 100 % cable. Drag up/down sets the level;
//          double-click removes a cable (not the one its own first click just made); right-click opens a
//          menu: 100 %, Type level..., Remove cable (only what is possible).
//   Keys:  arrows move the cell cursor; Space or Enter toggles; + / - change by 10 %, Page Up / Down by 1 %;
//          Delete removes the cable; Home / End = 100 % / remove; Shift+F10 opens the cell menu. Other keys
//          (QWERTY notes) pass on.
// Gate inputs (env1.gate, env2.gate) are on/off only. Black and white (Spec S6.2), except the row and column
// labels, which have their unit's colour (S6.9).
// Finding a crossing (user 2026-11-21): the row and column under the mouse get a grey band and their labels
// invert (white on black); clicking a row or column label pins that band until clicked again; the selected
// cell's labels have a black frame.
// A level slider on the right (0-100 %, user 2026-11-18; -100..+100 % on modulation inputs, S5.21) shows and sets the
// level of the cell under the cursor; it is active for every cell that takes a level (not on gate inputs, nor on an
// empty cell of a full input). Spec S6.25: a view shows a list of inputs (rows) and outputs (columns): the Matrix tab
// the synth's, the Effects tab the effects' (in the effects order); setPorts changes them. Spec S6.48 (Phase 106): a
// unit's ports form a group; a collapsed group is one narrow band (a click expands it; a group with a cable opens and
// stays open); right-click on a label: Collapse <group>, Expand all, Collapse unused. When the grid does not fit at its
// smallest cells it scrolls (wheel; Shift+wheel sideways), the labels stay in place.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "dsp/Patch.h"
#include "ui/MatrixLayout.h"
#include "ui/Theme.h"
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

class MatrixView final : public juce::Component, public juce::TooltipClient, private juce::ScrollBar::Listener
{
public:
    // setPin(input, output, level): lmw::dsp::removePin removes; returns false when it does not fit (the caller
    // tells the user). patch(): the current patch mirror (message thread).
    MatrixView(std::function<const lmw::dsp::Patch&()> patch, std::function<bool(int, int, float)> setPin);
    std::function<void(bool started)> onLevelDrag;  // Spec S6.14: a level drag is one undo step
    // Spec S6.25: the rows (input ports) and columns (output ports) shown, top to bottom and left to right.
    void setPorts(std::vector<int> inputs, std::vector<int> outputs);
    static std::vector<int> synthInputs();  // the synth's inputs, as In (not the effects')
    static std::vector<int> synthOutputs();
    static std::vector<int> effectInputs(int effectOrder);   // the effects' inputs in chain order, then main.in
    static std::vector<int> effectOutputs(int effectOrder);  // out.out, then the effects' outputs in chain order

    const std::vector<int>& rowPorts() const noexcept
    {
        return rows;
    }

    const std::vector<int>& columnPorts() const noexcept
    {
        return columns;
    }

    int crossedCells() const;  // cells whose input and output cannot connect (S7.6): 0 with these lists
    // The size the grid wants at its font: labels, `cell` wide cells, the slider (the Effects tab sizes it so).
    juce::Point<int> preferredSize(float cellWidthInFonts, float cellHeightInFonts) const;

    void setFontSize(float size)
    {
        fontSize = size;
        resized();
        syncSlider();
        repaint();
    }

    // Spec S6.48: collapsed groups ("steps1", "seq" …). unitUse tells whether a unit is in use (Collapse unused);
    // onCollapsedChange: the set changed (kept in the view settings). groupsCollapse false: never (the effects matrix).
    bool groupsCollapse = true;
    std::function<lmw::dsp::Use(std::string_view unit)> unitUse;
    std::function<void(const std::set<std::string>&)> onCollapsedChange;
    void setCollapsed(std::set<std::string> groups);

    const std::set<std::string>& collapsedGroups() const noexcept
    {
        return collapsed;
    }

    void collapseUnused();
    void expandAll();
    bool collapse(const std::string& group);  // false when it has a cable (or is not shown)
    bool expand(const std::string& group);
    std::set<std::string> unusedGroups() const;

    void setPalette(const lmw::ui::theme::Palette& p)
    {
        palette = p;
        repaint();
    }

    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();  // the patch changed elsewhere: update the level slider
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseExit(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

    void focusGained(FocusChangeType) override
    {
        repaint();
    }

    void focusLost(FocusChangeType) override
    {
        repaint();
    }

    void focusOfChildComponentChanged(FocusChangeType) override
    {
        repaint();
    }  // the slider: keep the cursor shown

    juce::String getTooltip() override;

    struct Cell
    {
        int input = 0, output = 0;
        bool operator==(const Cell&) const = default;
    };

    static bool isGate(int input) noexcept;

private:
    juce::Rectangle<int> cellBounds(Cell c) const;
    std::optional<Cell> cellAt(juce::Point<int> p) const;
    int rowAt(juce::Point<int> p) const;     // the row lane under p (cell, band or row label), else -1
    int columnAt(juce::Point<int> p) const;  // the column lane under p (cell, band or column label), else -1
    float level(Cell c) const;
    void set(Cell c, float level);
    bool has(Cell c) const;  // a cable (S5.21: its level may be 0)
    void remove(Cell c);
    void typeLevel(Cell c);
    void showCellMenu(Cell c);

    int labelWidth() const
    {
        return juce::roundToInt(fontSize * 7.5f);
    }

    int headerHeight() const
    {
        return juce::roundToInt(fontSize * 2.8f);
    }

    int sliderWidth() const
    {
        return juce::roundToInt(fontSize * 8.0f);
    }

    // The label zones (user 2026-11-24: on all four sides): input names left and right, output names top and bottom.
    bool inRowLabel(juce::Point<int> p) const
    {
        const int right = labelWidth() + shownWidth();
        return p.x < labelWidth() || (p.x >= right && p.x < right + labelWidth());
    }

    bool inColumnLabel(juce::Point<int> p) const
    {
        const int bottom = headerHeight() + shownHeight();
        return p.y < headerHeight() || (p.y >= bottom && p.y < bottom + headerHeight());
    }

    void syncSlider();

    int numRows() const noexcept
    {
        return static_cast<int>(rowLanes.size());
    }  // lanes (ports and bands)

    int numColumns() const noexcept
    {
        return static_cast<int>(columnLanes.size());
    }

    int rowOf(int input) const;  // the row lane of an input port, -1 if not shown (or collapsed)
    int columnOf(int output) const;
    int cellWidth() const;
    int cellHeight() const;

    int bandWidth() const
    {
        return juce::roundToInt(fontSize * 2.6f);
    }

    int bandHeight() const
    {
        return juce::roundToInt(fontSize * 1.4f);
    }

    // S6.48: lanes, their positions, the part shown (the view) and the scroll offsets
    void rebuild();  // lanes from the ports and the collapsed set (a group with a cable opens)

    int barThickness() const
    {
        return juce::roundToInt(fontSize * 0.9f);
    }

    int viewWidth() const
    {
        return std::max(1, getWidth() - 2 * labelWidth() - sliderWidth() - 2 - barThickness());
    }

    int viewHeight() const
    {
        return std::max(1, getHeight() - 2 * headerHeight() - 2 - barThickness());
    }

    void scrollBarMoved(juce::ScrollBar*, double start) override;

    int shownWidth() const
    {
        return std::min(viewWidth(), columnStart.back());
    }

    int shownHeight() const
    {
        return std::min(viewHeight(), rowStart.back());
    }

    int laneX(int lane) const
    {
        return labelWidth() + columnStart[static_cast<std::size_t>(lane)] - scrollX;
    }

    int laneY(int lane) const
    {
        return headerHeight() + rowStart[static_cast<std::size_t>(lane)] - scrollY;
    }

    void layoutLanes();  // positions for the current size; scroll clamped
    void showCursor();   // scroll so the cursor cell is in view
    bool groupHasCable(const std::string& group, bool row) const;
    void showLabelMenu(int rowLane, int columnLane);

    std::string laneGroup(int lane, bool row) const
    {
        const auto& v = row ? rowLanes : columnLanes;
        return lane >= 0 && lane < static_cast<int>(v.size()) ? v[static_cast<std::size_t>(lane)].group : std::string();
    }

    std::function<const lmw::dsp::Patch&()> patch;
    std::function<bool(int, int, float)> setPin;
    std::vector<int> rows = synthInputs(), columns = synthOutputs();  // the ports
    std::set<std::string> collapsed;
    std::vector<lmw::ui::matrix::Lane> rowLanes, columnLanes;
    std::vector<int> rowStart{0}, columnStart{0};
    int scrollX = 0, scrollY = 0;
    juce::ScrollBar hBar{false}, vBar{true};
    float fontSize = 13.0f;
    lmw::ui::theme::Palette palette = lmw::ui::theme::palette(4.5);
    Cell cursor;                   // keyboard cell cursor (ports, not display positions)
    std::optional<Cell> dragCell;  // cell being dragged
    float dragStartLevel = 0.0f;
    bool dragged = false;
    int hoverRow = -1, hoverColumn = -1;    // under the mouse (display positions)
    int pinnedRow = -1, pinnedColumn = -1;  // kept highlighted by a click on its label
    std::optional<Cell> justMade;           // the cell a single click just made a cable in, and when
    juce::uint32 justMadeAt = 0;
    juce::Point<int> mouse;  // last mouse position, for the tooltip
    juce::Label levelLabel;  // the cursor cell ("lfo1.out -> vcf1.cutoff") and why the slider is off
    juce::Slider levelSlider{juce::Slider::LinearVertical, juce::Slider::TextBoxBelow};
    bool syncing = false;  // setting the slider from the patch, not from the user

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MatrixView)
};
