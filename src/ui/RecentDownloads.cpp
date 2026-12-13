#include "ui/RecentDownloads.h"
#include "engine/SafeText.h"

#include "core/FolderWatcher.h"
#include "core/SampleFiles.h"
#include "platform/Paths.h"
#include "ui/I18n.h"
#include "ui/Notices.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shlobj.h>
#endif

namespace lynx::recentdownloads
{
std::atomic<bool>& shown() noexcept
{
    static std::atomic<bool> on { true };
    return on;
}

juce::File osDownloadsFolder()
{
    if (const auto profile = platform::profileOverride(); profile != juce::File())
        return profile.getChildFile ("Downloads");
    const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
   #if JUCE_WINDOWS
    // FOLDERID_Downloads (defined here: no knownfolders.h GUID library needed)
    static const GUID downloadsId = { 0x374DE290, 0x123F, 0x4565, { 0x91, 0x64, 0x39, 0xC4, 0x92, 0x5E, 0x46, 0x7B } };
    PWSTR path = nullptr;
    juce::File found;
    if (SUCCEEDED (SHGetKnownFolderPath (downloadsId, 0, nullptr, &path)) && path != nullptr)
        found = juce::File (juce::String (path));
    if (path != nullptr)
        CoTaskMemFree (path);
    if (found != juce::File())
        return found;
    return home.getChildFile ("Downloads");
   #elif JUCE_MAC
    return home.getChildFile ("Downloads");
   #else
    auto config = juce::SystemStats::getEnvironmentVariable ("XDG_CONFIG_HOME", {});
    const auto configDir = config.startsWith ("/") ? juce::File (config) : home.getChildFile (".config");
    const auto dirs = configDir.getChildFile ("user-dirs.dirs");
    if (dirs.existsAsFile() && dirs.getSize() < 65536)
        if (const auto xdg = sampleanalysis::xdgDownloadDir (dirs.loadFileAsString().toStdString(), home.getFullPathName().toStdString()); ! xdg.empty())
            return juce::File (lynx::utf8text::toJuce (xdg));
    return home.getChildFile ("Downloads");
   #endif
}

juce::File linkFolder() { return platform::documentsFolder().getChildFile ("LYNX").getChildFile ("Downloaded"); }

namespace
{
bool isAudioExtension (const std::string& ext) { return isSampleExtension (ext); }

std::weak_ptr<Service>& currentService()
{
    static std::weak_ptr<Service> s;
    return s;
}
} // namespace

std::vector<juce::File>& testFolders()
{
    static std::vector<juce::File> folders;
    return folders;
}

std::shared_ptr<Service> Service::get()
{
    if (auto s = currentService().lock())
        return s;
    auto s = std::make_shared<Service> (testFolders().empty() ? std::vector<juce::File> { osDownloadsFolder(), linkFolder() } : testFolders(),
                                        testFolders().empty());
    currentService() = s;
    return s;
}

std::shared_ptr<Service> Service::forFolders (std::vector<juce::File> folders) { return std::make_shared<Service> (std::move (folders), false); }

Service::Service (std::vector<juce::File> folders, bool showNotices) : wanted (std::move (folders)), notices (showNotices)
{
    list();
    watch();
    handleAsyncUpdate(); // (the first listing: no notice)
}

Service::~Service()
{
    cancelPendingUpdate();
    watcher.reset(); // (joins its thread: nothing is listed after this)
}

void Service::watch()
{
    std::vector<juce::File> existing;
    for (const auto& f : wanted)
        if (f.isDirectory())
            existing.push_back (f);
    if (existing == watched && (watcher != nullptr || existing.empty()))
        return;
    watcher.reset();
    watched = existing;
    if (existing.empty())
        return;
    std::vector<std::string> paths;
    for (const auto& f : existing)
        paths.push_back (f.getFullPathName().toStdString());
    folderwatch::Options o;
    o.recursive = false; // (the top level only: a Downloads folder can hold large trees)
    o.quietMs = 400;
    o.maxDelayMs = 2000;
    watcher = std::make_unique<folderwatch::Watcher> (std::move (paths), [this] { list(); }, o);
}

void Service::refresh()
{
    list();
    watch();
}

void Service::noteOwnFile (const juce::File& file)
{
    {
        const std::lock_guard<std::mutex> hold (lock);
        own.insert (file.getFullPathName().toStdString());
    }
    refresh();
}

std::vector<juce::File> Service::folders() const { return watched; }

std::string Service::method() const { return watcher != nullptr ? watcher->method() : std::string ("none"); }

std::vector<sampleanalysis::FileInfo> Service::files() const
{
    const std::lock_guard<std::mutex> hold (lock);
    return current;
}

void Service::list()
{
    std::vector<sampleanalysis::FileInfo> listing;
    for (const auto& folder : wanted)
    {
        if (! folder.isDirectory())
            continue;
        for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*", juce::File::findFiles))
        {
            const auto& f = entry.getFile();
            sampleanalysis::FileInfo info;
            info.path = f.getFullPathName().toStdString();
            info.name = f.getFileName().toStdString();
            info.size = entry.getFileSize();
            info.modified = entry.getModificationTime().toMilliseconds();
            listing.push_back (std::move (info));
        }
    }
    auto recent = sampleanalysis::recentAudio (std::move (listing), juce::Time::currentTimeMillis(), maxAgeDays, maxFiles, isAudioExtension);
    {
        const std::lock_guard<std::mutex> hold (lock);
        for (const auto& f : recent)
            if (seen.insert (f.path).second && ! firstListing && own.count (f.path) == 0)
                fresh.push_back (f.path);
        firstListing = false;
        current = std::move (recent);
    }
    listed.fetch_add (1);
    triggerAsyncUpdate();
}

void Service::handleAsyncUpdate()
{
    std::vector<std::string> arrived;
    {
        const std::lock_guard<std::mutex> hold (lock);
        arrived.swap (fresh);
    }
    sendChangeMessage();
    if (! notices || arrived.empty() || ! shown().load())
        return;
    // one notice for the newest file that came (it replaces the previous one: the same id)
    const juce::File file (lynx::utf8text::toJuce (arrived.back()));
    if (! announced.insert (arrived.back()).second)
        return;
    ui::Notice n;
    n.kind = ui::Notice::Kind::info;
    n.text = arrived.size() == 1 ? tr ("New audio in Downloads: {0}", { file.getFileName() })
                                 : tr ("{0} new audio files in Downloads, the newest: {1}", { juce::String ((int) arrived.size()), file.getFileName() });
    n.detail = tr ("Find its tempo and key, then use it in the project. Also in the Browser's Recent downloads.");
    n.actionText = tr ("Analyse");
    n.action = [file] {
        if (onAnalyse)
            onAnalyse (file);
    };
    n.id = "downloads.new";
    ui::notify (std::move (n));
}
} // namespace lynx::recentdownloads
