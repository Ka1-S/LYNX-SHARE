// Round 190zn-B (issue #515): a drag whose release the window manager took (Alt+drag on X11) ends at once.
// core/StaleDragWatch.h is the decision of ui/StaleDrag.h's guard; --selftest "round190znB" drives the guard itself.

#include "core/StaleDragWatch.h"

TEST (staledrag190zn_watch_ends_a_drag_without_button)
{
    using namespace lynx::staledrag;
    Watch w;
    w.press (true, 1000.0);
    CHECK (! w.wantsCheck (1000.0 + checkEveryMs - 1.0)); // not asked at every move
    CHECK (w.wantsCheck (1000.0 + checkEveryMs));
    CHECK (! w.checked (true, true, 1040.0)); // held for real: goes on
    CHECK (! w.wantsCheck (1050.0));          // the next ask waits again
    CHECK (w.wantsCheck (1080.0));
    CHECK (w.checked (true, false, 1080.0)); // the release went elsewhere: end it
    CHECK (! w.wantsCheck (2000.0));         // once: nothing more until a new press
    w.ended();
    CHECK (! w.wantsCheck (3000.0)); // (still no press)
    w.press (true, 3000.0);
    CHECK (w.wantsCheck (3100.0));
}

TEST (staledrag190zn_watch_leaves_made_up_and_ended_drags_alone)
{
    using namespace lynx::staledrag;
    Watch w;
    w.press (false, 0.0); // a press the system does not show held (a test's or a replay's)
    CHECK (! w.wantsCheck (1000.0));
    w.press (true, 0.0);
    w.release(); // a normal release
    CHECK (! w.wantsCheck (1000.0));
    w.press (true, 0.0);
    CHECK (! w.checked (false, false, 100.0)); // the program already sees no button: nothing to end
    CHECK (w.wantsCheck (200.0));
}
