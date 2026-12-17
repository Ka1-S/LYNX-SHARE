// Round 190zu-A (190zq's owner decision 1, item 1): RackState::unitSplit — in LYNX's own songs at revision 23 the automated
// values change at the grid points inside the units they drive, and every other unit renders the block whole, instead of
// the whole mix being cut into the automation's 128-sample pieces. Proven here: (1) units at revision 22 and FL projects
// keep the old law bit for bit; (2) a revision-23 song renders the same samples live, rendered ahead and on worker
// threads; (3) the moving values land where the old law put them (a song whose every unit is cut-invariant renders bit
// for bit as before, at any device block); (4) a unit nothing automates renders as in the song without automation.

#include "core/SynthPresets.h"

namespace engine190zuA
{
using namespace lynx;

struct Law // (RackState::unitSplit allowed or not for the snapshots built in this scope)
{
    bool was;
    explicit Law (bool on) : was (unitSplitEnabled().load()) { unitSplitEnabled().store (on); }
    ~Law() { unitSplitEnabled().store (was); }
};

inline AutomationPoint zuPoint (double beat, float value)
{
    AutomationPoint p;
    p.tick = (std::int64_t) (beat * ppq);
    p.value = value;
    return p;
}

// an automation with a clip over the first `beats` beats: a value moving between lo and hi every half beat
inline int zuAutomate (Song& s, AutomationTarget target, double beats, float lo, float hi, int row)
{
    Automation a;
    a.name = "Auto " + std::to_string (s.automations.size() + 1);
    a.target = target;
    for (int k = 0; k <= (int) (beats * 2.0); ++k)
        a.points.push_back (zuPoint (k * 0.5, k % 2 == 0 ? lo : hi + 0.05f * (float) (k % 3)));
    s.automations.push_back (a);
    Clip clip;
    clip.kind = ClipKind::automation;
    clip.automation = (int) s.automations.size() - 1;
    clip.track = row;
    clip.start = 0;
    clip.length = (std::int64_t) (beats * ppq);
    s.playlist.push_back (clip);
    return clip.automation;
}

inline void zuRevisions (Song& s, int rev)
{
    for (auto& c : s.channels)
        c.engineRev = rev;
    for (auto& t : s.mixer)
        for (auto& slot : t.effects)
            slot.engineRev = rev;
}

// renders `seconds` in device blocks of `block` (the app's callback, playing from the start); law: unitSplitEnabled()
// while the snapshot is built. pieces / points: the renderer's count of pieces played by the new law and points in them
struct Run
{
    issue311::Rendered out;
    bool unitSplit = false;
    std::uint64_t pieces = 0, points = 0;
};
inline Run zuRender (const Song& s, int block, double seconds, bool law, int workers = 0)
{
    Run run;
    std::unique_ptr<const RackState> state;
    {
        const Law scope (law);
        RackState::Factories f;
        f.samples = [] (const std::string&) { return issue311::tone(); };
        state = RackState::build (s, nullptr, issue311::rate, f);
    }
    run.unitSplit = state->unitSplit;
    std::unique_ptr<WorkerPool> pool = workers > 0 ? std::make_unique<WorkerPool> (workers) : nullptr;
    RackRenderer r;
    r.setWorkerPool (pool.get());
    r.prepare (issue311::rate, std::max (block, 512));
    MeterBank meters;
    LiveEventQueue live;
    const auto blocks = (int) (seconds * issue311::rate / block);
    run.out.left.assign ((std::size_t) blocks * (std::size_t) block, 0.0f);
    run.out.right.assign (run.out.left.size(), 0.0f);
    const auto tps = ticksPerSample (s.bpm, issue311::rate);
    for (int b = 0; b < blocks; ++b)
    {
        r.process (state.get(), true, (double) b * block * tps, block, run.out.left.data() + (std::size_t) b * (std::size_t) block,
                   run.out.right.data() + (std::size_t) b * (std::size_t) block, &live, &meters, nullptr);
        if (pool != nullptr)
            pool->park();
    }
    run.pieces = r.splitPieceCount();
    run.points = r.subPointCount();
    return run;
}

inline bool zuSame (const issue311::Rendered& a, const issue311::Rendered& b) { return a.left == b.left && a.right == b.right; }

inline double zuPeak (const issue311::Rendered& a)
{
    float p = 0.0f;
    for (std::size_t i = 0; i < a.left.size(); ++i)
        p = std::max ({ p, std::abs (a.left[i]), std::abs (a.right[i]) });
    return p;
}

// LYNX Synth channels (their engine is not cut-invariant: a piece cut elsewhere changes their samples)
inline Song synthSong()
{
    auto s = ra190gq::makeSong (4);
    s.bpm = 128.0;
    // (moving values on the targets this law covers: an insert's fader, a slot's parameter and mix, a route, a channel's
    // pan and volume, the Master's EQ)
    zuAutomate (s, { AutomationTargetKind::mixerVolume, 4, 0, 0 }, 16.0, 0.4f, 0.9f, 10);
    zuAutomate (s, { AutomationTargetKind::effectParam, 1, 0, 0 }, 16.0, 0.2f, 0.8f, 11);
    zuAutomate (s, { AutomationTargetKind::effectMix, 4, 1, 0 }, 16.0, 0.3f, 0.9f, 12);
    zuAutomate (s, { AutomationTargetKind::mixerSend, 3, 4, 0 }, 16.0, 0.2f, 0.8f, 13);
    zuAutomate (s, { AutomationTargetKind::channelPan, 2, 0, 0 }, 16.0, 0.1f, 0.9f, 14);
    zuAutomate (s, { AutomationTargetKind::channelVolume, 0, 0, 0 }, 16.0, 0.5f, 0.9f, 15);
    zuAutomate (s, { AutomationTargetKind::mixerEq, 0, 0, fltarget::eqParam (0, 1) }, 16.0, 0.3f, 0.7f, 16);
    // (and a LYNX Synth knob — the filter's cutoff — and a channel's pitch knob, set inside the channel's render)
    zuAutomate (s, { AutomationTargetKind::channelParam, 1, 0, synthparam::target (synthparam::cutoff) }, 16.0, 0.3f, 0.7f, 17);
    zuAutomate (s, { AutomationTargetKind::channelParam, 3, 0, channelPitchParam }, 16.0, 0.45f, 0.55f, 18);
    return s;
}

// one audio clip channel (the tone) on insert 1 with a Utility, routed to insert 2 and the Master; everything on its path
// renders the same samples however a block is cut, so only where the values change can tell the two laws apart
inline Song audioSong()
{
    auto s = issue311::song (issue311::sampler());
    s.mode = PlayMode::song;
    s.bpm = 120.0;
    s.playlist.clear();
    s.patterns[0].notes.clear();
    s.channels[0].instrument = InstrumentKind::audioClip;
    s.channels[0].name = "Audio";
    s.channels[0].mixerTrack = 1;
    while (s.mixer.size() < 3)
        s.mixer.emplace_back();
    s.mixer[1].effects.push_back (makeEffectSlot (EffectKind::utility));
    s.mixer[1].sends.push_back ({ 2, 0.5f, false });
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = 0;
    clip.track = 0;
    clip.start = 0;
    clip.length = 4 * ppq;
    s.playlist.push_back (clip);
    return s;
}
} // namespace engine190zuA

// (1) a song whose units are at revision 22, an FL project (FL's automation timing) and a render song that carries the old
// law play the whole-mix grid, bit for bit with the law switched off; the same song at revision 23 takes the new law
TEST (engine190zuA_revision_22_and_fl_projects_keep_the_old_law)
{
    using namespace lynx;
    using namespace engine190zuA;
    const auto s23 = synthSong();
    CHECK (unitSplitSong (s23));
    const auto on23 = zuRender (s23, 256, 1.5, true), off23 = zuRender (s23, 256, 1.5, false);
    CHECK (on23.unitSplit && ! off23.unitSplit);
    CHECK (on23.pieces > 0 && on23.points > 0 && off23.pieces == 0);
    CHECK (zuPeak (on23.out) > 0.01);
    const auto moved = issue311::change (off23.out, on23.out);
    std::printf ("  revision 23: the new law vs the old: change %.3g (pieces %llu, grid points %llu)\n", moved,
                 (unsigned long long) on23.pieces, (unsigned long long) on23.points);
    CHECK (moved > 0.0); // (LYNX Synth hears where its blocks are cut: the test can tell the laws apart)

    auto s22 = s23;
    zuRevisions (s22, 22);
    auto oneSlot = s23; // (one slot at 22 is enough)
    oneSlot.mixer[4].effects[0].engineRev = 22;
    auto oneChannel = s23;
    oneChannel.channels[5].engineRev = 22;
    auto fl = s23;
    fl.flAutomationPpq = 96;
    auto carried = s23;
    carried.automationChunks = true; // (a stem of a song that plays the grid)
    for (const auto* s : { &s22, &oneSlot, &oneChannel, &fl, &carried })
    {
        CHECK (! unitSplitSong (*s));
        const auto on = zuRender (*s, 256, 1.5, true), off = zuRender (*s, 256, 1.5, false);
        CHECK (! on.unitSplit && on.pieces == 0);
        CHECK (zuSame (on.out, off.out));
    }
    // (and what the law does not cover keeps the old one: the master pitch, a pitch bend, pattern events on either; pattern
    // events on what it covers change only where a piece is cut anyway: they keep the new law)
    auto pitch = s23;
    zuAutomate (pitch, { AutomationTargetKind::masterPitch, 0, 0, 0 }, 8.0, 0.4f, 0.6f, 20);
    CHECK (! unitSplitSong (pitch));
    auto bend = s23;
    zuAutomate (bend, { AutomationTargetKind::channelParam, 1, 0, midictl::pitchBendBase }, 8.0, 0.4f, 0.6f, 20);
    CHECK (! unitSplitSong (bend));
    const auto withLane = [&] (AutomationTarget target) {
        auto events = s23;
        PatternEvents lane;
        lane.target = target;
        for (int k = 0; k < 8; ++k)
        {
            PatternEvent e;
            e.tick = (std::int64_t) k * ppq / 2;
            e.value = k % 2 == 0 ? 0.3f : 0.8f;
            lane.events.push_back (e);
        }
        events.patterns[1].events.push_back (lane);
        return events;
    };
    CHECK (! unitSplitSong (withLane ({ AutomationTargetKind::masterPitch, 0, 0, 0 })));
    {
        const auto events = withLane ({ AutomationTargetKind::mixerVolume, 2, 0, 0 });
        CHECK (unitSplitSong (events));
        const auto on = zuRender (events, 256, 1.5, true);
        CHECK (on.unitSplit && on.pieces > 0);
        CHECK (issue311::change (on.out, on23.out) > 1.0e-4); // (the lane is heard)
    }
    auto sidechained = s23; // (a moving slot with a side input: its key is read at the piece's offsets)
    zuAutomate (sidechained, { AutomationTargetKind::effectParam, 2, 0, 1 }, 8.0, 0.4f, 0.6f, 21);
    CHECK (! unitSplitSong (sidechained));
}

// (2) live = render-ahead = worker threads = an export's blocks: the same samples at the same device block
TEST (engine190zuA_live_render_ahead_and_export_agree)
{
    using namespace lynx;
    using namespace engine190zuA;
    const auto song = synthSong();
    const Law law (true);
    for (const auto block : { 64, 441 })
    {
        const int blocks = (int) (1.2 * 44100.0 / block);
        for (const auto workers : { 0, 2 })
        {
            std::vector<float> l0, r0;
            ra190gq::renderPlain (song, blocks, block, 0.0, workers, l0, r0);
            for (const auto& liveSet : std::vector<std::vector<int>> { {}, { 2 } })
            {
                ra190gq::AheadRig rig (song, workers, liveSet);
                ra190gq::Callback cb (song, block, 0.0);
                std::vector<float> l1, r1;
                cb.run (blocks, l1, r1, [&] (double start, int n, double tps, float* a, float* b, int) { rig.block (cb, start, n, tps, a, b); });
                CHECK (rig.ahead.stats().engagements.load() >= 1);
                CHECK (ra190gq::same (l0, l1) && ra190gq::same (r0, r1));
                if (! ra190gq::same (l0, l1))
                    std::printf ("  render-ahead differs: block %d, %d workers, %d live\n", block, workers, (int) liveSet.size());
            }
        }
    }
    // an export's blocks of 512 from the start: the live engine at 512 (one thread or three) renders the same
    const auto one = zuRender (song, 512, 1.5, true, 0), three = zuRender (song, 512, 1.5, true, 2);
    CHECK (one.unitSplit && one.points > 0);
    CHECK (zuSame (one.out, three.out));
}

// (3) the moving values land at the grid points the old law changed them at: with every unit on the path cut-invariant
// (an audio clip, a Utility, the faders, a route, the track EQ), the new law renders the old law's samples bit for bit at
// any device block — the Utility's gain and mix, the insert's fader, the route, the channel's volume, the EQ and a Playlist
// automation lane moving
TEST (engine190zuA_values_land_on_the_old_grid)
{
    using namespace lynx;
    using namespace engine190zuA;
    auto s = audioSong();
    zuAutomate (s, { AutomationTargetKind::effectParam, 1, 0, 0 }, 8.0, 0.3f, 0.7f, 3);
    zuAutomate (s, { AutomationTargetKind::effectMix, 1, 0, 0 }, 8.0, 0.4f, 0.9f, 4);
    zuAutomate (s, { AutomationTargetKind::mixerVolume, 1, 0, 0 }, 8.0, 0.5f, 0.9f, 5);
    zuAutomate (s, { AutomationTargetKind::mixerSend, 1, 2, 0 }, 8.0, 0.2f, 0.8f, 6);
    zuAutomate (s, { AutomationTargetKind::channelVolume, 0, 0, 0 }, 8.0, 0.4f, 0.8f, 7);
    zuAutomate (s, { AutomationTargetKind::mixerEq, 2, 0, fltarget::eqParam (0, 1) }, 8.0, 0.3f, 0.7f, 8);
    zuAutomate (s, { AutomationTargetKind::mixerPan, 0, 0, 0 }, 8.0, 0.3f, 0.7f, 9);
    { // (and a Playlist automation lane, round 177b: insert 1's pan)
        Automation lane;
        lane.target = { AutomationTargetKind::mixerPan, 1, 0, 0 };
        for (int k = 0; k <= 16; ++k)
            lane.points.push_back (zuPoint (k * 0.5, k % 2 == 0 ? 0.2f : 0.8f));
        s.automations.push_back (lane);
        if (s.playlistTracks.size() < 12)
            s.playlistTracks.resize (12);
        s.playlistTracks[11].lanes.push_back ({ (int) s.automations.size() - 1, 0 });
    }
    auto still = s; // (the same without its clips: the values stand)
    still.playlist.erase (std::remove_if (still.playlist.begin(), still.playlist.end(), [] (const Clip& c) { return c.kind == ClipKind::automation; }),
                          still.playlist.end());
    for (const auto block : { 64, 256, 441, 512 })
    {
        const auto on = zuRender (s, block, 1.5, true), off = zuRender (s, block, 1.5, false);
        CHECK (on.unitSplit && ! off.unitSplit);
        CHECK (on.points > 0 || block <= 128); // (a block of 64 / 128 is one cell or less: no point falls inside one)
        CHECK (zuPeak (on.out) > 0.01);
        CHECK (zuSame (on.out, off.out));
        if (! zuSame (on.out, off.out))
            std::printf ("  block %d: the new law moved the values elsewhere: change %.3g\n", block, issue311::change (off.out, on.out));
        CHECK (issue311::change (on.out, zuRender (still, block, 1.5, true).out) > 1.0e-3); // (the clips are heard)
    }
}

// (4) a unit nothing automates renders as in the same song without automation: channel B and its insert (synth +
// effects, not cut-invariant) next to an insert whose Utility moves; only B's insert reaches the Master
TEST (engine190zuA_unautomated_units_render_as_without_automation)
{
    using namespace lynx;
    using namespace engine190zuA;
    auto s = ra190gq::makeSong (4);
    for (auto& t : s.mixer) // (only insert 4 — channel 4's, a bus with an EQ and a chorus — is heard)
        t.toMaster = false;
    for (auto& t : s.mixer)
        t.sends.clear();
    s.mixer[4].toMaster = true;
    s.mixer[1].effects.push_back (makeEffectSlot (EffectKind::utility));
    auto automated = s;
    zuAutomate (automated, { AutomationTargetKind::effectParam, 1, 1, 0 }, 16.0, 0.3f, 0.7f, 10);
    zuAutomate (automated, { AutomationTargetKind::mixerVolume, 2, 0, 0 }, 16.0, 0.3f, 0.7f, 11);
    zuAutomate (automated, { AutomationTargetKind::channelPan, 1, 0, 0 }, 16.0, 0.3f, 0.7f, 12);
    for (const auto block : { 256, 441 })
    {
        const auto plain = zuRender (s, block, 1.5, true);
        const auto on = zuRender (automated, block, 1.5, true), off = zuRender (automated, block, 1.5, false);
        CHECK (! plain.unitSplit && on.unitSplit && ! off.unitSplit);
        CHECK (zuPeak (plain.out) > 0.01);
        CHECK (zuSame (on.out, plain.out));
        const auto old = issue311::change (plain.out, off.out);
        std::printf ("  block %d: the unautomated insert with the old law's 128-sample pieces: change %.3g (new law: 0)\n", block, old);
        CHECK (old > 0.0); // (the old law cut it: the test can tell)
    }
}

// Round 190zu-A (ChannelDef::engineRev 23): LYNX Synth's noise oscillator draws from each voice's own generator, so a noise
// patch renders the same however the host cuts its blocks (before: the voices took turns on the channel's one generator
// per block — uncorrelated noise between block sizes, the new law's largest sound change in big200 / synth100). The old
// law stays at 22.
TEST (engine190zuA_synth_noise_is_the_same_at_any_block_size)
{
    using namespace lynx;
    using namespace engine190zuA;
    const auto presets = synthPresets();
    const auto noisy = std::find_if (presets.begin(), presets.end(), [] (const auto& p) {
        return std::any_of (p.second.osc.begin(), p.second.osc.end(), [] (const auto& o) { return o.wave == Waveform::noise && o.level > 0.0f; });
    });
    CHECK (noisy != presets.end());
    if (noisy == presets.end())
        return;
    auto s = ra190gq::makeSong (2);
    for (auto& c : s.channels)
        c.synth = noisy->second;
    for (const auto rev : { 23, 22 })
    {
        auto song = s;
        zuRevisions (song, rev);
        const auto a = zuRender (song, 128, 1.0, true), b = zuRender (song, 256, 1.0, true), c = zuRender (song, 441, 1.0, true);
        const auto ab = issue311::change (a.out, b.out), ac = issue311::change (a.out, c.out);
        std::printf ("  %s at revision %d: blocks 128 vs 256 change %.3g, vs 441 %.3g\n", noisy->first.c_str(), rev, ab, ac);
        CHECK (zuPeak (a.out) > 0.01);
        if (rev >= 23)
            CHECK (ab < 1.0e-3 && ac < 1.0e-3); // (what remains: float rounding where the blocks are cut, about -80 dB)
        else
            CHECK (ab > 0.1); // (the old law: each block size its own noise)
    }
}
