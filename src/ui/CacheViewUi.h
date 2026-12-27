#pragma once

// Round 190zb_b (audit J-cleanup 140259 / c4daa9): the disk side of Settings › General › Cache (core/CacheView.h says
// what each kind is and why the video sound tracks are never cleared). Header-only: the Settings page and the main
// window (the budget read at start) include it.

#include <array>
#include <cstdint>
#include <iterator>

#include <juce_core/juce_core.h>

#include "core/CacheView.h"
#include "engine/SafeWrite.h"
#include "engine/SampleLibrary.h"
#include "platform/Paths.h"

namespace lynx::cacheview
{
inline juce::File folderFor (Kind k)
{
    if (k == Kind::sampleCopies)
        return SampleLibrary::cacheFolder();
    const auto name = folderOf (k);
    return platform::cacheFolder (juce::String::fromUTF8 (name.data(), (int) name.size()));
}

struct Sizes
{
    std::array<std::int64_t, std::size (kinds)> bytes {};
    std::int64_t of (Kind k) const noexcept { return bytes[(std::size_t) k]; }
    std::int64_t clearableTotal() const noexcept
    {
        std::int64_t total = 0;
        for (const auto k : kinds)
            if (clearable (k))
                total += of (k);
        return total;
    }
};

// Walks every cache folder (any thread; a few seconds for a big waveform cache, so never on the message thread)
inline Sizes measure()
{
    Sizes sizes;
    for (const auto k : kinds)
    {
        const auto folder = folderFor (k);
        if (! folder.isDirectory())
            continue;
        std::int64_t total = 0;
        for (const auto& entry : juce::RangedDirectoryIterator (folder, k != Kind::sampleCopies, "*", juce::File::findFiles))
            if (k != Kind::sampleCopies || clearableFile (k, entry.getFile().getFileName().toStdString()))
                total += entry.getFileSize();
        sizes.bytes[(std::size_t) k] = total;
    }
    return sizes;
}

// Clear: every clearable kind's entries (a file in use stays: Windows refuses to delete a mapped copy, and it is used
// again). Never the video sound tracks or the ADR takes. Returns the bytes freed. Any thread.
inline std::int64_t clear()
{
    std::int64_t freed = 0;
    for (const auto k : kinds)
    {
        if (! clearable (k))
            continue;
        const auto folder = folderFor (k);
        if (! folder.isDirectory())
            continue;
        juce::Array<juce::File> files;
        for (const auto& entry : juce::RangedDirectoryIterator (folder, k != Kind::sampleCopies, "*", juce::File::findFiles))
            if (clearableFile (k, entry.getFile().getFileName().toStdString()))
                files.add (entry.getFile());
        for (const auto& f : files)
            if (const auto size = f.getSize(); f.deleteFile())
                freed += size;
    }
    return freed;
}

// The budget: read at start (budgetFile in `settingsFolder`), changed by the view (written only when it changes)
inline void loadBudget (const juce::File& settingsFolder)
{
    const auto file = settingsFolder.getChildFile (juce::String::fromUTF8 (budgetFile.data(), (int) budgetFile.size()));
    budgetGb() = safewrite::existsLatest (file) ? parseBudgetGb (safewrite::loadTextLatest (file).toStdString()) : defaultBudgetGb;
}

inline void setBudget (const juce::File& settingsFolder, int gb)
{
    gb = clampBudgetGb (gb);
    if (budgetGb().load() == gb)
        return;
    budgetGb() = gb;
    safewrite::saveSetting (settingsFolder.getChildFile (juce::String::fromUTF8 (budgetFile.data(), (int) budgetFile.size())), juce::String (gb) + "\n");
    // (the copies are pruned to it once a session, in the background, as before: from the next start on; Clear empties now)
}
// Round 190zo-C: the RAM budget of the decoded samples, read at start (ramBudgetFile) and set by the view; either way it
// goes to SampleLibrary at once (the samples read from then on follow it; those already in RAM stay)
inline void applyRamBudget (int choiceGb)
{
    ramBudgetGb() = choiceGb;
    SampleLibrary::setRamBudget (ramBudgetBytes (choiceGb, (std::int64_t) juce::SystemStats::getMemorySizeInMegabytes() * 1024 * 1024));
}

inline void loadRamBudget (const juce::File& settingsFolder)
{
    const auto file = settingsFolder.getChildFile (juce::String::fromUTF8 (ramBudgetFile.data(), (int) ramBudgetFile.size()));
    applyRamBudget (safewrite::existsLatest (file) ? parseRamBudgetGb (safewrite::loadTextLatest (file).toStdString()) : ramBudgetAutomatic);
}

inline void setRamBudget (const juce::File& settingsFolder, int choiceGb)
{
    if (ramBudgetGb().load() == choiceGb)
        return;
    applyRamBudget (choiceGb);
    const auto text = choiceGb == ramBudgetNoLimit ? juce::String ("none") : choiceGb == ramBudgetAutomatic ? juce::String ("auto") : juce::String (choiceGb);
    safewrite::saveSetting (settingsFolder.getChildFile (juce::String::fromUTF8 (ramBudgetFile.data(), (int) ramBudgetFile.size())), text + "\n");
}
} // namespace lynx::cacheview
