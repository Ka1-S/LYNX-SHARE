// --- Round 190uq (Discord 12-03, sidthenugget; round 190un's finding): the channel a clip's editor opens on, the Simple
// layout's "+" row under the last track, and an empty Song mode that never wraps (core/TrackOnly.h, core/SimpleTracks.h,
// core/SongWrap.h). The window side is --round190uqtest (src/Round190uqCheck.inc).

#include "core/SimpleTracks.h"
#include "core/SongWrap.h"
#include "core/TrackOnly.h"

TEST (simple190uq_a_clip_opens_on_the_channel_that_plays_its_notes)
{
    using namespace lynx;
    Song s;
    s.channels.resize (3);
    const auto add = [&s] (std::vector<Note> notes) {
        Pattern p;
        p.notes = std::move (notes);
        s.patterns.push_back (std::move (p));
        return (int) s.patterns.size() - 1;
    };
    const auto note = [] (int channel) {
        Note n;
        n.channel = channel;
        return n;
    };
    const auto empty = add ({});
    const auto mixed = add ({ note (1), note (0) });
    const auto other = add ({ note (2), note (1), note (2) });
    CHECK (trackonly::notesChannelOf (s, empty, 0) == 0);  // an empty clip: the track's instrument
    CHECK (trackonly::notesChannelOf (s, mixed, 0) == 0);  // notes of the track's instrument: it
    CHECK (trackonly::notesChannelOf (s, other, 0) == 2);  // only other channels' notes: the one with most of them
    CHECK (trackonly::notesChannelOf (s, other, -1) == 2); // no track channel
    CHECK (trackonly::notesChannelOf (s, empty, -1) == -1);
    CHECK (trackonly::notesChannelOf (s, 99, 0) == -1);
}

TEST (simple190uq_the_plus_row_is_under_the_last_track)
{
    using namespace lynx;
    Song s;
    s.mixer = Song::defaultMixer();
    CHECK (simpletracks::appendTrack (s) == 0);
    Clip c;
    c.kind = ClipKind::pattern;
    c.track = 0;
    s.playlist.push_back (c);
    c.track = 2; // (a clip moved two rows down: row 1 is empty between)
    s.playlist.push_back (c);
    CHECK (simpletracks::nextEmptyTrack (s) == 1);
    CHECK (simpletracks::appendTrack (s) == 3);
    CHECK (simpletracks::rowsShown (s, 500) == 4);
    simpletracks::Request voice;
    voice.kind = simpletracks::Kind::voice;
    const auto r = simpletracks::addTrack (s, voice);
    CHECK (r.ok() && r.track == 3); // a new track goes under the last one, not into the gap
    // a named track below counts as used
    s.playlistTracks.resize (10);
    s.playlistTracks[8].name = "Later";
    CHECK (simpletracks::appendTrack (s) == 9);
}

TEST (simple190uq_an_empty_song_mode_never_wraps)
{
    using namespace lynx;
    Song s;
    s.patterns.emplace_back();
    CHECK (! songwrap::arranged (s));
    CHECK (songwrap::wrapLength (s) == 0);           // the transport runs on: no jump ends the voices
    CHECK (s.songLength() == s.barTicks());          // what the Pattern / Simple layouts show: FL's one bar
    Clip c;
    c.kind = ClipKind::pattern;
    c.pattern = 0;
    c.length = 3 * ppq;
    s.playlist.push_back (c);
    CHECK (songwrap::arranged (s));
    CHECK (songwrap::wrapLength (s) == 3 * ppq);     // an arranged song loops at its end, as before (FL)
}
