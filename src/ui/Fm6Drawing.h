// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.50 (Phase 110, choice M a): where FM 6's operators stand in the drawing of an algorithm — carriers in the
// bottom row, each modulator one row above the operators it feeds, over their middle. Spec S5.52 (Phase 113): any plan
// of Custom too, its connections as text, and connecting and removing them. Pure C++, unit-tested.
#pragma once
#include "dsp/Fm6.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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

inline bool feeds(const lmw::dsp::Fm6Plan& plan, int from, int to) noexcept
{  // 0-based
    return ((plan.feeds[static_cast<std::size_t>(from)] >> to) & 1u) != 0;
}

// The drawing of the 32 algorithms.
inline Drawing drawTree(const lmw::dsp::Fm6Plan& plan)
{
    constexpr int ops = lmw::dsp::fm6Ops;
    Drawing d;
    const auto targets = [&](int from)
    {
        int n = 0;
        for (int to = 0; to < ops; ++to)
        {
            n += feeds(plan, from, to) ? 1 : 0;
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
            if (feeds(plan, m, op) && targets(m) == 1)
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
                if (feeds(plan, op, to))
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

// Any plan (S5.52): each operator one row above the highest it feeds; a row in the order of what it feeds, the boxes at
// least a column apart.
inline Drawing drawRows(const lmw::dsp::Fm6Plan& plan)
{
    constexpr int ops = lmw::dsp::fm6Ops;
    Drawing d;
    std::array<float, ops> wish{};
    for (int op = 0; op < ops; ++op)
    {
        int row = 0;
        for (int to = 0; to < op; ++to)
        {
            if (feeds(plan, op, to))
            {
                row = std::max(row, d.place[static_cast<std::size_t>(to)].row + 1);
            }
        }
        d.place[static_cast<std::size_t>(op)].row = row;
        d.rows = std::max(d.rows, row + 1);
    }
    for (int row = 0; row < d.rows; ++row)
    {
        std::vector<int> here;
        for (int op = 0; op < ops; ++op)
        {
            if (d.place[static_cast<std::size_t>(op)].row != row)
            {
                continue;
            }
            float sum = 0.0f;
            int n = 0;
            for (int to = 0; to < op; ++to)
            {
                if (feeds(plan, op, to))
                {
                    sum += d.place[static_cast<std::size_t>(to)].column;
                    ++n;
                }
            }
            wish[static_cast<std::size_t>(op)] = n > 0 ? sum / static_cast<float>(n) : static_cast<float>(here.size());
            here.push_back(op);
        }
        std::stable_sort(here.begin(), here.end(),
                         [&](int a, int b)
                         {
                             return wish[static_cast<std::size_t>(a)] < wish[static_cast<std::size_t>(b)];
                         });
        float before = -1e6f, off = 0.0f;
        for (const int op : here)
        {
            const float want = wish[static_cast<std::size_t>(op)];
            before = std::max(want, before + 1.0f);
            d.place[static_cast<std::size_t>(op)].column = before;
            off += before - want;
        }
        for (const int op : here)
        {
            d.place[static_cast<std::size_t>(op)].column -= off / static_cast<float>(here.size());
        }
    }
    float first = 1e6f, last = -1e6f;
    for (const auto& p : d.place)
    {
        first = std::min(first, p.column);
        last = std::max(last, p.column);
    }
    for (auto& p : d.place)
    {
        p.column += 0.5f - first;
    }
    d.columns = last - first + 1.0f;
    return d;
}

inline Drawing draw(const lmw::dsp::Fm6Plan& plan)
{
    bool tree = true;  // as the 32: only what feeds nothing is heard, nothing feeds an operator with two targets
    for (int op = 0; op < lmw::dsp::fm6Ops; ++op)
    {
        const unsigned to = plan.feeds[static_cast<std::size_t>(op)];
        tree = tree && lmw::dsp::fm6Carrier(plan, op) == (to == 0);
        for (int m = 0; m < lmw::dsp::fm6Ops; ++m)
        {
            tree = tree && !((to & (to - 1)) != 0 && feeds(plan, m, op));
        }
    }
    if (tree)
    {
        const auto d = drawTree(plan);
        bool apart = true;
        for (std::size_t a = 0; a < d.place.size(); ++a)
        {
            for (std::size_t b = 0; b < a; ++b)
            {
                apart = apart &&
                        (d.place[a].row != d.place[b].row || std::fabs(d.place[a].column - d.place[b].column) > 0.99f);
            }
        }
        if (apart)
        {
            return d;
        }
    }
    return drawRows(plan);
}

// How far (columns) the line from operator `from` to `to` bends sideways, so it passes no box on its way; 0: straight.
inline float bend(const Drawing& d, int from, int to)
{
    const auto &a = d.place[static_cast<std::size_t>(from)], &b = d.place[static_cast<std::size_t>(to)];
    float best = 0.0f;
    int fewest = 100;
    for (const float side : {0.0f, 1.3f, -1.3f, 2.4f, -2.4f})
    {
        int hits = 0;
        for (const auto& p : d.place)
        {
            if (p.row < a.row && p.row > b.row)
            {  // a quadratic curve: its middle point moves by half of `side`
                const float t = static_cast<float>(a.row - p.row) / static_cast<float>(a.row - b.row);
                const float x = a.column + (b.column - a.column) * t + 2.0f * t * (1.0f - t) * side;
                hits += std::fabs(x - p.column) < 0.45f ? 1 : 0;
            }
        }
        if (hits < fewest)
        {
            fewest = hits;
            best = side;
        }
    }
    return best;
}

// S5.52: adding and removing a connection. `to` 0-based, or toOut. A higher operator to a lower one bends it; to itself
// or a higher one is the (one) feedback.
inline constexpr int toOut = -1;

inline lmw::dsp::Fm6Plan connected(lmw::dsp::Fm6Plan p, int from, int to) noexcept
{
    if (to == toOut)
    {
        p.heard = static_cast<std::uint8_t>(p.heard | (1u << from));
    }
    else if (to < from)
    {
        auto& f = p.feeds[static_cast<std::size_t>(from)];
        f = static_cast<std::uint8_t>(f | (1u << to));
    }
    else
    {
        p.fbFrom = from + 1;
        p.fbTo = to + 1;
    }
    return p;
}

inline bool isConnected(const lmw::dsp::Fm6Plan& p, int from, int to) noexcept
{
    return connected(p, from, to) == p;
}

inline lmw::dsp::Fm6Plan removed(lmw::dsp::Fm6Plan p, int from, int to) noexcept
{
    if (to == toOut)
    {
        p.heard = static_cast<std::uint8_t>(p.heard & ~(1u << from));
    }
    else if (to < from)
    {
        auto& f = p.feeds[static_cast<std::size_t>(from)];
        f = static_cast<std::uint8_t>(f & ~(1u << to));
    }
    else if (p.fbFrom == from + 1 && p.fbTo == to + 1)
    {
        p.fbFrom = p.fbTo = 0;
    }
    return p;
}

// The setting names of fm6.routeN: "none", "Out", "to 1", "to 1 Out", "to 2" ...
inline std::string routeName(int route)
{
    std::string s = route > 1 ? "to" : "";
    for (int to = 0; (route >> (to + 1)) != 0; ++to)
    {
        if (((route >> (to + 1)) & 1) != 0)
        {
            s += " " + std::to_string(to + 1);
        }
    }
    if ((route & 1) != 0)
    {
        s += s.empty() ? "Out" : " Out";
    }
    return s.empty() ? "none" : s;
}

// The whole plan as text: "6>5 5>3 3>out fb 6>6"; "none" without any connection.
inline std::string routeText(const lmw::dsp::Fm6Plan& p)
{
    std::string s;
    const auto add = [&s](const std::string& t)
    {
        s += (s.empty() ? "" : " ") + t;
    };
    for (int from = lmw::dsp::fm6Ops - 1; from >= 0; --from)
    {
        for (int to = from - 1; to >= 0; --to)
        {
            if (feeds(p, from, to))
            {
                add(std::to_string(from + 1) + ">" + std::to_string(to + 1));
            }
        }
        if (lmw::dsp::fm6Carrier(p, from))
        {
            add(std::to_string(from + 1) + ">out");
        }
    }
    if (p.fbFrom > 0)
    {
        add("fb " + std::to_string(p.fbFrom) + ">" + std::to_string(p.fbTo));
    }
    return s.empty() ? "none" : s;
}

inline std::optional<lmw::dsp::Fm6Plan> parseRoute(std::string_view text)
{
    lmw::dsp::Fm6Plan p;
    p.heard = 0;
    p.fbFrom = p.fbTo = 0;
    std::istringstream in{std::string(text)};
    std::string word;
    bool feedback = false, any = false;
    const auto op = [](const std::string& s)
    {
        return s.size() == 1 && s[0] >= '1' && s[0] <= '6' ? s[0] - '1' : -1;
    };
    while (in >> word)
    {
        std::transform(word.begin(), word.end(), word.begin(),
                       [](unsigned char c)
                       {
                           return static_cast<char>(std::tolower(c));
                       });
        if (word == "none" && !any)
        {
            any = true;
            continue;
        }
        any = true;
        if (word == "fb" && !feedback && p.fbFrom == 0)
        {
            feedback = true;
            continue;
        }
        const auto at = word.find('>');
        const int from = at == std::string::npos ? -1 : op(word.substr(0, at));
        const std::string target = at == std::string::npos ? "" : word.substr(at + 1);
        const int to = target == "out" && !feedback ? toOut : op(target);
        if (from < 0 || (to < 0 && target != "out") || (target == "out" && feedback) ||
            (to >= 0 && (feedback ? to < from : to >= from)))
        {
            return std::nullopt;
        }
        p = connected(p, from, to);
        feedback = false;
    }
    if (!any || feedback)
    {
        return std::nullopt;
    }
    return p;
}

// "carrier", "modulates 1", "modulates 3, 4, 5", with ", feedback" for the plan's feedback operator.
inline std::string role(const lmw::dsp::Fm6Plan& plan, int op)
{
    std::string s;
    for (int to = 0; to < lmw::dsp::fm6Ops; ++to)
    {
        if (feeds(plan, op, to))
        {
            s += (s.empty() ? "modulates " : ", ") + std::to_string(to + 1);
        }
    }
    const bool heard = lmw::dsp::fm6Carrier(plan, op);
    if (s.empty())
    {
        s = heard ? "carrier" : "";
    }
    else if (heard)
    {
        s = "heard, " + s;  // S5.52
    }
    if (((lmw::dsp::fm6Reaching(plan) >> op) & 1u) == 0)
    {
        s += s.empty() ? "not connected" : " (not heard)";
    }
    else if (s.empty())
    {
        s = "feedback only";
    }
    if (plan.fbTo == op + 1)
    {
        s += plan.fbFrom == plan.fbTo ? ", feedback" : ", feedback from " + std::to_string(plan.fbFrom);
    }
    return s;
}

}  // namespace lmw::ui::fm6
