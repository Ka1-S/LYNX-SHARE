// libFuzzer: Standard MIDI files (.mid) as LYNX opens and imports them, round 190yb: JUCE's MidiFile through
// engine/MidiFileIo, then FL's "Import MIDI data" rules (core/MidiImport). See FuzzCommon.h.
#include "FuzzCommon.h"

#include "core/MidiImport.h"
#include "engine/MidiFileIo.h"

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    if (size < 1)
        return 0;
    const auto flags = data[0];
    try
    {
        juce::String error;
        const auto parsed = MidiFileIo::parseBytes (data + 1, size - 1, error);
        if (! parsed)
            return 0;
        (void) midiimport::tracksWithContent (*parsed);
        midiimport::Options options;
        options.newProject = true;
        options.perTrack = (flags & 1) != 0;
        options.realign = (flags & 2) != 0;
        options.zeroVelocityNotes = (flags & 4) != 0;
        options.midiOut = (flags & 8) != 0;
        options.controller = (flags & 16) != 0 ? (int) (flags >> 5) * 16 + 1 : -1;
        (void) midiimport::groups (*parsed, options);
        (void) midiimport::controllerEvents (*parsed, options);
        Song song;
        std::string importError;
        (void) midiimport::importInto (song, *parsed, options, "fuzz", importError);
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
