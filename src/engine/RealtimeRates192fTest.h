#pragma once

// Round 192f (discussion #577): a real-time export carries the device's own sample rate, also above 192 kHz: a tone played on
// a stand-in device at 44.1 to 384 kHz, the written file's rate, length and pitch read back, every format
// (src/engine/RealtimeRates192fTest.cpp; --rates192ftest, --selftest "rates192f"). `keep`: a folder for the files, to compare
// two builds. "OK" or "ERROR ...".

#include <juce_core/juce_core.h>

namespace lynx
{
juce::String realtimeRates192fSelfTest (juce::String& log, const juce::File& keep = {});
// 352.8 and 384 kHz offline: the Export window's WAV, FLAC and AIFF and their stems, Consolidate, a 384 kHz sample
juce::String dxdRates192fSelfTest (juce::String& log);
// a writer that stops before the end (JUCE's AIFF at 4 GB): the export and the stems say so, and the older file stays
juce::String cutOff192fSelfTest (juce::String& log);
}
