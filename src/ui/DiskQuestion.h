#pragma once

// Round 192b: a question to the disk that must not hold up the window: a folder on a server that is gone, or on a drive that hangs, answers after seconds or
// never. The same pattern as fix 738 in JUCE's own file dialog (cmake/LynxPatchJuce.cmake): each question has a thread of its own that nobody waits for, there is
// one per disk at most, and the thread touches only its own values and a table that is never deleted, so it may wake up at any time, also while LYNX ends.
// The answer is fetched by the message thread.

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::ui
{
namespace diskquestion
{
struct Open
{
    std::mutex lock;
    std::set<std::string> places; // (with a question that has no answer yet)
};
inline Open& open()
{
    static auto* const table = new Open(); // (never deleted: a question may outlive everything)
    return *table;
}

// The mounted disk or server a file is on; on the system's own disk the file's folder (nothing else there must count as silent)
inline juce::String placeOf (const juce::File& file)
{
    const auto path = file.getFullPathName();
   #if JUCE_WINDOWS
    if (path.startsWith ("\\\\")) // (a server's share)
        return juce::StringArray::fromTokens (path.substring (2), "\\", {}).joinIntoString ("\\", 0, 2).toLowerCase();
    return path.substring (0, 3).toLowerCase();
   #else
    juce::String found;
   #if JUCE_LINUX || JUCE_BSD
    for (const auto& line : juce::StringArray::fromLines (juce::File ("/proc/self/mounts").loadFileAsString()))
    {
        const auto mount = juce::StringArray::fromTokens (line, " ", {})[1].replace ("\\040", " ");
        if (mount.length() > juce::jmax (1, found.length()) && (path == mount || path.startsWith (mount + "/")))
            found = mount;
    }
   #else
    if (path.startsWith ("/Volumes/"))
        found = "/Volumes/" + path.substring (9).upToFirstOccurrenceOf ("/", false, false);
   #endif
    return found.isNotEmpty() ? found : file.getParentDirectory().getFullPathName();
   #endif
}

template <typename Answer>
struct Waiting
{
    struct Question
    {
        std::mutex lock;
        std::optional<Answer> answer;
    };
    juce::Component::SafePointer<juce::Component> owner;
    std::string place;
    juce::uint32 since = 0;
    int timeoutMs = 0;
    std::function<Answer()> ask;
    std::function<bool()> wanted;
    std::function<void (std::optional<Answer>)> then;
    std::shared_ptr<Question> question; // (null: not asked yet)
};

template <typename Answer>
void start (Waiting<Answer>& w)
{
    auto& table = open();
    const std::lock_guard<std::mutex> l (table.lock);
    if (! table.places.insert (w.place).second)
        return; // (an earlier question to this disk is still open: this one waits for it)
    auto question = std::make_shared<typename Waiting<Answer>::Question>();
    try
    {
        std::thread ([ask = w.ask, place = w.place, question] {
            juce::Thread::setCurrentThreadName ("LYNX disk");
            auto answer = ask();
            {
                const std::lock_guard<std::mutex> q (question->lock);
                question->answer = std::move (answer);
            }
            auto& t = open();
            const std::lock_guard<std::mutex> p (t.lock);
            t.places.erase (place);
        }).detach();
        w.question = std::move (question);
    }
    catch (...)
    {
        table.places.erase (w.place); // (no thread to be had)
    }
}

template <typename Answer>
void look (const std::shared_ptr<Waiting<Answer>>& w)
{
    if (w->owner == nullptr || ! w->wanted())
        return;
    if (w->question == nullptr)
        start (*w);
    std::optional<Answer> answer;
    if (w->question != nullptr)
    {
        const std::lock_guard<std::mutex> l (w->question->lock);
        answer = w->question->answer;
    }
    if (answer || juce::Time::getMillisecondCounter() - w->since >= (juce::uint32) w->timeoutMs)
        w->then (std::move (answer));
    else
        juce::Timer::callAfterDelay (30, [w] { look (w); });
}
} // namespace diskquestion

// `ask` runs on a thread of its own and must hold only values of its own; `then` runs on the message thread, with the answer, or with none after `timeoutMs`:
// the disk is silent. It does not run when `owner` is gone or `wanted` says no by then. A disk that owes an answer gets no second question: this one waits for it
template <typename Answer>
void askTheDisk (juce::Component& owner, const juce::File& file, int timeoutMs, std::function<Answer()> ask, std::function<bool()> wanted, std::function<void (std::optional<Answer>)> then)
{
    auto w = std::make_shared<diskquestion::Waiting<Answer>>();
    w->owner = &owner;
    w->place = diskquestion::placeOf (file).toStdString();
    w->since = juce::Time::getMillisecondCounter();
    w->timeoutMs = timeoutMs;
    w->ask = std::move (ask);
    w->wanted = std::move (wanted);
    w->then = std::move (then);
    diskquestion::look (w);
}
} // namespace lynx::ui
