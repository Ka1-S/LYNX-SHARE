// Round 192e (reported issues for 0.1.36)

#include "core/AraBeat.h"

// Issue #556: the ARA heartbeat keeps out of the plugins while their GUI thread may wait for the message thread
TEST (issue556_ara_heartbeat_gate)
{
    using lynx::ara::BeatGate;
    BeatGate gate;
    // no editor: every beat calls
    CHECK (gate.open (0, false, false, 0.0) && gate.open (0, false, false, 100.0));
    CHECK (gate.open (0, true, false, 200.0)); // (a mouse button elsewhere)
    // an editor opens and changes its size: held until it has settled
    CHECK (! gate.open (7, false, false, 300.0) && ! gate.open (7, false, false, 1000.0));
    CHECK (! gate.open (8, false, false, 1100.0));
    CHECK (! gate.open (8, false, false, 1100.0 + BeatGate::settleMs - 1.0));
    CHECK (gate.open (8, false, false, 1100.0 + BeatGate::settleMs));
    // the mouse in the editor's window
    CHECK (! gate.open (8, true, false, 5000.0) && ! gate.open (8, true, false, 60000.0) && gate.open (8, false, false, 60100.0));
    // a request for the message thread: served first, but a source that is always busy does not stop the beat for good
    CHECK (! gate.open (8, false, true, 70000.0) && gate.open (8, false, false, 70100.0));
    CHECK (! gate.open (8, false, true, 71000.0) && ! gate.open (8, false, true, 71000.0 + BeatGate::waitMs - 1.0));
    CHECK (gate.open (8, false, true, 71000.0 + BeatGate::waitMs));
    CHECK (! gate.open (8, false, true, 71000.0 + BeatGate::waitMs + 100.0)); // (and is waited for again)
    // closing it counts as a change too
    CHECK (! gate.open (0, false, false, 80000.0) && gate.open (0, false, false, 80000.0 + BeatGate::settleMs));
}
