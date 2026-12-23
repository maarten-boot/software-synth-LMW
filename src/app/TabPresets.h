// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.5 (Phase 80; user 2026-12-13): the user's own presets of the Additive and the Drums tab, one small text
// file each in Documents/LMW-Synth Presets/ADDITIVE or DRUMS, as the panels' module presets:
//
//   # LMW-Synth module preset
//   format = 1
//   module = additive
//   name = My recorder
//   additive.level1 = 1
//   ...
//
// Keys are full parameter IDs (as the built-in Additive presets and patch files), for DRUMS also seq.tempo and the
// pattern lines t1 ... t8 (as in patch files). Values are texts as in patch files. Pure C++, no JUCE (T-S7.5-tabs).
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lmw::tabpresets
{

struct Preset
{
    std::string name;
    std::vector<std::pair<std::string, std::string>> values;  // key ("additive.level1", "t1") -> value text
};

inline std::string write(std::string_view module, const Preset& p)
{
    std::string out = "# LMW-Synth module preset (hand-editable; values as in patch files)\nformat = 1\nmodule = ";
    out += module;
    out += "\nname = " + p.name + "\n";
    for (const auto& [key, value] : p.values)
    {
        out += key + " = " + value + "\n";
    }
    return out;
}

// Refused (nullopt, *error set): no "format = 1", no or another "module". Ignored: '#' comments, blank lines, CR.
// A key given twice: the last counts. Without a name line the name is empty (the caller uses the file name).
inline std::optional<Preset> parse(std::string_view module, std::string_view text, std::string* error = nullptr)
{
    auto fail = [error](const char* why)
    {
        if (error != nullptr)
        {
            *error = why;
        }
        return std::optional<Preset>();
    };
    auto trim = [](std::string_view s)
    {
        const auto a = s.find_first_not_of(" \t\r");
        if (a == std::string_view::npos)
        {
            return std::string_view{};
        }
        return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
    };
    Preset p;
    bool format = false, hasModule = false;
    while (!text.empty())
    {
        const auto nl = text.find('\n');
        const auto line = trim(text.substr(0, nl));
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        if (line.empty() || line.front() == '#')
        {
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string_view::npos)
        {
            continue;
        }
        const auto key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (key == "format")
        {
            if (value != "1")
            {
                return fail("This preset was made by a newer LMW-Synth (format is not 1).");
            }
            format = true;
        }
        else if (key == "module")
        {
            if (value != module)
            {
                return fail("This preset is for another kind of module.");
            }
            hasModule = true;
        }
        else if (key == "name")
        {
            p.name = std::string(value);
        }
        else if (!key.empty())
        {
            bool found = false;
            for (auto& kv : p.values)
            {
                if (kv.first == key)
                {
                    kv.second = std::string(value);
                    found = true;
                }
            }
            if (!found)
            {
                p.values.emplace_back(std::string(key), std::string(value));
            }
        }
    }
    if (!format)
    {
        return fail("Not an LMW-Synth module preset (no \"format = 1\" line).");
    }
    if (!hasModule)
    {
        return fail("The preset does not say which module it is for (no \"module =\" line).");
    }
    return p;
}

}  // namespace lmw::tabpresets
