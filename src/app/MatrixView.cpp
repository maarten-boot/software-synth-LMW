// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MatrixView.h"
#include "ThemeInk.h"
#include "ui/Theme.h"
#include <algorithm>
#include <cmath>

namespace
{
juce::Colour colour(lmw::ui::Rgb c)
{
    return juce::Colour(c.r, c.g, c.b);
}

using lmw::app::kBg;  // Spec S6.29: the theme's page and text (ThemeInk.h)
using lmw::app::kFg;

juce::String name(std::string_view s)
{
    return juce::String(s.data(), s.size());
}

juce::String percent(float level)
{
    return juce::String(juce::roundToInt(level * 100.0f)) + " %";
}
}

MatrixView::MatrixView(std::function<const lmw::dsp::Patch&()> p, std::function<bool(int, int, float)> set)
    : patch(std::move(p)), setPin(std::move(set))
{
    setWantsKeyboardFocus(true);
    setTitle("Patch matrix");
    setDescription("Rows: inputs, columns: outputs. Arrow keys move, Space toggles, plus and minus change the level, "
                   "Shift+F10 opens the cell menu.");
    levelLabel.setJustificationType(juce::Justification::centredTop);
    levelLabel.setColour(juce::Label::textColourId, kFg);
    levelLabel.setColour(juce::Label::backgroundColourId, kBg);
    addAndMakeVisible(levelLabel);
    levelSlider.setRange(0.0, 100.0, 1.0);
    levelSlider.setTextValueSuffix(" %");
    levelSlider.setTitle("Cable level");
    levelSlider.setTooltip(
        "Level of the cable in the selected cell, 0-100 % (-100..+100 % on modulation inputs).\nScale: linear");  // S6.8,
                                                                                                                  // S5.21
    levelSlider.setWantsKeyboardFocus(true);  // Tab from the matrix; Up/Down change the level
    levelSlider.onDragStart = [this]
    {
        if (onLevelDrag)
        {
            onLevelDrag(true);
        }
    };
    levelSlider.onDragEnd = [this]
    {
        if (onLevelDrag)
        {
            onLevelDrag(false);
        }
    };
    levelSlider.onValueChange = [this]
    {
        if (!syncing)
        {
            this->set(cursor, static_cast<float>(levelSlider.getValue()) / 100.0f);  // not the ctor argument
        }
    };
    addAndMakeVisible(levelSlider);
    for (auto* bar : {&hBar, &vBar})
    {  // S6.48: shown while the grid does not fit
        bar->addListener(this);
        bar->setAutoHide(true);
        addChildComponent(*bar);
    }
    rebuild();
    syncSlider();
}

void MatrixView::resized()
{
    layoutLanes();
    auto right = getLocalBounds().removeFromRight(sliderWidth()).withTrimmedTop(headerHeight()).reduced(6, 4);
    levelLabel.setBounds(right.removeFromTop(juce::roundToInt(fontSize * 5.0f)));
    levelSlider.setBounds(
        right.withSizeKeepingCentre(std::min(right.getWidth(), juce::roundToInt(fontSize * 6.0f)), right.getHeight()));
    levelSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, juce::roundToInt(fontSize * 5.0f),
                                juce::roundToInt(fontSize * 1.8f));
}

void MatrixView::refresh()
{
    rebuild();
    syncSlider();
    repaint();
}  // S6.48: a cable elsewhere opens its group

// The slider follows the cursor cell: its level, or off where a level cannot be set.
void MatrixView::syncSlider()
{
    const auto in = static_cast<lmw::dsp::In>(cursor.input);
    const float l = level(cursor);
    const juce::String link = name(lmw::dsp::outputNames[static_cast<std::size_t>(cursor.output)]) + "\n" +
                              juce::String::fromUTF8("\xe2\x86\x93") + "\n" +
                              name(lmw::dsp::inputNames[static_cast<std::size_t>(cursor.input)]);
    juce::String why;
    if (!lmw::dsp::canConnect(in, static_cast<lmw::dsp::Out>(cursor.output)))
    {
        why = "synth and effects do not connect";  // S7.6
    }
    else if (isGate(cursor.input))
    {
        why = "on/off only";
    }
    else if (!has(cursor) && patch().pinCount(in) >= lmw::dsp::Patch::maxPins)
    {
        why = "input full (4 cables)";
    }
    levelLabel.setFont(juce::FontOptions(fontSize));
    levelLabel.setText(link + (why.isEmpty() ? juce::String() : "\n(" + why + ")"), juce::dontSendNotification);
    const juce::ScopedValueSetter<bool> s(syncing, true);
    const bool inverts = lmw::dsp::bipolar(in);  // Spec S5.21: -100..+100 % on modulation rows
    levelSlider.setRange(inverts ? -100.0 : 0.0, 100.0, 1.0);
    levelSlider.setDoubleClickReturnValue(true, 100.0);
    levelSlider.setValue(std::round(l * 100.0f), juce::sendNotificationSync);
    levelSlider.setEnabled(why.isEmpty());
    levelSlider.setTooltip((why.isEmpty()
                                ? "Level of the cable " + link.replace("\n", " ") +
                                      (inverts ? " (-100 to +100 %; below 0 the source is inverted)" : " (0 to 100 %)")
                                : "No level here: " + why) +
                           (inverts ? "\nScale: linear around 0" : "\nScale: linear"));  // S6.1, S6.17
}

bool MatrixView::isGate(int input) noexcept
{
    return input >= static_cast<int>(lmw::dsp::In::Env1Gate) && input <= static_cast<int>(lmw::dsp::In::Env4Gate);
}

// Spec S6.25: the ports a view shows.
std::vector<int> MatrixView::synthInputs()
{
    return lmw::dsp::synthMatrixInputs();
}

std::vector<int> MatrixView::synthOutputs()
{
    return lmw::dsp::synthMatrixOutputs();
}

std::vector<int> MatrixView::effectInputs(int order)
{
    return lmw::dsp::effectsMatrixInputs(order);
}

std::vector<int> MatrixView::effectOutputs(int order)
{
    return lmw::dsp::effectsMatrixOutputs(order);
}

void MatrixView::setPorts(std::vector<int> inputs, std::vector<int> outputs)
{
    if (inputs.empty() || outputs.empty() || (inputs == rows && outputs == columns))
    {
        return;
    }
    rows = std::move(inputs);
    columns = std::move(outputs);
    if (std::find(rows.begin(), rows.end(), cursor.input) == rows.end())
    {
        cursor.input = rows.front();
    }
    if (std::find(columns.begin(), columns.end(), cursor.output) == columns.end())
    {
        cursor.output = columns.front();
    }
    scrollX = scrollY = 0;
    rebuild();
    syncSlider();
    repaint();
}

int MatrixView::rowOf(int input) const
{
    return lmw::ui::matrix::laneOf(rowLanes, input);
}

int MatrixView::columnOf(int output) const
{
    return lmw::ui::matrix::laneOf(columnLanes, output);
}

int MatrixView::crossedCells() const
{
    int n = 0;
    for (const int i : rows)
    {
        for (const int o : columns)
        {
            if (!lmw::dsp::canConnect(static_cast<lmw::dsp::In>(i), static_cast<lmw::dsp::Out>(o)))
            {
                ++n;
            }
        }
    }
    return n;
}

juce::Point<int> MatrixView::preferredSize(float cw, float ch) const
{
    return {2 * labelWidth() + sliderWidth() + 1 + static_cast<int>(columns.size()) * juce::roundToInt(fontSize * cw),
            2 * headerHeight() + 1 + static_cast<int>(rows.size()) * juce::roundToInt(fontSize * ch)};
}

// User 2026-11-24: the labels on all four sides (inputs left and right, outputs top and bottom). S6.48: cells fill the
// view down to their smallest size (then the grid scrolls); a band is narrow.
int MatrixView::cellWidth() const
{
    int ports = 0, bands = 0;
    for (const auto& l : columnLanes)
    {
        (l.band() ? bands : ports) += 1;
    }
    return std::max(std::max(24, juce::roundToInt(fontSize * 2.4f)),
                    (viewWidth() - bands * bandWidth()) / std::max(1, ports));
}

int MatrixView::cellHeight() const
{
    int ports = 0, bands = 0;
    for (const auto& l : rowLanes)
    {
        (l.band() ? bands : ports) += 1;
    }
    return std::max(std::max(14, juce::roundToInt(fontSize * 1.25f)),
                    (viewHeight() - bands * bandHeight()) / std::max(1, ports));
}

// Spec S6.48: the lanes (ports and collapsed bands), positions, scroll bars.
void MatrixView::rebuild()
{
    namespace mx = lmw::ui::matrix;
    if (!groupsCollapse)
    {
        collapsed.clear();
    }
    const auto before = collapsed;
    for (auto it = collapsed.begin(); it != collapsed.end();)  // a group with a cable opens (and stays open)
    {
        it = groupHasCable(*it, true) || groupHasCable(*it, false) ? collapsed.erase(it) : std::next(it);
    }
    std::vector<std::string> rn, cn;
    for (const int i : rows)
    {
        rn.emplace_back(lmw::dsp::inputNames[static_cast<std::size_t>(i)]);
    }
    for (const int o : columns)
    {
        cn.emplace_back(lmw::dsp::outputNames[static_cast<std::size_t>(o)]);
    }
    auto nextRows = mx::lanes(rows, rn, collapsed), nextColumns = mx::lanes(columns, cn, collapsed);
    if (nextRows != rowLanes || nextColumns != columnLanes)
    {
        hoverRow = hoverColumn = pinnedRow = pinnedColumn = -1;
    }
    rowLanes = std::move(nextRows);
    columnLanes = std::move(nextColumns);
    const auto firstPort = [](const std::vector<mx::Lane>& ls, int fallback)
    {
        for (const auto& l : ls)
        {
            if (!l.band())
            {
                return l.port;
            }
        }
        return fallback;
    };
    if (rowOf(cursor.input) < 0)
    {
        cursor.input = firstPort(rowLanes, cursor.input);
    }
    if (columnOf(cursor.output) < 0)
    {
        cursor.output = firstPort(columnLanes, cursor.output);
    }
    layoutLanes();
    if (collapsed != before && onCollapsedChange)
    {
        onCollapsedChange(collapsed);
    }
}

void MatrixView::layoutLanes()
{
    namespace mx = lmw::ui::matrix;
    columnStart = mx::starts(columnLanes, cellWidth(), bandWidth());
    rowStart = mx::starts(rowLanes, cellHeight(), bandHeight());
    scrollX = std::clamp(scrollX, 0, std::max(0, columnStart.back() - viewWidth()));
    scrollY = std::clamp(scrollY, 0, std::max(0, rowStart.back() - viewHeight()));
    const int t = barThickness();
    hBar.setBounds(labelWidth(), headerHeight() * 2 + shownHeight() + 1, shownWidth(), t);
    vBar.setBounds(2 * labelWidth() + shownWidth() + 1, headerHeight(), t, shownHeight());
    hBar.setRangeLimits(0.0, columnStart.back(), juce::dontSendNotification);
    hBar.setCurrentRange(scrollX, viewWidth(), juce::dontSendNotification);
    vBar.setRangeLimits(0.0, rowStart.back(), juce::dontSendNotification);
    vBar.setCurrentRange(scrollY, viewHeight(), juce::dontSendNotification);
    hBar.setVisible(columnStart.back() > viewWidth());
    vBar.setVisible(rowStart.back() > viewHeight());
}

void MatrixView::scrollBarMoved(juce::ScrollBar* bar, double start)
{
    (bar == &hBar ? scrollX : scrollY) = juce::roundToInt(start);
    hoverRow = hoverColumn = -1;
    repaint();
}

void MatrixView::showCursor()
{
    namespace mx = lmw::ui::matrix;
    const int r = rowOf(cursor.input), c = columnOf(cursor.output);
    if (c >= 0)
    {
        scrollX = mx::scrollToShow(scrollX, viewWidth(), columnStart.back(), columnStart[static_cast<std::size_t>(c)],
                                   columnStart[static_cast<std::size_t>(c) + 1]);
    }
    if (r >= 0)
    {
        scrollY = mx::scrollToShow(scrollY, viewHeight(), rowStart.back(), rowStart[static_cast<std::size_t>(r)],
                                   rowStart[static_cast<std::size_t>(r) + 1]);
    }
    layoutLanes();
}

void MatrixView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const bool sideways = e.mods.isShiftDown() || std::fabs(w.deltaX) > std::fabs(w.deltaY);
    const float d = sideways ? (std::fabs(w.deltaX) > 0.0f ? w.deltaX : w.deltaY) : w.deltaY;
    const int before = sideways ? scrollX : scrollY;
    (sideways ? scrollX : scrollY) -=
        juce::roundToInt(d * 20.0f * static_cast<float>(sideways ? cellWidth() : cellHeight()));
    layoutLanes();
    if ((sideways ? scrollX : scrollY) == before)
    {
        juce::Component::mouseWheelMove(e, w);
        return;
    }  // nothing to scroll
    hoverRow = hoverColumn = -1;
    repaint();
}

bool MatrixView::groupHasCable(const std::string& group, bool row) const
{
    const auto& p = patch();
    if (row)
    {
        for (const int i : rows)
        {
            if (lmw::dsp::portUnit(static_cast<lmw::dsp::In>(i)) == group && p.isPatched(static_cast<lmw::dsp::In>(i)))
            {
                return true;
            }
        }
        return false;
    }
    for (const int o : columns)
    {
        if (lmw::dsp::portUnit(static_cast<lmw::dsp::Out>(o)) == group)
        {
            for (const int i : rows)
            {
                if (p.hasPin(static_cast<lmw::dsp::In>(i), static_cast<lmw::dsp::Out>(o)))
                {
                    return true;
                }
            }
        }
    }
    return false;
}

// Collapse unused (A a): the groups shown with no cable and no normal connection in their cells (the default signal
// path stays in sight) whose unit has no effect on the sound (S6.33's test): STEPS, SEQ, the mini VCAs ….
std::set<std::string> MatrixView::unusedGroups() const
{
    using namespace lmw::dsp;
    std::set<std::string> all, out;
    if (!groupsCollapse || !unitUse)
    {
        return out;
    }
    for (const auto& l : rowLanes)
    {
        all.insert(l.group);
    }
    for (const auto& l : columnLanes)
    {
        all.insert(l.group);
    }
    const auto& p = patch();
    const auto normal = [&](const std::string& g)
    {
        for (const int i : rows)
        {
            for (const int o : columns)
            {
                if ((portUnit(static_cast<In>(i)) == g || portUnit(static_cast<Out>(o)) == g) &&
                    p.normalLevel(static_cast<In>(i), static_cast<Out>(o)) > 0.0f)
                {
                    return true;
                }
            }
        }
        return false;
    };
    for (const auto& g : all)
    {
        if (!groupHasCable(g, true) && !groupHasCable(g, false) && unitUse(g) == Use::Unused && !normal(g))
        {
            out.insert(g);
        }
    }
    return out;
}

void MatrixView::setCollapsed(std::set<std::string> groups)
{
    collapsed = std::move(groups);
    rebuild();
    syncSlider();
    repaint();
}

void MatrixView::collapseUnused()
{
    auto next = collapsed;
    for (const auto& g : unusedGroups())
    {
        next.insert(g);
    }
    setCollapsed(next);
    if (onCollapsedChange)
    {
        onCollapsedChange(collapsed);
    }
}

void MatrixView::expandAll()
{
    setCollapsed({});
    if (onCollapsedChange)
    {
        onCollapsedChange(collapsed);
    }
}

bool MatrixView::collapse(const std::string& group)
{
    if (!groupsCollapse || group.empty() || groupHasCable(group, true) || groupHasCable(group, false))
    {
        return false;
    }
    const auto shown = [&](const std::vector<lmw::ui::matrix::Lane>& ls)
    {
        return std::any_of(ls.begin(), ls.end(),
                           [&](const auto& l)
                           {
                               return l.group == group;
                           });
    };
    if (!shown(rowLanes) && !shown(columnLanes))
    {
        return false;
    }
    auto next = collapsed;
    next.insert(group);
    setCollapsed(next);
    if (onCollapsedChange)
    {
        onCollapsedChange(collapsed);
    }
    return true;
}

bool MatrixView::expand(const std::string& group)
{
    if (collapsed.erase(group) == 0)
    {
        return false;
    }
    setCollapsed(collapsed);
    if (onCollapsedChange)
    {
        onCollapsedChange(collapsed);
    }
    return true;
}

juce::Rectangle<int> MatrixView::cellBounds(Cell c) const
{
    const int r = rowOf(c.input), col = columnOf(c.output);
    if (r < 0 || col < 0)
    {
        return {};
    }
    return {laneX(col), laneY(r), cellWidth(), cellHeight()};
}

std::optional<MatrixView::Cell> MatrixView::cellAt(juce::Point<int> p) const
{
    if (p.x < labelWidth() || p.x >= labelWidth() + shownWidth() || p.y < headerHeight() ||
        p.y >= headerHeight() + shownHeight())
    {
        return std::nullopt;
    }
    const int col = columnAt(p), row = rowAt(p);
    if (col < 0 || row < 0 || columnLanes[static_cast<std::size_t>(col)].band() ||
        rowLanes[static_cast<std::size_t>(row)].band())
    {
        return std::nullopt;
    }
    return Cell{rowLanes[static_cast<std::size_t>(row)].port, columnLanes[static_cast<std::size_t>(col)].port};
}

int MatrixView::rowAt(juce::Point<int> p) const
{
    if (p.y < headerHeight() || p.y >= headerHeight() + shownHeight() || p.x < 0 ||
        p.x >= 2 * labelWidth() + shownWidth())
    {
        return -1;
    }
    return lmw::ui::matrix::laneAt(rowStart, p.y - headerHeight() + scrollY);
}

int MatrixView::columnAt(juce::Point<int> p) const
{
    if (p.x < labelWidth() || p.x >= labelWidth() + shownWidth() || p.y < 0 ||
        p.y >= 2 * headerHeight() + shownHeight())
    {
        return -1;
    }
    return lmw::ui::matrix::laneAt(columnStart, p.x - labelWidth() + scrollX);
}

float MatrixView::level(Cell c) const
{
    return patch().level(static_cast<lmw::dsp::In>(c.input), static_cast<lmw::dsp::Out>(c.output));
}

bool MatrixView::has(Cell c) const
{
    return patch().hasPin(static_cast<lmw::dsp::In>(c.input), static_cast<lmw::dsp::Out>(c.output));
}

// Sets (or makes) the cable at a level: whole percent, 0..100 % (-100..+100 % on modulation inputs, S5.21);
// 0 keeps the cable. Gates are on (100 %) or off (removed).
void MatrixView::set(Cell c, float l)
{
    const auto in = static_cast<lmw::dsp::In>(c.input);
    if (!lmw::dsp::canConnect(in, static_cast<lmw::dsp::Out>(c.output)))
    {
        return;  // S7.6
    }
    if (isGate(c.input))
    {
        if (l > 0.0f)
        {
            l = 1.0f;
        }
        else
        {
            remove(c);
            return;
        }
    }  // gates: on/off
    l = juce::jlimit(lmw::dsp::minLevel(in), 1.0f, std::round(l * 100.0f) / 100.0f);  // whole percent
    if (has(c) && std::fabs(l - level(c)) < 1e-6f)
    {
        return;  // unchanged
    }
    setPin(c.input, c.output, l);
    syncSlider();
    repaint();
}

void MatrixView::remove(Cell c)
{
    if (!has(c))
    {
        return;
    }
    setPin(c.input, c.output, lmw::dsp::removePin);
    syncSlider();
    repaint();
}

void MatrixView::paint(juce::Graphics& g)
{
    using namespace lmw::dsp;
    namespace mx = lmw::ui::matrix;
    g.fillAll(kBg);
    g.setColour(kFg);
    const juce::FontOptions font(fontSize), bold(fontSize, juce::Font::bold);
    const int lw = labelWidth(), hh = headerHeight(), cw = cellWidth(), ch = cellHeight();
    const int nr = numRows(), nc = numColumns();
    const int sw = shownWidth(), sh = shownHeight();
    const int right = lw + sw, bottom = hh + sh;
    const int cursorRow = rowOf(cursor.input), cursorColumn = columnOf(cursor.output);
    const auto rowLane = [&](int r) -> const mx::Lane&
    {
        return rowLanes[static_cast<std::size_t>(r)];
    };
    const auto colLane = [&](int c) -> const mx::Lane&
    {
        return columnLanes[static_cast<std::size_t>(c)];
    };
    const auto laneW = [&](int c)
    {
        return columnStart[static_cast<std::size_t>(c) + 1] - columnStart[static_cast<std::size_t>(c)];
    };
    const auto laneH = [&](int r)
    {
        return rowStart[static_cast<std::size_t>(r) + 1] - rowStart[static_cast<std::size_t>(r)];
    };
    // a lane's port name; a band: its group (S6.48)
    auto inName = [&](int r)
    {
        return rowLane(r).band() ? std::string_view(rowLane(r).group)
                                 : inputNames[static_cast<std::size_t>(rowLane(r).port)];
    };
    auto outName = [&](int c)
    {
        return colLane(c).band() ? std::string_view(colLane(c).group)
                                 : outputNames[static_cast<std::size_t>(colLane(c).port)];
    };
    const auto visibleColumn = [&](int c)
    {
        return laneX(c) + laneW(c) > lw && laneX(c) < right;
    };
    const auto visibleRow = [&](int r)
    {
        return laneY(r) + laneH(r) > hh && laneY(r) < bottom;
    };
    const auto bandCount = [&](const std::string& grp, bool row)
    {
        int n = 0;
        if (row)
        {
            for (const int i : rows)
            {
                n += portUnit(static_cast<In>(i)) == grp ? 1 : 0;
            }
        }
        else
        {
            for (const int o : columns)
            {
                n += portUnit(static_cast<Out>(o)) == grp ? 1 : 0;
            }
        }
        return n;
    };

    // Column headers: output names on two lines ("vcf1" / "out", S6.48: shorter where cut off); row labels: input
    // names. Both on their unit's colour (Spec S6.9; white for keys, mix, out and at the Max preset).
    // Highlighted (user 2026-11-21): under the mouse or pinned by a click on the label — a grey band over the
    // cells and the label inverted; the selected cell: its labels bold and framed. A collapsed group (S6.48): a
    // narrow band, its name and ▸.
    const bool focused = hasKeyboardFocus(true);
    auto rowLit = [&](int i)
    {
        return i >= 0 && (i == hoverRow || i == pinnedRow) && !rowLane(i).band();
    };
    auto columnLit = [&](int o)
    {
        return o >= 0 && (o == hoverColumn || o == pinnedColumn) && !colLane(o).band();
    };
    auto unitFill = [&](std::string_view port)
    {
        return colour(palette.unitColour(lmw::ui::theme::unitOf(port)));
    };
    const juce::String more = juce::String::fromUTF8("\xe2\x96\xb8");  // ▸
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(lw, hh, sw, sh);
        g.setColour(colour(palette.band));
        for (int i = 0; i < nr; ++i)
        {
            if (rowLit(i) && visibleRow(i))
            {
                g.fillRect(lw, laneY(i), sw, laneH(i));
            }
        }
        for (int o = 0; o < nc; ++o)
        {
            if (columnLit(o) && visibleColumn(o))
            {
                g.fillRect(laneX(o), hh, laneW(o), sh);
            }
        }
        for (int i = 0; i < nr; ++i)
        {
            if (rowLane(i).band() && visibleRow(i))
            {
                g.fillRect(lw, laneY(i), sw, laneH(i));  // S6.48
            }
        }
        for (int o = 0; o < nc; ++o)
        {
            if (colLane(o).band() && visibleColumn(o))
            {
                g.fillRect(laneX(o), hh, laneW(o), sh);
            }
        }
    }
    // Output names along the top and the bottom, input names on the left and the right (user 2026-11-24), the
    // same colours, highlight and frames on both sides.
    for (const int y0 : {0, bottom})
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(lw, y0, sw, hh);
        g.setFont(bold);
        for (int o = 0; o < nc; ++o)
        {
            if (!visibleColumn(o))
            {
                continue;
            }
            const int x = laneX(o), w = laneW(o);
            g.setColour(columnLit(o) ? kFg : unitFill(outName(o)));
            g.fillRect(x, y0, w, hh);
            auto area = juce::Rectangle<int>(x, y0, w, hh).reduced(1, 2);
            g.setColour(columnLit(o) ? kBg : kFg);
            const auto label = mx::shortLabel(colLane(o).band() ? colLane(o).group + "." : std::string(outName(o)));
            g.drawText(juce::String(label.first), area.removeFromTop(area.getHeight() / 2),
                       juce::Justification::centredBottom, true);
            g.drawText(colLane(o).band() ? more : juce::String(label.second), area, juce::Justification::centredTop,
                       true);
        }
        if (cursorColumn >= 0)
        {
            g.setColour(kFg);
            g.drawRect(juce::Rectangle<int>(laneX(cursorColumn), y0, cw, hh).reduced(1), 2);  // selected cell's label
            if (columnLit(cursorColumn))
            {
                g.setColour(kBg);
                g.drawRect(juce::Rectangle<int>(laneX(cursorColumn), y0, cw, hh).reduced(3), 1);
            }
        }
    }
    for (const int x0 : {0, right})
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(x0, hh, lw, sh);
        g.setFont(font);  // not bold: long names would be cut off
        for (int i = 0; i < nr; ++i)
        {
            if (!visibleRow(i))
            {
                continue;
            }
            const int y = laneY(i), h = laneH(i);
            g.setColour(rowLit(i) ? kFg : unitFill(inName(i)));
            g.fillRect(x0, y, lw, h);
            g.setColour(rowLit(i) ? kBg : kFg);
            const juce::String text = rowLane(i).band()
                                          ? more + " " + juce::String(rowLane(i).group) + " (" +
                                                juce::String(bandCount(rowLane(i).group, true)) + ")"
                                          : name(inName(i)) + (isGate(rowLane(i).port) ? " (on/off)" : "");
            g.drawText(text, juce::Rectangle<int>(x0 == 0 ? 0 : x0 + 6, y, lw - 6, h),
                       x0 == 0 ? juce::Justification::centredRight : juce::Justification::centredLeft, true);
        }
        if (cursorRow >= 0)
        {
            g.setColour(kFg);
            g.drawRect(juce::Rectangle<int>(x0, laneY(cursorRow), lw, ch).reduced(1), 2);
            if (rowLit(cursorRow))
            {
                g.setColour(kBg);
                g.drawRect(juce::Rectangle<int>(x0, laneY(cursorRow), lw, ch).reduced(3), 1);
            }
        }
    }
    g.setColour(kFg);
    g.setFont(font);

    // Cells.
    const auto& p = patch();
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(lw, hh, sw, sh);
        for (int r = 0; r < nr; ++r)
        {
            if (rowLane(r).band() || !visibleRow(r))
            {
                continue;
            }
            const int i = rowLane(r).port;
            const auto in = static_cast<In>(i);
            for (int c = 0; c < nc; ++c)
            {
                if (colLane(c).band() || !visibleColumn(c))
                {
                    continue;
                }
                const int o = colLane(c).port;
                const auto b = juce::Rectangle<int>(laneX(c), laneY(r), cw, ch).reduced(2);
                const float l = p.level(in, static_cast<Out>(o));
                if (p.hasPin(in, static_cast<Out>(o)))
                {
                    // Black bar filled to the level; the % text white on black and black on white (clipped). Spec
                    // S5.21: a negative level fills from the right, its text has the minus.
                    const int w = std::max(2, juce::roundToInt(static_cast<float>(b.getWidth()) * std::fabs(l)));
                    const auto fill = l < 0.0f ? b.withLeft(b.getRight() - w) : b.withWidth(w);
                    g.setFont(font);
                    g.setColour(kFg);
                    g.drawText(percent(l), b, juce::Justification::centred, false);
                    g.fillRect(fill);
                    {
                        juce::Graphics::ScopedSaveState s(g);
                        g.reduceClipRegion(fill);
                        g.setColour(kBg);
                        g.drawText(percent(l), b, juce::Justification::centred, false);
                    }
                    g.setColour(kFg);
                    g.drawRect(b, 1);
                }
                else if (!p.isPatched(in) && p.normalLevel(in, static_cast<Out>(o)) > 0.0f)
                {
                    g.drawEllipse(b.toFloat().withSizeKeepingCentre(9.0f, 9.0f), 1.5f);  // normalled: ring
                }
                else if (p.normalLevel(in, static_cast<Out>(o)) > 0.0f)
                {  // S6.27: replaced by cables: dashed ring
                    juce::Path ring, dashed;
                    ring.addEllipse(b.toFloat().withSizeKeepingCentre(11.0f, 11.0f));
                    const float dash[] = {3.0f, 2.2f};
                    juce::PathStrokeType(2.0f).createDashedStroke(dashed, ring, dash, 2);
                    g.fillPath(dashed);
                }
                else if (!canConnect(in, static_cast<Out>(o)))
                {  // S7.6: other domain
                    const auto rr = b.toFloat().reduced(4.0f);
                    g.drawLine(rr.getX(), rr.getBottom(), rr.getRight(), rr.getY(), 1.0f);
                }
            }
        }
    }

    // Grid: thin lines, thicker between modules (groups); the labels' lines go through to their outer edge.
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(lw - 1, 0, sw + 2, bottom + hh);
        for (int o = 0; o <= nc; ++o)
        {
            const int x = o < nc ? laneX(o) : lw + columnStart.back() - scrollX;
            const bool edge = o == 0 || o == nc || laneGroup(o, false) != laneGroup(o - 1, false);
            g.fillRect(x - (edge ? 1 : 0), edge ? 0 : hh, edge ? 2 : 1, edge ? bottom + hh : sh);
        }
    }
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(0, hh - 1, right + lw, sh + 2);
        for (int i = 0; i <= nr; ++i)
        {
            const int y = i < nr ? laneY(i) : hh + rowStart.back() - scrollY;
            const bool edge = i == 0 || i == nr || laneGroup(i, true) != laneGroup(i - 1, true);
            g.fillRect(edge ? 0 : lw, y - (edge ? 1 : 0), edge ? right + lw : sw, edge ? 2 : 1);
        }
    }
    g.fillRect(lw - 1, bottom - 1, sw + 2, 2);  // the view's edges (scrolled: the grid goes on)
    g.fillRect(right - 1, hh - 1, 2, sh + 2);
    g.fillRect(lw - 1, hh - 1, sw + 2, 2);

    if (focused && cursorRow >= 0 && cursorColumn >= 0)
    {  // cell cursor (also while the slider has focus)
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(lw - 3, hh - 3, sw + 6, sh + 6);
        g.drawRect(cellBounds(cursor).expanded(1), 3);
    }
}

void MatrixView::mouseMove(const juce::MouseEvent& e)
{
    const int r = rowAt(e.getPosition()), c = columnAt(e.getPosition());
    if (r != hoverRow || c != hoverColumn)
    {
        hoverRow = r;
        hoverColumn = c;
        repaint();
    }
}

void MatrixView::mouseExit(const juce::MouseEvent&)
{
    if (hoverRow >= 0 || hoverColumn >= 0)
    {
        hoverRow = hoverColumn = -1;
        repaint();
    }
}

void MatrixView::mouseDown(const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    dragCell = cellAt(e.getPosition());
    if (!dragCell)
    {  // S6.48: a collapsed band expands; right-click: the label menu
        const auto p = e.getPosition();
        const int r = rowAt(p), c = columnAt(p);
        const bool rowBand = r >= 0 && rowLanes[static_cast<std::size_t>(r)].band() && (inRowLabel(p) || c >= 0);
        const bool columnBand =
            c >= 0 && columnLanes[static_cast<std::size_t>(c)].band() && (inColumnLabel(p) || r >= 0);
        if (e.mods.isPopupMenu())
        {
            if (groupsCollapse && (r >= 0 || c >= 0))
            {
                showLabelMenu(inRowLabel(p) || rowBand ? r : -1, inColumnLabel(p) || columnBand ? c : -1);
            }
            return;
        }
        if (rowBand)
        {
            expand(rowLanes[static_cast<std::size_t>(r)].group);
            return;
        }
        if (columnBand)
        {
            expand(columnLanes[static_cast<std::size_t>(c)].group);
            return;
        }
    }
    if (!dragCell && !e.mods.isPopupMenu())
    {  // a row or column label: pin / release its band
        const auto p = e.getPosition();
        if (inRowLabel(p) && rowAt(p) >= 0)
        {
            pinnedRow = pinnedRow == rowAt(p) ? -1 : rowAt(p);
        }
        else if (inColumnLabel(p) && columnAt(p) >= 0)
        {
            pinnedColumn = pinnedColumn == columnAt(p) ? -1 : columnAt(p);
        }
        repaint();
        return;
    }
    dragged = false;
    if (dragCell)
    {
        cursor = *dragCell;
        dragStartLevel = level(*dragCell);
        syncSlider();
        repaint();
    }
    if (dragCell && e.mods.isPopupMenu())
    {  // right-click: the cell menu, no drag
        const auto c = *dragCell;
        dragCell.reset();
        showCellMenu(c);
    }
}

void MatrixView::mouseDrag(const juce::MouseEvent& e)
{
    mouse = e.getPosition();
    if (!dragCell || isGate(dragCell->input))
    {
        return;
    }
    if (!dragged && std::abs(e.getDistanceFromDragStartY()) < 3)
    {
        return;
    }
    dragged = true;
    // 1 % per 1.5 pixels; up = more.
    set(*dragCell, dragStartLevel - static_cast<float>(e.getDistanceFromDragStartY()) / 150.0f);
}

// Phase 17f (user 2026-11-21): a click selects; only an empty cell gets a cable (100 %, a gate "on").
void MatrixView::mouseUp(const juce::MouseEvent& e)
{
    if (dragCell && !dragged && e.getNumberOfClicks() == 1 &&
        cellAt(e.getPosition()) == std::optional<Cell>(*dragCell) && !has(*dragCell))
    {
        set(*dragCell, 1.0f);
        if (has(*dragCell))
        {
            justMade = *dragCell;
            justMadeAt = juce::Time::getMillisecondCounter();
        }
    }
    dragCell.reset();
}

// Double-click removes a cable, except the one the first click of this double-click just made.
void MatrixView::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto c = cellAt(e.getPosition());
    if (!c || e.mods.isPopupMenu())
    {
        return;
    }
    const bool fresh = justMade == c && juce::Time::getMillisecondCounter() - justMadeAt <=
                                            static_cast<juce::uint32>(juce::MouseEvent::getDoubleClickTimeout()) + 200;
    justMade.reset();
    if (!fresh)
    {
        remove(*c);
    }
}

// The cell menu (right-click, Shift+F10): only what is possible here (S6.2).
void MatrixView::showCellMenu(Cell c)
{
    const auto in = static_cast<lmw::dsp::In>(c.input);
    if (!lmw::dsp::canConnect(in, static_cast<lmw::dsp::Out>(c.output)))
    {
        return;
    }
    const float l = level(c);
    const bool cabled = has(c);
    const bool full = !cabled && patch().pinCount(in) >= lmw::dsp::Patch::maxPins;
    juce::PopupMenu menu;
    menu.addSectionHeader(name(lmw::dsp::outputNames[static_cast<std::size_t>(c.output)]) + " " +
                          juce::String::fromUTF8("\xe2\x86\x92") + " " +
                          name(lmw::dsp::inputNames[static_cast<std::size_t>(c.input)]));
    if (isGate(c.input))
    {
        if (!cabled && !full)
        {
            menu.addItem(2, "On");
        }
    }
    else if (!full)
    {
        if (!cabled || l != 1.0f)
        {
            menu.addItem(2, "100 %");
        }
        if (lmw::dsp::bipolar(in) && (!cabled || l != -1.0f))
        {
            menu.addItem(5, "-100 % (inverted)");  // Spec S5.21
        }
        menu.addItem(3, "Type level...");
    }
    if (cabled)
    {
        menu.addItem(1, isGate(c.input) ? "Off (remove cable)" : "Remove cable");
    }
    if (full)
    {
        menu.addItem(4, "Input full (4 cables)", false);
    }
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(cellBounds(c))),
        [safe = juce::Component::SafePointer<MatrixView>(this), c](int result)
        {
            if (safe == nullptr)
            {
                return;
            }
            safe->grabKeyboardFocus();  // computer keys keep playing (S3.2)
            if (result == 1)
            {
                safe->remove(c);
            }
            else if (result == 2)
            {
                safe->set(c, 1.0f);
            }
            else if (result == 5)
            {
                safe->set(c, -1.0f);
            }
            else if (result == 3)
            {
                safe->typeLevel(c);
            }
        });
}

void MatrixView::typeLevel(Cell c)
{
    auto* w = new juce::AlertWindow("Cable level",
                                    name(lmw::dsp::outputNames[static_cast<std::size_t>(c.output)]) + " " +
                                        juce::String::fromUTF8("\xe2\x86\x92") + " " +
                                        name(lmw::dsp::inputNames[static_cast<std::size_t>(c.input)]) +
                                        (lmw::dsp::bipolar(static_cast<lmw::dsp::In>(c.input))
                                             ? juce::String("\nLevel in percent, -100 to 100 (below 0: inverted):")
                                             : juce::String("\nLevel in percent, 0 to 100:")),
                                    juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("level", juce::String(juce::roundToInt(level(c) * 100.0f)));
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true,
                       juce::ModalCallbackFunction::create(
                           [safe = juce::Component::SafePointer<MatrixView>(this), w, c](int result)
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
                               safe->set(c, static_cast<float>(text.getDoubleValue()) / 100.0f);
                           }),
                       true);
    if (auto* field = w->getTextEditor("level"))
    {
        field->grabKeyboardFocus();
        field->selectAll();
    }  // type at once
}

bool MatrixView::keyPressed(const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown())
    {
        return false;
    }
    auto move = [this](int di, int dout)
    {  // S6.48: over the ports, past the bands; kept in view
        const auto step = [](const std::vector<lmw::ui::matrix::Lane>& ls, int from, int d)
        {
            int k = from;
            do
            {
                k += d;
            } while (k >= 0 && k < static_cast<int>(ls.size()) && ls[static_cast<std::size_t>(k)].band());
            return k >= 0 && k < static_cast<int>(ls.size()) ? ls[static_cast<std::size_t>(k)].port : -1;
        };
        if (di != 0)
        {
            if (const int in = step(rowLanes, rowOf(cursor.input), di); in >= 0)
            {
                cursor.input = in;
            }
        }
        if (dout != 0)
        {
            if (const int out = step(columnLanes, columnOf(cursor.output), dout); out >= 0)
            {
                cursor.output = out;
            }
        }
        showCursor();
        syncSlider();
        repaint();
        return true;
    };
    if (code == juce::KeyPress::F10Key && mods.isShiftDown())
    {
        showCellMenu(cursor);
        return true;
    }
    if (code == juce::KeyPress::upKey)
    {
        return move(-1, 0);
    }
    if (code == juce::KeyPress::downKey)
    {
        return move(1, 0);
    }
    if (code == juce::KeyPress::leftKey)
    {
        return move(0, -1);
    }
    if (code == juce::KeyPress::rightKey)
    {
        return move(0, 1);
    }
    if (code == juce::KeyPress::spaceKey || code == juce::KeyPress::returnKey)
    {
        if (has(cursor))
        {
            remove(cursor);
        }
        else
        {
            set(cursor, 1.0f);
        }
        return true;
    }
    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey || code == juce::KeyPress::endKey)
    {
        remove(cursor);
        return true;
    }
    if (code == juce::KeyPress::homeKey)
    {
        set(cursor, 1.0f);
        return true;
    }
    const float unit = isGate(cursor.input) ? 1.0f : 0.0f;  // gates: any step toggles fully
    if (code == juce::KeyPress::pageUpKey)
    {
        set(cursor, level(cursor) + std::max(unit, 0.01f));
        return true;
    }
    if (code == juce::KeyPress::pageDownKey)
    {
        set(cursor, level(cursor) - std::max(unit, 0.01f));
        return true;
    }
    const auto c = key.getTextCharacter();  // '+' needs Shift on many layouts
    if (c == '+' || c == '=' || c == '-' || c == '_')
    {
        const float sign = (c == '+' || c == '=') ? 1.0f : -1.0f;
        set(cursor, level(cursor) + sign * std::max(unit, 0.1f));
        return true;
    }
    return false;  // QWERTY note keys: handled by the editor
}

juce::String MatrixView::getTooltip()
{
    const auto mp = getMouseXYRelative();
    const auto c = cellAt(mp);
    if (!c)
    {
        const int r = rowAt(mp), col = columnAt(mp);
        const juce::String menu =
            groupsCollapse ? "\nRight-click: collapse this group, expand all, collapse unused." : "";
        const auto bandTip = [&](const std::string& grp)
        {
            return juce::String(grp) + ": collapsed (no cable; S6.48).\nClick: expand. Right-click: menu.";
        };
        if (r >= 0 && rowLanes[static_cast<std::size_t>(r)].band() && (inRowLabel(mp) || col >= 0))
        {
            return bandTip(rowLanes[static_cast<std::size_t>(r)].group);
        }
        if (col >= 0 && columnLanes[static_cast<std::size_t>(col)].band() && (inColumnLabel(mp) || r >= 0))
        {
            return bandTip(columnLanes[static_cast<std::size_t>(col)].group);
        }
        if (inRowLabel(mp) && r >= 0)
        {
            return name(lmw::dsp::inputNames[static_cast<std::size_t>(rowLanes[static_cast<std::size_t>(r)].port)]) +
                   "\nClick: keep this row highlighted (click again to release)." + menu;
        }
        if (inColumnLabel(mp) && col >= 0)
        {
            return name(lmw::dsp::outputNames[static_cast<std::size_t>(
                       columnLanes[static_cast<std::size_t>(col)].port)]) +
                   "\nClick: keep this column highlighted (click again to release)." + menu;
        }
        return {};
    }
    const auto in = static_cast<lmw::dsp::In>(c->input);
    const auto out = static_cast<lmw::dsp::Out>(c->output);
    const auto& p = patch();
    const juce::String link = name(lmw::dsp::outputNames[static_cast<std::size_t>(c->output)]) + " " +
                              juce::String::fromUTF8("\xe2\x86\x92") + " " +
                              name(lmw::dsp::inputNames[static_cast<std::size_t>(c->input)]);
    const float l = p.level(in, out);
    juce::String state;
    if (!lmw::dsp::canConnect(in, out))  // Spec S7.6
    {
        return link +
               ": not possible (effect sockets connect only to effect sockets, synth sockets only to synth sockets)";
    }
    const bool cabled = p.hasPin(in, out);
    if (cabled)
    {
        state = "cable at " + percent(l) + (l < 0.0f ? " (inverted)" : "");
    }
    else if (const float n = p.isPatched(in) ? 0.0f : p.normalLevel(in, out); n > 0.0f)
    {
        state =
            "normalled" + (n < 1.0f ? " at " + percent(n) : juce::String()) + " (used while this input has no cables)";
    }
    else if (p.normalLevel(in, out) > 0.0f)  // Spec S6.27
    {
        return link + ": normal connection, replaced by the cables on this input." +
               (p.pinCount(in) >= lmw::dsp::Patch::maxPins
                    ? juce::String("\nThis input already has 4 cables.")
                    : juce::String("\nClick: keep it as a cable at 100 %. Right-click: menu."));
    }
    else
    {
        state = "no cable";
    }
    juce::String how = isGate(c->input)
                           ? (cabled ? "Double-click: off. Right-click: menu." : "Click: on. Right-click: menu.")
                           : (cabled ? "Click: select (the slider shows the level). Drag up/down: level" +
                                           juce::String(lmw::dsp::bipolar(in) ? " (below 0: inverted)" : "") +
                                           ". Double-click: remove. Right-click: menu."
                                     : "Click: cable at 100 %. Drag up/down: level. Right-click: menu.");
    if (!cabled && p.pinCount(in) >= lmw::dsp::Patch::maxPins)
    {
        how = "This input already has 4 cables.";
    }
    return link + ": " + state + "\n" + how;
}

// Spec S6.48 (D a): right-click on a row or column label (or a band): Collapse <group> (not while it has a cable),
// Expand <group>, Expand all, Collapse unused.
void MatrixView::showLabelMenu(int rowLane, int columnLane)
{
    const std::string grp = rowLane >= 0 ? laneGroup(rowLane, true) : laneGroup(columnLane, false);
    if (grp.empty())
    {
        return;
    }
    const bool isBand = collapsed.count(grp) != 0;
    const bool cabled = groupHasCable(grp, true) || groupHasCable(grp, false);
    juce::PopupMenu menu;
    menu.addSectionHeader(juce::String(grp));
    if (isBand)
    {
        menu.addItem(1, "Expand " + juce::String(grp));
    }
    else
    {
        menu.addItem(2, "Collapse " + juce::String(grp) + (cabled ? " (has a cable)" : ""), !cabled);
    }
    menu.addSeparator();
    menu.addItem(3, "Expand all", !collapsed.empty());
    menu.addItem(4, "Collapse unused", !unusedGroups().empty());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(),
                       [safe = juce::Component::SafePointer<MatrixView>(this), grp](int result)
                       {
                           if (safe == nullptr)
                           {
                               return;
                           }
                           safe->grabKeyboardFocus();
                           if (result == 1)
                           {
                               safe->expand(grp);
                           }
                           else if (result == 2)
                           {
                               safe->collapse(grp);
                           }
                           else if (result == 3)
                           {
                               safe->expandAll();
                           }
                           else if (result == 4)
                           {
                               safe->collapseUnused();
                           }
                       });
}
