// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.10 (Phase 27): the Terms page — docs/Terms.md read into topics and terms, and the Find rules of the
// Terms window (as mini-daw's Terms tab). JUCE-free, so it can be unit-tested.
// File form: "## <topic>", then per term "### <name>", its text (one or more lines), "Where: ..." and
// "See also: [Name](#anchor), ...". The anchor is the name in lower case with anything but letters and
// digits as '-' (the same rule scripts/md2html.py gives the headings).
#pragma once
#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace lmw::terms
{

struct Term
{
    std::string name, topic, text, where;
    std::vector<std::string> seeAlso;  // names of other terms
};

inline std::string anchor(std::string_view name)
{
    std::string out;
    for (const char c : name)
    {
        const auto u = static_cast<unsigned char>(c);
        if (std::isalnum(u) != 0)
        {
            out += static_cast<char>(std::tolower(u));
        }
        else if (!out.empty() && out.back() != '-')
        {
            out += '-';
        }
    }
    while (!out.empty() && out.back() == '-')
    {
        out.pop_back();
    }
    return out;
}

namespace detail
{
inline std::string_view trim(std::string_view s)
{
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
    {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
    {
        s.remove_suffix(1);
    }
    return s;
}

inline bool startsWith(std::string_view s, std::string_view p)
{
    return s.substr(0, p.size()) == p;
}

// "[Name](#anchor)" → "Name" (Spec S7.17: the text reads as plain text); also "[Name](Modules.md#...)" (S7.18).
inline std::string unlink(std::string_view s)
{
    std::string out;
    for (auto open = s.find('['); open != std::string_view::npos; open = s.find('['))
    {
        const auto close = s.find(']', open), paren = s.find(')', open);
        if (close == std::string_view::npos || s.substr(close, 2) != "](" || paren == std::string_view::npos)
        {
            out += s.substr(0, open + 1);  // a "[" that is no link
            s = s.substr(open + 1);
            continue;
        }
        out += s.substr(0, open);
        out += s.substr(open + 1, close - open - 1);
        s = s.substr(paren + 1);
    }
    out += s;
    return out;
}

inline std::string lower(std::string_view s)
{
    std::string out(s);
    for (auto& c : out)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}
}  // namespace detail

// All terms in file order (by topic). Lines before the first topic (the title, the intro) are skipped.
// Spec S7.17 (B): in a term's text a blank line starts a new paragraph ("\n\n" in `text`); a "- " line is a list
// item ("\n- item", one per line); an indented line after an item goes on with that item; other lines join the
// paragraph with a space; a link "[Name](#anchor)" in the text is just "Name". Lines after "Where:" up to a blank line
// or "See also:" go on with the Where line.
inline std::vector<Term> parse(std::string_view md)
{
    std::vector<Term> terms;
    std::string topic;
    enum class In
    {
        Para,
        Item,
        Where
    } in = In::Para;
    bool blank = false;  // a blank line since the last text line
    while (!md.empty())
    {
        const auto nl = md.find('\n');
        const auto raw = md.substr(0, nl);
        const auto line = detail::trim(raw);
        md = nl == std::string_view::npos ? std::string_view{} : md.substr(nl + 1);
        if (detail::startsWith(line, "### "))
        {
            terms.push_back({std::string(detail::trim(line.substr(4))), topic, {}, {}, {}});
            in = In::Para;
            blank = false;
        }
        else if (detail::startsWith(line, "## "))
        {
            topic = std::string(detail::trim(line.substr(3)));
        }
        else if (!terms.empty() && terms.back().topic == topic && !topic.empty())
        {
            auto& t = terms.back();
            if (line.empty())
            {
                blank = true;
                continue;
            }
            if (detail::startsWith(line, "Where:"))
            {
                t.where = detail::unlink(detail::trim(line.substr(6)));
                in = In::Where;
            }
            else if (detail::startsWith(line, "See also:"))
            {
                auto rest = line.substr(9);
                for (auto open = rest.find('['); open != std::string_view::npos; open = rest.find('['))
                {
                    const auto close = rest.find(']', open);
                    if (close == std::string_view::npos)
                    {
                        break;
                    }
                    t.seeAlso.emplace_back(rest.substr(open + 1, close - open - 1));
                    rest = rest.substr(close + 1);
                }
                in = In::Para;
            }
            else if (in == In::Where && !blank)
            {
                t.where += ' ';
                t.where += detail::unlink(line);
            }
            else if (detail::startsWith(line, "- "))
            {
                if (!t.text.empty())
                {
                    t.text += in != In::Item && blank ? "\n\n" : "\n";
                }
                t.text += "- ";
                t.text += detail::unlink(detail::trim(line.substr(2)));
                in = In::Item;
            }
            else
            {
                const bool indented = !raw.empty() && (raw.front() == ' ' || raw.front() == '\t');
                if (!t.text.empty())
                {
                    t.text += in == In::Item && indented && !blank ? " " : (blank || in == In::Item ? "\n\n" : " ");
                }
                t.text += detail::unlink(line);
                in = In::Para;
            }
            blank = false;
        }
    }
    return terms;
}

// Spec S7.10 Find: the terms containing `text` (any case, spaces at the ends ignored) in the name, the text or
// the Where line; those whose name has it first, then the others, each group in file order. Empty Find: none.
inline std::vector<const Term*> find(const std::vector<Term>& terms, std::string_view text)
{
    const auto want = detail::lower(detail::trim(text));
    std::vector<const Term*> byName, other;
    if (want.empty())
    {
        return {};
    }
    for (const auto& t : terms)
    {
        if (detail::lower(t.name).find(want) != std::string::npos)
        {
            byName.push_back(&t);
        }
        else if (detail::lower(t.text).find(want) != std::string::npos ||
                 detail::lower(t.where).find(want) != std::string::npos)
        {
            other.push_back(&t);
        }
    }
    byName.insert(byName.end(), other.begin(), other.end());
    return byName;
}

inline const Term* byName(const std::vector<Term>& terms, std::string_view name)
{
    const auto it = std::find_if(terms.begin(), terms.end(),
                                 [&](const Term& t)
                                 {
                                     return t.name == name;
                                 });
    return it != terms.end() ? &*it : nullptr;
}

}  // namespace lmw::terms
