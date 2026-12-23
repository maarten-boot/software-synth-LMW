// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.7: the schematic view — geometry and connections, pure C++ (no JUCE) so it can be tested.
// Phase 12b: editable like the Synth tab (dragging cables between ports; CableEdit.h).
// Phase 12c: movable blocks — a Layout holds each block's position; saved with the state and patch files.
// Every module is a block on a fixed canvas (units, scaled to the window by the view), signal flowing
// left to right: inputs on a block's left edge, outputs on its right edge (a triangle's output at its tip).
// Connections come from the patch: an input's cables (pins with levels, S5.14), or its normalled source
// while it has none.
#pragma once
#include "dsp/Patch.h"
#include "ui/ParamText.h"
#include "ui/Theme.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lmw::ui::schematic
{

using lmw::dsp::In;
using lmw::dsp::Out;

// VCO, VCF, VCA, LFO, MIX: triangles pointing right; ENV: ADSR curve in a rectangle; KEYS: a small
// keyboard; NOISE: a noise trace in a rectangle; OUT: a circle with an arrow leaving it to the right.
// Effects (S6.31): the EFFECTS block on the synth page, a rectangle naming the effects order with the line-out arrow.
enum class Shape : std::uint8_t
{
    Triangle,
    Adsr,
    Keys,
    Noise,
    Out,
    Effects,
    Box,
    Steps
};  // Box: SCOPE (S6.32); Steps: S5.49
// Spec S6.31 (Phase 54): the synth blocks are drawn on the Schematic tab, the effects (SYNTH … MAIN) on the
// Effects tab's Schematic. One layout holds both pages; a block only meets blocks of its own page.
enum class Page : std::uint8_t
{
    Synth,
    Effects
};

struct Point
{
    float x = 0, y = 0;
};

struct Rect
{
    float x = 0, y = 0, w = 0, h = 0;

    float right() const noexcept
    {
        return x + w;
    }

    float bottom() const noexcept
    {
        return y + h;
    }

    bool contains(Point p) const noexcept
    {
        return p.x >= x && p.x <= right() && p.y >= y && p.y <= bottom();
    }

    bool intersects(const Rect& o) const noexcept
    {
        return x < o.right() && o.x < right() && y < o.bottom() && o.y < bottom();
    }
};

struct Block
{
    std::string_view name;  // shown above the block
    Shape shape;
    Rect box;                  // canvas units
    std::vector<In> inputs;    // top to bottom on the left edge
    std::vector<Out> outputs;  // top to bottom on the right edge
    Page page = Page::Synth;   // Spec S6.31

    theme::Unit unit() const noexcept
    {
        return theme::unitOf(name);
    }
};

// The synth page (4 below for the legend): 188 x 80 since S5.53 (ENV 3, ENV 4, VCA 2 below); 188 x 70 since S6.31
// (EFFECTS after OUT, the effects row gone); 168 x 84 with the effects row at the bottom (2026-11-26), 72 before.
inline constexpr float canvasWidth = 188.0f, canvasHeight = 80.0f;
// Spec S6.31: the effects page (one row, room below it for cables that sag under the row, then the legend; as wide as
// the legend).
inline constexpr float fxCanvasWidth = 172.0f, fxCanvasHeight = 30.0f;

inline constexpr Point canvasSize(Page p) noexcept
{
    return p == Page::Effects ? Point{fxCanvasWidth, fxCanvasHeight} : Point{canvasWidth, canvasHeight};
}

// Spec S6.22 (39b, user 2026-11-26: "allow elements to use the complete page"): blocks may be placed anywhere on the
// page the view shows (at least the canvas above); stored layouts are accepted up to this size.
inline constexpr float maxPageWidth = 1000.0f,
                       maxPageHeight = 500.0f;  // 152 before the effects (S7.6), 136 before FORMANT (S5.16)

// Names are drawn inside the symbols (user 2026-11-13), so a block needs no room above it.

// Spec S6.35: the Synth tab panel a block opens (its title); empty for blocks without one (EFFECTS, the effects page).
inline std::string panelOfBlock(std::string_view block)
{
    if (block == "MIX")
    {
        return "MIXER";
    }
    if (block == "ENV 1")
    {
        return "ENV 1 \xe2\x86\x92 VCA";
    }
    if (block == "ENV 2")
    {
        return "ENV 2 \xe2\x86\x92 VCF";
    }
    for (const auto* name : {"KEYS",    "LFO 1", "LFO 2", "VCO 1", "VCO 2",     "VCO 3",    "NOISE",  "VCF 1", "VCF 2",
                             "FORMANT", "MIX 2", "VCA",   "OUT",   "MVCA 1",    "MVCA 2",   "MVCA 3", "VCA 2", "ENV 3",
                             "ENV 4",   "SCOPE", "SEQ",   "SEQ 2", "RESONATOR", "ADDITIVE", "FM 6"})
    {
        if (block == name)
        {
            return std::string(block);
        }
    }
    return {};
}

inline const std::vector<Block>& blocks()
{
    static const std::vector<Block> b{
        {"LFO 1",
         Shape::Triangle,
         {2, 5, 10, 12},
         {In::Lfo1Rate, In::Lfo1Shape},
         {Out::Lfo1}},  // rate: S5.19, shape: S5.28
        {"KEYS",
         Shape::Keys,
         {2, 23, 12, 11},
         {},
         {Out::KeysPitch, Out::KeysGate, Out::KeysVel, Out::KeysMod}},  // mod: S6.24
        // VCO 1-3: 12 x 14 like the VCFs since S5.20 (three inputs: pitch, fm, pm); 11 x 10 before
        {"VCO 1",
         Shape::Triangle,
         {26, 1, 12, 16},
         {In::Vco1Pitch, In::Vco1Fm, In::Vco1Pm, In::Vco1Shape, In::Vco1Index},
         {Out::Vco1}},
        {"VCO 2",
         Shape::Triangle,
         {26, 18, 12, 16},
         {In::Vco2Pitch, In::Vco2Fm, In::Vco2Pm, In::Vco2Shape, In::Vco2Index},
         {Out::Vco2}},
        {"VCO 3",
         Shape::Triangle,
         {26, 35, 12, 16},
         {In::Vco3Pitch, In::Vco3Fm, In::Vco3Pm, In::Vco3Shape, In::Vco3Index},
         {Out::Vco3}},
        {"NOISE", Shape::Noise, {26, 54, 11, 8}, {}, {Out::Noise, Out::Rand}},
        {"MIX", Shape::Triangle, {48, 14, 12, 26}, {In::MixIn1, In::MixIn2, In::MixIn3, In::MixIn4}, {Out::Mix}},
        {"VCF 1", Shape::Triangle, {68, 20, 12, 14}, {In::Vcf1In, In::Vcf1Cutoff, In::Vcf1Res}, {Out::Vcf1}},
        {"VCF 2", Shape::Triangle, {86, 20, 12, 14}, {In::Vcf2In, In::Vcf2Cutoff, In::Vcf2Res}, {Out::Vcf2}},
        {"FORMANT",
         Shape::Triangle,
         {104, 20, 12, 14},
         {In::FormantIn, In::FormantVowel, In::FormantRes},
         {Out::Formant}},  // S5.16, S5.29
        {"MIX 2",
         Shape::Triangle,
         {121, 19, 10, 16},
         {In::Mix2In1, In::Mix2In2, In::Mix2In3, In::Mix2In4},
         {Out::Mix2}},  // S5.26, S5.40
        {"VCA", Shape::Triangle, {136, 20, 12, 14}, {In::VcaIn, In::VcaCv, In::VcaMod, In::VcaVel}, {Out::Vca}},
        {"OUT",
         Shape::Triangle,
         {154, 22, 10, 10},
         {In::OutIn, In::OutPan},
         {Out::OutOut}},                                         // S7.6: feeds the effects; S5.25: pan
        {"EFFECTS", Shape::Effects, {168, 20, 16, 14}, {}, {}},  // S6.31: the effects in their order, to MAIN
        {"ENV 1", Shape::Adsr, {50, 59, 12, 8}, {In::Env1Gate}, {Out::Env1}},
        {"ENV 2", Shape::Adsr, {50, 41, 12, 8}, {In::Env2Gate}, {Out::Env2}},
        {"LFO 2", Shape::Triangle, {110, 49, 10, 12}, {In::Lfo2Rate, In::Lfo2Shape}, {Out::Lfo2}},
        // Spec S5.32: the mini VCAs, in the left column under KEYS.
        {"MVCA 1", Shape::Triangle, {2, 37, 10, 9}, {In::Mvca1In, In::Mvca1Cv}, {Out::Mvca1}},
        {"MVCA 2", Shape::Triangle, {2, 47, 10, 9}, {In::Mvca2In, In::Mvca2Cv}, {Out::Mvca2}},
        {"MVCA 3", Shape::Triangle, {2, 57, 10, 9}, {In::Mvca3In, In::Mvca3Cv}, {Out::Mvca3}},
        // Spec S5.53: VCA 2 (S5.54) under FM 6, right of ENV 3 (its CV); the four ENVs one stack (ENV 2, 3, 1, 4)
        {"VCA 2", Shape::Triangle, {86, 65, 12, 11}, {In::Vca2In, In::Vca2Cv, In::Vca2Mod, In::Vca2Vel}, {Out::Vca2}},
        {"ENV 3", Shape::Adsr, {50, 50, 12, 8}, {In::Env3Gate}, {Out::Env3}},
        {"ENV 4", Shape::Adsr, {50, 68, 12, 8}, {In::Env4Gate}, {Out::Env4}},
        {"SCOPE", Shape::Box, {136, 48, 12, 7}, {In::ScopeIn}, {}},  // Spec S6.32: the oscilloscope, one input
        {"SEQ", Shape::Box, {14, 56, 10, 10}, {}, {Out::SeqPitch, Out::SeqGate, Out::SeqAccent}},       // Spec S5.35
        {"SEQ 2", Shape::Box, {14, 42, 10, 10}, {}, {Out::Seq2Pitch, Out::Seq2Gate, Out::Seq2Accent}},  // Spec S5.36
        // Spec S5.49 (Phase 108): STEPS, one block with a box per track (stepsTrackBox), in the free corner bottom
        // right.
        {"STEPS",
         Shape::Steps,
         {155, 36, 30, 27},
         {},
         {Out::Steps1Pitch, Out::Steps1Gate, Out::Steps1Vel, Out::Steps1Cv, Out::Steps2Pitch, Out::Steps2Gate,
          Out::Steps2Vel, Out::Steps2Cv, Out::Steps3Pitch, Out::Steps3Gate, Out::Steps3Vel, Out::Steps3Cv,
          Out::Steps4Pitch, Out::Steps4Gate, Out::Steps4Vel, Out::Steps4Cv}},
        {"RESONATOR", Shape::Triangle, {68, 46, 12, 10}, {In::ResIn}, {Out::Res}},  // Spec S5.38: into MIX 2 in 2
        {"ADDITIVE",
         Shape::Triangle,
         {86, 37, 12, 12},
         {In::AdditivePitch, In::AdditiveFm, In::AdditiveGate, In::AdditiveBright, In::AdditiveMix},
         {Out::Additive}},  // Spec S5.44: into MIX 2 in 3 (I: Bright, Mix)
        {"FM 6",
         Shape::Triangle,
         {86, 52, 12, 12},
         {In::Fm6Pitch, In::Fm6Fm, In::Fm6Gate, In::Fm6Index},
         {Out::Fm6}},  // Spec S5.50: into MIX 2 in 4
        // Spec S7.6: the effects rack; MAIN (what is heard) has the line-out symbol OUT had before. Since S6.31 on
        // the Effects tab's page, from SYNTH (out.out, as the Effects tab's SYNTH panel); before at the bottom of the
        // synth page (y 70, user 2026-11-26; y 40 before that).
        {"SYNTH", Shape::Triangle, {4, 4, 10, 10}, {}, {Out::OutOut}, Page::Effects},
        {"COMB", Shape::Triangle, {28, 4, 12, 10}, {In::CombIn}, {Out::CombOut}, Page::Effects},
        {"ENSEMBLE", Shape::Triangle, {52, 4, 12, 10}, {In::EnsembleIn}, {Out::EnsembleOut}, Page::Effects},  // S7.11
        {"DELAY", Shape::Triangle, {76, 4, 12, 10}, {In::DelayIn}, {Out::DelayOut}, Page::Effects},           // S7.8
        {"REVERB", Shape::Triangle, {100, 4, 12, 10}, {In::ReverbIn}, {Out::ReverbOut}, Page::Effects},
        {"MAIN", Shape::Out, {124, 5, 8, 8}, {In::MainIn}, {}, Page::Effects},
    };
    return b;
}

// Spec S5.49 (Phase 108): track t's box (0 .. 3, two by two) inside the STEPS block at `r`; the name above them.
inline constexpr Rect stepsTrackBox(const Rect& r, int t) noexcept
{
    return {r.x + 1.0f + static_cast<float>(t % 2) * 16.0f, r.y + 3.0f + static_cast<float>(t / 2) * 13.0f, 11.0f,
            10.0f};
}

// A block's id in saved layouts: its name in lower case without spaces ("VCO 1" -> "vco1").
inline std::string blockId(std::string_view name)
{
    std::string id;
    for (char c : name)
    {
        if (c != ' ')
        {
            id += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return id;
}

// Phase 12c: where each block is (its top-left corner, canvas units, on a 1-unit grid). The default is the
// drawing of Phase 12a. A block may be moved anywhere on the page where it does not overlap another block and stays
// clear of the legend at the bottom. The page is the canvas, or larger: the part of the view the Schematic shows
// (S6.22, 39b).
class Layout
{
public:
    Layout()
    {
        for (const auto& b : blocks())
        {
            pos.push_back({b.box.x, b.box.y});
        }
    }

    // Spec S6.31: the page a view shows (page size, extent, selection rectangles); every block keeps its place.
    void setShown(Page p) noexcept
    {
        shown = p;
        setPage(pageW, pageH);
    }

    Page page() const noexcept
    {
        return shown;
    }

    static bool onPage(std::size_t i, Page p)
    {
        return i < blocks().size() && blocks()[i].page == p;
    }

    // Spec S6.33: blocks hidden by Hide unused (not drawn, not hit; their places kept). Not part of the stored text.
    void setHidden(std::vector<bool> h)
    {
        hidden = std::move(h);
    }

    bool isHidden(std::size_t i) const noexcept
    {
        return i < hidden.size() && hidden[i];
    }

    bool anyHidden() const noexcept
    {
        return std::find(hidden.begin(), hidden.end(), true) != hidden.end();
    }

    bool shows(std::size_t i) const noexcept
    {
        return onPage(i, shown) && !isHidden(i);
    }

    // The blocks of page `p` back in their default places (Reset layout on that page).
    void resetPage(Page p)
    {
        for (std::size_t i = 0; i < pos.size(); ++i)
        {
            if (onPage(i, p))
            {
                pos[i] = {blocks()[i].box.x, blocks()[i].box.y};
            }
        }
    }

    // The places of page `p` taken from `o` (the editor merges a page changed in one view into the stored layout).
    void takePage(const Layout& o, Page p)
    {
        for (std::size_t i = 0; i < pos.size(); ++i)
        {
            if (onPage(i, p))
            {
                pos[i] = o.pos[i];
            }
        }
    }

    bool isDefault(Page p) const
    {
        const Layout d;
        for (std::size_t i = 0; i < pos.size(); ++i)
        {
            if (onPage(i, p) &&
                (std::lround(pos[i].x) != std::lround(d.pos[i].x) || std::lround(pos[i].y) != std::lround(d.pos[i].y)))
            {
                return false;
            }
        }
        return true;
    }

    Point position(std::size_t i) const
    {
        return pos[i];
    }

    Rect box(std::size_t i) const
    {
        auto r = blocks()[i].box;
        r.x = pos[i].x;
        r.y = pos[i].y;
        return r;
    }

    // The space a block takes: its box (names are inside; blocks may touch, not overlap).
    static Rect room(const Rect& r) noexcept
    {
        return r;
    }

    // Would block i fit at `p` (snapped to the grid)?
    bool fits(std::size_t i, Point p) const
    {
        p = snap(p);
        Rect r = blocks()[i].box;
        r.x = p.x;
        r.y = p.y;
        if (r.x < 0 || r.right() > pageW || r.y < 0 || r.bottom() > pageH - 4)
        {
            return false;
        }
        for (std::size_t j = 0; j < pos.size(); ++j)
        {
            if (j != i && blocks()[j].page == blocks()[i].page && room(r).intersects(room(box(j))))
            {
                return false;
            }
        }
        return true;
    }

    // Spec S6.23 (Phase 40): a group of blocks moved together by `delta` (whole grid steps). It fits when every
    // block stays on the page, clear of the legend, and off every block outside the group.
    bool fitsGroup(const std::vector<std::size_t>& group, Point delta) const
    {
        delta = snap(delta);
        const auto inGroup = [&](std::size_t j)
        {
            return std::find(group.begin(), group.end(), j) != group.end();
        };
        for (const auto i : group)
        {
            if (i >= pos.size())
            {
                return false;
            }
            Rect r = box(i);
            r.x += delta.x;
            r.y += delta.y;
            if (r.x < 0 || r.right() > pageW || r.y < 0 || r.bottom() > pageH - 4)
            {
                return false;
            }
            for (std::size_t j = 0; j < pos.size(); ++j)
            {
                if (!inGroup(j) && blocks()[j].page == blocks()[i].page && room(r).intersects(room(box(j))))
                {
                    return false;
                }
            }
        }
        return true;
    }

    bool moveGroup(const std::vector<std::size_t>& group, Point delta)
    {
        if (group.empty() || !fitsGroup(group, delta))
        {
            return false;
        }
        delta = snap(delta);
        for (const auto i : group)
        {
            pos[i] = {pos[i].x + delta.x, pos[i].y + delta.y};
        }
        return true;
    }

    // The blocks a selection rectangle (canvas units, any corner order) touches, in block order.
    std::vector<std::size_t> blocksIn(Point a, Point b) const
    {
        const Rect r{std::min(a.x, b.x), std::min(a.y, b.y), std::fabs(b.x - a.x), std::fabs(b.y - a.y)};
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < pos.size(); ++i)
        {
            if (shows(i) && r.intersects(box(i)))
            {
                out.push_back(i);
            }
        }
        return out;
    }

    // S6.22 (39b): the page the blocks may use (canvas units), at least the canvas; and how far the blocks reach.
    void setPage(float w, float h)
    {
        const auto c = canvasSize(shown);
        pageW = std::clamp(w, c.x, maxPageWidth);
        pageH = std::clamp(h, c.y, maxPageHeight);
    }

    float pageWidth() const noexcept
    {
        return pageW;
    }

    float pageHeight() const noexcept
    {
        return pageH;
    }

    Point extent() const
    {
        Point e{0, 0};
        for (std::size_t i = 0; i < pos.size(); ++i)
        {
            if (!onPage(i, shown))
            {
                continue;
            }
            const auto r = box(i);
            e.x = std::max(e.x, r.right());
            e.y = std::max(e.y, r.bottom());
        }
        return e;
    }

    // Moves block i to `p` (snapped) if it fits there.
    bool move(std::size_t i, Point p)
    {
        if (i >= pos.size() || !fits(i, p))
        {
            return false;
        }
        pos[i] = snap(p);
        return true;
    }

    // Spec S7.14: blocks of the same size take each other's places — their places, in reading order (left to
    // right, then top to bottom), go to `order` in its order (the effects after a move on the Effects tab).
    void arrange(const std::vector<std::size_t>& order)
    {
        std::vector<Point> places;
        for (const auto i : order)
        {
            if (i < pos.size())
            {
                places.push_back(pos[i]);
            }
        }
        if (places.size() != order.size())
        {
            return;
        }
        std::sort(places.begin(), places.end(),
                  [](const Point& a, const Point& b)
                  {
                      return a.x != b.x ? a.x < b.x : a.y < b.y;
                  });
        for (std::size_t k = 0; k < order.size(); ++k)
        {
            pos[order[k]] = places[k];
        }
    }

    static std::size_t indexOf(std::string_view name) noexcept
    {  // blocks().size() when there is none
        std::size_t i = 0;
        while (i < blocks().size() && blocks()[i].name != name)
        {
            ++i;
        }
        return i;
    }

    bool isDefault() const
    {
        return *this == Layout();
    }

    bool operator==(const Layout& o) const
    {
        for (std::size_t i = 0; i < pos.size(); ++i)
        {
            if (std::lround(pos[i].x) != std::lround(o.pos[i].x) || std::lround(pos[i].y) != std::lround(o.pos[i].y))
            {
                return false;  // positions are whole grid steps
            }
        }
        return true;
    }

    // Text form, saved with the state and in patch files: "lfo1:2,6;keys:2,23;..." (every block).
    std::string serialize() const
    {
        std::string s;
        for (std::size_t i = 0; i < pos.size(); ++i)
        {
            if (!s.empty())
            {
                s += ';';
            }
            s += blockId(blocks()[i].name) + ':' + std::to_string(static_cast<int>(pos[i].x)) + ',' +
                 std::to_string(static_cast<int>(pos[i].y));
        }
        return s;
    }

    // Reads that text; blocks not named keep their default place. A block added in a later version (FORMANT,
    // S5.16; COMB, REVERB, MAIN, S7.6) that the text does not name, and whose default place is taken, gets the first
    // free place, row by row (a layout saved before it existed). Nothing (use the default) for an unknown block, a
    // malformed entry, or a result where a block does not fit.
    static std::optional<Layout> parse(std::string_view text)
    {
        Layout l;
        l.setPage(maxPageWidth, maxPageHeight);  // S6.22 (39b): a stored layout may use a large page
        std::vector<bool> named(l.pos.size(), false);
        while (!text.empty())
        {
            const auto semi = text.find(';');
            auto item = trim(text.substr(0, semi));
            text = semi == std::string_view::npos ? std::string_view{} : text.substr(semi + 1);
            if (item.empty())
            {
                continue;
            }
            const auto colon = item.find(':'), comma = item.find(',');
            if (colon == std::string_view::npos || comma == std::string_view::npos || comma < colon)
            {
                return std::nullopt;
            }
            const auto id = trim(item.substr(0, colon));
            int x = 0, y = 0;
            if (!number(trim(item.substr(colon + 1, comma - colon - 1)), x) || !number(trim(item.substr(comma + 1)), y))
            {
                return std::nullopt;
            }
            if (id.size() == 6 && id.starts_with("steps") && id[5] >= '1' && id[5] <= '4')
            {
                continue;  // S5.49: STEPS 1-4 before Phase 108
            }
            if (id == "mvca4")
            {
                continue;  // S5.54: only in test versions before 1.20
            }
            std::size_t i = 0;
            while (i < blocks().size() && blockId(blocks()[i].name) != id)
            {
                ++i;
            }
            if (i == blocks().size())
            {
                return std::nullopt;
            }
            l.pos[i] = {static_cast<float>(x), static_cast<float>(y)};
            named[i] = true;
        }
        // Spec S6.31: a layout saved before Phase 54 (no EFFECTS block) placed the effects on the synth page; they
        // go to their defaults on the effects page, the synth blocks keep their places.
        if (const auto fx = indexOf("EFFECTS"); fx < named.size() && !named[fx])
        {
            for (std::size_t i = 0; i < l.pos.size(); ++i)
            {
                if (onPage(i, Page::Effects))
                {
                    l.pos[i] = {blocks()[i].box.x, blocks()[i].box.y};
                    named[i] = false;
                }
            }
        }
        const auto later = [](std::string_view name)
        {  // blocks added after Phase 12c
            return name == "FORMANT" || name == "COMB" || name == "ENSEMBLE" || name == "DELAY" || name == "REVERB" ||
                   name == "MAIN" || name == "MIX 2"                         // S5.26
                   || name == "EFFECTS" || name == "SYNTH"                   // S6.31
                   || name.starts_with("MVCA") || name == "VCA 2"            // S5.32, S5.54
                   || name == "ENV 3" || name == "ENV 4" || name == "SCOPE"  // S6.32
                   || name == "STEPS"                                        // S5.49 (Phase 108)
                   || name == "FM 6";                                        // S5.50
        };
        for (std::size_t i = 0; i < l.pos.size(); ++i)
        {  // the others: inside, not on each other
            if (!named[i] && later(blocks()[i].name))
            {
                continue;
            }
            const Rect r = l.box(i);
            if (r.x < 0 || r.right() > maxPageWidth || r.y < 0 || r.bottom() > maxPageHeight - 4)
            {
                return std::nullopt;
            }
            for (std::size_t j = 0; j < l.pos.size(); ++j)
            {
                if (j != i && blocks()[j].page == blocks()[i].page && (named[j] || !later(blocks()[j].name)) &&
                    r.intersects(l.box(j)))
                {
                    return std::nullopt;
                }
            }
        }
        for (std::size_t i = 0; i < l.pos.size(); ++i)
        {
            if (named[i] || !later(blocks()[i].name) || l.fits(i, l.pos[i]))
            {
                continue;
            }
            bool placed = false;
            const auto c = canvasSize(blocks()[i].page);
            // The free place nearest to its default one (S5.53; the first free one from the top left before).
            const Point home{blocks()[i].box.x, blocks()[i].box.y};
            Point best{};
            float nearest = 1e9f;
            for (int y = 0; y <= static_cast<int>(c.y); ++y)
            {
                for (int x = 0; x <= static_cast<int>(c.x); ++x)
                {
                    const Point p{static_cast<float>(x), static_cast<float>(y)};
                    const float d = (p.x - home.x) * (p.x - home.x) + (p.y - home.y) * (p.y - home.y);
                    if (d < nearest && l.fits(i, p))
                    {
                        nearest = d;
                        best = p;
                    }
                }
            }
            placed = nearest < 1e9f && l.move(i, best);
            if (!placed)
            {  // a full canvas: below every block of its page
                float bottom = 0.0f;
                for (std::size_t j = 0; j < l.pos.size(); ++j)
                {
                    if (j != i && blocks()[j].page == blocks()[i].page)
                    {
                        bottom = std::max(bottom, l.box(j).bottom());
                    }
                }
                if (!l.move(i, {0.0f, bottom}))
                {
                    return std::nullopt;
                }
            }
        }
        return l;
    }

private:
    static Point snap(Point p) noexcept
    {
        return {std::round(p.x), std::round(p.y)};
    }

    static std::string_view trim(std::string_view s) noexcept
    {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
        {
            s.remove_prefix(1);
        }
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        {
            s.remove_suffix(1);
        }
        return s;
    }

    static bool number(std::string_view s, int& v) noexcept
    {
        const auto r = std::from_chars(s.data(), s.data() + s.size(), v);
        return r.ec == std::errc{} && r.ptr == s.data() + s.size() && v >= 0 && v <= 1000;
    }

    std::vector<Point> pos;
    float pageW = canvasWidth, pageH = canvasHeight;
    Page shown = Page::Synth;  // Spec S6.31
    std::vector<bool> hidden;  // Spec S6.33
};

inline const Layout& defaultLayout()
{
    static const Layout l;
    return l;
}

namespace detail
{
inline float slot(const Rect& r, std::size_t k, std::size_t n) noexcept
{
    return r.y + r.h * static_cast<float>(k + 1) / static_cast<float>(n + 1);
}
}

// Where an input / output sits on the canvas.
// Spec S6.31: on the page the layout shows (out.out is OUT's on the synth page, SYNTH's on the effects page).
inline Point inputPoint(In in, const Layout& l = defaultLayout())
{
    const auto& bs = blocks();
    for (std::size_t i = 0; i < bs.size(); ++i)
    {
        if (bs[i].page == l.page())
        {
            for (std::size_t k = 0; k < bs[i].inputs.size(); ++k)
            {
                if (bs[i].inputs[k] == in)
                {
                    const auto r = l.box(i);
                    return {r.x, detail::slot(r, k, bs[i].inputs.size())};
                }
            }
        }
    }
    return {};
}

inline Point outputPoint(Out out, const Layout& l = defaultLayout())
{
    const auto& bs = blocks();
    for (std::size_t i = 0; i < bs.size(); ++i)
    {
        if (bs[i].page == l.page())
        {
            for (std::size_t k = 0; k < bs[i].outputs.size(); ++k)
            {
                if (bs[i].outputs[k] == out)
                {
                    const auto r = l.box(i);
                    if (bs[i].shape == Shape::Triangle)
                    {
                        return {r.right(), r.y + r.h / 2};  // the tip
                    }
                    if (bs[i].shape == Shape::Steps)
                    {  // S5.49: on its track's box
                        const auto t = stepsTrackBox(r, static_cast<int>(k) / lmw::dsp::stepsOutputs);
                        return {t.right(), detail::slot(t, k % lmw::dsp::stepsOutputs, lmw::dsp::stepsOutputs)};
                    }
                    return {r.right(), detail::slot(r, k, bs[i].outputs.size())};
                }
            }
        }
    }
    return {};
}

// The block under a canvas point.
inline std::optional<std::size_t> blockAt(Point p, const Layout& l = defaultLayout())
{
    for (std::size_t i = 0; i < blocks().size(); ++i)
    {
        if (l.shows(i) && l.box(i).contains(p))
        {
            return i;  // S6.33: not a hidden block
        }
    }
    return std::nullopt;
}

// Spec S5.49 (Phase 108): the STEPS track under a canvas point: the box it is in, else the nearest quarter of the
// block.
inline int stepsTrackAt(Point p, const Rect& block) noexcept
{
    return (p.x >= block.x + block.w / 2 ? 1 : 0) + (p.y >= block.y + 14.5f ? 2 : 0);
}

// Short port label shown next to the port ("vcf1.cutoff" -> "cutoff", "keys.gate" -> "gate").
// Spec S6.31: whether a port is drawn on page `p`.
inline bool onPage(In in, Page p)
{
    for (const auto& b : blocks())
    {
        if (b.page == p && std::find(b.inputs.begin(), b.inputs.end(), in) != b.inputs.end())
        {
            return true;
        }
    }
    return false;
}

inline bool onPage(Out out, Page p)
{
    for (const auto& b : blocks())
    {
        if (b.page == p && std::find(b.outputs.begin(), b.outputs.end(), out) != b.outputs.end())
        {
            return true;
        }
    }
    return false;
}

// Spec S6.33: whether a port is drawn in this layout: on its page and its block not hidden.
inline bool portShown(In in, const Layout& l)
{
    const auto& bs = blocks();
    for (std::size_t i = 0; i < bs.size(); ++i)
    {
        if (l.shows(i) && std::find(bs[i].inputs.begin(), bs[i].inputs.end(), in) != bs[i].inputs.end())
        {
            return true;
        }
    }
    return false;
}

inline bool portShown(Out out, const Layout& l)
{
    const auto& bs = blocks();
    for (std::size_t i = 0; i < bs.size(); ++i)
    {
        if (l.shows(i) && std::find(bs[i].outputs.begin(), bs[i].outputs.end(), out) != bs[i].outputs.end())
        {
            return true;
        }
    }
    return false;
}

inline std::string_view portLabel(std::string_view name) noexcept
{
    return name.substr(name.find('.') + 1);
}

struct Connection
{
    Out from;
    In to;
    float level = 1.0f;
    bool normalled = false;  // drawn dashed
};

// Every connection the patch makes: cables (pins) of patched inputs, normalled sources of the others.
inline std::vector<Connection> connections(const lmw::dsp::Patch& p)
{
    std::vector<Connection> c;
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {
        const auto in = static_cast<In>(i);
        if (p.isPatched(in))
        {
            for (int k = 0; k < p.pinCount(in); ++k)
            {
                const auto& pin = p.pin(in, k);
                c.push_back({static_cast<Out>(pin.source), in, pin.level, false});
            }
        }
        else
        {  // normalled: 1 source, or 2 at 50 % (parallel VCFs, S5.17)
            const auto ns = p.normals(in);
            for (int k = 0; k < ns.n; ++k)
            {
                c.push_back(
                    {ns.s[static_cast<std::size_t>(k)].source, in, ns.s[static_cast<std::size_t>(k)].level, true});
            }
        }
    }
    return c;
}

// The curve of a connection: a cubic Bezier leaving the output to the right and entering the input from
// the left (also for feedback, which loops back); returns the four control points.
// (Phase 54 let long same-row cables sag below the row; user 2026-11-29: "the drooping long cables on the schematic
// view are not a good idea, make them straight (bezier curve) again".)
inline std::array<Point, 4> curve(Point a, Point b) noexcept
{
    const float d = std::max(6.0f, std::abs(b.x - a.x) * 0.45f);
    return {{a, {a.x + d, a.y}, {b.x - d, b.y}, b}};
}

inline Point curveAt(const std::array<Point, 4>& c, float t) noexcept
{
    const float u = 1 - t;
    const float w0 = u * u * u, w1 = 3 * u * u * t, w2 = 3 * u * t * t, w3 = t * t * t;
    return {w0 * c[0].x + w1 * c[1].x + w2 * c[2].x + w3 * c[3].x,
            w0 * c[0].y + w1 * c[1].y + w2 * c[2].y + w3 * c[3].y};
}

inline std::string percent(float level)
{
    return std::to_string(static_cast<int>(std::lround(level * 100.0f))) + " %";
}

// Hover text for an input: its sources in signal-flow order (source on the left, S6.1).
inline std::string describeInput(const lmw::dsp::Patch& p, In in)
{
    const std::string name(lmw::dsp::inputNames[static_cast<std::size_t>(in)]);
    if (!p.isPatched(in))
    {
        const auto ns = p.normals(in);
        if (ns.n == 0)
        {
            return name + ": not connected";
        }
        std::string s;
        for (int k = 0; k < ns.n; ++k)
        {
            const auto& x = ns.s[static_cast<std::size_t>(k)];
            if (k > 0)
            {
                s += " + ";
            }
            s += lmw::dsp::outputNames[static_cast<std::size_t>(x.source)];
            if (x.level < 1.0f)
            {
                s += " (" + percent(x.level) + ")";
            }
        }
        return s + " → " + name + (ns.n > 1 ? " (normalled, summed)" : " (normalled)");
    }
    std::string s;
    for (int k = 0; k < p.pinCount(in); ++k)
    {
        const auto& pin = p.pin(in, k);
        if (k > 0)
        {
            s += " + ";
        }
        s += lmw::dsp::outputNames[static_cast<std::size_t>(pin.source)];
        if (pin.level != 1.0f)
        {
            s += " (" + percent(pin.level) + ")";  // S5.21: signed
        }
    }
    const auto replaced = lmw::dsp::replacedNote(p, in);  // Spec S6.27
    return s + " → " + name + (p.pinCount(in) > 1 ? " (cables, summed)" : " (cable)") +
           (replaced.empty() ? "" : "\n" + replaced);
}

// Hover text for an output: what it feeds.
inline std::string describeOutput(const lmw::dsp::Patch& p, Out out)
{
    std::string s(lmw::dsp::outputNames[static_cast<std::size_t>(out)]);
    std::string fed;
    for (const auto& c : connections(p))
    {
        if (c.from == out)
        {
            if (!fed.empty())
            {
                fed += ", ";
            }
            fed += lmw::dsp::inputNames[static_cast<std::size_t>(c.to)];
            if (c.normalled)
            {
                fed += " (normalled)";
            }
            else if (c.level != 1.0f)
            {
                fed += " (" + percent(c.level) + ")";
            }
        }
    }
    return s + " → " + (fed.empty() ? std::string("nothing") : fed);
}

// Internal links (set by a fader, not by a socket): drawn thin and dotted with an arrow into the module
// body. Key tracking keys.pitch -> VCF N only while its Key fader is above 0 (velocity -> VCA was one until
// S5.22 made it the normalled input vca.vel). The mod wheel has no block; the VCO hover text names it.
struct InternalLink
{
    Out from;
    std::string_view block;  // target block name
    std::string label;       // shown at the arrow ("key 50 %", "velocity")
};

inline std::optional<std::size_t> findBlock(std::string_view name)
{
    for (std::size_t i = 0; i < blocks().size(); ++i)
    {
        if (blocks()[i].name == name)
        {
            return i;
        }
    }
    return std::nullopt;
}

// Spec S6.36: what the sequencers play into, while they play: per SEQ / SEQ 2 0 = nothing, else its Target + 1
// (1 Main, 2 Layer, 3 Both); chain: SEQ 2 chained to SEQ (it then plays by SEQ's Target, so seq2 stays 0).
struct SeqLinks
{
    int seq = 0, seq2 = 0;
    bool chain = false;
    bool operator==(const SeqLinks&) const = default;
};

inline constexpr std::string_view kLayerStub =
    "\xe2\x86\x92 LAYER";  // a link with no block (LAYER, Synth 2, is on the Sound routing page):
                           // its label inside the source block (stubPoint)

inline std::vector<InternalLink> internalLinks(float vcf1Key, float vcf2Key, const SeqLinks& seq = {})
{
    std::vector<InternalLink> l;
    if (vcf1Key > 0.0f)
    {
        l.push_back({Out::KeysPitch, "VCF 1", "key " + percent(vcf1Key)});
    }
    if (vcf2Key > 0.0f)
    {
        l.push_back({Out::KeysPitch, "VCF 2", "key " + percent(vcf2Key)});
    }
    auto notes = [&](Out from, int target)
    {  // S6.36: notes into the keys (Main) and / or the LAYER
        if (target == 1 || target == 3)
        {
            l.push_back({from, "KEYS", "notes"});
        }
        if (target == 2 || target == 3)
        {
            l.push_back({from, "", std::string(kLayerStub)});
        }
    };
    notes(Out::SeqPitch, seq.seq);
    notes(Out::Seq2Pitch, seq.seq2);
    if (seq.chain)
    {
        l.push_back({Out::Seq2Pitch, "SEQ", "chain"});
    }
    return l;
}

// Where an internal link enters its block: from below, at a third of the block's width (for a triangle,
// on its lower edge there). Spec S6.36: from the top when the source lies above the whole block (fromAbove).
inline bool fromAbove(Point a, std::size_t block, const Layout& l = defaultLayout())
{
    return a.y < l.box(block).y;
}

inline Point internalTarget(std::size_t block, const Layout& l = defaultLayout(), bool above = false)
{
    const auto r = l.box(block);
    const float x = r.x + r.w * 0.3f;
    const bool tri = blocks()[block].shape == Shape::Triangle;
    if (above)
    {
        return {x, tri ? r.y + r.h * 0.5f * 0.3f : r.y};
    }
    return {x, tri ? r.bottom() - r.h * 0.5f * 0.3f : r.bottom()};
}

// The curve of an internal link: leaves the output to the right, enters the block from below (or from above).
inline std::array<Point, 4> internalCurve(Point a, Point t, bool above = false) noexcept
{
    const float d = std::max(6.0f, std::abs(t.x - a.x) * 0.4f);
    const float e = std::max(8.0f, std::abs(t.y - a.y) * 0.6f);
    return {{a, {a.x + d, a.y}, {t.x, above ? t.y - e : t.y + e}, t}};
}

// Spec S5.24 (user 2026-11-25: show it, and say that OUT is not delayed): LFO Delay notes. `delays` are
// lfo1.delay and lfo2.delay in seconds. The Delay acts where a voice reads the LFO (every per-voice input);
// out.in and the LFO Rate inputs read the shared LFO once, so it is not delayed there.
using LfoDelays = std::array<float, 2>;

inline std::string lfoDelayLabel(float seconds)
{
    return "delay " + lmw::ui::text::time(seconds);
}

inline bool readsSharedLfo(In in) noexcept
{
    return in == In::OutIn || in == In::Lfo1Rate || in == In::Lfo2Rate;
}

// The note for an input fed (normalled or by cable) by an LFO whose Delay is above 0; empty if none.
inline std::string lfoDelayNote(const lmw::dsp::Patch& p, In in, const LfoDelays& delays)
{
    std::string note;
    for (std::size_t k = 0; k < 2; ++k)
    {
        const Out lfo = k == 0 ? Out::Lfo1 : Out::Lfo2;
        if (!(delays[k] > 0.0f))
        {
            continue;
        }
        bool feeds = false;
        if (p.isPatched(in))
        {
            feeds = p.hasPin(in, lfo);
        }
        else
        {
            const auto ns = p.normals(in);
            for (int i = 0; i < ns.n; ++i)
            {
                feeds = feeds || ns.s[static_cast<std::size_t>(i)].source == lfo;
            }
        }
        if (!feeds)
        {
            continue;
        }
        const std::string name(lmw::dsp::outputNames[static_cast<std::size_t>(lfo)]);
        if (!note.empty())
        {
            note += "\n";
        }
        note += readsSharedLfo(in) ? name + " is not delayed here: the LFO Delay works per note, inside the voices"
                                   : name + " delayed " + lmw::ui::text::time(delays[k]) +
                                         " per note (fades in after each note starts)";
    }
    return note;
}

// The note for an LFO output while its Delay is above 0; empty otherwise.
inline std::string lfoDelayOutputNote(Out out, const LfoDelays& delays)
{
    const std::size_t k = out == Out::Lfo1 ? 0 : out == Out::Lfo2 ? 1 : 2;
    if (k > 1 || !(delays[k] > 0.0f))
    {
        return {};
    }
    return "Delay " + lmw::ui::text::time(delays[k]) +
           ": fades in per note in the voices it feeds; "
           "not delayed at out.in or the LFO Rate inputs";
}

// Extra hover lines for a block: its internal links (and the LFO Delay, S5.24).
inline std::string blockNote(std::string_view name, float vcf1Key, float vcf2Key, const LfoDelays& delays = {})
{
    if (name == "SEQ")  // S6.36
    {
        return "plays notes into KEYS (internal, while Run; Target Layer or Both: into the LAYER)";
    }
    if (name == "SEQ 2")
    {
        return "plays notes into KEYS (internal, while Run and On; Target Layer or Both: into the LAYER; "
               "Chain: its steps follow SEQ's)";
    }
    if (name == "LFO 1" || name == "LFO 2")
    {
        return lfoDelayOutputNote(name == "LFO 1" ? Out::Lfo1 : Out::Lfo2, delays);
    }
    if (name.starts_with("VCO"))
    {
        return "mod wheel \xe2\x86\x92 FM depth (internal: FM fader + wheel \xc3\x97 1 st)";
    }
    if (name == "VCF 1" || name == "VCF 2")
    {
        const float k = name == "VCF 1" ? vcf1Key : vcf2Key;
        return k > 0.0f ? "keys.pitch \xe2\x86\x92 cutoff (internal: Key " + percent(k) + ")"
                        : std::string("key tracking off (Key 0 %)");
    }
    return {};
}

// The port under a canvas point (within `radius`), for hover texts and editing.
// `wantInput`: only inputs (true), only outputs (false), or either (empty) — e.g. the drop target of a cable.
struct PortHit
{
    bool input;
    int index;
};

inline std::optional<PortHit> portAt(Point p, float radius, std::optional<bool> wantInput = std::nullopt,
                                     const Layout& l = defaultLayout())
{
    auto near = [&](Point q)
    {
        return std::hypot(q.x - p.x, q.y - p.y) <= radius;
    };
    if (wantInput.value_or(true))
    {
        for (int i = 0; i < lmw::dsp::numInputs; ++i)
        {
            if (portShown(static_cast<In>(i), l) && near(inputPoint(static_cast<In>(i), l)))
            {
                return PortHit{true, i};
            }
        }
    }
    if (!wantInput.value_or(false))
    {
        for (int o = 0; o < lmw::dsp::numOutputs; ++o)
        {
            if (portShown(static_cast<Out>(o), l) && near(outputPoint(static_cast<Out>(o), l)))
            {
                return PortHit{false, o};
            }
        }
    }
    return std::nullopt;
}

// The block that holds a port (for moving it with the keyboard).
inline std::size_t blockOf(PortHit h, Page p = Page::Synth)
{
    for (std::size_t i = 0; i < blocks().size(); ++i)
    {
        const auto& b = blocks()[i];
        if (b.page != p)
        {
            continue;
        }
        if (h.input && std::find(b.inputs.begin(), b.inputs.end(), static_cast<In>(h.index)) != b.inputs.end())
        {
            return i;
        }
        if (!h.input && std::find(b.outputs.begin(), b.outputs.end(), static_cast<Out>(h.index)) != b.outputs.end())
        {
            return i;
        }
    }
    return 0;
}

// Spec S6.36: where a link without a block on this page (-> LAYER) is written: inside its source block, centred,
// near the bottom (a line out of the block would run into its neighbours).
inline Point stubPoint(Out from, const Layout& l = defaultLayout())
{
    const auto r = l.box(blockOf(PortHit{false, static_cast<int>(from)}));
    return {r.x + r.w / 2, r.bottom() - 1.6f};
}

// Keyboard order of the ports (Phase 12b): block by block, each block's inputs then its outputs.
inline std::vector<PortHit> portOrder(Page p = Page::Synth)
{
    std::vector<PortHit> v;
    for (const auto& b : blocks())
    {
        if (b.page != p)
        {
            continue;
        }
        for (auto i : b.inputs)
        {
            v.push_back({true, static_cast<int>(i)});
        }
        for (auto o : b.outputs)
        {
            v.push_back({false, static_cast<int>(o)});
        }
    }
    return v;
}

// Up/Down on the Schematic tab (user 2026-11-16): from port `cursor` (index into portOrder()) to the
// first port of the next (dir > 0) or previous (dir < 0) block in the same order, wrapping around.
inline std::size_t blockJump(std::size_t cursor, int dir, Page p = Page::Synth)
{
    const auto order = portOrder(p);
    if (order.empty())
    {
        return 0;
    }
    cursor = std::min(cursor, order.size() - 1);
    std::vector<std::size_t> withPorts;  // the page's blocks that have ports, in order
    for (const auto& h : order)
    {
        if (const auto b = blockOf(h, p); withPorts.empty() || withPorts.back() != b)
        {
            withPorts.push_back(b);
        }
    }
    const auto here = std::find(withPorts.begin(), withPorts.end(), blockOf(order[cursor], p)) - withPorts.begin();
    const auto nb = static_cast<std::ptrdiff_t>(withPorts.size());
    const auto target = withPorts[static_cast<std::size_t>(dir > 0 ? (here + 1) % nb : (here + nb - 1) % nb)];
    for (std::size_t k = 0; k < order.size(); ++k)
    {
        if (blockOf(order[k], p) == target)
        {
            return k;
        }
    }
    return cursor;
}

// Spec S6.31: the EFFECTS block's text (the effect names in their order) and the synth page's line into it — from
// out.out when it feeds any effect input or MAIN (normalled or by cable); it takes no cables.
inline bool feedsEffects(const lmw::dsp::Patch& p)
{
    for (const auto& c : connections(p))
    {
        if (c.from == Out::OutOut && !onPage(c.to, Page::Synth))
        {
            return true;
        }
    }
    return false;
}

}  // namespace lmw::ui::schematic
