#pragma once

// Live set (.als) import, round 175a (format: docs/analise/ALS_FORMAT.md). Clean-room: from the sets Live ships and the
// member names in its binary, nothing copied. The set becomes a LYNX song the way an .flp does:
//  - a MIDI track → a channel (its instrument) + a mixer insert + a Playlist track; each MIDI clip → its own pattern;
//  - an audio track → an audio-clip channel per sample + audio clips (warp → the clip's stretch);
//  - group tracks → an insert the members route to (their Playlist tracks grouped under a header);
//  - return tracks → inserts fed by the tracks' sends;
//  - tempo, time signature, locators, mixer volume / pan / mute / solo / send levels and their automation;
//  - Session clips and scenes → the clip grid (round 181c, the default by the user's choice of 2026-11-08: launch mode,
//    quantisation, legato, loop, follow actions, stop buttons, scene names / tempo / meter); or, with
//    `sessionOnPlaylist`, the Playlist after the arrangement, one section per scene (a marker per scene);
//  - third-party VST2 / VST3 plugins → PluginRef::foreign (resolved like an .flp's, state carried over);
//  - Live's own devices → the closest LYNX instrument (Simpler / Sampler / Drum rack / Instrument rack); the rest is
//    listed in the report (unsupported / notReproduced / droppedEffects), as for an .flp.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/FlPluginDb.h"
#include "core/FlpImport.h"
#include "core/Song.h"

namespace lynx
{
namespace xml
{
class Document;
}

struct AlsImportOptions
{
    // The .flp import's options that apply here: projectFolder (the set's folder), fileExists, relocations, report
    // (FlpImportReport: the same report and Missing files window), sampleSeconds. FL's path roots are not used.
    FlpImportOptions common;
    // Folders the library-relative sample paths are relative to (RelativePathType 3 / 5 / 6): Live's Core Library,
    // installed packs, the user library. Searched in order.
    std::vector<std::string> libraryRoots;
    // Session clips: false (default, the user's choice of 2026-11-08) → LYNX's clip grid, scene for scene (round 181c);
    // true → the Playlist after the arrangement, one section per scene (the default before).
    bool sessionOnPlaylist = false;
    // Drum Racks (round 190ec): false (default) → a LYNX Drum Rack with the pads' chains, choke groups, returns and
    // sends; true → one sampler channel per pad, as an FL drum kit (the import before 190ec)
    bool drumPadsAsChannels = false;
};

// True for a gzip file whose XML root is a Live set (also for plain XML starting with <?xml … <Ableton).
bool isAlsData (const std::uint8_t* data, std::size_t size);

// The set as a LYNX song, or nullopt with `error` (not a Live set, corrupt, unsupported version).
std::optional<Song> importAls (const std::vector<std::uint8_t>& fileBytes, const AlsImportOptions& options = {}, std::string* error = nullptr);
std::optional<Song> importAlsXml (const xml::Document& document, const AlsImportOptions& options = {}, std::string* error = nullptr);

// Clip envelopes (round 192f): a time in beats as LYNX's ticks, and the ticks the points (clip beats, value) of an envelope lie
// on in a pass of the clip that plays its content from beat `from` at tick `t0`, in order. The import asks this at every
// 1/32 beat of the pass; it went through all the points each time (a quarter of the import of Live's demo set "Patience").
inline std::int64_t alsTicks (double beats) noexcept { return (std::int64_t) std::llround (std::clamp (std::isfinite (beats) ? beats : 0.0, -1e9, 1e9) * ppq); }
inline std::vector<std::int64_t> alsPointTicks (const std::vector<std::pair<double, float>>& points, double from, std::int64_t t0)
{
    std::vector<std::int64_t> ticks;
    ticks.reserve (points.size());
    for (const auto& p : points)
        ticks.push_back (alsTicks (p.first - from) + t0);
    std::sort (ticks.begin(), ticks.end());
    return ticks;
}

// (round 190fm, docs/analise/ALS_FORMAT.md §20) A Live device preset the user owns — .adv (AbletonDevicePreset: one device)
// or .adg (GroupDevicePreset: an Audio Effect Rack) — as one insert effect, through the same translators as a set's
// devices (Live's own effects → LYNX's, racks → LYNX racks, plugins → PluginRef::foreign). nullopt + `error`: not a
// preset, an instrument / MIDI preset, or a device with no LYNX counterpart. The report (options.common.report) gets the
// same lines as a set's import.
struct LiveDevicePreset
{
    EffectSlot slot;
    std::string name; // the preset's device name (Live's UserName, else the device's)
    bool rack = false;
};
std::optional<LiveDevicePreset> importLiveDevicePreset (const std::vector<std::uint8_t>& fileBytes, const AlsImportOptions& options = {},
                                                        std::string* error = nullptr);

// (round 190hr, racks-069) A Live instrument preset — an instrument .adv (Simpler, Sampler, Operator, Drift, a VST
// instrument) or an Instrument / Drum Rack .adg — as a channel's instrument, through the set import's translators.
// nullopt + `error`: not an instrument preset, a MIDI effect preset (no live counterpart in LYNX: refused), or an
// instrument with no LYNX counterpart. `channel` holds only the instrument (and its name): the caller places it.
struct LiveInstrumentPreset
{
    ChannelDef channel;
    std::string name;
    bool rack = false;
};
std::optional<LiveInstrumentPreset> importLiveInstrumentPreset (const std::vector<std::uint8_t>& fileBytes, const AlsImportOptions& options = {},
                                                                std::string* error = nullptr);

// The set's third-party plugins (no import): for the targeted scan before an open, as flpForeignPlugins for an .flp.
std::vector<FlpPluginUse> alsForeignPlugins (const std::vector<std::uint8_t>& fileBytes);

// Live's time signature code: (numerator − 1) + 99 × log2(denominator); false for an invalid code.
bool alsTimeSignature (int code, int& numerator, int& denominator) noexcept;
int alsTimeSignatureCode (int numerator, int denominator) noexcept;

// A VST3 class id from Live's four Uid fields (the FUID's four 32-bit words), in ForeignPlugin::classId's layout
// (the TUID as Windows' COM-compatible FUID lays it out in memory), and back.
std::array<std::uint8_t, 16> alsVst3ClassId (const std::array<std::int32_t, 4>& fields) noexcept;
std::array<std::int32_t, 4> alsVst3Fields (const std::array<std::uint8_t, 16>& classId) noexcept;

// Live's hex blobs (plugin states): pairs of hex digits, whitespace ignored; empty on a bad digit.
std::vector<std::uint8_t> alsHexDecode (const std::string& text);
std::string alsHexEncode (const std::vector<std::uint8_t>& bytes, std::size_t lineBytes = 40);

// Live's 70-colour clip/track palette index → 0xFFRRGGBB (LYNX's own approximation of each hue; 0 for unknown).
std::uint32_t alsColour (int index) noexcept;
// Round 190ig: Live 12.4's own colour of each index (0 for unknown), and the colour an .als import gives an index: Live's
// while the Clip-launch layout shows (layoutstyle::current), alsColour's otherwise.
std::uint32_t alsLiveColour (int index) noexcept;
std::uint32_t alsImportColour (int index) noexcept;
int alsColourIndex (std::uint32_t argb) noexcept; // Live's own index of one of its colours, else the nearest palette index (for the export)
} // namespace lynx
