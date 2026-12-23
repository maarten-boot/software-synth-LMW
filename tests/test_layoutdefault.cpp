// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S6.44-default: own default rack layout (config key layout, RackLayout own default, 10 rows).
#include "ui/Config.h"
#include "ui/RackLayout.h"
#include <cstdio>
#include <string>

using lmw::ui::RackLayout;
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

// The test_rack panels: POLY VCO MIXER VCF VCA LFO OUT | ENV1 ENV2 (fader columns); 10 rows as the editor.
static RackLayout make(int maxRows = 10)
{
    return RackLayout({1, 2, 2, 3, 1, 2, 1, 4, 4}, {{0, 1, 2, 3, 4, 5, 6}, {7, 8}}, 12, maxRows);
}

int main()
{
    {  // config round trip; a bad value is ignored; no key without an own default
        lmw::ui::Settings s;
        CHECK(lmw::ui::writeConfig(s).find("layout") == std::string::npos);
        s.layout = "7,8;0,1,2,3,4,5,6";
        const auto text = lmw::ui::writeConfig(s);
        CHECK(text.find("\nlayout = 7,8;0,1,2,3,4,5,6\n") != std::string::npos);
        CHECK(lmw::ui::parseConfig(text).layout == "7,8;0,1,2,3,4,5,6");
        CHECK(lmw::ui::parseConfig("layout = 0,1;x\n").layout.empty());
        CHECK(lmw::ui::parseConfig("layout = \n").layout.empty());
        s.layout.clear();  // Forget my default: the key goes
        CHECK(lmw::ui::writeConfig(s).find("layout") == std::string::npos);
    }
    {  // own default: Reset goes there, Factory to the built-in one; the current layout is untouched by setting it
        auto r = make();
        CHECK(!r.hasOwnDefault() && r.startRows() == r.defaultRows());
        CHECK(r.parse("0,1,2,3;4,5,6;7,8"));
        CHECK(r.setOwnDefault("7,8;0,1,2,3,4,5,6"));
        CHECK(r.serialize() == "0,1,2,3;4,5,6;7,8");
        CHECK(r.hasOwnDefault());
        r.reset();
        CHECK(r.serialize() == "7,8;0,1,2,3,4,5,6" && !r.isDefault());
        r.resetFactory();
        CHECK(r.isDefault());
        CHECK(!r.setOwnDefault("0,1,2,3,4,5,6;7,8,8") && r.hasOwnDefault());  // a bad text keeps the last one
        r.clearOwnDefault();
        r.reset();
        CHECK(!r.hasOwnDefault() && r.isDefault());
    }
    {  // newer panels than the saved default: the old-layout rule (default row and place, or a new last row)
        auto r = make();
        CHECK(r.setOwnDefault("7;0,1,2,3,4,5,6"));  // panel 8 (ENV 2) is newer: row 1 holds ENV 1 -> no, row 1 of the
        r.reset();                                  // text is 0..6 (11 columns + 4 > 12): a new last row
        CHECK(r.serialize() == "7;0,1,2,3,4,5,6;8");
    }
    {  // 10 rows accepted, 11 refused
        auto r = RackLayout({1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}}, 12, 10);
        CHECK(r.parse("0;1;2;3;4;5;6;7;8;9,10"));
        CHECK(!r.parse("0;1;2;3;4;5;6;7;8;9;10"));
        CHECK(!r.move(10, 10, 0, true));
        CHECK(r.setOwnDefault("0;1;2;3;4;5;6;7;8;9,10"));
    }
    if (failures == 0)
    {
        std::printf("T-S6.44-default: all passed\n");
    }
    return failures == 0 ? 0 : 1;
}
