// Round 192f: tempomap::fastestTempo (the shifter plan's, at every edit) = the scan it replaces, one tempoAt per 16th of a beat
// from the song's start, to the last bit. (The plan's number of shifters follows from this tempo alone, so it is the same too.)
namespace tempo192f
{
using namespace lynx;

double scan (const Song& song, double atLeast, std::int64_t length)
{
    auto bpm = atLeast;
    const auto clips = tempomap::tempoClips (song);
    for (double t = 0.0; t <= (double) length; t += ppq / 16.0)
        bpm = std::max (bpm, tempomap::tempoAtIn (song, clips, t));
    return bpm;
}

bool same (const Song& song, std::int64_t length)
{
    const auto from = std::max (1.0, song.bpm);
    const auto a = scan (song, from, length), b = tempomap::fastestTempo (song, from, length, ppq / 16);
    if (std::memcmp (&a, &b, sizeof (a)) != 0)
        std::printf ("  scan %.17g, fastestTempo %.17g\n", a, b);
    return std::memcmp (&a, &b, sizeof (a)) == 0;
}
bool same (const Song& song) { return same (song, std::max<std::int64_t> (ppq, song.songLength())); }

Automation tempo (std::vector<AutomationPoint> points)
{
    Automation a;
    a.target = { AutomationTargetKind::tempo, 0 };
    a.points = std::move (points);
    return a;
}

Clip clip (int automation, std::int64_t start, std::int64_t length, std::int64_t offset = 0, int track = 1)
{
    Clip c;
    c.kind = ClipKind::automation;
    c.automation = automation;
    c.track = track;
    c.start = start, c.length = length, c.offset = offset;
    return c;
}

Song empty (int tempoRev, double bpm = 120.0)
{
    auto song = Song::makeDefault();
    song.mode = PlayMode::song;
    song.bpm = bpm;
    song.tempoRev = tempoRev;
    song.playlist.clear();
    song.automations.clear();
    return song;
}
} // namespace tempo192f

TEST (tempo192f_the_fastest_tempo_is_the_scans)
{
    using namespace tempo192f;
    constexpr std::int64_t beat = ppq;
    for (const int rev : { 1, 2 })
        for (const double bpm : { 60.0, 131.7, 522.0 }) // (the song's own tempo below, between and above the clips')
        {
            const auto up = tempo ({ { 0, 0.05f, 0.3f }, { 8 * beat, 0.4f } });
            const auto down = tempo ({ { 0, 0.55f }, { 3 * beat + 7, 0.1f, -0.5f }, { 6 * beat, 0.3f } });
            const auto with = [&] (std::vector<Clip> clips) {
                auto song = empty (rev, bpm);
                song.automations = { up, down };
                song.playlist = clips;
                return song;
            };
            CHECK (same (empty (rev, bpm)) && same (with ({})));                                              // no clip
            CHECK (same (with ({ clip (0, 4 * beat, 8 * beat) })));                                           // the song's start before it
            CHECK (same (with ({ clip (0, 0, 8 * beat), clip (1, 8 * beat, 6 * beat) })));                    // two that touch
            CHECK (same (with ({ clip (0, 0, 8 * beat), clip (1, 5 * beat + 13, 6 * beat) })));               // two that overlap
            CHECK (same (with ({ clip (1, 2 * beat, 6 * beat), clip (0, 2 * beat, 9 * beat) })));             // from the same tick
            CHECK (same (with ({ clip (0, 1, 11 * beat), clip (1, 3 * beat, 2 * beat) })));                   // one inside the other
            CHECK (same (with ({ clip (0, 3 * beat + 1, 2 * beat, 2 * beat + 5) })));                         // cut at its start, off the 16ths
            CHECK (same (with ({ clip (0, 3 * beat, 2 * beat + 59) })) && same (with ({ clip (0, 61, 58) }))); // cut at its end; between two 16ths
            CHECK (same (with ({ clip (0, 0, 8 * beat) }), 3 * beat + 17));                                   // past the end that is asked for
            CHECK (same (with ({ clip (0, 20 * beat, 8 * beat) }), 3 * beat) && same (with ({ clip (0, -2 * beat, 8 * beat) })));
            CHECK (same (with ({ clip (0, 0, 0), clip (1, beat, -5) })) && same (with ({ clip (7, 0, beat) }))); // nothing to play
            auto muted = with ({ clip (0, 0, 8 * beat), clip (1, 4 * beat, 6 * beat) });
            muted.playlist[0].muted = true;
            CHECK (same (muted));
            muted.playlist[1].muted = true;
            CHECK (same (muted));
            auto track = with ({ clip (0, 0, 8 * beat, 0, 2), clip (1, 4 * beat, 6 * beat, 0, 3) });
            for (const int t : { 2, 3 })
            {
                track.playlistTracks.resize (std::max<std::size_t> (track.playlistTracks.size(), 8));
                track.playlistTracks[(std::size_t) t].muted = true;
                CHECK (track.isTrackMuted (t) && same (track));
            }
            // Tempo events in a pattern, alone and beside a clip
            auto events = with ({});
            PatternEvents lane;
            lane.target = { AutomationTargetKind::tempo, 0 };
            lane.events = { { beat / 3, 0.2f }, { 2 * beat, 0.6f }, { 3 * beat + 1, 0.15f } };
            events.patterns[0].events = { lane };
            Clip p;
            p.pattern = 0, p.start = 2 * beat, p.length = 9 * beat;
            events.playlist = { p };
            CHECK (tempomap::hasTempoEvents (events) && same (events));
            events.playlist = { p, clip (0, 0, 4 * beat), clip (1, 12 * beat, 5 * beat) };
            CHECK (same (events));
            // one that follows an insert's sound plays nothing here
            auto live = with ({ clip (0, 0, 8 * beat), clip (1, 4 * beat, 6 * beat) });
            live.automations[1].source.track = 1;
            CHECK (same (live));
            // a value that is no number
            auto broken = with ({ clip (0, 0, 2 * beat), clip (1, 4 * beat, 6 * beat) });
            broken.automations[0].points = { { 0, std::numeric_limits<float>::quiet_NaN() }, { beat, std::numeric_limits<float>::quiet_NaN() } };
            CHECK (same (broken));
        }
    CHECK (same (tempo190xg::thiefSong (1)) && same (tempo190xg::thiefSong (2)) && same (tempo190xg::thiefSong (2, 7, 3)));
}

TEST (tempo192f_the_fastest_tempo_is_the_scans_in_random_songs)
{
    using namespace tempo192f;
    std::mt19937 rng (19206);
    const auto below = [&rng] (int n) { return (int) (rng() % (unsigned) n); };
    const auto value = [&rng] { return (float) ((double) (rng() % 100001) / 100000.0); };
    int differ = 0, moved = 0, withEvents = 0;
    for (int k = 0; k < 6000; ++k)
    {
        auto song = empty (1 + below (2), 10.0 + 0.001 * below (512001));
        song.flAutomationPpq = std::array<int, 4> { 0, 72, 96, 960 }[(std::size_t) below (4)];
        for (int a = 0, n = 1 + below (4); a < n; ++a)
        {
            std::vector<AutomationPoint> points;
            std::int64_t tick = 0;
            for (int i = 0, m = 1 + below (5); i < m; ++i, tick += 1 + below (6 * ppq))
                points.push_back ({ tick, value(), below (2) == 0 ? 0.0f : 2.0f * value() - 1.0f, (std::uint8_t) below (8) });
            auto automation = tempo (std::move (points));
            if (below (6) == 0)
                automation.target = { AutomationTargetKind::mixerVolume, 1 };
            if (below (8) == 0)
                automation.source.track = 1;
            if (below (4) == 0)
                automation.rangeMin = value(), automation.rangeMax = value();
            if (below (4) == 0)
            {
                automation.lfo.on = true;
                automation.lfo.level = below (257) - 128;
                automation.lfo.add = below (2) == 0;
                automation.lfo.flags = below (8);
                automation.lfo.speed = 512 + below (65025);
            }
            song.automations.push_back (automation);
        }
        for (int c = 0, n = below (7); c < n; ++c)
        {
            const auto grid = below (2) == 0 ? (std::int64_t) ppq / 4 : (std::int64_t) 1; // (on the grid they often touch)
            auto made = clip (below ((int) song.automations.size() + 1), below (40 * ppq) / grid * grid, below (12 * ppq) / grid * grid,
                              below (3) == 0 ? below (3 * ppq) : 0, below (4));
            made.muted = below (8) == 0;
            song.playlist.push_back (made);
        }
        song.playlistTracks.resize (std::max<std::size_t> (song.playlistTracks.size(), 8));
        song.playlistTracks[(std::size_t) below (4)].muted = below (5) == 0;
        if (below (5) == 0)
        {
            PatternEvents lane;
            lane.target = { AutomationTargetKind::tempo, 0 };
            for (std::int64_t tick = below (ppq); tick < 4 * ppq; tick += 1 + below (ppq))
                lane.events.push_back ({ tick, value() });
            song.patterns[0].events = { lane };
            Clip p;
            p.pattern = 0, p.track = below (4), p.start = below (20 * ppq), p.length = 1 + below (12 * ppq);
            song.playlist.push_back (p);
            ++withEvents;
        }
        const auto length = below (3) == 0 ? (std::int64_t) (ppq + below (30 * ppq)) : std::max<std::int64_t> (ppq, song.songLength()); // (also one that ends inside a clip)
        differ += same (song, length) ? 0 : 1;
        moved += tempomap::fastestTempo (song, std::max (1.0, song.bpm), length, ppq / 16) > std::max (1.0, song.bpm) ? 1 : 0;
    }
    std::printf ("  6000 songs, %d faster than their own tempo, %d with Tempo events: %d differ\n", moved, withEvents, differ);
    CHECK (differ == 0 && moved > 1000 && withEvents > 500);
}
