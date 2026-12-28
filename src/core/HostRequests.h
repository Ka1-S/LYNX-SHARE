#pragma once

// Round 192a: what LYNX has asked of a plugin's process and not heard back (engine/PluginSandbox.cpp SandboxProcess). Before,
// one request at a time went to a process: behind a plugin that took its time, every other plugin of it waited its own 10 s,
// one after the other, and a request that only waited in line could end the whole process by timing out. Now they stand side
// by side, the process says which one it begins ("begin"), and only what it works on counts against it.
// The caller locks and gives the time (ms, any fixed start).

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

namespace lynx::hostrequests
{
enum class Kind { open, readState, loadState, showWindow, setUp, other };

struct Request
{
    int seq = 0, slot = 0;
    Kind kind = Kind::other;
    double askedMs = 0.0;
    double begunMs = -1.0; // (-1: it waits in line)
    bool overdue = false;  // nobody waits for the answer any more; it is still wanted (a state) or only says "done"
    bool wanted = true;    // false: the answer is worth nothing (a state was loaded after the question, a plugin cancelled)
};

class Book
{
public:
    int add (int slot, Kind kind, double now)
    {
        if (list.empty())
            lastSign = now; // (nothing was asked before: no sign was due)
        list.push_back ({ ++lastSeq, slot, kind, now });
        return lastSeq;
    }

    const Request* begun (int seq, double now)
    {
        auto* r = find (seq);
        if (r != nullptr)
            r->begunMs = now;
        lastSign = now;
        return r;
    }

    // the answer came: the request, now off the list (nullopt: not one of these)
    std::optional<Request> answered (int seq, double now)
    {
        lastSign = now;
        return take (seq);
    }

    // it was never sent, or the process was given up on because of it
    void forget (int seq) { (void) take (seq); }

    void setOverdue (int seq)
    {
        if (auto* r = find (seq))
            r->overdue = true;
    }

    // The user no longer wants it. It stays until the process has answered: nobody waits, and it is not overdue.
    void cancel (int seq)
    {
        if (auto* r = find (seq))
            r->wanted = false;
    }

    void dropStates (int slot)
    {
        for (auto& r : list)
            if (r.slot == slot && r.kind == Kind::readState)
                r.wanted = false;
    }

    // whether the process is known to be slow at the moment: somebody stopped waiting for an answer that has not come
    bool isBehind() const
    {
        return std::any_of (list.begin(), list.end(), [] (const Request& r) { return r.overdue; });
    }

    // whether a plugin of the process is being set up or opened (round 192a2: that goes on beside LYNX's window), or is to be: an
    // answer comes after it at the earliest
    bool settingUp() const
    {
        return std::any_of (list.begin(), list.end(), [] (const Request& r) { return r.kind == Kind::setUp || r.kind == Kind::open; });
    }

    // Whether that explains why an answer has not come. Not when the process has given no sign for long: 10 s behind an opening that
    // the user has undone, two minutes behind one that is wanted (it may never end, and nobody would hear of it)
    bool settingUpWell (double now) const
    {
        const auto wanted = std::any_of (list.begin(), list.end(), [] (const Request& r) { return r.wanted && (r.kind == Kind::setUp || r.kind == Kind::open); });
        return settingUp() && lastSignMs (now) < (wanted ? 120000.0 : 10000.0);
    }

    // How long the process has given no sign although an answer is overdue; 0 = it is well. A request that waits in line is
    // not held against it, and every beginning and every answer is a sign: 20 plugins that take 30 s each are slow, not stuck.
    double silentForMs (double now) const
    {
        const auto it = std::find_if (list.begin(), list.end(), [] (const Request& r) { return r.overdue; });
        return it == list.end() ? 0.0 : std::max (0.0, now - std::max (lastSign, it->askedMs));
    }

    // since the last beginning or answer, whatever is asked (a request that waits in line behind something nobody waits for)
    double lastSignMs (double now) const { return std::max (0.0, now - lastSign); }
    bool isEmpty() const noexcept { return list.empty(); }

    // the slots of the plugins that wait to be opened (the process has not got to them)
    std::vector<int> opensInLine() const
    {
        std::vector<int> slots;
        for (const auto& r : list)
            if (r.kind == Kind::open && r.begunMs < 0.0 && r.wanted)
                slots.push_back (r.slot);
        return slots;
    }

    // whether nothing else is asked of it (a request then counts as begun: the process has only this to do)
    bool isAlone (int seq) const { return list.size() == 1 && list.front().seq == seq; }
    bool isBegun (int seq) const
    {
        const auto it = std::find_if (list.begin(), list.end(), [seq] (const Request& r) { return r.seq == seq; });
        return it != list.end() && it->begunMs >= 0.0;
    }

    // the request the process works on: the last one begun (a plugin may run messages inside of one)
    const Request* current() const
    {
        const Request* best = nullptr;
        for (const auto& r : list)
            if (r.begunMs >= 0.0 && (best == nullptr || r.begunMs >= best->begunMs))
                best = &r;
        return best;
    }

    // how long the plugin's window has been asked for (0 = it is not, or it was shown)
    double windowWaitsMs (int slot, double now) const
    {
        for (const auto& r : list)
            if (r.slot == slot && r.kind == Kind::showWindow)
                return std::max (0.0, now - r.askedMs);
        return 0.0;
    }

private:
    Request* find (int seq)
    {
        const auto it = std::find_if (list.begin(), list.end(), [seq] (const Request& r) { return r.seq == seq; });
        return it != list.end() ? &*it : nullptr;
    }
    std::optional<Request> take (int seq)
    {
        const auto it = std::find_if (list.begin(), list.end(), [seq] (const Request& r) { return r.seq == seq; });
        if (it == list.end())
            return std::nullopt;
        const auto r = *it;
        list.erase (it);
        return r;
    }

    std::vector<Request> list; // (in the order asked)
    int lastSeq = 0;
    double lastSign = 0.0;
};

// The time spent waiting for one process while many plugins are read or loaded in one go (a "pass": a save, an undo). Plugins
// behind a slow one share its wait: once it has used up the time, the others of its process are asked without waiting, and
// their answers are kept when they come. An answer ends that: the process goes on, so the next one gets its time again.
class SharedWait
{
public:
    int limit (std::uint64_t pass, int ms) const { return pass != 0 && pass == current ? std::max (0, ms - (int) used) : ms; }
    void timedOut (std::uint64_t pass, double waitedMs)
    {
        if (pass != current)
        {
            current = pass;
            used = 0.0;
        }
        used += waitedMs;
    }
    void answered() { used = 0.0; }

private:
    std::uint64_t current = 0;
    double used = 0.0;
};
} // namespace lynx::hostrequests
