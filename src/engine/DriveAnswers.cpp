#include "engine/DriveAnswers.h"
#include "engine/ProjectFile.h" // (round 193c: setFileLooks)

#include <map>
#include <set>

#include "engine/SafeText.h"
#include "platform/Paths.h"

namespace lynx::drives
{
// (round 193c, Q45: an opened project asks its sounds through this look; registered here, so the tools without it keep the plain one)
const bool projectLooksSet = (ProjectFile::setFileLooks (fileLooks), true);
namespace
{
constexpr double freshMs = 1000.0; // (a click asks several times, a list once per row)

struct State
{
    std::mutex lock;
    std::set<juce::String> quiet;            // asked, not answered yet
    std::map<juce::String, double> answered; // when each last did
};
State& state()
{
    static auto* s = new State(); // (never destroyed: a look may return at any time)
    return *s;
}

bool inside (const juce::String& place, const juce::String& folder)
{
    return place == folder || (place.startsWith (folder) && (folder.endsWithChar (juce::File::getSeparatorChar()) || place[folder.length()] == juce::File::getSeparatorChar()));
}

// (textual, or from the system's own table: no look at the drive itself)
juce::String volumeOf (const juce::String& path)
{
   #if JUCE_WINDOWS
    if (path.startsWith ("\\\\"))
        return "\\\\" + path.substring (2).upToFirstOccurrenceOf ("\\", true, false) + path.substring (2).fromFirstOccurrenceOf ("\\", false, false).upToFirstOccurrenceOf ("\\", false, false);
    return path.substring (0, 3).toUpperCase();
   #elif JUCE_MAC
    return path.startsWith ("/Volumes/") ? "/Volumes/" + path.substring (9).upToFirstOccurrenceOf ("/", false, false) : juce::String ("/");
   #else
    static std::mutex lock;
    static juce::StringArray mounts;
    static double read = -1.0e9;
    const std::scoped_lock l (lock);
    if (const auto now = juce::Time::getMillisecondCounterHiRes(); now - read > 5000.0)
    {
        read = now;
        mounts.clear();
        for (const auto& line : juce::StringArray::fromLines (juce::File ("/proc/self/mounts").loadFileAsString()))
            mounts.add (line.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false).replace ("\\040", " ").replace ("\\011", "\t").replace ("\\134", "\\"));
    }
    juce::String best ("/");
    for (const auto& m : mounts)
        if (m.length() > best.length() && inside (path, m))
            best = m;
    return best;
   #endif
}
} // namespace

int patience (int ms) { return platform::testMode() ? juce::jmax (ms, 10000) : ms; }

juce::String driveOf (const juce::File& folder)
{
    static const auto own = volumeOf (platform::settingsFile ("x").getFullPathName());
    const auto path = folder.getFullPathName(), volume = volumeOf (path);
    return volume == own ? path : volume;
}

juce::ChangeBroadcaster& changes()
{
    static auto* c = new juce::ChangeBroadcaster();
    return *c;
}

bool silent (const juce::File& place)
{
    auto& s = state();
    const auto path = place.getFullPathName(), drive = driveOf (place);
    const std::scoped_lock lock (s.lock);
    return s.quiet.count (drive) > 0 || std::any_of (s.quiet.begin(), s.quiet.end(), [&path] (const juce::String& q) { return inside (path, q); });
}

bool answers (const juce::File& folder, int ms)
{
    if (! juce::MessageManager::existsAndIsCurrentThread() || folder == juce::File())
        return true;
    if (silent (folder))
        return false;
    auto& s = state();
    const auto drive = driveOf (folder);
    const auto now = juce::Time::getMillisecondCounterHiRes();
    {
        const std::scoped_lock lock (s.lock);
        if (const auto it = s.answered.find (drive); it != s.answered.end() && now - it->second < freshMs)
            return true;
        s.quiet.insert (drive); // (until the look returns)
    }
    struct Seen
    {
        std::mutex lock;
        std::condition_variable news;
        bool done = false, gaveUp = false;
    };
    const auto seen = std::make_shared<Seen>();
    filereads::Reader reader;
    reader.start ([seen, folder, drive] {
        (void) folder.isDirectory();
        auto& st = state();
        {
            const std::scoped_lock lock (st.lock);
            st.quiet.erase (drive);
            if (st.answered.size() > 512)
                st.answered.clear();
            st.answered[drive] = juce::Time::getMillisecondCounterHiRes();
        }
        const std::scoped_lock lock (seen->lock);
        seen->done = true;
        seen->news.notify_all();
        if (seen->gaveUp && ! filereads::ending())
            changes().sendChangeMessage();
    });
    bool done = false;
    {
        std::unique_lock lock (seen->lock);
        seen->news.wait_for (lock, std::chrono::milliseconds (patience (ms)), [&] { return seen->done; });
        done = seen->done;
        seen->gaveUp = ! done;
    }
    (void) reader.leave (0);
    return done;
}

std::map<std::string, bool> there (const std::vector<std::string>& files, int ms)
{
    struct Work
    {
        std::mutex lock;
        std::condition_variable news;
        std::vector<std::pair<juce::String, std::vector<std::string>>> drives; // (the files of each)
        std::set<juce::String> asking; // (those whose answer is awaited)
        std::size_t next = 0;
        std::map<std::string, bool> known;
        bool gaveUp = false;
    };
    const auto work = std::make_shared<Work>(); // (shared: a look may outlive the question)
    std::map<juce::String, std::vector<std::string>> byDrive;
    std::size_t asked = 0;
    for (const auto& f : std::set<std::string> (files.begin(), files.end()))
        if (const auto path = utf8text::toJuce (f); ! juce::File::isAbsolutePath (path))
            work->known[f] = false;
        else if (const auto folder = juce::File (path).getParentDirectory(); ! silent (folder)) // (silent: no answer to wait for)
        {
            byDrive[driveOf (folder)].push_back (f);
            ++asked;
        }
    asked += work->known.size();
    for (auto& d : byDrive)
        work->drives.emplace_back (d.first, std::move (d.second));
    for (std::size_t i = 0; i < std::min<std::size_t> (work->drives.size(), 32); ++i)
    {
        filereads::Reader reader;
        reader.start ([work] {
            for (;;)
            {
                std::pair<juce::String, std::vector<std::string>> mine;
                {
                    const std::scoped_lock lock (work->lock);
                    if (work->gaveUp || work->next >= work->drives.size())
                        return;
                    mine = work->drives[work->next++];
                    work->asking.insert (mine.first);
                }
                for (const auto& f : mine.second)
                {
                    const auto is = juce::File (utf8text::toJuce (f)).existsAsFile();
                    std::unique_lock lock (work->lock);
                    work->known[f] = is;
                    work->news.notify_one();
                    if (work->gaveUp) // (the drive was called silent below: it answers again)
                    {
                        lock.unlock();
                        {
                            const std::scoped_lock l (state().lock);
                            state().quiet.erase (mine.first);
                        }
                        if (! filereads::ending())
                            changes().sendChangeMessage();
                        return;
                    }
                }
                const std::scoped_lock lock (work->lock);
                work->asking.erase (mine.first);
            }
        });
        (void) reader.leave (0);
    }
    std::unique_lock lock (work->lock);
    for (auto had = work->known.size(); work->known.size() < asked; had = work->known.size())
        if (! work->news.wait_for (lock, std::chrono::milliseconds (patience (ms)), [&] { return work->known.size() > had; }))
            break;
    work->gaveUp = true;
    if (! work->asking.empty())
    {
        const std::scoped_lock l (state().lock);
        state().quiet.insert (work->asking.begin(), work->asking.end());
    }
    return work->known;
}

bool wake (const std::vector<std::string>& files, int ms)
{
    std::set<juce::String> folders;
    for (const auto& f : files)
        if (const auto path = utf8text::toJuce (f); juce::File::isAbsolutePath (path))
            folders.insert (juce::File (path).getParentDirectory().getFullPathName());
    const auto until = juce::Time::getMillisecondCounterHiRes() + ms;
    for (;;)
    {
        std::erase_if (folders, [] (const juce::String& f) { return ! silent (juce::File (f)); });
        if (folders.empty())
            return true;
        if (juce::Time::getMillisecondCounterHiRes() >= until)
            return false;
        juce::Thread::sleep (20);
    }
}

std::function<bool (const std::string&)> fileLooks (const std::vector<std::string>& files, bool unanswered)
{
    const auto look = [] (const std::string& path) { return juce::File::isAbsolutePath (utf8text::toJuce (path)) && juce::File (utf8text::toJuce (path)).existsAsFile(); };
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return look;
    const std::set<std::string> all (files.begin(), files.end());
    return [look, all, unanswered, known = there (files)] (const std::string& path) {
        if (const auto it = known.find (path); it != known.end())
            return it->second;
        return all.count (path) > 0 ? unanswered : look (path);
    };
}

juce::Image picture (const juce::File& file, bool& waiting)
{
    struct Late
    {
        bool there = false;
        juce::Image image;
    };
    static auto* late = new std::map<juce::String, Late>(); // (message thread)
    waiting = false;
    const auto read = [file] { return file.existsAsFile() && file.getSize() < 64 * 1024 * 1024 ? juce::ImageFileFormat::loadFrom (file) : juce::Image(); };
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return read();
    const auto path = file.getFullPathName();
    if (const auto it = late->find (path); it != late->end())
    {
        waiting = ! it->second.there;
        auto image = it->second.image;
        if (it->second.there)
            late->erase (it);
        return image;
    }
    if (answers (file.getParentDirectory()))
        if (auto image = ask<juce::Image> (read, [path] (juce::Image i) {
                (*late)[path] = { true, std::move (i) };
                changes().sendChangeMessage();
            }))
            return std::move (*image);
        else
            (*late)[path] = {};
    waiting = true;
    return {};
}

bool isFile (const juce::File& file) { return file != juce::File() && answers (file.getParentDirectory()) && file.existsAsFile(); }
bool isFolder (const juce::File& folder) { return folder != juce::File() && answers (folder) && folder.isDirectory(); }
} // namespace lynx::drives
