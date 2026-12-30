// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.22 (Phase 118): every preset menu A–Z ignoring case; "Init" (the tab presets' empty start) stays first.
// Pure C++, unit-tested (test_instruments).
#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string_view>
#include <vector>

namespace lmw::presetorder
{

// a < b, A–Z ignoring the case of ASCII letters (UTF-8 bytes compare as they are); equal ignoring case: by bytes.
inline bool lessIgnoreCase(std::string_view a, std::string_view b) noexcept
{
    const auto n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto x = std::tolower(static_cast<unsigned char>(a[i]));
        const auto y = std::tolower(static_cast<unsigned char>(b[i]));
        if (x != y)
        {
            return x < y;
        }
    }
    return a.size() != b.size() ? a.size() < b.size() : a < b;
}

// The indexes of `list` (items with a .name) in menu order: A–Z ignoring case, an item named "Init" first.
template <class List>
std::vector<std::size_t> sorted(const List& list)
{
    std::vector<std::size_t> order(list.size());
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        order[i] = i;
    }
    std::stable_sort(order.begin(), order.end(),
                     [&](std::size_t a, std::size_t b)
                     {
                         const std::string_view x = list[a].name, y = list[b].name;
                         if ((x == "Init") != (y == "Init"))
                         {
                             return x == "Init";
                         }
                         return lessIgnoreCase(x, y);
                     });
    return order;
}

}  // namespace lmw::presetorder
