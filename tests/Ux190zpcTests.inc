// Round 190zp-c (0.1.35 UX part 4, sub-round C): FL's Touch pads / keyboard rows / Key size / Root note geometry
// (core/TouchPads.h, evidence from FLEngine_x64.dll's TTouchKeybForm) and the Custom actions' rules (core/CustomActions.h).

#include "core/CustomActions.h"
#include "core/TouchPads.h"
#include "core/PlaylistViewOptions.h"

TEST (ux190zpc_touch_pads_show_the_middle_of_128_bottom_left_lowest)
{
    using namespace lynx::touchpads;
    // FL 2026's 4 x 4 (capture fl19-touch-pads.png): G#4 (56) bottom-left .. B5 (71) top-right
    CHECK (firstPad (4, 4) == 56);
    CHECK (padAt (4, 4, 0, 0) == 56);
    CHECK (padAt (4, 4, 0, 3) == 59);
    CHECK (padAt (4, 4, 3, 3) == 71);
    // 16 x 8 = every MIDI note ("after that there are no more MIDI notes to create pads")
    CHECK (firstPad (16, 8) == 0);
    CHECK (padAt (16, 8, 7, 15) == 127);
    // the boxes' limits: columns 2..16, rows 1..8
    CHECK (firstPad (1, 1) == firstPad (2, 1));
    CHECK (firstPad (40, 20) == 0);
    Settings s;
    CHECK (s.noteOfPad (56) == 56);
    s.padNote[56] = 36;
    CHECK (s.noteOfPad (56) == 36);
    CHECK (s.noteOfPad (200) == -1);
}

TEST (ux190zpc_touch_pads_grid_and_half_rows)
{
    using namespace lynx::touchpads;
    // FL's window 495 x 365 of pads area: 16 px border, 8 px gaps, 110 px pads (fl19-touch-pads.png)
    Grid g;
    g.columns = g.rows = 4;
    g.width = 496.0f;
    g.height = 368.0f;
    const auto c = g.cell (0, 0);
    CHECK (std::abs (c.x - 16.0f) < 0.01f && std::abs (c.w - 110.0f) < 0.01f);
    CHECK (std::abs ((c.y + c.h) - (368.0f - 16.0f)) < 0.01f); // the bottom row at the bottom
    CHECK (g.cell (3, 0).y < g.cell (0, 0).y);
    CHECK (g.hit (c.x + 5.0f, c.y + 5.0f) == std::make_pair (0, 0));
    CHECK (g.hit (c.x + c.w + 2.0f, c.y + 5.0f).first == -1); // the gap is no pad
    // "Half height row": that row takes half the room of a full one
    g.rowDiv[0] = 2;
    CHECK (std::abs (g.cell (0, 0).h * 2.0f - g.cell (1, 0).h) < 0.01f);
    g.colDiv[2] = 2;
    CHECK (std::abs (g.cell (0, 2).w * 2.0f - g.cell (0, 1).w) < 0.01f);
}

TEST (ux190zpc_touch_velocity_key_size_root_and_rows)
{
    using namespace lynx::touchpads;
    // FL's velocity curve (0xf0e550): 0 at the top, full from about half way down, FL's 100 of 128 when off
    CHECK (velocity (0.0f, 100.0f, true) == 0.0f);
    CHECK (velocity (100.0f, 100.0f, true) > 0.999f);
    CHECK (velocity (25.0f, 100.0f, true) < velocity (50.0f, 100.0f, true));
    CHECK (std::abs (velocity (40.0f, 100.0f, false) - 0.7817f) < 0.002f);
    // Key size: FL's 13 / 21 / 42 / 84 / 120 table (captures tk-07 / tk-09)
    CHECK (std::abs (whiteKeyWidth (3) - 42.0f) < 0.01f && std::abs (whiteKeyWidth (1) - 13.0f) < 0.01f);
    CHECK (whiteKeyWidth (1) < whiteKeyWidth (2) && whiteKeyWidth (4) < whiteKeyWidth (5));
    CHECK (whiteKeyWidth (0) == whiteKeyWidth (1) && whiteKeyWidth (9) == whiteKeyWidth (5));
    CHECK (std::string (keySizeName (5)) == "Extra large");
    // Root note: the root key plays C5; C5 itself = no transposition
    CHECK (played (60, 60) == 60);
    CHECK (played (72, 72) == 60);
    CHECK (played (72, 60) == 72);
    // two rows share the height by Keyboard height (1 Full, 2 Half, 4 Quarter)
    Settings s;
    CHECK (rowHeights (s, 200.0f).first == 200.0f);
    s.keyRows = 2;
    CHECK (std::abs (rowHeights (s, 200.0f).first - 100.0f) < 0.01f);
    s.keyHeight[1] = 2;
    CHECK (rowHeights (s, 300.0f).second < rowHeights (s, 300.0f).first);
    // default pad colours: violet at the bottom row to teal at the top (FL's #6462BE .. #67B3C3), middle 61 lighter
    CHECK (defaultEdge (0, 4) == 0x6462beu);
    CHECK (defaultEdge (3, 4) == 0x67b3c3u);
    CHECK (lighter (0x6462beu) == 0xa19ffbu);
}

TEST (ux190zpc_custom_actions_run_in_order_without_loops)
{
    using namespace lynx::customactions;
    CHECK (slotOf ("custom.1") == 0 && slotOf ("custom.9") == 8);
    CHECK (slotOf ("custom.0") == -1 && slotOf ("custom.10") == -1 && slotOf ("view.mixer") == -1);
    CHECK (idOf (4) == "custom.5");
    Set set;
    CHECK (! set.used (0));
    addStep (set, 0, "panel.mixer");
    addStep (set, 0, "custom.2"); // never another custom action
    addStep (set, 0, "playlist.selectAll");
    CHECK (set.actions[0].steps.size() == 2);
    std::vector<std::string> ran;
    CHECK (run (set, 0, [&ran] (const std::string& id) { ran.push_back (id); return true; }) == 2);
    CHECK (ran == std::vector<std::string> ({ "panel.mixer", "playlist.selectAll" }));
    // it stops at the first step that can't run
    ran.clear();
    CHECK (run (set, 0, [&ran] (const std::string& id) { ran.push_back (id); return false; }) == 0 && ran.size() == 1);
    removeLastStep (set, 0);
    CHECK (set.actions[0].steps.size() == 1);
    for (int i = 0; i < 40; ++i)
        addStep (set, 1, "panel.mixer");
    CHECK ((int) set.actions[1].steps.size() == maxSteps);
}

// Issue #519 (round 190zp-c, a follow-up of #437): a wheel gesture belongs to what it started on until the wheel pauses
// (controls::WheelGestureLatch, 300 ms): a page scroll that reaches a knob keeps scrolling the page
TEST (ux190zpc_issue519_wheel_gesture_latch_timing)
{
    lynx::controls::WheelGestureLatch latch;
    CHECK (latch.begins (1000.0));   // the first event starts a gesture
    CHECK (! latch.begins (1040.0)); // events closer than 300 ms: the same gesture
    CHECK (! latch.begins (1290.0));
    CHECK (! latch.begins (1580.0)); // (the gap counts from the last event: a steady scroll never ends)
    CHECK (latch.begins (1900.0));   // a pause of 300 ms or more: a new gesture
    CHECK (! latch.begins (1950.0));
    lynx::controls::WheelScrollLatch scroll;
    scroll.scrolled (5000.0);
    CHECK (scroll.scrolling (5399.0) && ! scroll.scrolling (5400.0) && ! scroll.scrolling (4999.0));
}

TEST (ux190zpc_edit_patterns_in_piano_roll_or_event_editor)
{
    // FL's Playlist menu › Edit patterns in › "Piano roll or event editor" (choice 3): notes -> the Piano roll; events and no
    // notes -> the Event editor; neither -> the Channel rack; Alt still swaps Piano roll / Channel rack
    using namespace lynx::patternclipopen;
    CHECK (opensPianoRoll (3, true, false));
    CHECK (! opensPianoRoll (3, false, false));
    CHECK (opensEventEditor (3, false, true, false));
    CHECK (! opensEventEditor (3, true, true, false));
    CHECK (! opensEventEditor (3, false, false, false));
    CHECK (! opensEventEditor (3, false, true, true));
    CHECK (! opensEventEditor (0, false, true, false)); // (Automatic keeps FL's rule: the Channel rack)
}
