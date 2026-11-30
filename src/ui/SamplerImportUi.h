#pragma once

// Opening other samplers' instruments (.dwp / .dwb DirectWave programs and banks, .gig GigaStudio instruments, .nki
// Kontakt instruments: core/SamplerImport.h) from the Browser, a drop on the Channel Rack or a double click (round
// 190ii, issue #149). The file becomes a DirectWave channel; a .gig with several instruments asks which one; the
// import runs off the message thread (a library's samples are written out as WAV files) and a dialog reports what
// could not be brought over.

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/SamplerImport.h"
#include "engine/AudioEngine.h"

namespace lynx
{
// .dwp, .dwb, .gig, .nki
bool isSamplerInstrumentFile (const juce::File& file);
// isSamplerInstrumentFile and the SoundFonts (.sf2 / .sf3), which open as DirectWave programs on request only (the
// Browser's "Open in DirectWave", DirectWave's "Open program / bank...": round 190sx)
bool opensAsDirectWaveProgram (const juce::File& file);
// Into DirectWave channel `channel` when it is one (its mixer track, levels and notes stay), else a new channel
void openSamplerInstrumentFile (AudioEngine& engine, const juce::File& file, int channel = -1);
// The import's file access for `source` (its audio written under %APPDATA%\LYNX\imported-samples\<file>) and its report
// dialog (shown when something was left out or nothing was imported)
msimport::Access samplerImportAccess (const juce::File& source);
void showSamplerImportReport (const juce::File& file, const msimport::Report& report, bool imported);
} // namespace lynx
