// Round 190zk (round 190zh's owner decision 1): a mixer slot that an automation clip switches on or off crossfades as
// LYNX's own switch does while the LYNX extra "mixer.automatedSlotFade" is on (the default); off (and in FL-exact) it
// steps at once, as FL's setter does (core/Pdc.h automatedSlotFade).

namespace engine190zk
{
// round 190zh's one-channel song with a driven Distortion on insert 1 and a clip on its switch: on for the first half of
// the song, off for the second
inline lynx::Song switchedHalfway()
{
    using namespace lynx;
    auto s = engine190zh::base (true);
    const auto length = s.playlist[0].length;
    Automation a;
    a.name = "Switch";
    a.target = { AutomationTargetKind::effectEnabled, 1, 0, 0 };
    AutomationPoint p0, p1, p2, p3;
    p0.tick = 0;
    p0.value = 1.0f;
    p1.tick = length / 2 - 1;
    p1.value = 1.0f;
    p2.tick = length / 2;
    p2.value = 0.0f;
    p3.tick = length;
    p3.value = 0.0f;
    a.points = { p0, p1, p2, p3 };
    s.automations.push_back (a);
    Clip k;
    k.kind = ClipKind::automation;
    k.automation = (int) s.automations.size() - 1;
    k.track = 1;
    k.start = 0;
    k.length = length;
    s.playlist.push_back (k);
    return s;
}

// restores the extra's value when a check leaves
struct FadeSwitch
{
    bool was = lynx::automatedSlotFade().load();
    explicit FadeSwitch (bool on) { lynx::automatedSlotFade().store (on); }
    ~FadeSwitch() { lynx::automatedSlotFade().store (was); }
};
} // namespace engine190zk

TEST (engine190zk_automated_slot_switch_fades_or_steps)
{
    using namespace lynx;
    using issue311::render;
    CHECK (automatedSlotFade().load()); // (the default: on)
    CHECK (extras::defaultOn ("mixer.automatedSlotFade") && ! extras::flExactOn ("mixer.automatedSlotFade"));

    auto onSong = engine190zh::base (true);
    auto offSong = engine190zh::base (true);
    offSong.mixer[1].effects[0].enabled = false;
    const auto on = render (onSong), off = render (offSong);

    // where the switched song leaves the slot-on render, and how many samples it is neither the slot on nor off after that
    struct Seen
    {
        std::size_t first = 0, between = 0;
        bool offAfter = true;
    };
    auto look = [&] (const issue311::Rendered& r) {
        Seen s;
        s.first = r.left.size();
        for (std::size_t i = 0; i < r.left.size(); ++i)
            if (r.left[i] != on.left[i] || r.right[i] != on.right[i])
            {
                s.first = i;
                break;
            }
        for (std::size_t i = s.first; i < r.left.size(); ++i)
        {
            const auto isOff = r.left[i] == off.left[i] && r.right[i] == off.right[i];
            const auto isOn = r.left[i] == on.left[i] && r.right[i] == on.right[i];
            if (! isOff && ! isOn)
                ++s.between;
            if (i >= s.first + 1000 && ! isOff)
                s.offAfter = false;
        }
        return s;
    };

    Seen faded, stepped;
    {
        const engine190zk::FadeSwitch fade (true);
        faded = look (render (engine190zk::switchedHalfway()));
    }
    {
        const engine190zk::FadeSwitch step (false);
        stepped = look (render (engine190zk::switchedHalfway()));
    }
    std::printf ("  automated slot switch: fade at %zu, %zu samples between; step at %zu, %zu between\n", faded.first, faded.between,
                 stepped.first, stepped.between);
    // both switch at the same place, in the song's middle
    CHECK (faded.first == stepped.first && faded.first > on.left.size() / 8 && faded.first < on.left.size());
    // the extra on: a crossfade of switchFadeSamples (141 at 44.1 kHz), then the slot off
    CHECK (faded.between >= 100 && faded.between <= (std::size_t) switchFadeSamples (issue311::rate) + 1);
    CHECK (faded.offAfter);
    // off: FL's step, the slot off from the first changed sample on, bit for bit
    CHECK (stepped.between == 0);
    CHECK (stepped.offAfter);

    // a song without a clip on the switch renders the same with the extra off (only clip-driven switches step)
    {
        const engine190zk::FadeSwitch step (false);
        const auto again = render (onSong);
        CHECK (again.left == on.left && again.right == on.right);
    }
}

// Round 190zk (audit E-dither e6798c): the export dither keeps digital silence at zero (auto-blank), in one call or cut
// into blocks, and dithers the music as before
TEST (engine190zk_dither_auto_blank)
{
    const auto make = [] {
        std::vector<float> v (6000, 0.0f);
        for (int i = 0; i < 1000; ++i)
            v[(std::size_t) i] = 0.25f * (float) std::sin ((double) i * 0.05); // (sin 0 = 0: a lone zero inside sound)
        for (int i = 4000; i < 6000; ++i)
            v[(std::size_t) i] = 0.25f * (float) std::sin ((double) i * 0.07);
        return v;
    };
    for (const auto block : { 6000, 512, 7 })
        for (const auto shaping : { true, false })
        {
            lynx::Dither d (16, shaping);
            auto v = make();
            for (int done = 0; done < 6000; done += block)
                d.process (v.data() + done, std::min (block, 6000 - done), 0);
            const auto bias = d.writerBias();
            // the silence 1000..3999: at most its first blankAfter − 1 samples dithered, the rest exact (the writer's zero)
            int blank = 0;
            for (int i = 1000; i < 4000; ++i)
                blank += v[(std::size_t) i] == bias ? 1 : 0;
            CHECK (blank >= 3000 - (lynx::Dither::blankAfter - 1));
            for (int i = 1000 + lynx::Dither::blankAfter; i < 4000; ++i)
                CHECK (v[(std::size_t) i] == bias);
            // the music: dithered (on the grid, never left at the plain value), the lone zero at 0 too
            int moved = 0;
            for (int i = 4000; i < 6000; ++i)
            {
                const auto steps = (v[(std::size_t) i] - bias) * 32768.0f;
                CHECK (std::abs (steps - std::round (steps)) < 1e-3f);
                moved += std::abs ((double) v[(std::size_t) i] - bias - 0.25 * std::sin ((double) i * 0.07)) > 1.0e-6 ? 1 : 0;
            }
            CHECK (moved > 1900);
        }
    // a silent run shorter than blankAfter is dithered as before
    {
        lynx::Dither a (16), b (16);
        std::vector<float> x (200), y (200);
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = y[i] = (i >= 50 && i < 50 + lynx::Dither::blankAfter - 1) ? 0.0f : 0.1f;
        a.process (x.data(), 200, 0);
        int dithered = 0;
        for (int i = 50; i < 50 + lynx::Dither::blankAfter - 1; ++i)
            dithered += x[(std::size_t) i] != a.writerBias() ? 1 : 0;
        CHECK (dithered > 0);
    }
}

// Round 190zk (audit M-pdcReplan 31f7b4, issue #427): an edit that inserts or moves a channel or a mixer track while the
// song plays must not re-plan the delay compensation of the units it did not change. Two tone channels, A on insert 1
// behind a latent slot (Emphasizer, 88 samples at 44.1 kHz) and B on insert 2 (its path waits 88 samples for A's): the
// live engine's rebuild (movePdcLines on) swaps in mid-song; the output must go on as the unedited song's does.
namespace engine190zk
{
inline lynx::Song pdcSong()
{
    using namespace lynx;
    auto a = issue311::sampler();
    a.mixerTrack = 1;
    a.uid = 101;
    auto b = issue311::sampler();
    b.name = "B";
    b.mixerTrack = 2;
    b.uid = 102;
    auto s = issue311::song (a);
    s.mode = PlayMode::song;
    s.channels.push_back (b);
    auto notes = s.patterns[0].notes;
    for (auto n : notes)
    {
        n.channel = 1;
        n.key += 3;
        s.patterns[0].notes.push_back (n);
    }
    std::stable_sort (s.patterns[0].notes.begin(), s.patterns[0].notes.end(), [] (const Note& x, const Note& y) { return x.start < y.start; });
    while (s.mixer.size() < 3)
        s.mixer.emplace_back();
    s.mixer[1].effects.push_back (makeEffectSlot (EffectKind::emphasizer));
    return s;
}

// renders `seconds` of s0, swapping in a state built from s1 (the previous state: s0's, as the live engine publishes an
// edit) after `swapBlock` blocks
inline issue311::Rendered renderSwap (const lynx::Song& s0, const lynx::Song& s1, int swapBlock, double seconds = 3.0)
{
    using namespace lynx;
    const int block = 256;
    RackState::Factories f;
    f.samples = [] (const std::string&) { return issue311::tone(); };
    f.movePdcLines = true;
    auto st0 = RackState::build (s0, nullptr, issue311::rate, f);
    std::unique_ptr<const RackState> st1;
    RackRenderer r;
    r.prepare (issue311::rate, block);
    const auto blocks = (int) (seconds * issue311::rate / block);
    issue311::Rendered out;
    out.left.resize ((std::size_t) blocks * (std::size_t) block);
    out.right.resize (out.left.size());
    const auto tps = ticksPerSample (s0.bpm, issue311::rate);
    for (int k = 0; k < blocks; ++k)
    {
        if (k == swapBlock)
            st1 = RackState::build (s1, st0.get(), issue311::rate, f);
        r.process (k >= swapBlock ? st1.get() : st0.get(), true, (double) k * block * tps, block, out.left.data() + (std::size_t) k * (std::size_t) block,
                   out.right.data() + (std::size_t) k * (std::size_t) block);
    }
    return out;
}
} // namespace engine190zk

TEST (engine190zk_pdc_kept_when_units_move)
{
    using namespace lynx;
    using engine190zk::pdcSong;
    using engine190zk::renderSwap;
    const auto s0 = pdcSong();
    const int swap = 100; // (blocks: 0.58 s, the first notes sound)
    const auto plain = renderSwap (s0, s0, swap);
    // (the latent slot is heard: B's path is held back for it)
    {
        auto noFx = s0;
        noFx.mixer[1].effects.clear();
        CHECK (issue311::change (plain, renderSwap (noFx, noFx, swap)) > 1.0e-3);
    }
    // a rebuild with no edit goes on bit for bit
    {
        const auto straight = issue311::render (s0);
        CHECK (plain.left == straight.left && plain.right == straight.right);
    }

    // (a) a silent channel inserted before A and B (their indices move by one, their uids stay)
    auto inserted = s0;
    {
        auto c = issue311::sampler();
        c.name = "New";
        c.uid = 100;
        c.mixerTrack = 0;
        inserted.channels.insert (inserted.channels.begin(), c);
        for (auto& n : inserted.patterns[0].notes)
            ++n.channel;
    }
    // (b) an empty insert put in before insert 1 (A and B move to 2 and 3, with A's slot)
    auto track = s0;
    {
        track.mixer.insert (track.mixer.begin() + 1, MixerTrack {});
        for (auto& c : track.channels)
            c.mixerTrack += c.mixerTrack >= 1 ? 1 : 0;
    }
    // (c) inserts 1 and 2 swapped (A on 2 with its slot, B on 1)
    auto moved = s0;
    {
        std::swap (moved.mixer[1], moved.mixer[2]);
        moved.channels[0].mixerTrack = 2;
        moved.channels[1].mixerTrack = 1;
    }
    const auto a = issue311::change (plain, renderSwap (s0, inserted, swap));
    const auto b = issue311::change (plain, renderSwap (s0, track, swap));
    const auto c = issue311::change (plain, renderSwap (s0, moved, swap));
    std::printf ("  PDC after a mid-song edit, change vs no edit: channel inserted %.3g, insert put in %.3g, inserts swapped %.3g\n", a, b, c);
    CHECK (a < 1.0e-6);
    CHECK (b < 1.0e-6);
    CHECK (c < 1.0e-6);
}

// Round 190zk (audit E-smartDisable a24bfd): a slot smart disable leaves out is marked asleep for the Mixer's LED; sound
// wakes it, and the mark goes
TEST (engine190zk_sleeping_slot_mark)
{
    using namespace lynx;
    auto s = engine190zh::base (true); // (a driven Distortion on insert 1, smart disable on: the default)
    CHECK (s.mixer[1].effects[0].smartDisable);
    auto state = RackState::build (s, nullptr, issue311::rate, [] (const std::string&) { return issue311::tone(); });
    RackRenderer r;
    r.prepare (issue311::rate, 256);
    std::vector<float> l (256), rr (256);
    const auto key = (std::size_t) 1 * maxEffectSlots + 0;
    // playing the notes: awake
    const auto tps = ticksPerSample (s.bpm, issue311::rate);
    for (int b = 0; b < 40; ++b)
        r.process (state.get(), true, (double) b * 256 * tps, 256, l.data(), rr.data());
    CHECK (! r.processTimes().slotAsleep (key));
    // stopped, silent for 3 s (past the 1-s hold): asleep
    for (int b = 0; b < (int) (3.0 * issue311::rate / 256); ++b)
        r.process (state.get(), false, 0.0, 256, l.data(), rr.data());
    CHECK (r.processTimes().slotAsleep (key));
    CHECK (! r.processTimes().slotAsleep (key + 1)); // (no slot there)
    // playing again from the start (sound at once): awake within the marks' margin
    for (int b = 0; b < 12; ++b)
        r.process (state.get(), true, (double) b * 256 * tps, 256, l.data(), rr.data());
    CHECK (! r.processTimes().slotAsleep (key));
}
