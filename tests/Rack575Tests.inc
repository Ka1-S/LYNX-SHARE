// Round 192f (issue #575): the Channel rack's playhead stood still or stuttered while the Playlist's and the Piano roll's
// moved. The rack's step column moves on readout frames only (ui/FrameTicker.h, core/FramePacing.h), and every view
// shared one readout divider. Views on two displays get two displays' vertical blanks, with their own stamps (and maybe
// another refresh): fed both, the divider gave every readout frame to one display's views and none, or few, to the other's.
// Here the tickers' vertical blanks are played as they come (time order), each ticker on its display's grid.
namespace
{
struct Blanks575
{
    std::uintptr_t clock;
    double periodMs, offsetMs;
};
struct Ticker575
{
    int display;           // index into the blanks
    double lastFrameMs = 0.0;
    int runs = 0, readouts = 0;
};
// every ticker's runs and readout frames counted from `countFrom` to `until` (ms after `base`)
void play575 (const std::vector<Blanks575>& displays, std::vector<Ticker575>& tickers, double base, double untilMs, double countFromMs,
              const lynx::framepace::Caps& caps)
{
    std::vector<std::pair<double, int>> stamps; // (stamp, display)
    for (int d = 0; d < (int) displays.size(); ++d)
        for (double t = base + displays[(std::size_t) d].offsetMs; t < base + untilMs; t += displays[(std::size_t) d].periodMs)
            stamps.emplace_back (t, d);
    std::stable_sort (stamps.begin(), stamps.end());
    for (const auto& [stamp, d] : stamps)
        for (auto& t : tickers)
            if (t.display == d)
            {
                auto& grid = lynx::framepace::gridForClock (displays[(std::size_t) d].clock);
                if (! lynx::framepace::measure (grid, t.lastFrameMs, stamp))
                    continue;
                const auto f = lynx::framepace::decide (grid, stamp, caps);
                if (stamp >= base + countFromMs && f.runs)
                {
                    ++t.runs;
                    t.readouts += f.readoutPaced && f.readoutDue ? 1 : 0;
                }
            }
}
} // namespace

TEST (issue575_views_on_two_displays_each_get_their_displays_readout_frames)
{
    lynx::framepace::Caps caps; // (170 Hz cap, the refresh, readouts at 36 Hz: 36 a second at 144 Hz, 30 at 60 Hz)
    const auto near = [] (int got, int want, int within) { return std::abs (got - want) <= within; };
    // one display, the main window's ticker and the rack's on the same blanks: the same readout frames, 36 a second
    {
        std::vector<Blanks575> displays { { 5751, 1000.0 / 144.0, 0.0 } };
        std::vector<Ticker575> tickers { { 0 }, { 0 } };
        play575 (displays, tickers, 1.0e6, 3000.0, 1000.0, caps);
        CHECK (tickers[0].readouts == tickers[1].readouts && near (tickers[0].readouts, 72, 3));
        CHECK (near (tickers[1].runs, 288, 3));
        std::printf ("  issue575 one display: %d / %d readout frames in 2 s\n", tickers[0].readouts, tickers[1].readouts);
    }
    // two displays at 144 Hz, their blanks 1.5 ms apart: the rack on the second one gets its 36 a second too
    {
        std::vector<Blanks575> displays { { 5752, 1000.0 / 144.0, 0.0 }, { 5753, 1000.0 / 144.0, 1.5 } };
        std::vector<Ticker575> tickers { { 0 }, { 1 } };
        play575 (displays, tickers, 2.0e6, 3000.0, 1000.0, caps);
        CHECK (near (tickers[0].readouts, 72, 3));
        CHECK (near (tickers[1].readouts, 72, 3));
        std::printf ("  issue575 two 144 Hz displays: main %d, rack %d readout frames in 2 s (72 each wanted)\n", tickers[0].readouts, tickers[1].readouts);
    }
    // the same, the second display's blanks 5 ms after the first's (more than half a frame)
    {
        std::vector<Blanks575> displays { { 5754, 1000.0 / 144.0, 0.0 }, { 5755, 1000.0 / 144.0, 5.0 } };
        std::vector<Ticker575> tickers { { 0 }, { 1 } };
        play575 (displays, tickers, 3.0e6, 3000.0, 1000.0, caps);
        CHECK (near (tickers[0].readouts, 72, 3));
        CHECK (near (tickers[1].readouts, 72, 3));
        std::printf ("  issue575 two 144 Hz displays, 5 ms apart: main %d, rack %d\n", tickers[0].readouts, tickers[1].readouts);
    }
    // a 144 Hz display and a 60 Hz one: 36 and 30 readout frames a second, every frame run on each
    {
        std::vector<Blanks575> displays { { 5756, 1000.0 / 144.0, 0.0 }, { 5757, 1000.0 / 60.0, 3.0 } };
        std::vector<Ticker575> tickers { { 0 }, { 1 } };
        play575 (displays, tickers, 4.0e6, 3000.0, 1000.0, caps);
        CHECK (near (tickers[0].readouts, 72, 3));
        CHECK (near (tickers[1].readouts, 60, 3));
        CHECK (near (tickers[0].runs, 288, 3) && near (tickers[1].runs, 120, 3));
        std::printf ("  issue575 144 + 60 Hz: main %d readouts / %d runs, rack %d / %d\n", tickers[0].readouts, tickers[0].runs, tickers[1].readouts, tickers[1].runs);
    }
    // Animation rate Balanced (72 Hz on 144 Hz displays), two displays: every other frame on each
    {
        auto balanced = caps;
        balanced.rateLimit = -1;
        std::vector<Blanks575> displays { { 5758, 1000.0 / 144.0, 0.0 }, { 5759, 1000.0 / 144.0, 2.0 } };
        std::vector<Ticker575> tickers { { 0 }, { 1 } };
        play575 (displays, tickers, 5.0e6, 3000.0, 1000.0, balanced);
        CHECK (near (tickers[0].runs, 144, 3) && near (tickers[1].runs, 144, 3));
        CHECK (near (tickers[0].readouts, 72, 3) && near (tickers[1].readouts, 72, 3));
        std::printf ("  issue575 Balanced, two displays: main %d runs / %d readouts, rack %d / %d\n", tickers[0].runs, tickers[0].readouts, tickers[1].runs, tickers[1].readouts);
    }
}
