#pragma once

#include <juce_graphics/juce_graphics.h>
#include <juce_events/juce_events.h>

#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "core/FileReads.h"

namespace lynx::drives
{
// Round 193c: the window's thread must never wait for a drive. One look at a file on a drive that was unplugged, or a network
// drive that is gone, can take a minute or never come back, and until then nobody can save. So it asks here: the look runs on a
// thread of its own (core/FileReads.h) and the window gives it a moment. What comes back is one of three answers, "silent" is
// not "missing": nothing is forgotten, taken off a list or offered for replacing because its drive does not answer just now.
// A drive found silent is not asked again until that look returns; then changes() tells whoever waits.

// Does the drive of this folder answer? A drive that did a moment ago is taken to. Other threads get true: they may wait.
bool answers (const juce::File& folder, int ms = 400);
// Known to be silent (no look is made)
bool silent (const juce::File& place);
// existsAsFile() / isDirectory() where the drive answers; false where it does not (ask silent() before forgetting anything)
bool isFile (const juce::File& file);
bool isFolder (const juce::File& folder);
// A silent drive answered again (message thread)
juce::ChangeBroadcaster& changes();
// How long the window waits: `ms`; longer in test mode, where a check looks at the result at once and the computer may be busy
int patience (int ms);
// What counts as one drive: its volume; the folder itself where LYNX's own settings are, so that one is never given up as a whole
juce::String driveOf (const juce::File& folder);

// Which of these files are there (UTF-8 paths, as projects keep them). Every drive is asked at the same time, and the answers
// are waited for as long as they keep coming: `ms` counts from the last one. A file without an answer is not in the map
std::map<std::string, bool> there (const std::vector<std::string>& files, int ms = 400);
// Gives drives found silent a moment longer (a disk that has to spin up): true once none of these files' drives is silent
bool wake (const std::vector<std::string>& files, int ms);
// The same as a question per file, for the looks a project makes as it opens; `unanswered` is said for a file whose drive is
// silent. On other threads the disk is asked directly: they may wait
std::function<bool (const std::string&)> fileLooks (const std::vector<std::string>& files, bool unanswered);
// A picture for a paint: read aside. Null while its drive is silent (`waiting` says so); changes() tells when it is there
juce::Image picture (const juce::File& file, bool& waiting);

// Runs `read` aside. In time: its result. Else nullopt, and `later` gets it on the message thread once it is there
// (never, if the drive stays silent). `read` owns, or shares, all it touches
template <class Result>
std::optional<Result> ask (std::function<Result()> read, std::function<void (Result)> later, int ms = 400)
{
    struct Answer
    {
        std::mutex lock;
        std::condition_variable there;
        std::optional<Result> result;
        bool gaveUp = false;
    };
    const auto answer = std::make_shared<Answer>();
    filereads::Reader reader;
    reader.start ([answer, read = std::move (read), later = std::move (later)]() mutable {
        auto result = read();
        const std::scoped_lock lock (answer->lock);
        if (! answer->gaveUp)
        {
            answer->result = std::move (result);
            answer->there.notify_all();
        }
        else if (! filereads::ending())
            juce::MessageManager::callAsync ([later = std::move (later), result = std::move (result)]() mutable { later (std::move (result)); });
    });
    std::optional<Result> result;
    {
        std::unique_lock lock (answer->lock);
        answer->there.wait_for (lock, std::chrono::milliseconds (patience (ms)), [&] { return answer->result.has_value(); });
        answer->gaveUp = ! answer->result.has_value();
        result = std::move (answer->result);
    }
    (void) reader.leave (0);
    return result;
}
} // namespace lynx::drives
