// Round 193b (0.1.36): the JUCE-free parts of the small interface issues of 26 December. The windows and the drawing run in
// --selftest "round193b" (src/Round193bCheck.inc).

// --- #563: an action for the selected track's name, colour and icon; it takes no key from FL
TEST (round193b_563_rename_track_has_no_key_of_its_own)
{
    using namespace lynx::keys;
    int found = 0;
    for (const auto& a : actions())
        if (std::string (a.id) == "playlist.renameTrack")
        {
            ++found;
            CHECK (a.defaults.empty());
            CHECK (a.context == Context::playlist);
        }
    CHECK (found == 1);
    KeyMap map;
    CHECK (map.find ({ f2, none }, Context::playlist, false) != "playlist.renameTrack");
    CHECK (map.find ({ f4, none }, Context::playlist, false) != "playlist.renameTrack");
    CHECK (map.find ({ f3, none }, Context::playlist, false) == "playlist.changeIcon");
}
