#pragma once

// What LYNX sends to one MIDI controller (lights, motor faders, display text) goes out on a thread of its own (round 193a):
// a system call into a device that was just pulled out may not come back for a long time, or never (Windows' long messages are
// waited for without a limit), and LYNX's window must not wait for it. No JUCE.

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace lynx::controller
{
class Outbox
{
public:
    using Sink = std::function<void (const std::uint8_t* bytes, std::size_t size)>;
    static constexpr std::size_t most = 4096; // waiting messages: a device that takes none is not coming back

    explicit Outbox (Sink sink) : state (std::make_shared<State>())
    {
        std::thread ([s = state, send = std::move (sink)] {
            for (;;)
            {
                std::vector<std::uint8_t> next;
                {
                    std::unique_lock lock (s->mutex);
                    s->wake.wait (lock, [&] { return s->closing || ! s->waiting.empty(); });
                    if (s->waiting.empty())
                    {
                        s->done = true;
                        s->finished.notify_all();
                        return;
                    }
                    next = std::move (s->waiting.front());
                    s->waiting.pop_front();
                }
                send (next.data(), next.size());
            }
        }).detach(); // (it may hang in the system: nobody joins it; it owns all it touches but the sink's device, see done())
    }
    ~Outbox() { close(); }
    Outbox (const Outbox&) = delete;
    Outbox& operator= (const Outbox&) = delete;

    void post (const std::uint8_t* bytes, std::size_t size)
    {
        {
            const std::lock_guard lock (state->mutex);
            if (state->closing || state->waiting.size() >= most)
                return;
            state->waiting.emplace_back (bytes, bytes + size);
        }
        state->wake.notify_one();
    }

    // Messages wait that the device has not taken yet.
    bool busy() const
    {
        const std::lock_guard lock (state->mutex);
        return ! state->waiting.empty();
    }

    // Nothing more is taken; what waits still goes out.
    void close()
    {
        {
            const std::lock_guard lock (state->mutex);
            state->closing = true;
        }
        state->wake.notify_one();
    }
    // Everything is out and the thread no longer uses the device (true at once when it is so, else after `wait` at most).
    bool done (std::chrono::milliseconds wait = std::chrono::milliseconds (0))
    {
        std::unique_lock lock (state->mutex);
        return state->finished.wait_for (lock, wait, [this] { return state->done; });
    }

private:
    struct State
    {
        std::mutex mutex;
        std::condition_variable wake, finished;
        std::deque<std::vector<std::uint8_t>> waiting;
        bool closing = false, done = false;
    };
    std::shared_ptr<State> state;
};
} // namespace lynx::controller
