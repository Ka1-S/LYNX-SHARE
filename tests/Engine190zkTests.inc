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
