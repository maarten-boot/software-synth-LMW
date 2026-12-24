// SPDX-License-Identifier: AGPL-3.0-or-later
// User config file (Spec S6.3, S6.4): plain "key = value" lines; '#' starts a comment at a line's start or
// before a space ("# note"), so a colour "#RRGGBB" is a value.
//   contrast       = AA | AAA | Max | Custom
//   contrast_ratio = 1 .. 21            (used with Custom; Spec S6.42: below 4.5 allowed, 1 = no correction)
//   terms_window, changes_window, lesson_window = W x H   (Spec S6.42: size of the text windows; at least 420 x 320)
//   env1_page .. env4_page = basic | shape | time   (Spec S5.43: the page each ENV panel shows)
//   compact        = large | no | h | v | yes   (Spec S6.34: view size for a new window; a saved state overrides it;
//                                       the old true / false read as yes / no)
//   gap            = 0 | 2 | 5 | 10        (Spec S6.34: space between panels and rack rows, px; default 5)
//   layout         = 0,1,2;3,4          (Spec S6.44: own default rack layout, rows by ';', panel numbers by ','; empty
//   = factory) ninep_tcp      = [host:]port        (also serve 9P over TCP; empty = off; host default 127.0.0.1)
//   keyboard       = shown | hidden     (on-screen keyboard for a new window, Spec S6.12; a saved state overrides it)
//   show_scales    = yes | no           (Spec S6.20: fader tick lines, numbers and lin / log / ± / curve tags; default
//   yes) socket_rings   = yes | no           (Spec S6.20: the socket type rings; default yes) theme          = Default
//   | Soft | Vivid | Monochrome | Custom   (Spec S6.13) color_<item>   = #RRGGBB            (Custom: vco, noise, vcf,
//   vca, env, lfo, mixer, effects, background, band, cable, highlight,
//                                     socket_audio, socket_cv, socket_gate)
//   cable_opacity  = 20 .. 100          (Custom: cables at rest, %)
//   theme_name     = <name>             (Custom taken from a saved theme, Documents/LMW-Synth Presets/THEME)
//   session_record = yes | no           (Spec S7.19: the session recorder, standalone; default no)
//   session_folder = <path>             (default Documents/LMW-Synth Sessions)
//   session_minutes = 10 .. 1440        (per file, default 60); session_file_mb (default 100)
//   session_keep_mb (default 2048), session_keep_days (default 90): what is kept, the oldest go first
// Unknown keys and unreadable values are ignored (the default is kept). Pure C++, no JUCE.
#pragma once
#include "ui/Contrast.h"
#include "ui/Theme.h"
#include "ui/ViewSize.h"
#include <array>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <string_view>
#include <utility>

namespace lmw::ui
{

struct Settings
{
    ContrastPreset contrast = ContrastPreset::AA;
    double customRatio = 7.0;
    // Spec S6.42 (D a): sizes of the text windows (Terms, Change history, Tutorial lesson); 0 x 0 = never resized.
    std::array<std::pair<int, int>, 3> textWindow{};
    std::array<int, 4> envPage{};     // Spec S5.43: 0 Basic, 1 Shape, 2 Time
    std::optional<ViewSize> compact;  // Spec S6.34: the view size (S6.4: Compact)
    int gap = defaultPanelGap;        // Spec S6.34: panel gap, px (2, 5, 10)
    std::optional<bool> keyboard;     // Spec S6.12: shown (true) / hidden
    bool showScales = true;           // Spec S6.20: fader scale marks (S6.17)
    bool socketRings = true;          // Spec S6.20: socket type rings (S6.19)
    bool panelGradient = false;       // Spec S6.30: panels fade from the unit colour to the page
    bool scope = false;               // Spec S6.32: the oscilloscope on (off by default)
    bool keepScale = false;           // Spec S5.55 J: choosing an instrument leaves the scale alone
    std::string ninepTcp;             // Spec S10.4: "" = no TCP
    std::string layout;               // Spec S6.44: own default rack layout ("" = factory)
    std::optional<std::string>
        matrixCollapsed;  // Spec S6.48: the Matrix tab's collapsed groups (unset: Collapse unused at start)
    theme::ThemePreset theme = theme::ThemePreset::Default;             // Spec S6.13
    std::array<std::optional<Rgb>, theme::themeItems.size()> custom{};  // Custom: the user's colours
    std::optional<float> customOpacity;                                 // Custom: cables at rest, 0.2 .. 1
    std::string themeName;    // Custom came from this saved theme (unchanged since)
    bool customDark = false;  // Spec S6.29: Custom on a dark base (config base = dark)
    // Spec S12.6, S12.7: the Assistant tab (standalone). Empty / unset = the defaults.
    std::string assistantStore;            // "keychain" or "file" (where the API key is kept)
    std::string assistantKey;              // only with "file": plain text (the file is then the user's only)
    std::string assistantModel;            // e.g. claude-haiku-5-5 (empty: the default, S12.3)
    std::string assistantEffort;           // low, medium, high
    std::optional<double> assistantLimit;  // dollars per session, 0 = none (default 2)
    bool assistantNoticeSeen = false;      // S12.8: the privacy notice was accepted once
    std::vector<std::pair<std::string, std::string>>
        assistantPrices;  // S12.7: price_<model> = in out cache-read [cache-write]
    // Spec S7.19: the session recorder (standalone).
    bool sessionRecord = false;
    std::string sessionFolder;     // "" = Documents/LMW-Synth Sessions
    double sessionMinutes = 60.0;  // per file, 10 .. 1440
    double sessionFileMB = 100.0;
    double sessionKeepMB = 2048.0;
    double sessionKeepDays = 90.0;

    // The theme's colours (before the contrast is applied): a preset, or Custom = Default with the
    // user's colours on top.
    // S6.29: System is Default or Dark as the OS is light or dark (osDark, known to the editor); Custom starts from
    // Default or Dark (its base).
    theme::Colours colours(bool osDark = false) const noexcept
    {
        using theme::ThemePreset;
        const auto base = theme == ThemePreset::System   ? (osDark ? ThemePreset::Dark : ThemePreset::Default)
                          : theme == ThemePreset::Custom ? (customDark ? ThemePreset::Dark : ThemePreset::Default)
                                                         : theme;
        auto c = theme::presetColours(base);
        if (theme == theme::ThemePreset::Custom)
        {
            for (std::size_t i = 0; i < custom.size(); ++i)
            {
                if (custom[i])
                {
                    theme::itemColour(c, i) = *custom[i];
                }
            }
        }
        if (theme == theme::ThemePreset::Custom && customOpacity)
        {
            c.cableOpacity = std::clamp(*customOpacity, 0.2f, 1.0f);
        }
        return c;
    }

    // ninep_tcp as host and port; nothing when off or unreadable.
    std::optional<std::pair<std::string, int>> tcpEndpoint() const
    {
        if (ninepTcp.empty())
        {
            return std::nullopt;
        }
        const auto colon = ninepTcp.rfind(':');
        const std::string host = colon == std::string::npos ? "127.0.0.1" : ninepTcp.substr(0, colon);
        const std::string port = colon == std::string::npos ? ninepTcp : ninepTcp.substr(colon + 1);
        int p = 0;
        for (char c : port)
        {
            if (c < '0' || c > '9')
            {
                return std::nullopt;
            }
            p = p * 10 + (c - '0');
            if (p > 65535)
            {
                return std::nullopt;
            }
        }
        if (p == 0 || host.empty())
        {
            return std::nullopt;
        }
        return std::make_pair(host, p);
    }

    double minRatio() const noexcept
    {
        return minimumRatio(contrast, customRatio);
    }
};

namespace detail
{
inline std::string_view trim(std::string_view s) noexcept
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

inline std::string lower(std::string_view s)
{
    std::string r;
    for (char c : s)
    {
        r.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return r;
}
}  // namespace detail

// "#RRGGBB" (or "RRGGBB") -> colour; anything else nothing.
inline std::optional<Rgb> parseHexColour(std::string_view v) noexcept
{
    if (!v.empty() && v.front() == '#')
    {
        v.remove_prefix(1);
    }
    if (v.size() != 6)
    {
        return std::nullopt;
    }
    std::uint8_t out[3]{};
    for (int i = 0; i < 3; ++i)
    {
        int x = 0;
        for (int k = 0; k < 2; ++k)
        {
            const char c = v[static_cast<std::size_t>(2 * i + k)];
            x *= 16;
            if (c >= '0' && c <= '9')
            {
                x += c - '0';
            }
            else if (c >= 'a' && c <= 'f')
            {
                x += c - 'a' + 10;
            }
            else if (c >= 'A' && c <= 'F')
            {
                x += c - 'A' + 10;
            }
            else
            {
                return std::nullopt;
            }
        }
        out[i] = static_cast<std::uint8_t>(x);
    }
    return Rgb{out[0], out[1], out[2]};
}

inline std::string hexColour(Rgb c)
{
    char b[8];
    std::snprintf(b, sizeof b, "#%02X%02X%02X", c.r, c.g, c.b);
    return b;
}

// Spec S6.42: the config keys of the text windows, in Settings::textWindow order.
inline constexpr std::array<std::string_view, 3> textWindowKeys{"terms_window", "changes_window", "lesson_window"};
inline constexpr int textWindowMinW = 420, textWindowMinH = 320;
// Spec S5.43: the ENV panel pages, and their config keys (Settings::envPage).
inline constexpr std::array<std::string_view, 3> envPageNames{"basic", "shape", "time"};
inline constexpr std::array<std::string_view, 4> envPageKeys{"env1_page", "env2_page", "env3_page", "env4_page"};

// "760 x 640" / "760x640" -> size (each at least the minimum, at most 10000); anything else nothing.
inline std::optional<std::pair<int, int>> parseWindowSize(std::string_view v)
{
    int w = 0, h = 0;
    const std::string s = detail::lower(v);
    if (std::sscanf(s.c_str(), "%d x %d", &w, &h) != 2 && std::sscanf(s.c_str(), "%dx%d", &w, &h) != 2)
    {
        return std::nullopt;
    }
    if (w <= 0 || h <= 0)
    {
        return std::nullopt;
    }
    return std::make_pair(std::clamp(w, textWindowMinW, 10000), std::clamp(h, textWindowMinH, 10000));
}

inline Settings parseConfig(std::string_view text)
{
    Settings s;
    while (!text.empty())
    {
        const auto nl = text.find('\n');
        std::string_view line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        // '#' starts a comment at the line's start or before a space / the end ("x = 9  # note"), not in a
        // value such as a colour "#FFB3B3" (Spec S6.13).
        for (std::size_t h = line.find('#'); h != std::string_view::npos; h = line.find('#', h + 1))
        {
            const bool atStart = detail::trim(line.substr(0, h)).empty();
            const bool spaceAfter =
                h + 1 >= line.size() || line[h + 1] == ' ' || line[h + 1] == '\t' || line[h + 1] == '\r';
            if (atStart || spaceAfter)
            {
                line = line.substr(0, h);
                break;
            }
        }
        const auto eq = line.find('=');
        if (eq == std::string_view::npos)
        {
            continue;
        }
        const auto key = detail::lower(detail::trim(line.substr(0, eq)));
        const auto value = detail::trim(line.substr(eq + 1));
        if (key == "contrast")
        {
            if (auto p = parsePreset(value))
            {
                s.contrast = *p;
            }
        }
        else if (key == "contrast_ratio")
        {
            double r = 0;
            const std::string v(value);
            if (std::sscanf(v.c_str(), "%lf", &r) == 1 && r > 0)
            {
                s.customRatio = minimumRatio(ContrastPreset::Custom, r);
            }
        }
        else if (const auto e = std::find(envPageKeys.begin(), envPageKeys.end(), key); e != envPageKeys.end())
        {
            if (const auto n = std::find(envPageNames.begin(), envPageNames.end(), value); n != envPageNames.end())
            {
                s.envPage[static_cast<std::size_t>(e - envPageKeys.begin())] =
                    static_cast<int>(n - envPageNames.begin());
            }
        }
        else if (const auto k = std::find(textWindowKeys.begin(), textWindowKeys.end(), key); k != textWindowKeys.end())
        {
            if (auto sz = parseWindowSize(value))
            {
                s.textWindow[static_cast<std::size_t>(k - textWindowKeys.begin())] = *sz;
            }
        }
        else if (key == "ninep_tcp")
        {
            s.ninepTcp = std::string(value);
        }
        else if (key == "matrix_collapsed")
        {  // Spec S6.48: group names ("steps1 seq2")
            s.matrixCollapsed = std::string(value);
        }
        else if (key == "layout")
        {  // Spec S6.44: checked when the rack reads it
            s.layout =
                value.find_first_not_of("0123456789,;") == std::string_view::npos ? std::string(value) : std::string();
        }
        else if (key == "compact")
        {
            if (auto v = parseViewSize(detail::lower(value)))
            {
                s.compact = *v;
            }
        }
        else if (key == "gap")
        {
            const std::string v(value);
            int px = 0;
            if (std::sscanf(v.c_str(), "%d", &px) == 1 && validPanelGap(px))
            {
                s.gap = px;
            }
        }
        else if (key == "theme")
        {
            if (auto t = theme::parseTheme(value))
            {
                s.theme = *t;
            }
        }
        else if (key.rfind("color_", 0) == 0 || key.rfind("colour_", 0) == 0)
        {
            const auto item = key.substr(key.find('_') + 1);
            for (std::size_t i = 0; i < theme::themeItems.size(); ++i)
            {
                if (theme::themeItems[i].key == item)
                {
                    if (auto c = parseHexColour(value))
                    {
                        s.custom[i] = *c;
                    }
                }
            }
        }
        else if (key == "cable_opacity")
        {
            double o = 0;
            const std::string v(value);
            if (std::sscanf(v.c_str(), "%lf", &o) == 1 && o > 0)
            {
                s.customOpacity = static_cast<float>(std::clamp(o > 1.0 ? o / 100.0 : o, 0.2, 1.0));
            }
        }
        else if (key == "base")
        {  // S6.29: Custom on a light or dark base
            s.customDark = detail::lower(value) == "dark";
        }
        else if (key == "theme_name")
        {
            s.themeName = std::string(value);
        }
        else if (key == "assistant_key_store")
        {
            const auto v = detail::lower(value);
            if (v == "keychain" || v == "file")
            {
                s.assistantStore = v;
            }
        }
        else if (key == "assistant_key")
        {
            s.assistantKey = std::string(value);
        }
        else if (key == "assistant_model")
        {
            s.assistantModel = std::string(value);
        }
        else if (key == "assistant_effort")
        {
            const auto v = detail::lower(value);
            if (v == "low" || v == "medium" || v == "high")
            {
                s.assistantEffort = v;
            }
        }
        else if (key == "assistant_limit")
        {
            double d = -1;
            std::string v(value);
            if (!v.empty() && v[0] == '$')
            {
                v.erase(0, 1);
            }
            if (std::sscanf(v.c_str(), "%lf", &d) == 1 && d >= 0)
            {
                s.assistantLimit = d;
            }
        }
        else if (key == "assistant_notice_seen")
        {
            const auto v = detail::lower(value);
            s.assistantNoticeSeen = v == "true" || v == "yes" || v == "1";
        }
        else if (key.rfind("price_", 0) == 0 && key.size() > 6 && !value.empty())
        {
            s.assistantPrices.emplace_back(key.substr(6), std::string(value));
        }
        else if (key == "session_record")
        {  // Spec S7.19
            const auto v = detail::lower(value);
            s.sessionRecord = v == "yes" || v == "true" || v == "on" || v == "1";
        }
        else if (key == "session_folder")
        {
            s.sessionFolder = std::string(value);
        }
        else if (key == "session_minutes" || key == "session_file_mb" || key == "session_keep_mb" ||
                 key == "session_keep_days")
        {
            double d = -1;
            const std::string v(value);
            if (std::sscanf(v.c_str(), "%lf", &d) == 1 && d > 0)
            {
                if (key == "session_minutes")
                {
                    s.sessionMinutes = std::clamp(d, 10.0, 1440.0);
                }
                else if (key == "session_file_mb")
                {
                    s.sessionFileMB = std::max(1.0, d);
                }
                else if (key == "session_keep_mb")
                {
                    s.sessionKeepMB = d;
                }
                else
                {
                    s.sessionKeepDays = d;
                }
            }
        }
        else if (key == "keyboard")
        {
            const auto v = detail::lower(value);
            if (v == "shown" || v == "show" || v == "true" || v == "yes" || v == "1")
            {
                s.keyboard = true;
            }
            else if (v == "hidden" || v == "hide" || v == "false" || v == "no" || v == "0")
            {
                s.keyboard = false;
            }
        }
        else if (key == "show_scales" || key == "socket_rings" || key == "panel_gradient" || key == "scope" ||
                 key == "keep_scale")
        {  // S6.20, S6.30, S6.32
            const auto v = detail::lower(value);
            bool& b = key == "show_scales"    ? s.showScales
                      : key == "keep_scale"   ? s.keepScale
                      : key == "socket_rings" ? s.socketRings
                      : key == "scope"        ? s.scope
                                              : s.panelGradient;
            if (v == "yes" || v == "true" || v == "on" || v == "1")
            {
                b = true;
            }
            else if (v == "no" || v == "false" || v == "off" || v == "0")
            {
                b = false;
            }
        }
    }
    return s;
}

inline std::string writeConfig(const Settings& s)
{
    const char* names[] = {"AA", "AAA", "Max", "Custom"};
    char ratio[32];
    std::snprintf(ratio, sizeof ratio, "%.2f", s.customRatio);
    std::string out =
        "# LMW-Synth settings. Edit while LMW-Synth is closed, or reopen its window afterwards.\n"
        "# contrast: AA (4.5:1), AAA (7:1), Max (21:1) or Custom (uses contrast_ratio, 1 .. 21; below 4.5 some text\n"
        "# may be hard to read, 1 = no correction)\n";
    out += "contrast = " + std::string(names[static_cast<int>(s.contrast)]) + "\n";
    out += "contrast_ratio = " + std::string(ratio) + "\n";
    for (std::size_t i = 0; i < envPageKeys.size(); ++i)  // S5.43
    {
        if (s.envPage[i] > 0 && s.envPage[i] < 3)
        {
            out += std::string(envPageKeys[i]) + " = " +
                   std::string(envPageNames[static_cast<std::size_t>(s.envPage[i])]) + "\n";
        }
    }
    for (std::size_t i = 0; i < textWindowKeys.size(); ++i)
    {
        if (s.textWindow[i].first > 0)
        {
            out += std::string(textWindowKeys[i]) + " = " + std::to_string(s.textWindow[i].first) + " x " +
                   std::to_string(s.textWindow[i].second) + "\n";
        }
    }
    out += "# ninep_tcp: also serve 9P over TCP, e.g. 5640 or 127.0.0.1:5640 (no authentication: keep it local)\n";
    out += "ninep_tcp = " + s.ninepTcp + "\n";
    if (!s.layout.empty())  // Spec S6.44: Menu > Layout > Save as my default
    {
        out += "# layout: own default rack layout (Menu > Layout; remove the line for the factory layout)\nlayout = " +
               s.layout + "\n";
    }
    if (s.compact)
    {
        out +=
            std::string(
                "# compact: view size for a new window, large, no, h, v or yes (a saved state overrides it)\ncompact = ") +
            viewSizeConfigName(*s.compact) + "\n";
    }
    out += "# gap: space between panels and rack rows in px, 0, 2, 5 or 10 (Menu > Panel gap)\n";
    out += "gap = " + std::to_string(s.gap) + "\n";
    if (s.keyboard)
    {
        out +=
            std::string(
                "# keyboard: on-screen keyboard shown or hidden in a new window (a saved state overrides it)\nkeyboard = ") +
            (*s.keyboard ? "shown" : "hidden") + "\n";
    }
    out += "# show_scales, socket_rings: the beginner aids (fader scale marks, socket type rings), yes or no\n";
    out += std::string("show_scales = ") + (s.showScales ? "yes" : "no") + "\n";
    out += std::string("socket_rings = ") + (s.socketRings ? "yes" : "no") + "\n";
    out +=
        "# panel_gradient: panels fade from their unit colour to the page (Menu > Theme > Panel gradient), yes or no\n";
    out += std::string("panel_gradient = ") + (s.panelGradient ? "yes" : "no") + "\n";
    if (s.matrixCollapsed)
    {
        out +=
            "# matrix_collapsed: the Matrix tab's collapsed groups (unit names; empty: none collapsed)\nmatrix_collapsed = " +
            *s.matrixCollapsed + "\n";
    }
    out += "# scope: the oscilloscope (Menu > Scope), yes or no; for learning, switch it off while playing\n";
    out += std::string("scope = ") + (s.scope ? "yes" : "no") + "\n";
    out += "# keep_scale: choosing an instrument leaves the scale, Root and A4 as they are (KEYS > Scale), yes or no\n";
    out += std::string("keep_scale = ") + (s.keepScale ? "yes" : "no") + "\n";
    out += "# theme: Default, Soft, Vivid, Monochrome, Dark, DarkHC (dark, high contrast), System (Default or Dark as\n"
           "# the computer is light or dark) or Custom (the color_ lines below, on a light or dark base; every colour\n"
           "# is still raised to the contrast above)\n";
    out += "theme = " + std::string(theme::themeNames[static_cast<std::size_t>(s.theme)]) + "\n";
    if (s.theme == theme::ThemePreset::Custom)
    {
        const auto c = s.colours();
        out += std::string("base = ") + (s.customDark ? "dark" : "light") + "\n";  // S6.29
        for (std::size_t i = 0; i < theme::themeItems.size(); ++i)
        {
            out += "color_" + std::string(theme::themeItems[i].key) + " = " + hexColour(theme::itemColour(c, i)) + "\n";
        }
        char o[16];
        std::snprintf(o, sizeof o, "%.0f", static_cast<double>(c.cableOpacity) * 100.0);
        out += "cable_opacity = " + std::string(o) + "\n";
        if (!s.themeName.empty())
        {
            out += "theme_name = " + s.themeName + "\n";
        }
    }
    {  // Spec S7.19
        char b[160];
        std::snprintf(b, sizeof b,
                      "session_minutes = %g\nsession_file_mb = %g\nsession_keep_mb = %g\nsession_keep_days = %g\n",
                      s.sessionMinutes, s.sessionFileMB, s.sessionKeepMB, s.sessionKeepDays);
        out +=
            "# session_record: the session recorder (Menu > Session > Record sessions), yes or no; session_folder: where the\n"
            "# files go (empty: Documents/LMW-Synth Sessions); session_minutes per file (10 .. 1440), session_file_mb at most\n"
            "# per file; session_keep_mb and session_keep_days: what is kept (the oldest files go first)\n";
        out += std::string("session_record = ") + (s.sessionRecord ? "yes" : "no") + "\n";
        out += "session_folder = " + s.sessionFolder + "\n";
        out += b;
    }
    if (!s.assistantStore.empty() || !s.assistantModel.empty() || !s.assistantEffort.empty() || s.assistantLimit ||
        s.assistantNoticeSeen || !s.assistantPrices.empty())
    {
        out +=
            "# Assistant tab (standalone): assistant_key_store keychain (the system keychain) or file (assistant_key\n"
            "# below, plain text); assistant_model; assistant_effort low, medium or high; assistant_limit: dollars\n"
            "# per session before it asks to go on (0 = no limit)\n";
        if (!s.assistantStore.empty())
        {
            out += "assistant_key_store = " + s.assistantStore + "\n";
        }
        if (s.assistantStore == "file" && !s.assistantKey.empty())
        {
            out += "assistant_key = " + s.assistantKey + "\n";
        }
        if (!s.assistantModel.empty())
        {
            out += "assistant_model = " + s.assistantModel + "\n";
        }
        if (!s.assistantEffort.empty())
        {
            out += "assistant_effort = " + s.assistantEffort + "\n";
        }
        if (s.assistantLimit)
        {
            char l[32];
            std::snprintf(l, sizeof l, "%.2f", *s.assistantLimit);
            out += "assistant_limit = " + std::string(l) + "\n";
        }
        if (s.assistantNoticeSeen)
        {
            out += "assistant_notice_seen = true\n";
        }
        if (!s.assistantPrices.empty())
        {
            out += "# price_<model>: dollars per million tokens: input output cache-read [cache-write], e.g.\n"
                   "# price_claude-opus-5-5 = 4 20 0.2 5 (replaces the built-in price when prices change)\n";
        }
        for (const auto& [model, text] : s.assistantPrices)
        {
            out += "price_" + model + " = " + text + "\n";
        }
    }
    return out;
}

// Spec S6.13: a saved theme, Documents/LMW-Synth Presets/THEME/<name>.lmwtheme — the Custom lines of
// config.ini (read with parseConfig, which ignores everything else).
inline std::string writeTheme(const std::string& name, const theme::Colours& c)
{
    std::string out =
        "# LMW-Synth theme (hand-editable; as the Custom lines of config.ini)\nformat = 1\nname = " + name + "\n" +
        "base = " + (c.dark ? "dark" : "light") + "\n";  // S6.29
    for (std::size_t i = 0; i < theme::themeItems.size(); ++i)
    {
        out += "color_" + std::string(theme::themeItems[i].key) + " = " + hexColour(theme::itemColour(c, i)) + "\n";
    }
    char o[16];
    std::snprintf(o, sizeof o, "%.0f", static_cast<double>(c.cableOpacity) * 100.0);
    return out + "cable_opacity = " + o + "\n";
}

// The colours of a saved theme (Default's for anything the file leaves out).
inline theme::Colours readTheme(std::string_view text)
{
    auto s = parseConfig(text);
    s.theme = theme::ThemePreset::Custom;
    return s.colours();
}

}  // namespace lmw::ui
