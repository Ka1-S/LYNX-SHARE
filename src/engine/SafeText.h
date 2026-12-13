#pragma once

// Round 190wx (W6-I-2): juce::String from std::string bytes that may come from outside LYNX, safely: up to the first NUL
// (as the old single-argument fromUTF8 read them), with a length, and repaired when they are not valid UTF-8 (see
// core/Utf8Text.h for why the single-argument form overflowed the heap). Use it instead of
// lynx::utf8text::toJuce (s); tools/safe_fromutf8.py rewrites those calls.

#include <juce_core/juce_core.h>

#include <concepts>
#include <limits>
#include <type_traits>
#include <string_view>

#include "core/Utf8Text.h"

namespace lynx::utf8text
{
inline juce::String toJuce (std::string_view bytes)
{
    if (const auto nul = bytes.find ('\0'); nul != std::string_view::npos)
        bytes = bytes.substr (0, nul);
    if (bytes.empty())
        return {};
    if (bytes.size() > (std::size_t) std::numeric_limits<int>::max())
        bytes = bytes.substr (0, (std::size_t) std::numeric_limits<int>::max());
    if (valid (bytes))
        return juce::String::fromUTF8 (bytes.data(), (int) bytes.size());
    const auto fixed = repaired (bytes);
    return juce::String::fromUTF8 (fixed.data(), (int) fixed.size());
}

inline juce::String toJuce (const char* bytes)
{
    return bytes == nullptr ? juce::String() : toJuce (std::string_view (bytes));
}

// any other string type with a char c_str() (lynx::CowString, std::filesystem::path on POSIX, …)
template <typename Text>
    requires (! std::is_convertible_v<const Text&, std::string_view> && ! std::is_convertible_v<const Text&, const char*>
              && requires (const Text& t) { { t.c_str() } -> std::convertible_to<const char*>; })
inline juce::String toJuce (const Text& text)
{
    return toJuce (text.c_str());
}
} // namespace lynx::utf8text
