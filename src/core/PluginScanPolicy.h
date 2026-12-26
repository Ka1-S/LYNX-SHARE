#pragma once

// How long the plugin scan waits for the child process that describes one plugin file (engine/PluginHost.cpp).
// A plugin file can hold many plugins: a Waves "WaveShell" VST3 declares hundreds of classes, and describing each one
// means creating and initialising it. A fixed 30 s limit blacklisted whole Waves bundles as "hung" (REA_rodada107 §2),
// so every Waves plugin of a project fell back to a substitute. The child now reports how many classes the file has
// before describing them, and the limit grows with that number.

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace lynx::scanpolicy
{
constexpr int baseTimeoutMs = 30000;          // a file with one plugin (or whose class count is not known)
constexpr int perClassMs = 2000;              // each further class
constexpr int maxTimeoutMs = 45 * 60 * 1000;  // never wait longer than this for one file

constexpr int timeoutMs (int classes) noexcept
{
    if (classes <= 1)
        return baseTimeoutMs;
    const auto extra = (long long) (classes - 1) * perClassMs;
    return (int) std::min<long long> ((long long) baseTimeoutMs + extra, maxTimeoutMs);
}

// Round 190fw: the limit above is for a child that sits still. Image-Line's "FL Studio VSTi" boots the whole FL
// engine when it is created (about 9 s warm; a first or cold start, with FL's files read from disk, went past 30 s and
// both FL plugins were blacklisted for good), and a plugin may show a licence or first-run window during the scan that
// waits for the user. The child now reports what it is doing (its CPU time, the bytes it read, its page faults and
// whether it shows a window) and the parent only gives up on a child that has done nothing for `stallMs`, or that has
// been busy past `busyCapMs`. A child that hangs on a lock or an invisible dialog still ends at the old limit.
struct ChildActivity
{
    long long cpuMs = 0;      // user + kernel CPU time so far
    long long readBytes = 0;  // bytes read from files so far
    long long faults = 0;     // page faults so far (a cold DLL is read through them, not through reads)
    int windows = 0;          // visible top-level windows it shows now
};

constexpr int stallMs = baseTimeoutMs;          // nothing done for this long: hung
constexpr int busyCapMs = 5 * 60 * 1000;        // working (or waiting on its window) never longer than this
constexpr int busyCpuPercent = 5;               // CPU time per interval that counts as work
constexpr long long busyReadBytes = 1 << 20;    // or this much read in one interval
constexpr long long busyFaults = 256;           // or this many page faults in one interval

// whether the child did something between two reports `intervalMs` apart
constexpr bool childWorked (const ChildActivity& before, const ChildActivity& now, int intervalMs) noexcept
{
    return now.windows > 0 || (now.cpuMs - before.cpuMs) * 100 >= (long long) busyCpuPercent * std::max (1, intervalMs)
        || now.readBytes - before.readBytes >= busyReadBytes || now.faults - before.faults >= busyFaults;
}

// One scan child, from the parent's side: the limit for its file (timeoutMs) and the time it last did something.
class ChildWatch
{
public:
    // `windowWaits` false (round 191p, a separate-process plugin being made: LYNX's own window waits for it): a window the
    // child shows counts as work, so up to the cap, and not as a wait without an end
    explicit ChildWatch (int baseMs = baseTimeoutMs, int stall = stallMs, int cap = busyCapMs, bool windowWaits = true) noexcept
        : base (baseMs), stallLimit (stall), capLimit (cap), waitsForWindow (windowWaits) {}

    // the number of plugins in the file, once the child has said it
    void setClasses (int count) noexcept { classes = count; }

    // a report of the child at `elapsedMs` after its start
    void report (int elapsedMs, const ChildActivity& now) noexcept
    {
        if (seen && childWorked (last, now, elapsedMs - lastAt))
            lastWork = elapsedMs;
        last = now;
        lastAt = elapsedMs;
        seen = true;
    }

    int limitMs() const noexcept
    {
        const auto extra = classes > 1 ? std::min<long long> ((long long) (classes - 1) * perClassMs, maxTimeoutMs) : 0;
        return (int) std::min<long long> ((long long) base + extra, maxTimeoutMs);
    }

    // Round 190wx (C13): whether the child shows a window now, seen by the parent itself (Windows: the child's visible
    // top-level windows). The child's own report can't say it when the plugin holds the loader lock or blocks the
    // child's threads while its licence box is up, so a box waiting for the user was killed as "no sign of work". As in
    // FL Studio, a child that shows a window is never killed by the limit: the scan waits for the user (who can also
    // Stop the scan); the limits run again from the moment the window goes.
    void windowSeen (int elapsedMs, bool shown) noexcept
    {
        if (shown)
        {
            lastWork = elapsedMs;
            lastWindow = elapsedMs;
        }
        windowNow = shown;
    }

    bool waitingForWindow() const noexcept { return waitsForWindow && (windowNow || (seen && last.windows > 0)); }

    // it did something within the last `stall` ms (as far as it reported)
    bool works (int elapsedMs) const noexcept { return lastWork >= 0 && elapsedMs - lastWork < stallLimit; }

    // true once the child should be killed
    bool expired (int elapsedMs) const noexcept
    {
        if (waitingForWindow())
            return false;
        const auto limit = limitMs();
        if (elapsedMs < limit)
            return false;
        // past the limit: only a child that still works (and not past the cap) gets more time; the cap counts from the
        // last window the child showed (the time the user took to answer it is not the plugin's)
        return lastWork < 0 || elapsedMs - lastWork >= stallLimit || elapsedMs >= std::max (limit, capLimit + std::max (0, lastWindow));
    }

    // why it was killed, for scan-failures.log
    const char* why (int elapsedMs) const noexcept
    {
        if (lastWork >= 0 && elapsedMs - lastWork < stallLimit)
            return "still busy at the limit";
        return lastWork >= 0 ? "stopped working" : "no sign of work";
    }

    int lastWorkMs() const noexcept { return lastWork; }

private:
    int base, stallLimit, capLimit;
    bool waitsForWindow;
    int classes = 0;
    ChildActivity last {};
    int lastAt = 0;
    int lastWork = -1;
    int lastWindow = -1;
    bool seen = false, windowNow = false;
};

// The format a file the scan could not describe belongs to, for the Plugin Manager's "Failed to load" rows (round
// 190fw: a VST2 .dll was shown as "VST3"). The names are the hosts' format names (JUCE's, and "VST" for VST2).
inline std::string formatOfFile (const std::string& path)
{
    auto lower = path;
    for (auto& c : lower)
        c = (char) ((c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c);
    while (! lower.empty() && (lower.back() == '/' || lower.back() == '\\'))
        lower.pop_back();
    const auto ends = [&lower] (const std::string& tail) {
        return lower.size() >= tail.size() && lower.compare (lower.size() - tail.size(), tail.size(), tail) == 0;
    };
    if (lower.rfind ("lv2-folders:", 0) == 0 || ends (".lv2") || (lower.find ("://") != std::string::npos) || lower.rfind ("urn:", 0) == 0)
        return "LV2";
    if (ends (".clap"))
        return "CLAP";
    if (ends (".vst3"))
        return "VST3";
    if (ends (".dll") || ends (".so") || ends (".vst"))
        return "VST";
    if (ends (".component"))
        return "AudioUnit";
    return "VST3";
}

// What the LV2 folders hold: each bundle and the date of its newest .ttl, in any order the disk lists them. An LV2 plugin
// has no file of its own to compare (JUCE's pluginNeedsRescanning is always true for LV2), so this text stands for all.
inline std::string lv2Stamp (std::vector<std::pair<std::string, long long>> bundles)
{
    std::sort (bundles.begin(), bundles.end());
    std::string stamp;
    for (const auto& [path, newestTtl] : bundles)
        stamp += path + "|" + std::to_string (newestTtl) + "\n";
    return stamp;
}

// Round 190zb_c (H-scan ac4ab4): FL's fast scan. FL's Plugin Manager (PluginManager.exe form
// TFLStudioPluginScannerMainForm: ScanBtn "Find installed plugins" + chkVerifyPlugins "Verify plugins", checked, hint
// "Retrieve more information from each plugin. This can take a long time!") and the "Refresh plugin list (fast scan)"
// items of FL's Add menu and Browser menu (FLEngine form: Add_RescanPluginsFastMenu, RescanPluginsFastMenu) find the
// plugin files in the standard and custom folders without loading them: "Fast scan completed|The plugins found in
// standard and custom search folders have been added to the Browser in |Plugin database\Installed|. Plugins have not
// been verified as working or categorized." LYNX's fast scan:
//   - describe: files whose plugins are read from data alone, never run: a VST3 bundle with its moduleinfo.json (JUCE
//     reads only that file; the usual scan child does it, so the entries are the same a verified scan makes) and JSFX;
//   - unverified: every other file is listed as "Not verified" (no code of it runs) until a verifying scan looks at it.
// Round 191k-B (191h D3, FL captures io2035_191h scan/db): FL's fast scan put a new CLAP straight into Installed\Effects\CLAP
// with its vendor and id (.nfo ps_file_scanflags_0=1, ps_file_vendorname_0, ps_file_idstring_0; FL's log line "[verified from
// meta data]"): a CLAP's factory lists its plugins' descriptors (name, vendor, id, features: effect or instrument) without
// making a plugin, so FL reads them. LYNX's scan child reads a CLAP the same way (ClapPluginFormat::findAllTypesForFile:
// descriptors only, no instance), out of process: a CLAP is described too. An unverified VST2 FL lists under BOTH
// Installed\Effects\VST and Installed\Generators\VST (+ New), as it cannot tell which it is: the Browser does the same.
enum class FastScanKind
{
    describe,
    unverified
};

inline FastScanKind fastScanKind (const std::string& formatName, bool hasModuleInfo) noexcept
{
    if ((formatName == "VST3" && hasModuleInfo) || formatName == "JSFX" || formatName == "CLAP")
        return FastScanKind::describe;
    return FastScanKind::unverified;
}

// plugins-unverified.txt: one file a line (sorted, no duplicates, no empty lines), at most `maxUnverified` lines
inline constexpr std::size_t maxUnverified = 20000;

inline std::vector<std::string> parseUnverified (const std::string& text)
{
    std::vector<std::string> files;
    std::size_t at = 0;
    while (at < text.size() && files.size() < maxUnverified)
    {
        auto end = text.find ('\n', at);
        if (end == std::string::npos)
            end = text.size();
        auto line = text.substr (at, end - at);
        while (! line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (! line.empty())
            files.push_back (std::move (line));
        at = end + 1;
    }
    std::sort (files.begin(), files.end());
    files.erase (std::unique (files.begin(), files.end()), files.end());
    return files;
}

inline std::string unverifiedText (std::vector<std::string> files)
{
    std::sort (files.begin(), files.end());
    files.erase (std::unique (files.begin(), files.end()), files.end());
    if (files.size() > maxUnverified)
        files.resize (maxUnverified);
    std::string text;
    for (const auto& f : files)
        if (! f.empty())
            text += f + "\n";
    return text;
}
} // namespace lynx::scanpolicy
