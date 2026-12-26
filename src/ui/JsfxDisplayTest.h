#pragma once

// The self-test of JSFX displays (ui/JsfxDisplay.h; issue #568, round 193a), with LYNX's own small scripts: part of the JSFX
// format's test (--selftest, --jsfxtest <folder>). Its pictures go to `folder`.

#include <juce_core/juce_core.h>

namespace lynx
{
juce::String jsfxDisplayTest (const juce::File& folder); // "OK ..." or "ERROR ..."

// LYNX --jsfxshots <folder> with LYNX_JSFX_SHOT_LIST=<text file>: the plugin window's content of every script named there (a
// path a line; the first line is the folder they lie in, added to the JSFX folders of this profile: use one of its own), at
// 100, 150 and 200 %, after a second of a test tone. Returns a line per script: its display's size and its frame times.
juce::StringArray jsfxDisplayShots (const juce::File& list, const juce::File& folder);
} // namespace lynx
