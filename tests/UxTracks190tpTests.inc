// Round 190tp (issues #365 and #366): a plain drag on a Playlist track header moves the track (LYNX extra), Alt+Up / Down
// move the selected tracks, and Ctrl+V takes files copied in the file manager (core/OsPaste.h).

#include "core/OsPaste.h"
#include "core/TrackMoveDrag.h"
#include "core/ExtrasDefaults.h"
#include "core/KeyMap.h"

TEST (uxtracks190tp_header_drag_rules)
{
    using namespace lynx;
    // a plain press moves only with the extra on; Alt always (round 190jf); Ctrl / Shift keep FL's selections; Simple: never
    CHECK (trackmovedrag::startsMove (false, false, false, true, false));
    CHECK (! trackmovedrag::startsMove (false, false, false, false, false));
    CHECK (trackmovedrag::startsMove (true, false, false, false, false));
    CHECK (trackmovedrag::startsMove (true, false, false, true, false));
    CHECK (! trackmovedrag::startsMove (false, true, false, true, false));
    CHECK (! trackmovedrag::startsMove (false, false, true, true, false));
    CHECK (! trackmovedrag::startsMove (true, true, false, true, false));
    CHECK (! trackmovedrag::startsMove (false, false, false, true, true));
    CHECK (! trackmovedrag::startsMove (true, false, false, true, true));
}

TEST (uxtracks190tp_extras_listed_and_on)
{
    using namespace lynx;
    for (const auto* id : { "playlist.dragMovesTracks", "editing.pasteOsFiles" })
    {
        CHECK (std::any_of (std::begin (extras::items), std::end (extras::items), [id] (const extras::Item& i) { return i.id == id; }));
        CHECK (extras::defaultOn (id) && ! extras::flExactOn (id) && ! extras::isVisual (id));
    }
    CHECK (trackmovedrag::plainDragMoves == extras::defaultOn ("playlist.dragMovesTracks"));
    CHECK (ospaste::enabled == extras::defaultOn ("editing.pasteOsFiles"));
}

TEST (uxtracks190tp_paste_source)
{
    using namespace lynx::ospaste;
    // files copied after LYNX's copy win; before it, LYNX's own clipboard; an empty LYNX clipboard takes the files
    CHECK (choose (true, true, true, true) == Source::systemFiles);
    CHECK (choose (true, true, true, false) == Source::lynx);
    CHECK (choose (true, true, false, false) == Source::systemFiles);
    CHECK (choose (true, false, false, true) == Source::lynx);
    CHECK (choose (false, true, false, true) == Source::lynx); // (the switch off: FL's Ctrl+V)
}

TEST (uxtracks190tp_uri_lists)
{
    using namespace lynx::ospaste;
    CHECK (pathOfFileUri ("file:///home/me/My%20loop.wav") == "/home/me/My loop.wav");
    CHECK (pathOfFileUri ("file://localhost/tmp/a.wav") == "/tmp/a.wav");
    CHECK (pathOfFileUri ("FILE:///tmp/b.wav") == "/tmp/b.wav");
    CHECK (pathOfFileUri ("file:///C:/Samples/Kick%2001.wav") == "C:/Samples/Kick 01.wav");
    CHECK (pathOfFileUri ("file:///tmp/%C3%A1gua.wav") == "/tmp/\xC3\xA1gua.wav"); // (UTF-8 bytes)
    CHECK (pathOfFileUri ("http://example.com/a.wav").empty());
    CHECK (pathOfFileUri ("file:///tmp/50%") == "/tmp/50%"); // (a lone % stays)

    // text/uri-list: CRLF lines, comments
    auto a = pathsOfText ("# copied\r\nfile:///tmp/a.wav\r\nfile:///tmp/b%20c.wav\r\n");
    CHECK (a.size() == 2 && a[0] == "/tmp/a.wav" && a[1] == "/tmp/b c.wav");
    // GNOME's x-special/gnome-copied-files ("copy" / "cut" first)
    auto g = pathsOfText ("copy\nfile:///tmp/a.wav\nfile:///tmp/b.wav");
    CHECK (g.size() == 2 && g[1] == "/tmp/b.wav");
    CHECK (pathsOfText ("cut\nfile:///tmp/a.wav").size() == 1);
    // plain paths (KDE's text, the Browser's "Copy the file path")
    auto p = pathsOfText ("/tmp/a.wav\n/tmp/b.wav\n");
    CHECK (p.size() == 2);
    auto w = pathsOfText ("C:\\Samples\\Kick.wav\r\n\\\\server\\share\\x.wav");
    CHECK (w.size() == 2 && w[0] == "C:\\Samples\\Kick.wav");
    // text that is not a file list stays text
    CHECK (pathsOfText ("hello world").empty());
    CHECK (pathsOfText ("/tmp/a.wav\nsome words").empty());
    CHECK (pathsOfText ("copy").empty());
    CHECK (pathsOfText ("").empty());
    CHECK (pathsOfText ("https://lynx-share.com/x.wav").empty());
}

TEST (uxtracks190tp_keys)
{
    using namespace lynx::keys;
    const KeyMap map;
    const auto chord = [] (int key, std::uint8_t mods) { return Chord { key, mods }; };
    // Alt+Up / Alt+Down move the selected Playlist tracks; FL's keys around them stay
    CHECK (map.find (chord (up, alt), Context::playlist, false) == "playlist.moveTrackUp");
    CHECK (map.find (chord (down, alt), Context::playlist, false) == "playlist.moveTrackDown");
    CHECK (map.find (chord (up, shift), Context::playlist, false) == "playlist.shiftUp");
    CHECK (map.find (chord (up, alt), Context::channelRack, false) == "rack.moveUp");
    CHECK (map.find (chord ('V', ctrl), Context::playlist, false) == "playlist.paste");
    CHECK (map.find (chord ('V', ctrl), Context::browser, false) == "browser.paste");
    // FL's Insert: slice the clip at the mouse; Import audio file... has no default key
    CHECK (map.find (chord (insert, none), Context::playlist, false) == "playlist.sliceAtMouse");
    CHECK (findAction ("file.importAudio") != nullptr && findAction ("file.importAudio")->defaults.empty());
}
