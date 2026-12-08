#pragma once

// Round 190wx (W6-I-2): UTF-8 bytes from outside LYNX (a relay's control frame, a file's names, a plugin's strings) made
// safe to hand to JUCE. juce::String::fromUTF8 (ptr) without a length sizes its buffer from the characters it decodes and
// then copies the raw bytes: an overlong or broken sequence (0xC1 0x81 decodes to one character but is two bytes)
// wrote past the end of the heap block (ASan: heap-buffer-overflow in CharPointer_UTF8::writeAll). No JUCE here: the
// check and the repair are plain byte rules (RFC 3629: no overlong forms, no surrogates, nothing past U+10FFFF).

#include <cstddef>
#include <string>
#include <string_view>

namespace lynx::utf8text
{
// The length of the valid UTF-8 sequence at text[i] (1…4), or 0 when the bytes there are not one.
inline std::size_t sequenceAt (std::string_view text, std::size_t i) noexcept
{
    const auto first = static_cast<unsigned char> (text[i]);
    if (first < 0x80)
        return 1;
    std::size_t extra = 0;
    unsigned char secondMin = 0x80, secondMax = 0xbf;
    if (first >= 0xc2 && first <= 0xdf)
        extra = 1;
    else if (first >= 0xe0 && first <= 0xef)
    {
        extra = 2;
        if (first == 0xe0)
            secondMin = 0xa0;
        if (first == 0xed)
            secondMax = 0x9f;
    }
    else if (first >= 0xf0 && first <= 0xf4)
    {
        extra = 3;
        if (first == 0xf0)
            secondMin = 0x90;
        if (first == 0xf4)
            secondMax = 0x8f;
    }
    else
        return 0;
    if (text.size() - i <= extra)
        return 0;
    const auto second = static_cast<unsigned char> (text[i + 1]);
    if (second < secondMin || second > secondMax)
        return 0;
    for (std::size_t j = 2; j <= extra; ++j)
    {
        const auto c = static_cast<unsigned char> (text[i + j]);
        if (c < 0x80 || c > 0xbf)
            return 0;
    }
    return extra + 1;
}

inline bool valid (std::string_view text) noexcept
{
    for (std::size_t i = 0; i < text.size();)
    {
        const auto n = sequenceAt (text, i);
        if (n == 0)
            return false;
        i += n;
    }
    return true;
}

// The text with every byte that does not start a valid sequence replaced by U+FFFD (what a browser shows)
inline std::string repaired (std::string_view text)
{
    std::string out;
    out.reserve (text.size());
    for (std::size_t i = 0; i < text.size();)
    {
        if (const auto n = sequenceAt (text, i); n > 0)
        {
            out.append (text.data() + i, n);
            i += n;
        }
        else
        {
            out += "\xEF\xBF\xBD";
            ++i;
        }
    }
    return out;
}
} // namespace lynx::utf8text
