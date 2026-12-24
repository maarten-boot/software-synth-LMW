// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.34 (Phase 58): the view size per direction — Normal, Compact H (narrower columns), Compact V (shorter
// rows), Compact (both, the old Compact view of S6.4) and Large (every size x 1.25). The layout sizes of each mode
// and their names in the config file, the saved state and 9P /view. Pure C++, no JUCE.
#pragma once
#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

namespace lmw::ui
{

enum class ViewSize
{
    Normal = 0,
    CompactH = 1,
    CompactV = 2,
    Compact = 3,
    Large = 4
};
inline constexpr std::array<ViewSize, 5> viewSizes{ViewSize::Large, ViewSize::Normal, ViewSize::CompactH,
                                                   ViewSize::CompactV, ViewSize::Compact};  // the View box order

// The layout sizes (px): colW, gap (header and controls), header, rowH, labelH, boxW, boxH, keysH, titleH, jackH,
// fonts; sx / sy: the width / height scale against Normal (0.75 compact, 1.25 Large) for sizes not listed here.
struct ViewMetrics
{
    int colW, gap, header, rowH, labelH, boxW, boxH, keysH, titleH, jackH;
    float labelFont, titleFont, sx, sy;
};

inline constexpr ViewMetrics normalViewMetrics{80, 10, 28, 222, 22, 72, 26, 90, 36, 36, 15.0f, 15.0f, 1.0f, 1.0f};
// (jackH 34 since S6.34, was 30: the socket labels were cut at the bottom since the type rings of S6.19.)
inline constexpr ViewMetrics compactViewMetrics{60, 6, 22, 170, 17, 56, 20, 70, 30, 34, 13.0f, 13.0f, 0.75f, 0.75f};
inline constexpr ViewMetrics largeViewMetrics{100, 12, 35, 278, 28, 90, 32, 112, 45, 45, 19.0f, 19.0f, 1.25f, 1.25f};

// Choice B a: H takes the widths of Compact (columns, value boxes, the spacing of the controls), V its heights
// (rows, header, title bar, socket row, labels, value boxes, keyboard); the small fonts in every compact mode.
constexpr ViewMetrics viewMetrics(ViewSize v)
{
    const auto& n = normalViewMetrics;
    const auto& c = compactViewMetrics;
    switch (v)
    {
        case ViewSize::Compact: return c;
        case ViewSize::Large: return largeViewMetrics;
        case ViewSize::CompactH:
            return {c.colW,  c.gap,    n.header, n.rowH,      n.labelH,    c.boxW, n.boxH,
                    n.keysH, n.titleH, n.jackH,  c.labelFont, c.titleFont, c.sx,   n.sy};
        case ViewSize::CompactV:
            return {n.colW,  n.gap,    c.header, c.rowH,      c.labelH,    n.boxW, c.boxH,
                    c.keysH, c.titleH, c.jackH,  c.labelFont, c.titleFont, n.sx,   c.sy};
        case ViewSize::Normal: break;
    }
    return n;
}

// A size given for Normal and for compact, in a direction with scale s: the compact one below 1, else scaled.
constexpr float viewScaled(float normal, float compact, float s)
{
    return s < 1.0f ? compact : normal * s;
}

// Schematic text (choice C a): 13 px in every compact mode, 15 Normal, 19 Large.
constexpr float schematicTextPx(ViewSize v)
{
    return v == ViewSize::Normal ? 15.0f : v == ViewSize::Large ? 19.0f : 13.0f;
}

// The View box texts and their hover text.
inline const char* viewSizeLabel(ViewSize v)
{
    switch (v)
    {
        case ViewSize::Large: return "Large";
        case ViewSize::CompactH: return "Compact H";
        case ViewSize::CompactV: return "Compact V";
        case ViewSize::Compact: return "Compact";
        case ViewSize::Normal: break;
    }
    return "Normal";
}

// Config file (choice E a): large | no | h | v | yes; the old true / false (and 1 / 0) read as yes / no.
inline const char* viewSizeConfigName(ViewSize v)
{
    switch (v)
    {
        case ViewSize::Large: return "large";
        case ViewSize::CompactH: return "h";
        case ViewSize::CompactV: return "v";
        case ViewSize::Compact: return "yes";
        case ViewSize::Normal: break;
    }
    return "no";
}

// 9P /view: off | h | v | on | large.
inline const char* viewSizeViewName(ViewSize v)
{
    switch (v)
    {
        case ViewSize::Large: return "large";
        case ViewSize::CompactH: return "h";
        case ViewSize::CompactV: return "v";
        case ViewSize::Compact: return "on";
        case ViewSize::Normal: break;
    }
    return "off";
}

// Reads every name above (config and /view), lower case; nothing for anything else.
inline std::optional<ViewSize> parseViewSize(std::string_view s)
{
    if (s == "no" || s == "false" || s == "0" || s == "off" || s == "normal")
    {
        return ViewSize::Normal;
    }
    if (s == "yes" || s == "true" || s == "1" || s == "on" || s == "compact" || s == "both")
    {
        return ViewSize::Compact;
    }
    if (s == "h")
    {
        return ViewSize::CompactH;
    }
    if (s == "v")
    {
        return ViewSize::CompactV;
    }
    if (s == "large")
    {
        return ViewSize::Large;
    }
    return std::nullopt;
}

// Saved state (uiCompact): 0..4; an old bool (stored true / false) reads as Compact / Normal.
inline ViewSize viewSizeFromState(int v)
{
    return v >= 0 && v <= 4 ? static_cast<ViewSize>(v) : ViewSize::Normal;
}

// Panel gap (choice F a, Plan L43): 2 / 5 / 10 px, default 5; 0 since 2026-11-29 (user: "allow the panel gap to go to
// 0").
inline constexpr std::array<int, 4> panelGaps{0, 2, 5, 10};
inline constexpr int defaultPanelGap = 5;

constexpr bool validPanelGap(int px)
{
    return px == 0 || px == 2 || px == 5 || px == 10;
}

// Spec S6.49: the plugin's window in a DAW (px), at least 1280 x 720 (S6.21; the rack scrolls in it).
struct WindowPx
{
    int w = 0, h = 0;
    bool operator==(const WindowPx&) const = default;
};

inline constexpr WindowPx smallestWindow{1280, 720};

// The first size: what the rack needs, at most 90 % of the screen's work area (an unknown screen, 0 x 0: no limit).
constexpr WindowPx firstWindow(WindowPx need, WindowPx screen)
{
    const auto fit = [](int n, int s, int least)
    {
        return std::max(least, s > 0 ? std::min(n, s * 9 / 10) : n);
    };
    return {fit(need.w, screen.w, smallestWindow.w), fit(need.h, screen.h, smallestWindow.h)};
}

// A size the user chose, on this screen (a project may come from a larger one).
constexpr WindowPx keptWindow(WindowPx kept, WindowPx screen)
{
    const auto fit = [](int n, int s, int least)
    {
        return std::max(least, s > 0 ? std::min(n, s) : n);
    };
    return {fit(kept.w, screen.w, smallestWindow.w), fit(kept.h, screen.h, smallestWindow.h)};
}

// The kept size in the saved state (uiWindow): "1400 900"; nothing for anything else.
inline std::string windowText(WindowPx s)
{
    return std::to_string(s.w) + " " + std::to_string(s.h);
}

inline std::optional<WindowPx> parseWindow(const std::string& s)
{
    WindowPx r;
    char rest = 0;
    if (std::sscanf(s.c_str(), "%6d %6d%c", &r.w, &r.h, &rest) != 2 || r.w < 1 || r.h < 1)
    {
        return std::nullopt;
    }
    return r;
}

}  // namespace lmw::ui
