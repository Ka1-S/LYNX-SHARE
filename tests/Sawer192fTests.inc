#include "core/NativeEngines.h"

// Round 192f: Sawer's 4 Hz guard filter at high sample rates. In single precision one of its poles was rounded onto 1 at
// 176.4 and 384 kHz: a constant offset stayed after the notes (−0.17 at 176.4 kHz), and at 384 kHz the output ran away.
TEST (issue577_sawer_is_silent_after_its_notes_at_every_rate)
{
    using namespace lynx;
    for (const double rate : { 48000.0, 176400.0, 192000.0, 352800.0, 384000.0 })
    {
        Song song;
        song.mixer = Song::defaultMixer (2);
        auto ch = natives::makeChannel (InstrumentKind::sawer, natives::FlAccess {}); // (LYNX's own oscillator cycle and preset)
        CHECK (ch.has_value());
        if (! ch)
            return;
        ch->mixerTrack = 1;
        song.channels.push_back (*ch);
        song.patterns.emplace_back();
        const auto state = RackState::build (song, nullptr, rate, [] (const std::string&) { return std::shared_ptr<const SampleData>(); });
        CHECK (state != nullptr && ! state->instruments.empty() && state->instruments[0] != nullptr);
        if (state == nullptr || state->instruments.empty() || state->instruments[0] == nullptr)
            return;
        auto& synth = *state->instruments[0];
        std::vector<float> l (512), r (512);
        float loudest = 0.0f, left = 0.0f;
        const auto seconds = [rate] (double s) { return (int) (s * rate / 512.0); };
        const int off = seconds (4.0), quiet = seconds (8.0), end = seconds (8.5);
        for (int b = 0; b < end; ++b)
        {
            if (b == 0)
                for (const int key : { 45, 57, 60, 64 })
                    synth.noteOn (key, 0.8f);
            if (b == off)
                for (const int key : { 45, 57, 60, 64 })
                    synth.noteOff (key);
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            synth.render (l.data(), r.data(), 512, 1.0f, 1.0f);
            for (int i = 0; i < 512; ++i)
            {
                const auto a = std::max (std::abs (l[(std::size_t) i]), std::abs (r[(std::size_t) i]));
                loudest = std::max (loudest, a);
                if (b >= quiet)
                    left = std::max (left, a);
            }
        }
        std::printf ("  %.0f Hz: loudest %.3f, 4 s after the notes %.2g\n", rate, (double) loudest, (double) left);
        CHECK (loudest > 0.1f && loudest < 4.0f);
        CHECK (left < 0.001f);
    }
}

TEST (issue577_sawer_guard_filter_is_stable_at_every_rate_and_unchanged_where_it_was)
{
    using namespace lynx;
    const auto edge = [] (float a1, float a2) { return 1.0 + (double) a1 + (double) a2; }; // > 0: both poles below 1
    int moved = 0, rates = 0;
    double lowest = 0.0;
    const auto check = [&] (double rate) {
        const auto g = sawer::guardFilter (rate);
        ++rates;
        CHECK (edge (g.a1, g.a2) > 0.0 && g.a2 < 1.0f && g.a1 < 0.0f);
        if (edge (g.a1, g.a2Rounded) > 0.0)
            CHECK (g.a2 == g.a2Rounded); // (a stable design keeps its coefficient)
        else if (++moved; lowest == 0.0 || rate < lowest)
            lowest = rate;
        return g.a2 == g.a2Rounded;
    };
    for (const double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0, 352800.0 })
        CHECK (check (rate));
    CHECK (! check (176400.0));
    CHECK (! check (384000.0));
    for (const double rate : { 44056.0, 44144.0, 47952.0, 48048.0, 95904.0, 176224.0, 191808.0, 200000.0, 383616.0 })
        check (rate);
    for (int rate = 44100; rate <= 384000; rate += 37)
        check ((double) rate);
    std::printf ("  %d rates from 44.1 to 384 kHz, %d with a coefficient moved to the stable side, the lowest %.0f Hz\n", rates, moved, lowest);
}
