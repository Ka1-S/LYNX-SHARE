#pragma once

// Round 190vi (issue #400, Windows: "Export failed / … could not be written" when the folder or file name has ä ö ü): every
// export and save of the app into folders and files named with ä ö ü ß é, CJK and an emoji — the mix in WAV (with its
// loop and markers), FLAC, AIFF, MP3, OGG, the stems, MIDI, .lynx, .flp (and its zip), .als, .dawproject, .flm, Render
// to audio, Freeze, an SFZ and its sample read back (src/engine/UnicodePath190viTest.cpp; --round190vitest,
// --selftest "round190vi"). "OK" or "ERROR ...".

#include <functional>

#include <juce_core/juce_core.h>

namespace lynx
{
juce::String unicodePath190viSelfTest (const std::function<void (const juce::String&)>& log = {});
}
