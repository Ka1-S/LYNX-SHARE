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
// LYNX_JSFX_SHOT_MODE=sweep: 100 % only, a quarter of a second each; =openings: no pictures, every script opened, switched to
// its sliders and closed at random moments, three rounds, with the memory and the threads after each; =audio: no pictures, the
// time of 128-sample blocks of the listed scripts together, on a thread of its own, without and with their displays.
// =silent: the pictures without the test tone.
juce::StringArray jsfxDisplayShots (const juce::File& list, const juce::File& folder);

// LYNX --jsfxtest <folder> with LYNX_JSFX_QUIT_MS=<n>: a display that waits n ms (0: for ever, below 0: until static data goes) for a file is closed after a
// moment and left behind; LYNX quits after that. "OK ..." when it was left behind.
juce::String jsfxDisplayLeftWaiting (const juce::File& folder, int ms);
} // namespace lynx
