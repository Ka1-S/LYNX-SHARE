#pragma once

// Lock-free single-producer/single-consumer queues. Used for notes
// played live (UI -> audio, MIDI -> audio) and for recording (MIDI -> UI).

#include <array>
#include <atomic>
#include <cstddef>
#include <vector>

#include "core/Scheduler.h"

namespace lynx
{
template <typename T, std::size_t Capacity>
class SpscQueue
{
public:
    static_assert ((Capacity & (Capacity - 1)) == 0, "capacity must be a power of 2");
    static constexpr std::size_t capacity = Capacity;

    // Producer. Returns false if the queue is full (the item is dropped).
    bool push (const T& item) noexcept
    {
        const auto w = writeIndex.load (std::memory_order_relaxed);
        const auto next = (w + 1) & (capacity - 1);

        if (next == readIndex.load (std::memory_order_acquire))
            return false;

        items[w] = item;
        writeIndex.store (next, std::memory_order_release);
        return true;
    }

    // Consumer.
    bool pop (T& out) noexcept
    {
        const auto r = readIndex.load (std::memory_order_relaxed);

        if (r == writeIndex.load (std::memory_order_acquire))
            return false;

        out = items[r];
        readIndex.store ((r + 1) & (capacity - 1), std::memory_order_release);
        return true;
    }

private:
    std::array<T, capacity> items {};
    std::atomic<std::size_t> writeIndex { 0 };
    std::atomic<std::size_t> readIndex { 0 };
};

using LiveEventQueue = SpscQueue<NoteEvent, 256>;

// Round 190yb (Discord: a typing-keyboard key stayed stuck): the producer side of a live queue that never drops a
// note-off. When the queue is full, a note-off waits here, and so does everything pushed after it (the order stays);
// flush() sends what fits (call it again later: the next push does, and the engine's timer). Other events are dropped
// on a full queue as before. Producer thread only.
class LiveBacklog
{
public:
    void push (LiveEventQueue& queue, const NoteEvent& e)
    {
        flush (queue);
        if (waiting.empty() && queue.push (e))
            return;
        if ((e.type == NoteEvent::Type::off || ! waiting.empty()) && waiting.size() < 4096)
            waiting.push_back (e);
    }

    void flush (LiveEventQueue& queue) noexcept
    {
        std::size_t sent = 0;
        while (sent < waiting.size() && queue.push (waiting[sent]))
            ++sent;
        if (sent > 0)
            waiting.erase (waiting.begin(), waiting.begin() + (std::ptrdiff_t) sent);
    }

    std::size_t size() const noexcept { return waiting.size(); }

private:
    std::vector<NoteEvent> waiting;
};
} // namespace lynx
