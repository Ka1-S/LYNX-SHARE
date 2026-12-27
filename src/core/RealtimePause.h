#pragma once

// Round 192a (issue #572): how long LYNX's audio threads stay at normal priority after Linux's limit for real-time threads was
// reached (platform/LinuxRealtime.cpp). Each time it happens again soon the pause is twice as long, so that a song that is too
// heavy does not go back and forth.

#include <algorithm>

namespace lynx::rtlimit
{
class Pause
{
public:
    Pause (double firstMs = 10000.0, double longestMs = 600000.0, double quietMs = 300000.0) : first (firstMs), longest (longestMs), quiet (quietMs) {}

    // The threads gave way; returns the pause that starts now
    double gaveWay (double now) noexcept
    {
        length = length > 0.0 && now - endsAt < quiet ? std::min (length * 2.0, longest) : first;
        endsAt = now + length;
        pending = true;
        return length;
    }
    bool active (double now) const noexcept { return pending && now < endsAt; }
    // True once, when the pause is over
    bool takeEnd (double now) noexcept
    {
        if (! pending || now < endsAt)
            return false;
        pending = false;
        return true;
    }

private:
    double first, longest, quiet, length = 0.0, endsAt = 0.0;
    bool pending = false;
};
} // namespace lynx::rtlimit
