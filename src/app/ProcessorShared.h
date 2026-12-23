// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S2.5: what the PluginProcessor*.cpp files share (moved from PluginProcessor.cpp).
#pragma once
#include "PluginProcessor.h"
#include <string>
#include <vector>

namespace
{
// "in=pins;in=pins" (PatchText.h) <-> pairs, as patch files keep cables.
inline std::vector<std::pair<std::string, std::string>> cablePairs(const std::string& text)
{
    std::vector<std::pair<std::string, std::string>> out;
    std::string_view rest(text);
    while (!rest.empty())
    {
        const auto semi = rest.find(';');
        const auto item = rest.substr(0, semi);
        rest = semi == std::string_view::npos ? std::string_view{} : rest.substr(semi + 1);
        if (const auto eq = item.find('='); eq != std::string_view::npos)
        {
            out.emplace_back(std::string(item.substr(0, eq)), std::string(item.substr(eq + 1)));
        }
    }
    return out;
}

inline std::string joinCables(const std::vector<std::pair<std::string, std::string>>& pairs)
{
    std::string t;
    for (const auto& [in, from] : pairs)
    {
        if (!t.empty())
        {
            t += ';';
        }
        t += in + "=" + from;
    }
    return t;
}
}  // namespace

using APVTS = juce::AudioProcessorValueTreeState;
