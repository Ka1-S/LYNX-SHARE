// Round 190yy (0.1.35 performance part 3).

// d16fe6: FL's "Reset plugins on transport" (RackRenderer::resetPluginsOnTransport) gives EQUO and Love Philter as newly
// loaded, so a playback that ran them stopped first (the mixer runs while stopped, as FL's does) starts on the export's
// samples; an export resets plugins that have not run yet, so its samples stay the same.
TEST (perf190yy_reset_plugins_on_transport_gives_equo_and_love_philter_the_export_start)
{
    using namespace lynx;
    const auto in = ym190::drums (48000);
    // FL's render tests' states (the d16fe6 projects; skipped without FL's data), then the default slots
    std::vector<std::pair<std::string, EffectSlot>> slots;
    for (const auto& [file, kind] : { std::pair { "Fruity Love Philter", EffectKind::lovePhilter }, std::pair { "EQUO", EffectKind::equo } })
    {
        const auto bytes = issue282::fileOf (file);
        if (bytes.empty())
            continue;
        const auto song = issue282::importFile (bytes);
        for (const auto& track : song.mixer)
            for (const auto& fx : track.effects)
                if (fx.kind == kind && slots.size() < 4)
                    slots.push_back ({ file, fx });
    }
    slots.push_back ({ "default Love Philter", makeEffectSlot (EffectKind::lovePhilter) });
    slots.push_back ({ "default EQUO", makeEffectSlot (EffectKind::equo) });
    for (const auto& [name, slot] : slots)
    {
        const double ticksPerBlock = 480.0 * 120.0 / 60.0 * 960.0 / 48000.0;
        // blocks of 480 at 48 kHz: `playing` with the song position moving from 0, or stopped at 0
        auto run = [&] (Effect& fx, bool playing) {
            std::vector<float> l = in, r = in;
            double ticks = 0.0;
            for (std::size_t at = 0; at < in.size(); at += 480)
            {
                const int n = (int) std::min<std::size_t> (480, in.size() - at);
                fx.setPlaying (playing);
                fx.setSongPosition (ticks);
                fx.process (l.data() + at, r.data() + at, n, slot.params, 120.0);
                if (playing)
                    ticks += ticksPerBlock;
            }
            l.insert (l.end(), r.begin(), r.end());
            return l;
        };
        auto exported = makeEffect (slot), reset = makeEffect (slot), live = makeEffect (slot), plain = makeEffect (slot);
        CHECK (exported != nullptr && reset != nullptr && live != nullptr && plain != nullptr);
        if (! exported || ! reset || ! live || ! plain)
            continue;
        for (auto* fx : { exported.get(), reset.get(), live.get(), plain.get() })
            fx->prepare (48000.0);
        const auto expected = run (*exported, true);
        reset->transportReset(); // (an export with the option on: the reset comes before the plugin's first block)
        CHECK (run (*reset, true) == expected);
        run (*live, false); // stopped first: the plugin runs on the signal
        live->transportReset();
        CHECK (run (*live, true) == expected);
        run (*live, false); // and once more after a stop
        live->transportReset();
        CHECK (run (*live, true) == expected);
        run (*plain, false); // (without the reset the start differs where the plugin's state moved while stopped)
        std::printf ("  %s (state %zu bytes): without the reset the playback %s the export\n", name.c_str(), slot.state.size(),
                     run (*plain, true) == expected ? "equals" : "differs from");
    }
}

// The FL sinc resampler's seeds and their guard in SSE2's double lanes (round 190yy): random frames over every sinc width,
// slow and fast speeds (the kernel widening past 1), against the library sines' seeds bit for bit
TEST (perf190yy_sinc_seeds_in_double_lanes_are_the_library_sines_bit_for_bit)
{
    std::uint64_t r = 0x9E3779B97F4A7C15ull;
    auto next = [&r] { r ^= r << 13; r ^= r >> 7; r ^= r << 17; return (double) (r >> 11) / 9007199254740992.0; };
    long frames = 0, differing = 0;
    for (int quality = 3; quality <= 9; ++quality)
        for (int s = 0; s < 40; ++s)
        {
            lynx::flrs::Kernel k;
            k.setQuality (quality);
            k.setSpeed (s < 20 ? 0.05 + s * 0.05 : 1.0 + (s - 20) * 0.37 + next() * 0.1);
            for (int i = 0; i < 2000; ++i)
            {
                const double x = std::max (1e-25, next());
                const auto na = -(long double) k.step, w = (long double) k.cutoff, e0 = (long double) x * na + 1.5707963267948966L, e2 = (long double) x * w;
                float a[8], b[8];
                lynx::flrs::sincSeeds (k, (double) e0, (double) (e0 + na), (double) e2, (double) (e2 + w), a, false);
                lynx::flrs::sincSeeds (k, (double) e0, (double) (e0 + na), (double) e2, (double) (e2 + w), b, true);
                differing += std::memcmp (a, b, sizeof a) != 0;
                ++frames;
            }
        }
    CHECK (frames == 7 * 40 * 2000 && differing == 0);
}
