// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.48 (Phase 106): the Matrix tab's layout, without JUCE — groups (a unit's ports: the part of the port name
// before the dot, "vcf1.cutoff" -> "vcf1"), collapsed groups as one band, the lanes along an axis (a port or a band)
// and their positions, the lane at a position, and the short column labels.
#pragma once
#include <algorithm>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace lmw::ui::matrix
{

inline std::string group(std::string_view portName)
{
    return std::string(portName.substr(0, portName.find('.')));
}

// A lane along one axis: a port (port >= 0) or a collapsed group's band (port -1).
struct Lane
{
    int port = -1;
    std::string group;

    bool band() const noexcept
    {
        return port < 0;
    }

    bool operator==(const Lane&) const = default;
};

// The lanes of `ports` (in their order; names[k] the name of ports[k]): consecutive ports of a collapsed group become
// one band.
inline std::vector<Lane> lanes(const std::vector<int>& ports, const std::vector<std::string>& names,
                               const std::set<std::string>& collapsed)
{
    std::vector<Lane> out;
    for (std::size_t k = 0; k < ports.size(); ++k)
    {
        const auto g = group(names[k]);
        if (collapsed.count(g) != 0)
        {
            if (out.empty() || !out.back().band() || out.back().group != g)
            {
                out.push_back({-1, g});
            }
        }
        else
        {
            out.push_back({ports[k], g});
        }
    }
    return out;
}

// Each lane's start and, last, the end: a port lane `cell` wide, a band `band` wide.
inline std::vector<int> starts(const std::vector<Lane>& ls, int cell, int band)
{
    std::vector<int> s{0};
    for (const auto& l : ls)
    {
        s.push_back(s.back() + (l.band() ? band : cell));
    }
    return s;
}

// The lane at offset x (0 = the first lane's start), -1 outside.
inline int laneAt(const std::vector<int>& s, int x)
{
    if (s.size() < 2 || x < 0 || x >= s.back())
    {
        return -1;
    }
    return static_cast<int>(std::upper_bound(s.begin(), s.end(), x) - s.begin()) - 1;
}

inline int laneOf(const std::vector<Lane>& ls, int port)
{
    for (std::size_t k = 0; k < ls.size(); ++k)
    {
        if (ls[k].port == port)
        {
            return static_cast<int>(k);
        }
    }
    return -1;
}

// The offset that keeps [from, to) inside a view of `view` pixels scrolled to `scroll` (content `total`).
inline int scrollToShow(int scroll, int view, int total, int from, int to)
{
    if (to - scroll > view)
    {
        scroll = to - view;
    }
    if (from < scroll)
    {
        scroll = from;
    }
    return std::clamp(scroll, 0, std::max(0, total - view));
}

// C a: the two lines of a column header, shorter where the full names are cut off ("steps1.velocity" -> "st1" / "vel").
inline std::pair<std::string, std::string> shortLabel(std::string_view portName)
{
    const auto dot = portName.find('.');
    std::string unit(portName.substr(0, dot)), port(dot == std::string_view::npos ? "" : portName.substr(dot + 1));
    static const std::pair<const char*, const char*> units[]{
        {"steps", "st"}, {"mvca", "mv"}, {"additive", "add"}, {"formant", "form"}};
    for (const auto& [from, to] : units)
    {
        if (unit.rfind(from, 0) == 0)
        {
            unit = to + unit.substr(std::string_view(from).size());
            break;
        }
    }
    static const std::pair<const char*, const char*> ports[]{{"velocity", "vel"}, {"accent", "acc"}};
    for (const auto& [from, to] : ports)
    {
        if (port == from)
        {
            port = to;
            break;
        }
    }
    return {unit, port};
}

// The collapsed groups as text ("steps1 steps2", sorted) and back (unknown words are kept: a later version may know
// them).
inline std::string text(const std::set<std::string>& s)
{
    std::string out;
    for (const auto& g : s)
    {
        out += (out.empty() ? "" : " ") + g;
    }
    return out;
}

inline std::set<std::string> parse(std::string_view t)
{
    std::set<std::string> s;
    std::istringstream in{std::string(t)};
    for (std::string w; in >> w;)
    {
        if (w.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") == std::string::npos)
        {
            s.insert(w);
        }
    }
    return s;
}

}  // namespace lmw::ui::matrix
