// SPDX-License-Identifier: AGPL-3.0-or-later
// Patch files (Spec S7): plain, hand-editable text.
//
//   # LMW-Synth patch
//   format = 1
//   state_version = 3
//   name = Fat bass
//
//   [parameters]
//   vcf1.cutoff = 1800        # 1.80 kHz      ('#' at the start or after a space: a comment, not in [notes])
//   vco1.wave = Saw
//
//   [cables]
//   vco1.fm = env2.out@0.5+lfo1.out   # input = pins (output[@level], summed), as in the saved state (PatchText.h,
//   S5.14)
//
//   [schematic]                   # only when the Schematic tab's blocks were moved (Spec S6.7)
//   lfo2 = 110, 56                # block = x, y (canvas units)
//
//   [layer]                       # Spec S5.33: the LAYER's whole sound, only when one is chosen
//   name = Choir (aah)
//   vco1.wave = Saw
//
//   [layer cables]
//   vcf1.cutoff = lfo1.out@0.2
//
//   [scale]                       # Spec S5.55: the scale, its Scala files line by line (Scale.h)
//   name = Maqam Rast
//   scl = 351.
//
//   [notes]
//   Free text, kept exactly - also lines that start with '#' or '['. Always the last section.
//
// Pure C++ (no JUCE): the processor turns parameters into text and back.
#pragma once
#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lmw::patchfile
{

inline constexpr int currentFormat = 1;

struct Parameter
{
    std::string id, value, comment;  // comment: written after '#', ignored when reading
};

struct Patch
{
    int format = currentFormat;
    int stateVersion = 0;  // parameter / port names of this state version (StateMigration.h)
    std::string name;
    std::vector<Parameter> parameters;
    std::vector<std::pair<std::string, std::string>> cables;     // input, output
    std::vector<std::pair<std::string, std::string>> schematic;  // block id, "x, y" (Spec S6.7); empty = default

    struct Layer
    {  // Spec S5.33: the LAYER's sound
        std::string name;
        std::vector<Parameter> parameters;
        std::vector<std::pair<std::string, std::string>> cables;
    };

    std::optional<Layer> layer;  // none = no layer (Off)
    std::string playerFile;      // Spec S5.37: the PLAYER's MIDI file (path), empty = none
    std::string drums;           // Spec S5.39: the DRUMS pattern ("t1 = x..." lines), empty = none
    std::string steps;           // Spec S5.49: the STEPS pattern ("t1 = C4/8 ..." lines), empty = none
    std::string scale;           // Spec S5.55: the scale (Scale.h scaleText()), empty = none
    std::string notes;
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

inline int toInt(std::string_view s, int fallback)
{
    int v = 0;
    bool any = false;
    for (char c : s)
    {
        if (c < '0' || c > '9')
        {
            return fallback;
        }
        v = v * 10 + (c - '0');
        any = true;
        if (v > 1000000)
        {
            return fallback;
        }
    }
    return any ? v : fallback;
}
}  // namespace detail

inline std::string write(const Patch& p)
{
    std::string out = "# LMW-Synth patch\n";
    out += "format = " + std::to_string(p.format) + "\n";
    out += "state_version = " + std::to_string(p.stateVersion) + "\n";
    // A name is one line; line breaks would end it early.
    std::string name;
    for (char c : p.name)
    {
        name += (c == '\n' || c == '\r') ? ' ' : c;
    }
    out += "name = " + name + "\n";
    if (!p.playerFile.empty())
    {
        out += "player_file = " + p.playerFile + "\n";  // S5.37
    }
    out += "\n[parameters]\n";
    for (const auto& prm : p.parameters)
    {
        out += prm.id + " = " + prm.value;
        if (!prm.comment.empty())
        {
            out += "    # " + prm.comment;
        }
        out += "\n";
    }
    out += "\n[cables]\n";
    for (const auto& [in, from] : p.cables)
    {
        out += in + " = " + from + "\n";
    }
    if (!p.schematic.empty())
    {
        out += "\n[schematic]\n";
        for (const auto& [id, at] : p.schematic)
        {
            out += id + " = " + at + "\n";
        }
    }
    if (p.layer)
    {
        std::string layerName;
        for (char c : p.layer->name)
        {
            layerName += (c == '\n' || c == '\r') ? ' ' : c;
        }
        out += "\n[layer]\nname = " + layerName + "\n";
        for (const auto& prm : p.layer->parameters)
        {
            out += prm.id + " = " + prm.value + "\n";
        }
        out += "\n[layer cables]\n";
        for (const auto& [in, from] : p.layer->cables)
        {
            out += in + " = " + from + "\n";
        }
    }
    if (!p.drums.empty())
    {
        out += "\n[drums]\n" + p.drums;  // S5.39 (its lines end with a newline)
    }
    if (!p.steps.empty())
    {
        out += "\n[steps]\n" + p.steps;  // S5.49 (its lines end with a newline)
    }
    if (!p.scale.empty())
    {
        out += "\n[scale]\n" + p.scale;  // S5.55 (its lines end with a newline)
    }
    out += "\n[notes]\n" + p.notes;
    return out;
}

// Reads what it understands (sections it does not know are skipped); returns nothing if this is not an LMW-Synth patch
// (no "format" line before the first section) or its format is newer than this program.
inline std::optional<Patch> parse(std::string_view text)
{
    Patch p;
    p.format = 0;
    enum class Section
    {
        Header,
        Parameters,
        Cables,
        Schematic,
        Layer,
        LayerCables,
        Drums,
        Steps,
        Scale,
        Unknown
    } section = Section::Header;
    while (!text.empty())
    {
        const auto nl = text.find('\n');
        std::string_view raw = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        if (!raw.empty() && raw.back() == '\r')
        {
            raw.remove_suffix(1);
        }
        const auto line = detail::trim(raw);
        if (line == "[notes]")
        {  // the rest of the file, verbatim
            p.notes = std::string(text);
            break;
        }
        if (line == "[parameters]")
        {
            section = Section::Parameters;
            continue;
        }
        if (line == "[cables]")
        {
            section = Section::Cables;
            continue;
        }
        if (line == "[schematic]")
        {
            section = Section::Schematic;
            continue;
        }
        if (line == "[layer]")
        {
            section = Section::Layer;
            if (!p.layer)
            {
                p.layer.emplace();
            }
            continue;
        }  // S5.33
        if (line == "[layer cables]")
        {
            section = Section::LayerCables;
            if (!p.layer)
            {
                p.layer.emplace();
            }
            continue;
        }
        if (line == "[drums]")
        {
            section = Section::Drums;
            continue;
        }  // S5.39
        if (line == "[steps]")
        {
            section = Section::Steps;
            continue;
        }  // S5.49
        if (line == "[scale]")
        {
            section = Section::Scale;
            continue;
        }  // S5.55
        if (section == Section::Scale && !(line.size() >= 2 && line.front() == '['))
        {  // S5.55: kept whole (a Scala line may hold a '#')
            if (!line.empty() && line.front() != '#')
            {
                p.scale += std::string(raw) + "\n";
            }
            continue;
        }
        if (section == Section::Steps)
        {  // S5.49: kept whole ("C#4" holds a '#')
            if (!line.empty() && line.front() != '#')
            {
                p.steps += std::string(line) + "\n";
            }
            continue;
        }
        if (line.size() >= 2 && line.front() == '[' && line.back() == ']')
        {
            section = Section::Unknown;
            continue;
        }  // newer: skipped
        std::string_view content = line;
        for (auto hash = content.find('#'); hash != std::string_view::npos; hash = content.find('#', hash + 1))
        {  // S5.55: only at the start or after a space ("keys.root = F#")
            if (hash == 0 || content[hash - 1] == ' ' || content[hash - 1] == '\t')
            {
                content = content.substr(0, hash);
                break;
            }
        }
        const auto eq = content.find('=');
        if (eq == std::string_view::npos)
        {
            continue;
        }
        const std::string key(detail::trim(content.substr(0, eq)));
        const std::string value(detail::trim(content.substr(eq + 1)));
        if (key.empty())
        {
            continue;
        }
        switch (section)
        {
            case Section::Header:
                if (key == "format")
                {
                    p.format = detail::toInt(value, -1);
                }
                else if (key == "state_version")
                {
                    p.stateVersion = detail::toInt(value, 0);
                }
                else if (key == "name")
                {
                    // The name may contain '#': take it from the raw line.
                    const auto rawEq = raw.find('=');
                    p.name = std::string(detail::trim(raw.substr(rawEq + 1)));
                }
                else if (key == "player_file")
                {  // S5.37 (a path may hold '#': the raw line)
                    p.playerFile = std::string(detail::trim(raw.substr(raw.find('=') + 1)));
                }
                break;
            case Section::Parameters: p.parameters.push_back({key, value, {}}); break;
            case Section::Cables: p.cables.emplace_back(key, value); break;
            case Section::Schematic: p.schematic.emplace_back(key, value); break;
            case Section::Layer:
                if (key == "name")
                {
                    p.layer->name = std::string(detail::trim(raw.substr(raw.find('=') + 1)));
                }
                else
                {
                    p.layer->parameters.push_back({key, value, {}});
                }
                break;
            case Section::LayerCables: p.layer->cables.emplace_back(key, value); break;
            case Section::Drums: p.drums += key + " = " + value + "\n"; break;
            case Section::Scale:
            case Section::Unknown: break;
        }
    }
    if (p.format < 1 || p.format > currentFormat)
    {
        return std::nullopt;
    }
    return p;
}

}  // namespace lmw::patchfile
