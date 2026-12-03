#pragma once

// Round 190us (issue #388, stabbing-emoji: "render the font in the actual font itself", WordCraft's font list): Settings ›
// General › Interface font draws every family of its list in that family, so a font can be picked by its looks. The faces
// load lazily, only when their row is painted (opening a list of 300+ families loads none of the others), and stay in a
// small cache (most recently drawn first). A face that can't draw its own name shows the name in the UI font:
//  - a character of the name has no glyph in it (an icon font, Noto Sans Syriac's Latin-less face, an emoji font);
//  - a symbol-encoded font (Windows' Wingdings, Webdings, Symbol, Marlett...): its cmap maps the private-use letters
//    U+F020..U+F0FF, and the shaper maps a plain letter to that symbol, so "Wingdings" would come out as pictures. A
//    letter whose glyph is the one of its U+F000 + code twin is such a mapping. (A text font with icons in that private
//    range, a Nerd Font, has its own letters: different glyphs, so it keeps its preview.)
// Plain logic: no JUCE (the UI side is theme::fontpreview in ui/Theme.cpp).

#include <cstddef>
#include <cstdint>
#include <list>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace lynx::fontpreview
{
// `glyphOf (codepoint)`: the face's nominal glyph for the code point, or nullopt. Spaces and other blanks are not needed.
template <typename GlyphOf>
bool showsOwnName (std::u32string_view name, GlyphOf&& glyphOf)
{
    auto letters = 0;
    for (const auto c : name)
    {
        if (c == U' ' || c == U'\t' || c == 0x00A0 || c == 0x3000)
            continue;
        const std::optional<std::uint32_t> glyph = glyphOf (c);
        if (! glyph.has_value() || *glyph == 0)
            return false; // (glyph 0 is .notdef)
        if (c >= 0x20 && c <= 0xFF)
        {
            const std::optional<std::uint32_t> twin = glyphOf ((char32_t) (0xF000 + c));
            if (twin.has_value() && *twin == *glyph)
                return false; // a symbol-encoded font: its letters are pictures
        }
        ++letters;
    }
    return letters > 0;
}

// A cache of at most `capacity` entries, the least recently used one dropped first.
template <typename Value>
class Lru
{
public:
    explicit Lru (std::size_t capacityIn) : capacity (capacityIn == 0 ? 1 : capacityIn) {}

    // The entry for `key`, now the most recently used one; nullptr when there is none.
    Value* find (const std::string& key)
    {
        const auto at = index.find (key);
        if (at == index.end())
            return nullptr;
        order.splice (order.begin(), order, at->second);
        return &at->second->second;
    }

    Value& put (const std::string& key, Value value)
    {
        if (auto* there = find (key))
            return *there = std::move (value);
        order.emplace_front (key, std::move (value));
        index[key] = order.begin();
        while (order.size() > capacity)
        {
            index.erase (order.back().first);
            order.pop_back();
        }
        return order.front().second;
    }

    std::size_t size() const noexcept { return order.size(); }
    void clear()
    {
        order.clear();
        index.clear();
    }

private:
    std::size_t capacity;
    std::list<std::pair<std::string, Value>> order; // most recently used first
    std::unordered_map<std::string, typename std::list<std::pair<std::string, Value>>::iterator> index;
};

// The faces the Interface font list keeps (a screen of rows is ~20; scrolling back finds the last few screens).
inline constexpr std::size_t cacheSize = 96;
} // namespace lynx::fontpreview
