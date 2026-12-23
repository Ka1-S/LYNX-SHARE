#include "core/NativeEngines.h"

#include "core/BassDrum.h"
#include "core/DirectWaveState.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <set>

#if defined(_WIN32)
 #include <sys/stat.h>
 #include <sys/types.h>
#else
 #include <sys/stat.h>
#endif

#include "core/Utf8Path.h"

#include "core/Effects.h"
#include "core/FlEffects.h"
#include "core/FlpExport.h"
#include "core/FlSamplers.h"
#include "core/Fpc.h"
#include "core/Gms.h"
#include "core/GmsMobile.h"
#include "core/GrossBeat.h"
#include "core/HardcoreFx.h"
#include "core/Harmless.h"
#include "core/HarmlessFx.h"
#include "core/DrumSynthLive.h"
#include "core/Kepler.h"
#include "core/LynxBanks.h"
#include "core/MidiOut.h"
#include "core/MiniSynth.h"
#include "core/MixSuite.h"
#include "core/NativeData.h"
#include "core/NativeSlots.h"
#include "core/PhysicalModels.h"
#include "core/Sawer.h"
#include "core/Slayer.h"
#include "core/Slicex.h"
#include "core/Toxic.h"
#include "core/TransistorBass.h"
#include "flp/Flp.h"

// TR_NOOP marks the menu texts for translation (tools/i18n_keys.py); the UI translates them
#ifndef TR_NOOP
 #define TR_NOOP(text) text
#endif

namespace lynx::natives
{
namespace
{
constexpr auto fl = Needs::flStudio;
constexpr auto own = Needs::nothing;

std::string lower (std::string s)
{
    std::transform (s.begin(), s.end(), s.begin(), [] (unsigned char c) { return (char) std::tolower (c); });
    return s;
}

bool endsWith (const std::string& s, const std::string& tail)
{
    return s.size() >= tail.size() && lower (s.substr (s.size() - tail.size())) == tail;
}

// The plugin's name as FL's import knows it (event 0xC9 of a channel / slot)
const char* flPluginName (InstrumentKind kind)
{
    switch (kind)
    {
        case InstrumentKind::toxic: return "Toxic Biohazard";
        case InstrumentKind::gms: return "GMS";
        case InstrumentKind::morphine: return "Morphine";
        default: return "";
    }
}

std::vector<std::uint8_t> readPreset (const std::string& path, const FlAccess& access)
{
    if (path.empty() || ! access.readFile)
        return {};
    return access.readFile (path);
}

FlpImportOptions importOptions (const FlAccess& access)
{
    FlpImportOptions options;
    options.roots = access.roots;
    options.fileExists = access.fileExists;
    options.readFile = access.readFile;
    options.saveEmbedded = access.saveEmbedded;
    options.fpcAsChannel = true; // (an FPC kit preset: the whole kit on the channel)
    return options;
}

std::optional<ChannelDef> channelFromPreset (InstrumentKind kind, const InstrumentEngine& engine, const std::string& path, const FlAccess& access)
{
    const auto bytes = readPreset (path, access);
    if (bytes.empty())
        return std::nullopt;
    try
    {
        flp::Project project;
        if (! endsWith (path, ".fst")) // Toxic Biohazard's .tbio, GMS' .gmsynth, Morphine's .mrp
        {
            flp::Channel c;
            c.pluginName = flPluginName (kind);
            // the state FL saves is "SSLF" + size + the preset file
            c.pluginState = { 'S', 'S', 'L', 'F' };
            for (int i = 0; i < 4; ++i)
                c.pluginState.push_back ((std::uint8_t) (bytes.size() >> (8 * i)));
            c.pluginState.insert (c.pluginState.end(), bytes.begin(), bytes.end());
            project.channels.push_back (c);
        }
        else
            project = flp::parseProject (bytes, true);

        if (project.channels.empty())
            return std::nullopt;
        auto& c = project.channels.front();
        c.name = engine.name;
        if (c.type == flp::ChannelType::unknown)
            c.type = flp::ChannelType::instrument;
        c.mixerTrack = -1;
        const auto song = importFlp (project, importOptions (access));
        if (song.channels.empty() || song.channels.front().instrument != kind)
            return std::nullopt;
        auto def = song.channels.front();
        def.name = engine.name;
        def.mixerTrack = 0;
        return def;
    }
    catch (const flp::Error&)
    {
        return std::nullopt;
    }
}
} // namespace

const std::vector<InstrumentEngine>& instrumentEngines()
{
    // name, preset folder (Generators), needs, beta. Engines that play from an empty state (LYNX's own defaults) need
    // nothing; the rest start from the user's FL "Default" preset (with its data files: DLL tables, wave folders...).
    // Round 190rh: an engine with a LYNX bank (core/LynxBankList.inc) and, where it reads FL data, a set of LYNX's own
    // (core/NativeData.h) needs nothing; with FL installed it still starts from FL's preset.
    static const std::vector<InstrumentEngine> list = {
        { InstrumentKind::threeosc, "3x Osc", "3x Osc", own, false },
        { InstrumentKind::sytrus, "Sytrus", "Sytrus", own, false },
        { InstrumentKind::harmor, "Harmor", "Harmor", own, true },
        { InstrumentKind::harmless, "Harmless", "Harmless", own, false },
        { InstrumentKind::gms, "GMS", "GMS", own, false },
        { InstrumentKind::morphine, "Morphine", "Morphine", own, false },
        { InstrumentKind::ogun, "Ogun", "Ogun", own, false },
        { InstrumentKind::autogun, "Autogun", "", own, false }, // (round 190rh: Ogun's engine and bank; FL's plugin database lists it too)
        { InstrumentKind::toxic, "Toxic Biohazard", "Toxic Biohazard", own, false },
        { InstrumentKind::poizone, "PoiZone", "PoiZone", own, false },
        { InstrumentKind::sakura, "Sakura", "Sakura", own, false },
        { InstrumentKind::kepler, "Kepler", "Kepler", own, false },
        { InstrumentKind::keplerExo, "Kepler Exo", "Kepler Exo", own, false },
        { InstrumentKind::transistorbass, "Transistor Bass", "Transistor Bass", own, false },
        { InstrumentKind::boobass, "BooBass", "", own, false }, // (its multisample: the user's BooBass_Eng_x64.dll)
        { InstrumentKind::simsynth, "SimSynth", "SimSynth", own, false },
        { InstrumentKind::minisynth, "MiniSynth", "MiniSynth", own, false },
        { InstrumentKind::pocketSuperSaw, "Pocket SuperSaw", "", own, false }, // (FL Studio Mobile's SuperSaw: plays from its defaults)
        { InstrumentKind::tetra, "Tetra", "", own, false }, // (round 190hs: LYNX's own FM synth, plays from its defaults: one sine)
        { InstrumentKind::helix, "Helix", "", own, false }, // (round 190ja: LYNX's own wavetable synth, plays from its defaults)
        { InstrumentKind::braid, "Braid", "", own, false }, // (round 190ko: LYNX's own two-engine macro synth, plays from its defaults)
        { InstrumentKind::lynxModel, "LYNX Model", "", own, false }, // (round 190ni: LYNX's own physical models, from its bank's Marimba)
        { InstrumentKind::dx10, "Fruity DX10", "Fruity DX10", own, false },
        { InstrumentKind::plucked, "Plucked!", "Plucked!", own, false },
        { InstrumentKind::sawer, "Sawer", "Sawer", own, false },
        { InstrumentKind::beepmap, "BeepMap", "BeepMap", own, false },
        { InstrumentKind::flkeys, "FL Keys", "FL Keys", fl, false },
        { InstrumentKind::slayer, "FL Slayer", "FL Slayer", own, false },
        { InstrumentKind::granulizer, "Fruity Granulizer", "Fruity Granulizer", own, false },
        { InstrumentKind::wavetraveller, "Wave Traveller", "Wave Traveller", own, false },
        { InstrumentKind::fruityslicer, "Fruity Slicer", "Fruity Slicer", own, false },
        { InstrumentKind::slicex, "Slicex", "", own, false }, // (round 190r: a new one is FL's Default preset values, decks empty)
        { InstrumentKind::drumaxx, "Drumaxx", "Drumaxx", own, false },
        { InstrumentKind::drumsynth, "Fruity DrumSynth Live", "", own, false }, // (round 190rh: from LYNX's bank; FL's own presets are 24-patch kits the engine does not read)
        { InstrumentKind::drumpad, "Drumpad", "Drumpad", own, false },
        { InstrumentKind::fpc, "FPC", "FPC", own, false }, // (without FL: FL's empty kit; the kits are FL's and the user's .fst files)
        { InstrumentKind::directwave, "DirectWave", "", own, false }, // (round 190hz: FL's new DirectWave, 128 empty programs)
        { InstrumentKind::fruitkick, "Fruit Kick", "Fruit Kick", own, false },
        { InstrumentKind::bassdrum, "BassDrum", "BassDrum", own, false },
    };
    return list;
}

const std::vector<EffectEngine>& effectEngines()
{
    static const std::vector<EffectEngine> list = {
        { EffectKind::maximus, "Maximus", own, false },
        { EffectKind::vocodex, "Vocodex", own, false },
        { EffectKind::equo, "EQUO", own, false },
        { EffectKind::distructor, "Distructor", own, false },
        { EffectKind::lovePhilter, "Fruity Love Philter", own, false },
        { EffectKind::grossBeat, "Gross Beat", own, false },
        { EffectKind::convolver, "Fruity Convolver", own, false },
        { EffectKind::flPitchShifter, "Pitch Shifter", own, false },
        { EffectKind::vintagePhaser, "Vintage Phaser", own, false },
        { EffectKind::squeeze, "Fruity Squeeze", own, false },
        { EffectKind::rhythmGain, "", own, false },
        { EffectKind::newtone, "", own, false }, // out of beta in round 165g (REA_rodada165g-flnewt165)
        { EffectKind::newtime, "", own, false }, // out of beta in round 167b (REA_rodada167b)
    };
    return list;
}

const InstrumentEngine* instrumentEngine (InstrumentKind kind)
{
    for (const auto& e : instrumentEngines())
        if (e.kind == kind)
            return &e;
    return nullptr;
}

const EffectEngine* effectEngine (EffectKind kind)
{
    for (const auto& e : effectEngines())
        if (e.kind == kind)
            return &e;
    return nullptr;
}

// --- round 190zs-B (follow-up 5b): FL's preset folders and files cached per process -------------------------------------
namespace flcache
{
namespace
{
struct Stamp
{
    std::int64_t size = -1, mtime = -1; // -1: not there
    bool operator== (const Stamp&) const = default;
};

Stamp stampOf (const std::string& local)
{
    Stamp s;
    if (local.empty())
        return s;
   #if defined(_WIN32)
    struct _stat64 st {};
    if (::_wstat64 (upath::fromUtf8 (local).c_str(), &st) != 0)
        return s;
    s.size = (std::int64_t) st.st_size;
    s.mtime = (std::int64_t) st.st_mtime * 1000000000LL;
   #else
    struct stat st {};
    if (::stat (local.c_str(), &st) != 0)
        return s;
    s.size = (std::int64_t) st.st_size;
   #if defined(__APPLE__)
    s.mtime = (std::int64_t) st.st_mtimespec.tv_sec * 1000000000LL + (std::int64_t) st.st_mtimespec.tv_nsec; // (macOS: st_mtimespec)
   #else
    s.mtime = (std::int64_t) st.st_mtim.tv_sec * 1000000000LL + (std::int64_t) st.st_mtim.tv_nsec;
   #endif
   #endif
    return s;
}

std::int64_t nowNs()
{
    // the file system's clock (mtimes): the system clock's epoch
    return (std::int64_t) std::chrono::duration_cast<std::chrono::nanoseconds> (std::chrono::system_clock::now().time_since_epoch()).count();
}

struct Listing
{
    std::vector<std::string> files;
    std::vector<std::pair<std::string, Stamp>> folders; // (local paths)
    std::int64_t checkedMs = 0;                         // when the folders' times were last seen unchanged
};

std::int64_t steadyMs()
{
    return (std::int64_t) std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
}
// a listing checked this recently is answered without looking at its folders again (several channels made at once:
// one check). FL's own listing memo in the app was 5 s.
std::atomic<std::int64_t> recheckMs { 1000 };

struct Bytes
{
    Stamp stamp;
    std::vector<std::uint8_t> data;
    std::uint64_t used = 0;
};

constexpr std::size_t maxFileBytes = 16u << 20, maxTotalBytes = 64u << 20, maxListings = 256;
// the app's own listing (AudioEngine's listPresets) may be this old; a folder changed more recently than this before a
// listing was made may not be in it: such a listing is not kept
constexpr std::int64_t quietNs = 7LL * 1000000000LL;

struct Cache
{
    std::mutex lock;
    std::map<std::string, Listing> listings; // (by the access's folder path)
    std::map<std::string, Bytes> files;      // (by the access's file path)
    std::size_t bytes = 0;
    std::uint64_t clock = 0;
    Stats stats;
};

Cache& cache()
{
    static Cache c;
    return c;
}

std::atomic<int>& switchState()
{
    static std::atomic<int> state { [] {
        const auto* v = std::getenv ("LYNX_FL_CACHE");
        return v != nullptr && std::string (v) == "0" ? 0 : 1;
    }() };
    return state;
}

std::string parentOf (const std::string& path)
{
    const auto cut = path.find_last_of ("\\/");
    return cut == std::string::npos ? std::string() : path.substr (0, cut);
}

std::vector<std::string> listCached (const FlAccess& fl, const std::string& folder)
{
    auto& c = cache();
    const auto local = localPath (folder);
    {
        std::vector<std::pair<std::string, Stamp>> folders;
        {
            const std::scoped_lock l (c.lock);
            if (const auto it = c.listings.find (folder); it != c.listings.end())
            {
                if (steadyMs() - it->second.checkedMs < recheckMs)
                {
                    ++c.stats.listHits;
                    return it->second.files;
                }
                folders = it->second.folders;
            }
        }
        if (! folders.empty() && std::all_of (folders.begin(), folders.end(), [] (const auto& f) { return stampOf (f.first) == f.second; }))
        {
            const std::scoped_lock l (c.lock);
            if (const auto it = c.listings.find (folder); it != c.listings.end() && it->second.folders == folders)
            {
                ++c.stats.listHits;
                it->second.checkedMs = steadyMs();
                return it->second.files;
            }
        }
    }
    const auto before = stampOf (local);
    auto files = fl.listPresets (folder);
    // the folders the listing went through: the folder itself and every folder between it and a file
    std::set<std::string> seen { local };
    Listing made;
    made.files = files;
    made.folders.push_back ({ local, before });
    for (const auto& f : files)
        for (auto dir = parentOf (f); dir.size() > local.size() && ! seen.contains (dir); dir = parentOf (dir))
        {
            seen.insert (dir);
            made.folders.push_back ({ dir, stampOf (dir) });
        }
    const auto now = nowNs();
    const auto quiet = before.mtime >= 0 && stampOf (local) == before
                       && std::all_of (made.folders.begin(), made.folders.end(), [now] (const auto& f) { return f.second.mtime >= 0 && now - f.second.mtime > quietNs; });
    const std::scoped_lock l (c.lock);
    ++c.stats.listMisses;
    if (quiet)
    {
        if (c.listings.size() >= maxListings)
            c.listings.clear();
        made.checkedMs = steadyMs();
        c.listings[folder] = std::move (made);
    }
    else
        c.listings.erase (folder);
    return files;
}

std::vector<std::uint8_t> readCached (const FlAccess& fl, const std::string& path)
{
    auto& c = cache();
    const auto local = localPath (path);
    const auto now = stampOf (local);
    if (now.size >= 0)
    {
        const std::scoped_lock l (c.lock);
        if (auto it = c.files.find (path); it != c.files.end() && it->second.stamp == now)
        {
            ++c.stats.readHits;
            it->second.used = ++c.clock;
            return it->second.data;
        }
    }
    auto data = fl.readFile (path);
    const auto after = stampOf (local);
    const std::scoped_lock l (c.lock);
    ++c.stats.readMisses;
    if (auto it = c.files.find (path); it != c.files.end())
    {
        c.bytes -= it->second.data.size();
        c.files.erase (it);
    }
    // kept when the file did not change while it was read, and it is not too big
    if (now.size >= 0 && after == now && (std::size_t) now.size == data.size() && data.size() <= maxFileBytes)
    {
        while (c.bytes + data.size() > maxTotalBytes && ! c.files.empty())
        {
            auto oldest = c.files.begin();
            for (auto it = c.files.begin(); it != c.files.end(); ++it)
                if (it->second.used < oldest->second.used)
                    oldest = it;
            c.bytes -= oldest->second.data.size();
            c.files.erase (oldest);
        }
        c.bytes += data.size();
        c.files[path] = Bytes { now, data, ++c.clock };
    }
    return data;
}
} // namespace

std::string localPath (const std::string& path)
{
   #if defined(_WIN32)
    return path;
   #else
    if (path.find ('\\') == std::string::npos)
        return path;
    auto posix = path;
    std::replace (posix.begin(), posix.end(), '\\', '/');
    return posix.empty() || posix.front() != '/' ? std::string() : existingPathIgnoringCase (posix);
   #endif
}

Stats stats()
{
    auto& c = cache();
    const std::scoped_lock l (c.lock);
    auto s = c.stats;
    s.bytesHeld = c.bytes;
    s.files = c.files.size();
    s.listings = c.listings.size();
    return s;
}

void clear()
{
    auto& c = cache();
    const std::scoped_lock l (c.lock);
    c.listings.clear();
    c.files.clear();
    c.bytes = 0;
    c.stats = {};
}

bool enabled() { return switchState().load() != 0; }
void setRecheckMs (int ms) { recheckMs.store (ms); }
void setEnabled (bool on) { switchState().store (on ? 1 : 0); }
} // namespace flcache

FlAccess withFileCache (const FlAccess& fl)
{
    if (fl.fileCached || ! flcache::enabled())
        return fl;
    auto out = fl;
    out.fileCached = true;
    if (fl.listPresets)
        out.listPresets = [fl] (const std::string& folder) { return flcache::listCached (fl, folder); };
    if (fl.readFile)
        out.readFile = [fl] (const std::string& path) { return flcache::readCached (fl, path); };
    return out;
}

std::vector<std::string> presetCandidates (const std::string& presetFolder, bool generator, const FlAccess& given)
{
    const auto access = withFileCache (given); // (round 190zs-B: the listings from the cache)
    std::vector<std::string> out;
    if (presetFolder.empty() || access.roots.data.empty())
        return out;
    const auto folder = std::string ("%FLStudioData%\\Patches\\Plugin presets\\") + (generator ? "Generators\\" : "Effects\\") + presetFolder;
    const auto exists = [&access] (const std::string& p) { return ! p.empty() && access.fileExists && access.fileExists (p); };

    // FL adds a new generator from its Plugin database (the Channel rack's "+" / the plugin picker load the entry's .fst
    // into the new channel, REA_rodada169l §3): for every generator that entry (Generators\<category>\<plugin>.fst)
    // comes first — Drumaxx' "Default Kit" (REA_rodada169e §1), Transistor Bass' "Factory programs", Sakura's "Bowed 6",
    // Ogun's version-11 state, and the engines whose Default preset differs from it (3x Osc, Sytrus, Harmor, Harmless,
    // PoiZone, MiniSynth, Sawer, FL Keys, Granulizer, Toxic, BeepMap: user decision, round 169l2). Where FL's Default.fst
    // equals it (Kepler, SimSynth, DX10, Plucked!, Fruit Kick) nothing changes; an entry LYNX can't read falls through to
    // the Default preset, then the folder.
    if (generator && access.listPresets)
    {
        const auto wanted = lower (presetFolder + ".fst");
        for (const auto& path : access.listPresets (resolveFlPath ("%FLStudioData%\\Patches\\Plugin database\\Generators", access.roots)))
        {
            const auto cut = path.find_last_of ("\\/");
            if (lower (cut == std::string::npos ? path : path.substr (cut + 1)) == wanted
                && std::find (out.begin(), out.end(), path) == out.end())
            {
                out.push_back (path);
                break;
            }
        }
    }

    // round 190zs-B (follow-up 5b): with a POSIX root (Linux, macOS: FL's names matched ignoring case, each missing Default
    // file listed its folder twice: resolveFlPath, then the access's own lookup), the cached listing of the folder (it
    // holds every Default.* LYNX looks for) says which are missing: those cost no file-system call any more
    std::vector<std::string> folderListing;
    const auto localFolder = resolveFlPath (folder, access.roots);
    const auto fromListing = access.fileCached && access.listPresets && ! access.roots.data.empty() && access.roots.data.front() == '/' && ! localFolder.empty();
    if (fromListing)
        folderListing = access.listPresets (localFolder);
    for (const auto* name : { "Default.fst", "Default.tbio", "Default\\Default.tbio" })
    {
        if (fromListing)
        {
            auto relative = lower (std::string ("/") + name);
            std::replace (relative.begin(), relative.end(), '\\', '/');
            const auto it = std::find_if (folderListing.begin(), folderListing.end(), [&] (const std::string& e) {
                return e.size() == localFolder.size() + relative.size() && e.compare (0, localFolder.size(), localFolder) == 0
                       && lower (e.substr (localFolder.size())) == relative;
            });
            // there (in any case): the path as before (resolveFlPath, one look at a file that is there; on a case-blind
            // disk FL's own "default.fst" stays "Default.fst", as the access says it exists); not there: nothing to look at
            if (it != folderListing.end())
                if (const auto path = resolveFlPath (folder + "\\" + name, access.roots); exists (path) && std::find (out.begin(), out.end(), path) == out.end())
                    out.push_back (path);
            continue;
        }
        if (const auto path = resolveFlPath (folder + "\\" + name, access.roots); exists (path) && std::find (out.begin(), out.end(), path) == out.end())
            out.push_back (path);
    }

    if (access.listPresets)
        for (const auto& path : fromListing ? folderListing : access.listPresets (localFolder))
            if ((endsWith (path, ".fst") || endsWith (path, ".tbio") || endsWith (path, ".gmsynth") || endsWith (path, ".mrp"))
                && std::find (out.begin(), out.end(), path) == out.end())
                out.push_back (path);
    return out;
}

std::string defaultPresetPath (const std::string& presetFolder, bool generator, const FlAccess& access)
{
    const auto c = presetCandidates (presetFolder, generator, access);
    return c.empty() ? std::string() : c.front();
}

// Round 190ry (Q3 fluidity): "is there a preset to start from" = ! presetCandidates (...).empty(), with the cheap checks
// first. presetCandidates lists FL's whole Plugin database\Generators tree and the engine's preset folder to rank the
// candidates; asking only whether one exists needs no listing when a Default preset is there (as it is for nearly every
// engine). available() runs for every native engine whenever the plugin picker (F8), the Browser's Plugin database, an
// Add menu or a layout switch lists them: with FL's data on a slow disk (WSL's /mnt/c) those listings froze the window
// for 15-20 s each time.
bool hasPresetCandidate (const std::string& presetFolder, bool generator, const FlAccess& given)
{
    if (presetFolder.empty() || given.roots.data.empty())
        return false;
    const auto access = withFileCache (given); // (round 190zs-B)
    const auto folder = std::string ("%FLStudioData%\\Patches\\Plugin presets\\") + (generator ? "Generators\\" : "Effects\\") + presetFolder;
    if (access.fileExists)
        for (const auto* name : { "Default.fst", "Default.tbio", "Default\\Default.tbio" })
            if (const auto path = resolveFlPath (folder + "\\" + name, access.roots); ! path.empty() && access.fileExists (path))
                return true;
    if (generator && access.listPresets)
    {
        const auto wanted = lower (presetFolder + ".fst");
        for (const auto& path : access.listPresets (resolveFlPath ("%FLStudioData%\\Patches\\Plugin database\\Generators", access.roots)))
        {
            const auto cut = path.find_last_of ("\\/");
            if (lower (cut == std::string::npos ? path : path.substr (cut + 1)) == wanted)
                return true;
        }
    }
    if (access.listPresets)
        for (const auto& path : access.listPresets (resolveFlPath (folder, access.roots)))
            if (endsWith (path, ".fst") || endsWith (path, ".tbio") || endsWith (path, ".gmsynth") || endsWith (path, ".mrp"))
                return true;
    return false;
}

namespace
{
// BooBass has no preset folder: a new one is its three knobs at FL's Plugin database values (32767) over the
// multisample of the user's own engine DLL
std::string booBassDll (const FlAccess& access)
{
    const auto dll = resolveFlPath ("%FLStudioFactoryData%\\Plugins\\Fruity\\Generators\\BooBass\\BooBass_Eng_x64.dll", access.roots);
    return ! dll.empty() && access.fileExists && access.fileExists (dll) ? dll : std::string();
}
} // namespace

std::optional<ChannelDef> channelFromPresetFile (InstrumentKind kind, const std::string& path, const FlAccess& access)
{
    const auto* engine = instrumentEngine (kind);
    return engine != nullptr ? channelFromPreset (kind, *engine, path, access) : std::nullopt;
}

std::optional<InstrumentKind> presetKind (const std::string& path, const FlAccess& access)
{
    if (endsWith (path, ".tbio"))
        return InstrumentKind::toxic;
    if (endsWith (path, ".gmsynth"))
        return InstrumentKind::gms;
    if (endsWith (path, ".mrp"))
        return InstrumentKind::morphine;
    if (! endsWith (path, ".fst"))
        return std::nullopt;
    const auto bytes = readPreset (path, access);
    if (bytes.empty())
        return std::nullopt;
    try
    {
        auto project = flp::parseProject (bytes, true);
        if (project.channels.empty() || project.channels.front().pluginName.empty())
            return std::nullopt;
        // imported as channelFromPreset does (the import's own table of FL's generators decides the engine)
        auto& c = project.channels.front();
        if (c.type == flp::ChannelType::unknown)
            c.type = flp::ChannelType::instrument;
        c.mixerTrack = -1;
        const auto song = importFlp (project, importOptions (access));
        if (song.channels.empty())
            return std::nullopt;
        const auto kind = song.channels.front().instrument;
        if (kind == InstrumentKind::midiOut || instrumentEngine (kind) != nullptr)
            return kind;
    }
    catch (const flp::Error&)
    {
    }
    return std::nullopt;
}

std::optional<ChannelDef> channelFromAnyPreset (const std::string& path, const std::string& presetName, const FlAccess& access)
{
    const auto kind = presetKind (path, access);
    if (! kind)
        return std::nullopt;
    ChannelDef blank;
    blank.instrument = *kind;
    if (const auto* engine = instrumentEngine (*kind))
        blank.name = engine->name;
    // FL's wrapper loads the preset into a new instance: the plugin's state from the file, the channel's defaults
    auto def = withPreset (blank, path, presetName, access);
    if (! def || def->instrument != *kind)
        return std::nullopt;
    def->mixerTrack = 0;
    return def;
}

std::string presetExtensionOf (InstrumentKind kind)
{
    switch (kind)
    {
        case InstrumentKind::toxic: return ".tbio";
        case InstrumentKind::gms: return ".gmsynth";
        case InstrumentKind::morphine: return ".mrp";
        default: return ".fst";
    }
}

std::string presetFolderOf (InstrumentKind kind)
{
    if (kind == InstrumentKind::midiOut)
        return "MIDI Out";
    const auto* engine = instrumentEngine (kind);
    return engine != nullptr ? engine->presetFolder : "";
}

std::optional<ChannelDef> withPreset (const ChannelDef& current, const std::string& path, const std::string& presetName, const FlAccess& access)
{
    ChannelDef out;
    if (current.instrument == InstrumentKind::midiOut)
    {
        const auto loaded = midiout::parse (midiout::stateFromFst (readPreset (path, access)));
        if (! loaded)
            return std::nullopt;
        auto state = *loaded;
        const auto now = midiout::stateOf (current.pluginState); // (FL keeps where it plays: channel and port)
        state.channel = now.channel;
        state.port = now.port;
        out = current;
        out.pluginState = midiout::write (state);
    }
    else
    {
        auto def = channelFromPresetFile (current.instrument, path, access);
        if (! def)
            return std::nullopt;
        // a plugin preset holds the plugin's state only: the channel's own settings stay (FL's wrapper loads the
        // .fst into the plugin)
        out = current;
        out.instrument = def->instrument;
        out.samplePath = def->samplePath;
        out.zones = def->zones;
        out.modelParams = def->modelParams;
        out.pluginState = def->pluginState;
        out.controllerState = def->controllerState;
        out.synth = def->synth;
        out.keyLabels = def->keyLabels;
    }
    if (! presetName.empty())
        out.name = presetName; // FL names the channel after the preset (measured, round 167o)
    return out;
}

namespace
{
// (round 190ry) the access's memo, if it keeps one: the answer for (kind of engine, kind), else `look`'s, kept
template <typename Look>
bool remembered (const FlAccess& access, int group, int kind, Look&& look)
{
    auto* memo = access.availability.get();
    if (memo == nullptr)
        return look();
    {
        const std::scoped_lock l (memo->lock);
        if (const auto it = memo->known.find ({ group, kind }); it != memo->known.end())
            return it->second;
    }
    const auto answer = look(); // (outside the lock: two threads may both look, and agree)
    const std::scoped_lock l (memo->lock);
    memo->known[{ group, kind }] = answer;
    return answer;
}
} // namespace

bool available (const InstrumentEngine& e, const FlAccess& access)
{
    // an engine with a LYNX preset bank starts from it without FL (round 168n); BooBass plays LYNX's own multisample without
    // FL's engine file (round 190rh; it was still listed only with the file, round 190sn)
    if (e.needs == Needs::nothing || banks::hasBank (e.kind))
        return true;
    return remembered (access, 0, (int) e.kind, [&] { return hasPresetCandidate (e.presetFolder, true, access); });
}

bool available (const EffectEngine& e, const FlAccess& access)
{
    return e.needs == Needs::nothing || remembered (access, 1, (int) e.kind, [&] { return hasPresetCandidate (e.presetFolder, false, access); });
}

namespace
{
// the engines that read a data file of FL's: where it is under the installation, and whether LYNX can read it
struct FlData
{
    InstrumentKind kind;
    const char* path;
    bool (*usable) (const std::string&);
};
constexpr FlData flDataList[] = {
    { InstrumentKind::transistorbass, "Plugins\\Fruity\\Generators\\Transistor Bass\\engine_x64.dll", &transistorBassDllUsable },
    { InstrumentKind::minisynth, "Plugins\\Fruity\\Generators\\Minisynth\\oscdata.dat", &miniSynthDataUsable },
    { InstrumentKind::bassdrum, "Plugins\\Fruity\\Generators\\BassDrum", &bassDrumDataUsable },
    { InstrumentKind::gms, "Plugins\\Fruity\\Generators\\GMS\\Synth Waves", &gmsDataUsable },
    { InstrumentKind::boobass, "Plugins\\Fruity\\Generators\\BooBass\\BooBass_Eng_x64.dll", &booBassDllUsable },
    { InstrumentKind::slayer, "Plugins\\Fruity\\Generators\\FL Slayer\\Slayer_Engine.dll", &slayerDllUsable },
    { InstrumentKind::drumsynth, "Plugins\\Fruity\\Generators\\Fruity DrumSynth Live\\drumsynth_eng_x64.dll", &drumSynthDllUsable },
    { InstrumentKind::toxic, "Plugins\\Fruity\\Generators\\Toxic Biohazard\\Toxic Biohazard_x64.dll", &toxicDllUsable },
    { InstrumentKind::kepler, "Plugins\\Fruity\\Generators\\Kepler\\engine_x64.dll", [] (const std::string& p) { return keplerDllUsable (p) && ! keplerExoDllUsable (p); } },
    { InstrumentKind::keplerExo, "Plugins\\Fruity\\Generators\\Kepler Exo\\engine_x64.dll", &keplerExoDllUsable },
    { InstrumentKind::sawer, "Plugins\\Fruity\\Generators\\Sawer\\data.saw", [] (const std::string& path) { return ! sawerReadTable (path).empty(); } },
};

const FlData* flDataOf (InstrumentKind kind) noexcept
{
    for (const auto& d : flDataList)
        if (d.kind == kind)
            return &d;
    return nullptr;
}
} // namespace

std::vector<std::string> flDataUsed (const Song& song)
{
    std::vector<std::string> lines;
    for (std::size_t i = 0; i < song.channels.size(); ++i)
    {
        const auto& c = song.channels[i];
        const auto source = dataSource (c);
        if (source != DataSource::fl && source != DataSource::ownForFl && source != DataSource::missing)
            continue;
        const auto line = (c.name.empty() ? "Channel " + std::to_string (i + 1) : c.name) + ": " + c.samplePath;
        if (std::find (lines.begin(), lines.end(), line) == lines.end())
            lines.push_back (line);
    }
    return lines;
}

DataSource dataSource (const ChannelDef& channel)
{
    if (channel.instrument == InstrumentKind::flkeys) // (round 190sn: FL's wavetables are files of a folder, not one path)
        return nativedata::isOwn (channel.samplePath) ? DataSource::own : DataSource::notNeeded;
    const auto* data = flDataOf (channel.instrument);
    if (data == nullptr || transistorBassIsFlm (channel) || miniSynthIsFlm (channel) || gmsIsFlm (channel)) // (FL Studio Mobile's builds of the engines have their own rules)
        return DataSource::notNeeded;
    if ((channel.instrument == InstrumentKind::toxic || channel.instrument == InstrumentKind::drumsynth) && channel.samplePath.empty())
        return DataSource::notNeeded; // (the drawn wave and the sine only: LYNX's bank before round 190rh)
    if (nativedata::isOwn (channel.samplePath))
        return DataSource::own;
    if (! channel.samplePath.empty() && data->usable (channel.samplePath))
        return DataSource::fl;
    return nativedata::hasOwnSet (channel.instrument) && ! channel.samplePath.empty() ? DataSource::ownForFl : DataSource::missing;
}

std::string flDataPath (InstrumentKind kind, const FlAccess& access)
{
    const auto* data = flDataOf (kind);
    if (data == nullptr || access.roots.factoryData.empty())
        return {};
    const auto path = resolveFlPath (std::string ("%FLStudioFactoryData%\\") + data->path, access.roots);
    return ! path.empty() && data->usable (path) ? path : std::string();
}

std::vector<FlDataLine> flDataReport (const FlAccess& access)
{
    struct Row
    {
        const char* name;
        const char* path; // a file under the installation
        bool (*usable) (const std::string&); // null: its being there is enough
    };
    static const Row rows[] = {
        { "Transistor Bass", "Plugins\\Fruity\\Generators\\Transistor Bass\\engine_x64.dll", &transistorBassDllUsable },
        { "Kepler", "Plugins\\Fruity\\Generators\\Kepler\\engine_x64.dll", [] (const std::string& p) { return keplerDllUsable (p) && ! keplerExoDllUsable (p); } },
        { "Kepler Exo", "Plugins\\Fruity\\Generators\\Kepler Exo\\engine_x64.dll", &keplerExoDllUsable },
        { "FL Slayer", "Plugins\\Fruity\\Generators\\FL Slayer\\Slayer_Engine.dll", &slayerDllUsable },
        { "BooBass", "Plugins\\Fruity\\Generators\\BooBass\\BooBass_Eng_x64.dll", &booBassDllUsable },
        { "Fruity DrumSynth Live", "Plugins\\Fruity\\Generators\\Fruity DrumSynth Live\\drumsynth_eng_x64.dll", &drumSynthDllUsable },
        { "Toxic Biohazard", "Plugins\\Fruity\\Generators\\Toxic Biohazard\\Toxic Biohazard_x64.dll", &toxicDllUsable },
        { "MiniSynth", "Plugins\\Fruity\\Generators\\Minisynth\\oscdata.dat", &miniSynthDataUsable },
        { "Sawer", "Plugins\\Fruity\\Generators\\Sawer\\data.saw", [] (const std::string& p) { return ! sawerReadTable (p).empty(); } },
        { "BassDrum", "Plugins\\Fruity\\Generators\\BassDrum\\sounddata", nullptr },
        { "GMS", "Plugins\\Fruity\\Generators\\GMS\\Synth Waves\\Saw.wav", nullptr },
        { "FL Keys", "Plugins\\Fruity\\Generators\\FL Keys\\Wavtables\\default.wti", nullptr },
    };
    std::vector<FlDataLine> out;
    for (const auto& r : rows)
    {
        FlDataLine line { r.name };
        const auto path = resolveFlPath (std::string ("%FLStudioFactoryData%\\") + r.path, access.roots);
        line.there = ! path.empty() && access.fileExists && access.fileExists (path);
        if (line.there) // (a file this user may not read is there and not readable)
            line.readable = r.usable != nullptr ? r.usable (path) : access.readFile && ! access.readFile (path).empty();
        out.push_back (line);
    }
    return out;
}

std::string needsText (InstrumentKind kind)
{
    return kind == InstrumentKind::flkeys ? TR_NOOP ("{0} (needs FL Studio for its samples)") : "";
}

std::optional<ChannelDef> makeChannel (InstrumentKind kind, const FlAccess& given)
{
    // round 190zs-B (follow-up 5b): FL's preset folders and the preset files through the process' cache
    auto access = withFileCache (given);
    // round 190zy-B: within this one call, each path's "is the file there" is asked of the file system once (an FPC kit's
    // 51 samples were each checked about five times while the preset was imported and its pads set: ~0.6 s of file-system
    // calls per new FPC on WSL's /mnt/c). The answers are the file system's own; nothing is kept past the call.
    if (access.fileExists)
    {
        auto memo = std::make_shared<std::map<std::string, bool>>();
        access.fileExists = [inner = access.fileExists, memo] (const std::string& path) {
            if (const auto it = memo->find (path); it != memo->end())
                return it->second;
            const bool there = inner (path);
            memo->emplace (path, there);
            return there;
        };
    }
    const auto* engine = instrumentEngine (kind);
    if (engine == nullptr)
        return std::nullopt;

    if (kind == InstrumentKind::boobass)
    {
        const auto dll = booBassDll (access);
        ChannelDef def;
        def.name = engine->name;
        def.instrument = kind;
        def.samplePath = ! dll.empty() && booBassDllUsable (dll) ? dll : nativedata::ownPath (kind); // (round 190rh)
        // FL's new BooBass is its Plugin database state (Generators\Misc\BooBass.fst: version 1, the three knobs at
        // 0x7fff; round 169l)
        def.modelParams = { 32767.0f, 32767.0f, 32767.0f };
        return def;
    }

    // the user's FL default preset, imported like an .flp channel (the exact engine with its data files)
    int tries = 0;
    for (const auto& path : presetCandidates (engine->presetFolder, true, access))
    {
        if (++tries > 60)
            break;
        if (auto def = channelFromPreset (kind, *engine, path, access))
            return def;
    }

    // without FL: the first preset of LYNX's own bank (round 168n)
    if (auto def = banks::defaultChannel (kind, engine->name))
    {
        if (def->samplePath.empty() && (kind == InstrumentKind::toxic || kind == InstrumentKind::drumsynth)) // (round 190rh: their waves are LYNX's own)
        {
            const auto fl = flDataPath (kind, access);
            def->samplePath = fl.empty() ? nativedata::ownPath (kind) : fl;
        }
        if (kind == InstrumentKind::autogun) // its Magic Dust stage, where FL has it
            if (const auto dust = resolveFlPath ("%FLStudioFactoryData%\\Plugins\\Fruity\\Generators\\Autogun\\Data\\SG.dat", access.roots);
                ! dust.empty() && access.fileExists && access.fileExists (dust))
                def->samplePath = dust;
        return def;
    }

    if (engine->needs != Needs::nothing)
        return std::nullopt;

    ChannelDef def; // LYNX's own default: the engine plays from an empty state
    def.name = engine->name;
    def.instrument = kind;
    if (kind == InstrumentKind::threeosc) // (issue #544: with no state its page had no controls)
        def.pluginState = flpexport::newThreeOscState();
    if (kind == InstrumentKind::slicex)
        def.pluginState = slicex::write (slicex::fresh());
    if (kind == InstrumentKind::fpc) // FL's "Empty" kit (32 pads on FL's default notes, no samples)
        setFpcKit (def, fpc::emptyKit(), {});
    if (kind == InstrumentKind::directwave) // FL's new DirectWave (the plugin database's preset): no zones yet
    {
        def.pluginState = dw::writeDoc (dw::freshDoc());
        def.modelParams = dw::encodeFormats ({});
    }
    return def;
}

std::optional<ChannelDef> autogunShotChannel (const FlAccess& access)
{
    if (access.roots.data.empty() || ! access.readFile)
        return std::nullopt;
    const auto bytes = access.readFile (access.roots.data + "\\System\\Render tests\\Autogun.flp");
    if (bytes.empty())
        return std::nullopt;
    try
    {
        const auto song = importFlp (flp::parseProject (bytes, true), importOptions (access));
        for (const auto& c : song.channels)
            if (c.instrument == InstrumentKind::autogun)
            {
                auto def = c;
                def.name = "Autogun";
                def.mixerTrack = 0;
                return def;
            }
    }
    catch (const flp::Error&)
    {
    }
    return std::nullopt;
}

FlDataReader flDataReader (const FlAccess& access)
{
    return [&access] (const std::string& relative) -> std::vector<std::uint8_t> {
        const auto p = resolveFlPath ("%FLStudioFactoryData%\\" + relative, access.roots);
        if (p.empty() || ! access.readFile || (access.fileExists && ! access.fileExists (p)))
            return {};
        return access.readFile (p);
    };
}

std::optional<EffectSlot> makeSlot (EffectKind kind, const FlAccess& access, double bpm)
{
    const auto* engine = effectEngine (kind);
    if (engine == nullptr)
        return std::nullopt;

    if (const auto path = defaultPresetPath (engine->presetFolder, false, access); ! path.empty())
    {
        const auto bytes = readPreset (path, access);
        try
        {
            const auto project = flp::parseProject (bytes, true);
            if (! project.channels.empty() && ! project.channels.front().pluginState.empty())
            {
                auto slot = effectFromFl (project.channels.front().pluginName.empty() ? engine->presetFolder : project.channels.front().pluginName,
                                          project.channels.front().pluginState, bpm, flDataReader (access));
                if (slot && slot->kind == kind)
                {
                    // round 190y5: a new instance is FL's own Default preset, as an imported slot is FL's: while LYNX leaves
                    // it as made, Export to FL Studio writes that state back (before, every FL engine LYNX made was rendered)
                    auto stamp = true;
                    if (kind == EffectKind::grossBeat)
                    {
                        grossbeat::setPpq (slot->state.edit(), 96);
                        // round 173d: FL's Default preset keeps every slot empty (FL fills a new instance from its default
                        // bank, not in the preset): with it every slot picked in the editor, and the attack / release /
                        // tension / mix knobs, did nothing. A new instance starts on LYNX's factory slots, as without FL
                        const auto names = grossbeat::slotNames (slot->state, false);
                        if (std::all_of (names.begin(), names.end(), [] (const std::string& n) { return n.empty(); }))
                        {
                            slot->state = grossbeat::factoryContainer();
                            stamp = false; // (LYNX's factory slots are not FL's Default preset)
                        }
                    }
                    const auto names = flPluginsForEffect (kind);
                    auto plugin = project.channels.front().pluginName;
                    if (plugin.empty())
                        plugin = names.empty() ? std::string (engine->presetFolder) : names.front();
                    if (stamp)
                    {
                        slot->flOrigin = { plugin, project.channels.front().pluginState, 0, false };
                        slot->flOrigin.fingerprint = flpexport::fingerprint (*slot);
                    }
                    return slot;
                }
            }
        }
        catch (const flp::Error&)
        {
        }
    }

    if (engine->needs != Needs::nothing)
        return std::nullopt;
    if (auto slot = nativeslots::make (kind)) // (round 190rh: a state of LYNX's own)
        return slot;
    return makeEffectSlot (kind);
}

std::optional<EffectSlot> newEffect (EffectKind kind, const FlAccess& access, double bpm)
{
    if (effectEngine (kind) != nullptr)
        return makeSlot (kind, access, bpm);
    auto slot = makeEffectSlot (kind);
    // round 173d: a new Hardcore carries the cabinet impulses of the user's FL installation, as one imported from an
    // .flp does (hardcore::fromFl); before, its Cabinet menu did nothing on a new instance. Without FL it has none.
    if (kind == EffectKind::hardcore && access.readFile)
    {
        std::vector<std::pair<int, std::vector<std::uint8_t>>> files;
        for (int c = 1; c <= hardcore::numCabinets; ++c)
        {
            const auto p = resolveFlPath ("%FLStudioFactoryData%\\" + hardcore::cabinetPath (c), access.roots);
            if (p.empty() || (access.fileExists && ! access.fileExists (p)))
                continue;
            if (auto b = access.readFile (p); ! b.empty())
                files.emplace_back (c, std::move (b));
        }
        if (! files.empty())
            slot.state = hardcore::packCabinets (files);
    }
    // round tp172d: an Ember added by hand opens on its Classic panel (the hardware saturator, its role); its multiband
    // page is one click away ("Advanced"). makeEffectSlot's default (the multiband engine) stays, for loaded projects
    if (kind == EffectKind::ember)
        slot.params[(std::size_t) mixsuite::ember::voicing] = 1.0f;
    return slot;
}

std::string effectMenuName (EffectKind kind)
{
    std::string name = effectInfo (kind).name;
    if (const auto* e = effectEngine (kind); e != nullptr && e->beta)
        name += " (beta)";
    return name;
}

std::string instrumentMenuName (const InstrumentEngine& e)
{
    return std::string (e.name) + (e.beta ? " (beta)" : "");
}
void followControl (ChannelDef& c, int index, const FlAccess& fl)
{
    if (c.instrument != InstrumentKind::harmless || index != harmlessComboIndex + 3 || c.modelParams.size() < (std::size_t) harmlessCompIndex)
        return;
    // the type's Maximus state follows the settings (byte count, then the bytes), as FlpImport stores it
    c.modelParams.resize ((std::size_t) harmlessCompIndex);
    const auto type = (int) std::lround (c.modelParams[(std::size_t) harmlessComboIndex + 3]);
    if (type <= 0 || ! fl.readFile)
        return;
    const auto path = resolveFlPath ("%FLStudioFactoryData%\\Plugins\\Fruity\\Generators\\Harmless\\Data\\Compression\\" + std::to_string (type) + ".fst",
                                     fl.roots);
    if (path.empty() || (fl.fileExists && ! fl.fileExists (path)))
        return;
    const auto state = hlfx::maximusStateFromFst (fl.readFile (path));
    if (! state || hlfx::makeMaximusPreset (*state) == nullptr)
        return;
    c.modelParams.push_back ((float) state->size());
    for (const auto byte : *state)
        c.modelParams.push_back ((float) byte);
}

} // namespace lynx::natives
