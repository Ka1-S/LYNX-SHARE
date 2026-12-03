// Round 190uk (issue #378): the keys each system keeps (core/OsKeys.h) and the key map's defaults per platform. The app check
// (--selftest "round190uk") presses them through the main window and checks macOS's key monitor.

namespace
{
using lynx::oskeys::Desktop;
using lynx::oskeys::Platform;
using Os190uk = lynx::modmap::Os;

const Platform platforms190uk[] = { { Os190uk::windows, Desktop::none }, { Os190uk::mac, Desktop::none }, { Os190uk::linuxOs, Desktop::other },
                                    { Os190uk::linuxOs, Desktop::gnome }, { Os190uk::linuxOs, Desktop::kde } };

bool has190uk (const lynx::keys::KeyMap& m, const char* id, lynx::keys::Chord c)
{
    const auto& list = m.chordsFor (id);
    return std::find (list.begin(), list.end(), c) != list.end();
}
} // namespace

TEST (oskeys190uk_no_default_key_is_one_the_platform_keeps)
{
    using namespace lynx;
    for (const auto& p : platforms190uk)
    {
        const keys::KeyMap m (p);
        CHECK (m.platform() == p);
        CHECK (m.conflicts().empty());
        for (const auto& a : keys::actions())
            for (const auto& c : m.chordsFor (a.id))
            {
                const auto* r = oskeys::reservedChord (c, p);
                CHECK (r == nullptr || r->flKeeps || (r->lynxAction != nullptr && std::string (r->lynxAction) == a.id));
            }
        // FL's Alt+F4 ("Close FL Studio") is File › Exit on every platform (Opt+F4 on a Mac, as FL for Mac)
        CHECK ((has190uk (m, "file.exit", { keys::f4, keys::alt })));
        // the keys nobody keeps stay FL's
        CHECK ((has190uk (m, "transport.playStop", { keys::space }) && has190uk (m, "file.save", { 'S', keys::ctrl }) && has190uk (m, "panel.mixer", { keys::f9 })));
    }
}

TEST (oskeys190uk_fl_reference_windows_and_plain_linux_keep_fl_defaults)
{
    using namespace lynx;
    for (const auto& p : { Platform::flReference(), Platform { Os190uk::windows, Desktop::none }, Platform { Os190uk::linuxOs, Desktop::other } })
    {
        const keys::KeyMap m (p);
        for (const auto& a : keys::actions())
            CHECK (m.chordsFor (a.id) == a.defaults);
    }
    // the unit tests' key map is FL's reference (the app sets the platform it runs on)
    CHECK (oskeys::keymapPlatform() == Platform::flReference());
    CHECK (keys::KeyMap().platform() == Platform::flReference());
}

TEST (oskeys190uk_macos_keys_fl_for_mac_first)
{
    using namespace lynx::keys;
    const KeyMap m (Platform { Os190uk::mac, Desktop::none });
    // FL manual, Shortcuts: "Ctrl+Q/Cmd+Opt+Q Quick quantize"
    CHECK ((has190uk (m, "pianoRoll.quickQuantize", { 'Q', (std::uint8_t) (ctrl | alt) }) && ! has190uk (m, "pianoRoll.quickQuantize", { 'Q', ctrl })));
    CHECK ((has190uk (m, "playlist.quantizeStarts", { 'Q', (std::uint8_t) (ctrl | alt) })));
    // no FL for Mac key: Shift added where free
    CHECK ((m.chordsFor ("tools.stopSound") == std::vector<Chord> { { 'H', (std::uint8_t) (ctrl | shift) } }));
    CHECK ((m.chordsFor ("transport.pause") == std::vector<Chord> { { space, (std::uint8_t) (ctrl | shift) } }));
    CHECK ((m.chordsFor ("edit.history") == std::vector<Chord> { { 'H', (std::uint8_t) (ctrl | shift | alt) } }));
    CHECK ((m.chordsFor ("file.exportMaster") == std::vector<Chord> { { 'M', (std::uint8_t) (ctrl | shift | alt) } }));
    // Shift+Cmd+M is FL's Export MIDI: Metronome and the Piano roll's Import MIDI have no key
    CHECK (m.chordsFor ("transport.metronome").empty() && m.chordsFor ("pianoRoll.importMidi").empty());
    CHECK ((has190uk (m, "file.exportMidi", { 'M', (std::uint8_t) (ctrl | shift) }) && has190uk (m, "pianoRoll.exportMidi", { 'M', (std::uint8_t) (ctrl | shift) })));
    // Cmd+, is the app's Settings (LYNX's own key for it), F11 stays FL for Mac's Project info
    CHECK ((has190uk (m, "view.settings", { ',', ctrl }) && has190uk (m, "view.projectInfo", { f11 })));
    // the reserved keys run nothing
    for (const auto c : { Chord { 'Q', ctrl }, Chord { 'H', ctrl }, Chord { 'M', ctrl }, Chord { space, ctrl }, Chord { 'H', (std::uint8_t) (ctrl | alt) },
                          Chord { 'M', (std::uint8_t) (ctrl | alt) }, Chord { 'W', ctrl } })
        for (const auto ctx : { Context::global, Context::pianoRoll, Context::playlist, Context::channelRack, Context::mixer, Context::browser })
            CHECK (m.find (c, ctx, false).empty());
}

TEST (oskeys190uk_linux_desktops)
{
    using namespace lynx::keys;
    using lynx::oskeys::desktopOf;
    CHECK (desktopOf ("GNOME") == Desktop::gnome && desktopOf ("ubuntu:GNOME") == Desktop::gnome && desktopOf ("Budgie:GNOME") == Desktop::gnome);
    CHECK (desktopOf ("X-Cinnamon") == Desktop::gnome && desktopOf ("XFCE") == Desktop::gnome && desktopOf ("MATE") == Desktop::gnome);
    CHECK (desktopOf ("KDE") == Desktop::kde && desktopOf ("kde") == Desktop::kde);
    CHECK (desktopOf ("") == Desktop::other && desktopOf ("sway") == Desktop::other && desktopOf ("GNOMEISH") == Desktop::other);
    const KeyMap gnome (Platform { Os190uk::linuxOs, Desktop::gnome }), kde (Platform { Os190uk::linuxOs, Desktop::kde });
    // mutter: Alt+F7 move, Alt+F8 resize; gnome-shell: Ctrl+Shift+Alt+R screen recording
    CHECK ((gnome.chordsFor ("panel.browser") == std::vector<Chord> { { f8, (std::uint8_t) (alt | shift) } }));
    CHECK ((gnome.chordsFor ("view.touchKeyboard") == std::vector<Chord> { { f7, (std::uint8_t) (alt | shift) } }));
    CHECK (gnome.chordsFor ("record.captureMidi").empty());
    CHECK ((has190uk (gnome, "pattern.nextEmptyNoName", { f4, ctrl }))); // (Plasma's only)
    // KWin: Ctrl+F1..F4 desktops, Ctrl+F12 show desktop; Ctrl+Alt+L locks the screen
    CHECK ((kde.chordsFor ("pattern.nextEmptyNoName") == std::vector<Chord> { { f4, (std::uint8_t) (ctrl | shift) } }));
    CHECK ((kde.chordsFor ("view.closeUnfocusedWindows") == std::vector<Chord> { { f12, (std::uint8_t) (ctrl | shift) } }));
    CHECK ((kde.chordsFor ("view.detailToggle") == std::vector<Chord> { { 'L', (std::uint8_t) (ctrl | shift | alt) } }));
    CHECK ((has190uk (kde, "panel.browser", { f8, alt }))); // (GNOME's only)
}

TEST (oskeys190uk_reserved_table_and_names)
{
    using namespace lynx;
    using oskeys::Raw;
    const Platform mac { Os190uk::mac, Desktop::none }, win { Os190uk::windows, Desktop::none };
    const auto* quit = oskeys::reserved (Raw { 'Q', false, false, false, true, false }, mac);
    CHECK (quit != nullptr && quit->job == oskeys::Job::quit);
    CHECK ((oskeys::reserved (Raw { 'F', false, true, false, true, false }, mac)->job == oskeys::Job::fullScreen));     // ⌃⌘F
    CHECK ((oskeys::reserved (Raw { 'F', false, false, false, false, true }, mac)->job == oskeys::Job::fullScreen));    // Fn+F
    CHECK ((oskeys::reserved (Raw { keys::f5, false, false, false, false, true }, mac) == nullptr)); // (macOS's Fn with an F-key)
    CHECK ((oskeys::reserved (Raw { 'Q', false, false, false, true, false }, win) == nullptr));
    CHECK ((oskeys::reserved (Raw { keys::space, false, false, true, false, false }, win)->job == oskeys::Job::system)); // Alt+Space
    CHECK ((oskeys::reservedChord ({ keys::f4, keys::alt }, win)->lynxAction == std::string ("file.exit")));
    // FL's Ctrl is ⌘ on a Mac (FL for Mac's rule): Ctrl+Q there is ⌘Q
    CHECK ((oskeys::rawOf ({ 'Q', keys::ctrl }, Os190uk::mac) == (Raw { 'Q', false, false, false, true, false })));
    CHECK ((oskeys::rawOf ({ 'Q', keys::ctrl }, Os190uk::windows) == (Raw { 'Q', false, true, false, false, false })));
    CHECK ((oskeys::chordOf (Raw { 'F', false, true, false, true, false }, Os190uk::mac).isValid() == false)); // (⌃: no key-map chord)
    CHECK ((oskeys::chordOf (Raw { 'H', true, false, false, true, false }, Os190uk::mac) == (keys::Chord { 'H', (std::uint8_t) (keys::ctrl | keys::shift) })));
    CHECK ((oskeys::rawText (Raw { 'H', false, false, true, true, false }, Os190uk::mac) == "\xe2\x8c\xa5\xe2\x8c\x98H")); // ⌥⌘H
    CHECK ((oskeys::rawText (Raw { keys::del, false, true, true, false, false }, Os190uk::windows) == "Ctrl+Alt+Delete"));
    // every name has a translation key (the Shortcut manager's warning shows it)
    for (const auto& p : platforms190uk)
        for (const auto& r : oskeys::reservedKeys (p))
            CHECK (r.what != nullptr && std::string (r.what).size() > 2);
}

TEST (oskeys190uk_keys_json_migration)
{
    using namespace lynx::keys;
    const Platform mac { Os190uk::mac, Desktop::none };
    // an older LYNX's file (no "$keymap"; an early one wrote every action): FL's defaults where macOS's moved are moved
    KeyMap old (mac);
    std::vector<std::string> errors;
    CHECK ((old.loadJson ("{\"pianoRoll.quickQuantize\": [\"Ctrl+Q\"], \"tools.stopSound\": \"Ctrl+H\", \"transport.metronome\": [\"Ctrl+M\"], "
                         "\"transport.playStop\": [\"Space\"], \"pattern.next\": [\"Ctrl+Shift+F9\"]}",
                         &errors)));
    CHECK (errors.empty());
    CHECK (old.isDefault ("pianoRoll.quickQuantize") && old.isDefault ("tools.stopSound") && old.isDefault ("transport.metronome"));
    CHECK ((has190uk (old, "pianoRoll.quickQuantize", { 'Q', (std::uint8_t) (ctrl | alt) })));
    CHECK ((old.chordsFor ("pattern.next") == std::vector<Chord> { { f9, (std::uint8_t) (ctrl | shift) } })); // the user's own
    const auto json = old.overridesJson();
    CHECK ((json == "{\n  \"$keymap\": \"2\",\n  \"pattern.next\": [\"Ctrl+Shift+F9\"]\n}\n"));
    KeyMap back (mac);
    CHECK (back.loadJson (json, &errors) && errors.empty() && back.toJson() == old.toJson());
    // this version's file: Cmd+Q given back to Quick quantize is the user's choice, kept (and the user's key wins for it)
    KeyMap mine (mac);
    CHECK ((mine.loadJson ("{\"$keymap\": \"2\", \"pianoRoll.quickQuantize\": [\"Ctrl+Q\"]}")));
    CHECK ((mine.chordsFor ("pianoRoll.quickQuantize") == std::vector<Chord> { { 'Q', ctrl } } && mine.userBinds ({ 'Q', ctrl })));
    CHECK ((! mine.userBinds ({ 'Q', (std::uint8_t) (ctrl | alt) }) && ! KeyMap (mac).userBinds ({ 'H', (std::uint8_t) (ctrl | shift) })));
    // on Windows the same old file changes nothing (FL's defaults are Windows')
    KeyMap win (Platform { Os190uk::windows, Desktop::none });
    CHECK ((win.loadJson ("{\"pianoRoll.quickQuantize\": [\"Ctrl+Q\"]}") && has190uk (win, "pianoRoll.quickQuantize", { 'Q', ctrl })));
    // a key moved here that the user already uses for another action stays his; the moved default goes without it
    KeyMap taken (mac);
    taken.setChords ("transport.metronome", { { 'H', (std::uint8_t) (ctrl | shift) } });
    CHECK (taken.chordsFor ("tools.stopSound").empty() && taken.isDefault ("tools.stopSound"));
    CHECK ((taken.find ({ 'H', (std::uint8_t) (ctrl | shift) }, Context::global, false) == "transport.metronome"));
    taken.setChords ("transport.metronome", {});
    CHECK ((taken.chordsFor ("tools.stopSound") == std::vector<Chord> { { 'H', (std::uint8_t) (ctrl | shift) } })); // free again
    taken.resetToDefaults();
    CHECK ((taken.chordsFor ("tools.stopSound") == std::vector<Chord> { { 'H', (std::uint8_t) (ctrl | shift) } }));
}
