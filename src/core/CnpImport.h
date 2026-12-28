#pragma once

// Cakewalk Next project (.cnp) import, round 192f (issue #545). A LYNX-own import (FL Studio has none); the reader is
// core/CnpFormat.h. The song becomes a Simple-workflow project (core/SimpleTracks.h), one track per Next track, an
// ordinary FL-style project that every layout and export reads:
//  - tempo, meter, song name;
//  - an audio track -> an Audio track whose clips are audio clips of the files in the project's Audio folder, at their
//    places, with the part of the file each plays (start and length) and their fades; a clip longer than its part of the
//    file loops it in Next: one clip for each round here;
//  - a MIDI track -> an Instrument track whose clips are patterns with their notes (LYNX's built-in synth, a preset chosen
//    by the track's name: Next's instruments are plug-ins). Next writes a played note on every MIDI channel: one is kept;
//  - each track's fader, pan and mute on its insert / track (a folder's fader and mute join its tracks'). The fader's
//    scale is not published: it is approximated from four fader settings of known level (+6, 0, -6 and -20 dB), and the
//    report says so;
//  - the master's fader and pan on the Master.
// Everything else is listed in the report: plug-ins and Next's own effects, automation, buses and sends (the tracks play
// to the Master), the folders themselves and their pan, clips stretched to the song's tempo (placed at their length, not
// stretched), notes only on MIDI channel 16.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/CnpFormat.h"
#include "core/FlpImport.h"
#include "core/Song.h"

namespace lynx
{
struct CnpImportOptions
{
    // fileExists, relocations and report are used (the others are FL's)
    FlpImportOptions common;
    // the folder of the .cnp: its Audio folder holds the clips' files
    std::string projectFolder;
};

// The project as a LYNX song.
Song importCnp (const cnp::Project& project, const CnpImportOptions& options);

// Reads a .cnp file's bytes and imports it; nullopt + `error` (English) when it is not readable.
std::optional<Song> importCnpBytes (const std::vector<std::uint8_t>& bytes, const CnpImportOptions& options, std::string* error = nullptr);

// Next's fader value (0..1) as a gain: through the four measured settings (0.24272 = -20 dB, 0.60387 = -6 dB, 0.79587 =
// 0 dB, 1.0 = +6 dB), linear in dB between them, falling to silence below. Exposed for tests.
float cnpFaderGain (double value) noexcept;
} // namespace lynx
