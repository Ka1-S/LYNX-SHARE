#pragma once

// Round 192a: the messages a plugin's process has still to do on its message thread (engine/SandboxWorker.cpp). The rules:
//  - Messages are done in the order LYNX sent them. So a state that is read after another was loaded is the new one, a plugin
//    is open before anything else is asked of it, and one that closes has done what came before.
//  - One exception: what the user does with the plugin's window (show, hide, title, "has it one?") goes before reads of a state
//    that wait, of any plugin in the process. A read changes nothing, so neither can tell the difference; the user no longer
//    waits for 20 plugins to be read before a window opens. Nothing ever passes a load, an open or a close.
//  - What the message thread does at the moment is never interrupted.
//  - A changed parameter does not come this way: it travels with the next audio block. A state read once that block was
//    answered has it.
// The caller locks.

#include <algorithm>
#include <deque>
#include <iterator>
#include <optional>
#include <utility>

namespace lynx::hostqueue
{
enum class Kind { read, window, close, other };

template <typename Message>
class Queue
{
public:
    void add (Kind kind, Message m)
    {
        if (ending)
            return;
        auto at = items.end();
        if (kind == Kind::window)
            while (at != items.begin() && std::prev (at)->kind == Kind::read)
                --at;
        items.insert (at, Item { kind, std::move (m) });
    }

    std::optional<Message> next()
    {
        if (items.empty())
            return std::nullopt;
        auto m = std::move (items.front().message);
        items.pop_front();
        return m;
    }

    // The process is to end: nothing new is taken, `last` is done at the end, and before it only what still counts: plugins
    // that close, and with `answerReads` (LYNX gave up on the process but keeps its plugins' last states) the reads.
    void end (bool answerReads, Message last)
    {
        if (std::exchange (ending, true))
            return;
        items.erase (std::remove_if (items.begin(), items.end(), [answerReads] (const Item& i) {
            return i.kind != Kind::close && ! (answerReads && i.kind == Kind::read);
        }), items.end());
        items.push_back (Item { Kind::other, std::move (last) });
    }

    // the messages that wait, in their order (a plugin that is not wanted any more: its "open" is only answered)
    template <typename Change>
    void forEach (Change&& change)
    {
        for (auto& i : items)
            change (i.message);
    }

    std::size_t size() const noexcept { return items.size(); }

private:
    struct Item
    {
        Kind kind;
        Message message;
    };
    std::deque<Item> items;
    bool ending = false;
};
} // namespace lynx::hostqueue
