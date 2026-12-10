// Round 190xk (gap S7, field hangs on 0.1.34: Melodyne stalled the UI thread for 2 s on Playlist edits): the host sends a
// plugin only what changed. The model side is checked here; the host itself (engine/AraHost.cpp) by --aratest's bench
// (LYNX_ARATEST_BENCH) with Melodyne in the round's Windows sessions.

#include "core/AraRegions.h"

namespace ara190xk
{
lynx::Song song()
{
    lynx::Song s;
    s.bpm = 120.0;
    s.mode = lynx::PlayMode::song;
    lynx::ChannelDef audio;
    audio.instrument = lynx::InstrumentKind::audioClip;
    audio.samplePath = "vocal.wav";
    audio.uid = 77;
    audio.ara = { "VST3-Melodyne-1234", "Melodyne" };
    s.channels.push_back (audio);
    for (int k = 0; k < 3; ++k) // (pattern clips ahead of the audio clips)
    {
        lynx::Clip p;
        p.track = 3;
        p.start = (std::int64_t) k * 3840;
        p.length = 3840;
        p.uid = 50 + (std::uint64_t) k;
        s.playlist.push_back (p);
    }
    for (int k = 0; k < 4; ++k)
    {
        lynx::Clip c;
        c.kind = lynx::ClipKind::audio;
        c.channel = 0;
        c.start = (std::int64_t) k * 7680;
        c.length = 3840;
        c.offset = (std::int64_t) k * 960;
        c.uid = 100 + (std::uint64_t) k;
        s.playlist.push_back (c);
    }
    return s;
}
} // namespace ara190xk

TEST (ara190xk_a_clip_deleted_ahead_moves_no_region)
{
    using namespace lynx;
    auto s = ara190xk::song();
    const auto before = ara::regionsOf (s, 0);
    s.playlist.erase (s.playlist.begin()); // (a pattern clip ahead: every audio clip's index moves)
    const auto after = ara::regionsOf (s, 0);
    CHECK (before.size() == 4 && after.size() == 4);
    for (std::size_t i = 0; i < before.size() && i < after.size(); ++i)
    {
        CHECK (before[i].clipIndex != after[i].clipIndex); // (the index moved...)
        CHECK (ara::samePlace (before[i], after[i]));     // (...the place did not: nothing to tell the plugin)
        CHECK (! (before[i] == after[i]));                 // (what the host compared before round 190xk)
    }
    // a clip moved by a 1/16 step is a change; another clip is not the same region
    auto moved = s;
    for (auto& c : moved.playlist)
        if (c.uid == 100)
            c.start += 240;
    CHECK (! ara::samePlace (ara::regionsOf (s, 0)[0], ara::regionsOf (moved, 0)[0]));
    CHECK (! ara::samePlace (after[0], after[1]));
}

TEST (ara190xk_regions_cut_to_the_sample_later_are_the_same)
{
    using namespace lynx;
    auto s = ara190xk::song();
    s.playlist[4].stretch = 2.0; // (a stretched clip that runs past the end of a short sample)
    for (const auto seconds : { 0.0, 0.7, 1.0, 1.6, 2.2, 30.0 })
    {
        auto later = ara::regionsOf (s, 0);
        ara::clipToSource (later, seconds);
        const auto now = ara::regionsOf (s, 0, seconds);
        CHECK (later == now);
        for (const auto& r : now)
            CHECK (seconds <= 0.0 || r.sourceStart + r.sourceDuration <= seconds + 1e-12);
    }
    const auto r = ara::regionsOf (s, 0, 1.0);
    const auto it = std::find_if (r.begin(), r.end(), [] (const ara::Region& x) { return x.clipUid == 101; });
    CHECK (it != r.end() && it->stretch == 2.0 && std::abs (it->playDuration - 2.0 * it->sourceDuration) < 1e-12);
}

TEST (ara190xk_region_updates_wait_during_a_gesture)
{
    using namespace lynx;
    // a drag: at most four times a second, and a slow plugin at most a fifth of the time
    CHECK (ara::regionUpdateGapMs (0.0, true) == 250.0);
    CHECK (ara::regionUpdateGapMs (10.0, true) == 250.0);
    CHECK (ara::regionUpdateGapMs (500.0, true) == 2000.0);
    // otherwise bursts at most five times a second, and a slow plugin at most half of the time
    CHECK (ara::regionUpdateGapMs (0.0, false) == 200.0);
    CHECK (ara::regionUpdateGapMs (3.0, false) == 200.0);
    CHECK (ara::regionUpdateGapMs (400.0, false) == 800.0);
    CHECK (ara::regionUpdateGapMs (std::numeric_limits<double>::quiet_NaN(), false) == 200.0);
    CHECK (ara::regionUpdateGapMs (-5.0, true) == 250.0);
}

TEST (ara190xk_tempo_map_stays_when_the_song_grows)
{
    using namespace lynx;
    auto s = ara190xk::song();
    Automation tempo;
    tempo.target = { AutomationTargetKind::tempo, 0, 0, 0 };
    tempo.points = { { 0, valueFromTempo (90.0), 0.0f }, { ppq * 8 - 1, valueFromTempo (90.0), 0.0f }, { ppq * 8, valueFromTempo (140.0), 0.0f },
                     { ppq * 32, valueFromTempo (140.0), 0.0f } };
    s.automations.push_back (tempo);
    Clip at;
    at.kind = ClipKind::automation;
    at.automation = 0;
    at.track = 6;
    at.length = ppq * 32;
    s.playlist.push_back (at);
    const auto m = ara::timeMap (s);
    CHECK (! m.constant());
    // an audio clip moved far past the end: the song is longer, the map (and the plugin's tempo entries) the same
    auto longer = s;
    longer.playlist[3].start = ppq * 400;
    CHECK (longer.songLength() > s.songLength());
    CHECK (ara::timeMap (longer) == m);
    CHECK (ara::tempoEntries (ara::timeMap (longer)) == ara::tempoEntries (m));
    // past the last tempo change the map goes on at that tempo: it agrees with the song's own clock there too
    for (const auto tick : { 4.0 * ppq, 20.0 * ppq, 64.0 * ppq, 300.0 * ppq })
        CHECK (std::abs (m.secondsAt (tick) - longer.secondsForTicks ((std::int64_t) tick)) < 1e-6);
}
