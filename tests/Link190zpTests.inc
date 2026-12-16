// Round 190zp sub-round B (audit C-liveArrangement:4.5:611380): Live 12's Link Tracks (core/LinkTracks.h): link / unlink,
// the numbers kept small, the shared time selection and the clips an edit of a linked clip also edits. The .lynx field's
// round trip is in tests/CrossClipboardTests.cpp (trackLinks190zp, it needs ProjectFile); --round190zpbtest checks the UI.

#include "core/LinkTracks.h"
#include "core/BrowserLabels.h" // (1ef910)

namespace link190zp
{
inline lynx::Song songWithClips()
{
    lynx::Song song;
    song.playlistTracks.resize (6);
    song.playlist.clear();
    const auto add = [&song] (int track, std::int64_t start, std::int64_t length) {
        lynx::Clip c;
        c.track = track;
        c.start = start;
        c.length = length;
        song.playlist.push_back (c);
    };
    add (0, 0, 384);   // 0
    add (1, 0, 384);   // 1: twin of 0 once 0-1 are linked
    add (1, 384, 384); // 2: no twin (nothing on 0 there)
    add (2, 0, 384);   // 3: same place, but track 2 is not linked
    add (1, 0, 192);   // 4: same start, other end: no twin
    return song;
}
} // namespace link190zp

TEST (link190zp_link_and_unlink_keep_small_numbers)
{
    using namespace lynx;
    Song song;
    song.playlistTracks.resize (6);
    CHECK (! linktracks::canLink ({ 2 }));
    CHECK (! linktracks::canLink ({ 2, 2 }));
    CHECK (linktracks::canLink ({ 2, 3 }));
    CHECK (! linktracks::anyLinked (song));
    linktracks::link (song, { 1, 3 });
    CHECK ((linktracks::groupOf (song, 1)) == (1));
    CHECK ((linktracks::groupOf (song, 3)) == (1));
    CHECK ((linktracks::linkedTracks (song, 3)) == (std::vector<int> { 1, 3 }));
    CHECK ((linktracks::linkedTracks (song, 2)) == (std::vector<int> { 2 }));
    CHECK (linktracks::isLinked (song, 1) && ! linktracks::isLinked (song, 2));
    linktracks::link (song, { 4, 5 });
    CHECK ((linktracks::groupOf (song, 4)) == (2));
    // linking 3 with 5 takes them out of their links: 1 and 4 are left alone, so those links dissolve
    linktracks::link (song, { 3, 5 });
    CHECK ((linktracks::groupOf (song, 1)) == (0));
    CHECK ((linktracks::groupOf (song, 4)) == (0));
    CHECK ((linktracks::groupOf (song, 3)) == (1));
    CHECK ((linktracks::groupOf (song, 5)) == (1));
    CHECK (linktracks::canUnlink (song, { 0, 3 }));
    CHECK (! linktracks::canUnlink (song, { 0, 1 }));
    linktracks::unlink (song, { 5 });
    CHECK (! linktracks::anyLinked (song)); // 3 was left alone: no link with one track
    // a deleted track leaves a link of one: dissolved by normalise
    linktracks::link (song, { 0, 1 });
    song.playlistTracks.erase (song.playlistTracks.begin());
    linktracks::normalise (song);
    CHECK (! linktracks::anyLinked (song));
}

TEST (link190zp_time_selection_covers_the_linked_tracks)
{
    using namespace lynx;
    Song song;
    song.playlistTracks.resize (6);
    linktracks::link (song, { 0, 1 });
    linktracks::link (song, { 3, 5 });
    CHECK ((linktracks::withLinkedTracks (song, { 0 })) == (std::vector<int> { 0, 1 }));
    CHECK ((linktracks::withLinkedTracks (song, { 2 })) == (std::vector<int> { 2 }));
    CHECK ((linktracks::withLinkedTracks (song, { 1, 2, 3 })) == (std::vector<int> { 0, 1, 2, 3, 5 }));
}

TEST (link190zp_edits_reach_the_clips_with_the_same_start_and_end)
{
    using namespace lynx;
    auto song = link190zp::songWithClips();
    CHECK (linktracks::twinClips (song, 0).empty()); // not linked yet
    CHECK ((linktracks::linkedSelection (song, { 0 })) == (std::vector<int> { 0 }));
    linktracks::link (song, { 0, 1 });
    CHECK ((linktracks::twinClips (song, 0)) == (std::vector<int> { 1 }));
    CHECK ((linktracks::twinClips (song, 1)) == (std::vector<int> { 0 }));
    CHECK (linktracks::twinClips (song, 2).empty());
    CHECK (linktracks::twinClips (song, 4).empty());
    CHECK ((linktracks::withTwins (song, 1)) == (std::vector<int> { 0, 1 }));
    // a click or a box selects the twins too; taking a clip out with its twins stays out
    CHECK ((linktracks::linkedSelection (song, { 0 })) == (std::vector<int> { 0, 1 }));
    CHECK ((linktracks::linkedSelection (song, { 1, 2 })) == (std::vector<int> { 0, 1, 2 }));
    CHECK ((linktracks::linkedSelection (song, { 2, 3 })) == (std::vector<int> { 2, 3 }));
    CHECK ((linktracks::linkedSelection (song, {})) == (std::vector<int> {}));
}

// A Live 12 set's tracks with the same LinkedTrackGroupId >= 0 open linked; -1 (every set saved so far) stays unlinked
TEST (link190zp_als_linked_track_group_ids_open_linked)
{
    using namespace lynx;
    auto set = als190ug::envelopeSet();
    const auto from = set.find ("<MidiTrack Id=\"10\">");
    const auto to = set.find ("</MidiTrack>", from) + std::string ("</MidiTrack>").size();
    CHECK (from != std::string::npos && to > from);
    auto track = set.substr (from, to - from);
    const auto linkedAs = [&track] (const std::string& id, const std::string& group) {
        auto t = track;
        t.replace (0, std::string ("<MidiTrack Id=\"10\">").size(), "<MidiTrack Id=\"" + id + "\">" + als175a::v ("LinkedTrackGroupId", group));
        return t;
    };
    auto linkedSet = set;
    linkedSet.replace (from, to - from, linkedAs ("10", "0") + linkedAs ("11", "0") + linkedAs ("12", "-1"));
    const auto song = als190ug::load (linkedSet);
    CHECK (song.has_value());
    if (song)
    {
        CHECK (song->playlistTracks.size() >= 3);
        CHECK (linktracks::isLinked (*song, 0) && linktracks::isLinked (*song, 1) && ! linktracks::isLinked (*song, 2));
        CHECK ((linktracks::linkedTracks (*song, 0)) == (std::vector<int> { 0, 1 }));
    }
    const auto plain = als190ug::load (set);
    CHECK (plain.has_value() && ! linktracks::anyLinked (*plain));
}

// Round 190zp-B (K-consistency ea7f32 / K-platformConventions b715f1): Live's keys have one chord table; every chord maps back
// to its command, and the menu captions follow the display OS's key names (Ctrl+Alt+O / ⌥⌘O; Live's "Del")
TEST (link190zp_live_key_captions_come_from_the_chord_table)
{
    using namespace lynx;
    using Style = layoutstyle::Style;
    for (int c = 1; c <= (int) livekeys::Command::overview; ++c)
    {
        const auto command = (livekeys::Command) c;
        CHECK ((livekeys::commandFor (livekeys::chordOf (command), Style::clipLaunch)) == (command));
        CHECK (livekeys::menuKey (command, Style::pattern).empty());
    }
    {
        const KeyNamesAs190zp windows;
        CHECK ((livekeys::menuKey (livekeys::Command::overview, Style::clipLaunch)) == (std::string ("\tCtrl+Alt+O")));
        CHECK ((sessionkeys::menuKey (sessionkeys::Command::gridDeleteTrack, Style::clipLaunch)) == (std::string ("\tDel")));
        CHECK ((sessionkeys::caption ({ 'X', keys::ctrl })) == (std::string ("\tCtrl+X")));
    }
    {
        const KeyNamesAs190zp mac (modmap::Os::mac);
        CHECK ((livekeys::menuKey (livekeys::Command::overview, Style::clipLaunch)) == (std::string ("\t\xe2\x8c\xa5\xe2\x8c\x98O")));
        CHECK (sessionkeys::caption ({ 'X', keys::ctrl }).find ("Ctrl") == std::string::npos);
    }
}

// Round 190zp-B (C-sessionMixer 287434): Live's Split Stereo Pan Mode. 50L / 50R is the input as it is (bit for bit the
// unity matrix), a side at the centre goes to both outputs at -3 dB, and a track without it keeps FL's law untouched.
TEST (link190zp_split_stereo_pan_matrix)
{
    using namespace lynx;
    const auto unity = splitPanMatrix (-1.0f, 1.0f);
    CHECK (unity.ll == 1.0f && unity.lr == 0.0f && unity.rl == 0.0f && unity.rr == 1.0f);
    const auto centre = splitPanMatrix (0.0f, 0.0f);
    CHECK (std::abs (centre.ll - 0.70710677f) < 1e-6f && std::abs (centre.lr - 0.70710677f) < 1e-6f && std::abs (centre.rr - 0.70710677f) < 1e-6f);
    const auto swapped = splitPanMatrix (1.0f, -1.0f);
    CHECK (swapped.ll == 0.0f && swapped.lr == 1.0f && swapped.rl == 1.0f && swapped.rr == 0.0f);

    MixerTrack plain;
    const auto before = mixerMatrix (plain, unityFader, 0.3f, false, 0.0f);
    auto split = plain;
    split.splitPan = true;
    const auto atUnity = mixerMatrix (split, unityFader, 0.3f, false, 0.0f); // (the pan knob rests in split mode)
    CHECK (atUnity.ll == 1.0f && atUnity.rr == 1.0f && atUnity.lr == 0.0f && atUnity.rl == 0.0f);
    CHECK (! (before == atUnity));
    split.panLeft = -0.5f;
    const auto moved = mixerMatrix (split, 0.4f, 0.0f, false, 0.0f);
    const auto ref = mixerMatrix (plain, 0.4f, 0.0f, false, 0.0f); // (the same fader gain)
    CHECK (moved.rr > 0.0f && std::abs (moved.rr - ref.rr) < 1e-6f && moved.lr > 0.0f && moved.ll > moved.lr);
}

// A Live 12 set's PanMode 1 opens in Split Stereo Pan Mode with its two values; PanMode 0 (every set saved so far) as before
TEST (link190zp_als_split_stereo_pan)
{
    using namespace lynx;
    auto set = als190ug::envelopeSet();
    const auto at = set.find ("<Mixer><Volume>");
    CHECK (at != std::string::npos);
    auto split = set;
    split.insert (at + std::string ("<Mixer>").size(), als175a::v ("PanMode", "1") + "<SplitStereoPanL><Manual Value=\"-0.5\" /></SplitStereoPanL>"
                                                       + "<SplitStereoPanR><Manual Value=\"0.25\" /></SplitStereoPanR>");
    const auto song = als190ug::load (split);
    CHECK (song.has_value());
    if (song)
    {
        const auto found = std::find_if (song->mixer.begin(), song->mixer.end(), [] (const MixerTrack& m) { return m.splitPan; });
        CHECK (found != song->mixer.end());
        if (found != song->mixer.end())
            CHECK (found->panLeft == -0.5f && found->panRight == 0.25f);
    }
    const auto plain = als190ug::load (set);
    CHECK (plain.has_value() && std::none_of (plain->mixer.begin(), plain->mixer.end(), [] (const MixerTrack& m) { return m.splitPan; }));
}

// Round 190zp-B (C-browser 1ef910): Live's user labels (saved searches) and content columns, kept in the profile's
// browser-live.txt: the text round-trips (tabs and backslashes in a search too), a new label is named after its search
TEST (link190zp_browser_labels_round_trip)
{
    using namespace lynx::browserlabels;
    State s;
    CHECK (s.columns.extensions && ! s.columns.any()); // (Live: Show File Extensions on, no extra column)
    s.columns.size = s.columns.place = true;
    s.labels.push_back ({ "kick", "kick", 10, "", 0 });
    s.labels.push_back ({ "odd\tname", "a\\b\nc", 13, "/home/u/My Samples", 3 });
    const auto back = fromText (toText (s));
    CHECK (back == s);
    CHECK ((fromText ("")) == (State {}));
    CHECK (fromText ("label\t\tquery\t1\t\t0\n").labels.empty()); // (a label without a name is skipped)
    CHECK ((newName (s.labels, "kick")) == (std::string ("kick 2")));
    CHECK ((newName (s.labels, "")) == (std::string ("Label")));
    CHECK ((newName (s.labels, "snare")) == (std::string ("snare")));
    CHECK ((sizeText (831000)) == (std::string ("812 KB")));
    CHECK ((sizeText (4400000)) == (std::string ("4.2 MB")));
    CHECK (sizeText (-1).empty());
}
