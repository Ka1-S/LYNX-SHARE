#pragma once

#include "core/Song.h"
#include "platform/CvWait.h"

#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

// Round 192a (issue #556): the watch beside a call into a plugin that may never come back (ui/CloseRescue.h: its window closes).
// One thread makes the calls (LYNX's message thread); a second one, this watch's, keeps the project when a call takes too long.
//
// Who may read what: the project itself is never read by the watch. The calling thread can change it at any moment, also inside
// the call (the plugin asks for something, a host may even run its message loop in there). begin() is given a snapshot
// taken on the calling thread as the undo history takes its own (ShareCopies: the big buffers are shared, and a shared buffer
// is never written, core/CowVector.h). Only the calling thread makes and frees it, so that no count of a buffer's owners
// changes under a writer's hands. The watch makes a deep copy of it under the lock; end() takes the same lock, so a call that
// comes back in that moment waits for this copy (memory only, no disk) before anything goes on.
namespace lynx
{
class CloseWatch
{
public:
    // Watch's thread, without the lock: keeps `song` and gives back what undoes that, for a call that comes back after all
    using Keep = std::function<std::function<void()> (const Song& song, const std::string& name)>;

    CloseWatch (int milliseconds, Keep keepIt) : after (milliseconds), keep (std::move (keepIt)) {}
    // (for checks: LYNX's own watch lives until the process ends. Only outside begin() ... end())
    ~CloseWatch()
    {
        {
            const std::lock_guard<std::mutex> hold (lock);
            leaving = true;
        }
        wake.notify_all();
        if (thread.joinable())
            thread.join();
    }
    CloseWatch (const CloseWatch&) = delete;
    CloseWatch& operator= (const CloseWatch&) = delete;

    static std::shared_ptr<const Song> snapshotOf (const Song& song)
    {
        const ShareCopies share;
        return std::make_shared<const Song> (song);
    }

    // The calling thread, around the call. Not nested
    void begin (std::shared_ptr<const Song> snapshot, std::string name)
    {
        {
            const std::lock_guard<std::mutex> hold (lock);
            project = std::move (snapshot);
            what = std::move (name);
            ++turn;
            on = true;
            if (! thread.joinable())
                thread = std::thread ([this] { run(); });
        }
        wake.notify_all();
    }
    void end()
    {
        std::shared_ptr<const Song> mine;
        {
            const std::lock_guard<std::mutex> hold (lock); // (waits for a copy being made)
            on = false;
            mine = std::move (project);
            project = nullptr;
        }
        wake.notify_all();
        mine.reset(); // (here, on the calling thread)
    }

private:
    void run()
    {
        std::unique_lock<std::mutex> hold (lock);
        for (;;)
        {
            wake.wait (hold, [this] { return on || leaving; });
            if (leaving)
                return;
            const auto mine = turn;
            const auto over = [this, mine] { return ! on || turn != mine || leaving; };
            if (cvwait::waitFor (wake, hold, std::chrono::milliseconds (after), over))
                continue;
            auto copy = std::make_unique<const Song> (*project); // (no ShareCopies here: every buffer its own)
            const auto name = what;
            hold.unlock();
            const auto undo = keep (*copy, name);
            copy.reset();
            hold.lock();
            wake.wait (hold, over);
            if (undo != nullptr)
            {
                hold.unlock();
                undo();
                hold.lock();
            }
        }
    }

    const int after;
    const Keep keep;
    std::mutex lock;
    std::condition_variable wake;
    std::shared_ptr<const Song> project;
    std::string what;
    unsigned turn = 0;
    bool on = false, leaving = false;
    std::thread thread;
};
} // namespace lynx
