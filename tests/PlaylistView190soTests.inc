// Round 190so (0.1.33 block A3, the Playlist view group): pinned tracks (#293), the Master and return rows (#294,
// kainproctor 11-25), wide track meters (#295), the jump to marker N (#312). Core logic only (core/PinnedTracks.h,
// core/MixerRows.h, core/MarkerJump.h); the route --playlistview190soshot and --selftest "playlistview190so" check the UI.

#include "core/MarkerJump.h"
#include "core/MixerRows.h"
#include "core/PinnedTracks.h"
#include "core/ClipOps.h"
#include "core/ExtrasDefaults.h"
#include "core/KeyMap.h"
#include "core/ViewExtras.h"

namespace playlistview190so
{
inline lynx::Song songWithTracks (int count)
{
    lynx::Song song;
    song.playlistTracks.resize ((std::size_t) count);
    return song;
}
} // namespace playlistview190so

TEST (playlistview190so_pinned_rows_come_first_in_their_own_order)
{
    using namespace lynx;
    const auto was = pinned::enabled;
    pinned::enabled = true;
    auto song = playlistview190so::songWithTracks (8);
    auto p = cliplanes::project (song, 8, false);
    CHECK ((pinned::pinFirst (song, p)) == (0)); // nothing pinned: the order stays
    for (int t = 0; t < 8; ++t)
        CHECK ((p.trackAt (t)) == (t));

    song.playlistTracks[5].pinned = true;
    song.playlistTracks[2].pinned = true;
    p = cliplanes::project (song, 8, false);
    CHECK ((pinned::pinFirst (song, p)) == (2));
    CHECK ((p.trackAt (0)) == (2));
    CHECK ((p.trackAt (1)) == (5));
    CHECK ((p.trackAt (2)) == (0));
    CHECK ((p.trackAt (3)) == (1));
    CHECK ((p.trackAt (4)) == (3));
    CHECK ((p.trackAt (7)) == (7));
    for (int t = 0; t < 8; ++t) // (rowOf follows the new order)
        CHECK ((p.trackAt (p.row (t))) == (t));
    CHECK ((pinned::pinnedCount (song)) == (2));

    // the extra switched off: the pins stay in the song, the rows are FL's order
    pinned::enabled = false;
    p = cliplanes::project (song, 8, false);
    CHECK ((pinned::pinFirst (song, p)) == (0));
    CHECK ((p.trackAt (0)) == (0));
    pinned::enabled = was;
}

TEST (playlistview190so_a_pinned_track_takes_its_automation_lanes_and_a_group_header_its_tracks)
{
    using namespace lynx;
    const auto was = pinned::enabled;
    pinned::enabled = true;
    // tracks 0..5; track 4 holds only automation clips of a control that belongs to track 1 (a lane under 1 with clip lanes on)
    auto song = playlistview190so::songWithTracks (6);
    song.playlistTracks[1].pinned = true;
    cliplanes::Projection p;
    p.order = { 0, 1, 4, 2, 3, 5 };
    p.rowOf = { 0, 1, 3, 4, 2, 5 };
    p.owner = { -1, -1, -1, -1, 1, -1 };
    p.children = { 0, 1, 0, 0, 0, 0 };
    CHECK ((pinned::pinFirst (song, p)) == (2));
    CHECK ((p.trackAt (0)) == (1));
    CHECK ((p.trackAt (1)) == (4)); // its lane right under it, inside the band
    CHECK ((p.trackAt (2)) == (0));

    // a group: header 2, grouped 3 and 4; 5 ungrouped
    auto grouped = playlistview190so::songWithTracks (6);
    grouped.playlistTracks[3].grouped = true;
    grouped.playlistTracks[4].grouped = true;
    const auto targets = pinned::pinTargets (grouped, 2);
    CHECK (((int) targets.size()) == (3));
    CHECK (targets == std::vector<int> ({ 2, 3, 4 }));
    CHECK (pinned::pinTargets (grouped, 3) == std::vector<int> ({ 3 })); // a member alone
    CHECK (pinned::pinTargets (grouped, 5) == std::vector<int> ({ 5 }));
    pinned::enabled = was;
}

TEST (playlistview190so_the_band_never_takes_the_whole_view)
{
    using namespace lynx;
    CHECK ((pinned::bandHeight (60, 600)) == (60));
    CHECK ((pinned::bandHeight (900, 600)) == (240)); // 40 % at most: the band scrolls inside beyond that
    CHECK ((pinned::bandHeight (0, 600)) == (0));
    CHECK (pinned::bandHeight (100, 30) <= 12);
}

TEST (playlistview190so_returns_are_live_returns_and_parallel_send_targets_not_group_buses)
{
    using namespace lynx;
    Song song;
    song.mixer.resize (7);
    // 1 -> 5 (a send, 1 still goes to the Master): 5 is a return
    song.mixer[1].sends.push_back ({ 5, 0.7f });
    // 2 and 3 reach the Master only through 4 (a group bus): 4 is not a return
    song.mixer[2].toMaster = false;
    song.mixer[2].sends.push_back ({ 4, 1.0f });
    song.mixer[3].toMaster = false;
    song.mixer[3].sends.push_back ({ 4, 1.0f });
    // 6: Live's return flag
    song.mixer[6].liveReturn = true;
    // a side-chain link (level 0) into 3 does not make it a return
    song.mixer[1].sends.push_back ({ 3, 0.0f });
    CHECK (mixerrows::isReturn (song, 5));
    CHECK (! mixerrows::isReturn (song, 4));
    CHECK (mixerrows::isReturn (song, 6));
    CHECK (! mixerrows::isReturn (song, 3));
    CHECK (! mixerrows::isReturn (song, 0)); // the Master is a row of its own
    CHECK (mixerrows::rows (song, true, true) == std::vector<int> ({ 5, 6, 0 })); // returns, then the Master last
    CHECK (mixerrows::rows (song, false, true) == std::vector<int> ({ 0 }));
    CHECK (mixerrows::rows (song, true, false) == std::vector<int> ({ 5, 6 }));
    // FL's Current track is never a return
    song.mixer[6].current = true;
    CHECK (! mixerrows::isReturn (song, 6));
    // off by default (it takes room from the clip tracks)
    CHECK (! mixerrows::shown);
    CHECK (! extras::defaultOn ("playlist.mixerRows"));
}

TEST (playlistview190so_wide_meter_scale_and_peak_text)
{
    using namespace lynx;
    CHECK (std::abs (widemeter::position (-60.0f)) < 1.0e-6f);
    CHECK (std::abs (widemeter::position (6.0f) - 1.0f) < 1.0e-6f);
    CHECK (std::abs (widemeter::position (-27.0f) - 0.5f) < 1.0e-6f);
    CHECK (widemeter::position (-INFINITY) == 0.0f);
    CHECK (widemeter::position (12.0f) == 1.0f);
    CHECK (widemeter::peakText (0.0f) == "-inf");
    CHECK (widemeter::peakText (1.0f) == "0.0");
    CHECK (widemeter::peakText (0.5f) == "-6.0");
    CHECK (widemeter::peakText (1.04f) == "+0.3");
    widemeter::PeakMax m;
    CHECK (m.take (0.5f));
    CHECK (! m.take (0.4f)); // only rises until a reset
    CHECK (m.gain == 0.5f);
    CHECK (! widemeter::on);
    CHECK (! extras::defaultOn ("playlist.wideMeters"));
}

TEST (playlistview190so_marker_numbers_count_the_arrangement_s_markers_in_time_order)
{
    using namespace lynx;
    std::vector<Marker> list (4);
    list[0].tick = 0;
    list[0].name = "Intro";
    list[1].tick = 384;
    list[1].numerator = 3; // a time signature change: listed on the ruler, counted too (what the user sees, left to right)
    list[2].tick = 768;
    list[3].tick = 1536;
    CHECK ((markerjump::indexOf (list, 1)) == (0));
    CHECK ((markerjump::indexOf (list, 3)) == (2));
    CHECK ((markerjump::indexOf (list, 4)) == (3));
    CHECK ((markerjump::indexOf (list, 5)) == (-1)); // no 5th marker: nothing happens
    CHECK ((markerjump::indexOf (list, 0)) == (-1));
    // the keys: plain 1-9 in the focused Playlist only with the extra on and the typing keyboard off (FL 2026: 1-5 zoom
    // with it off, 2/3/5/6... play notes with it on, 7/8/9 pitch / reverse the selected clips; live check 190so)
    CHECK (! markerjump::numberKeys);
    CHECK (! extras::defaultOn ("playlist.markerNumberKeys"));
    CHECK ((markerjump::numberOfKey ('1', false, false)) == (1));
    CHECK ((markerjump::numberOfKey ('9', false, false)) == (9));
    CHECK ((markerjump::numberOfKey ('0', false, false)) == (0));
    CHECK ((markerjump::numberOfKey ('A', false, false)) == (0));
    CHECK ((markerjump::numberOfKey ('3', true, false)) == (0)); // a modifier: not this key
    CHECK ((markerjump::numberOfKey ('3', false, true)) == (0)); // the typing keyboard is on: the key plays its note
}

TEST (playlistview190so_fl_playlist_digits_zoom_and_clip_keys)
{
    using namespace lynx;
    using namespace lynx::keys;
    KeyMap map;
    CHECK (map.conflicts().empty());
    const auto key = [] (int k, int mods = 0) { return Chord { k, (std::uint8_t) mods }; };
    // FL 2026 (live check 190so, typing keyboard off): 1-5 zoom as Shift+1-5 do; 6 nothing
    CHECK (map.find (key ('1'), Context::playlist, false) == "playlist.zoom1");
    CHECK (map.find (key ('1', shift), Context::playlist, false) == "playlist.zoom1");
    CHECK (map.find (key ('2'), Context::playlist, false) == "playlist.zoom2");
    CHECK (map.find (key ('3'), Context::playlist, false) == "playlist.zoom3");
    CHECK (map.find (key ('4'), Context::playlist, false) == "playlist.zoomAll");
    CHECK (map.find (key ('5'), Context::playlist, false) == "playlist.zoomSelection");
    CHECK (map.find (key ('6'), Context::playlist, false).empty());
    // with the typing keyboard on the digits are the piano's (FL: notes, or nothing on 1 and 4): FL's Piano layout takes them
    // first (a note, or its LOCK on 1 4 8), before the key map (MainComponent::keyPressed step 1)
    const auto piano = typingpiano::pianoLayout();
    for (const int k : { '1', '2', '3', '4', '5' })
        CHECK (typingPianoKey (k, typingpiano::defaultOctave, 0, piano).taken);
    CHECK (map.find (key ('2'), Context::playlist, true).empty());
    // 7 / 8 / 9 with any modifier, before the typing keyboard; Ctrl = incremental; Alt alone stays FL's recent projects
    for (const auto typing : { false, true })
    {
        CHECK (map.find (key ('7'), Context::playlist, typing) == "playlist.pitchClipsDown");
        CHECK (map.find (key ('8'), Context::playlist, typing) == "playlist.pitchClipsUp");
        CHECK (map.find (key ('9'), Context::playlist, typing) == "playlist.reverseClips");
        CHECK (map.find (key ('7', shift), Context::playlist, typing) == "playlist.pitchClipsDown");
        CHECK (map.find (key ('7', ctrl), Context::playlist, typing) == "playlist.pitchClipsDownIncremental");
        CHECK (map.find (key ('8', ctrl | shift), Context::playlist, typing) == "playlist.pitchClipsUpIncremental");
        CHECK (map.find (key ('8', ctrl | alt), Context::playlist, typing) == "playlist.pitchClipsUpIncremental");
        CHECK (map.find (key ('9', ctrl | shift), Context::playlist, typing) == "playlist.reverseClips");
        CHECK (map.find (key ('9', ctrl | alt), Context::playlist, typing) == "playlist.reverseClips");
    }
    CHECK (map.find (key ('7', alt), Context::playlist, false) == "file.recent7");
    CHECK (map.findBeforePiano (key ('7'), Context::playlist) == "playlist.pitchClipsDown");
    CHECK (map.findBeforePiano (key ('7'), Context::pianoRoll).empty());
    CHECK (map.find (key ('7'), Context::channelRack, false) == "rack.mute7"); // (the rack keeps its own)
    // the nine marker actions exist, with no default key
    for (int n = 1; n <= 9; ++n)
    {
        const auto* a = findAction ("playlist.jumpMarker" + std::to_string (n));
        CHECK (a != nullptr && a->defaults.empty() && a->context == Context::playlist);
    }
}

TEST (playlistview190so_incremental_pitch_moves_each_audio_clip_one_semitone_more)
{
    using namespace lynx;
    Song song;
    for (int i = 0; i < 5; ++i)
    {
        Clip c;
        c.kind = i == 2 ? ClipKind::pattern : ClipKind::audio;
        c.track = i;
        song.playlist.push_back (c);
    }
    // (selection order differs from the clip order: FL walks its clip list)
    CHECK (clipops::pitchAudioClips (song, { 4, 0, 1, 2 }, -1, true));
    CHECK (song.playlist[0].pitch == -1.0f);
    CHECK (song.playlist[1].pitch == -2.0f);
    CHECK (song.playlist[2].pitch == 0.0f); // a pattern clip has no pitch
    CHECK (song.playlist[4].pitch == -3.0f);
    CHECK (song.playlist[3].pitch == 0.0f); // not selected
    CHECK (clipops::pitchAudioClips (song, { 0, 1 }, 1));     // plain: one semitone each
    CHECK (song.playlist[0].pitch == 0.0f && song.playlist[1].pitch == -1.0f);
    for (int i = 0; i < 20; ++i)
        clipops::pitchAudioClips (song, { 0, 1, 3, 4 }, 1, true);
    CHECK (song.playlist[4].pitch == 12.0f); // clamped to +12
}

TEST (playlistview190so_extras_listed_and_defaults_match)
{
    using namespace lynx;
    // the extras: listed, and their defaults match the variables
    for (const auto* id : { "playlist.pinnedTracks", "playlist.mixerRows", "playlist.wideMeters", "toolbar.meterValues", "toolbar.secondaryTime",
                            "playlist.markerNumberKeys", "general.emptyDoubleClick" })
        CHECK (std::any_of (std::begin (extras::items), std::end (extras::items), [id] (const extras::Item& i) { return i.id == id; }));
    CHECK (pinned::enabled == extras::defaultOn ("playlist.pinnedTracks") && pinned::enabled);
    CHECK (emptyworkspace::doubleClick == extras::defaultOn ("general.emptyDoubleClick") && emptyworkspace::doubleClick);
    CHECK (toolbarextras::meterValues == extras::defaultOn ("toolbar.meterValues") && toolbarextras::meterValues); // (on: coordinator 190so)
    CHECK (! toolbarextras::secondaryTime && ! extras::defaultOn ("toolbar.secondaryTime"));
    CHECK (! extras::flExactOn ("playlist.pinnedTracks") && ! extras::flExactOn ("general.emptyDoubleClick"));
    // the second readout's unit
    CHECK (toolbarextras::resolve (toolbarextras::Secondary::automatic, false) == toolbarextras::Secondary::clock);
    CHECK (toolbarextras::resolve (toolbarextras::Secondary::automatic, true) == toolbarextras::Secondary::bars);
    CHECK (toolbarextras::resolve (toolbarextras::Secondary::smpte, false) == toolbarextras::Secondary::smpte);
    CHECK (toolbarextras::unitFromInt (99) == toolbarextras::Secondary::automatic);
}

TEST (playlistview190so_pr344_pattern_double_click_follows_edit_patterns_in_and_the_extra)
{
    using namespace lynx;
    // FL 2026 (round 190so: the form's own hint and a live check): Automatic (0) = the Piano roll when the pattern has notes,
    // else the Channel rack; 1 Channel rack; 2 Piano roll; Alt on a clip = the other one. The Picker passes no Alt.
    const auto was = patternclipopen::enabled();
    patternclipopen::enabled() = false;
    CHECK (patternclipopen::opensPianoRoll (0, true, false));
    CHECK (! patternclipopen::opensPianoRoll (0, false, false)); // an empty pattern: the Channel rack (FL's default)
    CHECK (patternclipopen::opensPianoRoll (0, false, true));    // Alt: the other one
    CHECK (! patternclipopen::opensPianoRoll (1, true, false));
    CHECK (patternclipopen::opensPianoRoll (1, true, true));
    CHECK (patternclipopen::opensPianoRoll (2, false, false));
    CHECK (! patternclipopen::opensPianoRoll (2, false, true));
    // PR #344's extra: every pattern in the Piano roll, Alt on a clip the Channel rack
    patternclipopen::enabled() = true;
    CHECK (patternclipopen::opensPianoRoll (0, false, false));
    CHECK (patternclipopen::opensPianoRoll (1, true, false));
    CHECK (! patternclipopen::opensPianoRoll (1, false, true));
    patternclipopen::enabled() = was;
    CHECK (! extras::defaultOn ("playlist.alwaysPianoRoll"));
}
