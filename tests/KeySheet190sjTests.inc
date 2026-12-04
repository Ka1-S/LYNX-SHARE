// Round 190sj (issue #327): every key the F1 shortcut sheet names is a key-map action (so Manage shortcuts lists it and a
// remap reaches it), with FL's keys by default; the sheet writes the live map's keys, on macOS with FL-for-Mac's ⌘ / ⌥.
// The app check (--selftest "keysheet190sj") presses each one in its panel.

TEST (keysheet190sj_every_sheet_key_is_a_key_map_action)
{
    using namespace lynx::keys;
    KeyMap map;
    CHECK (map.conflicts().empty());
    int keyRows = 0;
    for (const auto& row : sheet::rows())
    {
        if (row.actions.empty())
        {
            CHECK (std::string (row.gesture).size() > 0); // a mouse gesture / place, or the typing keyboard's notes
            continue;
        }
        ++keyRows;
        const auto ctx = sheet::sectionContext (row.section);
        for (const auto& id : row.actions)
        {
            const auto* a = findAction (id);
            CHECK (a != nullptr);
            if (a == nullptr)
                continue;
            CHECK (a->context == ctx || a->context == Context::global);
            CHECK (! map.chordsFor (id).empty());
            // its key runs it where the sheet says (a panel's own action wins over a global one: FL's Ctrl+T, below)
            for (const auto& c : map.chordsFor (id))
                CHECK (map.find (c, a->context == Context::global ? Context::channelRack : a->context, false) == id);
        }
    }
    CHECK (keyRows == 24); // (round 190tp: "Drag a track header" with Alt+Up / Alt+Down)
}

TEST (keysheet190sj_fl_keys_and_the_sheet_text)
{
    using namespace lynx::keys;
    using lynx::modmap::Os;
    KeyMap map;
    const auto text = [&map] (const std::string& firstAction, Os os = Os::windows) {
        for (const auto& row : sheet::rows())
            if (! row.actions.empty() && row.actions.front() == firstAction)
                return sheet::keysText (row, map, os);
        return std::string ("(no row)");
    };
    CHECK (text ("transport.playStop") == "Space");
    CHECK (text ("edit.undo") == "Ctrl+Z/Y");
    CHECK (text ("file.save") == "Ctrl+S / Ctrl+Shift+S");
    CHECK (text ("view.typingPiano") == "Ctrl+T");
    CHECK (text ("pattern.next") == "Numpad +/-");
    CHECK (text ("pattern.insert") == "Ctrl+Shift+Insert");
    CHECK (text ("rack.selectPrevious") == "Selector / Up/Down");
    CHECK (text ("rack.moveUp") == "Alt+Up/Down");
    CHECK (text ("rack.clone") == "Alt+C/Delete");
    CHECK (text ("rack.mute1") == "1..0 / Ctrl+1..0");
    CHECK (text ("pianoRoll.selectAll") == "Ctrl+A/C/X/V");
    CHECK (text ("pianoRoll.duplicate") == "Ctrl+B/Q");
    CHECK (text ("pianoRoll.muteNotes") == "Alt+M / Shift+Alt+M");
    CHECK (text ("pianoRoll.portamento") == "Ctrl+P/D");
    CHECK (text ("pianoRoll.transposeUp") == "Shift+Up/Down/Left/Right");
    CHECK (text ("pianoRoll.octaveUp") == "Ctrl+Up/Down");
    CHECK (text ("playlist.selectAll") == "Ctrl+A/C/X/V/B");
    // macOS: FL for Mac's keys (Cmd for Ctrl, Opt for Alt; core/ModifierMap.h, the editors' flmods) in Apple's style (issue #393)
    CHECK (text ("view.typingPiano", Os::mac) == "\xe2\x8c\x98T");                                                   // ⌘T
    CHECK (text ("pianoRoll.octaveUp", Os::mac) == "\xe2\x8c\x98\xe2\x86\x91/\xe2\x86\x93");                          // ⌘↑/↓
    CHECK (text ("pianoRoll.muteNotes", Os::mac) == "\xe2\x8c\xa5M / \xe2\x8c\xa5\xe2\x87\xa7M");                     // ⌥M / ⌥⇧M
    CHECK (text ("pianoRoll.transposeUp", Os::mac) == "\xe2\x87\xa7\xe2\x86\x91/\xe2\x86\x93/\xe2\x86\x90/\xe2\x86\x92"); // ⇧↑/↓/←/→

    // FL's editor keys (REA 167j): Shift+Up/Down a semitone, Ctrl+Up/Down an octave, Shift+Left/Right a grid step; the
    // plain arrows are actions of their own since round 190tb (FL scrolls with them; core/ArrowKeys.h)
    CHECK (map.find ({ up, shift }, Context::pianoRoll, false) == "pianoRoll.transposeUp");
    CHECK (map.find ({ down, shift }, Context::pianoRoll, false) == "pianoRoll.transposeDown");
    CHECK (map.find ({ up, ctrl }, Context::pianoRoll, false) == "pianoRoll.octaveUp");
    CHECK (map.find ({ down, ctrl }, Context::pianoRoll, false) == "pianoRoll.octaveDown");
    CHECK (map.find ({ left, shift }, Context::pianoRoll, false) == "pianoRoll.shiftLeft");
    CHECK (map.find ({ right, shift }, Context::pianoRoll, false) == "pianoRoll.shiftRight");
    CHECK (map.find ({ right, none }, Context::pianoRoll, true) == "pianoRoll.arrowRight");
    CHECK (map.find ({ 'M', alt }, Context::pianoRoll, false) == "pianoRoll.muteNotes");
    CHECK (map.find ({ 'M', shift | alt }, Context::pianoRoll, false) == "pianoRoll.unmuteNotes");
    CHECK (map.find ({ 'B', ctrl }, Context::playlist, false) == "playlist.duplicate");
    CHECK (map.find ({ 'B', ctrl | alt }, Context::playlist, false) == "playlist.duplicateLinked");
    // FL 2026 (REA 168t2, measured): Ctrl+T toggles the typing keyboard, except with the Playlist (Add auto marker) or the
    // Piano roll (its pattern marker) focused; the sheet says so
    CHECK (map.find ({ 'T', ctrl }, Context::playlist, false) == "playlist.markerAuto");
    CHECK (map.find ({ 'T', ctrl }, Context::pianoRoll, false) == "pianoRoll.markerAuto");
    for (const auto c : { Context::global, Context::channelRack, Context::mixer, Context::browser })
        CHECK (map.find ({ 'T', ctrl }, c, false) == "view.typingPiano");
    const auto& rows = sheet::rows();
    const auto typing = std::find_if (rows.begin(), rows.end(), [] (const sheet::Row& r) { return ! r.actions.empty() && r.actions.front() == "view.typingPiano"; });
    CHECK (typing != rows.end() && std::string (sheet::description (*typing, map)).find ("time marker") != std::string::npos);
}

TEST (keysheet190sj_remapped_keys_show_and_manage_lists_them)
{
    using namespace lynx::keys;
    KeyMap map;
    // Manage shortcuts lists every action: the octave is one now (the issue: no entry for it)
    CHECK (findAction ("pianoRoll.octaveUp") != nullptr && findAction ("pianoRoll.octaveDown") != nullptr);
    map.setChords ("pianoRoll.octaveUp", { Chord { up, (std::uint8_t) (alt | shift) } });
    CHECK (map.find ({ up, ctrl }, Context::pianoRoll, false).empty());
    CHECK (map.find ({ up, alt | shift }, Context::pianoRoll, false) == "pianoRoll.octaveUp");
    CHECK (map.overridesJson().find ("pianoRoll.octaveUp") != std::string::npos);
    for (const auto& row : sheet::rows())
        if (! row.actions.empty() && row.actions.front() == "pianoRoll.octaveUp")
            CHECK (sheet::keysText (row, map, lynx::modmap::Os::windows) == "Shift+Alt+Up / Ctrl+Down");
    // the typing keyboard on another key: the sheet's note about the editors' Ctrl+T goes
    map.setChords ("view.typingPiano", { Chord { 'K', (std::uint8_t) (ctrl | shift) } });
    for (const auto& row : sheet::rows())
        if (! row.actions.empty() && row.actions.front() == "view.typingPiano")
            CHECK (std::string (sheet::description (row, map)) == "Typing keyboard to piano on/off");
    // FL's File keys (Pattern layout, round 190rs): the New project / open row is Save new version's
    map.resetToDefaults();
    map.setFlFileKeys (true);
    for (const auto& row : sheet::rows())
        if (! row.actions.empty() && row.actions.front() == "file.new")
        {
            CHECK (std::string (sheet::description (row, map)) == "Save new version / open");
            CHECK (sheet::keysText (row, map, lynx::modmap::Os::windows) == "Ctrl+N/O");
        }
}
