// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S6.2 / T-S6.3: contrast utilities.
#include "ui/Contrast.h"
#include "ui/Theme.h"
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

static bool near(double a, double b, double eps = 0.01)
{
    return std::fabs(a - b) < eps;
}

int main()
{
    const Rgb black{0, 0, 0}, white{255, 255, 255};
    CHECK(near(contrastRatio(black, white), 21.0));
    CHECK(near(contrastRatio(white, black), 21.0));
    CHECK(near(contrastRatio(white, white), 1.0));
    CHECK(near(contrastRatio(Rgb{0x77, 0x77, 0x77}, white), 4.48));  // known WCAG value
    CHECK(contrastRatio(Rgb{0x76, 0x76, 0x76}, white) >= 4.5);

    CHECK(minimumRatio(ContrastPreset::AA) == 4.5);
    CHECK(minimumRatio(ContrastPreset::AAA) == 7.0);
    CHECK(minimumRatio(ContrastPreset::Max) == 21.0);
    CHECK(minimumRatio(ContrastPreset::Custom, 10.0) == 10.0);
    CHECK(minimumRatio(ContrastPreset::Custom, 99.0) == 21.0);
    // T-S6.42-contrast: Custom 1 .. 21 (1 = no correction); AA is the default, not a floor.
    CHECK(minimumRatio(ContrastPreset::Custom, 2.0) == 2.0);
    CHECK(minimumRatio(ContrastPreset::Custom, 0.5) == 1.0);
    CHECK(minimumRatio(ContrastPreset::Custom) == 4.5);
    {
        lmw::ui::theme::Colours c;
        c.cable = black;
        c.cableOpacity = 0.4f;  // #999999 on white, about 2.8:1
        const auto low = lmw::ui::theme::palette(2.0, c), aa = lmw::ui::theme::palette(4.5, c);
        CHECK(low.cableOpacity == 0.4f && low.cableInk.r == 0);                            // kept at 2:1
        CHECK(aa.cableOpacity > 0.4f && contrastRatio(aa.cable, white) >= 4.5);            // raised at AA, as before
        const auto d2 = lmw::ui::theme::palette(2.0), d45 = lmw::ui::theme::palette(4.5);  // design colours unchanged
        CHECK(d2.unit == d45.unit && d2.socket == d45.socket && d2.foreground.r == d45.foreground.r &&
              d2.cable.r == d45.cable.r && d2.cableOpacity == d45.cableOpacity);
        for (const auto& [fg, bg] : d2.pairs())
        {
            CHECK(contrastRatio(fg, bg) >= 2.0 - 1e-9);
        }
        {  // the chosen opacity is kept below AAA: a light ink is darkened instead (contrast 1.5, 20 %)
            lmw::ui::theme::Colours g;
            g.cable = Rgb{0xAA, 0xAA, 0xAA};
            g.cableOpacity = 0.2f;
            const auto p = lmw::ui::theme::palette(1.5, g);
            CHECK(p.cableOpacity == 0.2f && p.cableInk.r < 0xAA && contrastRatio(p.cable, white) >= 1.5);
            g.cable = Rgb{0x80, 0x80, 0x80};
            g.cableOpacity = 0.58f;
            const auto q = lmw::ui::theme::palette(4.5, g);  // AA: 58 % kept, ink darker
            CHECK(q.cableOpacity == 0.58f && q.cableInk.r < 0x80 && contrastRatio(q.cable, white) >= 4.5);
            g.cableOpacity = 0.2f;
            const auto r = lmw::ui::theme::palette(4.5, g);  // even black at 20 % too faint: as before
            CHECK(r.cableInk.r < 0x80 && r.cableOpacity > 0.2f && contrastRatio(r.cable, white) >= 4.5);
        }
        auto st = lmw::ui::parseConfig("contrast = Custom\ncontrast_ratio = 2\n");
        CHECK(st.minRatio() == 2.0 && lmw::ui::parseConfig(lmw::ui::writeConfig(st)).minRatio() == 2.0);
        CHECK(lmw::ui::parseConfig("contrast = Custom\ncontrast_ratio = 0.3\n").minRatio() == 1.0);
    }
    {  // T-S6.42-windows: text window sizes round trip, at least 420 x 320; unreadable ignored.
        auto st = lmw::ui::parseConfig("terms_window = 900 x 700\nchanges_window=1000x800\nlesson_window = 100 x 50\n");
        CHECK(st.textWindow[0] == std::make_pair(900, 700) && st.textWindow[1] == std::make_pair(1000, 800) &&
              st.textWindow[2] == std::make_pair(420, 320));
        const auto back = lmw::ui::parseConfig(lmw::ui::writeConfig(st));
        CHECK(back.textWindow == st.textWindow);
        CHECK(lmw::ui::parseConfig("terms_window = big\n").textWindow[0].first == 0);
        CHECK(lmw::ui::writeConfig(lmw::ui::Settings{}).find("terms_window") == std::string::npos);
    }
    CHECK(parsePreset("aaa") == ContrastPreset::AAA);
    CHECK(!parsePreset("xyz"));

    // Enforcement: each preset met for a weak grey on white and on a dark bg.
    for (double r : {4.5, 7.0, 12.0, 21.0})
    {
        CHECK(contrastRatio(enforceContrast(Rgb{0xAA, 0xAA, 0xAA}, white, r), white) >= r);
        CHECK(contrastRatio(enforceContrast(Rgb{0x40, 0x40, 0x60}, Rgb{0x20, 0x20, 0x20}, std::min(r, 15.0)),
                            Rgb{0x20, 0x20, 0x20}) >= std::min(r, 15.0));
    }
    // Default theme (S6.2): black on white passes AA unchanged.
    const Rgb t = enforceContrast(black, white, 4.5);
    CHECK(t.r == 0 && t.g == 0 && t.b == 0);

    // T-S6.3a: every pair the GUI draws meets the chosen minimum, for every preset and custom ratios.
    for (double r : {4.5, 5.0, 7.0, 9.3, 12.0, 15.0, 21.0})
    {
        const auto pal = lmw::ui::theme::palette(r);
        for (const auto& [fg, bg] : pal.pairs())
        {
            CHECK(contrastRatio(fg, bg) >= r - 1e-9);
        }
    }
    // AA keeps the design grey; Max inverts pressed keys (black white key, white black key).
    CHECK(lmw::ui::theme::palette(4.5).whiteKeyDown.r == 0x76);
    {  // Spec S6.9: unit colours — design tints kept at AA and AAA, lightened above, white at Max.
        using lmw::ui::theme::Unit;
        using lmw::ui::theme::unitOf;
        CHECK(unitOf("VCO 1") == Unit::Vco && unitOf("vco3.out") == Unit::Vco && unitOf("NOISE") == Unit::Noise &&
              unitOf("noise.rand") == Unit::Noise && unitOf("VCF 2") == Unit::Vcf && unitOf("vcf1") == Unit::Vcf &&
              unitOf("VCA") == Unit::Vca && unitOf("ENV 1 \xe2\x86\x92 VCA") == Unit::Env &&
              unitOf("env2.gate") == Unit::Env && unitOf("LFO 2") == Unit::Lfo && unitOf("MIXER") == Unit::Mix &&
              unitOf("mix.in1") == Unit::Mix && unitOf("keys") == Unit::None && unitOf("OUT") == Unit::Mix &&
              unitOf("out.in") == Unit::Mix && unitOf("SINES") == Unit::Vco && unitOf("sines2") == Unit::Vco &&
              unitOf("OPERATOR") == Unit::Vco && unitOf("REVERB") == Unit::Effect &&
              unitOf("delay.in") == Unit::Effect && unitOf("COMB") == Unit::Vcf && unitOf("RESONATOR") == Unit::Vcf &&
              unitOf("res.out") == Unit::Vcf && unitOf("Reso") == Unit::Vcf && unitOf("SYNTH") == Unit::None &&
              unitOf("main.in") == Unit::None && unitOf("") == Unit::None);
        for (double r : {4.5, 7.0})
        {
            const auto p = lmw::ui::theme::palette(r);
            for (std::size_t i = 0; i < p.unit.size(); ++i)
            {
                const auto a = p.unit[i], d = lmw::ui::theme::unitDesign[i];
                CHECK(a.r == d.r && a.g == d.g && a.b == d.b);
            }
        }
        std::printf("unit colours, black text:");
        for (const auto& c : lmw::ui::theme::unitDesign)
        {
            std::printf(" %.1f", contrastRatio({0, 0, 0}, c));
        }
        std::printf("\n");
        const auto p12 = lmw::ui::theme::palette(12.0);
        for (const auto& c : p12.unit)
        {
            CHECK(contrastRatio({0, 0, 0}, c) >= 12.0 - 1e-9);
        }
        for (const auto& c : lmw::ui::theme::palette(21.0).unit)
        {
            CHECK(c.r == 255 && c.g == 255 && c.b == 255);
        }
    }
    {  // Spec S6.2 (2026-11-21): the rack grey around the panels: #F7F7F7 at AA and AAA, white at Max.
        const auto aa = lmw::ui::theme::palette(4.5).rack, aaa = lmw::ui::theme::palette(7.0).rack,
                   mx = lmw::ui::theme::palette(21.0).rack;
        CHECK(aa.r == 0xF7 && aa.g == 0xF7 && aa.b == 0xF7 && aaa.r == 0xF7);
        CHECK(mx.r == 255 && mx.g == 255 && mx.b == 255);
        std::printf("rack grey, black text: %.1f\n", contrastRatio({0, 0, 0}, lmw::ui::theme::rackDesign));
    }
    {  // Spec S6.6 (Phase 21a): see-through cables at AA — black at cableAlpha() over white looks like the
        // cable grey (>= 4.5:1); opaque from AAA up.
        const auto aa = lmw::ui::theme::palette(4.5);
        const float a = aa.cableAlpha();
        const auto v = static_cast<std::uint8_t>(std::lround(255.0 * (1.0 - a)));
        CHECK(a > 0.5f && a < 0.65f && std::abs(int(v) - int(aa.cable.r)) <= 1);
        CHECK(contrastRatio({v, v, v}, {255, 255, 255}) >= 4.5);
        CHECK(lmw::ui::theme::palette(7.0).cableAlpha() == 1.0f && lmw::ui::theme::palette(21.0).cableAlpha() == 1.0f);
        std::printf("cable at rest: black at %.0f %% = #%02X%02X%02X on white\n", a * 100.0, v, v, v);
    }
    {  // Spec S6.29 (Phase 48): the dark themes. Dark #E6E6E6 on #1E1E1E (13.4:1) kept at AA and AAA, white on black at
        // Max; the keyboard stays a piano (light grey white keys, dark note names); unit tints darker than the page's
        // text needs; Custom on a dark base round-trips; System is Default or Dark.
        using namespace lmw::ui::theme;
        const auto d = palette(4.5, presetColours(ThemePreset::Dark)),
                   hc = palette(4.5, presetColours(ThemePreset::DarkHC));
        const auto dm = palette(21.0, presetColours(ThemePreset::Dark));
        std::printf(
            "Dark: text on page %.1f, HC %.1f, at Max %.1f; white keys #%02X%02X%02X, note names on them %.1f\n",
            contrastRatio(d.foreground, d.background), contrastRatio(hc.foreground, hc.background),
            contrastRatio(dm.foreground, dm.background), d.whiteKey.r, d.whiteKey.g, d.whiteKey.b,
            contrastRatio(d.keyText, d.whiteKey));
        CHECK(d.dark && d.foreground == darkForeground && d.background == darkBackground);
        CHECK(contrastRatio(d.foreground, d.background) > 13.0 && contrastRatio(hc.foreground, hc.background) > 19.0);
        CHECK(dm.foreground == (Rgb{255, 255, 255}) && dm.background == (Rgb{0, 0, 0}));
        CHECK(d.whiteKey == darkWhiteKey && contrastRatio(d.keyText, d.whiteKey) >= 4.5 &&
              contrastRatio(d.blackKey, d.whiteKey) >= 4.5);
        for (std::size_t i = 1; i < d.unit.size(); ++i)
        {
            CHECK(contrastRatio(d.foreground, d.unit[i]) >= 4.5 && relativeLuminance(d.unit[i]) < 0.2);
        }
        for (const auto& [fg, bg] : palette(7.0, presetColours(ThemePreset::Dark)).pairs())
        {
            CHECK(contrastRatio(fg, bg) >= 7.0 - 1e-9);
        }
        lmw::ui::Settings st;
        st.theme = ThemePreset::System;
        CHECK(!st.colours(false).dark && st.colours(true).dark && st.colours(true).background == darkBackground);
        st = lmw::ui::parseConfig("theme = Custom\nbase = dark\ncolor_vco = #602020\n");
        CHECK(st.customDark && st.colours().dark && st.colours().unit[1] == (Rgb{0x60, 0x20, 0x20}) &&
              st.colours().background == darkBackground);
        const auto back = lmw::ui::parseConfig(lmw::ui::writeConfig(st));
        CHECK(back.customDark && back.colours().background == darkBackground &&
              back.colours().foreground == darkForeground);
        CHECK(lmw::ui::readTheme(lmw::ui::writeTheme("Night", st.colours())).dark);
        CHECK(parseTheme("darkhc") == ThemePreset::DarkHC && parseTheme("System") == ThemePreset::System);
        CHECK(lmw::ui::parseConfig(lmw::ui::writeConfig(lmw::ui::parseConfig("theme = Dark"))).theme ==
              ThemePreset::Dark);
    }
    {  // Spec S6.13 (Phase 21d): themes. Every preset at every ratio: all pairs meet it; Default = the
        // designs; Soft paler, Vivid stronger, Monochrome without hue; Vivid black text >= 8:1 by design.
        using namespace lmw::ui::theme;
        for (int t = 0; t < 6; ++t)  // S6.29: Dark and DarkHC too
        {
            for (double r : {4.5, 7.0, 12.0, 21.0})
            {
                const auto pal = palette(r, presetColours(static_cast<ThemePreset>(t)));
                for (const auto& [fg, bg] : pal.pairs())
                {
                    CHECK(contrastRatio(fg, bg) >= r - 1e-9);
                }
            }
        }
        // S6.19: the socket rings — the designs pass 4.5:1 on white as they are, Monochrome draws them black,
        // three more editable items (15).
        for (const auto& c : socketDesign)
        {
            CHECK(contrastRatio(c, {255, 255, 255}) >= 4.5);
        }
        CHECK(palette(4.5).socket == socketDesign && themeItems.size() == 17 &&
              itemColour(Colours{}, 13).r == socketDesign[1].r);
        for (const auto& c : presetColours(ThemePreset::Monochrome).socket)
        {
            CHECK(c.r == 0 && c.g == 0 && c.b == 0);
        }
        const auto def = presetColours(ThemePreset::Default), soft = presetColours(ThemePreset::Soft),
                   vivid = presetColours(ThemePreset::Vivid), mono = presetColours(ThemePreset::Monochrome);
        CHECK(def.unit == unitDesign && def.cable.r == cableDesign.r);
        for (std::size_t i = 1; i < unitDesign.size(); ++i)
        {
            CHECK(relativeLuminance(soft.unit[i]) >= relativeLuminance(def.unit[i]));
            CHECK(contrastRatio({0, 0, 0}, vivid.unit[i]) >= 8.0);
            CHECK(mono.unit[i].r == mono.unit[i].g && mono.unit[i].g == mono.unit[i].b);
        }
        CHECK(parseTheme("vivid") == ThemePreset::Vivid && parseTheme("MONOCHROME") == ThemePreset::Monochrome &&
              !parseTheme("pink"));
        // A dark user colour is lightened until black text on it meets the ratio; a light cable is darkened.
        Colours dark;
        itemColour(dark, 0) = {90, 0, 0};
        itemColour(dark, 10) = {240, 240, 240};
        const auto pd = palette(4.5, dark);
        CHECK(contrastRatio({0, 0, 0}, pd.unit[static_cast<std::size_t>(Unit::Vco)]) >= 4.5 - 1e-9);
        CHECK(contrastRatio(pd.cable, {255, 255, 255}) >= 4.5 - 1e-9);
        // config.ini: theme and colour lines; Custom = Default with the user's colours.
        CHECK(lmw::ui::parseHexColour("#ff8000").has_value() && lmw::ui::parseHexColour("FF8000")->g == 0x80 &&
              !lmw::ui::parseHexColour("#ff80") && !lmw::ui::parseHexColour("#gg0000"));
        const auto cs =
            lmw::ui::parseConfig("theme = custom\ncolor_vco = #102030\ncolour_cable=#404040\ncolor_nope = #000000\n");
        CHECK(cs.theme == ThemePreset::Custom && cs.custom[0] && cs.custom[0]->g == 0x20 && cs.custom[10]->r == 0x40);
        CHECK(cs.colours().unit[static_cast<std::size_t>(Unit::Vco)].r == 0x10 &&
              cs.colours().unit[static_cast<std::size_t>(Unit::Env)].b == unitDesign[5].b);
        const auto back = lmw::ui::parseConfig(lmw::ui::writeConfig(cs));
        CHECK(back.theme == ThemePreset::Custom && back.colours().unit == cs.colours().unit &&
              back.colours().cable.r == 0x40);
        CHECK(lmw::ui::parseConfig(lmw::ui::writeConfig(lmw::ui::parseConfig("theme = Soft"))).theme ==
              ThemePreset::Soft);
        CHECK(lmw::ui::parseConfig("theme = Soft\ncolor_vco = #102030").colours().unit ==
              soft.unit);  // colours only for Custom
        // Cable colour and opacity (user 2026-11-22): a blue at 40 % is drawn so at AA when it meets 4.5:1 on
        // white, else the opacity is raised just enough; from AAA up solid; too light an ink is darkened.
        Colours cb;
        itemColour(cb, 10) = {0, 0, 200};
        cb.cableOpacity = 0.4f;
        const auto pb = palette(4.5, cb);
        CHECK(pb.cableInk == (Rgb{0, 0, 200}) && pb.cableAlpha() >= 0.4f && pb.cableAlpha() < 1.0f);
        CHECK(contrastRatio(pb.cable, {255, 255, 255}) >= 4.5 - 1e-9);
        Colours faint;
        faint.cableOpacity = 0.2f;  // black at 20 %: raised to about 58 %
        CHECK(palette(4.5, faint).cableAlpha() > 0.5f && palette(7.0, faint).cableAlpha() == 1.0f);
        CHECK(contrastRatio(palette(7.0, cb).cable, {255, 255, 255}) >= 7.0 - 1e-9);
        // config: cable_opacity (percent or fraction), theme_name; saved theme files round trip.
        const auto co = lmw::ui::parseConfig("theme = Custom\ncable_opacity = 75\ntheme_name = My dark\n");
        CHECK(co.customOpacity && std::fabs(*co.customOpacity - 0.75f) < 1e-6 && co.themeName == "My dark" &&
              std::fabs(co.colours().cableOpacity - 0.75f) < 1e-6);
        CHECK(std::fabs(*lmw::ui::parseConfig("cable_opacity = 0.3").customOpacity - 0.3f) < 1e-6 &&
              *lmw::ui::parseConfig("cable_opacity = 5").customOpacity >= 0.2f);
        CHECK(lmw::ui::parseConfig(lmw::ui::writeConfig(co)).themeName == "My dark");
        const auto file = lmw::ui::writeTheme("My dark", cb);
        const auto rt = lmw::ui::readTheme(file);
        CHECK(file.find("name = My dark") != std::string::npos && rt.unit == cb.unit &&
              itemColour(rt, 10) == (Rgb{0, 0, 200}) && std::fabs(rt.cableOpacity - 0.4f) < 1e-6);
        // T-S6.15-highlight: the socket highlight is theme item 11 "highlight", golden yellow by default,
        // preset colours, black on it meets every setting, white at Max (edge only); config and theme files.
        CHECK(themeItems.size() == 17 && themeItems[11].key == "highlight" && themeItems[11].textOnIt);
        CHECK(def.highlight == (Rgb{0xFF, 0xC0, 0x00}) && itemColour(def, 11) == def.highlight &&
              soft.highlight == (Rgb{0xFF, 0xE0, 0x8A}) && vivid.highlight == (Rgb{0xFF, 0xB0, 0x00}) &&
              mono.highlight == (Rgb{0xD0, 0xD0, 0xD0}));
        CHECK(palette(4.5).highlight == highlightDesign && contrastRatio({0, 0, 0}, highlightDesign) > 12.0);
        CHECK(palette(21.0).highlight == (Rgb{255, 255, 255}));
        for (const double r : {4.5, 7.0, 15.0, 21.0})
        {
            for (const auto pr : {ThemePreset::Default, ThemePreset::Soft, ThemePreset::Vivid, ThemePreset::Monochrome})
            {
                CHECK(contrastRatio({0, 0, 0}, palette(r, presetColours(pr)).highlight) >= r - 1e-9);
            }
        }
        Colours dh;
        itemColour(dh, 11) = {120, 60, 0};  // too dark: lightened for the black edge / text
        CHECK(contrastRatio({0, 0, 0}, palette(4.5, dh).highlight) >= 4.5 - 1e-9);
        const auto ch = lmw::ui::parseConfig("theme = Custom\ncolor_highlight = #80FF80\n");
        CHECK(ch.custom[11] && ch.colours().highlight == (Rgb{0x80, 0xFF, 0x80}) &&
              ch.colours().cable.r == cableDesign.r);
        CHECK(lmw::ui::writeConfig(ch).find("color_highlight = #80FF80") != std::string::npos);
        CHECK(lmw::ui::parseConfig("theme = Custom\ncolor_vco = #102030\n").colours().highlight ==
              highlightDesign);  // left out: Default's
        CHECK(lmw::ui::readTheme(lmw::ui::writeTheme("Hi", dh)).highlight == (Rgb{120, 60, 0}));
        CHECK(lmw::ui::readTheme("name = Old\ncolor_vco = #FF0000\n").highlight ==
              highlightDesign);  // a 1.4.0 theme file
    }
    const auto maxPal = lmw::ui::theme::palette(21.0);
    CHECK(maxPal.whiteKeyDown.r == 0 && maxPal.blackKeyDown.r == 255);

    // T-S6.3b: config file.
    {
        const auto s =
            parseConfig("# comment\ncontrast = aaa\ncontrast_ratio = 9.5  # ignored for AAA\ncompact=yes\nfoo = bar\n");
        CHECK(s.contrast == ContrastPreset::AAA && near(s.customRatio, 9.5) && s.compact == ViewSize::Compact);
        CHECK(near(s.minRatio(), 7.0));
        const auto c = parseConfig("contrast = Custom\ncontrast_ratio = 12");
        CHECK(near(c.minRatio(), 12.0) && !c.compact.has_value());
        const auto bad = parseConfig("contrast = purple\ncontrast_ratio = x\ncompact = maybe\n= 3\nnonsense");
        CHECK(bad.contrast == ContrastPreset::AA && near(bad.customRatio, 7.0) && !bad.compact);
        CHECK(near(parseConfig("contrast=custom\ncontrast_ratio=2").minRatio(), 2.0));  // S6.42: below AA allowed
        const auto round = parseConfig(writeConfig(c));
        CHECK(round.contrast == c.contrast && near(round.customRatio, c.customRatio) && round.compact == c.compact);
        Settings w;
        w.contrast = ContrastPreset::Max;
        w.compact = ViewSize::Normal;
        const auto r2 = parseConfig(writeConfig(w));
        CHECK(r2.contrast == ContrastPreset::Max && r2.compact == ViewSize::Normal);
        // Spec S6.12: keyboard shown / hidden (unset by default; shown|hidden and yes/no forms).
        CHECK(!parseConfig("").keyboard && parseConfig("keyboard = hidden").keyboard == false &&
              parseConfig("keyboard=Shown").keyboard == true && !parseConfig("keyboard = maybe").keyboard);
        // Spec S6.20: show_scales / socket_rings, default yes; yes/no/on/off forms; anything else keeps the default.
        CHECK(parseConfig("").showScales && parseConfig("").socketRings);
        CHECK(!parseConfig("show_scales = no").showScales && !parseConfig("socket_rings=off").socketRings &&
              parseConfig("show_scales = maybe").showScales && parseConfig("socket_rings = yes").socketRings);
        {
            Settings a;
            a.showScales = false;
            a.socketRings = false;
            const auto t = writeConfig(a);
            CHECK(t.find("show_scales = no") != std::string::npos && !parseConfig(t).showScales &&
                  !parseConfig(t).socketRings);
            CHECK(parseConfig(writeConfig(Settings{})).showScales && parseConfig(writeConfig(Settings{})).socketRings);
        }
        Settings k;
        k.keyboard = false;
        CHECK(parseConfig(writeConfig(k)).keyboard == false &&
              writeConfig(k).find("keyboard = hidden") != std::string::npos);
        // Spec S10.4: 9P over TCP, off by default.
        CHECK(!parseConfig("").tcpEndpoint());
        const auto tcp = parseConfig("ninep_tcp = 5640").tcpEndpoint();
        CHECK(tcp && tcp->first == "127.0.0.1" && tcp->second == 5640);
        const auto tcp2 = parseConfig("ninep_tcp = 0.0.0.0:7000").tcpEndpoint();
        CHECK(tcp2 && tcp2->first == "0.0.0.0" && tcp2->second == 7000);
        CHECK(!parseConfig("ninep_tcp = 70000").tcpEndpoint() && !parseConfig("ninep_tcp = x:y").tcpEndpoint());
        Settings withTcp;
        withTcp.ninepTcp = "5641";
        CHECK(parseConfig(writeConfig(withTcp)).ninepTcp == "5641");
    }

    // T-S12-key (S12.6, S12.7): the Assistant lines of config.ini.
    {
        using lmw::ui::parseConfig;
        using lmw::ui::writeConfig;
        const auto none = parseConfig("contrast = AA\n");
        CHECK(none.assistantStore.empty() && !none.assistantLimit &&
              writeConfig(none).find("assistant") == std::string::npos);
        const auto f =
            parseConfig("assistant_key_store = File\nassistant_key = sk-ant-x#y\nassistant_model = claude-haiku-5-5\n"
                        "assistant_effort = LOW\nassistant_limit = $3.5\n");
        CHECK(f.assistantStore == "file" && f.assistantKey == "sk-ant-x#y" && f.assistantModel == "claude-haiku-5-5");
        CHECK(f.assistantEffort == "low" && f.assistantLimit && *f.assistantLimit == 3.5);
        const auto back = parseConfig(writeConfig(f));
        CHECK(back.assistantStore == "file" && back.assistantKey == "sk-ant-x#y" &&
              back.assistantModel == "claude-haiku-5-5" && back.assistantEffort == "low" && back.assistantLimit &&
              *back.assistantLimit == 3.5);
        auto k = f;
        k.assistantStore = "keychain";  // the key is not written with the keychain
        CHECK(writeConfig(k).find("sk-ant") == std::string::npos &&
              writeConfig(k).find("assistant_key_store = keychain") != std::string::npos);
        CHECK(parseConfig("assistant_limit = 0").assistantLimit == 0.0);
        // S12.8 notice remembered; S12.7 price lines kept as written
        const auto n = parseConfig("assistant_notice_seen = true\nprice_claude-opus-5-5 = 3 15 0.3\n");
        CHECK(n.assistantNoticeSeen && n.assistantPrices.size() == 1 &&
              n.assistantPrices[0].first == "claude-opus-5-5" && n.assistantPrices[0].second == "3 15 0.3");
        const auto nb = parseConfig(writeConfig(n));
        CHECK(nb.assistantNoticeSeen && nb.assistantPrices == n.assistantPrices);
        CHECK(!parseConfig("assistant_notice_seen = no").assistantNoticeSeen);
        CHECK(!parseConfig("assistant_limit = -1").assistantLimit &&
              parseConfig("assistant_effort = huge").assistantEffort.empty() &&
              parseConfig("assistant_key_store = cloud").assistantStore.empty());
    }

    // T-S6.30-gradient: the panel gradient's top keeps the text and the quiet text at the contrast setting, for every
    // theme preset and contrast (it then only gets nearer the page); white and grey units have none; config round trip.
    {
        using namespace lmw::ui::theme;
        int moved = 0, total = 0;
        for (const double r : {4.5, 7.0, 10.0, 21.0})
        {
            for (int t = 0; t <= static_cast<int>(ThemePreset::DarkHC); ++t)
            {
                const auto pal = palette(r, presetColours(static_cast<ThemePreset>(t)));
                for (int u = 0; u < static_cast<int>(theme::Unit::Count); ++u)
                {
                    const auto unit = static_cast<theme::Unit>(u);
                    const auto top = pal.gradientTop(unit);
                    if (unit == theme::Unit::None || unit == theme::Unit::Mix)
                    {
                        CHECK(!top);
                        continue;
                    }
                    CHECK(top.has_value());
                    if (!top)
                    {
                        continue;
                    }
                    ++total;
                    if (!(*top == pal.unitColour(unit)))
                    {
                        ++moved;
                    }
                    CHECK(contrastRatio(pal.foreground, *top) >= r - 1e-9 &&
                          contrastRatio(pal.quiet(), *top) >= r - 1e-9);
                    CHECK(contrastRatio(pal.foreground, pal.background) >= r - 1e-9);  // the gradient's other end
                }
            }
        }
        std::printf("gradient tops: %d of %d moved towards the page for contrast\n", moved, total);
        const auto d = palette(4.5, presetColours(ThemePreset::Default));
        CHECK(d.gradientTop(theme::Unit::Vco) ==
              d.unitColour(theme::Unit::Vco));  // light default: the title colour itself
        CHECK(!parseConfig("").panelGradient && parseConfig("panel_gradient = yes").panelGradient &&
              !parseConfig("panel_gradient = maybe").panelGradient);
        Settings a;
        a.panelGradient = true;
        CHECK(parseConfig(writeConfig(a)).panelGradient);
    }

    std::printf(failures ? "%d failure(s)\n" : "all contrast tests passed\n", failures);
    return failures ? 1 : 0;
}
