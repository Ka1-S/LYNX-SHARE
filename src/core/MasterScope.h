#pragma once

// Round 190y1 (pro audit C35, the owner's decision; a LYNX extra, off by default): what leaves the Master, for the Mixer's
// phase panel beside the Master (the correlation meter, -1 ... +1, and the goniometer). The audio thread copies the
// Master's output into a ring of the last `capacity` stereo frames, only while the panel asks for it (`want`, renewed by
// every read; it lapses a second after the last read, so a hidden or closed Mixer costs one atomic load a block). The UI
// takes the frames that came since its last read and computes everything itself: no maths on the audio thread.
//
// One writer (the audio thread), one reader (the UI's frame tick). The reader never asks for more than half the ring, so
// the writer does not reach the frames being read while the UI keeps up (at 30 frames a second it reads ~1,500 of 4,096
// at 44.1 kHz); a reader that fell further behind just gets the newest half. Picture only: a torn frame is harmless.
//
// No JUCE: tests/PreFx190y1Tests.inc.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace lynx
{
class MasterScope
{
public:
    static constexpr int capacity = 4096; // stereo frames (a power of two)
    static constexpr int readMax = capacity / 2;

    // --- UI thread ---
    // keeps the tap running for another second from `nowMs` (call it with every read)
    void want (std::uint32_t nowMs) noexcept
    {
        wantedAt = nowMs;
        if (! wanted.load (std::memory_order_relaxed))
        {
            readIndex = writeIndex.load (std::memory_order_acquire); // (a fresh start: nothing old)
            wanted.store (true, std::memory_order_relaxed);
        }
    }
    void expire (std::uint32_t nowMs) noexcept
    {
        if (wanted.load (std::memory_order_relaxed) && nowMs - wantedAt > 1000u)
            wanted.store (false, std::memory_order_relaxed);
    }
    bool isWanted() const noexcept { return wanted.load (std::memory_order_relaxed); }
    // copies the frames that came since the last read (at most min(max, readMax), the newest) into left / right; returns how many
    int read (float* left, float* right, int max) noexcept
    {
        const auto w = writeIndex.load (std::memory_order_acquire);
        auto count = (std::int64_t) (w - readIndex);
        const auto limit = (std::int64_t) std::min (max, readMax);
        if (count <= 0)
        {
            readIndex = w;
            return 0;
        }
        const auto from = w - (std::uint64_t) std::min (count, limit);
        count = (std::int64_t) (w - from);
        for (std::int64_t i = 0; i < count; ++i)
        {
            const auto k = (std::size_t) ((from + (std::uint64_t) i) & (capacity - 1));
            left[i] = ringL[k];
            right[i] = ringR[k];
        }
        readIndex = w;
        return (int) count;
    }

    // --- audio thread ---
    void push (const float* left, const float* right, int n) noexcept
    {
        if (! wanted.load (std::memory_order_relaxed) || left == nullptr || n <= 0)
            return;
        if (right == nullptr)
            right = left;
        auto w = writeIndex.load (std::memory_order_relaxed);
        const auto skip = std::max (0, n - capacity); // (a block longer than the ring: its end)
        for (int i = skip; i < n; ++i, ++w)
        {
            const auto k = (std::size_t) (w & (capacity - 1));
            ringL[k] = left[i];
            ringR[k] = right[i];
        }
        writeIndex.store (w, std::memory_order_release);
    }

private:
    std::atomic<bool> wanted { false };
    std::uint32_t wantedAt = 0;          // (UI)
    std::uint64_t readIndex = 0;         // (UI)
    std::atomic<std::uint64_t> writeIndex { 0 };
    std::array<float, capacity> ringL {}, ringR {};
};

// The UI side's measures over a run of frames (JUCE-free, tested).
namespace scope
{
// Pearson correlation of L and R over the run: +1 mono, 0 unrelated, -1 out of phase; 0 when either side is silent
inline float correlation (const float* l, const float* r, int n) noexcept
{
    double lr = 0.0, ll = 0.0, rr = 0.0;
    for (int i = 0; i < n; ++i)
    {
        lr += (double) l[i] * r[i];
        ll += (double) l[i] * l[i];
        rr += (double) r[i] * r[i];
    }
    if (ll < 1.0e-9 || rr < 1.0e-9 || ! std::isfinite (lr))
        return 0.0f;
    return (float) std::clamp (lr / std::sqrt (ll * rr), -1.0, 1.0);
}

// A goniometer point (the usual "Lissajous" picture, turned 45 degrees): y = mid (L + R), x = side (R - L), both / sqrt 2:
// mono is a vertical line, a left-only signal leans to the upper left (the L axis), a right-only one to the upper right,
// out of phase is a horizontal line
struct Point
{
    float x = 0.0f, y = 0.0f;
};
inline Point goniometer (float l, float r) noexcept
{
    constexpr float k = 0.70710678f;
    return { (r - l) * k, (l + r) * k };
}
} // namespace scope
} // namespace lynx
