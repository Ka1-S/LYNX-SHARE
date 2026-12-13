// Round 190xm, part "pl" (0.1.35's GitHub issues): the Playlist's mouse (core/PlaylistMouseExtras.h): #484 the Slice tool's
// rounding, #439 the paint stroke in every direction, #488 / #489 the Simple layout's wheel a track a notch, and the three
// LYNX extras (#489, #490, #477) listed with their defaults.

#include "core/PlaylistMouseExtras.h"
#include "core/ExtrasDefaults.h"

TEST (issues190xmpl_wheel_stops_a_track_a_notch)
{
    using namespace lynx;
    // tracks of 60, 120, 40, 80, 60 px (mixed heights): their tops at 0, 60, 180, 220, 300; 360 px in all, a 150 px pane
    const std::vector<double> stops { 0, 60, 180, 220, 300 };
    const auto maxScroll = 360.0 - 150.0;
    CHECK (plmouse::wheelStop (stops, 0, 1, maxScroll) == 60);   // #489: one track a notch, not two
    CHECK (plmouse::wheelStop (stops, 60, 1, maxScroll) == 180);
    CHECK (plmouse::wheelStop (stops, 180, 1, maxScroll) == 210); // (the last one is the end of the range)
    CHECK (plmouse::wheelStop (stops, 210, 1, maxScroll) == 210);
    CHECK (plmouse::wheelStop (stops, 210, -1, maxScroll) == 180);
    CHECK (plmouse::wheelStop (stops, 180, -1, maxScroll) == 60);
    CHECK (plmouse::wheelStop (stops, 60, -1, maxScroll) == 0);
    CHECK (plmouse::wheelStop (stops, 0, -1, maxScroll) == 0);
    // #488: from a position between two tops (a trackpad, a zoom) the wheel lands on a top again
    CHECK (plmouse::wheelStop (stops, 100, 1, maxScroll) == 180);
    CHECK (plmouse::wheelStop (stops, 100, -1, maxScroll) == 60);
    CHECK (plmouse::wheelStop (stops, 60.4, 1, maxScroll) == 180); // (half a pixel counts as there)
    CHECK (plmouse::wheelStop (stops, 59.6, -1, maxScroll) == 0);
    // everything fits: nothing scrolls
    CHECK (plmouse::wheelStop (stops, 0, 1, -20.0) == 0);
}

TEST (issues190xmpl_paint_every_direction)
{
    using namespace lynx;
    // a 1-bar clip (3840 ticks) painted from bar 5 (15360)
    const std::int64_t bar = 3840, at = 4 * bar;
    // rightwards: the slots crossed, in order (as before)
    auto s = plmouse::paintSlots (at, bar, at + 2.5 * bar, false);
    CHECK (s.starts == std::vector<std::int64_t> ({ at + bar, at + 2 * bar }) && s.anchor == at + 2 * bar);
    // still in the anchor's slot on the same track: nothing
    s = plmouse::paintSlots (at, bar, at + 0.9 * bar, false);
    CHECK (s.starts.empty() && s.anchor == at);
    // #439: leftwards
    s = plmouse::paintSlots (at, bar, at - 1, false);
    CHECK (s.starts == std::vector<std::int64_t> ({ at - bar }) && s.anchor == at - bar);
    s = plmouse::paintSlots (at, bar, at - 2.2 * bar, false);
    CHECK (s.starts == std::vector<std::int64_t> ({ at - bar, at - 2 * bar, at - 3 * bar }));
    // #439: straight down / up onto another track: the same slot there
    s = plmouse::paintSlots (at, bar, at + 0.5 * bar, true);
    CHECK (s.starts == std::vector<std::int64_t> ({ at }) && s.anchor == at);
    // never before 0
    s = plmouse::paintSlots (bar, bar, -5.0 * bar, false);
    CHECK (s.starts == std::vector<std::int64_t> ({ 0 }) && s.anchor == 0);
    s = plmouse::paintSlots (0, bar, -100.0, true);
    CHECK (s.starts == std::vector<std::int64_t> ({ 0 }));
    // a capped run (a very fast stroke) and a 0 stride
    CHECK (plmouse::paintSlots (0, 1, 1000.0, false, 64).starts.size() == 64);
    CHECK (plmouse::paintSlots (0, 0, 3.0, false).starts.size() == 3);
}

TEST (issues190xmpl_slice_rounds_to_nearest_tick)
{
    using namespace lynx;
    // #484: snap off (Alt, or the "No snap" grid of 1 tick) both round to the nearest tick
    CHECK (plmouse::sliceRounding (false, 240) == 0.5);
    CHECK (plmouse::sliceRounding (true, 1) == 0.5);
    CHECK (plmouse::sliceRounding (true, 240) == 120.0);
    CHECK ((std::int64_t) std::floor (100.6 + plmouse::sliceRounding (false, 240)) == 101);
    CHECK ((std::int64_t) std::floor (100.4 + plmouse::sliceRounding (false, 240)) == 100);
}

TEST (issues190xmpl_extras_listed_with_defaults)
{
    using namespace lynx;
    for (const auto* id : { "simple.wheelByTrack", "playlist.zoomKeepsTrackTop", "playlist.rightClickDeletes" })
    {
        CHECK (std::count_if (std::begin (extras::items), std::end (extras::items), [id] (const extras::Item& i) { return i.id == id; }) == 1);
        CHECK (! extras::flExactOn (id) && ! extras::isVisual (id));
    }
    CHECK (extras::defaultOn ("simple.wheelByTrack") && plmouse::simpleWheelByTrack);
    CHECK (! extras::defaultOn ("playlist.zoomKeepsTrackTop") && ! plmouse::zoomKeepsTrackTop);
    CHECK (! extras::defaultOn ("playlist.rightClickDeletes") && ! plmouse::rightClickDeletesEverywhere);
}
