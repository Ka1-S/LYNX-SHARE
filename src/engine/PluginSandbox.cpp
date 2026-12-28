#include "engine/PluginSandbox.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <string_view>
#include <thread>

#include <juce_gui_extra/juce_gui_extra.h>

#if ! JUCE_WINDOWS
 #include <csignal>
 #include <sys/wait.h>
#endif

#include "core/Denormals.h"
#include "core/HostEnd.h"
#include "core/HostRequests.h"
#include "core/LiveDeadline.h"
#include "core/MissedMidi.h"
#include "core/PluginScanPolicy.h"
#include "engine/JsfxFormat.h"
#include "engine/PluginHost.h"
#include "engine/PluginLoads.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/WindowOwner.h"

#include "core/PeArch.h"
#include "platform/CrashGuard.h"
#include "platform/OwnChild.h"
#include "engine/SandboxShared.h"
#include "engine/SandboxWorker.h"
#include "engine/TimedParameters.h"

// JUCE fix 668 (cmake/LynxPatchJuce.cmake). Declared here: on Windows LYNX's own code is compiled with JUCE's headers as they come
namespace juce
{
const std::atomic<bool>*& lynxPipeGiveUp() noexcept;
void lynxAbandonWorkerProcess (ChildProcessCoordinator&);
}

static_assert (lynx::PluginHost::maxBlockSize == 4096, "SandboxShared.h: SharedBlock::maxFrames");

namespace lynx
{
using namespace sandboxipc;

SandboxMode pluginSandboxMode()
{
    // sandbox.txt: "1" (round 157: each plugin in its own process), "type", "vendor", "all" (round 190jg); else in LYNX's process
    const auto text = safewrite::loadTextLatest (PluginHost::settingsFolder().getChildFile ("sandbox.txt")).trim();
    return text == "1" ? SandboxMode::perPlugin : text == "vendor" ? SandboxMode::perVendor : text == "all" ? SandboxMode::allTogether
           : text == "type" ? SandboxMode::perPluginType : SandboxMode::inProcess;
}

void setPluginSandboxMode (SandboxMode mode)
{
    safewrite::saveSetting (PluginHost::settingsFolder().getChildFile ("sandbox.txt"), mode == SandboxMode::perPlugin ? "1"
                                                                               : mode == SandboxMode::perVendor ? "vendor"
                                                                               : mode == SandboxMode::allTogether ? "all"
                                                                               : mode == SandboxMode::perPluginType ? "type"
                                                                                                                   : "0");
}

bool pluginSandboxEnabled()
{
    return pluginSandboxMode() != SandboxMode::inProcess;
}

void setPluginSandboxEnabled (bool enabled)
{
    setPluginSandboxMode (enabled ? SandboxMode::perPlugin : SandboxMode::inProcess);
}

juce::String sandboxGroupFor (const juce::PluginDescription& description, SandboxMode mode)
{
    switch (mode)
    {
        case SandboxMode::perVendor:
        {
            // the vendor as the plugin reports it; one without a vendor name: by its file's folder (a vendor's plugins
            // usually share one), else on its own
            auto vendor = description.manufacturerName.trim();
            if (vendor.isEmpty() && juce::File::isAbsolutePath (description.fileOrIdentifier))
                vendor = "folder:" + juce::File (description.fileOrIdentifier).getParentDirectory().getFullPathName();
            return vendor.isEmpty() ? juce::String() : "vendor:" + vendor.toLowerCase();
        }
        case SandboxMode::allTogether: return "all";
        case SandboxMode::perPluginType: // every instance of one plugin (its file and class)
            return "plugin:" + description.pluginFormatName + "|" + description.fileOrIdentifier + "|" + juce::String (description.uniqueId);
        case SandboxMode::inProcess:
        case SandboxMode::perPlugin: break;
    }
    return {};
}

namespace
{
juce::File separateListFile() { return PluginHost::settingsFolder().getChildFile ("separate-process.txt"); }
juce::StringArray separateList()
{
    auto lines = juce::StringArray::fromLines (safewrite::loadTextLatest (separateListFile()));
    lines.trim();
    lines.removeEmptyStrings();
    return lines;
}
} // namespace

bool pluginAlwaysSeparate (const juce::String& name)
{
    return name.isNotEmpty() && separateList().contains (name.trim(), true);
}

juce::StringArray pluginsAlwaysSeparate()
{
    return separateList();
}

void setPluginAlwaysSeparate (const juce::String& name, bool on)
{
    if (name.trim().isEmpty())
        return;
    auto list = separateList();
    list.removeString (name.trim(), true);
    if (on)
        list.add (name.trim());
    safewrite::saveSetting (separateListFile(), list.joinIntoString ("\n") + (list.isEmpty() ? "" : "\n"));
}

bool pluginStateIsNothing (const std::string& base64)
{
    const auto dot = base64.find ('.');
    if (dot == std::string::npos)
        return true;
    // (only its beginning is decoded: a sampler's state can be 100 MB; JUCE's base64 is a length, a dot, 6 bits a character)
    const auto size = std::strtoll (base64.c_str(), nullptr, 10);
    const auto head = (int) std::min (size, (long long) 450);
    juce::MemoryBlock b;
    if (head <= 0 || ! b.fromBase64Encoding (juce::String (head) + "." + juce::String (base64.substr (dot + 1, (std::size_t) (head * 8 + 5) / 6))))
        return true;
    const std::string_view text (static_cast<const char*> (b.getData()), b.getSize());
    if (const auto vst3 = text.find ("<VST3PluginState"); vst3 != std::string_view::npos)
    {
        constexpr std::string_view component = "<IComponent>"; // (always the first one; missing when the plugin's getState failed)
        const auto at = text.find (component, vst3);
        if (at == std::string_view::npos)
            return true;
        const auto content = text.substr (at + component.size());
        return content.empty() || content.front() == '<' || content.substr (0, 2) == "0.";
    }
    // core/FlWrapper.cpp's writeFlVst2State: version -9, flags 8 (the plugin saves a chunk), -2, the chunk's size (64 bits)
    constexpr char noChunk[] = { '\xf7', '\xff', '\xff', '\xff', 8, '\xfe', '\xff', '\xff', '\xff', 0, 0, 0, 0, 0, 0, 0, 0 };
    return text.substr (0, sizeof (noChunk)) == std::string_view (noChunk, sizeof (noChunk));
}

// Round 192a: the plugins whose save gave nothing, so that their last known settings were kept (any thread)
namespace
{
struct KeptStates
{
    std::mutex lock;
    juce::StringArray names; // (since the app last took them)
    std::atomic<int> notices { 0 };
};
KeptStates& keptStates()
{
    static auto* k = new KeptStates(); // (never destroyed: a late answer may come while the process ends)
    return *k;
}
} // namespace

void notePluginStateKept (const juce::String& plugin)
{
    crashguard::note (("plugin " + plugin + " saved nothing: its last known settings are kept").toStdString());
    auto& k = keptStates();
    {
        const std::scoped_lock l (k.lock);
        k.names.addIfNotAlreadyThere (plugin);
    }
    ++k.notices;
}

juce::StringArray takePluginStatesKept()
{
    auto& k = keptStates();
    const std::scoped_lock l (k.lock);
    return std::exchange (k.names, {});
}

int pluginStateKeptNotices() noexcept { return keptStates().notices.load(); }

// Round 190wx (C11): plugins LYNX runs in a separate process by itself, a LYNX extra on by default (Settings › LYNX
// extras › "Crash-prone plugins run in a separate process"). 94 % of the crash reports that named plugins (0.1.30 to
// 0.1.34) ran everything in LYNX's own process, and the sandbox caught every crash of 49 plugins in tests. Two sources:
// the plugins at the top of the crash service's list (faults in their own module, several machines), and any plugin
// that crashed or stopped responding on this computer before (crashed-plugins.txt, written when LYNX catches it).
namespace
{
juce::File crashedListFile() { return PluginHost::settingsFolder().getChildFile ("crashed-plugins.txt"); }
std::atomic<bool> crashProneOn { true }; // (ui-options.txt "crashProneSeparate", read by ui/WorkflowExtras.cpp)
const char* const crashServiceTop[] = { "Serum 2", "Vital", "DecentSampler", "LABS", "ValhallaVintageVerb" };
} // namespace

bool crashProneSeparate() { return crashProneOn.load(); }
void setCrashProneSeparate (bool on) { crashProneOn = on; }

bool pluginIsCrashProne (const juce::String& name)
{
    const auto n = name.trim();
    if (n.isEmpty())
        return false;
    for (const auto* top : crashServiceTop)
        if (n.equalsIgnoreCase (top))
            return true;
    auto lines = juce::StringArray::fromLines (crashedListFile().loadFileAsString());
    lines.trim();
    return lines.contains (n, true);
}

bool pluginSeparateByDefault (const juce::String& name)
{
    return crashProneSeparate() && pluginIsCrashProne (name);
}

void rememberPluginCrash (const juce::String& name)
{
    const auto n = name.trim();
    if (n.isEmpty() || n == "?")
        return;
    auto lines = juce::StringArray::fromLines (crashedListFile().loadFileAsString());
    lines.trim();
    lines.removeEmptyStrings();
    if (lines.contains (n, true))
        return;
    lines.add (n);
    safewrite::replaceWithText (crashedListFile(), lines.joinIntoString ("\n") + "\n");
}

// Round 192a: a healthy plugin whose connection was lost on a busy PC was listed here too, up to 0.1.35.1, and the list
// does not say why: the user can take a plugin off it. (Not the crash service's top ones: they are no memory of this PC's.)
juce::StringArray pluginsRememberedAsCrashed()
{
    if (! crashProneSeparate())
        return {};
    auto lines = juce::StringArray::fromLines (crashedListFile().loadFileAsString());
    lines.trim();
    lines.removeEmptyStrings();
    for (const auto* top : crashServiceTop)
        lines.removeString (top, true);
    return lines;
}

bool pluginListedAsCrashProne (const juce::String& name)
{
    return crashProneSeparate() && std::any_of (std::begin (crashServiceTop), std::end (crashServiceTop), [&] (const char* top) { return name.trim().equalsIgnoreCase (top); });
}

void forgetPluginCrash (const juce::String& name)
{
    auto lines = juce::StringArray::fromLines (crashedListFile().loadFileAsString());
    lines.trim();
    lines.removeEmptyStrings();
    if (! lines.contains (name.trim(), true))
        return;
    lines.removeString (name.trim(), true);
    safewrite::replaceWithText (crashedListFile(), lines.joinIntoString ("\n") + (lines.isEmpty() ? "" : "\n"));
}

namespace
{
std::atomic<bool> showAlerts { true };

// separate-process plugins that died this session (round 176a): fixed slots, written from any thread without allocating
constexpr int deathSlots = 16;
struct DeathSlot
{
    char name[128] {}, group[64] {};
    bool crashed = false, bits32 = false, alone = true, cutOff = false;
};
std::array<DeathSlot, deathSlots> deathSlotsArray;
std::atomic<int> deathCount { 0 }, recorded { 0 };

void recordDeath (const char* name, const char* group, bool crashed, bool bits32, bool alone, bool cutOff) noexcept
{
    const auto n = deathCount.fetch_add (1, std::memory_order_acq_rel); // (a group's plugins die together: one slot each)
    auto& slot = deathSlotsArray[(std::size_t) (n % deathSlots)];
    std::memcpy (slot.name, name, sizeof (slot.name));
    slot.name[sizeof (slot.name) - 1] = 0;
    std::memcpy (slot.group, group, sizeof (slot.group));
    slot.group[sizeof (slot.group) - 1] = 0;
    slot.crashed = crashed;
    slot.bits32 = bits32;
    slot.alone = alone;
    slot.cutOff = cutOff;
    recorded.fetch_add (1, std::memory_order_acq_rel);
}
} // namespace

int pluginSandboxDeathCount() noexcept
{
    // (the slots written completely; a group's plugins are recorded one after the other, by the thread that saw it die)
    return recorded.load (std::memory_order_acquire);
}

std::vector<SandboxDeath> pluginSandboxDeaths()
{
    std::vector<SandboxDeath> out;
    const auto n = pluginSandboxDeathCount();
    for (int i = juce::jmax (0, n - deathSlots); i < n; ++i)
    {
        const auto& slot = deathSlotsArray[(std::size_t) (i % deathSlots)];
        out.push_back ({ lynx::utf8text::toJuce (slot.name), slot.crashed, slot.bits32, lynx::utf8text::toJuce (slot.group), slot.alone, slot.cutOff });
    }
    return out;
}

void setPluginSandboxAlerts (bool show)
{
    showAlerts = show;
}

// --- the child side's hooks in LYNX.exe (engine/SandboxWorker.h) ---------------------------------------------------
namespace sandboxhost
{
void setProjectFolder (const juce::String& path)
{
    if (juce::File::isAbsolutePath (path))
        jsfx::setProjectFolder (juce::File (path));
}
std::unique_ptr<juce::AudioPluginInstance> open (const juce::PluginDescription& description, double sampleRate, int blockSize, juce::String& error)
{
    // Round 190zo-A (audit 190zl finding 3): one host per child process (its formats: JUCE's LV2 host alone parses every
    // LV2 bundle in the default folders when it is made), not one per plugin opened: the instances of a plugin type, or
    // a group, share one process now. Never destroyed (the child ends with its plugins). Child's message thread only.
    static auto* shared = new PluginHost (false);
    auto& host = *shared;
    if (description.pluginFormatName == "LV2")
        host.findLv2Plugins(); // (an LV2 URI from a folder outside JUCE's two default ones; round 161)
    return createRightInstance (host.getFormats(), description, sampleRate, blockSize, error);
}
void prepare (juce::AudioPluginInstance& plugin, double sampleRate, int blockSize) { preparePlugin (plugin, sampleRate, blockSize); }
std::string captureState (juce::AudioPluginInstance& plugin) { return capturePluginState (plugin); }
juce::Colour windowColour() { return theme::colour::bg1; }
juce::Image windowIcon() { return logoImage(); }
unsigned x87ControlWord() { return 0; } // (64-bit: no x87 in plugins' maths)
} // namespace sandboxhost

// --- 32-bit plugins (round 176a) -----------------------------------------------------------------------------------
bool bridge32Supported()
{
   #if JUCE_WINDOWS && (defined(__x86_64__) || defined(_M_X64))
    return true;
   #else
    return false;
   #endif
}

juce::File bridge32Executable()
{
    // LYNX_BRIDGE32 (tests): another bridge executable
    if (const auto custom = juce::SystemStats::getEnvironmentVariable ("LYNX_BRIDGE32", {}); custom.isNotEmpty())
        return juce::File (custom);
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("LYNX-bridge32.exe");
}

namespace
{
pearch::Arch fileArch (const juce::File& file)
{
    juce::FileInputStream in (file);
    if (! in.openedOk())
        return pearch::Arch::unknown;
    std::uint8_t head[pearch::headerBytes] {};
    const auto got = in.read (head, (int) sizeof (head));
    return pearch::fromHeader (head, (std::size_t) juce::jmax (0, got));
}

// a module's architecture: a DLL / single-file .vst3 by its header; a VST3 bundle by the module it has (a bundle with a
// 64-bit module is 64-bit even when it also carries a 32-bit one: LYNX loads that one itself)
pearch::Arch moduleArch (const juce::String& path)
{
    if (! juce::File::isAbsolutePath (path))
        return pearch::Arch::unknown;
    const juce::File f (path);
    if (f.isDirectory())
    {
        const auto contents = f.getChildFile ("Contents");
        for (auto arch : { pearch::Arch::x64, pearch::Arch::arm64, pearch::Arch::x86 })
            if (const auto module = contents.getChildFile (pearch::vst3Folder (arch)).getChildFile (f.getFileName()); module.existsAsFile())
                return fileArch (module);
        return pearch::Arch::unknown;
    }
    return f.existsAsFile() ? fileArch (f) : pearch::Arch::unknown;
}
} // namespace

namespace
{
std::mutex creationWatchLock;
std::shared_ptr<const PluginCreationWatch>& creationWatchSlot()
{
    static auto* w = new std::shared_ptr<const PluginCreationWatch>(); // (never destroyed: read until the process ends)
    return *w;
}
} // namespace

void setPluginCreationWatch (std::shared_ptr<const PluginCreationWatch> watch)
{
    const std::scoped_lock l (creationWatchLock);
    creationWatchSlot() = std::move (watch);
}

std::shared_ptr<const PluginCreationWatch> pluginCreationWatch()
{
    const std::scoped_lock l (creationWatchLock);
    return creationWatchSlot();
}

// Round 190zo (audit 190zl finding 2): PACE's licence wrapper, from the module's export directory (core/PeArch.h
// exportRange: the header and a few hundred bytes), once per module file and date for the session.
bool moduleIsLicenceWrapped (const juce::File& module)
{
    juce::FileInputStream in (module);
    if (! in.openedOk())
        return false;
    std::uint8_t head[pearch::headerBytes] {};
    const auto got = in.read (head, (int) sizeof (head));
    const auto range = pearch::exportRange (head, (std::size_t) juce::jmax (0, got));
    if (range.size == 0 || range.size > (1u << 20) || ! in.setPosition ((juce::int64) range.offset))
        return false;
    juce::MemoryBlock block;
    if (in.readIntoMemoryBlock (block, (juce::int64) range.size) != (size_t) range.size)
        return false;
    static constexpr char marker[] = "pace_wrapping_fi"; // (with its terminating zero: the whole exported name)
    const auto* begin = static_cast<const char*> (block.getData());
    return std::search (begin, begin + block.getSize(), marker, marker + sizeof (marker)) != begin + block.getSize();
}

bool isLicenceWrapped (const juce::PluginDescription& description)
{
    if (! juce::File::isAbsolutePath (description.fileOrIdentifier))
        return false;
    juce::File module (description.fileOrIdentifier);
    if (module.isDirectory()) // a VST3 bundle: its 64-bit Windows module (PACE's wrapper is a Windows / macOS thing)
        module = module.getChildFile ("Contents").getChildFile (pearch::vst3Folder (pearch::Arch::x64)).getChildFile (module.getFileName());
    if (! module.existsAsFile())
        return false;
    static std::mutex lock;
    static std::map<juce::String, std::pair<juce::int64, bool>> known;
    const auto stamp = module.getLastModificationTime().toMilliseconds();
    {
        const std::scoped_lock l (lock);
        if (const auto it = known.find (module.getFullPathName()); it != known.end() && it->second.first == stamp)
            return it->second.second;
    }
    const auto wrapped = moduleIsLicenceWrapped (module);
    const std::scoped_lock l (lock);
    known[module.getFullPathName()] = { stamp, wrapped };
    return wrapped;
}

namespace
{
// The answers by module path: the file's date when it was read and whether it is 32-bit. Kept in plugin-bits.txt
// ("<0|1>\t<date ms>\t<path>" lines, issue #209) so a new run need not open the plugins' files again.
struct BitsCache
{
    std::mutex lock;
    std::map<juce::String, std::pair<juce::int64, bool>> entries;
    bool loaded = false, dirty = false;
    std::atomic<bool> refreshing { false };

    static juce::File file() { return PluginHost::settingsFolder().getChildFile ("plugin-bits.txt"); }

    void loadLocked()
    {
        if (loaded)
            return;
        loaded = true;
        juce::StringArray lines;
        lines.addLines (file().loadFileAsString());
        for (const auto& line : lines)
        {
            const auto bits = line.upToFirstOccurrenceOf ("\t", false, false);
            const auto rest = line.fromFirstOccurrenceOf ("\t", false, false);
            const auto path = rest.fromFirstOccurrenceOf ("\t", false, false);
            if ((bits == "0" || bits == "1") && path.isNotEmpty())
                entries[path] = { rest.upToFirstOccurrenceOf ("\t", false, false).getLargeIntValue(), bits == "1" };
        }
    }

    void saveLocked()
    {
        if (! dirty)
            return;
        dirty = false;
        juce::String text;
        for (const auto& [path, entry] : entries)
            text << (entry.second ? "1" : "0") << "\t" << juce::String (entry.first) << "\t" << path << "\n";
        safewrite::replaceWithText (file(), text);
    }
};

BitsCache& bitsCache()
{
    static auto* cache = new BitsCache(); // (never destroyed: a background refresh may still run at exit)
    return *cache;
}

juce::int64 moduleStamp (const juce::String& fileOrIdentifier)
{
    const juce::File f (juce::File::isAbsolutePath (fileOrIdentifier) ? fileOrIdentifier : juce::String());
    return f.getFullPathName().isEmpty() ? 0 : f.getLastModificationTime().toMilliseconds();
}

bool hasModuleFile (const juce::PluginDescription& d)
{
    return d.pluginFormatName == "VST" || d.pluginFormatName == "VST3";
}
} // namespace

bool isModule32Bit (const juce::String& fileOrIdentifier)
{
    if (! bridge32Supported())
        return false;
    // cached by path and date: the plugin menus and the scan ask often, and the answer only changes with the file
    auto& cache = bitsCache();
    const auto stamp = moduleStamp (fileOrIdentifier);
    {
        const std::scoped_lock l (cache.lock);
        cache.loadLocked();
        if (const auto it = cache.entries.find (fileOrIdentifier); it != cache.entries.end() && it->second.first == stamp)
            return it->second.second;
    }
    const auto is32 = moduleArch (fileOrIdentifier) == pearch::Arch::x86;
    const std::scoped_lock l (cache.lock);
    cache.entries[fileOrIdentifier] = { stamp, is32 };
    cache.dirty = true;
    return is32;
}

std::optional<bool> knownPlugin32Bit (const juce::PluginDescription& description)
{
    if (! bridge32Supported() || ! hasModuleFile (description))
        return false;
    auto& cache = bitsCache();
    const std::scoped_lock l (cache.lock);
    cache.loadLocked();
    if (const auto it = cache.entries.find (description.fileOrIdentifier); it != cache.entries.end())
        return it->second.second;
    return std::nullopt;
}

void refreshPluginBitness (const juce::Array<juce::PluginDescription>& types, std::function<void()> changed)
{
    if (! bridge32Supported())
        return;
    auto& cache = bitsCache();
    if (cache.refreshing.exchange (true))
        return; // (one at a time: the running one answers the same plugins)
    juce::StringArray paths;
    for (const auto& t : types)
        if (hasModuleFile (t))
            paths.addIfNotAlreadyThere (t.fileOrIdentifier);
    const auto launched = juce::Thread::launch (juce::Thread::Priority::low, [paths, changed = std::move (changed), &cache] {
        bool any = false;
        for (const auto& path : paths)
        {
            const auto stamp = moduleStamp (path); // (the date: no read of the file itself)
            {
                const std::scoped_lock l (cache.lock);
                cache.loadLocked();
                if (const auto it = cache.entries.find (path); it != cache.entries.end() && it->second.first == stamp)
                    continue;
            }
            const auto is32 = moduleArch (path) == pearch::Arch::x86;
            const std::scoped_lock l (cache.lock);
            const auto it = cache.entries.find (path);
            any = any || it == cache.entries.end() || it->second.second != is32;
            cache.entries[path] = { stamp, is32 };
            cache.dirty = true;
        }
        {
            const std::scoped_lock l (cache.lock);
            cache.saveLocked();
        }
        cache.refreshing = false;
        if (any && changed)
            juce::MessageManager::callAsync (changed);
    });
    if (! launched)
        cache.refreshing = false;
}

bool waitForPluginBitness (int ms)
{
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (0, ms);
    while (bitsCache().refreshing && juce::Time::getMillisecondCounter() < until)
        juce::Thread::sleep (5);
    return ! bitsCache().refreshing;
}

bool isPlugin32Bit (const juce::PluginDescription& description)
{
    return (description.pluginFormatName == "VST" || description.pluginFormatName == "VST3") && isModule32Bit (description.fileOrIdentifier);
}


#if JUCE_WINDOWS || LYNX_POSIX_SANDBOX
namespace
{

class SandboxSession;

// Round 192a: the clock of every limit a plugin's process has, without the time the PC slept (Linux and macOS leave that out of
// the usual one). A block or an answer on its way as the lid was closed is not hours late in the morning.
double awakeMs() noexcept
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
   #if JUCE_WINDOWS
    ULONGLONG awake = 0; // (100 ns)
    if (QueryUnbiasedInterruptTime (&awake))
        if (const auto slept = (double) GetTickCount64() - (double) awake / 10000.0; slept > 1000.0) // (both tick every 15 ms)
            return now - slept;
   #endif
    return now;
}

// How long LYNX waits for a plugin that is opened or set up again: one that does nothing is given up on after 30 s, one that
// works after 5 minutes.
// LYNX_TEST_OPEN_MS=<base>,<stall>,<cap> (--slowhost191ptest): shorter limits, so the test needs seconds, not minutes
scanpolicy::ChildWatch openWatch()
{
    const auto limits = juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_OPEN_MS", {}), ",", {});
    return limits.size() == 3 ? scanpolicy::ChildWatch (limits[0].getIntValue(), limits[1].getIntValue(), limits[2].getIntValue(), false)
                              : scanpolicy::ChildWatch (scanpolicy::baseTimeoutMs, scanpolicy::stallMs, scanpolicy::busyCapMs, false);
}

// What the child says it does meanwhile (SharedBlock::activity...), for that watch
void reportActivity (scanpolicy::ChildWatch& watch, std::uint32_t& beat, const SharedBlock& block, int elapsedMs) noexcept
{
    if (const auto b = block.activityBeat.load(); b != beat)
    {
        beat = b;
        scanpolicy::ChildActivity a;
        a.cpuMs = block.activityCpuMs.load();
        a.readBytes = (long long) block.activityReadKb.load() * 1024;
        a.faults = block.activityFaults.load();
        a.windows = (int) block.activityWindows.load();
        watch.report (elapsedMs, a);
    }
}

// Round 192a: the save, undo... in which this thread reads or loads many plugins (ScopedStatePass; 0: none)
std::uint64_t currentStatePass() noexcept;
StatePatience currentStatePatience() noexcept;

// One child process (round 190jg: it may host a group of plugins, each a SandboxSession with its own slot, shared block
// and doorbells). The connection (JUCE's pipe), the child's pid watch and the requests with replies are the process's;
// when the process dies (a crash, or its message thread stopped answering) every plugin in it is marked dead.
class SandboxProcess final : private juce::ChildProcessCoordinator, public std::enable_shared_from_this<SandboxProcess>
{
public:
    SandboxProcess (juce::String groupKey, bool is32) : group (std::move (groupKey)), bits32 (is32) {}

    // (on a thread of its own once a plugin ran in it: retireSession)
    ~SandboxProcess() override
    {
        std::shared_ptr<OwnChild> held;
        {
            const std::scoped_lock l (watchLock);
            closing = true;
            stopWatching();
            held = child;
        }
        if (startGivenUp) // (round 192a2: it was asked for nothing yet, and may not even listen: ended by force)
        {
            juce::lynxAbandonWorkerProcess (*this);
            return;
        }
        // round 192a: JUCE's kill message is only looked at by the child's message thread; this one starts the child's own
        // watch over its end (engine/SandboxWorker.cpp EndGuard). Not to a process that ended: Windows would wait for it.
        if (launched && ! (dead && crashedDeath && ! cutOff))
            sendMessageToWorker (encode (juce::ValueTree ("end").setProperty ("reads", false, nullptr).setProperty ("unwanted", ! everUsed.load(), nullptr)));
        killWorkerProcess();
        reapLater (std::move (held));
    }

    // `giveUp` (round 192a2): turns true when nobody wants the plugin any more, and this ends at once (false; wasGivenUp())
    bool start (const juce::File& executable, const std::atomic<bool>* giveUp = nullptr)
    {
        const juce::ScopedValueSetter<const std::atomic<bool>*> waits (juce::lynxPipeGiveUp(), giveUp);
        // no stream flags: JUCE's default sends the child's stdout and stderr into a pipe nobody reads here, and a plugin that
        // printed more than the pipe holds (64 KB on Linux) stopped for good in write(), its process with it (round 191o)
        // (round 192a: a patient connection. Lost means closed; that the process ended is the watch's to see, and that a plugin
        // hangs shows in its own work: a block, a set-up or an answer that does not come)
        launched = launchWorkerProcess (executable, pluginSandboxId, patientConnectionMs, 0);
        trace ("parent: child launched " + juce::String ((int) launched) + " group " + group);
        startGivenUp = giveUp != nullptr && giveUp->load();
        if (startGivenUp)
            return false;
        if (launched) // (round 192a: Windows, where a process does not see that its parent ended)
            sendMessageToWorker (encode (juce::ValueTree ("lynx").setProperty ("pid", OwnChild::ownPid(), nullptr)));
        return launched;
    }

    bool wasGivenUp() const noexcept { return startGivenUp; }

    const juce::String group;
    const bool bits32;
    std::atomic<int> pid { 0 };
    std::atomic<bool> everUsed { false }; // (round 192a2: LYNX had a plugin of it; one that nobody took has nothing to save)

    int nextSlot() noexcept { return slots++; }
    int pluginCount() const
    {
        const std::scoped_lock l (sessionsLock);
        return (int) sessions.size();
    }
    bool isDead() const noexcept { return dead.load(); }
    bool diedCrashing() const noexcept { return crashedDeath.load(); } // (else it stopped answering; round 190zo)
    bool wasCutOff() const noexcept { return cutOff.load(); }           // (round 192a: ... or its connection broke)

    void add (SandboxSession* s)
    {
        const std::scoped_lock l (sessionsLock);
        sessions.push_back (s);
    }
    void remove (SandboxSession* s)
    {
        const std::scoped_lock l (sessionsLock);
        sessions.erase (std::remove (sessions.begin(), sessions.end(), s), sessions.end());
    }

    // the process ended or stopped answering: all its plugins go silent (not on the audio thread: it takes a lock)
    void markDead (bool crashed);
    void cutOffForTest() { handleConnectionLost(); }

    // Linux (round 161) and macOS: the moment the child process ends (a crash, abort, kill), its plugins are marked dead;
    // before, a crash was noticed only by the audio block's 0.5 s timeout or the connection's own ping
    // (round 192a: from the child's first message on, on the connection's thread; the answer to "open" is the second chance)
    void watchChild (int childPid)
    {
        const std::scoped_lock l (watchLock);
        if (closing || childPid <= 0)
            return;
        pid = childPid;
        if (child == nullptr && ! std::exchange (lookedAtChild, true))
        {
            std::string why;
            child = OwnChild::take (childPid, why);
            if (child == nullptr)
                crashguard::note ("the plugin process " + std::to_string (childPid) + " is never ended by force: " + why);
        }
       #if JUCE_LINUX && defined(SYS_pidfd_open)
        if (childPid <= 0 || watcher.joinable())
            return;
        const int fd = (int) ::syscall (SYS_pidfd_open, (pid_t) childPid, 0);
        // (round 192a: no pidfd (Linux before 5.3): looked at every second; nothing else would notice, now that no ping has to come)
        const auto looked = fd < 0 ? child : nullptr;
        if (fd < 0 && looked == nullptr)
            return;
        stopFd = ::eventfd (0, EFD_CLOEXEC);
        if (stopFd < 0)
        {
            if (fd >= 0)
                ::close (fd);
            return;
        }
        watcher = std::thread ([this, fd, looked] {
            pollfd fds[2] = { { fd, POLLIN, 0 }, { stopFd, POLLIN, 0 } }; // (poll skips an fd below 0)
            auto ended = false;
            for (;;)
            {
                const auto n = ::poll (fds, 2, fd < 0 ? 1000 : -1);
                if (n < 0 && errno == EINTR)
                    continue;
                ended = n == 0 ? looked != nullptr && looked->hasEnded() : (fds[0].revents & POLLIN) != 0;
                if (n != 0 || ended)
                    break;
            }
            if (ended)
            {
                trace ("parent: child process ended");
                markDead (true);
            }
            if (fd >= 0)
                ::close (fd);
        });
       #elif JUCE_MAC
        // macOS: the same, through a kqueue watching the pid's exit (EVFILT_USER wakes it to stop)
        if (childPid <= 0 || watcher.joinable())
            return;
        stopFd = ::kqueue();
        if (stopFd < 0)
            return;
        struct kevent changes[2];
        EV_SET (&changes[0], (uintptr_t) childPid, EVFILT_PROC, EV_ADD | EV_ONESHOT, NOTE_EXIT, 0, nullptr);
        EV_SET (&changes[1], 1, EVFILT_USER, EV_ADD | EV_CLEAR, 0, 0, nullptr);
        if (::kevent (stopFd, changes, 2, nullptr, 0, nullptr) != 0)
        {
            ::close (stopFd);
            stopFd = -1;
            return;
        }
        watcher = std::thread ([this] {
            struct kevent event {};
            while (::kevent (stopFd, nullptr, 0, &event, 1, nullptr) < 0 && errno == EINTR)
            {
            }
            if (event.filter == EVFILT_PROC)
            {
                trace ("parent: child process ended");
                markDead (true);
            }
        });
       #elif JUCE_WINDOWS
        // Windows (issue #159): the same through a thread-pool wait on the process handle. Before, a crash was noticed
        // only when JUCE's pipe read gave up waiting for the child to connect again (its 10 s timeout) or the ping
        // failed: until then every message to the child (a state save, a parameter, the close) waited those 10 s on
        // the pipe of a process that was gone.
        if (childPid <= 0 || childWait != nullptr)
            return;
        childProcess = OpenProcess (SYNCHRONIZE, FALSE, (DWORD) childPid);
        if (childProcess == nullptr)
            return;
        if (! RegisterWaitForSingleObject (&childWait, childProcess, &SandboxProcess::childEnded, this, INFINITE, WT_EXECUTEONLYONCE))
        {
            childWait = nullptr;
            CloseHandle (childProcess);
            childProcess = nullptr;
        }
       #else
        juce::ignoreUnused (childPid);
       #endif
    }

    struct Answer
    {
        juce::ValueTree message; // (invalid: none came)
        bool owed = false;       // it is still to come (a state: SandboxSession::lateAnswer gets it)
        bool begun = false;      // the process got to it (false: it was still in line, or never sent)
        bool cancelled = false;  // `inLine` said so
    };

    // A request with an answer (any thread; round 192a: side by side, core/HostRequests.h). Matched by sequence number, so an
    // answer that comes too late for one request is never taken for another's.
    // `whileWaiting` (round 190zo): called about every 100 ms with the seconds waited so far (the message thread keeps
    // its window painted and answering while a child makes a plugin).
    // No answer after `timeoutMs`: nobody waits for it any more, but it stays wanted. That never ends the process by itself
    // (round 191p: a sampler with a large library takes its time; round 192a: nor does a request that only waited in line);
    // only a process that has given no sign for `silentTooLongMs` although an answer is overdue is given up on, at the
    // next request.
    // `working` (round 191p, kind open; the ms the process has had for it, about every 100 ms): with it, `timeoutMs` does not
    // end the wait, but the moment this says the child no longer works on the answer; the process is given up on then. The
    // time a request waits in line is not the plugin's.
    // `inLine` (round 192a, with `working`; the seconds waited, the plugin it waits for, whether its turn has come): called
    // from the first time it is seen to stand in line. False = it is not wanted any more: whatever the process does with it is
    // ignored, and nothing is held against the process for it.
    // `giveUp` (round 192a2, with `working`): turns true when the answer is not wanted any more, whatever the process is doing.
    using InLine = std::function<bool (double, const juce::String&, bool)>;
    Answer ask (juce::ValueTree message, int slot, hostrequests::Kind kind, int timeoutMs, const std::function<void (double)>& whileWaiting = {},
                const std::function<bool (int)>& working = {}, const InLine& inLine = {}, const std::atomic<bool>* giveUp = nullptr)
    {
        if (dead)
            return {};
        for (int i = 0; silentForMs() >= silentTooLongMs; ++i)
        {
            if (i == 5) // (round 192a: LYNX itself may have been stopped all that time, and the answer be in the pipe)
            {
                markDead (false);
                return {};
            }
            juce::Thread::sleep (100);
        }
        const auto pass = kind == hostrequests::Kind::open ? 0 : currentStatePass();
        const auto start = now();
        const auto waiter = std::make_shared<Waiter>();
        auto seq = 0;
        {
            const std::scoped_lock l (requestsLock);
            seq = book.add (slot, kind, start);
            waiters[seq] = waiter;
        }
        message.setProperty ("slot", slot, nullptr).setProperty ("seq", seq, nullptr);
        if (! send (message))
        {
            const std::scoped_lock l (requestsLock);
            waiters.erase (seq);
            book.forget (seq);
            return {};
        }
        auto own = -1.0; // (when its turn came)
        auto stoodInLine = false;
        for (;;)
        {
            const auto waited = now() - start;
            if (waiter->ready.wait (working ? 100 : juce::jlimit (0, 100, timeoutMs - (int) waited)) || dead)
                break;
            const auto sofar = now() - start;
            if (whileWaiting)
                whileWaiting (sofar / 1000.0);
            if (giveUp != nullptr && giveUp->load())
            {
                const std::scoped_lock l (requestsLock);
                waiters.erase (seq);
                book.cancel (seq);
                return { {}, false, own >= 0.0, true };
            }
            if (! working)
            {
                if (sofar >= timeoutMs)
                    break;
                continue;
            }
            auto stuckInLine = false;
            auto busySlot = -1;
            if (own < 0.0)
            {
                const std::scoped_lock l (requestsLock);
                if (book.isBegun (seq) || book.isAlone (seq))
                    own = waited;
                stuckInLine = book.lastSignMs (now()) >= silentTooLongMs;
                if (const auto* current = book.current(); current != nullptr && own < 0.0)
                    busySlot = current->slot;
            }
            stoodInLine = stoodInLine || own < 0.0;
            if (inLine && stoodInLine && ! inLine (sofar / 1000.0, nameOf (busySlot), own >= 0.0))
            {
                const std::scoped_lock l (requestsLock);
                waiters.erase (seq);
                book.cancel (seq);
                return { {}, false, own >= 0.0, true };
            }
            if (own < 0.0 ? stuckInLine : ! working ((int) (sofar - own)))
                break;
        }
        auto givenUp = false, begun = false;
        {
            const std::scoped_lock l (requestsLock);
            waiters.erase (seq);
            if (waiter->answered) // (also one that came between the last look and here)
                return { waiter->answer, false, true };
            begun = book.isBegun (seq);
            givenUp = working != nullptr && ! dead;
            if (! givenUp)
            {
                book.setOverdue (seq);
                shared.timedOut (pass, now() - start);
            }
        }
        if (givenUp)
        {
            markDead (false); // (its message thread is stuck in that plugin, or in one before it: the whole process)
            const std::scoped_lock l (requestsLock);
            book.forget (seq); // (after markDead, which looks who was only in line)
        }
        return { {}, ! givenUp, begun };
    }

    // Round 192a: asked without anybody waiting here: the answer says it was done (the plugin's window, its set-up)
    void askAside (juce::ValueTree message, int slot, hostrequests::Kind kind)
    {
        if (dead)
            return;
        auto seq = 0;
        {
            const std::scoped_lock l (requestsLock);
            seq = book.add (slot, kind, now());
        }
        if (! send (message.setProperty ("slot", slot, nullptr).setProperty ("seq", seq, nullptr)))
        {
            const std::scoped_lock l (requestsLock);
            book.forget (seq);
        }
    }

    // round 192a: a request stands in line behind something that never ends (as in ask)
    bool isStuck() const
    {
        const std::scoped_lock l (requestsLock);
        return ! book.isEmpty() && book.lastSignMs (now()) >= silentTooLongMs;
    }

    // round 191p: whether the process is known to be slow at the moment (somebody stopped waiting for its answer)
    bool isBusy() const
    {
        const std::scoped_lock l (requestsLock);
        return book.isBehind();
    }
    // round 192a: a backup in the background does not wait for a set-up (an export's, with its window and Cancel, may take minutes)
    bool isSettingUp() const
    {
        const std::scoped_lock l (requestsLock);
        return book.settingUp();
    }
    bool isSettingUpWell() const
    {
        const std::scoped_lock l (requestsLock);
        return book.settingUpWell (awakeMs());
    }
    // round 192a (Q88): the plugin the process sets up or opens now, whose turn comes before any question (its name; empty: one nobody
    // wants any more). nullopt: none, or it has given no sign for long
    std::optional<juce::String> settingUpNow() const
    {
        auto slot = -1;
        {
            const std::scoped_lock l (requestsLock);
            if (! book.settingUpWell (awakeMs()))
                return {};
            if (const auto* current = book.current(); current != nullptr && (current->kind == hostrequests::Kind::open || current->kind == hostrequests::Kind::setUp))
                slot = current->slot;
            else if (const auto line = book.opensInLine(); ! line.empty())
                slot = line.front();
        }
        return nameOf (slot);
    }
    // a state loaded after the question makes its answer worthless: it is dropped when it comes
    void dropLateState (int slot)
    {
        const std::scoped_lock l (requestsLock);
        book.dropStates (slot);
    }
    // Round 192a: a state is waited for as long as `ms`, less in a pass that waited for this process already (SharedWait)
    int stateLimit (int ms) const
    {
        const std::scoped_lock l (requestsLock);
        return shared.limit (currentStatePass(), ms);
    }
    void waitedInVain (double ms)
    {
        const std::scoped_lock l (requestsLock);
        shared.timedOut (currentStatePass(), ms);
    }
    juce::String nameOf (int slot) const; // (the plugin of a slot; empty: none there)
    // Round 192a: the plugin whose settings are read or loaded while this one's window waits to be shown (empty: it does not)
    juce::String windowWaitsFor (int slot) const;

    void tell (const juce::ValueTree& message)
    {
        if (! dead)
            send (message);
    }

private:
    // round 192a: false: it did not go out. A long one may be half in the pipe then, and nothing after it is understood
    bool send (const juce::ValueTree& message)
    {
        const auto data = encode (message);
        if (sendMessageToWorker (data))
            return true;
        if (data.getSize() > wholeMessageBytes)
        {
            trace ("parent: a message of " + juce::String ((juce::int64) data.getSize()) + " bytes did not go out");
            const auto held = ownChild();
            cutOff = held != nullptr && ! held->hasEnded() && ! dead;
            markDead (true);
        }
        return false;
    }
    std::shared_ptr<OwnChild> ownChild()
    {
        const std::scoped_lock l (watchLock);
        return child;
    }

    void handleMessageFromWorker (const juce::MemoryBlock& data) override
    {
        auto message = juce::ValueTree::readFromData (data.getData(), data.getSize());
        if (message.hasType ("hello")) // round 192a: the process is there, and no plugin runs in it yet
        {
            watchChild ((int) message["pid"]);
            return;
        }
        if (message.hasType ("key")) // a key the plugin's window left unused (issue #99), never an ask() reply
        {
            const juce::KeyPress key ((int) message["code"], juce::ModifierKeys ((int) message["mods"]), (juce::juce_wchar) (int) message["char"]);
            juce::MessageManager::callAsync ([key] { runSecondaryWindowKey (key); });
            return;
        }
        const auto seq = (int) message["seq"];
        const std::scoped_lock l (requestsLock);
        if (message.hasType ("begin")) // round 192a
        {
            if (const auto* r = book.begun (seq, now()); r != nullptr && r->kind == hostrequests::Kind::setUp)
                setUpMoved (r->slot, false, {});
            return;
        }
        const auto request = book.answered (seq, now());
        shared.answered();
        trace ("parent: reply received " + message.getType().toString() + (request && request->overdue ? " (late)" : ""));
        if (const auto it = waiters.find (seq); it != waiters.end())
        {
            it->second->answer = message;
            it->second->answered = true;
            it->second->ready.signal();
        }
        else if (request && request->kind == hostrequests::Kind::setUp)
            setUpMoved (request->slot, true, message);
        else if (request)
            takeLate (*request, message);
    }

    // (requestsLock held) round 192a: a plugin's set-up has begun, or is done (SandboxSession::askSetUp)
    void setUpMoved (int slot, bool isDone, const juce::ValueTree& answer);

    // (requestsLock held) round 191p: the answer to a request that timed out goes to its plugin, if it is still wanted
    void takeLate (const hostrequests::Request& request, const juce::ValueTree& message);

    static double now() { return awakeMs(); }
    double silentForMs() const
    {
        const std::scoped_lock l (requestsLock);
        return book.silentForMs (now());
    }

    void handleConnectionLost() override
    {
        trace ("parent: connection lost");
        // round 192a: it broke, which a crash also does. The process that ended is a crash; one that runs on is cut off: its
        // plugins are silent as after a crash, but nothing is wrong with them (MainComponent starts them again by itself)
        const auto held = ownChild();
        auto runs = held != nullptr;
        for (int i = 0; runs && i < 50; ++i) // (a process that crashes closes its pipe a moment before it is gone)
        {
            runs = ! held->hasEnded() && ! dead && ! closing;
            if (runs)
                juce::Thread::sleep (10);
        }
        cutOff = runs && ! closing && ! dead;
        markDead (true);
    }

   #if JUCE_WINDOWS
    static void CALLBACK childEnded (PVOID context, BOOLEAN /*timedOut*/)
    {
        trace ("parent: child process ended");
        static_cast<SandboxProcess*> (context)->markDead (true);
    }
   #endif

    // Round 192a: this process was given up on, which no plugin in it comes back from. One that still listens is asked to end,
    // and to answer the states LYNX asked for first (they are kept: SandboxSession::lateAnswer). One whose connection broke
    // (`listens` false) but that did not end is only left to reapLater. The plugins stay in the project, silent, as before.
    void endGivenUp (bool listens);

    // Round 192a: the child ends itself (core/HostEnd.h); one that has not after the longest time it has for that, and a
    // minute more, cannot: LYNX ends it then, if it is still the process it started. Any thread, once.
    void reapLater (std::shared_ptr<OwnChild> held)
    {
        if (held == nullptr || reaping.exchange (true))
            return;
        try
        {
            std::thread ([held = std::move (held), wait = reapAfter] {
                if (held->waitForEnd (wait))
                    return;
                std::string why;
                const auto ended = held->end (why);
                crashguard::note ("the plugin process " + std::to_string (held->who().pid)
                                  + (ended ? " did not end by itself: ended by force" : " did not end by itself, and was left alone: " + why));
            }).detach();
        }
        catch (...) {} // (no thread to be had: the child's own watch is what there is)
    }

    void stopWatching() // (watchLock held; the watch itself never takes it)
    {
       #if JUCE_WINDOWS
        if (childWait != nullptr)
            UnregisterWaitEx (childWait, INVALID_HANDLE_VALUE); // (waits for a callback in flight)
        childWait = nullptr;
        if (childProcess != nullptr)
            CloseHandle (childProcess);
        childProcess = nullptr;
       #endif
       #if JUCE_LINUX
        if (watcher.joinable())
        {
            const std::uint64_t one = 1;
            juce::ignoreUnused (::write (stopFd, &one, sizeof (one)));
            watcher.join();
        }
        if (stopFd >= 0)
            ::close (stopFd);
        stopFd = -1;
       #elif JUCE_MAC
        if (watcher.joinable())
        {
            struct kevent stop;
            EV_SET (&stop, 1, EVFILT_USER, 0, NOTE_TRIGGER, 0, nullptr);
            ::kevent (stopFd, &stop, 1, nullptr, 0, nullptr);
            watcher.join();
        }
        if (stopFd >= 0)
            ::close (stopFd);
        stopFd = -1;
       #endif
    }

   #if JUCE_LINUX || JUCE_MAC
    std::thread watcher;
    int stopFd = -1;
   #elif JUCE_WINDOWS
    HANDLE childProcess = nullptr, childWait = nullptr;
   #endif
    std::mutex watchLock;             // (round 192a: the watch starts on the connection's thread)
    std::shared_ptr<OwnChild> child;  // (watchLock) the process itself, to end it by force; none when it cannot be shown to be ours
    bool lookedAtChild = false;       // (watchLock) once: a refusal is not asked for again
    bool launched = false, startGivenUp = false; // (both: the thread that starts it, then the one that ends it)
    std::atomic<bool> reaping { false };
    const int reapAfter = hostend::reapAfterMs (hostend::limitsFrom (std::getenv ("LYNX_TEST_END_MS")));
    std::atomic<bool> dead { false }, closing { false }, crashedDeath { false }, cutOff { false };
    std::atomic<int> slots { 0 };
    mutable std::mutex sessionsLock;
    std::vector<SandboxSession*> sessions;
    struct Waiter
    {
        juce::WaitableEvent ready;
        juce::ValueTree answer; // (requestsLock)
        bool answered = false;  // (requestsLock)
    };
    mutable std::mutex requestsLock; // (round 191p: taken before sessionsLock where both are held, never after it)
    hostrequests::Book book;
    hostrequests::SharedWait shared;
    std::map<int, std::shared_ptr<Waiter>> waiters; // (the requests somebody waits for, by sequence number)
    // (LYNX_TEST_SILENT_MS, --slowhost191ptest: seconds, not minutes)
    const double silentTooLongMs = [] {
        const auto ms = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_SILENT_MS", {}).getIntValue();
        return ms > 0 ? (double) ms : (double) scanpolicy::busyCapMs;
    }();
};

// One plugin in a sandbox process: its slot there, its shared block and doorbells (each plugin keeps its own, so one
// plugin's block never waits for another's, and a hung plugin times out alone).
class SandboxSession final
{
public:
    explicit SandboxSession (std::shared_ptr<SandboxProcess> p) : process (std::move (p)), slot (process->nextSlot())
    {
        static std::atomic<int> counter { 0 };
       #if JUCE_WINDOWS
        const auto pid = (int) GetCurrentProcessId();
       #else
        const auto pid = (int) ::getpid();
       #endif
        baseName = "LYNX-sandbox-" + juce::String (pid) + "-" + juce::String (++counter);
        created = channel.create (baseName);
        process->add (this);
    }

    ~SandboxSession()
    {
        process->remove (this);
        if (! process->isDead())
            process->tell (juce::ValueTree ("close").setProperty ("slot", slot, nullptr));
        process = nullptr; // (the last one ends the child: JUCE's kill message, then the pipe)
    }

    bool ready() const noexcept { return created; }
    const juce::String& name() const noexcept { return baseName; }
    SharedBlock* block() noexcept { return channel.block(); }
    void childAttached() { channel.unlinkName(); }
    bool isDead() const noexcept { return dead.load(); }
    SandboxProcess& owner() noexcept { return *process; }
    const SandboxProcess& owner() const noexcept { return *process; }
    int pid() const noexcept { return process->pid; }
    int slotIndex() const noexcept { return slot; }

    // `crashed`: the process ended or its connection broke; else it stopped answering (a hang). Any thread (the audio
    // thread on a block's timeout): the death is only recorded (no allocation, no lock); the UI tells the user
    // (pluginSandboxDeaths, MainComponent).
    // `quiet` (round 192a): nothing is lost, so nothing is told
    void markDead (bool crashed, bool alone = true, bool quiet = false)
    {
        if (dead.exchange (true))
            return;
        channel.signalResponse(); // an audio thread waiting for a block that will never come returns now (round 161)
        if (showAlerts && ! quiet)
            recordDeath (nameCopy, groupCopy, crashed, process->bits32, alone, process->wasCutOff());
    }

    void setPluginName (const juce::String& n)
    {
        pluginName = n;
        n.copyToUTF8 (nameCopy, sizeof (nameCopy));
        process->group.copyToUTF8 (groupCopy, sizeof (groupCopy));
    }

    juce::ValueTree ask (const juce::ValueTree& message, hostrequests::Kind kind, int timeoutMs)
    {
        if (dead)
            return {};
        return process->ask (message, slot, kind, timeoutMs).message;
    }
    void askAside (const juce::ValueTree& message, hostrequests::Kind kind)
    {
        if (! dead)
            process->askAside (message, slot, kind);
    }
    juce::String windowWaitsFor() const { return dead ? juce::String() : process->windowWaitsFor (slot); }
    const juce::String& plugin() const noexcept { return pluginName; }

    // --- round 191p: the plugin's state. The child reads and loads it on its message thread, which a sampler with a large
    // library can hold for longer than LYNX waits. Such a plugin keeps running; its answer is kept when it comes; and
    // whoever asked is told that what it got is the last state known, not the current one.
    juce::String lastState() const
    {
        const std::scoped_lock l (stateMutex);
        return state;
    }
    void setLastState (const juce::String& s)
    {
        const std::scoped_lock l (stateMutex);
        state = s;
    }
    // round 192a: the state the plugin gave. One that holds nothing (its save failed) never replaces one that is known
    void takeState (const juce::String& s)
    {
        const auto nothing = [] (const juce::String& x) { return pluginStateIsNothing (x.substring (0, 700).toStdString()); }; // (all it reads)
        gaveNothing = nothing (s) && ! nothing (lastState());
        if (gaveNothing)
        {
            if (! keptTold.exchange (true))
                notePluginStateKept (pluginName);
            return;
        }
        setLastState (s);
    }

    bool stateDue() const noexcept { return stateOwed.load(); }
    bool savedNothing() const noexcept { return gaveNothing.load(); } // (its last save: lastState() is an older one)

    // true: lastState() is the plugin's state now. `patience` background: nothing waits for a plugin known to be slow (it
    // is asked, and its answer serves the next one who asks)
    bool readState (StatePatience patience, const std::function<void (double)>& whileWaiting)
    {
        if (dead)
            return false;
        const auto background = patience == StatePatience::background;
        const auto known = stateTookMs.load();
        // (nor for one that would only wait behind a slow plugin of the same process)
        const auto limit = background ? (known > stateWaitMs || process->isBusy() || process->isSettingUp() ? 0 : stateWaitMs)
                                      : process->stateLimit (juce::jlimit (stateWaitMs, stateWaitMaxMs, (int) juce::jmin (2.0 * known, 1.0e6)));
        if (stateOwed.load())
        {
            // asked before and not answered yet: a second question would only wait behind the first
            if (background)
                return false;
            const auto start = awakeMs();
            while (stateOwed.load() && ! dead)
            {
                const auto waited = awakeMs() - start;
                if (waited >= limit)
                {
                    process->waitedInVain (waited);
                    return false;
                }
                stateCame.wait (juce::jmin (100, juce::jmax (1, limit - (int) waited)));
                if (whileWaiting)
                    whileWaiting (waited / 1000.0);
            }
        }
        stateCame.reset();
        const auto start = awakeMs();
        stateOwed = true;
        const auto r = process->ask (juce::ValueTree ("getState"), slot, hostrequests::Kind::readState, limit, whileWaiting);
        if (! r.message.isValid())
        {
            if (! r.owed)
                stateOwed = false; // (it could not be asked, or the process is gone; else owed until lateAnswer)
            return false;
        }
        stateOwed = false;
        if (! r.message.hasProperty ("state")) // (round 192a: an answer that says nothing of the plugin is no state)
            return false;
        stateTookMs = awakeMs() - start;
        takeState (r.message["state"].toString());
        return true;
    }

    // round 192a: who gets the parameter values that come with a loaded state's answer ({}: nobody any more, once it returns)
    void onValues (std::function<void (const juce::MemoryBlock&, int load)> f)
    {
        const std::scoped_lock l (valuesLock);
        values = std::move (f);
    }
    void valuesCame (const juce::ValueTree& answer)
    {
        const std::scoped_lock l (valuesLock);
        if (const auto* block = answer["values"].getBinaryData(); block != nullptr && values)
            values (*block, (int) answer["load"]);
    }

    // `giveUp` (round 192a): on a load's own thread, which has the longer time; true: nobody wants the plugin any more
    void loadState (const juce::String& s, int number, const std::function<void (double)>& whileWaiting, const std::atomic<bool>* giveUp = nullptr)
    {
        process->dropLateState (slot); // (an answer still owed is the state before this one)
        stateOwed = false;
        gaveNothing = false;
        setLastState (s);
        if (dead)
            return;
        // (round 192a: background patience: it is sent, in its order, and nobody waits for it)
        const auto limit = giveUp != nullptr ? stateWaitMaxMs : currentStatePatience() == StatePatience::background ? 0 : process->stateLimit (stateWaitMs);
        valuesCame (process->ask (juce::ValueTree ("setState").setProperty ("state", s, nullptr).setProperty ("load", number, nullptr), slot,
                                  hostrequests::Kind::loadState, limit, whileWaiting, {}, {}, giveUp).message);
    }

    // --- Round 192a: the plugin set up again: another sample rate, an export's mode and back ---
    // LYNX asks and goes on (this is mostly its message thread). Until the answer comes the plugin plays silence live, and an
    // export waits for it on its own thread (AudioEngine::waitForPluginSetUps), so the window stays alive and Cancel works.
    void openedAt (double rate)
    {
        const std::scoped_lock l (setUpLock);
        setUpRate = rate;
    }
    void askSetUp (double rate, bool offline)
    {
        const std::scoped_lock l (setUpLock);
        if (dead || rate <= 0.0 || (rate == setUpRate && offline == setUpOffline))
            return;
        setUpRate = rate;
        setUpOffline = offline;
        setUpsAsked.fetch_add (1);
        process->askAside (juce::ValueTree ("setUp").setProperty ("rate", rate, nullptr).setProperty ("offline", offline, nullptr), slot, hostrequests::Kind::setUp);
    }
    bool setUpPending() const noexcept { return ! dead && setUpsDone.load() != setUpsAsked.load(); } // (a plugin that is gone answers no more)

    // the connection's thread
    void setUpBegan() { setUpSinceMs = awakeMs(); }
    void setUpDone (int latency)
    {
        setUpSinceMs = -1.0;
        if (latency >= 0)
            setUpLatency = latency;
        setUpsDone.fetch_add (1);
    }
    int takeSetUpLatency() noexcept { return setUpLatency.exchange (-1); } // (once: every block says it after that; -1: none)

    // One who watches a set-up (an export's thread, or the audio callback: no lock, no allocation)
    struct SetUpWatch
    {
        explicit SetUpWatch (const SandboxSession& s) : session (s), fresh (openWatch()), watch (fresh) {}

        // the plugin's process got to it and takes longer than LYNX waits for a plugin that is opened
        bool tooLong() noexcept
        {
            const auto since = session.setUpSinceMs.load();
            if (since < 0.0)
                return false; // (it stands in line: not this plugin's fault)
            const auto* block = session.channel.block();
            if (block == nullptr)
                return false;
            if (since != from)
            {
                from = since;
                watch = fresh;
                beat = block->activityBeat.load();
            }
            const auto elapsed = (int) (awakeMs() - since);
            reportActivity (watch, beat, *block, elapsed);
            return watch.expired (elapsed);
        }
        // (after tooLong) the plugin is being set up and does something
        bool works() const noexcept
        {
            const auto since = session.setUpSinceMs.load();
            return since >= 0.0 && since == from && watch.works ((int) (awakeMs() - since));
        }

    private:
        const SandboxSession& session;
        const scanpolicy::ChildWatch fresh;
        scanpolicy::ChildWatch watch;
        double from = -1.0;
        std::uint32_t beat = 0;
    };

    // the first block after a set-up: one that was on its way meanwhile is late only from now on (audio thread)
    void lateFromNow() noexcept
    {
        if (late)
            lateFrom (awakeMs(), 0.0);
    }

    // the connection's thread: a getState answer that came after its request timed out
    void lateAnswer (const juce::ValueTree& r, double tookMs)
    {
        if (r.hasProperty ("state")) // (round 192a: one without says nothing of the plugin; it is no longer owed all the same)
        {
            takeState (r["state"].toString());
            stateTookMs = tookMs;
        }
        stateOwed = false;
        stateCame.signal();
    }

    void tell (juce::ValueTree message)
    {
        if (! dead)
            process->tell (message.setProperty ("slot", slot, nullptr));
    }

    // Round 190wx (C12): a block on the live audio thread waits for the child at most `waitMs` (about a block and a half).
    // A child that misses it is "late": its block is silence, the shared block stays its own until its answer comes
    // (catchUp, at the next blocks), and only a child late for `hungAfterMs` in all is marked as not responding. Before,
    // one block waited up to 500 ms, and the whole audio callback (every other track) stalled with it.
    // Round 191p: that moment came after 0.5 s; a sampler that reads its library when it starts to play can hold one block
    // longer, and was silenced for the rest of the session. The callback waits no longer than before: a late child is only
    // polled, and a crashed one is seen at once by the watch on its process id, not here.
    // Round 192a, what the user hears in those seconds: this plugin alone is silent (an instrument's notes are missing, an
    // effect's track fades out); every other track plays on. LYNX waits once, with the block that is missed and at most until
    // that block is due; from then on a block only looks whether the answer has come. So a plugin that never returns costs one
    // wait, not one per block, and after `hungAfterMs` it is given up, with a message that names it.
    bool isLate() const noexcept { return late; }

    bool runBlockShort (int waitMs) noexcept
    {
        if (dead)
            return false;
        channel.signalRequest();
        if (shortUntilMs > 0.0)
        {
            if (awakeMs() < shortUntilMs)
                waitMs = juce::jmax (1, waitMs / 3);
            else
                shortUntilMs = 0.0;
        }
        if (channel.waitResponse (waitMs))
            return ! dead;
        late = true;
        lateFrom (awakeMs(), waitMs);
        return false;
    }

    // the late block's answer: true once it came (the next block can go); false = still late (silence) or dead
    bool catchUp (int waitMs) noexcept
    {
        if (dead)
            return false;
        const auto from = awakeMs();
        if (channel.waitResponse (waitMs))
        {
            late = false;
            if (const auto now = awakeMs(); now - lateSinceMs >= longLateMs)
            {
                if (now - lastLongLateMs < longLateAgainMs + (now - lateSinceMs))
                    shortUntilMs = now + shortWaitsForMs;
                lastLongLateMs = now;
            }
            return ! dead;
        }
        // (round 192a: only the time in which LYNX's own callback ran counts. LYNX stopped for a minute, in a debugger or by the
        // system, says nothing about the plugin, which may have been stopped with it)
        const auto now = awakeMs();
        lateForMs += juce::jmin (longestLookMs, from - lateLookedMs) + juce::jmin (waitMs + longestLookMs, now - from);
        lateLookedMs = now;
        if (lateForMs >= hungAfterMs)
            markDead (false);
        return false;
    }

    // one audio block (audio thread): false = the child didn't respond
    bool runBlock (int timeoutMs) noexcept
    {
        if (dead)
            return false;
        channel.signalRequest();
        if (! channel.waitResponse (timeoutMs))
        {
            markDead (false);
            return false;
        }
        return ! dead; // woken by markDead (the child crashed or the connection was lost)
    }

private:
    std::shared_ptr<SandboxProcess> process;
    const int slot;
    juce::String baseName, pluginName;
    char nameCopy[128] {}, groupCopy[64] {};
    bool late = false; // (audio thread only: round 190wx)
    double lateSinceMs = 0.0, lateForMs = 0.0, lateLookedMs = 0.0;
    static constexpr double hungAfterMs = 10000.0, longestLookMs = 250.0;
    void lateFrom (double now, double already) noexcept
    {
        lateSinceMs = now - already;
        lateForMs = already;
        lateLookedMs = now;
    }
    // round 191p: a plugin whose blocks take long one after the other was given up on after the first; now that it is not, each
    // of them would cost the callback its block and a half. From the second block of longLateMs within longLateAgainMs on,
    // a block waits half a block at most, which no other track hears, for shortWaitsForMs (by time, not by blocks in
    // time: a plugin that needs more than half a block when it is well would never get out of it)
    static constexpr double longLateMs = 500.0, longLateAgainMs = 10000.0, shortWaitsForMs = 3000.0;
    double lastLongLateMs = -1.0e12, shortUntilMs = 0.0; // (audio thread only)
    SandboxChannel channel;
    bool created = false;
    std::atomic<bool> dead { false };
    mutable std::mutex stateMutex;
    juce::String state;                      // the last one the plugin gave or was given (round 191p)
    std::atomic<bool> gaveNothing { false }; // (round 192a: takeState)
    std::atomic<bool> keptTold { false };    // (the app was told, once)
    std::atomic<bool> stateOwed { false };   // asked for, and the answer has not come yet
    std::atomic<double> stateTookMs { 0.0 }; // how long the last answer took
    juce::WaitableEvent stateCame;
    std::mutex valuesLock;
    std::function<void (const juce::MemoryBlock&, int)> values; // (valuesLock)
    std::mutex setUpLock; // (round 192a: askSetUp, mostly the message thread)
    double setUpRate = 0.0;
    bool setUpOffline = false;
    std::atomic<int> setUpsAsked { 0 }, setUpsDone { 0 }, setUpLatency { -1 };
    std::atomic<double> setUpSinceMs { -1.0 }; // (-1: none is at work)
    static constexpr int stateWaitMs = 10000, stateWaitMaxMs = 60000;
};

void SandboxProcess::takeLate (const hostrequests::Request& request, const juce::ValueTree& message)
{
    const auto loaded = request.kind == hostrequests::Kind::loadState;
    if ((! loaded && request.kind != hostrequests::Kind::readState) || ! request.wanted)
        return;
    // (what the plugin itself took: the time in line behind others says nothing about it)
    const auto took = now() - (request.begunMs >= 0.0 ? request.begunMs : request.askedMs);
    const std::scoped_lock l (sessionsLock);
    for (auto* s : sessions)
        if (s->slotIndex() == request.slot)
            loaded ? s->valuesCame (message) : s->lateAnswer (message, took);
}

void SandboxProcess::setUpMoved (int slot, bool isDone, const juce::ValueTree& answer)
{
    const std::scoped_lock l (sessionsLock);
    for (auto* s : sessions)
        if (s->slotIndex() == slot)
            isDone ? s->setUpDone ((int) answer.getProperty ("latency", -1)) : s->setUpBegan();
}

juce::String SandboxProcess::windowWaitsFor (int slot) const
{
    auto busy = -1;
    {
        const std::scoped_lock l (requestsLock);
        const auto* current = book.current();
        if (book.windowWaitsMs (slot, now()) > 500.0 && current != nullptr
            && (current->kind == hostrequests::Kind::readState || current->kind == hostrequests::Kind::loadState))
            busy = current->slot;
    }
    return nameOf (busy);
}

juce::String SandboxProcess::nameOf (int slot) const
{
    if (slot < 0)
        return {};
    const std::scoped_lock l (sessionsLock);
    for (auto* s : sessions)
        if (s->slotIndex() == slot)
            return s->plugin();
    return {};
}

void SandboxProcess::markDead (bool crashed)
{
    if (dead.load())
        return;
    crashedDeath = crashed; // (before `dead`: a waiting ask() reads it once it sees the process dead)
    if (dead.exchange (true))
        return;
    std::vector<int> inLine;
    {
        const std::scoped_lock l (requestsLock);
        inLine = book.opensInLine();
        for (auto& [seq, waiter] : waiters)
            waiter->ready.signal();
    }
    if (closing)
        return;
    {
        const std::scoped_lock l (sessionsLock);
        // (round 192a: a plugin that only waited to be opened there did not die: createSandboxedPlugin opens it in a new process)
        const auto hosted = sessions.size() - std::min (sessions.size(), inLine.size());
        for (auto* s : sessions)
            s->markDead (crashed, sessions.size() == 1 || hosted == 1,
                         sessions.size() > 1 && std::find (inLine.begin(), inLine.end(), s->slotIndex()) != inLine.end());
    }
    endGivenUp (! crashed || cutOff); // (cut off: asked all the same; the connection may only be broken this way round)
}

// The running group processes by group key (round 190jg): a plugin of a group joins its process while it lives.
std::mutex groupsLock;
// Round 192a2: a start waits until its process is there (seconds on a busy machine), and held groupsLock all the while: every other
// plugin waited, and so did LYNX's end. A group's start has a lock of its own now, so the group still gets one process.
std::map<juce::String, std::shared_ptr<std::timed_mutex>>& groupStarts() // (under groupsLock)
{
    static auto* m = new std::map<juce::String, std::shared_ptr<std::timed_mutex>>(); // (never destroyed: see retirements)
    return *m;
}
std::map<juce::String, std::weak_ptr<SandboxProcess>>& groups()
{
    static auto* g = new std::map<juce::String, std::weak_ptr<SandboxProcess>>(); // (never destroyed: see retirements)
    return *g;
}

// Issue #159 (a user's hang report: the window froze for 10 s and more while a project was opened again): ending a
// session sends the child JUCE's "kill" message, and JUCE's pipe waits up to the connection timeout (10 s) for a child
// that is gone — crashed, or ended because the machine stalled — to connect again before it gives up. The rack frees
// plugins on the message thread (AudioEngine::RackDisposer), so every dead separate-process plugin of a project froze
// LYNX for 10 s when the project was imported again (Missing files › Apply) or closed. A session now ends on a thread
// of its own; nothing waits for it but the app's exit (finishSandboxTeardowns), and only briefly.
struct Retirements
{
    std::mutex lock;
    std::condition_variable done;
    int running = 0;
};
Retirements& retirements()
{
    static auto* r = new Retirements(); // (never destroyed: a teardown may still run while the process exits)
    return *r;
}

// Runs `work` on a thread of its own, counted (finishSandboxTeardowns). False: no thread to be had, nothing was done.
bool runAside (std::function<void()> work)
{
    auto& r = retirements();
    {
        const std::scoped_lock l (r.lock);
        ++r.running;
    }
    auto finished = [&r] {
        {
            const std::scoped_lock l (r.lock);
            --r.running;
        }
        r.done.notify_all();
    };
    try
    {
        std::thread ([work = std::move (work), finished]() mutable {
            juce::Thread::setCurrentThreadName ("LYNX sandbox teardown");
            work();
            work = nullptr; // (what it held goes here, before it counts as done)
            finished();
        }).detach();
        return true;
    }
    catch (...)
    {
        finished();
        return false;
    }
}

void retireSession (std::unique_ptr<SandboxSession> session)
{
    if (session == nullptr)
        return;
    if (runAside ([raw = session.get()] { delete raw; }))
        session.release(); // (the thread owns it now)
    else
        session.reset(); // (here, as before)
}

void SandboxProcess::endGivenUp (bool listens)
{
    auto self = weak_from_this().lock();
    if (self == nullptr || ! launched)
        return;
    // (aside: the pipe of a process that hangs may be full, and a write to it waits 10 s. `self` goes with it: this may be the
    // connection's thread or the watch's, and the process object, which ends both, must not be freed on one of them)
    runAside ([self = std::move (self), listens] {
        if (listens)
            self->sendMessageToWorker (encode (juce::ValueTree ("end").setProperty ("reads", true, nullptr)));
        std::shared_ptr<OwnChild> held;
        {
            const std::scoped_lock l (self->watchLock);
            held = self->child;
        }
        self->reapLater (std::move (held));
    });
}

class RemotePlugin;

// Windows is shown that the thread still takes messages (a peek that dispatches nothing, not even sent messages), so the
// window is never marked "Not responding" while it waits for a child
void keepWindowAnswering()
{
   #if JUCE_WINDOWS
    MSG m;
    PeekMessageW (&m, nullptr, 0, 0, PM_NOREMOVE | PM_QS_PAINT);
   #endif
}

// round 191p: the plugins whose last state read got an old one (pluginStatesNotRead)
void noteUnreadState (RemotePlugin& plugin, bool current, StatePatience patience);
void forgetUnreadState (const RemotePlugin& plugin);
StatePatience currentStatePatience() noexcept;

class RemoteParameter final : public juce::AudioPluginInstance::HostedParameter
{
public:
    RemoteParameter (RemotePlugin& o, int i, const juce::ValueTree& info)
        : owner (o), index (i),
          id (info["id"].toString()), name (info["name"].toString()), label (info["label"].toString()),
          defaultValue ((float) (double) info["default"]), steps ((int) info["steps"]), discrete ((bool) info["discrete"]),
          value ((float) (double) info["value"])
    {
    }

    float getValue() const override { return value.load(); }
    void setValue (float v) override;
    float getDefaultValue() const override { return defaultValue; }
    juce::String getName (int maximumLength) const override { return name.substring (0, maximumLength); }
    juce::String getLabel() const override { return label; }
    float getValueForText (const juce::String& text) const override { return juce::jlimit (0.0f, 1.0f, text.getFloatValue()); }
    juce::String getText (float v, int) const override { return juce::String (v, 3); }
    int getNumSteps() const override { return steps > 0 ? steps : AudioProcessorParameter::getNumSteps(); }
    bool isDiscrete() const override { return discrete; }
    juce::String getParameterID() const override { return id; }

    void setFromWorker (float v)
    {
        value = v;
        sendValueChangedMessageToListeners (v);
    }
    void setLocally (float v) noexcept; // (round 190jg: a timed change sent with the block)
    // Round 192a: the value the plugin has after state number `load` was loaded; not over a change made since that was sent
    void setAfterLoad (float v, int load) noexcept
    {
        auto before = value.load();
        if (changedAfter.load() < load)
            value.compare_exchange_strong (before, v);
    }

private:
    std::atomic<int> changedAfter { 0 }; // the number of states loaded when LYNX changed it last
    RemotePlugin& owner;
    const int index;
    const juce::String id, name, label;
    const float defaultValue;
    const int steps;
    const bool discrete;
    std::atomic<float> value;
};

// LYNX's stand-in for a sandboxed plugin's editor (inside LYNX's plugin window). The plugin's own window lives in the
// child process: it is shown, owned by LYNX's plugin window, while this stand-in is on screen, and hidden when the stand-in
// is not (the Wrapper settings tab, the window closed or the plugin removed; issues #8 / #9).
// Round 190ye (ledger C-pluginWrapper bd66e9, FL-exact): FL's own stand-in for a bridged plugin's editor, its
// TBridgedEditorForm (FLEngine_x64.dll DFM, read 12-13): a 353 x 186 panel, two centred lines at y 53 and 73
// ("This plugin's editor window is detached." / "If you don't see it, click the button below to show it.") and a
// 106 x 29 "Toggle" button at (124, 113), hint "Show plugin editor", whose click shows or hides the editor window.
class RemoteEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    // `waits` (round 192a): the plugin whose settings are read or loaded while this one's window waits for it (empty: none)
    RemoteEditor (juce::AudioProcessor& p, std::function<void (juce::int64)> show, std::function<void()> hide, std::function<juce::String()> waits = {})
        : AudioProcessorEditor (p), showWindow (std::move (show)), hideWindow (std::move (hide)), waitsFor (std::move (waits))
    {
        for (auto* l : { &line1, &line2 })
        {
            l->setJustificationType (juce::Justification::centred);
            l->setColour (juce::Label::textColourId, theme::colour::textSecondary);
            l->setMinimumHorizontalScale (1.0f); // (never squeezed: issue #379)
            addAndMakeVisible (*l);
        }
        line1.setText (tr ("This plugin's editor window is detached."), juce::dontSendNotification);
        line2.setText (tr ("If you don't see it, click the button below to show it."), juce::dontSendNotification);
        button.setButtonText (tr ("Toggle"));
        button.setTooltip (tr ("Show plugin editor"));
        button.onClick = [this] { toggle(); };
        addAndMakeVisible (button);
        setSize (353, 186);
        startTimerHz (4); // (a window shown, minimised or restored tells its children nothing: polled)
        all().push_back (this);
    }

    static std::vector<RemoteEditor*>& all() // (message thread)
    {
        static std::vector<RemoteEditor*> editors;
        return editors;
    }
    void hideForGood()
    {
        hiddenByUser = true;
        if (std::exchange (shown, false))
            hideWindow();
    }

    ~RemoteEditor() override
    {
        std::erase (all(), this);
        stopTimer();
        if (shown)
            hideWindow();
    }

    void visibilityChanged() override { follow(); }
    void timerCallback() override
    {
        follow();
        tellWaiting();
    }
    void parentHierarchyChanged() override { follow(); }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg1); }

    void resized() override
    {
        // FL's places in its 353 x 186 form, kept centred when the window is larger (a wider wrapper header)
        const auto x = (getWidth() - 353) / 2, y = juce::jmax (0, (getHeight() - 186) / 2);
        line1.setBounds (x + 9, y + 53 - 2, 336, 19);
        line2.setBounds (x + 9, y + 73 - 2, 336, 19);
        button.setBounds (x + 124, y + 113, 106, 29);
    }

private:
    // LYNX's main window (HWND, X11 Window id): the child's window is kept above it, not above every program. (Not the
    // plugin window holding this stand-in: Windows destroys an owned window with its owner, even in another process.)
    juce::int64 ownerHandle() { return (juce::int64) (juce::pointer_sized_int) mainWindowHandle(); }

    // A LYNX dialog (Save changes?, Export...) is open: the child's window floats above LYNX's windows while LYNX is
    // active, so it would cover the dialog. Popup menus are modal too, but aren't TopLevelWindows: they don't hide it.
    // shortcut: native dialogs (file choosers) aren't JUCE components and aren't seen; upgrade if one is covered.
    static bool dialogOpen()
    {
        for (int i = juce::Component::getNumCurrentlyModalComponents(); --i >= 0;)
            if (dynamic_cast<juce::TopLevelWindow*> (juce::Component::getCurrentlyModalComponent (i)) != nullptr)
                return true;
        return false;
    }

    // FL's "Toggle": shows the editor window, or hides it while it is shown (it stays hidden until the next click)
    void toggle()
    {
        hiddenByUser = shown;
        if (shown)
        {
            shown = false;
            hideWindow();
        }
        else
        {
            shown = true;
            showWindow (ownerHandle());
        }
    }

    void follow()
    {
        const auto showing = isShowing() && getPeer() != nullptr && ! dialogOpen();
        if (! showing)
            hiddenByUser = false; // (the window comes back the next time the stand-in is on screen)
        if ((showing && ! hiddenByUser) == shown)
            return;
        shown = showing && ! hiddenByUser;
        if (shown)
            showWindow (ownerHandle());
        else
            hideWindow();
    }

    // Round 192a: the window comes once the process has read or loaded what it is at (a large library: many seconds)
    void tellWaiting()
    {
        const auto name = shown && waitsFor ? waitsFor() : juce::String();
        if (name == waitingFor)
            return;
        waitingFor = name;
        line1.setText (name.isEmpty() ? tr ("This plugin's editor window is detached.") : tr ("Waiting for the settings of {0}...", { name }), juce::dontSendNotification);
        line2.setVisible (name.isEmpty());
    }

    std::function<void (juce::int64)> showWindow;
    std::function<void()> hideWindow;
    std::function<juce::String()> waitsFor;
    juce::String waitingFor;
    bool shown = false, hiddenByUser = false;
    juce::Label line1, line2;
    juce::TextButton button;
};

class RemotePlugin final : public juce::AudioPluginInstance
{
public:
    RemotePlugin (std::unique_ptr<SandboxSession> s, const juce::PluginDescription& d, const juce::ValueTree& info, bool is32)
        : AudioPluginInstance (busesFor ((int) info["ins"], (int) info["outs"])), bits32 (is32), pid ((int) info["pid"]),
          group (s->owner().group), session (std::move (s)), description (d),
          midiIn ((bool) info["midiIn"]), midiOut ((bool) info["midiOut"]), editor ((int) info["editor"]),
          tail ((double) info["tail"])
    {
        session->takeState (info["state"].toString());
        session->setPluginName (description.name);
        setLatencySamples ((int) info["latency"]);
        const auto params = info.getChildWithName ("params");
        for (int i = 0; i < params.getNumChildren(); ++i)
        {
            auto p = std::make_unique<RemoteParameter> (*this, i, params.getChild (i));
            remoteParams.push_back (p.get());
            addHostedParameter (std::move (p));
        }
        // round 192a: the values after a state was loaded (this thread, or the connection's when LYNX stopped waiting). Set
        // without a word to the listeners, as a plugin in LYNX's own process does it: nobody turned a knob
        session->onValues ([this] (const juce::MemoryBlock& values, int load) {
            juce::MemoryInputStream in (values, false);
            if (load == loads.load())
                for (std::size_t i = 0; i < remoteParams.size() && in.getNumBytesRemaining() >= 4; ++i)
                    remoteParams[i]->setAfterLoad (in.readFloat(), load);
        });
    }

    ~RemotePlugin() override
    {
        session->onValues ({});
        forgetUnreadState (*this);
        retireSession (std::move (session)); // (never waits here: issue #159)
    }

    bool dead() const noexcept { return session->isDead(); }
    bool cutOff() const noexcept { return session->isDead() && session->owner().wasCutOff(); } // (round 192a)
    void cutOffForTest() const { session->owner().cutOffForTest(); }
    bool broughtBack = false; // (round 192a, message thread: noteSandboxedPluginBroughtBack)
    void taken() const // (the process is told too: when it loses LYNX, there may be something to save)
    {
        if (! session->owner().everUsed.exchange (true))
            session->tell (juce::ValueTree ("used"));
    }
    std::atomic<std::uint64_t> costBlocks { 0 }, costTotalUs { 0 }, costPluginUs { 0 }, costDropped { 0 }; // (round 190zx: processBlock)
    const bool bits32;
    const int pid;
    const juce::String group;
    bool dpiAware = true, scaleEditorDimensions = false; // FL's wrapper Settings › GUI (round 190oh)
    juce::String editorTitle; // round 190zs (#521): the child's window title (empty: the plugin's name)
    void setEditorTitle (const juce::String& t)
    {
        if (t == editorTitle)
            return;
        editorTitle = t;
        session->tell (juce::ValueTree ("title").setProperty ("title", t, nullptr));
    }
    void hangForTest() { session->tell (juce::ValueTree ("hang")); }
    void crashForTest() { session->tell (juce::ValueTree ("crash")); }

    void queueParameter (int index, float value) noexcept { pending.push (index, value); }

    void fillInPluginDescription (juce::PluginDescription& d) const override { d = description; }
    const juce::String getName() const override { return description.name; }
    // Round 190yb (another rate than the one it opened at), round 168s (issue #32: an export's mode); round 192a: asked of the
    // process's message thread here, not with the next block. As with JUCE's own hosts, a mode counts from the next
    // prepareToPlay on (PluginHost.cpp setPluginRenderMode)
    void prepareToPlay (double rate, int) override { session->askSetUp (rate, isNonRealtime()); }
    void releaseResources() override {}
    void openedAt (double rate) { session->openedAt (rate); }

    // An export's thread (one at a time): whether the plugin is ready. One that takes too long is given up on here.
    PluginSetUp setUpState (bool userSees = false)
    {
        if (session->isDead()) // (however it ended: it never is ready again, and no export goes on without it unsaid)
            return PluginSetUp::failed;
        if (! session->setUpPending())
        {
            if (const auto l = session->takeSetUpLatency(); l >= 0 && l != getLatencySamples())
                setLatencySamples (l);
            return PluginSetUp::ready;
        }
        if ((exportWatch.tooLong() || session->owner().isStuck()) && ! (userSees && exportWatch.works()))
            session->owner().markDead (false);
        return session->isDead() ? PluginSetUp::failed : PluginSetUp::waiting;
    }
    void reset() override { pendingReset.store (1, std::memory_order_release); }
    double getTailLengthSeconds() const override { return tail; }
    bool acceptsMidi() const override { return midiIn; }
    bool producesMidi() const override { return midiOut; }
    bool hasEditor() const override
    {
        if (editor < 0)
        {
            // Round 192a: not asked while the process is known to be busy (the message thread would wait for nothing), and "not
            // known yet" is a yes: createEditor always gives the stand-in, whose window follows when the process gets to it
            if (! session->isDead() && session->owner().isBusy())
                return true;
            const auto answer = session->ask (juce::ValueTree ("hasEditor"), hostrequests::Kind::other, 10000);
            if (! answer.isValid() && ! session->isDead())
                return true; // (round 191p: busy with its state: asked again the next time)
            editor = answer.isValid() && (bool) answer["has"] ? 1 : 0;
        }
        return editor > 0;
    }
    juce::AudioProcessorEditor* createEditor() override
    {
        return new RemoteEditor (
            *this, [this] (juce::int64 owner) { session->askAside (juce::ValueTree ("showEditor").setProperty ("owner", owner, nullptr)
                                                                     .setProperty ("dpiAware", dpiAware, nullptr)
                                                                     .setProperty ("scaleDims", scaleEditorDimensions, nullptr)
                                                                     .setProperty ("title", editorTitle, nullptr), hostrequests::Kind::showWindow); },
            [this] { session->tell (juce::ValueTree ("hideEditor")); }, [this] { return session->windowWaitsFor(); });
    }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // Round 191p: this can only give the last state known when the plugin did not answer in time (or is gone); then
    // stateReadFailed() is true, and noteUnreadState tells the app, which names the plugin (before, the old state was
    // saved as if it were the current one, and the plugin's whole process was given up on)
    void getStateInformation (juce::MemoryBlock& dest) override
    {
        const auto patience = currentStatePatience();
        const auto current = session->readState (patience, stateWatch());
        readFailed = ! current;
        noteUnreadState (*this, current, patience);
        dest.fromBase64Encoding (session->lastState());
    }

    void setStateInformation (const void* data, int size) override
    {
        const juce::MemoryBlock block (data, (std::size_t) juce::jmax (0, size));
        // round 192a: a change that has not gone to the plugin yet is older than this state (HostedParameterChanges has the
        // same rule); it went out with the next block, after the state
        pending.clear();
        session->loadState (block.toBase64Encoding(), ++loads, stateWatch());
    }
    // round 192a: the same on the thread that loads the plugin, before a slot has it
    void loadStateAside (const std::string& stateBase64, const std::atomic<bool>& giveUp)
    {
        pending.clear();
        session->loadState (lynx::utf8text::toJuce (stateBase64), ++loads, {}, &giveUp);
    }
    bool changesWaiting() const noexcept { return ! pending.isEmpty(); } // round 192a: parameters no block has taken to it yet
    int statesLoaded() const noexcept { return loads.load(); }
    bool settingUp() const { return session->owner().isSettingUp(); }
    bool settingUpWell() const { return session->owner().isSettingUpWell(); }
    std::optional<juce::String> settingsWaitFor() const { return dead() ? std::nullopt : session->owner().settingUpNow(); }
    bool stateDue() const noexcept { return ! session->isDead() && session->stateDue(); }

    bool stateReadFailed() const noexcept { return readFailed.load(); }
    juce::String lastKnownState() const { return session->lastState(); }
    bool savedNothing() const noexcept { return session->savedNothing(); } // (round 192a)

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        auto* shared = session->block();
        const auto frames = std::min (buffer.getNumSamples(), SharedBlock::maxFrames);
        const auto channels = std::min (buffer.getNumChannels(), SharedBlock::maxChannels);
        if (session->isDead() || shared == nullptr || frames <= 0)
        {
            fadeOut (buffer);
            midi.clear(); // (rollup 0.1.30: nothing came out)
            return;
        }
        const auto realtime = ! isNonRealtime();
        // round 192a: it is being set up: silence for this plugin until it is done, and nothing waits for it
        if (session->setUpPending())
        {
            if (! realtime) // (an export waits before it starts; this is for a caller that did not)
                while (setUpState() == PluginSetUp::waiting)
                    juce::Thread::sleep (2);
            else if (liveWatch.tooLong())
                session->markDead (false);
            if (session->isDead() || session->setUpPending())
            {
                keepMissed (midi, true);
                fadeOut (buffer);
                midi.clear();
                wasSetUp = true;
                return;
            }
            wasSetUp = true;
        }
        if (std::exchange (wasSetUp, false))
            session->lateFromNow();
        // round 190wx: the child is still on an earlier block: this one is silence until it answers (see runBlockShort)
        const auto blockMs = 1000.0 * frames / std::max (1.0, getSampleRate());
        // (live: about one and a half blocks, the most the callback can give before every track glitches; a late child is
        // then only polled, so the callback never waits on it again until it has answered)
        // (round 192a: until the device's block is due, and all late plugins together: core/LiveDeadline.h)
        const auto fixedMs = sandboxLiveWaitMs().load (std::memory_order_relaxed);
        const auto waitMs = ! realtime ? 30000
                            : fixedMs > 0 ? juce::jmax (fixedMs, (int) std::ceil (1.5 * blockMs))
                                          : livedeadline::waitMs (hostTimeline().dueNs.load (std::memory_order_relaxed), livedeadline::nowNs(), blockMs);
        // (round 191p: an export that starts meanwhile waits for it, as for any block of its own)
        if (session->isLate() && ! session->catchUp (realtime ? 0 : waitMs))
        {
            keepMissed (midi);
            if (realtime)
                costDropped.fetch_add (1, std::memory_order_relaxed);
            fadeOut (buffer);
            midi.clear();
            return;
        }

        shared->frames = frames;
        shared->channels = channels;
        for (int c = 0; c < channels; ++c)
            std::memcpy (shared->audio[c], buffer.getReadPointer (c), sizeof (float) * (std::size_t) frames);

        int count = missed.give (shared->midi, SharedBlock::maxMidi); // (round 191p: the note offs it was too late for)
        for (const auto m : midi)
            if (m.numBytes >= 1 && m.numBytes <= 3 && count < SharedBlock::maxMidi)
            {
                auto& e = shared->midi[count++];
                e.offset = juce::jlimit (0, frames - 1, m.samplePosition);
                e.size = (std::uint8_t) m.numBytes;
                std::memcpy (e.bytes, m.data, (std::size_t) m.numBytes);
            }
        shared->midiCount = count;
        shared->paramCount = pending.drain (shared->params, SharedBlock::maxParams);
        shared->paramOutCount = 0;
        // round 190jg: the automation's changes inside this block, at their offsets (the child's plugin takes them so)
        auto timedCount = 0;
        for (int k = 0; k < juce::lynxTimedParamCount && timedCount < SharedBlock::maxTimed; ++k)
            if (const auto at = juce::lynxTimedParamOffsets[k]; at >= 0 && at < frames)
            {
                shared->timed[timedCount] = { juce::lynxTimedParamIndices[k], juce::lynxTimedParamValues[k] };
                shared->timedOffsets[timedCount++] = at;
                if (const auto i = juce::lynxTimedParamIndices[k]; i >= 0 && i < (int) remoteParams.size())
                    remoteParams[(std::size_t) i]->setLocally (juce::lynxTimedParamValues[k]);
            }
        shared->timedCount = timedCount;
        if (auto* head = getPlayHead())
            writeTransport (shared->transport, head->getPosition());
        else
            shared->transport = {};
        shared->resetFirst = pendingReset.exchange (0, std::memory_order_acq_rel);
        shared->childMs = -1.0;                // (round 190zx: the child's time, written by it)
        const auto callStarted = juce::Time::getHighResolutionTicks();

        // a healthy plugin responds in well under one block; live, a late one costs this block (silence), not the whole
        // callback (round 190wx); an export waits for the plugin (a block dropped there was a gap in the file)
        if (! (realtime ? session->runBlockShort (waitMs) : session->runBlock (waitMs)))
        {
            // (this block's events are with the child: it plays them when it gets to them)
            if (realtime)
                costDropped.fetch_add (1, std::memory_order_relaxed);
            fadeOut (buffer);
            midi.clear(); // (rollup 0.1.30: nothing came out)
            return;
        }

        for (int c = 0; c < channels; ++c)
            std::memcpy (buffer.getWritePointer (c), shared->audio[c], sizeof (float) * (std::size_t) frames);
        for (int c = channels; c < buffer.getNumChannels(); ++c)
            buffer.clear (c, 0, frames);
        fadeIn (buffer, frames, channels, realtime);
        // round 190zx (H-bridge32 18abbc): the block's whole round trip and the plugin's own part of it, summed in
        // microseconds for the Plugin performance monitor (sandboxBlockCost)
        if (const auto inChild = shared->childMs; inChild >= 0.0)
        {
            const auto totalMs = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - callStarted) * 1000.0;
            costBlocks.fetch_add (1, std::memory_order_relaxed);
            costTotalUs.fetch_add ((std::uint64_t) std::llround (std::max (0.0, totalMs) * 1000.0), std::memory_order_relaxed);
            costPluginUs.fetch_add ((std::uint64_t) std::llround (std::max (0.0, std::min (inChild, totalMs)) * 1000.0), std::memory_order_relaxed);
        }

        // rollup 0.1.30: the buffer holds the plugin's own output afterwards, as in LYNX's process (SharedBlock::midiOut)
        midi.clear();
        for (int i = 0; i < std::min ((int) shared->midiOutCount, SharedBlock::maxMidi); ++i)
            if (const auto& e = shared->midiOut[i]; e.size >= 1 && e.size <= 3)
                midi.addEvent (e.bytes, e.size, juce::jlimit (0, frames - 1, (int) e.offset));

        for (int i = 0; i < std::min (shared->paramOutCount, SharedBlock::maxParams); ++i)
            if (const auto k = shared->paramsOut[i].index; k >= 0 && k < (int) remoteParams.size())
                remoteParams[(std::size_t) k]->setFromWorker (shared->paramsOut[i].value);

        if (shared->latency != getLatencySamples())
            setLatencySamples (shared->latency);
    }

private:
    // round 192a: a block that did not come is silence. The last sample runs out in 64 steps, and the sound comes back the same way,
    // so neither edge is a jump (live only: an export waits for every block). Audio thread only
    static constexpr int fadeSamples = 64;
    void fadeOut (juce::AudioBuffer<float>& buffer) noexcept
    {
        buffer.clear();
        const auto n = std::min (fadeSamples, buffer.getNumSamples());
        if (n > 0 && ! std::exchange (wasSilent, true))
            for (int c = 0; c < std::min (buffer.getNumChannels(), (int) lastSample.size()); ++c)
                if (const auto from = lastSample[(std::size_t) c]; from != 0.0f)
                    for (int i = 0; i < n; ++i)
                        buffer.setSample (c, i, from * (float) (n - 1 - i) / (float) n);
    }
    void fadeIn (juce::AudioBuffer<float>& buffer, int frames, int channels, bool realtime) noexcept
    {
        if (std::exchange (wasSilent, false) && realtime)
            for (int c = 0; c < channels; ++c)
                buffer.applyGainRamp (c, 0, std::min (fadeSamples, frames), 0.0f, 1.0f);
        for (int c = 0; c < std::min (channels, (int) lastSample.size()); ++c)
            lastSample[(std::size_t) c] = buffer.getSample (c, frames - 1);
    }
    std::array<float, SharedBlock::maxChannels> lastSample {};
    bool wasSilent = false;
    void keepMissed (const juce::MidiBuffer& midi, bool keys = false) noexcept
    {
        for (const auto m : midi)
            missed.keep (m.data, m.numBytes, keys);
    }
    lynx::MissedMidi missed; // (round 191p: of the blocks a late child missed; audio thread only)
    std::atomic<int> pendingReset { 0 };
    static BusesProperties busesFor (int ins, int outs)
    {
        auto set = [] (int n) { return n <= 8 ? juce::AudioChannelSet::canonicalChannelSet (n) : juce::AudioChannelSet::discreteChannels (n); };
        BusesProperties buses;
        if (ins > 0)
            buses = buses.withInput ("Input", set (ins), true);
        if (outs > 0)
            buses = buses.withOutput ("Output", set (outs), true);
        return buses;
    }

    std::unique_ptr<SandboxSession> session;
    SandboxSession::SetUpWatch exportWatch { *session }, liveWatch { *session }; // (round 192a; the second: audio thread only)
    bool wasSetUp = false;                                                       // (audio thread only)
    std::atomic<int> loads { 0 };                                                // (round 192a: states given to it so far)
    juce::PluginDescription description;
    bool midiIn, midiOut;
    // round 190zs (follow-up 5a): 1 / 0, or -1 = not asked yet. JUCE's VST3 host answers hasEditor() by making the plugin's
    // editor view and throwing it away (a whole GUI built and torn down: ~17 ms for ZL Equalizer 2 on Linux, per instance);
    // the child no longer does that while it opens the plugin, the window asks once when it is needed
    mutable int editor;
    double tail;
    std::atomic<bool> readFailed { false }; // (round 191p)

    // the app's note while the message thread waits for a state (PluginCreationWatch::state)
    std::function<void (double)> stateWatch() const
    {
        auto* mm = juce::MessageManager::getInstanceWithoutCreating();
        if (mm == nullptr || ! mm->isThisTheMessageThread())
            return {};
        auto watch = pluginCreationWatch();
        if (watch == nullptr || ! watch->state)
            return {};
        return [watch, name = description.name] (double seconds) {
            watch->state (name, seconds);
            keepWindowAnswering();
        };
    }
    std::vector<RemoteParameter*> remoteParams;
    ParamQueue pending;
};

void RemoteParameter::setLocally (float v) noexcept
{
    changedAfter = owner.statesLoaded();
    value = v;
}

void RemoteParameter::setValue (float v)
{
    setLocally (v);
    owner.queueParameter (index, v);
}

struct UnreadStates
{
    struct Entry
    {
        juce::String name;
        bool gone = false;          // its process ended: no later read can do better
        bool taken = false;         // (gone) named by a save already
        double toldMs = -1.0e12;    // the last time a notice was asked for
        bool unread = true;
    };
    std::mutex lock;
    std::map<const RemotePlugin*, Entry> plugins;
    std::atomic<int> notices { 0 };
    bool backupBehindSetUp = false; // (round 192a) a backup has the settings from before a set-up: takeBackupAfterSetUp
};
UnreadStates& unreadStates()
{
    static auto* u = new UnreadStates(); // (never destroyed: a plugin may be freed while the process ends)
    return *u;
}

void noteUnreadState (RemotePlugin& plugin, bool current, StatePatience patience)
{
    auto& u = unreadStates();
    const std::scoped_lock l (u.lock);
    const auto it = u.plugins.find (&plugin);
    if (current)
    {
        if (it != u.plugins.end())
            it->second.unread = false;
        return;
    }
    auto& e = it != u.plugins.end() ? it->second : u.plugins[&plugin];
    e.name = plugin.getName();
    e.gone = plugin.dead();
    e.unread = ! (e.gone && e.taken);
    // the notice: once for the reads the user did not ask for (a backup every few minutes), and not again within a
    // minute for the others; a dead process has a prompt of its own (pluginSandboxDeaths)
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (patience == StatePatience::background && ! e.gone && plugin.settingUpWell()) // (no notice, but another backup after it)
    {
        u.backupBehindSetUp = true;
        return;
    }
    if (e.gone || (patience == StatePatience::background ? e.toldMs > 0.0 : now - e.toldMs < 60000.0))
        return;
    e.toldMs = now;
    ++u.notices;
}

void forgetUnreadState (const RemotePlugin& plugin)
{
    auto& u = unreadStates();
    const std::scoped_lock l (u.lock);
    u.plugins.erase (&plugin);
}

thread_local StatePatience statePatience = StatePatience::full;
StatePatience currentStatePatience() noexcept { return statePatience; }
thread_local std::uint64_t statePass = 0;
std::uint64_t currentStatePass() noexcept { return statePass; }

} // namespace

std::unique_ptr<juce::AudioPluginInstance> createSandboxedPlugin (const juce::PluginDescription& description, double sampleRate,
                                                                  int blockSize, const std::string& stateBase64, juce::String& error,
                                                                  const juce::String& group, SandboxFailure* failure, bool canCancel,
                                                                  const std::atomic<bool>* giveUp)
{
    trace ("parent: session");
    const auto failWith = [failure] (SandboxFailure why) {
        if (failure != nullptr)
            *failure = why;
        return nullptr;
    };
    if (failure != nullptr)
        *failure = SandboxFailure::none;
    // a 32-bit plugin: the 32-bit bridge (round 176a); every other plugin: LYNX.exe itself in child mode
    const auto bridged32 = isPlugin32Bit (description);
    const auto executable = bridged32 ? bridge32Executable() : juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    if (bridged32 && ! executable.existsAsFile())
    {
        error = juce::String::fromUTF8 ("a 32-bit plugin, and the 32-bit bridge (LYNX-bridge32.exe) is missing");
        return failWith (SandboxFailure::notStarted);
    }

    // round 190jg: a plugin of a group joins its group's running process (the 32-bit bridge is a group of its own)
    // (round 192a: whatever that is doing: the new plugin waits for its turn. Plugins of a group see each other, and a project
    // has to open in the same layout every time)
    std::shared_ptr<SandboxProcess> process;
    auto joined = false;
    const auto givenUp = [giveUp] { return giveUp != nullptr && giveUp->load(); };
    const auto key = group.isEmpty() ? juce::String() : (bridged32 ? "32|" : "") + group;
    const auto running = [&key] () -> std::shared_ptr<SandboxProcess> { // (under groupsLock)
        const auto it = groups().find (key);
        auto alive = it != groups().end() ? it->second.lock() : nullptr;
        return alive != nullptr && ! alive->isDead() ? alive : nullptr;
    };
    std::shared_ptr<std::timed_mutex> starting;
    if (key.isNotEmpty())
    {
        const std::scoped_lock l (groupsLock);
        process = running();
        if (process == nullptr)
        {
            auto& s = groupStarts()[key];
            if (s == nullptr)
                s = std::make_shared<std::timed_mutex>();
            starting = s;
        }
    }
    if (process == nullptr)
    {
        std::unique_lock<std::timed_mutex> mine;
        if (starting != nullptr) // (another plugin of the group may be starting its process: this one joins that)
        {
            mine = std::unique_lock (*starting, std::defer_lock);
            while (! givenUp() && ! mine.try_lock_for (std::chrono::milliseconds (20))) {}
            const std::scoped_lock l (groupsLock);
            process = running();
        }
        joined = process != nullptr;
        if (givenUp())
            return failWith (SandboxFailure::cancelled);
        if (process == nullptr)
        {
            process = std::make_shared<SandboxProcess> (key, bridged32);
            trace ("parent: starting child " + executable.getFileName());
            if (! process->start (executable, giveUp))
            {
                if (process->wasGivenUp())
                    return failWith (SandboxFailure::cancelled);
                error = lynx::utf8text::toJuce (bridged32 ? "could not start the 32-bit bridge (LYNX-bridge32.exe)" : "could not start the plugin process");
                return failWith (SandboxFailure::notStarted);
            }
            const std::scoped_lock l (groupsLock);
            if (key.isNotEmpty())
                groups()[key] = process;
            for (auto it = groups().begin(); it != groups().end();) // (the ended ones)
                it = it->second.expired() ? groups().erase (it) : std::next (it);
        }
    }
    else
        joined = true;

    auto session = std::make_unique<SandboxSession> (process);
    session->setPluginName (description.name);
    if (! session->ready())
    {
        error = juce::String::fromUTF8 ("shared memory unavailable");
        return failWith (SandboxFailure::notStarted);
    }

    juce::ValueTree open ("open");
    open.setProperty ("shm", session->name(), nullptr);
    open.setProperty ("description", description.createXml()->toString(), nullptr);
    open.setProperty ("sampleRate", sampleRate, nullptr);
    open.setProperty ("blockSize", blockSize, nullptr);
    open.setProperty ("state", lynx::utf8text::toJuce (stateBase64), nullptr);
    if (giveUp != nullptr)
        open.setProperty ("aside", true, nullptr); // (round 192a2: nobody has it yet: "used" follows)
    if (description.pluginFormatName == JsfxPluginFormat::formatName) // (round 193a: its script may read the project's folder there too)
        open.setProperty ("projectFolder", jsfx::projectFolder().getFullPathName(), nullptr);

    trace ("parent: open");
    // round 190zo (audit 190zl finding 2): on the message thread the wait keeps LYNX's window alive: the app's watch
    // repaints its "Loading ..." note, and Windows is shown the thread still takes messages (a peek that dispatches
    // nothing, not even sent messages), so the window is never marked "Not responding" while the child works
    std::function<void (double)> whileWaiting;
    SandboxProcess::InLine inLine;
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating(); mm != nullptr && mm->isThisTheMessageThread())
        if (auto watch = pluginCreationWatch(); watch != nullptr)
        {
            if (watch->waiting)
                whileWaiting = [watch, name = description.name] (double seconds) {
                    watch->waiting (name, seconds);
                    keepWindowAnswering();
                };
            // round 192a: behind another plugin of its group: which one, and the way out
            if (watch->line)
                inLine = [watch, name = description.name, canCancel] (double seconds, const juce::String& busy, bool begun) {
                    return watch->line ({ name, busy, seconds, begun, canCancel }) || ! canCancel;
                };
        }
    // round 191p: 30 s was the end of it, also for a sampler that still read its library (a user's report). Now a child that
    // works goes on, by the plugin scan's rule (core/PluginScanPolicy.h): one that does nothing for 30 s is given up on as
    // before, a busy one after 5 minutes
    auto watch = openWatch();
    std::uint32_t beat = 0;
    const auto working = [&watch, &beat, block = session->block()] (int elapsedMs) {
        reportActivity (watch, beat, *block, elapsedMs);
        return ! watch.expired (elapsedMs);
    };
    const auto answer = process->ask (open, session->slotIndex(), hostrequests::Kind::open, scanpolicy::baseTimeoutMs, whileWaiting, working, inLine, giveUp);
    const auto info = answer.message;
    session->childAttached();
    if (answer.cancelled) // (the session's end tells the process: the plugin is not made there, or closed once it is)
    {
        trace ("parent: cancelled in line");
        retireSession (std::move (session));
        return failWith (SandboxFailure::cancelled);
    }
    // Round 192a: the group's process ended or was given up on while this plugin only stood in line: it goes to a new process,
    // which is the group's from now on (groups() gives no dead one, so this comes to an end)
    if (joined && ! info.isValid() && ! answer.begun && process->isDead())
    {
        trace ("parent: the group's process is gone, a new one");
        process = nullptr;
        retireSession (std::move (session));
        return createSandboxedPlugin (description, sampleRate, blockSize, stateBase64, error, group, failure, canCancel, giveUp);
    }
    if (info.isValid())
        process->watchChild ((int) info["pid"]);
    trace ("parent: reply " + juce::String ((int) info.isValid()));
    if (! info.isValid() || ! (bool) info["ok"])
    {
        // round 192a: it refused what it cannot read (SandboxShared.h sandboxFormat): not the plugin's fault, and no crash
        if (info.isValid() && (int) info["format"] != sandboxFormat)
        {
            error = bridged32 ? tr ("LYNX-bridge32.exe is from another version of LYNX SHARE. Install LYNX SHARE again.")
                              : tr ("LYNX SHARE was updated while it was running. Close it and start it again.");
            crashguard::note (("plugin process of another version: format " + info["format"].toString() + ", " + executable.getFullPathName()).toStdString());
            return failWith (SandboxFailure::failed);
        }
        error = info.isValid() ? info["error"].toString() : juce::String::fromUTF8 ("the plugin process did not respond");
        if (info.isValid())
            return failWith (SandboxFailure::failed);
        // round 190zo: no answer = the child crashed or hung while it made the plugin (its process is marked dead, the
        // app's prompt says so); a request that could not even be sent = the child never got to the plugin
        if (! process->isDead() && ! session->isDead())
            return failWith (SandboxFailure::notStarted);
        error = lynx::utf8text::toJuce (process->diedCrashing() ? "crashed in its separate process while it was being made"
                                                                 : "stopped responding in its separate process while it was being made");
        return failWith (SandboxFailure::died);
    }
    session->setLastState (lynx::utf8text::toJuce (stateBase64)); // (round 192a: kept when the plugin gives none back)
    if (giveUp == nullptr) // (a load beside LYNX's window: once a slot takes it, noteSandboxedPluginTaken)
        process->everUsed = true;
    auto remote = std::make_unique<RemotePlugin> (std::move (session), description, info, bridged32);
    // round 192a: the stand-in knows the rate the plugin was opened at. It said 0 Hz until an export changed the rate: the plugin
    // then stayed at the export's rate and played out of tune, and a late block was waited for up to 500 ms, not a block and a half
    remote->setRateAndBufferSizeDetails (sampleRate, blockSize);
    remote->openedAt (sampleRate);
    trace ("parent: proxy ready");
    return remote;
}

// --- round 192a2: plugins that load while LYNX goes on ---
namespace
{
// At most three at a time (an undo can bring twenty back), in the order they were asked for
struct LoadsAside
{
    static constexpr int atOnce = 3;
    struct Job
    {
        std::shared_ptr<PluginLoad> load;
        std::function<void()> work;
    };
    std::mutex lock;
    std::deque<Job> waiting;
    std::vector<std::shared_ptr<const PluginLoad>> loading; // (their turn has come, the first one first)
    int running = 0;
};
LoadsAside& loadsAside()
{
    static auto* l = new LoadsAside(); // (never destroyed, as retirements())
    return *l;
}
void startAside (std::shared_ptr<PluginLoad> load, std::function<void()> work);
} // namespace

void loadSandboxedPluginAside (std::shared_ptr<PluginLoad> load, const juce::PluginDescription& description, double sampleRate, int blockSize,
                               std::string stateBase64, const juce::String& group, bool mayLoadHere,
                               std::function<void (juce::AudioPluginInstance&)> ready)
{
    auto work = [load, description, sampleRate, blockSize, state = std::move (stateBase64), group, mayLoadHere, ready = std::move (ready)] {
        if (load->cancelled)
            return;
        auto failure = SandboxFailure::none;
        auto instance = createSandboxedPlugin (description, sampleRate, blockSize, state, load->error, group, &failure, false, &load->cancelled);
        if (instance != nullptr && ready)
            ready (*instance);
        if (load->cancelled) // (its session ends on a thread of its own)
            return;
        // (as PluginHost::createInstance: never after a crash or a hang, which LYNX would repeat in its own process)
        load->hereInstead = instance == nullptr && mayLoadHere && failure != SandboxFailure::died;
        load->instance = std::move (instance);
        load->done = true;
    };
    startAside (load, std::move (work));
}

void loadSandboxedStateAside (std::shared_ptr<PluginLoad> load, std::string stateBase64)
{
    startAside (load, [load, state = std::move (stateBase64)] {
        if (load->cancelled)
            return;
        if (auto* p = dynamic_cast<RemotePlugin*> (load->instance.get()))
            p->loadStateAside (state, load->cancelled);
        if (! load->cancelled)
            load->done = true;
    });
}

namespace
{
void startAside (std::shared_ptr<PluginLoad> load, std::function<void()> work)
{
    auto& q = loadsAside();
    {
        const std::scoped_lock l (q.lock);
        q.waiting.push_back ({ std::move (load), std::move (work) });
        if (q.running >= LoadsAside::atOnce)
            return;
        ++q.running;
    }
    const auto run = [&q] {
        for (;;)
        {
            LoadsAside::Job next;
            {
                const std::scoped_lock l (q.lock);
                if (q.waiting.empty())
                {
                    --q.running;
                    return;
                }
                next = std::move (q.waiting.front());
                q.waiting.pop_front();
                q.loading.push_back (next.load);
            }
            next.work();
            const std::scoped_lock l (q.lock);
            if (const auto it = std::find (q.loading.begin(), q.loading.end(), next.load); it != q.loading.end())
                q.loading.erase (it);
        }
    };
    if (! runAside (run))
        run(); // (no thread to be had: here, as before)
}
} // namespace

juce::String sandboxedLoadAheadOf (const PluginLoad& load)
{
    auto& q = loadsAside();
    const std::scoped_lock l (q.lock);
    const auto waits = std::any_of (q.waiting.begin(), q.waiting.end(), [&load] (const LoadsAside::Job& j) { return j.load.get() == &load; });
    return waits && ! q.loading.empty() ? q.loading.front()->name : juce::String();
}

bool finishPluginLoads (int timeoutMs)
{
    auto& q = loadsAside();
    for (const auto until = juce::Time::getMillisecondCounterHiRes() + timeoutMs;; juce::Thread::sleep (2))
    {
        {
            const std::scoped_lock l (q.lock);
            if (q.running == 0)
                return true;
        }
        if (juce::Time::getMillisecondCounterHiRes() >= until)
            return false;
    }
}

void hideSandboxedEditors()
{
    for (auto* editor : RemoteEditor::all())
        editor->hideForGood();
}

int sandboxProcessCount()
{
    const std::scoped_lock l (groupsLock);
    int n = 0;
    for (const auto& [key, process] : groups())
        if (const auto alive = process.lock(); alive != nullptr && ! alive->isDead())
            ++n;
    return n;
}

juce::String sandboxGroupOf (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr ? remote->group : juce::String();
}

bool finishSandboxTeardowns (int timeoutMs)
{
    auto& r = retirements();
    std::unique_lock l (r.lock);
    return r.done.wait_for (l, std::chrono::milliseconds (std::max (0, timeoutMs)), [&r] { return r.running == 0; });
}

int sandboxTeardownsRunning()
{
    auto& r = retirements();
    const std::scoped_lock l (r.lock);
    return r.running;
}

// --- round 191p: a state that could not be read ---
ScopedStatePatience::ScopedStatePatience (StatePatience p) noexcept : before (std::exchange (statePatience, p)) {}
ScopedStatePatience::~ScopedStatePatience() { statePatience = before; }

ScopedStatePass::ScopedStatePass() noexcept : own (statePass == 0)
{
    static std::atomic<std::uint64_t> counter { 0 };
    if (own)
        statePass = ++counter;
}
ScopedStatePass::~ScopedStatePass()
{
    if (own)
        statePass = 0;
}

bool pluginStateNotRead (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr && remote->stateReadFailed();
}

bool sandboxedPluginSavedNothing (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr && remote->savedNothing();
}

std::optional<std::string> lastKnownPluginState (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    if (remote == nullptr)
        return std::nullopt;
    return remote->lastKnownState().toStdString();
}

juce::StringArray pluginStatesNotRead (bool forSave)
{
    juce::StringArray names;
    auto& u = unreadStates();
    const std::scoped_lock l (u.lock);
    for (auto& [plugin, e] : u.plugins)
        if (e.unread)
        {
            names.addIfNotAlreadyThere (e.name);
            if (e.gone && forSave)
                e.taken = true, e.unread = false;
        }
    return names;
}

int pluginStateNotices() noexcept { return unreadStates().notices.load(); }
bool takeBackupAfterSetUp()
{
    auto& u = unreadStates();
    const std::scoped_lock l (u.lock);
    if (! u.backupBehindSetUp || std::any_of (u.plugins.begin(), u.plugins.end(), [] (const auto& p) { return ! p.first->dead() && (p.first->settingUp() || p.first->stateDue()); }))
        return false;
    u.backupBehindSetUp = false;
    return true;
}

std::optional<juce::String> sandboxedSettingsWaitFor (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr ? remote->settingsWaitFor() : std::nullopt;
}

bool sandboxedChangesWaiting (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr && remote->changesWaiting();
}

bool isSandboxedPluginDead (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr && remote->dead();
}

void noteSandboxedPluginTaken (const juce::AudioPluginInstance& plugin)
{
    if (const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin))
        remote->taken();
}

bool isSandboxedPluginCutOff (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr && remote->cutOff();
}

bool wasSandboxedPluginBroughtBack (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr && remote->broughtBack;
}

void noteSandboxedPluginBroughtBack (juce::AudioPluginInstance& plugin)
{
    if (auto* remote = dynamic_cast<RemotePlugin*> (&plugin); remote != nullptr)
        remote->broughtBack = true;
}

void cutOffSandboxedPluginForTest (const juce::AudioPluginInstance& plugin)
{
    if (const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin); remote != nullptr)
        remote->cutOffForTest();
}

void hangSandboxedPluginForTest (juce::AudioPluginInstance& plugin)
{
    if (auto* remote = dynamic_cast<RemotePlugin*> (&plugin))
        remote->hangForTest();
}

void crashSandboxedPluginForTest (juce::AudioPluginInstance& plugin)
{
    if (auto* remote = dynamic_cast<RemotePlugin*> (&plugin))
        remote->crashForTest();
}

bool isBridged32 (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr && remote->bits32;
}

bool isSandboxedPlugin (const juce::AudioPluginInstance& plugin)
{
    return dynamic_cast<const RemotePlugin*> (&plugin) != nullptr;
}

std::atomic<int>& sandboxLiveWaitMs() noexcept
{
    static std::atomic<int> ms { 0 };
    return ms;
}
SandboxBlockCost sandboxBlockCost (const juce::AudioPluginInstance& plugin)
{
    SandboxBlockCost cost;
    if (const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin))
    {
        cost.blocks = remote->costBlocks.load (std::memory_order_relaxed);
        cost.dropped = remote->costDropped.load (std::memory_order_relaxed);
        cost.totalMs = (double) remote->costTotalUs.load (std::memory_order_relaxed) / 1000.0;
        cost.pluginMs = (double) remote->costPluginUs.load (std::memory_order_relaxed) / 1000.0;
    }
    return cost;
}

void setSandboxedEditorScaling (juce::AudioPluginInstance& plugin, bool dpiAware, bool scaleEditorDimensions)
{
    if (auto* remote = dynamic_cast<RemotePlugin*> (&plugin))
        remote->dpiAware = dpiAware, remote->scaleEditorDimensions = scaleEditorDimensions;
}

void setSandboxedEditorTitle (juce::AudioPluginInstance& plugin, const juce::String& title)
{
    if (auto* remote = dynamic_cast<RemotePlugin*> (&plugin))
        remote->setEditorTitle (title);
}

std::unique_ptr<juce::AudioProcessorEditor> makeBridgedStandInForCheck (juce::AudioProcessor& processor, std::function<void (juce::int64)> show,
                                                                       std::function<void()> hide)
{
    return std::make_unique<RemoteEditor> (processor, std::move (show), std::move (hide));
}

PluginSetUp pluginSetUp (juce::AudioPluginInstance& plugin, bool userSees)
{
    auto* remote = dynamic_cast<RemotePlugin*> (&plugin);
    return remote != nullptr ? remote->setUpState (userSees) : PluginSetUp::ready;
}

int sandboxedPluginProcessId (const juce::AudioPluginInstance& plugin)
{
    const auto* remote = dynamic_cast<const RemotePlugin*> (&plugin);
    return remote != nullptr ? remote->pid : 0;
}

bool processRunsForTest (int pid)
{
   #if JUCE_WINDOWS
    const auto h = OpenProcess (SYNCHRONIZE, FALSE, (DWORD) pid);
    if (h == nullptr)
        return false;
    const auto runs = WaitForSingleObject (h, 0) == WAIT_TIMEOUT;
    CloseHandle (h);
    return runs;
   #else
    ::waitpid ((pid_t) pid, nullptr, WNOHANG); // (it is this process's child: one that ended is only gone once it was asked for)
    return ::kill ((pid_t) pid, 0) == 0;
   #endif
}

void endProcessForTest (int pid)
{
    if (pid <= 0)
        return;
   #if JUCE_WINDOWS
    if (const auto h = OpenProcess (PROCESS_TERMINATE, FALSE, (DWORD) pid); h != nullptr)
    {
        TerminateProcess (h, 1);
        CloseHandle (h);
    }
   #else
    ::kill ((pid_t) pid, SIGKILL);
   #endif
}

int ownProcessIdForTest() { return OwnChild::ownPid(); }

int runningChildrenForTest()
{
    const auto us = OwnChild::look (OwnChild::ownPid());
    if (! us)
        return -1;
    int n = 0;
    const auto count = [&us, &n] (int pid) {
        if (const auto seen = OwnChild::look (pid); seen && hostend::isChildOf (*seen, *us))
            ++n;
    };
   #if JUCE_WINDOWS
    const auto snapshot = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return -1;
    PROCESSENTRY32W entry {};
    entry.dwSize = sizeof (entry);
    for (auto more = Process32FirstW (snapshot, &entry); more; more = Process32NextW (snapshot, &entry))
        if ((int) entry.th32ParentProcessID == us->pid)
            count ((int) entry.th32ProcessID);
    CloseHandle (snapshot);
   #elif JUCE_MAC
    std::vector<pid_t> pids ((std::size_t) std::max (0, proc_listallpids (nullptr, 0)) + 64);
    pids.resize ((std::size_t) std::max (0, proc_listallpids (pids.data(), (int) (pids.size() * sizeof (pid_t)))));
    for (const auto pid : pids)
        count ((int) pid);
   #else
    for (const auto& entry : juce::File ("/proc").findChildFiles (juce::File::findDirectories, false))
        if (entry.getFileName().containsOnly ("0123456789"))
            count (entry.getFileName().getIntValue());
   #endif
    return n;
}

#else // other platforms: not yet

std::unique_ptr<juce::AudioPluginInstance> createSandboxedPlugin (const juce::PluginDescription&, double, int, const std::string&, juce::String& error,
                                                                  const juce::String&, SandboxFailure* failure, bool, const std::atomic<bool>*)
{
    error = juce::String::fromUTF8 ("out-of-process plugins: Windows, macOS and Linux only");
    if (failure != nullptr)
        *failure = SandboxFailure::notStarted;
    return nullptr;
}

void loadSandboxedPluginAside (std::shared_ptr<PluginLoad> load, const juce::PluginDescription&, double, int, std::string, const juce::String&, bool here,
                               std::function<void (juce::AudioPluginInstance&)>)
{
    load->hereInstead = here;
    load->done = true;
}
void loadSandboxedStateAside (std::shared_ptr<PluginLoad> load, std::string) { load->done = true; }
juce::String sandboxedLoadAheadOf (const PluginLoad&) { return {}; }
bool isSandboxedPluginDead (const juce::AudioPluginInstance&) { return false; }
bool sandboxedChangesWaiting (const juce::AudioPluginInstance&) { return false; }
std::optional<juce::String> sandboxedSettingsWaitFor (const juce::AudioPluginInstance&) { return {}; }
void noteSandboxedPluginTaken (const juce::AudioPluginInstance&) {}
bool isSandboxedPluginCutOff (const juce::AudioPluginInstance&) { return false; }
bool wasSandboxedPluginBroughtBack (const juce::AudioPluginInstance&) { return false; }
void noteSandboxedPluginBroughtBack (juce::AudioPluginInstance&) {}
void cutOffSandboxedPluginForTest (const juce::AudioPluginInstance&) {}
ScopedStatePatience::ScopedStatePatience (StatePatience p) noexcept : before (p) {}
ScopedStatePatience::~ScopedStatePatience() {}
ScopedStatePass::ScopedStatePass() noexcept : own (false) {}
ScopedStatePass::~ScopedStatePass() {}
bool pluginStateNotRead (const juce::AudioPluginInstance&) { return false; }
bool sandboxedPluginSavedNothing (const juce::AudioPluginInstance&) { return false; }
std::optional<std::string> lastKnownPluginState (const juce::AudioPluginInstance&) { return std::nullopt; }
juce::StringArray pluginStatesNotRead (bool) { return {}; }
bool takeBackupAfterSetUp() { return false; }
int pluginStateNotices() noexcept { return 0; }
bool finishPluginLoads (int) { return true; }
bool finishSandboxTeardowns (int) { return true; }
int sandboxTeardownsRunning() { return 0; }
bool isBridged32 (const juce::AudioPluginInstance&) { return false; }
PluginSetUp pluginSetUp (juce::AudioPluginInstance&, bool) { return PluginSetUp::ready; }
int sandboxedPluginProcessId (const juce::AudioPluginInstance&) { return 0; }
bool processRunsForTest (int) { return false; }
void endProcessForTest (int) {}
int ownProcessIdForTest() { return 0; }
int runningChildrenForTest() { return 0; }
bool isSandboxedPlugin (const juce::AudioPluginInstance&) { return false; }
SandboxBlockCost sandboxBlockCost (const juce::AudioPluginInstance&) { return {}; }
std::atomic<int>& sandboxLiveWaitMs() noexcept
{
    static std::atomic<int> ms { 0 };
    return ms;
}
std::unique_ptr<juce::AudioProcessorEditor> makeBridgedStandInForCheck (juce::AudioProcessor&, std::function<void (juce::int64)>, std::function<void()>) { return nullptr; }
void setSandboxedEditorScaling (juce::AudioPluginInstance&, bool, bool) {}
void setSandboxedEditorTitle (juce::AudioPluginInstance&, const juce::String&) {}
void hideSandboxedEditors() {}
int sandboxProcessCount() { return 0; }
juce::String sandboxGroupOf (const juce::AudioPluginInstance&) { return {}; }
void hangSandboxedPluginForTest (juce::AudioPluginInstance&) {}
void crashSandboxedPluginForTest (juce::AudioPluginInstance&) {}

#endif
} // namespace lynx
