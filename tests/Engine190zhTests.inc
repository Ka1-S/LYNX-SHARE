// Round 190zh (audit 0.1.35 C-automation a324c5, the rest after 190zc's stereo separation): FL's effect slot switch
// (0x1F00), the track EQ (0x1FD0 + quantity · 8 + band), the master pitch (0x40000002) and the main swing (0x40000001) are
// automation targets. FL's setter maps a clip value v to min + Round (Round (v · 2^30) · 2^-30 · (max − min)), Round to
// even (FLEngine 0x1046a70; REA_rodada190zh). Each kind is new in 0.1.35: no older project holds one.

#include "core/ContentShare.h"

namespace engine190zh
{
// issue311's one-channel song on insert 1, plus a clip holding `value` on `target` the whole song (none when value < 0)
inline lynx::Song withClip (const lynx::AutomationTarget& target, float value, lynx::Song s)
{
    using namespace lynx;
    if (value < 0.0f)
        return s;
    Automation a;
    a.name = "Clip";
    a.target = target;
    AutomationPoint p0, p1;
    p0.tick = 0;
    p0.value = value;
    p1.tick = s.playlist[0].length;
    p1.value = value;
    a.points = { p0, p1 };
    s.automations.push_back (a);
    Clip k;
    k.kind = ClipKind::automation;
    k.automation = (int) s.automations.size() - 1;
    k.track = 1;
    k.start = 0;
    k.length = s.playlist[0].length;
    s.playlist.push_back (k);
    return s;
}

inline lynx::Song base (bool withEffect = false)
{
    using namespace lynx;
    auto c = issue311::sampler();
    c.mixerTrack = 1;
    auto s = issue311::song (c);
    s.mode = PlayMode::song;
    while (s.mixer.size() < 2)
        s.mixer.emplace_back();
    if (withEffect)
    {
        auto fx = makeEffectSlot (EffectKind::distortion);
        fx.params[0] = 0.9f; // (driven: the slot is heard)
        s.mixer[1].effects.push_back (fx);
    }
    return s;
}
} // namespace engine190zh

TEST (engine190zh_fl_setter_law)
{
    using namespace lynx;
    // the slot switch: on only above 0.5 (0.5 · 2^30 · 2^-30 = 0.5, Round to even = 0)
    CHECK (! fltarget::slotOn (0.0f) && ! fltarget::slotOn (0.5f) && fltarget::slotOn (0.5000001f) && fltarget::slotOn (1.0f));
    CHECK (! fltarget::slotOn (0.49f));
    // master pitch ±1200 cents, integers
    CHECK (fltarget::masterPitchCents (0.5f) == 0.0f && fltarget::masterPitchCents (1.0f) == 1200.0f && fltarget::masterPitchCents (0.0f) == -1200.0f);
    CHECK (fltarget::masterPitchCents (0.75f) == 600.0f);
    CHECK (fltarget::masterPitchCents (0.50002f) == 0.0f); // (0.048 cents rounds away)
    // swing 0…128
    CHECK (fltarget::swingAmount (0.5f) == 0.5f && fltarget::swingAmount (1.0f) == 1.0f && fltarget::swingAmount (0.0f) == 0.0f);
    CHECK (fltarget::swingAmount (0.25f) == 0.25f);
    // EQ: gain ±1800 hundredths of a dB, frequency 0…65536 on FL's 101^x curve (5777 → 90.3 Hz, 33145 → 1500 Hz)
    CHECK (std::abs (fltarget::eqFromValue (fltarget::eqParam (0, 1), 0.5f)) < 1e-6f);
    CHECK (std::abs (fltarget::eqFromValue (fltarget::eqParam (0, 1), 1.0f) - 18.0f) < 1e-5f);
    CHECK (std::abs (fltarget::eqHz (33145) - 1500.0f) < 0.5f && std::abs (fltarget::eqHz (5777) - 90.3f) < 0.2f);
    CHECK (std::abs (fltarget::eqFromValue (fltarget::eqParam (2, 0), 0.25f) - 0.25f) < 1e-6f);
    // a quantity's own value goes back to the same reading (a clip made from the knob plays what the knob has)
    for (const auto hz : { 90.0f, 1500.0f, 8000.0f })
        CHECK (std::abs (fltarget::eqFromValue (fltarget::eqParam (1, 0), fltarget::eqToValue (fltarget::eqParam (1, 0), hz)) - hz) < hz * 2.0e-4f);
    for (const auto db : { -18.0f, -3.5f, 0.0f, 6.0f })
        CHECK (std::abs (fltarget::eqFromValue (fltarget::eqParam (0, 2), fltarget::eqToValue (fltarget::eqParam (0, 2), db)) - db) < 1e-4f);
}

TEST (engine190zh_song_values)
{
    using namespace lynx;
    auto s = engine190zh::base (true);
    const AutomationTarget on { AutomationTargetKind::effectEnabled, 1, 0, 0 };
    CHECK (s.targetValue (on) == 1.0f);
    CHECK (s.setTargetValue (on, 0.5f) && ! s.mixer[1].effects[0].enabled);
    CHECK (s.targetValue (on) == 0.0f);
    CHECK (s.setTargetValue (on, 0.6f) && s.mixer[1].effects[0].enabled);
    CHECK (! s.setTargetValue ({ AutomationTargetKind::effectEnabled, 1, 5, 0 }, 1.0f));
    const AutomationTarget gain { AutomationTargetKind::mixerEq, 1, 0, fltarget::eqParam (0, 1) };
    CHECK (s.setTargetValue (gain, 1.0f) && std::abs (s.mixer[1].eq.gainDb[1] - 18.0f) < 1e-5f);
    CHECK (std::abs (s.targetValue (gain) - 1.0f) < 1e-6f);
    CHECK (! s.setTargetValue ({ AutomationTargetKind::mixerEq, 1, 0, 9 }, 1.0f));
    CHECK (s.setTargetValue ({ AutomationTargetKind::masterPitch, 0, 0, 0 }, 0.25f) && s.masterPitch == -600.0f);
    CHECK (std::abs (s.targetValue ({ AutomationTargetKind::masterPitch, 0, 0, 0 }) - 0.25f) < 1e-6f);
    CHECK (s.setTargetValue ({ AutomationTargetKind::swing, 0, 0, 0 }, 0.75f) && s.swing == 0.75f);
    // the slot's switch follows its slot when slots move or go
    s.mixer[1].effects.push_back (s.mixer[1].effects[0]);
    Automation a;
    a.target = on;
    s.automations.push_back (a);
    s.swapEffectSlots (1, 0, 1);
    CHECK (s.automations.back().target.slot == 1);
    s.removeEffectSlot (1, 1);
    CHECK (s.automations.back().target.kind == AutomationTargetKind::none);
}

TEST (engine190zh_fl_import_ids)
{
    using namespace lynx;
    const std::map<int, int> channels { { 0, 0 } };
    auto targetOf = [&] (std::uint32_t raw) { flp::ControlId id; id.raw = raw; return automationTargetFor (id, channels, 4); };
    const auto mixer = [] (int track, int slot, int p) { return 0x70000000u + ((std::uint32_t) track << 22) + ((std::uint32_t) slot << 16) + (std::uint32_t) p; };
    CHECK (targetOf (0x40000001u).kind == AutomationTargetKind::swing);
    CHECK (targetOf (0x40000002u).kind == AutomationTargetKind::masterPitch);
    const auto on = targetOf (mixer (2, 3, 0x1F00));
    CHECK (on.kind == AutomationTargetKind::effectEnabled && on.index == 2 && on.slot == 3);
    const auto freq = targetOf (mixer (1, 0, 0x1FD9)); // (frequency of band 1)
    CHECK (freq.kind == AutomationTargetKind::mixerEq && freq.index == 1 && freq.param == fltarget::eqParam (1, 1));
    const auto width = targetOf (mixer (1, 0, 0x1FE2));
    CHECK (width.kind == AutomationTargetKind::mixerEq && width.param == fltarget::eqParam (2, 2));
    CHECK (targetOf (mixer (1, 0, 0x1FD3)).kind == AutomationTargetKind::none); // (bands 3…7 do not exist)
    // the raw ranges of their pattern events / song-start values
    flp::ControlId id;
    id.raw = 0x40000002u;
    CHECK (flRawRange (id, {}) == (std::optional<std::pair<int, int>> { std::pair { -1200, 1200 } }));
    id.raw = 0x40000001u;
    CHECK (flRawRange (id, {}) == (std::optional<std::pair<int, int>> { std::pair { 0, 128 } }));
    id.raw = mixer (1, 0, 0x1FD0);
    CHECK (flRawRange (id, {}) == (std::optional<std::pair<int, int>> { std::pair { -1800, 1800 } }));
    id.raw = mixer (1, 0, 0x1FDA);
    CHECK (flRawRange (id, {}) == (std::optional<std::pair<int, int>> { std::pair { 0, 65536 } }));
    id.raw = mixer (1, 2, 0x1F00);
    CHECK (flRawRange (id, {}) == (std::optional<std::pair<int, int>> { std::pair { 0, 1 } }));
}

TEST (engine190zh_clips_play_as_the_values_they_set)
{
    using namespace lynx;
    using issue311::change;
    using issue311::render;
    using engine190zh::base;
    using engine190zh::withClip;

    // master pitch: a clip at +600 cents plays as the knob at +600; at 0 (0.5) as no clip, bit for bit
    {
        const AutomationTarget t { AutomationTargetKind::masterPitch, 0, 0, 0 };
        auto knob = base();
        knob.masterPitch = 600.0f;
        const auto none = render (base());
        const auto clip = render (withClip (t, 0.75f, base()));
        std::printf ("  master pitch clip vs knob: %.3g, vs none %.3g\n", change (render (knob), clip), change (none, clip));
        CHECK (change (render (knob), clip) < 1.0e-6);
        CHECK (change (none, clip) > 1.0e-2);
        const auto zero = render (withClip (t, 0.5f, base()));
        CHECK (zero.left == none.left && zero.right == none.right);
    }
    // main swing: a clip at 0.8 (raw 102 → 102 / 128) plays as the song's swing at that value
    {
        const AutomationTarget t { AutomationTargetKind::swing, 0, 0, 0 };
        auto knob = base();
        knob.swing = fltarget::swingAmount (0.8f);
        const auto clip = render (withClip (t, 0.8f, base()));
        std::printf ("  swing clip vs knob: %.3g, vs none %.3g\n", change (render (knob), clip), change (render (base()), clip));
        CHECK (change (render (knob), clip) < 1.0e-6);
        CHECK (change (render (base()), clip) > 1.0e-3);
        const auto zero = render (withClip (t, 0.0f, base()));
        const auto none = render (base());
        CHECK (zero.left == none.left && zero.right == none.right);
    }
    // the track EQ: a clip on band 2's gain at +6 dB plays as the knob at +6 dB; at the knob's own value (0 dB) as no clip
    {
        const AutomationTarget t { AutomationTargetKind::mixerEq, 1, 0, fltarget::eqParam (0, 1) };
        auto knob = base();
        knob.mixer[1].eq.gainDb[1] = 6.0f;
        const auto v = fltarget::eqToValue (t.param, 6.0f);
        CHECK (std::abs (fltarget::eqFromValue (t.param, v) - 6.0f) < 1e-6f);
        const auto clip = render (withClip (t, v, base()));
        std::printf ("  EQ gain clip vs knob: %.3g, vs none %.3g\n", change (render (knob), clip), change (render (base()), clip));
        CHECK (change (render (knob), clip) < 1.0e-6);
        CHECK (change (render (base()), clip) > 1.0e-3);
        const auto flat = render (withClip (t, 0.5f, base()));
        const auto none = render (base());
        CHECK (flat.left == none.left && flat.right == none.right);
        // a clip on the frequency alone of a band the track already boosts moves it
        auto boosted = base();
        boosted.mixer[1].eq.gainDb[1] = 6.0f;
        const AutomationTarget hz { AutomationTargetKind::mixerEq, 1, 0, fltarget::eqParam (1, 1) };
        auto moved = boosted;
        moved.mixer[1].eq.hz[1] = fltarget::eqFromValue (hz.param, 0.2f);
        CHECK (change (render (moved), render (withClip (hz, 0.2f, boosted))) < 1.0e-6);
    }
    // the slot switch: a clip at 0 (and at 0.5, FL's Round to even) plays as the slot off; at 1 as no clip, bit for bit
    {
        const AutomationTarget t { AutomationTargetKind::effectEnabled, 1, 0, 0 };
        auto off = base (true);
        off.mixer[1].effects[0].enabled = false;
        const auto offR = render (off);
        const auto none = render (base (true));
        std::printf ("  slot heard: %.3g\n", change (none, offR));
        CHECK (change (none, offR) > 1.0e-3);
        CHECK (change (offR, render (withClip (t, 0.0f, base (true)))) < 1.0e-6);
        CHECK (change (offR, render (withClip (t, 0.5f, base (true)))) < 1.0e-6);
        const auto on = render (withClip (t, 1.0f, base (true)));
        CHECK (on.left == none.left && on.right == none.right);
        // and a slot saved off that its clip turns on plays as the slot on
        CHECK (change (none, render (withClip (t, 1.0f, off))) < 1.0e-6);
    }
}

TEST (engine190zh_swing_clip_moves_notes_from_its_place)
{
    using namespace lynx;
    // sixteenths for two bars; a swing clip at 100 % from bar 2 on: only the off-beat sixteenths of bar 2 move
    auto s = Song::makeDefault();
    s.mode = PlayMode::song;
    s.bpm = 120.0;
    s.channels = { issue311::sampler() };
    s.patterns.resize (1);
    const auto step = (std::int64_t) ticksPerStep, bar = 16 * step;
    std::vector<Note> notes;
    for (int k = 0; k < 32; ++k)
    {
        Note n;
        n.start = k * step;
        n.length = step / 2;
        n.channel = 0;
        n.key = 60;
        notes.push_back (n);
    }
    s.patterns[0].notes = notes;
    s.patterns[0].lengthTicks = 2 * bar;
    Clip clip;
    clip.pattern = 0;
    clip.start = 0;
    clip.length = 2 * bar;
    s.playlist = { clip };
    Automation a;
    a.target = { AutomationTargetKind::swing, 0, 0, 0 };
    AutomationPoint p0, p1;
    p0.tick = 0;
    p0.value = 1.0f;
    p1.tick = bar;
    p1.value = 1.0f;
    a.points = { p0, p1 };
    s.automations.push_back (a);
    Clip k;
    k.kind = ClipKind::automation;
    k.automation = 0;
    k.track = 1;
    k.start = bar;
    k.length = bar;
    s.playlist.push_back (k);

    const auto index = makeScheduleIndex (s);
    CHECK (index.swingClips.size() == 1);
    CHECK (swingAt (s, &index, 0.0) == 0.0f && swingAt (s, &index, (double) bar) == 1.0f);
    CHECK (swingAt (s, &index, 3.0 * (double) bar) == 1.0f); // (after the clip: its last value holds)
    const auto tps = ticksPerSample (s.bpm, 48000.0);
    std::vector<double> ons;
    for (double t = 0.0; t < (double) (2 * bar + step); t += 512 * tps)
    {
        EventBuffer ev;
        scheduleSong (s, t, 512, tps, ev, t == 0.0, &index, false);
        for (const auto& e : ev)
            if (e.type == NoteEvent::Type::on && e.key == 60)
                ons.push_back (t + e.sampleOffset * tps);
    }
    CHECK (ons.size() == 32);
    if (ons.size() == 32)
        for (int n = 0; n < 32; ++n)
        {
            const auto nominal = (double) (n * step);
            const auto moved = n >= 16 && (n % 2) == 1 ? (double) step / 2.0 : 0.0; // (FL: half a step at 100 %)
            CHECK (std::abs (ons[(std::size_t) n] - (nominal + moved)) < 2.0 * tps + 1.0e-9);
        }
}

// Audit E-contentShare 30fb4a: core/ContentShare.h had no unit test (only --selftest's --sharetest). The fingerprint is
// pinned to values worked out apart (the same mixing in Python, 64-bit), so a compiler or platform that read it otherwise
// (another word order, a tail read past the end) fails here; the sharing of fonts by content is 190ks' test
// (own190ks), the samples' is the app's (SampleLibrary, --selftest).
TEST (engine190zh_content_share_fingerprint)
{
    using lynx::contentshare::hashBytes;
    const unsigned char abc0[] { 'a', 'b', 'c', 0 };
    unsigned char counting[64];
    for (int k = 0; k < 64; ++k)
        counting[k] = (unsigned char) k;
    CHECK (hashBytes ("", 0) == 0xda1470c8e28fc2eeull);
    CHECK (hashBytes ("abc", 3) == 0x400dde3ecb9a392eull);
    CHECK (hashBytes (abc0, 4) == 0x86ea21ce7c10450eull); // (a zero byte more is other content)
    CHECK (hashBytes ("LYNX SHARE content", 18) == 0x20d3cdd6906ca4b9ull);
    CHECK (hashBytes (counting, 64) == 0x54e44e84476b1d7dull);
    CHECK (hashBytes ("abc", 3, 0xC2B2AE3D27D4EB4Full) == 0x477c508308f17583ull); // (the second print's seed)
    // one bit anywhere changes it; the same bytes at another address do not
    std::vector<unsigned char> a (4099, 7), b = a;
    const auto ha = hashBytes (a.data(), a.size());
    CHECK (hashBytes (b.data(), b.size()) == ha);
    for (const auto at : { (std::size_t) 0, (std::size_t) 4095, (std::size_t) 4098 })
    {
        b[at] ^= 1u;
        CHECK (hashBytes (b.data(), b.size()) != ha);
        b[at] ^= 1u;
    }
    std::vector<unsigned char> shifted (a.size() + 1);
    std::memcpy (shifted.data() + 1, a.data(), a.size());
    CHECK (hashBytes (shifted.data() + 1, a.size()) == ha);
    CHECK (lynx::contentshare::enabled() == (std::getenv ("LYNX_CONTENT_SHARE") == nullptr || std::getenv ("LYNX_CONTENT_SHARE")[0] != '0'));
}

// Audit E-threading / E-determinism (190zh's rows): clips on the four new targets keep the render the same bit for bit
// whatever the worker count (round 190kz's 35-channel song, 13 inserts with routes), in device blocks of 256 and 441:
// the slot switch, the EQ and the swing are read on the serial plan / the scheduler, the master pitch per channel
TEST (engine190zh_new_targets_render_the_same_on_any_thread_count)
{
    using namespace lynx;
    const sched190lv::Guard guard;
    auto s = sched190kz::song (false);
    auto fx = makeEffectSlot (EffectKind::distortion);
    fx.params[0] = 0.9f;
    s.mixer[4].effects.push_back (fx);
    const auto ticks = (std::int64_t) (ticksPerSample (s.bpm, 48000.0) * 2.0 * 48000.0);
    const auto clipOn = [&] (AutomationTarget t, float from, float to) {
        Automation a;
        a.name = "190zh";
        a.target = t;
        AutomationPoint p0, p1;
        p0.tick = 0;
        p0.value = from;
        p1.tick = ticks;
        p1.value = to;
        a.points = { p0, p1 };
        s.automations.push_back (a);
        Clip k;
        k.kind = ClipKind::automation;
        k.automation = (int) s.automations.size() - 1;
        k.track = 40 + (int) s.automations.size() % 8;
        k.start = 0;
        k.length = ticks;
        s.playlist.push_back (k);
    };
    clipOn ({ AutomationTargetKind::effectEnabled, 4, (int) s.mixer[4].effects.size() - 1, 0 }, 1.0f, 0.0f); // (off half-way)
    clipOn ({ AutomationTargetKind::mixerEq, 3, 0, fltarget::eqParam (0, 1) }, 0.5f, 1.0f);
    clipOn ({ AutomationTargetKind::masterPitch, 0, 0, 0 }, 0.5f, 0.6f);
    clipOn ({ AutomationTargetKind::swing, 0, 0, 0 }, 0.0f, 1.0f);
    for (const auto block : { 256, 441 })
    {
        const auto alone = sched190lv::render (s, block, 0, "rounds=block,live=1");
        float peak = 0.0f;
        for (const auto v : alone.samples)
            peak = std::max (peak, std::abs (v));
        CHECK (peak > 1.0e-3f);
        for (const auto threads : { 1, 3 })
            CHECK (sched190lv::render (s, block, threads, "rounds=block,live=1").samples == alone.samples);
    }
}

// Audit E-determinism 8d1342: Reeverb 2's 1e-20 anti-denormal offset (FL's own, kept FL-exact) on silence gives a residue
// far below anything a file can hold (< 1e-18 ≈ −360 dBFS; 32-bit float files resolve ~−758 dB but every integer format
// and every DAC stops above −150 dB) and never a subnormal float, whatever the block size
TEST (engine190zh_reeverb2_silence_residue_is_inaudible_and_normal)
{
    using namespace lynx;
    for (const auto block : { 64, 256, 1024 })
    {
        const auto slot = makeEffectSlot (EffectKind::reeverb2);
        auto fx = makeEffect (slot);
        CHECK (fx != nullptr);
        if (fx == nullptr)
            return;
        fx->prepare (44100.0);
        std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
        float peak = 0.0f;
        int subnormal = 0;
        for (int done = 0; done < 44100 * 3; done += block)
        {
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            fx->process (l.data(), r.data(), block, slot.params, 120.0);
            for (int i = 0; i < block; ++i)
            {
                peak = std::max ({ peak, std::abs (l[(std::size_t) i]), std::abs (r[(std::size_t) i]) });
                subnormal += std::fpclassify (l[(std::size_t) i]) == FP_SUBNORMAL || std::fpclassify (r[(std::size_t) i]) == FP_SUBNORMAL;
            }
        }
        std::printf ("  Reeverb 2 on silence, block %d: peak %.3g (%.0f dBFS), subnormal %d\n", block, (double) peak,
                     peak > 0.0f ? 20.0 * std::log10 ((double) peak) : -999.0, subnormal);
        CHECK (peak < 1.0e-18f);
        CHECK (subnormal == 0);
    }
}
