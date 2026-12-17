#pragma once

// FL Studio engines that LYNX reproduces, as instruments and effects a user adds to a native LYNX project (round 142,
// issue #5) instead of only meeting them inside an imported .flp. docs/analise/REA_rodada142.md.
//
// Most of these engines run on the plugin's own saved state (ChannelDef::pluginState / EffectSlot::state), and many
// also read data files of the user's FL installation at run time (wave tables, multisamples, impulses). A new instance
// therefore starts from the plugin's "Default" preset of the user's own FL installation (Data\Patches\Plugin presets),
// imported exactly like an .flp channel or mixer slot: nothing of FL is stored in LYNX. Engines that need no FL data
// start from LYNX's own defaults; the others say "requires FL Studio" in the menus when FL is not installed.

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "core/FlEffects.h"
#include "core/FlpImport.h"
#include "core/Song.h"

namespace lynx::natives
{
enum class Needs
{
    nothing,   // LYNX's own default state: always available
    flStudio   // the Default preset (and data files) of the user's FL installation
};

struct InstrumentEngine
{
    InstrumentKind kind;
    const char* name;          // English name (the channel's name)
    const char* presetFolder;  // folder under Data\Patches\Plugin presets\Generators ("" = none)
    Needs needs;
    bool beta;                 // partly reproduced: shown with a "(beta)" tag
};

struct EffectEngine
{
    EffectKind kind;
    const char* presetFolder;  // folder under Data\Patches\Plugin presets\Effects ("" = none)
    Needs needs;
    bool beta;
};

// Every FL instrument engine a native project can add (the Channel Rack's "+" menu, the quick-add palette, the
// Patcher, the Browser's plugin database), in menu order
const std::vector<InstrumentEngine>& instrumentEngines();
// The FL effect engines that are not in the plain effect list (makeEffectSlot alone is not a usable instance)
const std::vector<EffectEngine>& effectEngines();
const InstrumentEngine* instrumentEngine (InstrumentKind kind);
const EffectEngine* effectEngine (EffectKind kind);

// How the engines reach the user's FL installation (the app: findFlStudioRoots + the file system; tests: a folder)
struct FlAccess
{
    FlPathRoots roots;
    std::function<bool (const std::string&)> fileExists;
    std::function<std::vector<std::uint8_t> (const std::string&)> readFile;
    std::function<std::vector<std::string> (const std::string& folder)> listPresets; // the preset files under a folder, sorted
    std::function<std::string (const std::vector<std::uint8_t>& wav, const std::string& name)> saveEmbedded; // (FL Keys' raw tables)
    // Round 190ry (Q3 fluidity): set, available() answers each engine once and keeps the answer (the app's access, whose
    // FL folders are fixed for the session: whether an engine can start from FL's files changes only with the install).
    // Unset (the tests' accesses), every call looks again.
    struct AvailabilityMemo
    {
        std::mutex lock;
        std::map<std::pair<int, int>, bool> known; // (0 instrument / 1 effect, kind) -> available
    };
    std::shared_ptr<AvailabilityMemo> availability;
    // Round 190zs-B (follow-up 5b): set by withFileCache (its listPresets / readFile already go through the cache)
    bool fileCached = false;
};

// Round 190zs-B (follow-up 5b): every new channel of an FL engine (makeChannel) listed FL's preset folders again and read
// its preset file again (130-400 ms warm through WSL's /mnt/c, FL Keys / FPC 1-5 s). A process-wide cache in front of an
// access's listPresets and readFile:
//  - a folder's listing is kept with the modification time of every folder it went through (the folder and the folders
//    of its files); a call checks those times (one stat each) and lists again when one changed. A listing is only kept
//    when none of its folders changed in the few seconds before it was made (the app's own listing is up to 5 s old);
//  - a file's bytes are kept with its size and modification time (one stat a call); at most 16 MB a file, 64 MB in all
//    (the least recently used go first).
// Same answers as the access itself (same order, same bytes). Thread-safe. LYNX_FL_CACHE=0 turns it off (A/B, escape hatch).
FlAccess withFileCache (const FlAccess& fl);
namespace flcache
{
struct Stats
{
    std::uint64_t listHits = 0, listMisses = 0, readHits = 0, readMisses = 0;
    std::size_t bytesHeld = 0, files = 0, listings = 0;
};
Stats stats();
void clear();           // (tests, benches: the next calls are cold)
bool enabled();         // LYNX_FL_CACHE is not "0" (and setEnabled)
void setEnabled (bool); // (tests, benches)
void setRecheckMs (int ms); // how long a checked listing is answered without a new look at its folders (1000; tests: 0)
// a path of an access (FL's "\" folders on Linux included) as this computer's file system knows it
std::string localPath (const std::string& path);
} // namespace flcache

// A file of that installation by its path relative to %FLStudioFactoryData%; empty = not available
FlDataReader flDataReader (const FlAccess& fl);

// The presets a new instance may start from, in order: Default.fst in <Data>\Patches\Plugin presets\<Generators|Effects>\<folder>,
// then the folder's other presets (the first one LYNX's engine reads exactly is used: some engines don't
// read every version of their plugin's state); empty = FL not installed, or no preset for this plugin
std::vector<std::string> presetCandidates (const std::string& presetFolder, bool generator, const FlAccess& fl);
std::string defaultPresetPath (const std::string& presetFolder, bool generator, const FlAccess& fl);
// whether presetCandidates would find any (round 190ry: no folder listing when a Default preset is there)
bool hasPresetCandidate (const std::string& presetFolder, bool generator, const FlAccess& fl);

// A channel of engine `kind` from one of its plugin's preset files (.fst, or Toxic's .tbio, GMS' .gmsynth, Morphine's
// .mrp), named after the engine; nullopt when the file is not for this engine or LYNX can't read it (the preset arrows
// of a channel window, round 167o).
std::optional<ChannelDef> channelFromPresetFile (InstrumentKind kind, const std::string& path, const FlAccess& fl);

// Issue #288 (round 190rc): the generator a preset file of FL's belongs to, whatever the folder it sits in: the plugin
// an .fst names (event 0xC9: Sytrus, Harmor, 3x Osc, MIDI Out...; a channel preset of "Channel presets\3x Osc" too), or
// Toxic's .tbio, GMS' .gmsynth, Morphine's .mrp. nullopt when it is not a generator LYNX plays natively (a hosted
// plugin's .fst, an effect's, a damaged file).
std::optional<InstrumentKind> presetKind (const std::string& path, const FlAccess& fl);
// A new channel of that generator with the preset loaded and named after it (`presetName`; FL names the channel after
// the preset), as FL's Browser opens a generator preset in a new channel. The mixer insert is left to the caller.
std::optional<ChannelDef> channelFromAnyPreset (const std::string& path, const std::string& presetName, const FlAccess& fl);

// The folder under Plugin presets\Generators that holds a channel kind's presets ("" = none): the engines above and
// MIDI Out (the ◀ ▶ arrows of a channel window, round 167o).
std::string presetFolderOf (InstrumentKind kind);

// The file type of a kind's presets in its folder (issue #288, round 190rc): Toxic Biohazard's ".tbio", GMS' ".gmsynth",
// Morphine's ".mrp", the others FL's ".fst". The channel window's preset list showed only .fst files, so these three
// engines' menus held none of FL's presets.
std::string presetExtensionOf (InstrumentKind kind);

// Channel `current` with preset file `path` loaded, as FL does it from the ◀ ▶ arrows: the instrument's state comes
// from the preset (MIDI Out keeps its channel and port), the channel keeps its own settings (mixer insert, volume, pan,
// Misc tab, colour...) and takes the preset's name. nullopt when the file can't be read for that kind.
std::optional<ChannelDef> withPreset (const ChannelDef& current, const std::string& path, const std::string& presetName, const FlAccess& fl);

// Whether a new instance can be made on this PC
bool available (const InstrumentEngine& e, const FlAccess& fl);
bool available (const EffectEngine& e, const FlAccess& fl);

// Round 190rh (core/NativeData.h): which data a channel's engine plays
enum class DataSource
{
    notNeeded, // the engine reads no data file
    fl,        // FL's, from this computer's installation
    own,       // LYNX's own set, saved in the project as such
    ownForFl,  // LYNX's own set in place of FL's, which is not on this computer (the project keeps FL's path)
    missing    // FL's is not here and LYNX has no set of its own: silent
};
DataSource dataSource (const ChannelDef& channel);
// Round 190zb (G-packages): the song's channels whose engine plays data of FL Studio's installation (FL's, or FL's path kept
// where LYNX's own set or nothing plays in its place), one "<channel name>: <path>" each; packages never include it
std::vector<std::string> flDataUsed (const Song& song);
// The file (or folder) of this computer's FL installation the engine would read, when it is there and usable; "" otherwise
std::string flDataPath (InstrumentKind kind, const FlAccess& fl);
// Settings › Files › FL Studio folder: the engines that read data of FL's, and whether an installation has data this LYNX can
// read for them (engine DLLs are checked as the engines check them: a build LYNX does not know counts as not readable)
struct FlDataLine
{
    const char* name;
    bool there = false, readable = false;
};
std::vector<FlDataLine> flDataReport (const FlAccess& fl);
// Why an engine is not available here, for the menus ("needs FL Studio 2025 or 2026 for its samples"): English, "" when
// it is available or the reason is only "FL Studio"
std::string needsText (InstrumentKind kind);

// A new channel / slot of that engine, or nullopt when it can't be made here (FL not installed, preset unreadable,
// the engine's data files missing). The channel keeps its default name; mixerTrack is left to the caller.
std::optional<ChannelDef> makeChannel (InstrumentKind kind, const FlAccess& fl);
std::optional<EffectSlot> makeSlot (EffectKind kind, const FlAccess& fl, double bpm = 120.0);

// An Autogun channel for the editor pictures (--instrumentshot, round 169h): the Autogun channel of FL's own
// "System/Render tests/Autogun.flp", imported with its Magic Dust data (Autogun has no preset files: its patches come
// from its own patch numbers, so it is not offered in the Add menus); nullopt without FL
std::optional<ChannelDef> autogunShotChannel (const FlAccess& fl);

// What an editor control's new value brings from the user's FL installation (round 170i3): Harmless' "Compression
// type" menu loads that type's preset (Harmless\Data\Compression\<n>.fst) into the channel, as the importer does
// (without it the menu and the "Compression level" knob changed nothing). Call it after modelparams::setRawValue.
void followControl (ChannelDef& c, int index, const FlAccess& fl);

// Any effect kind: the FL engines through makeSlot, the others makeEffectSlot (nullopt only for an FL engine that
// can't be made here)
std::optional<EffectSlot> newEffect (EffectKind kind, const FlAccess& fl, double bpm = 120.0);

// The effect's name in the menus, with " (beta)" for partly reproduced engines
std::string effectMenuName (EffectKind kind);
std::string instrumentMenuName (const InstrumentEngine& e);
} // namespace lynx::natives
