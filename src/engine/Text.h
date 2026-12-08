#pragma once

#include <juce_core/juce_core.h>
#include "engine/SafeText.h"

namespace lynx
{
// JUCE treats char* literals as ASCII. All non-ASCII text goes through here.
inline juce::String utf8 (const char* text)
{
    return lynx::utf8text::toJuce (text);
}
} // namespace lynx
