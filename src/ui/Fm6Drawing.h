// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.50 (Phase 110, choice M a): where FM 6's operators stand in the drawing of an algorithm — carriers in the
// bottom row, each modulator one row above the operators it feeds, over their middle. Pure C++, unit-tested.
#pragma once
#include "dsp/Fm6.h"
#include <algorithm>
#include <array>
#include <functional>
#include <string>

namespace lmw::ui::fm6
{

struct Place
{
    float column = 0.0f;  // the box's middle, in columns (0.5 = the middle of the first)
    int row = 0;          // 0 = the carriers
};

struct Drawing
{
    std::array<Place, lmw::dsp::fm6Ops> place{};
    float columns = 1.0f;
    int rows = 1;
};

inline Drawing draw(const lmw::dsp::Fm6Plan& plan)
{
    constexpr int ops = lmw::dsp::fm6Ops;
    Drawing d;
    const auto feeds = [&plan](int from, int to)
    {
        return ((plan.feeds[static_cast<std::size_t>(from)] >> to) & 1u) != 0;
    };
    const auto targets = [&](int from)
    {
        int n = 0;
        for (int to = 0; to < ops; ++to)
        {
            n += feeds(from, to) ? 1 : 0;
        }
        return n;
    };
    float next = 0.0f;
    // An operator over the middle of what feeds only it; a leaf takes the next free column.
    std::function<void(int, int)> put = [&](int op, int row)
    {
        auto& at = d.place[static_cast<std::size_t>(op)];
        at.row = row;
        d.rows = std::max(d.rows, row + 1);
        float first = -1.0f, last = 0.0f;
        for (int m = 0; m < ops; ++m)
        {
            if (feeds(m, op) && targets(m) == 1)
            {
                put(m, row + 1);
                last = d.place[static_cast<std::size_t>(m)].column;
                first = first < 0.0f ? last : first;
            }
        }
        if (first < 0.0f)
        {
            first = last = next + 0.5f;
            next += 1.0f;
        }
        at.column = (first + last) * 0.5f;
    };
    for (int op = 0; op < ops; ++op)
    {
        if (lmw::dsp::fm6Carrier(plan, op))
        {
            put(op, 0);
        }
    }
    // One that feeds several: over the middle of them (in the 32 plans nothing feeds such an operator).
    for (int op = 0; op < ops; ++op)
    {
        if (targets(op) > 1)
        {
            float sum = 0.0f;
            int row = 0;
            for (int to = 0; to < ops; ++to)
            {
                if (feeds(op, to))
                {
                    sum += d.place[static_cast<std::size_t>(to)].column;
                    row = std::max(row, d.place[static_cast<std::size_t>(to)].row + 1);
                }
            }
            d.place[static_cast<std::size_t>(op)] = {sum / static_cast<float>(targets(op)), row};
            d.rows = std::max(d.rows, row + 1);
        }
    }
    d.columns = next;
    return d;
}

// "carrier", "modulates 1", "modulates 3, 4, 5", with ", feedback" for the plan's feedback operator.
inline std::string role(const lmw::dsp::Fm6Plan& plan, int op)
{
    std::string s;
    for (int to = 0; to < lmw::dsp::fm6Ops; ++to)
    {
        if (((plan.feeds[static_cast<std::size_t>(op)] >> to) & 1u) != 0)
        {
            s += (s.empty() ? "modulates " : ", ") + std::to_string(to + 1);
        }
    }
    if (s.empty())
    {
        s = "carrier";
    }
    if (plan.fbTo == op + 1)
    {
        s += plan.fbFrom == plan.fbTo ? ", feedback" : ", feedback from " + std::to_string(plan.fbFrom);
    }
    return s;
}

}  // namespace lmw::ui::fm6
