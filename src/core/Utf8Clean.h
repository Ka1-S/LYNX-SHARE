#pragma once

// Round 190wc (quality audit 190we, B4-1): text that is not valid UTF-8 becomes valid, each bad piece one U+FFFD. FL's
// demo "Astes - Bien Duro" has an emoji cut in half in its comment (a lone UTF-16 surrogate, 0xD83D): imported as is,
// it became bytes that are not UTF-8, and saving the project failed its read-back check. The importers' UTF-16 decoders
// turn a lone surrogate into U+FFFD, and the .lynx writer passes every text through `valid` (a cheap scan when the text
// is fine, which it nearly always is). No JUCE: tests/Bugs035_190wcTests.inc.

#include <cstdint>
#include <string>
#include <string_view>

namespace lynx::utf8clean
{
// The length of the valid UTF-8 sequence at s[i] (1 to 4), or 0 when it is not one (a stray continuation byte, a cut
// sequence, an overlong form, a surrogate, a code point above U+10FFFF)
inline int sequenceAt (std::string_view s, std::size_t i) noexcept
{
    const auto c = (unsigned char) s[i];
    if (c < 0x80)
        return 1;
    const int extra = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
    if (extra < 0 || i + (std::size_t) extra >= s.size())
        return 0;
    std::uint32_t cp = extra == 1 ? (c & 0x1Fu) : extra == 2 ? (c & 0x0Fu) : (c & 0x07u);
    for (int k = 1; k <= extra; ++k)
    {
        const auto b = (unsigned char) s[i + (std::size_t) k];
        if ((b & 0xC0) != 0x80)
            return 0;
        cp = (cp << 6) | (b & 0x3Fu);
    }
    const std::uint32_t least[] = { 0, 0x80, 0x800, 0x10000 };
    if (cp < least[extra] || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        return 0;
    return extra + 1;
}

inline bool isValid (std::string_view s) noexcept
{
    for (std::size_t i = 0; i < s.size();)
    {
        const auto n = sequenceAt (s, i);
        if (n == 0)
            return false;
        i += (std::size_t) n;
    }
    return true;
}

// `s` as valid UTF-8: every byte that starts no valid sequence becomes U+FFFD (a cut 3-byte emoji: one U+FFFD per byte
// of it that is left, as browsers decode it)
inline std::string valid (std::string_view s)
{
    if (isValid (s))
        return std::string (s);
    std::string out;
    out.reserve (s.size() + 8);
    for (std::size_t i = 0; i < s.size();)
    {
        const auto n = sequenceAt (s, i);
        if (n == 0)
        {
            out += "\xEF\xBF\xBD";
            ++i;
            continue;
        }
        out.append (s.substr (i, (std::size_t) n));
        i += (std::size_t) n;
    }
    return out;
}
} // namespace lynx::utf8clean
