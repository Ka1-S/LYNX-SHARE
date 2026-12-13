// Round 190xg (0.1.35, E-tempoMap; Song::tempoRev 2, core/TempoMap.h): FL's reading of a tempo automation clip. FL moves
// a clip's own time on by (float) (1 / PPQ) beats per FL tick and sets the tempo as an integer of 0.001 BPM; fitted on
// FL's /R renders of 42 test ramps (docs/analise/REA_rodada190xg.md). The sample numbers below are FL's own: where FL's
// render of Ookay - Thief's tempo clip (its points, range and place, beat 544 to 576, 150 -> 60 BPM) plays a click.
namespace tempo190xg
{
// Thief's TEMPO clip as the .flp import makes it: MIN / MAX 1250 / 4250 of 12800 (60..180 BPM), points at beats 0 / 544
// (0.75) and 576 (0), single curves; the segment 0 -> 544 carries FL's tension -0.114286 (flat, so it plays straight)
lynx::Song thiefSong (int tempoRev, int clipStartBeats = 0, int shiftBeats = 0)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    song.mode = PlayMode::song;
    song.bpm = 150.0;
    song.tempoRev = tempoRev;
    song.flAutomationPpq = 96;
    song.playlist.clear();
    song.automations.clear();
    const auto lo = 1250.0 / 12800.0, hi = 4250.0 / 12800.0;
    const auto value = [&] (double p) { return (float) (lo + (hi - lo) * p); };
    Automation a;
    a.name = "TEMPO";
    a.target = { AutomationTargetKind::tempo, 0 };
    a.rangeMin = a.pointsMin = (float) lo;
    a.rangeMax = a.pointsMax = (float) hi;
    a.points = { { 0, value (0.75), 0.114286f }, { (544 - shiftBeats) * (std::int64_t) ppq, value (0.75) }, { (576 - shiftBeats) * (std::int64_t) ppq, value (0.0) } };
    song.automations.push_back (a);
    Clip c;
    c.kind = ClipKind::automation;
    c.automation = 0;
    c.track = 1;
    c.start = clipStartBeats * (std::int64_t) ppq;
    c.length = (576 - clipStartBeats) * (std::int64_t) ppq;
    song.playlist.push_back (c);
    return song;
}

// FL's tick law (REA_rodada190tk / 190wv): tick k starts at sample rint (sum of the samples per tick before it), each tick
// at the tempo of its start; the sample where a note on beat `beat` plays
std::vector<long long> beatSamples (const lynx::Song& song, const std::vector<double>& beats)
{
    const auto T = (double) lynx::ppq / 96.0;
    std::vector<long long> out;
    double sum = 0.0;
    std::size_t next = 0;
    for (long long k = 0; next < beats.size(); ++k)
    {
        while (next < beats.size() && std::llround (beats[next] * 96.0) == k)
        {
            out.push_back ((long long) std::nearbyint (sum));
            ++next;
        }
        sum += 44100.0 * 60.0 / (lynx::tempomap::tempoAt (song, (double) k * T) * 96.0);
    }
    return out;
}
} // namespace tempo190xg

TEST (tempo190xg_fl_sets_the_tempo_in_whole_thousandths)
{
    using namespace lynx;
    CHECK (tempomap::flTempoFromValue (valueFromTempo (150.0)) == 150.0);
    CHECK (tempomap::flTempoFromValue (0.0f) == 10.0 && tempomap::flTempoFromValue (1.0f) == 522.0 && tempomap::flTempoFromValue (2.0f) == 522.0);
    for (int k = 0; k <= 1000; ++k)
    {
        const auto v = (float) k / 1000.0f * 0.37f + 0.01f;
        const auto bpm = tempomap::flTempoFromValue (v);
        CHECK (std::abs (bpm * 1000.0 - std::nearbyint (bpm * 1000.0)) < 1.0e-6); // (an integer of 0.001 BPM)
        CHECK (std::abs (bpm - tempoFromValue (v)) <= 0.0005 + 1.0e-9);           // (the nearest one)
    }
    // the revisions: 0 and 1 keep LYNX's continuous value and the song's own tick for the clip
    auto song = tempo190xg::thiefSong (1);
    CHECK (tempomap::clipTimeRate (song) == 1.0);
    song.tempoRev = 2;
    CHECK (tempomap::clipTimeRate (song) > 1.0 && tempomap::clipTimeRate (song) - 1.0 < 3.0e-8 + 1.0e-12);
    song.flAutomationPpq = 960;
    CHECK (std::abs (tempomap::clipTimeRate (song) - 1.0 - 5.2154064e-8) < 1.0e-14);
    CHECK (Song::makeDefault().tempoRev == Song::newestTempoRev && Song::newestTempoRev == 2);
}

TEST (tempo190xg_thief_tempo_clip_plays_on_fls_samples)
{
    // FL's render (FL 2026 /R, 44.1 kHz) of Thief's clip: the clicks on these beats
    const std::vector<double> beats { 544, 548.5, 553, 555, 559, 560, 561, 567.5, 570.5, 571.5, 572.5, 573.5, 575, 575.5, 576, 584 };
    const std::vector<long long> fl { 9596160, 9679082, 9770024, 9813449, 9906816, 9931681, 9957221, 10142632, 10242321, 10278045, 10315179, 10353839,
                                      10414982, 10436279, 10458069, 10810869 };
    const auto now = tempo190xg::beatSamples (tempo190xg::thiefSong (2), beats);
    const auto before = tempo190xg::beatSamples (tempo190xg::thiefSong (1), beats);
    int off = 0, offBefore = 0;
    for (std::size_t i = 0; i < beats.size(); ++i)
    {
        CHECK (now[i] == fl[i]);
        off += now[i] != fl[i];
        offBefore += before[i] != fl[i];
        if (now[i] != fl[i])
            std::printf ("  FAIL beat %.1f: %lld, FL %lld\n", beats[i], now[i], fl[i]);
    }
    CHECK (offBefore >= 10); // (tempoRev 1: the song's own tick for the clip, one sample early on 12 of these)
    // the clip's time counts from the clip's own start: the same ramp in a clip placed at beat 500 (44 beats in) plays
    // where FL's render of that project plays it (here a sample earlier than Thief's on 11 of these beats: 44 beats of
    // FL's fast clip time instead of 544)
    const std::vector<long long> flLate { 9596160, 9679082, 9770024, 9813448, 9906815, 9931680, 9957220, 10142631, 10242320, 10278044, 10315178, 10353838,
                                          10414981, 10436278, 10458069, 10810869 };
    CHECK (tempo190xg::beatSamples (tempo190xg::thiefSong (2, 500, 500), beats) == flLate);
}

// Stairs and Pulse: a stair or pulse edge exactly on an FL tick (a tie of FL's Round) comes on that tick in FL (the clip's
// time lands just past the tie), not one tick later
TEST (tempo190xg_stairs_tie_falls_on_fls_side)
{
    using namespace lynx;
    for (const int rev : { 1, 2 })
    {
        auto song = Song::makeDefault();
        song.mode = PlayMode::song;
        song.bpm = 150.0;
        song.tempoRev = rev;
        song.flAutomationPpq = 96;
        song.playlist.clear();
        song.automations.clear();
        Automation a;
        a.target = { AutomationTargetKind::tempo, 0 };
        // FL: Stairs, tension -0.5 on the end point (LYNX's sign: +0.5 on the start point): 16 stairs, the first edge at
        // the segment's start (x = 0: Round (0.5))
        a.points = { { 0, valueFromTempo (150.0) }, { 4 * ppq, valueFromTempo (150.0), 0.5f, (std::uint8_t) flcurve::stairs }, { 36 * ppq, valueFromTempo (60.0) } };
        song.automations.push_back (a);
        Clip c;
        c.kind = ClipKind::automation;
        c.automation = 0;
        c.length = 40 * ppq;
        song.playlist.push_back (c);
        const auto atStart = tempomap::tempoAt (song, 4.0 * ppq);
        if (rev == 2)
            CHECK (atStart < 149.0); // (FL: the first stair down from the segment's first tick)
        else
            CHECK (std::abs (atStart - 150.0) < 1.0e-3);
    }
}
