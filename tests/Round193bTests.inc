// Round 193b (0.1.36): the JUCE-free parts of the small interface issues of 26 December. The windows and the drawing run in
// --selftest "round193b" (src/Round193bCheck.inc).

#include "core/IoMarks.h"
#include "core/WindowTitle.h"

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

// --- #566: the version goes before the project's name
TEST (round193b_566_title_with_version)
{
    using namespace lynx::windowtitle;
    CHECK (compose ("", "0.1.36", false) == "LYNX SHARE");
    CHECK (compose ("My song", "0.1.36", false) == "LYNX SHARE - My song");
    CHECK (compose ("", "0.1.36", true) == "LYNX SHARE 0.1.36");
    CHECK (compose ("My song", "0.1.36", true) == "LYNX SHARE 0.1.36 - My song");
    CHECK (compose ("My song", "", true) == "LYNX SHARE - My song");
    CHECK (! versionShown); // (off by default)
}

// --- #557: one icon for a linked track and its insert, as FL links them (REA round 193b)
TEST (round193b_557_linking_shares_the_icon)
{
    using namespace lynx;
    const auto linked = [] (int trackIcon, int insertIcon) {
        auto song = Song::makeDefault();
        song.playlistTracks.resize (3);
        song.mixer.resize (6);
        song.playlistTracks[0].icon = trackIcon;
        song.mixer[3].icon = insertIcon;
        CHECK (trackmodes::linkToMixerTrack (song, 0, 3));
        return song;
    };
    auto song = linked (7, 0); // the track's icon goes to the insert
    CHECK (song.playlistTracks[0].icon == 7 && song.mixer[3].icon == 7);
    song = linked (0, 12); // a track without one takes the insert's
    CHECK (song.playlistTracks[0].icon == 12 && song.mixer[3].icon == 12);
    song = linked (7, 12); // both, and no name on either: the track's
    CHECK (song.playlistTracks[0].icon == 7 && song.mixer[3].icon == 7);
    // linked to another insert: the first one is reset, as its name and colour
    CHECK (trackmodes::linkToMixerTrack (song, 0, 4));
    CHECK (song.mixer[3].icon == 0 && song.mixer[4].icon == 7 && song.playlistTracks[0].icon == 7);
}

// Both have an icon: FL's rule (FUN_012f38f0), whatever the names are
TEST (round193b_557_both_have_an_icon_as_fl)
{
    using namespace lynx;
    for (const bool assigned : { false, true })
        for (const bool trackNamed : { false, true })
            for (const bool insertNamed : { false, true })
            {
                auto song = Song::makeDefault();
                song.playlistTracks.resize (3);
                song.mixer.resize (6);
                if (assigned) // (linked to another insert before)
                    CHECK (trackmodes::linkToMixerTrack (song, 0, 2));
                song.playlistTracks[0].name = trackNamed ? "Track name" : "";
                song.playlistTracks[0].icon = 7;
                if (insertNamed)
                    song.mixer[3].name = "Insert name";
                song.mixer[3].icon = 12;
                CHECK (trackmodes::linkToMixerTrack (song, 0, 3));
                const auto& t = song.playlistTracks[0];
                const auto& m = song.mixer[3];
                CHECK (t.icon == m.icon && t.name == m.name);
                CHECK (t.icon == (assigned && ! trackNamed ? 12 : 7));
                if (! assigned && insertNamed)
                    CHECK (t.name == "Insert name"); // (the name from the insert, the icon from the track)
            }
}

TEST (round193b_557_an_icon_follows_the_side_it_was_set_on)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    song.playlistTracks.resize (3);
    song.mixer.resize (6);
    CHECK (trackmodes::linkToMixerTrack (song, 1, 2));
    auto before = trackmodes::linkedNames (song);
    song.playlistTracks[1].icon = 9;
    CHECK (trackmodes::followLinkedNames (song, before) == 1);
    CHECK (song.mixer[2].icon == 9);
    before = trackmodes::linkedNames (song);
    song.mixer[2].icon = 4;
    trackmodes::followLinkedNames (song, before);
    CHECK (song.playlistTracks[1].icon == 4);
    // a rename moves no icon, and nothing changes twice
    before = trackmodes::linkedNames (song);
    song.playlistTracks[1].name = "Lead";
    trackmodes::followLinkedNames (song, before);
    CHECK (song.mixer[2].name == "Lead" && song.mixer[2].icon == 4 && song.playlistTracks[1].icon == 4);
    before = trackmodes::linkedNames (song);
    CHECK (trackmodes::followLinkedNames (song, before) == 0);
}

TEST (round193b_557_older_projects_lose_no_icon)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    song.playlistTracks.resize (4);
    song.mixer.resize (8);
    for (int t = 0; t < 3; ++t)
        CHECK (trackmodes::linkToMixerTrack (song, t, t + 1));
    song.playlistTracks[0].icon = 7; // only the track's: the insert gets it
    song.mixer[1].icon = 0;
    song.playlistTracks[1].icon = 0; // only the insert's: the track gets it
    song.mixer[2].icon = 12;
    song.playlistTracks[2].icon = 5; // two of the user's own: both stay
    song.mixer[3].icon = 6;
    song.playlistTracks[3].icon = 8; // no insert
    CHECK (trackmodes::fillLinkedIcons (song) == 2);
    CHECK (song.mixer[1].icon == 7 && song.playlistTracks[1].icon == 12);
    CHECK (song.playlistTracks[2].icon == 5 && song.mixer[3].icon == 6 && song.playlistTracks[3].icon == 8);
    CHECK (trackmodes::fillLinkedIcons (song) == 0);
}

// The switch "Link Playlist tracks to mixer tracks" switched on (again): a pair that is linked already and has two icons of the
// user's keeps both; a side without one gets the other's
TEST (round193b_557_linking_again_overwrites_no_icon)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    Clip p;
    p.pattern = 0;
    p.length = 384;
    song.playlist.push_back (p);
    autolink::setOn (song, true);
    const auto m = autolink::linkedInsertOf (song, 0);
    CHECK (m > 0 && m < (int) song.mixer.size());
    if (m <= 0 || m >= (int) song.mixer.size())
        return;
    song.playlistTracks[0].icon = 5;
    song.mixer[(std::size_t) m].icon = 6;
    autolink::setOn (song, false);
    autolink::setOn (song, true);
    CHECK (autolink::linkedInsertOf (song, 0) == m);
    CHECK (song.playlistTracks[0].icon == 5 && song.mixer[(std::size_t) m].icon == 6);
    song.mixer[(std::size_t) m].icon = 0;
    autolink::setOn (song, true);
    autolink::setOn (song, false);
    autolink::setOn (song, true);
    CHECK (song.mixer[(std::size_t) m].icon == 5);
}

// --- #559: what each line of a track's I/O column is marked as
TEST (round193b_559_marks)
{
    using namespace lynx::iomarks;
    CHECK (ofInput (-1) == Mark::nothing && ofInput (0) == Mark::input && ofInput (5) == Mark::input);
    CHECK (ofOutput (true) == Mark::output && ofOutput (false) == Mark::nothing);
    CHECK (ofSend (0.5f) == Mark::send && ofSend (0.0f) == Mark::sidechain);
}
