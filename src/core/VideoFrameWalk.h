#pragma once

// Which decoded frame of a film belongs to a moment (round 193c, #404), for the system's decoders (ui/VideoMedia.cpp).
//
// A frame shows until the next one starts, and only the next one says when that is:
//  - after a jump into the middle of a frame macOS gives that frame the jump's time, not its own (AVAssetReader cuts it at the
//    start of the range it reads). Held for "its time + 1 / fps", it covered the start of the next frame: a step on kept the
//    old picture;
//  - a phone's frames are not all the same length: one of 0.6 s was left after 1 / fps, for the next one's picture.
// So a still picture is decided with the frame after it, read ahead. While the film plays, "its time + 1 / fps" stays: nothing
// is read ahead there.

#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace lynx::video
{
class FrameWalk
{
public:
    struct Frame
    {
        std::vector<std::uint8_t> bgra;
        int w = 0, h = 0;
        double time = 0.0; // of the first one after a jump: its own, or the jump's when it began earlier
    };
    using Read = std::function<bool (Frame&)>; // the next frame of the film; false: there is none

    explicit FrameWalk (Read r) : read (std::move (r)) {}

    static constexpr double close = 1.0e-4; // (two times this near are one)

    bool holds() const noexcept { return haveHeld; }
    const Frame& held() const noexcept { return heldFrame; }
    double lastRead() const noexcept { return last; } // the time of the last frame read (-1e9: none since the jump)

    bool isLast() const noexcept { return haveHeld && ended && ! haveAhead; } // (as far as it was read)

    // after a jump of the reader
    void jumped() noexcept
    {
        haveHeld = haveAhead = ended = false;
        last = -1.0e9;
    }

    // the held frame is the one of `t`, by what is known without reading
    bool covers (double t, bool moving, double frameLength) const noexcept
    {
        if (! haveHeld || heldFrame.time > t + close)
            return false;
        if (isLast())
            return true; // (it stays)
        return haveAhead ? t < ahead.time - close : moving && t < heldFrame.time + frameLength;
    }

    // whether the frame of `t` is a later one than the held one (reads the one after it for a still picture)
    bool isLater (double t, bool moving, double frameLength)
    {
        if (! haveHeld)
            return true;
        if (moving && ! haveAhead)
            return ! ended && heldFrame.time + frameLength <= t + close;
        return lookAhead() && ahead.time <= t + close;
    }

    // one frame on; false: there is none
    bool advance()
    {
        if (! lookAhead())
            return false;
        std::swap (heldFrame, ahead);
        haveHeld = true;
        haveAhead = false;
        return true;
    }

private:
    bool lookAhead()
    {
        if (haveAhead || ended)
            return haveAhead;
        if (read (ahead))
        {
            haveAhead = true;
            last = ahead.time;
        }
        else
            ended = true;
        return haveAhead;
    }

    Read read;
    Frame heldFrame, ahead;
    bool haveHeld = false, haveAhead = false, ended = false;
    double last = -1.0e9;
};
} // namespace lynx::video
