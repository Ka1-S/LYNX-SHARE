// --- Which decoded frame belongs to a moment (core/VideoFrameWalk.h, round 193c, #404)

#include "core/VideoFrameWalk.h"

// The picture of a still place, for a decoder like macOS' (a jump into a frame gives it the jump's time) and one like Windows'
// (a jump goes back to a key frame, every frame has its own time)
TEST (videoframes193c_a_frame_lasts_until_the_next_one)
{
    using lynx::video::FrameWalk;
    struct Film
    {
        std::vector<double> starts;
        bool cutsTheFirst = false;
        std::size_t at = 0;
        double jump = 0.0;
        void seek (double t)
        {
            jump = t;
            at = 0;
            while (at + 1 < starts.size() && starts[at + 1] <= t)
                ++at;
            if (! cutsTheFirst)
                at -= at % 12; // (the key frame before it)
        }
        bool next (FrameWalk::Frame& f)
        {
            if (at >= starts.size())
                return false;
            f.w = (int) at; // (which one it is)
            f.time = cutsTheFirst ? std::max (starts[at], jump) : starts[at];
            ++at;
            return true;
        }
    };
    std::vector<double> even, uneven;
    for (int i = 0; i < 75; ++i)
        even.push_back (i / 25.0);
    for (double t = 0.0; t < 3.0; t += uneven.size() % 7 == 3 ? 0.6 : 0.028 + 0.01 * (double) (uneven.size() % 5))
        uneven.push_back (t);
    for (const auto& starts : { even, uneven })
        for (const auto cuts : { true, false })
        {
            Film film { starts, cuts };
            FrameWalk walk ([&film] (FrameWalk::Frame& f) { return film.next (f); });
            // as FrameDecoder::runNative asks for a still picture
            const auto shown = [&] (double t) {
                if (walk.covers (t, false, 0.04))
                    return walk.held().w;
                if (! walk.holds() || t < walk.held().time - FrameWalk::close || t > walk.lastRead() + 2.0)
                {
                    film.seek (t);
                    walk.jumped();
                }
                while (walk.isLater (t, false, 0.04))
                    if (! walk.advance())
                        break;
                return walk.held().w;
            };
            const auto right = [&] (double t) {
                int i = 0;
                while (i + 1 < (int) starts.size() && starts[(std::size_t) i + 1] <= t + FrameWalk::close)
                    ++i;
                return i;
            };
            auto wrong = 0;
            // from every place: to the next frame's own start (a step on) and back, 40 ms on and back, far on, and there again
            for (double t = 0.0; t < 3.2; t += 0.005)
            {
                const auto on = starts[std::min (starts.size() - 1, (std::size_t) right (t) + 1)];
                for (const auto place : { t, on, t, t + 0.04, t, std::max (0.0, t - 0.04), t, t + 0.7, t })
                    wrong += shown (place) != right (place) ? 1 : 0;
            }
            CHECK (wrong == 0);
            CHECK (shown (2.99) == (int) starts.size() - 1 && walk.isLast()); // (the last one)
            CHECK (shown (5.0) == (int) starts.size() - 1);
        }
    // playing: nothing is read ahead, and a frame stays for its nominal length
    Film film { even, false };
    auto reads = 0;
    FrameWalk walk ([&] (FrameWalk::Frame& f) { ++reads; return film.next (f); });
    CHECK (walk.isLater (0.0, true, 0.04) && walk.advance() && walk.covers (0.03, true, 0.04) && reads == 1);
    CHECK (! walk.isLater (0.03, true, 0.04) && reads == 1);
    CHECK (walk.isLater (0.04, true, 0.04) && walk.advance() && walk.held().w == 1 && reads == 2);
}
