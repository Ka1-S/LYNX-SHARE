// Round 193c (JUCE fix 723): on Windows the numeric keypad's * + - / came as the plain characters until 0.1.36, so a key the
// user recorded on them there was saved as '*' '+' '-' '/'. KeyMap::numpadFallback keeps such a key working, while FL's
// numpad defaults (next / previous pattern, the song markers) still answer where the user put nothing on the plain char.
TEST (round193c_numpad_keys_fall_back_to_an_old_plain_binding)
{
    using namespace lynx::keys;
    const Chord padPlus { numpadPlus, none }, padMinus { numpadMinus, none }, plus { '+', none }, minus { '-', none };
    const Chord altPadStar { numpadMultiply, alt }, altStar { '*', alt }, ctrlPadSlash { numpadDivide, ctrl };
    KeyMap map;
    // nothing of the user's: FL's defaults on the numpad
    CHECK (map.numpadFallback (padPlus, Context::global) == padPlus);
    CHECK (map.find (map.numpadFallback (padPlus, Context::global), Context::global, false) == "pattern.next");
    CHECK (map.find (map.numpadFallback (altPadStar, Context::global), Context::global, false) == "transport.nextMarker");
    // a key recorded on Windows before 0.1.36 by pressing Numpad +: saved as '+', and Numpad + still does it
    map.setChords ("transport.metronome", { plus });
    CHECK (map.numpadFallback (padPlus, Context::global) == plus);
    CHECK (map.find (map.numpadFallback (padPlus, Context::global), Context::global, false) == "transport.metronome");
    // ... only that key: Numpad - keeps FL's default
    CHECK (map.find (map.numpadFallback (padMinus, Context::global), Context::global, false) == "pattern.previous");
    // the user's own key on the numpad code itself wins over the plain one
    map.setChords ("view.notes", { padPlus });
    CHECK (map.numpadFallback (padPlus, Context::global) == padPlus);
    CHECK (map.find (map.numpadFallback (padPlus, Context::global), Context::global, false) == "view.notes");
    // an old Alt+'*' of the user's takes Alt+Numpad* back from the marker jump
    map.setChords ("transport.metronome", { altStar });
    CHECK (map.find (map.numpadFallback (altPadStar, Context::global), Context::global, false) == "transport.metronome");
    // nothing on either: the key stays itself; other keys are never touched
    CHECK (map.numpadFallback (ctrlPadSlash, Context::global) == ctrlPadSlash);
    CHECK (map.numpadFallback (minus, Context::global) == minus);
    CHECK (map.numpadFallback (Chord { 'A', ctrl }, Context::global) == (Chord { 'A', ctrl }));
    CHECK (KeyMap::plainOfNumpad (numpadDivide) == '/' && KeyMap::plainOfNumpad ('/') == 0);
}

// Round 193c (JUCE fix 743, 192d): on Linux 0.1.35.1 gave the keypad's digits as the main keyboard's, so a key recorded on
// Numpad 1 was saved as '1'. It keeps working from Numpad 1; with nothing of the user's, Numpad 1-9 stay FL's Select pattern.
TEST (round193c_numpad_digits_fall_back_to_an_old_plain_binding)
{
    using namespace lynx::keys;
    const Chord pad1 { numpad1, none }, one { '1', none }, pad9 { numpad9, none }, pad0 { numpad0, none };
    KeyMap map;
    CHECK (KeyMap::plainOfNumpad (numpad1) == '1' && KeyMap::plainOfNumpad (numpad0) == '0' && KeyMap::plainOfNumpad (numpad9) == '9');
    CHECK (map.find (map.numpadFallback (pad1, Context::playlist), Context::playlist, false) == "pattern.select1");
    CHECK (map.find (map.numpadFallback (pad9, Context::playlist), Context::playlist, false) == "pattern.select9");
    map.setChords ("transport.metronome", { one });
    CHECK (map.numpadFallback (pad1, Context::playlist) == one);
    CHECK (map.find (map.numpadFallback (pad1, Context::playlist), Context::playlist, false) == "transport.metronome");
    // only that digit: Numpad 9 keeps Select pattern 9, and Numpad 0 (no key on it, none on '0') stays itself
    CHECK (map.find (map.numpadFallback (pad9, Context::playlist), Context::playlist, false) == "pattern.select9");
    CHECK (map.numpadFallback (pad0, Context::playlist) == pad0);
    // a default on the plain digit never takes the keypad's: Alt+Numpad 1 is not Alt+1's Open recent project 1
    CHECK (map.numpadFallback (Chord { numpad1, alt }, Context::global) == (Chord { numpad1, alt }));
    CHECK (map.numpadFallback (Chord { numpad1, ctrl }, Context::pianoRoll) == (Chord { numpad1, ctrl }));
}

// Q91 (round 193c): the fallback weighs only the place that has the keys. An old '+' of the user's on a Piano roll action
// (recorded with Numpad + on Windows before 0.1.36) keeps working in the Piano roll, but Numpad + stays the next pattern in
// the Playlist and the Channel rack, where that '+' means nothing.
TEST (round193c_numpad_fallback_by_place)
{
    using namespace lynx::keys;
    const Chord padPlus { numpadPlus, none }, plus { '+', none };
    KeyMap map;
    map.setChords ("pianoRoll.zoomIn", { plus });
    CHECK (map.numpadFallback (padPlus, Context::pianoRoll) == plus);
    CHECK (map.find (map.numpadFallback (padPlus, Context::pianoRoll), Context::pianoRoll, false) == "pianoRoll.zoomIn");
    CHECK (map.numpadFallback (padPlus, Context::playlist) == padPlus);
    CHECK (map.find (map.numpadFallback (padPlus, Context::playlist), Context::playlist, false) == "pattern.next");
    CHECK (map.find (map.numpadFallback (padPlus, Context::channelRack), Context::channelRack, false) == "pattern.next");
    // a global key of the user's on '+' still counts everywhere (the metronome, as in the test above)
    map.setChords ("transport.metronome", { plus });
    CHECK (map.find (map.numpadFallback (padPlus, Context::playlist), Context::playlist, false) == "transport.metronome");
}
