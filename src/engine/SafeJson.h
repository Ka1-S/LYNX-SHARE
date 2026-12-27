#pragma once

// Round 190wx (G-1, L-8): JSON from a file, the network or the clipboard is parsed through here, never with
// juce::JSON::parse directly. JUCE's parser (and juce::var's destructor) recurse once per nesting level, so 60,000
// '[' in a .lynx, a .dawproject's LYNX device state or a session message overflowed the stack. The text is scanned
// first (core/SafeLimits.h: one linear pass, no allocation) and refused as damaged past saferead::maxNesting levels.
// tests: the lint in --round190wxtest finds any other juce::JSON::parse in src/ (tests and checks excepted).

#include <juce_core/juce_core.h>

#include <cstring>

#include "core/SafeLimits.h"

namespace lynx::safejson
{
inline bool tooDeep (const juce::String& text)
{
    const auto* utf8 = text.toRawUTF8(); // (strlen: getNumBytesAsUTF8 decodes every character, as long as the scan took)
    return saferead::jsonNestingDepth (utf8, std::strlen (utf8)) > saferead::maxNesting;
}

inline juce::Result parse (const juce::String& text, juce::var& result)
{
    if (tooDeep (text))
    {
        result = juce::var();
        return juce::Result::fail (juce::String (saferead::damaged ("JSON nested more than 256 levels deep").c_str()));
    }
    return juce::JSON::parse (text, result);
}

// the value, or a void var when the text is not JSON or is nested too deep
inline juce::var parse (const juce::String& text)
{
    juce::var result;
    parse (text, result);
    return result;
}
} // namespace lynx::safejson
