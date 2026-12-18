// Round 190yt (0.1.35 engine part 8): issue #502 (Levels adjustment Mod X / Y automation, channel revision 17), issue
// #479 (Swing on 8th notes, a LYNX extra) and the stopped live engine's quiet instruments (190yp's D3).

namespace engine190yt
{
// issue311's one-channel song with an automation clip on the channel's Levels adjustment Mod X (or Mod Y) offset: the
// clip holds the saved offset (value 0.5 = offset 0) for the first beat, then goes down to −1 (value 0) by the third
inline lynx::Song withModClip (lynx::ChannelDef c, int rev, int param = lynx::leveladjust::modX, bool clip = true)
{
    using namespace lynx;
    c.engineRev = rev;
    auto s = issue311::song (c);
    s.mode = PlayMode::song; // (the Playlist's automation clips play in Song mode)
    if (! clip)
        return s;
    Automation a;
    a.name = "Mod offset";
    a.target = { AutomationTargetKind::channelAdjust, 0, 0, param };
    const auto point = [] (std::int64_t tick, float value) {
        AutomationPoint p;
        p.tick = tick;
        p.value = value;
        return p;
    };
    // (it holds the saved offset for the first beat; as long as the pattern's clip, so the song's length stays the same)
    a.points = { point (0, 0.5f), point ((std::int64_t) ppq, 0.5f), point (2 * (std::int64_t) ppq, 0.0f), point (s.playlist[0].length, 0.0f) };
    s.automations.push_back (a);
    Clip k;
    k.kind = ClipKind::automation;
    k.automation = 0;
    k.track = 1;
    k.start = 0;
    k.length = s.playlist[0].length;
    s.playlist.push_back (k);
    return s;
}
} // namespace engine190yt

// Issue #502: FL adds the Levels adjustment's Mod X / Y offsets to the channel's Mod X / Y knob in one place
// (FUN_00fea140), so a clip on the offset moves the channel filter as the knob's own clip does. From revision 17 the
// rack binds such a clip and the 3x Osc / Sampler take it; a channel saved before keeps the old sound (the clip did
// nothing), and a clip that holds the saved offset sounds as no clip.
TEST (engine190yt_levels_mod_offsets_follow_their_automation)
{
    using namespace lynx;
    for (const auto& plain : { issue311::threeOsc(), issue311::sampler() })
        for (const auto param : { leveladjust::modX, leveladjust::modY })
        {
            auto c = plain;
            if (param == leveladjust::modY && c.instrument == InstrumentKind::sampler)
            {
                // (Mod Y offsets the resonance: a resonant filter below the tone's partials, so a lower one is heard)
                c.sampler.cutoff = 1500.0f;
                c.sampler.resonance = 0.8f;
            }
            const auto none = issue311::render (engine190yt::withModClip (c, 17, param, false));
            const auto old = issue311::render (engine190yt::withModClip (c, 16, param));
            const auto now = issue311::render (engine190yt::withModClip (c, 17, param));
            CHECK (! none.left.empty() && none.left.size() == now.left.size());
            CHECK (old.left == issue311::render (engine190yt::withModClip (c, 16, param, false)).left); // (revision 16: no effect)
            const auto moved = issue311::change (none, now);
            std::printf ("  #502 %s %s clip: change %.4f (revision 16: %.4f)\n", c.name.c_str(), param == leveladjust::modX ? "Mod X" : "Mod Y",
                         moved, issue311::change (none, old));
            if (param == leveladjust::modX || c.instrument == InstrumentKind::sampler)
                CHECK (moved > 0.01); // (the filter follows the clip)
            // the first beat: the clip at the saved offset, the same samples
            const auto head = (std::size_t) (0.45 * 44100.0);
            CHECK (std::equal (now.left.begin(), now.left.begin() + (std::ptrdiff_t) head, none.left.begin()));
        }

    // a clip that stays at the saved offset (value 0.5 = 0) renders as no clip, bit for bit
    for (const auto& c : { issue311::threeOsc(), issue311::sampler() })
    {
        auto s = engine190yt::withModClip (c, 17);
        for (auto& p : s.automations[0].points)
            p.value = 0.5f;
        CHECK (issue311::render (s).left == issue311::render (engine190yt::withModClip (c, 17, leveladjust::modX, false)).left);
    }

    // the rack binds Mod X / Y clips from revision 17 only (pan and volume as before)
    {
        auto s = engine190yt::withModClip (issue311::threeOsc(), 17);
        auto state = RackState::build (s, nullptr, 44100.0);
        CHECK (state->channelModAuto.size() == 1 && state->channelModAuto[0][0] == 0 && state->channelModAuto[0][1] < 0);
        auto o = engine190yt::withModClip (issue311::threeOsc(), 16);
        auto before = RackState::build (o, nullptr, 44100.0);
        CHECK (before->channelModAuto.size() == 1 && before->channelModAuto[0][0] < 0);
    }
}

// Issue #479 (LYNX extra, off by default): with Song::swingEighths the swing moves the off-beat eighths by FL's law on a
// grid of eighths (100 % = half an eighth later); off, the sixteenths as before (FL).
TEST (engine190yt_swing_on_eighths)
{
    using namespace lynx;
    const std::int64_t eighth = 2 * ticksPerStep;
    CHECK (scheduledSwing (0.5f, false) == 0.5f && scheduledSwing (0.0f, true) == 0.0f && scheduledSwing (1.0f, true) == 2.0f);
    // off (FL): an eighth's "and" never moves, the off-beat sixteenth does
    CHECK (swingDelay (eighth, 1.0f) == 0);
    CHECK (swingDelay (ticksPerStep, 1.0f) == ticksPerStep / 2);
    // on: the "and" moves by half an eighth at 100 %, by the knob and the channel's mix below; the sixteenths and the
    // beats stay; a note near the "and" moves by the same triangle as FL's sixteenths
    CHECK (swingDelay (eighth, scheduledSwing (1.0f, true)) == eighth / 2);
    CHECK (swingDelay (3 * eighth, scheduledSwing (1.0f, true)) == eighth / 2);
    CHECK (swingDelay (eighth, scheduledSwing (0.5f, true), 0.5f) == eighth / 8);
    CHECK (swingDelay (ticksPerStep, scheduledSwing (1.0f, true)) == 0);
    CHECK (swingDelay (0, scheduledSwing (1.0f, true)) == 0 && swingDelay (2 * eighth, scheduledSwing (1.0f, true)) == 0);
    CHECK (swingDelay (eighth + 10, scheduledSwing (1.0f, true)) == (eighth - 20) / 2);

    // the scheduler: a pattern's "and" plays half an eighth late with the switch on, on time with it off
    auto s = Song::makeDefault();
    s.channels.resize (1);
    s.patterns.resize (1);
    Note n;
    n.start = eighth;
    n.length = ticksPerStep;
    n.channel = 0;
    n.key = 60;
    s.patterns[0].notes = { n };
    s.patterns[0].lengthTicks = 4 * ppq;
    s.swing = 1.0f;
    for (const auto eighths : { false, true })
    {
        s.swingEighths = eighths;
        EventBuffer ev;
        schedulePatternLoop (s.patterns[0], s.patterns[0].lengthTicks, 0.0, 44100, ticksPerSample (s.bpm, 44100.0), ev,
                             scheduledSwing (s.swing, s.swingEighths), &s.channels.vec());
        int onAt = -1;
        for (const auto& e : ev)
            if (e.type == NoteEvent::Type::on)
                onAt = e.sampleOffset;
        const auto expected = (int) std::floor ((double) (eighth + (eighths ? eighth / 2 : 0)) / ticksPerSample (s.bpm, 44100.0));
        std::printf ("  #479 swing on eighths %s: the note on at sample %d (expected about %d)\n", eighths ? "on" : "off", onAt, expected);
        CHECK (std::abs (onAt - expected) <= 1);
    }
}

// 190yp's D3: stopped (the live engine's stopped sleep), a native instrument whose tail stays under −120 dB for a second
// sleeps; what it leaves out is never above −120 dB, a held key keeps it awake, and a new note plays at once.
TEST (engine190yt_stopped_quiet_instruments_sleep)
{
    using namespace lynx;
  for (const auto kind : { InstrumentKind::pocketSuperSaw, InstrumentKind::sakura })
  {
    auto s = Song::makeDefault();
    ChannelDef c;
    c.instrument = kind;
    s.channels = { c };
    s.patterns.resize (1);
    Note n;
    n.start = 0;
    n.length = ppq / 2;
    n.channel = 0;
    n.key = 48;
    n.velocity = 1.0f;
    s.patterns[0].notes = { n };
    s.patterns[0].lengthTicks = 4 * ppq;
    s.mode = PlayMode::pattern;
    const double rate = 44100.0;
    const int block = 256, playBlocks = (int) (0.5 * rate / block), stopBlocks = (int) (30.0 * rate / block);
    double sleptAt = -1.0, restedAt = -1.0; // (round 191a-C: the instrument may rest through the hold itself, idle())
    auto run = [&] (bool sleep, std::vector<float>& out) {
        auto state = RackState::build (s, nullptr, rate);
        RackRenderer r;
        r.prepare (rate, block);
        r.setStoppedSleep (sleep);
        std::vector<float> l (block), rr (block);
        double tick = 0.0;
        const auto tps = ticksPerSample (s.bpm, rate);
        for (int b = 0; b < playBlocks + stopBlocks; ++b)
        {
            const auto playing = b < playBlocks;
            r.process (state.get(), playing, tick, block, l.data(), rr.data());
            if (playing)
                tick += block * tps;
            out.insert (out.end(), l.begin(), l.end());
            if (sleep && sleptAt < 0.0 && r.channelQuietAsleep (*state, 0))
                sleptAt = (double) (b + 1) * block / rate;
            if (sleep && ! playing && restedAt < 0.0 && state->instruments[0] != nullptr && state->instruments[0]->idle())
                restedAt = (double) (b + 1) * block / rate;
            if (! sleep)
                CHECK (! r.channelQuietAsleep (*state, 0));
        }
    };
    std::vector<float> awake, asleep;
    run (false, awake);
    run (true, asleep);
    CHECK (awake.size() == asleep.size() && ! awake.empty());
    double worst = 0.0;
    std::size_t firstZero = asleep.size();
    for (std::size_t k = 0; k < asleep.size() && k < awake.size(); ++k)
        worst = std::max (worst, (double) std::abs (awake[k] - asleep[k]));
    for (std::size_t k = (std::size_t) playBlocks * block; k < asleep.size(); k += block)
        if (std::all_of (asleep.begin() + (std::ptrdiff_t) k, asleep.begin() + (std::ptrdiff_t) std::min (asleep.size(), k + (std::size_t) block),
                         [] (float v) { return v == 0.0f; })
            && ! std::all_of (awake.begin() + (std::ptrdiff_t) k, awake.begin() + (std::ptrdiff_t) std::min (awake.size(), k + (std::size_t) block),
                              [] (float v) { return v == 0.0f; }))
        {
            firstZero = k;
            break;
        }
    std::printf ("  D3 %s stopped: asleep from %.2f s (play 0.5 s), output zero earlier than awake from %.2f s, worst difference %.3g (−120 dB = 1e-6)\n",
                 kind == InstrumentKind::sakura ? "Sakura" : "Pocket SuperSaw", sleptAt, firstZero < asleep.size() ? (double) firstZero / rate : -1.0, worst);
    CHECK (worst < 1.0e-6);
    if (kind == InstrumentKind::pocketSuperSaw) // (its delay's 4 s hold: it sleeps by itself only after that; round 191a-C:
        // or it rests through the hold — idle() while nothing is heard, the rack skipping it — from the stop on)
        CHECK ((sleptAt > 0.0 && sleptAt < 4.5) || (restedAt > 0.0 && restedAt < 4.5));
  }
}

// 190yp's Sampler cost (81 % in FL's sinc, 31 % in its seeds): the seeds' four sines now run two at a time in SSE2's
// double lanes. Each lane must give the scalar polynomial's bits, over the whole range and near the reduction's edges.
TEST (engine190yt_sinc_seed_sines_are_the_scalar_bits)
{
    std::vector<double> x;
    std::uint64_t seed = 0x190e7ull;
    for (int i = 0; i < 400000; ++i)
    {
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        x.push_back ((double) (seed >> 11) * (1.0 / 9007199254740992.0) * 6.283185307179586);
    }
    for (const double edge : { 0.0, 1.5707963267948966, 3.141592653589793, 4.71238898038469, 6.283185307179585 })
        for (int u = -4; u <= 4; ++u)
            x.push_back (std::clamp (std::nextafter (edge, u < 0 ? 0.0 : 7.0) + u * 1e-16, 0.0, 6.2831853071795853));
    if (x.size() % 2 != 0)
        x.push_back (1.0);
    CHECK (lynx::flrs::polySinesMatch (x.data(), (int) x.size()));
}

// 190yk's E-voices 7a6757: FL's Mono follows the voice (FL's renders flp/mono-gap and mono-short of round 190yk; notes
// A3 0-1, E4 2-3, A3 4-5, A4 5-7, E4 5.5-6 beats). The layer's answers for both, at revision 17 (voiceLife).
TEST (engine190yt_mono_follows_the_voice_as_fl)
{
    using namespace lynx::channelpoly;
    Mode m;
    m.mono = true;
    m.voiceLife = true;
    const int A3 = 57, E4 = 64, A4 = 69;
    // mono-gap: a 10 s sample, the voice rings through the whole song
    {
        Layer layer;
        auto on = [&] (int key) { m.alive = layer.soundingKey (0) >= 0 ? 1 : 0; return layer.noteOn (m, key, 0.0f, false, 0); };
        auto a = on (A3);
        CHECK (a.start && ! a.slide);
        auto off = layer.noteOff (m, A3, 0); // 0.5 s: released, rings on
        CHECK (off.release == A3 && ! off.slide);
        a = on (E4); // 1.0 s: the ringing voice glides to E4 (FL 185.7 -> 277.2 Hz)
        CHECK (! a.start && a.slide && a.release < 0);
        off = layer.noteOff (m, E4, 0); // 1.5 s: back to the voice's own A3
        CHECK (off.slide && off.key == A3 && off.release == A3);
        a = on (A3); // 2.0 s: same pitch, the voice again
        CHECK (! a.start);
        off = layer.noteOff (m, A3, 0); // 2.5 s
        CHECK (! off.slide);
        a = on (A4);
        CHECK (! a.start && a.slide);
        a = on (E4); // 2.75 s
        CHECK (! a.start && a.slide);
        off = layer.noteOff (m, E4, 0); // 3.0 s: back to the held A4
        CHECK (off.slide && off.key == A4 && off.release < 0);
        off = layer.noteOff (m, A4, 0); // 3.5 s: home to A3 (FL 368.8 -> 185.7 Hz)
        CHECK (off.slide && off.key == A3);
    }
    // mono-short: a 0.3 s sample, each voice has ended before the next note: every note starts its own voice
    {
        Layer layer;
        bool ringing = false;
        auto on = [&] (int key) { m.alive = ringing ? 1 : 0; return layer.noteOn (m, key, 0.0f, false, 0); };
        CHECK (on (A3).start);
        layer.noteOff (m, A3, 0);
        CHECK (on (E4).start); // 1.0 s: FL 277.2 Hz at once, no glide
        layer.noteOff (m, E4, 0);
        CHECK (on (A3).start);
        layer.noteOff (m, A3, 0);
        CHECK (on (A4).start);
        const auto e = on (E4); // 2.75 s, A4 still held but its voice ended: FL plays E4 (LYNX's old law: silent)
        CHECK (e.start && ! e.slide && e.release < 0);
    }
    // an instrument that cannot tell (alive −1) keeps the held-key law: the second non-overlapping note starts a voice
    {
        Layer layer;
        m.alive = -1;
        CHECK (layer.noteOn (m, A3, 0.0f, false, 0).start);
        layer.noteOff (m, A3, 0);
        CHECK (layer.noteOn (m, E4, 0.0f, false, 0).start);
    }
}

// 190yk's E-timeStretch 48f4fa (owner decision 3): Complex / Complex Pro's opt-in Transients switch. Off (the default)
// keeps the warpModes list, the stretch key and the render as before; on, a noise-burst drum loop's hits come back sharp.
TEST (engine190yt_complex_transients_switch)
{
    using namespace lynx;
    WarpModeSettings off, on;
    on.complexTransients = true;
    CHECK (stretchOptionsKey (StretchOptions { off, 0.0 }, StretchMethod::complex).find ("|tr") == std::string::npos);
    CHECK (stretchOptionsKey (StretchOptions { on, 0.0 }, StretchMethod::complex).find ("|tr") != std::string::npos);
    CHECK (stretchOptionsKey (StretchOptions { on, 0.0 }, StretchMethod::general) == stretchOptionsKey (StretchOptions { off, 0.0 }, StretchMethod::general));
    // the .lynx list: 11 numbers without it (as before), a twelfth when on
    const auto list = warpmodes::toList (on);
    std::vector<double> twelve (list.begin(), list.end());
    twelve.push_back (1.0);
    CHECK (warpmodes::fromList (twelve, twelve.size()) == on);
    CHECK (warpmodes::fromList (list, list.size()) == off);

    // four noise hits with a fast decay, stretched to 1.6× by Complex: the hit's rise is steeper with the switch on
    constexpr double rate = 44100.0;
    constexpr long piece = 11025, lead = 2205;
    SampleData in;
    in.sampleRate = rate;
    in.left.assign ((std::size_t) (lead + 4 * piece), 0.0f);
    std::uint32_t seed = 190u;
    for (long k = 0; k < 4; ++k)
        for (long i = 0; i < piece; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            in.left[(std::size_t) (lead + k * piece + i)] = (float) (0.7 * std::exp (-40.0 * (double) i / rate) * ((double) (seed >> 8) / 8388608.0 - 1.0));
        }
    in.right = in.left;
    const auto plain = timeStretch (in, 1.6, StretchMethod::complex, 0.0, StretchOptions { off, 0.0 });
    const auto sharp = timeStretch (in, 1.6, StretchMethod::complex, 0.0, StretchOptions { on, 0.0 });
    CHECK (plain != nullptr && sharp != nullptr);
    if (plain == nullptr || sharp == nullptr)
        return;
    CHECK (plain->left != sharp->left);
    // energy in the 5 ms before each stretched hit (the spectral stretcher's pre-echo) against the hit's first 5 ms
    auto preEcho = [&] (const SampleData& s) {
        double before = 0.0, after = 0.0;
        const auto w = (long) (rate * 0.005);
        for (long k = 0; k < 4; ++k)
        {
            const auto at = (long) std::lround ((double) (lead + k * piece) * 1.6);
            for (long i = std::max (0L, at - 3 * w); i < at - w && i < (long) s.left.size(); ++i)
                before += (double) s.left[(std::size_t) i] * s.left[(std::size_t) i];
            for (long i = at; i < at + w && i < (long) s.left.size(); ++i)
                after += (double) s.left[(std::size_t) i] * s.left[(std::size_t) i];
        }
        return 10.0 * std::log10 ((before + 1e-12) / (after + 1e-12));
    };
    std::printf ("  Transients switch: pre-echo before the hits %.1f dB off, %.1f dB on\n", preEcho (*plain), preEcho (*sharp));
    CHECK (preEcho (*sharp) < preEcho (*plain) - 3.0);
}
