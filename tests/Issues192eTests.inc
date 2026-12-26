// Round 192e (reported issues for 0.1.36)

#include "core/AraBeat.h"
#include "core/KeyMap.h"
#include "core/NoLength.h"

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

// Issue #551: Shift + a letter plays no note, so its shortcut works with the typing keyboard on (LYNX starts with it on);
// Shift+D (Discard lengths) and twelve more did nothing then
TEST (issue551_shift_letters_with_the_typing_keyboard)
{
    using namespace lynx::keys;
    const KeyMap map;
    CHECK (map.find ({ 'D', shift }, Context::pianoRoll, true) == "pianoRoll.discardLengths");
    for (const auto& a : actions())
        for (const auto& c : a.defaults)
            if (c.isPrintable() && c.mods == shift)
            {
                CHECK (! KeyMap::playsNote (c, true));
                const auto off = map.find (c, a.context, false), on = map.find (c, a.context, true);
                if (off != on)
                    std::printf ("%s: \"%s\" with the typing keyboard on\n", toString (c).c_str(), on.c_str());
                CHECK (off == on);
            }
    // a key the user bound too
    KeyMap own;
    own.setChords ("edit.undo", { { 'J', shift } });
    CHECK (own.find ({ 'J', shift }, Context::pianoRoll, true) == "edit.undo");
    // plain letters stay the typing keyboard's
    CHECK (map.find ({ 'D', none }, Context::pianoRoll, true).empty() && map.find ({ 'P', none }, Context::pianoRoll, true).empty());
}

// Issue #551, the second half: FL's Discard lengths gives the notes the snap's length, and none only with the snap off
TEST (issue551_discard_lengths_law)
{
    using namespace lynx;
    Note a;
    a.length = 3 * ticksPerStep;
    CHECK (nolength::discard (a, ticksPerStep) && a.length == ticksPerStep && ! nolength::is (a));
    CHECK (nolength::discard (a, ppq / 3) && a.length == ppq / 3 && ! nolength::discard (a, ppq / 3)); // (a shorter note grows)
    CHECK (nolength::discard (a, 1) && nolength::is (a) && ! nolength::discard (a, 1));
    CHECK (nolength::discard (a, ticksPerStep) && ! nolength::is (a) && a.length == ticksPerStep); // (a pill gets it too)
}
