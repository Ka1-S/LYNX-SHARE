// Round 190ut: #389 the Mixer's switch and a linked Playlist track's M agree (core/PlaylistOps.h autolink::followMutes);
// #390 a multi-selection's knobs and mute switches in the Channel rack (core/RackGroup.h, two LYNX extras); item 132 FL's
// Playlist Ctrl / Shift selection and the Slice tool's Shift (core/EditorGestures.h; the Playlist itself: --round190uttest).
#include "core/ExtrasDefaults.h"
#include "core/RackGroup.h"

namespace round190ut
{
// three pattern clips on Tracks 1-3, the switch on: Track N linked to insert N
inline lynx::Song linkedSong()
{
    using namespace lynx;
    auto song = Song::makeDefault();
    for (int c = 0; c < 3 && c < (int) song.patterns.size(); ++c)
    {
        Clip p;
        p.track = c;
        p.pattern = c;
        p.length = 384;
        song.playlist.push_back (p);
    }
    autolink::setOn (song, true);
    return song;
}
} // namespace round190ut

TEST (round190ut_mixer_switch_carries_the_linked_track)
{
    using namespace lynx;
    auto song = round190ut::linkedSong();
    const auto insert = autolink::linkedInsertOf (song, 0);
    CHECK (insert > 0 && insert < (int) song.mixer.size());
    if (insert <= 0 || insert >= (int) song.mixer.size())
        return;
    // the Mixer's switch mutes the insert: the Playlist track follows (the header's M and the switch agree)
    auto before = autolink::snapshot (song);
    song.mixer[(std::size_t) insert].muted = true;
    CHECK (autolink::followMutes (song, before) == 1);
    CHECK (song.playlistTracks[0].muted);
    // and unmutes it: the track is unmuted too (the video of #389: M stayed lit after the Mixer's unmute)
    before = autolink::snapshot (song);
    song.mixer[(std::size_t) insert].muted = false;
    CHECK (autolink::followMutes (song, before) == 1);
    CHECK (! song.playlistTracks[0].muted);
    // a Playlist solo / LED changes only the Playlist track (FL's LEDs): the insert stays
    before = autolink::snapshot (song);
    song.playlistTracks[0].muted = true;
    CHECK (autolink::followMutes (song, before) == 0);
    CHECK (! song.mixer[(std::size_t) insert].muted && song.playlistTracks[0].muted);
    // an edit that set both (the header's own click) is left as it is
    before = autolink::snapshot (song);
    song.playlistTracks[0].muted = false;
    song.mixer[(std::size_t) insert].muted = true;
    CHECK (autolink::followMutes (song, before) == 0);
    CHECK (! song.playlistTracks[0].muted && song.mixer[(std::size_t) insert].muted);
    // the other tracks are untouched
    for (std::size_t t = 1; t < song.playlistTracks.size(); ++t)
        CHECK (! song.playlistTracks[t].muted);
}

TEST (round190ut_fl_keeps_the_two_mutes_apart_without_the_switch)
{
    using namespace lynx;
    auto song = round190ut::linkedSong();
    const auto insert = autolink::linkedInsertOf (song, 0);
    CHECK (insert > 0);
    if (insert <= 0)
        return;
    song.linkTracksToMixer = false; // FL's own audio / instrument tracks: the LED and the Mixer's switch stay apart (raw/b05-b08)
    const auto before = autolink::snapshot (song);
    CHECK (! before.on && before.pairs.empty());
    song.mixer[(std::size_t) insert].muted = true;
    CHECK (autolink::followMutes (song, before) == 0);
    CHECK (! song.playlistTracks[0].muted);
}

TEST (round190ut_rack_selection_rules)
{
    using namespace lynx::rackgroup;
    const std::vector<int> selected { 0, 2 };
    // FL (raw/c04-c10): one channel only; the LYNX extras: Shift+drag (on), the plain gestures (off)
    CHECK (! acts (selected, 0, Control::knob, false, true, false));
    CHECK (acts (selected, 0, Control::knob, true, true, false));
    CHECK (! acts (selected, 0, Control::knob, true, false, false));
    CHECK (! acts (selected, 0, Control::muteSwitch, true, true, false)); // (Shift+click on the switch is FL's lock)
    CHECK (acts (selected, 0, Control::knob, false, false, true));
    CHECK (acts (selected, 2, Control::muteSwitch, false, false, true));
    // a channel outside the selection, or a selection of one: only that channel
    CHECK (! acts (selected, 1, Control::knob, true, true, true));
    CHECK (! acts ({ 3 }, 3, Control::knob, true, true, true));
    // the defaults: Shift+drag on, the plain gestures off
    CHECK (shiftDrag() && ! plainGestures());
    CHECK (lynx::extras::defaultOn ("rack.shiftDragSelection") && ! lynx::extras::flExactOn ("rack.shiftDragSelection"));
    CHECK (! lynx::extras::defaultOn ("rack.selectionControls") && ! lynx::extras::flExactOn ("rack.selectionControls"));
    // the others follow by the same amount, kept in range
    Group g;
    g.grabbed = 0.5;
    g.others = { { 2, 0.9 }, { 4, 0.2 } };
    std::vector<std::pair<int, double>> out;
    g.follow (0.7, 0.0, 1.0, [&out] (int c, double v) { out.push_back ({ c, v }); });
    CHECK (out.size() == 2 && out[0].first == 2 && std::abs (out[0].second - 1.0) < 1e-9 && out[1].first == 4 && std::abs (out[1].second - 0.4) < 1e-9);
}

TEST (round190ut_playlist_shift_on_empty_space)
{
    using namespace lynx::gesture;
    using lynx::EditTool;
    const Mods shift { true, false, false };
    // FL 2026's Playlist (raw/f02, g03, g14): the Draw tool paints, the Slice tool slices; the Piano roll keeps its own rule
    CHECK (leftAction (EditTool::pencil, Target::empty, shift, true) == Action::paint);
    CHECK (leftAction (EditTool::knife, Target::empty, shift, true) == Action::slice);
    CHECK (leftAction (EditTool::lasso, Target::empty, shift, true) == Action::boxSelect);
    CHECK (leftAction (EditTool::pencil, Target::empty, shift, false) == Action::boxSelect);
}
