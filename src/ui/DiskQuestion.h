#pragma once

// Round 192b: a question to the disk that must not hold up the window: a folder on a server that is gone, or on a drive that hangs, answers after seconds or
// never. The same pattern as fix 738 in JUCE's own file dialog (cmake/LynxPatchJuce.cmake): each question has a thread of its own that nobody waits for, there is
// one per disk at most, and the thread touches only its own values and a table that is never deleted, so it may wake up at any time, also while LYNX ends.
// The answer is fetched by the message thread.

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <typeindex>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/DiskPatience.h"
#include "engine/SafeText.h"

namespace lynx::ui
{
namespace diskquestion
{
// milliseconds that never go back, also from one thread to another
inline std::int64_t now() { return std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct Open
{
    struct Entry
    {
        std::string key;                // what is asked there
        std::type_index type;           // of its answer
        std::shared_ptr<void> question; // (a Waiting<...>::Question for that type)
        std::shared_ptr<std::atomic<std::int64_t>> alive; // (when the disk answered something last; 0: nothing yet)
    };
    std::mutex lock;
    std::map<std::string, Entry> places; // (with a question that has no answer yet)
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

// the folder a place stands for
inline juce::File rootOf (const std::string& place)
{
    const auto text = lynx::utf8text::toJuce (place);
   #if JUCE_WINDOWS
    return juce::File (text.containsChar (':') ? text : "\\\\" + text);
   #else
    return juce::File (text);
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
    std::string place, key;
    std::int64_t since = 0;
    int timeoutMs = 0;
    std::function<Answer (const std::function<void()>&)> ask;
    std::function<bool()> wanted;
    std::function<void (std::optional<Answer>)> then;
    std::shared_ptr<Question> question; // (null: not asked yet)
    std::shared_ptr<std::atomic<std::int64_t>> alive; // (of the question this one waits for, its own or an earlier one)
};

template <typename Answer>
void start (Waiting<Answer>& w)
{
    auto& table = open();
    const std::lock_guard<std::mutex> l (table.lock);
    using Question = typename Waiting<Answer>::Question;
    if (const auto earlier = table.places.find (w.place); earlier != table.places.end())
    {
        w.alive = earlier->second.alive;
        if (! w.key.empty() && earlier->second.key == w.key && earlier->second.type == std::type_index (typeid (Answer))) // (the same question: its answer is this one's too)
            w.question = std::static_pointer_cast<Question> (earlier->second.question);
        return; // (another question to this disk is still open: this one waits for it)
    }
    auto question = std::make_shared<Question>();
    w.alive = std::make_shared<std::atomic<std::int64_t>> (0);
    table.places.insert_or_assign (w.place, Open::Entry { w.key, std::type_index (typeid (Answer)), question, w.alive });
    try
    {
        std::thread ([ask = w.ask, place = w.place, question, alive = w.alive] {
            juce::Thread::setCurrentThreadName ("LYNX disk");
            const auto answered = [alive] { *alive = juce::jmax ((std::int64_t) 1, now()); };
            rootOf (place).exists();
            answered();
            auto answer = ask (answered);
            {
                const std::lock_guard<std::mutex> q (question->lock);
                question->answer = std::move (answer);
            }
            auto& t = open();
            const std::lock_guard<std::mutex> p (t.lock);
            t.places.erase (place);
        }).detach();
        w.question = std::move (question);
        w.since = now(); // (the earlier question had its answer: the disk works, and this one has its whole time)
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
    const auto last = w->alive != nullptr ? w->alive->load() : (std::int64_t) 0;
    const auto silent = diskpatience::silent (now(), w->since, last, w->timeoutMs);
    if (w->question != nullptr)
    {
        const std::lock_guard<std::mutex> l (w->question->lock);
        answer = w->question->answer;
    }
    if (answer || silent)
        w->then (std::move (answer));
    else
        juce::Timer::callAfterDelay (30, [w] { look (w); });
}
} // namespace diskquestion

// `ask` runs on a thread of its own and must hold only values of its own. `then` runs on the message thread, with the answer, or with none when the disk has not
// answered anything after `timeoutMs`, or nothing more for three times that (`ask` says when it has had an answer; a slow disk that works is not called silent); it does not run when `owner` is gone
// or `wanted` says no by then. A disk that owes an answer gets no second question: with the same `key` (the kind of question and everything `ask` depends on;
// empty: never the same) its answer is taken, else this one waits for it and is asked then
template <typename Answer>
void askTheDisk (juce::Component& owner, const juce::File& file, const juce::String& key, int timeoutMs, std::function<Answer (const std::function<void()>& answered)> ask, std::function<bool()> wanted, std::function<void (std::optional<Answer>)> then)
{
    auto w = std::make_shared<diskquestion::Waiting<Answer>>();
    w->owner = &owner;
    w->place = diskquestion::placeOf (file).toStdString();
    w->key = key.toStdString();
    w->since = diskquestion::now();
    w->timeoutMs = timeoutMs;
    w->ask = std::move (ask);
    w->wanted = std::move (wanted);
    w->then = std::move (then);
    diskquestion::look (w);
}
} // namespace lynx::ui
