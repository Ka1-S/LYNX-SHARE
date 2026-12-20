// Round 191n (GitHub #538, zeyus on 0.1.34): in the Clip-launch layout a take of the transport's Record went into the
// current pattern (the Channel rack's "Pattern 1") and its clip onto the first free Playlist track, not onto the track the
// user armed. AudioEngine::updateRecording now commits such a take into a NEW clip of the armed track (Live's Arrangement
// Record); the take runs as the engine runs it (NoteRecorder events in time order, each batch through commitNoteBatch).
// Here: the core parts. The engine end to end (Clip-launch, Simple, the Pattern layout kept FL-exact) is
// AudioEngine::midiRec191nSelfTest (--round191ntest, --selftest "round191n").

#include "core/PlaylistOps.h"
#include "core/TrackClips.h"

namespace rec191n
{
// Song mode, two instrument tracks (Track 1 "Kick" = channel 0, Track 2 "Keys" = channel 1); Pattern 1 (current) plays
// as a 4-bar clip on Track 1 from bar 1: the FL take would land in it
lynx::Song twoTrackSong()
{
    auto s = lynx::Song::makeDefault();
    s.mode = lynx::PlayMode::song;
    s.channels.resize (2);
    s.channels[0].name = "Kick";
    s.channels[0].mixerTrack = 1;
    s.channels[1].name = "Keys";
    s.channels[1].instrument = lynx::InstrumentKind::synth;
    s.channels[1].mixerTrack = 2;
    if (s.mixer.size() < 3)
        s.mixer.resize (3);
    s.patterns.resize (1);
    s.patterns[0] = lynx::Pattern {};
    s.patterns[0].name = "Pattern 1";
    s.currentPattern = 0;
    s.playlist.clear();
    lynx::Clip c;
    c.kind = lynx::ClipKind::pattern;
    c.pattern = 0;
    c.track = 0;
    c.start = 0;
    c.length = 4 * s.barTicks();
    s.playlist.push_back (c);
    lynx::trackmodes::makeInstrumentTrack (s, 0, 0);
    lynx::trackmodes::makeInstrumentTrack (s, 1, 1);
    return s;
}

// one take on channel 1 from song tick `from`: two notes a beat apart; `track` >= 0 = the engine's track take
struct Take
{
    lynx::Song& song;
    lynx::NoteRecorder recorder;
    std::vector<int> cleared;
    lynx::TakeQuantize q {};
    int track = -1, pattern = -1;
    bool first = true;

    Take (lynx::Song& s, int onTrack) : song (s), track (onTrack)
    {
        recorder.begin (song.patterns[(std::size_t) song.currentPattern].effectiveLength (song.meter()));
        recorder.setLinear (true);
        recorder.setFreshClip (track >= 0);
    }
    void flush()
    {
        auto notes = recorder.takeFinished();
        if (notes.empty())
            return;
        auto fresh = false;
        if (track >= 0 && pattern < 0)
        {
            pattern = lynx::trackclips::newClip (song, track, song.barTicks());
            fresh = true;
        }
        lynx::commitNoteBatch (song, recorder, std::move (notes), lynx::RecordMode::replace, q, cleared, true, track >= 0 ? fresh : first, pattern, track);
        first = false;
    }
    void note (double tick, double length, int key)
    {
        recorder.add (song, { tick, 1, key, 0.8f, true });
        flush();
        recorder.add (song, { tick + length, 1, key, 0.0f, false });
        flush();
    }
};
} // namespace rec191n

TEST (rec191n_fl_take_goes_into_the_current_pattern_clip)
{
    // the Pattern layout's take, unchanged: into Pattern 1 inside its clip on Track 1 (FL, round 168k)
    auto s = rec191n::twoTrackSong();
    const auto bar = s.barTicks();
    rec191n::Take take (s, -1);
    take.note ((double) bar + 96.0, 96.0, 60);
    take.note ((double) bar + 96.0 + lynx::ppq, 96.0, 64);
    CHECK ((int) s.patterns.size() == 1);
    CHECK ((int) s.patterns[0].notes.size() == 2);
    CHECK ((int) s.patterns[0].notes[0].start == (int) (bar + 96));
    CHECK ((int) s.playlist.size() == 1); // (inside Pattern 1's clip: no clip placed)
}

TEST (rec191n_track_take_is_a_new_clip_on_the_track)
{
    // issue #538: the take of Track 2 goes into a new clip of Track 2 at the bar of its first note; Pattern 1 and its clip
    // on Track 1 stay as they were
    auto s = rec191n::twoTrackSong();
    const auto bar = s.barTicks();
    const auto pattern1 = s.patterns[0];
    rec191n::Take take (s, 1);
    take.note ((double) bar + 96.0, 96.0, 60);
    take.note ((double) bar + 96.0 + lynx::ppq, 96.0, 64);
    CHECK (s.patterns[0] == pattern1);
    CHECK ((int) s.patterns.size() == 2);
    const auto& p = s.patterns[1];
    CHECK (p.trackClip);
    CHECK ((int) p.notes.size() == 2);
    CHECK (p.notes[0].channel == 1);
    CHECK ((int) p.notes[0].start == 96);                   // from the bar of the first note (bar 2)
    CHECK ((int) p.notes[1].start == 96 + lynx::ppq);
    CHECK ((int) s.playlist.size() == 2);
    const auto& clip = s.playlist.back();
    CHECK (clip.pattern == 1);
    CHECK (clip.track == 1);                                // the armed track, not the first free one
    CHECK ((int) clip.start == (int) bar);
    CHECK (lynx::trackclips::ownerTrack (s, 1) == 1);
}

TEST (rec191n_track_take_grows_its_clip_over_bars)
{
    // a take over three bars: one clip from the first note's bar, grown to the last note's bar (no second clip)
    auto s = rec191n::twoTrackSong();
    const auto bar = s.barTicks();
    rec191n::Take take (s, 1);
    take.note (10.0, 96.0, 60);
    take.note ((double) (2 * bar) + 10.0, 96.0, 62);
    CHECK ((int) s.playlist.size() == 2);
    const auto& clip = s.playlist.back();
    CHECK (clip.track == 1);
    CHECK ((int) clip.start == 0);
    CHECK (clip.end() >= 3 * bar);
    CHECK ((int) s.patterns[1].notes.size() == 2);
    CHECK ((int) s.patterns[1].notes[1].start == (int) (2 * bar + 10));
}

TEST (rec191n_fresh_clip_origin_ignores_the_current_pattern_clips)
{
    // the origin of a fresh clip's take is the bar of its first note, even inside a clip of the current pattern; the
    // current pattern's take keeps that clip's origin (FL)
    auto s = rec191n::twoTrackSong();
    const auto bar = s.barTicks();
    bool fromClip = true;
    CHECK ((int) lynx::takeOriginFor (s, 2 * bar + 5, &fromClip, lynx::NoteRecorder::freshClip) == (int) (2 * bar));
    CHECK (! fromClip);
    CHECK ((int) lynx::songNotePosition (s, 2 * bar + 5, 2 * bar, lynx::NoteRecorder::freshClip) == 5);
    CHECK ((int) lynx::takeOriginFor (s, 2 * bar + 5, &fromClip) == 0);
    CHECK (fromClip);
    CHECK ((int) lynx::songNotePosition (s, 2 * bar + 5, 0) == (int) (2 * bar + 5));
}

TEST (rec191n_place_pattern_clip_on_a_given_track)
{
    auto s = rec191n::twoTrackSong();
    s.patterns.push_back (lynx::Pattern {});
    CHECK (lynx::placePatternClipAt (s, 1, 5 * s.barTicks() + 7, 1));
    CHECK (s.playlist.back().track == 1);
    CHECK ((int) s.playlist.back().start == (int) (5 * s.barTicks()));
    // without a track: the first track with nothing from there on (FL)
    s.patterns.push_back (lynx::Pattern {});
    CHECK (lynx::placePatternClipAt (s, 2, 0));
    CHECK (s.playlist.back().track == 2);
}
