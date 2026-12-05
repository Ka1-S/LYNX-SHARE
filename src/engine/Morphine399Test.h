#pragma once

// Round 190vd (issue #399, "Morphine plays only the last note of a chord; deleted notes keep sounding"): the live engine
// on a stand-in device plays a Morphine channel in Pattern mode (src/engine/Morphine399Test.cpp; --round190vdtest,
// --selftest "round190vd"). "OK" or "ERROR ...".

#include <functional>

#include <juce_core/juce_core.h>

namespace lynx
{
juce::String morphine399SelfTest (const std::function<void (const juce::String&)>& log = {}, bool full = true);
}
