#pragma once

#include <optional>

#include <juce_core/juce_core.h>

namespace lynx
{
// Round 190zz-A: the current table's entry for a key, also when the entry is the English text itself (names a table keeps as
// they are: "Classic|Vintage"); nothing when the table has no such key (English in use: always nothing). ui/I18n.cpp
std::optional<juce::String> trEntry (const juce::String& english);
}
