#pragma once

// Round 193c (issue #548): the names of the files Tools › Convert audio files... writes. The pattern takes the export's
// wildcards that mean something for a file without a project (core/ExportNaming.h: the date, the time, the format, the
// rate, the bit depth) and three of its own: $name, $folder and $number. No JUCE: tests/Convert193cTests.inc.

#include <functional>
#include <string>
#include <string_view>

#include "core/ExportNaming.h"

namespace lynx::convert
{
inline constexpr std::size_t longestName = 255; // bytes, extension included: what Windows, macOS and Linux all take

inline constexpr exportnaming::Wildcard ownWildcards[] = {
    { "$name", TR_NOOP ("Name of the source file"), "Kick 01" },
    { "$folder", TR_NOOP ("Folder of the source file"), "Drums" },
    { "$number", TR_NOOP ("Number in the list"), "007" },
};

// the export's wildcards that need a project: they stay as typed here
inline const std::vector<std::string_view>& projectWildcards()
{
    static const std::vector<std::string_view> list { "$project", "$bpm", "$bpmunit", "$key", "$track", "$insert", "$pattern", "$take" };
    return list;
}

struct NameOf
{
    std::string name, folder; // the source's, without the extension
    int number = 1, count = 1; // its place in the list from 1, of how many ("007" of 250)
    exportnaming::Context format; // the date, the time and the new file's format
};

// The new file's name without its extension. A "$" in a file's own name is no wildcard; a "/" in the pattern is no folder
// (the window has its own choice for folders) and becomes "_" as in every name.
inline std::string newName (std::string_view pattern, const NameOf& source, std::size_t maxBytes = longestName - 5)
{
    auto digits = std::to_string (source.number);
    const auto width = std::to_string (source.count).size();
    while (digits.size() < width)
        digits.insert (digits.begin(), '0');

    // (the own wildcards first; a "$" in what they give is doubled, so the export's pass takes it for a plain "$")
    const auto literal = [] (std::string_view text) {
        std::string out;
        for (const auto ch : text)
            out += ch == '$' ? std::string ("$$") : std::string (1, ch);
        return out;
    };
    const auto blank = pattern.find_first_not_of (' ') == std::string_view::npos;
    const auto text = blank ? std::string_view ("$name") : pattern;
    std::string filled;
    for (std::size_t i = 0; i < text.size();)
    {
        if (text[i] != '$')
        {
            filled += text[i++];
            continue;
        }
        if (i + 1 < text.size() && text[i + 1] == '$')
        {
            filled += "$$";
            i += 2;
            continue;
        }
        const auto starts = [&] (std::string_view token) {
            if (text.size() - i - 1 < token.size())
                return false;
            for (std::size_t k = 0; k < token.size(); ++k)
            {
                const auto ch = text[i + 1 + k];
                if ((ch >= 'A' && ch <= 'Z' ? (char) (ch - 'A' + 'a') : ch) != token[k])
                    return false;
            }
            return true;
        };
        if (starts ("name"))
        {
            filled += literal (source.name);
            i += 5;
        }
        else if (starts ("folder"))
        {
            filled += literal (source.folder);
            i += 7;
        }
        else if (starts ("number"))
        {
            filled += digits;
            i += 7;
        }
        else
            filled += text[i++];
    }
    return exportnaming::sanitise (exportnaming::substitute (filled, source.format, 1, projectWildcards()), maxBytes);
}

// "Kick 01.flac", or with `copy` 2 "Kick 01 (2).flac": never longer than a file name may be, cut inside the name (at a whole
// character), so the number and the extension stay
inline std::string fileName (std::string name, const std::string& extension, int copy)
{
    const auto tail = (copy > 1 ? " (" + std::to_string (copy) + ")" : std::string()) + extension;
    const auto room = longestName > tail.size() ? longestName - tail.size() : 1;
    if (name.size() > room)
    {
        auto cut = room;
        while (cut > 0 && ((unsigned char) name[cut] & 0xC0) == 0x80)
            --cut;
        name.resize (cut);
        while (! name.empty() && (name.back() == ' ' || name.back() == '.'))
            name.pop_back();
    }
    return name + tail;
}

// The first free name from copy `from` ("" when there is none below 100000)
inline std::string freeName (const std::string& name, const std::string& extension, const std::function<bool (const std::string&)>& taken, int from = 1)
{
    for (int copy = from < 1 ? 1 : from; copy < 100000; ++copy)
        if (auto n = fileName (name, extension, copy); ! taken (n))
            return n;
    return {};
}
} // namespace lynx::convert
