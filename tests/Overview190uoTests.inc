// Round 190uo (issue #383, yannikthegenius): a click on the overview strip just above the ruler, outside its window, no
// longer jumps the view; only a press that becomes a drag (4 px from the press) does. FL 2026 (live look 12-03): a plain
// click on the strip leaves the view (≤ 2 px). --round190uotest drives the real Playlist and Piano roll.

TEST (overview190uo_press_becomes_drag_after_4_px)
{
    using lynx::gesture::overviewPressBecomesDrag;
    CHECK (! overviewPressBecomesDrag (0.0, 0.0));  // a plain click
    CHECK (! overviewPressBecomesDrag (2.0, 1.0));  // a hand's wobble
    CHECK (! overviewPressBecomesDrag (-3.0, 0.0));
    CHECK (! overviewPressBecomesDrag (2.0, 3.0));  // (3.6 px)
    CHECK (overviewPressBecomesDrag (4.0, 0.0));
    CHECK (overviewPressBecomesDrag (-4.0, 0.0));
    CHECK (overviewPressBecomesDrag (0.0, 4.0)); // (straight down towards the ruler: a drag too, the window then follows in x only)
    CHECK (overviewPressBecomesDrag (3.0, 3.0));
    CHECK (overviewPressBecomesDrag (30.0, 0.0));
    CHECK (! overviewPressBecomesDrag (5.0, 0.0, 6.0)); // (the slop can be given)

    // once a drag, the window centres on the press, as before (LYNX's own "drag from anywhere")
    const lynx::gesture::OverviewWindow w { 200.0, 200.0 };
    const auto c = lynx::gesture::overviewCentredOn (700.0, w, 1000.0);
    CHECK (c.start == 600.0 && c.length == 200.0);
    const auto d = lynx::gesture::overviewDrag (lynx::gesture::OverviewGrab::none, c, 30.0, 1000.0, 1000.0, 10.0);
    CHECK (d.start == 630.0 && d.length == 200.0);
}
