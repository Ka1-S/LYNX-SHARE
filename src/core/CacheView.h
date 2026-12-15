#pragma once

// Round 190zb_b (0.1.35 audit J-cleanup 140259 / c4daa9): Settings › General › Cache. LYNX SHARE keeps rebuildable
// copies on the disk (the decoded and stretched sample copies, the waveform pictures, the plugin pictures, the decoded
// M4A / AAC sounds), each pruned by its own rule but never shown: no sizes, no Clear, no budget. This is the view's data:
// the kinds, which ones Clear may empty, the size budget of the sample copies (the two big ones, 2 GB + 1 GB until now)
// and its file. LYNX-own (FL keeps no such caches).
//
// A video's extracted sound (Video player › "Send audio to playlist", a video track's "Extract the sound") lives in the
// cache folder "video-audio" too, but a project's audio clip plays that very file: Clear never touches it (nor the ADR
// takes that land in the cache when no recording folder is set). Excluding it is the safer of the two ways: moving the
// file next to the project as it saves would change what a save writes (the clip's path) and could not help projects
// saved before; the view shows its size apart, with a button to its folder. No JUCE here (tests/Safety190zbbTests.inc).

#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>

namespace lynx::cacheview
{
enum class Kind
{
    sampleCopies, // SampleLibrary::cacheFolder(): *.pcm (decoded copies) and *.str (stretched copies)
    waveforms,    // platform::cacheFolder ("wavecache")
    pluginPictures, // platform::cacheFolder ("plugin-thumbs")
    decodedAudio, // platform::cacheFolder ("decoded-audio"): M4A / AAC samples as WAV (made again from the source)
    videoSound,   // platform::cacheFolder ("video-audio"): used by projects, never cleared
    adrTakes      // platform::cacheFolder ("adr"): recorded takes when no recording folder is set, never cleared
};
inline constexpr Kind kinds[] = { Kind::sampleCopies, Kind::waveforms, Kind::pluginPictures, Kind::decodedAudio, Kind::videoSound, Kind::adrTakes };

// The platform::cacheFolder name of a kind ("" for the sample copies: SampleLibrary's own folder)
constexpr std::string_view folderOf (Kind k) noexcept
{
    switch (k)
    {
        case Kind::waveforms: return "wavecache";
        case Kind::pluginPictures: return "plugin-thumbs";
        case Kind::decodedAudio: return "decoded-audio";
        case Kind::videoSound: return "video-audio";
        case Kind::adrTakes: return "adr";
        case Kind::sampleCopies: break;
    }
    return {};
}

// What the view calls it (English; the UI translates)
constexpr std::string_view nameOf (Kind k) noexcept
{
    switch (k)
    {
        case Kind::sampleCopies: return "Sample copies";
        case Kind::waveforms: return "Waveforms";
        case Kind::pluginPictures: return "Plugin pictures";
        case Kind::decodedAudio: return "Decoded audio";
        case Kind::videoSound: return "Video sound tracks";
        case Kind::adrTakes: return "ADR takes";
    }
    return {};
}

// Whether Clear empties it: never what a project plays (the video sound tracks, the ADR takes)
constexpr bool clearable (Kind k) noexcept
{
    return k != Kind::videoSound && k != Kind::adrTakes;
}

// Whether a file of a clearable kind's folder is one of its entries (the sample copies' folder also holds the files a
// write in progress makes: "*.tmp" newer than an hour stays, as pruneStretchCache does)
inline bool clearableFile (Kind k, std::string_view fileName)
{
    const auto ends = [&] (std::string_view tail) { return fileName.size() >= tail.size() && fileName.substr (fileName.size() - tail.size()) == tail; };
    if (! clearable (k) || fileName.empty())
        return false;
    if (k == Kind::sampleCopies)
        return ends (".pcm") || ends (".str"); // (as the pruning: the markers beside them stay)
    return true;
}

// --- the budget of the sample copies -------------------------------------------------------------------------------
// The choices in gigabytes; 3 = the two limits LYNX SHARE had (2 GB decoded + 1 GB stretched)
inline constexpr int budgetChoicesGb[] = { 1, 2, 3, 5, 10, 20, 50 };
inline constexpr int defaultBudgetGb = 3;
inline constexpr std::string_view budgetFile = "cache-budget.txt"; // in the settings folder, written only when changed

inline int clampBudgetGb (int gb) noexcept
{
    int best = defaultBudgetGb;
    for (const auto c : budgetChoicesGb)
        if (c <= gb)
            best = c;
    return gb < budgetChoicesGb[0] ? budgetChoicesGb[0] : best;
}
// "5" (any text: the number at its start) -> 5; nothing or junk: the default
inline int parseBudgetGb (std::string_view text)
{
    int gb = 0;
    bool any = false;
    for (const auto c : text)
    {
        if (c == ' ' || c == '\t')
        {
            if (any)
                break;
            continue;
        }
        if (c < '0' || c > '9')
            break;
        any = true;
        gb = gb * 10 + (c - '0');
        if (gb > 100000)
            break;
    }
    return any && gb > 0 ? clampBudgetGb (gb) : defaultBudgetGb;
}

// The budget in force (set at start from budgetFile and by the view; read by SampleLibrary's pruning)
inline std::atomic<int>& budgetGb() noexcept
{
    static std::atomic<int> gb { defaultBudgetGb };
    return gb;
}
// Its two shares: two thirds for the decoded copies, a third for the stretched ones (2 GB + 1 GB at the default)
inline std::int64_t pcmLimitBytes() noexcept { return (std::int64_t) budgetGb().load() * 1024LL * 1024 * 1024 / 3 * 2; }
inline std::int64_t stretchLimitBytes() noexcept { return (std::int64_t) budgetGb().load() * 1024LL * 1024 * 1024 / 3; }

// "1.2 GB", "340 MB", "12 KB", "0 MB"
inline std::string sizeText (std::int64_t bytes)
{
    const double mb = (double) bytes / (1024.0 * 1024.0);
    if (mb >= 1024.0)
    {
        const auto tenths = (std::int64_t) (mb / 1024.0 * 10.0 + 0.5);
        return std::to_string (tenths / 10) + "." + std::to_string (tenths % 10) + " GB";
    }
    if (bytes > 0 && mb < 1.0)
        return std::to_string ((bytes + 1023) / 1024) + " KB";
    return std::to_string ((std::int64_t) (mb + 0.5)) + " MB";
}
} // namespace lynx::cacheview
