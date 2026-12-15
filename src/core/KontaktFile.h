#pragma once

// Kontakt instruments (.nki) (rounds 190ii, 190sx; issue #149). Kontakt's library format is closed and protected
// libraries are encrypted; LYNX never decrypts or works around that protection: a protected instrument is recognised
// and refused with a message. Unprotected instruments are read from the public descriptions of their layout
// (docs/analise/REA_rodada190sx.md §4, written from ConvertWithMoss' description of the formats, LGPL-3.0; no code
// taken):
//   Kontakt 1 / 1.5       a 36-byte header + zlib XML (NiSS_Program, NiSS_Group, NiSS_Zone)
//   Kontakt 2 … 4.1       a 170-byte header + zlib XML (K2_Program, K2_Group, K2_Zone; encoded sample paths)
//   Kontakt 4.2           a 182-byte header + FastLZ binary preset
//   Kontakt 4.2.2 … 8     the NI container ("hsin"): an item tree whose preset-data chunk (FastLZ sub-trees) holds the
//                         binary preset (program, groups, zones, file list)
// Each zone becomes a DirectWave zone on its sample file (next to the instrument or found below its folder; .wav, .aif
// and .ncw open): key / velocity range, root, tune (instrument × group × zone), volume, pan, sample start, the first
// loop, the group's amplitude envelope (XML instruments), key tracking, the group's voice group (exclusive group),
// round robin (cycle start criteria → a DirectWave alternation group), release-trigger groups and, in the binary
// format, key-switched groups (LYNX's zone record, dw::kLynxZoneRecord). Not carried over (the import report lists
// them): instrument scripts (an instrument with scripts imports its samples only), filters and insert effects, LFOs and
// the other modulators, crossfades, monoliths (samples inside the file), multis (.nkm), samples inside NKX libraries.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/SamplerImport.h"

namespace lynx::msimport::kontakt
{
enum class Kind
{
    unknown,
    kontakt1,         // zlib XML (NiSS; Kontakt 1 and 1.5)
    kontakt2,         // Kontakt 2 … 4.1 header + zlib XML (K2)
    kontakt42,        // the 4.2 header with FastLZ preset data
    container,        // the NI container ("hsin": Kontakt 4.2.2 … 8)
    monolith          // a Kontakt 5 monolith (samples inside)
};
Kind detect (const std::uint8_t* data, std::size_t size);
// The container holds an encryption or authorization (licensed library) item
bool protectedContainer (const std::uint8_t* data, std::size_t size);

std::optional<Program> readInstrument (const std::string& path, const Access& access, Report& report);

// A zone's sample named `stored` (absolute from the author's machine, or relative) for an instrument at
// `instrumentFile`: the path, its tail below the instrument's folder, the file name next to it, then below its folder and
// the folder above (round 190zb_c: shared with core/SamplerFormats.h). "" = not found.
std::string findSample (const std::string& stored, const std::string& instrumentFile, const Access& access);

// ---- exposed for the tests
// FastLZ (levels 1 and 2) decoded; nullopt when the stream is not valid or would exceed `maxSize`
std::optional<std::vector<std::uint8_t>> fastlzDecode (const std::uint8_t* data, std::size_t size, std::size_t maxSize);
// A K2 encoded sample path ("@d005Audiof...name.wav") as a path with '/' separators ("" when malformed or inside an
// NKX library: `library` is set then)
std::string decodeK2Path (const std::string& encoded, bool* library = nullptr);
} // namespace lynx::msimport::kontakt
