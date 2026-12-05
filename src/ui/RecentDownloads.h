#pragma once

// Round 190vj (0.1.34 block C, QUEUE-0.1.34 item 21, option A of study 190uh): "Recent downloads" in the Browser. The
// audio files that appeared in the user's Downloads folder (and in LYNX's own folder for audio fetched from a link), newest
// first, one click from the "Analyse sample" panel.
//
// Cost: nothing until the Browser's "Recent downloads" entry is first opened (remembered, so a user who uses it has it
// from the start). Then core/FolderWatcher watches the folders' top level only, on the system's change notifications
// (Windows: FindFirstChangeNotification; Linux: inotify; macOS: kqueue): no polling, no thread that wakes while nothing
// changes. A change lists the folder's top level again (a directory listing, on the watcher's thread) and the Browser
// updates its rows; a new audio file shows a notice with an Analyse button.
//
// The switch: Settings › LYNX extras "browser.recentDownloads" (on by default since 0.1.34: it only lists files and adds
// no gesture), ui-options.txt "browserRecentDownloads". Message thread, except where noted.

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <juce_events/juce_events.h>
#include <juce_core/juce_core.h>

#include "core/SampleAnalysis.h"

namespace lynx::folderwatch
{
class Watcher;
}

namespace lynx::recentdownloads
{
// The LYNX extra's switch (on by default)
std::atomic<bool>& shown() noexcept;

// The user's Downloads folder (Windows: the Known Folder, also when the user moved it; macOS: ~/Downloads; Linux:
// XDG_DOWNLOAD_DIR from user-dirs.dirs, else ~/Downloads); <profile>/Downloads under LYNX_PROFILE_DIR (tests)
juce::File osDownloadsFolder();
// Where "Get from a link" saves: Documents/LYNX/Downloaded (made when the first file is saved)
juce::File linkFolder();

// Shots / tests: folders Service::get() watches instead of the user's (empty: the user's)
std::vector<juce::File>& testFolders();

// How long a file counts as recent, and how many are listed
constexpr int maxAgeDays = 30;
constexpr std::size_t maxFiles = 60;

class Service final : public juce::ChangeBroadcaster, private juce::AsyncUpdater
{
public:
    // The process's service, made on first use (the Browser asks when the entry opens). Starts watching at once.
    static std::shared_ptr<Service> get();
    // Tests (--round190vjtest): a service of its own over `folders` (no notices)
    static std::shared_ptr<Service> forFolders (std::vector<juce::File> folders);

    explicit Service (std::vector<juce::File> folders, bool notices);
    ~Service() override;

    // The recent audio files, newest first (any thread)
    std::vector<sampleanalysis::FileInfo> files() const;
    // The folders watched now; "windows", "inotify", "kqueue" or "poll" (tests, the log)
    std::vector<juce::File> folders() const;
    std::string method() const;
    int listings() const noexcept { return listed.load(); }

    // Lists the folders again now (message thread; e.g. after a link was saved), and watches a folder that appeared
    void refresh();
    // A file a link brought: listed at once and not announced by a notice (the panel shows it)
    void noteOwnFile (const juce::File& file);

    // Called with each new audio file (the main window opens the panel from the notice's button)
    static inline std::function<void (const juce::File&)> onAnalyse;

private:
    void list(); // (any thread)
    void handleAsyncUpdate() override;
    void watch();

    std::vector<juce::File> wanted;
    const bool notices;
    mutable std::mutex lock;
    std::vector<sampleanalysis::FileInfo> current;
    std::set<std::string> seen, own, announced;
    bool firstListing = true;
    std::vector<std::string> fresh; // (new files since the last update, for the notice)
    std::vector<juce::File> watched;
    std::unique_ptr<folderwatch::Watcher> watcher;
    std::atomic<int> listed { 0 };
};
} // namespace lynx::recentdownloads
