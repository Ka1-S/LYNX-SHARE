#pragma once

// Round 190uz (issue #397, "the export sounds thinner than playback"): a vocal through FL natives on the Master (Fruity
// Compressor, Maximus off, EQUO, Parametric EQ 2, Fruity Limiter, Emphasizer), playback on a stand-in device against the
// exports at 44.1 / 48 kHz (src/engine/Export397Test.cpp; --round190uztest, --selftest "round190uz"). `project`: a .flp /
// .lynx to compare instead. `full`: more block sizes and the report part (rates, "HQ for all plugins" on and off, each
// effect alone). "OK" or "ERROR ...".

#include <functional>

#include <juce_core/juce_core.h>

namespace lynx
{
juce::String export397SelfTest (const std::function<void (const juce::String&)>& log = {}, const juce::String& project = {}, bool full = true);
}
