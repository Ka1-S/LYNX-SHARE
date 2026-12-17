#pragma once

// Round 190zz-A (190zv decision O5): the shown text of one choice of a control (a menu button, its list, a radio, tabs) in
// a native editor. Short words are ambiguous out of context: Timeprism's Resolution "High" read ru "Верх" ("top": the word
// alone, as in an EQ's "High") on the menu button while its list showed "Высокое". One rule for the button and the list:
//   1. the choice as a whole phrase in its context, "@<parameter>: <choice>" (e.g. "@Resolution: High"), when the table has it;
//   2. else the choice's place in the translated list ("Low|Mid|High|Ultra" -> "Низкое|Среднее|Высокое|Ультра");
//   3. else the word alone.
// `find (key)` gives the table's text for a key, or nothing. No JUCE (tests/tests.cpp checks it on the embedded tables).

#include <optional>
#include <string>
#include <vector>

namespace lynx::choicetext
{
template <typename Find>
std::string shown (Find&& find, const std::string& context, const std::string& list, const std::vector<std::string>& labels, std::size_t o)
{
    if (o >= labels.size())
        return {};
    if (! context.empty())
        if (const std::optional<std::string> t = find ("@" + context + ": " + labels[o]))
            return *t;
    if (! list.empty())
        if (const std::optional<std::string> t = find (list))
        {
            std::vector<std::string> parts { std::string() };
            for (const auto ch : *t)
                if (ch == '|')
                    parts.emplace_back();
                else
                    parts.back() += ch;
            if (parts.size() == labels.size())
                return parts[o];
        }
    if (const std::optional<std::string> t = find (labels[o]))
        return *t;
    return labels[o];
}
} // namespace lynx::choicetext
