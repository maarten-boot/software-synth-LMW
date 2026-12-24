// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S6.34-view (unit): the view size per direction — Compact H changes only widths, Compact V only heights,
// Compact both (the old Compact), Large x 1.25; the names in the config file, the saved state and /view; the
// panel gap setting.
#include "ui/ViewSize.h"
#include "ui/Config.h"
#include <cmath>
#include <cstdio>

using namespace lmw::ui;
static int failures = 0;
#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

static bool sameWidths(const ViewMetrics& a, const ViewMetrics& b)
{
    return a.colW == b.colW && a.gap == b.gap && a.boxW == b.boxW && a.sx == b.sx;
}

static bool sameHeights(const ViewMetrics& a, const ViewMetrics& b)
{
    return a.header == b.header && a.rowH == b.rowH && a.labelH == b.labelH && a.boxH == b.boxH && a.keysH == b.keysH &&
           a.titleH == b.titleH && a.jackH == b.jackH && a.sy == b.sy;
}

int main()
{
    const auto n = viewMetrics(ViewSize::Normal), c = viewMetrics(ViewSize::Compact);
    const auto h = viewMetrics(ViewSize::CompactH), v = viewMetrics(ViewSize::CompactV),
               l = viewMetrics(ViewSize::Large);
    {  // Normal and Compact as before (S6.4).
        CHECK(n.colW == 80 && n.rowH == 222 && n.labelFont == 15.0f && n.sx == 1.0f && n.sy == 1.0f);
        CHECK(c.colW == 60 && c.rowH == 170 && c.labelFont == 13.0f && c.sx < 1.0f && c.sy < 1.0f);
    }
    {  // H: the widths of Compact, the heights of Normal; V the other way round; small fonts in both.
        CHECK(sameWidths(h, c) && sameHeights(h, n) && h.labelFont == 13.0f && h.titleFont == 13.0f);
        CHECK(sameWidths(v, n) && sameHeights(v, c) && v.labelFont == 13.0f && v.titleFont == 13.0f);
    }
    {  // Large: every size about x 1.25 (rounded down to whole px), fonts 19.
        for (const auto [big, base] : {std::pair{l.colW, n.colW},
                                       {l.rowH, n.rowH},
                                       {l.boxW, n.boxW},
                                       {l.boxH, n.boxH},
                                       {l.keysH, n.keysH},
                                       {l.titleH, n.titleH},
                                       {l.jackH, n.jackH},
                                       {l.header, n.header},
                                       {l.labelH, n.labelH},
                                       {l.gap, n.gap}})
        {
            CHECK(std::abs(big - base * 1.25) <= 0.75);
        }
        CHECK(l.labelFont == 19.0f && l.sx == 1.25f && l.sy == 1.25f);
        CHECK(viewScaled(28.0f, 21.0f, l.sx) == 35.0f && viewScaled(28.0f, 21.0f, h.sx) == 21.0f &&
              viewScaled(28.0f, 21.0f, v.sx) == 28.0f);  // white keys (choice D a)
    }
    {  // Schematic text (choice C a).
        CHECK(schematicTextPx(ViewSize::Normal) == 15.0f && schematicTextPx(ViewSize::CompactH) == 13.0f &&
              schematicTextPx(ViewSize::CompactV) == 13.0f && schematicTextPx(ViewSize::Compact) == 13.0f &&
              schematicTextPx(ViewSize::Large) == 19.0f);
    }
    {  // Names: config, /view, state; old values.
        for (const auto s : viewSizes)
        {
            CHECK(parseViewSize(viewSizeConfigName(s)) == s);
            CHECK(parseViewSize(viewSizeViewName(s)) == s);
            CHECK(viewSizeFromState(static_cast<int>(s)) == s);
        }
        CHECK(parseViewSize("true") == ViewSize::Compact && parseViewSize("false") == ViewSize::Normal);
        CHECK(!parseViewSize("maybe") && !parseViewSize(""));
        CHECK(viewSizeFromState(1) == ViewSize::CompactH && viewSizeFromState(7) == ViewSize::Normal &&
              viewSizeFromState(-1) == ViewSize::Normal);
        CHECK(viewSizes.front() == ViewSize::Large && viewSizes[1] == ViewSize::Normal &&
              viewSizes.back() == ViewSize::Compact);
    }
    {  // Config: compact = large | no | h | v | yes, old true / false; gap 0 | 2 | 5 | 10.
        CHECK(parseConfig("compact = h").compact == ViewSize::CompactH &&
              parseConfig("compact=V").compact == ViewSize::CompactV &&
              parseConfig("compact = Large").compact == ViewSize::Large &&
              parseConfig("compact = true").compact == ViewSize::Compact &&
              parseConfig("compact = false").compact == ViewSize::Normal && !parseConfig("compact = x").compact);
        CHECK(parseConfig("").gap == 5 && parseConfig("gap = 2").gap == 2 && parseConfig("gap=10").gap == 10 &&
              parseConfig("gap = 0").gap == 0 && parseConfig("gap = 7").gap == 5 && parseConfig("gap = x").gap == 5);
        for (const auto s : viewSizes)
        {
            Settings w;
            w.compact = s;
            w.gap = 10;
            const auto r = parseConfig(writeConfig(w));
            CHECK(r.compact == s && r.gap == 10);
        }
        CHECK(writeConfig(Settings{}).find("gap = 5") != std::string::npos);
    }
    {  // T-S6.49-window: the plugin window's first size, a kept size, their text.
        CHECK((firstWindow({1890, 1540}, {1920, 1080}) == WindowPx{1728, 972}));   // 90 % of the screen
        CHECK((firstWindow({3964, 1540}, {1920, 1040}) == WindowPx{1728, 936}));   // unfolded: the same
        CHECK((firstWindow({1890, 1540}, {3840, 2160}) == WindowPx{1890, 1540}));  // a large screen: the whole rack
        CHECK((firstWindow({3964, 1540}, {3840, 2160}) == WindowPx{3456, 1540}));
        CHECK((firstWindow({1890, 1540}, {1366, 768}) == WindowPx{1280, 720}));  // a small one: never below 1280 x 720
        CHECK((firstWindow({900, 500}, {1920, 1080}) == WindowPx{1280, 720}));
        CHECK((firstWindow({1890, 1540}, {}) == WindowPx{1890, 1540}));  // no display known
        CHECK((keptWindow({1500, 900}, {1920, 1080}) == WindowPx{1500, 900}));
        CHECK((keptWindow({3000, 1800}, {1920, 1080}) == WindowPx{1920, 1080}));  // from a larger screen
        CHECK((keptWindow({600, 400}, {1920, 1080}) == WindowPx{1280, 720}));
        CHECK((parseWindow(windowText({1500, 900})) == WindowPx{1500, 900}));
        CHECK(!parseWindow("") && !parseWindow("1500") && !parseWindow("x y") && !parseWindow("0 900") &&
              !parseWindow("1500 900 3") && !parseWindow("-5 900"));
    }
    if (failures == 0)
    {
        std::printf("T-S6.34-view: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
