// Round 190wv (0.1.35 perf fix batch 6, audit W4): the Ctrl+wheel zoom glide (core/EditorGestures.h ZoomGlide) and LYNX's
// Pitch shift reporting its delay to PDC from slot engine revision 6 on.

TEST (perf190wv_zoom_glide_lands_on_the_jump)
{
    using lynx::gesture::ZoomGlide;
    // one notch: the glide's frames end exactly on the jump's zoom, with the anchor's tick in place all the way
    double ppt = 0.05, scroll = 960.0;
    const auto anchor = 300.0, anchorTick = scroll + anchor / ppt;
    const auto jump = ppt * lynx::gesture::wheelZoomFactor (1.0, false);
    ZoomGlide g;
    g.aim (ppt, lynx::gesture::wheelZoomFactor (1.0, false), 0.001, 10.0, anchor);
    int frames = 0;
    double last = ppt;
    while (g.step (ppt, scroll) && frames < 200)
    {
        ++frames;
        CHECK (ppt > last - 1.0e-15); // (zooming in: never back)
        last = ppt;
        CHECK (std::abs (scroll + anchor / ppt - anchorTick) < 1.0e-6);
    }
    CHECK (! g.active);
    CHECK (ppt == jump);
    CHECK (frames > 3 && frames < 30); // (spread over a few frames, not a jump and not a crawl)
    // two notches in a row: the second adds to where the first was going
    ZoomGlide h;
    double p2 = 0.05, s2 = 0.0;
    h.aim (p2, 1.2, 0.001, 10.0, 0.0);
    h.step (p2, s2);
    h.aim (p2, 1.2, 0.001, 10.0, 0.0);
    while (h.step (p2, s2)) {}
    CHECK (std::abs (p2 - 0.05 * 1.2 * 1.2) < 1.0e-12);
    // the limits hold, and a zoom made by something else meanwhile stops the glide where it is
    ZoomGlide k;
    double p3 = 9.0, s3 = 0.0;
    k.aim (p3, 1.2 * 1.2, 0.001, 10.0, 0.0);
    CHECK (k.target == 10.0);
    k.step (p3, s3);
    p3 = 2.0; // (Zoom to fit, a keyboard zoom...)
    CHECK (! k.step (p3, s3));
    CHECK (p3 == 2.0 && ! k.active);
}

TEST (perf190wv_pitch_shift_reports_its_delay_from_revision_6)
{
    for (const int rev : { 3, 5, 6 })
    {
        auto slot = lynx::makeEffectSlot (lynx::EffectKind::pitchShift);
        slot.engineRev = rev;
        auto fx = lynx::makeEffect (slot);
        CHECK (fx != nullptr);
        fx->prepare (48000.0);
        const auto before = fx->latencySamples();
        std::vector<float> l (512, 0.0f), r (512, 0.0f);
        fx->process (l.data(), r.data(), 512, slot.params, 120.0);
        const auto after = fx->latencySamples();
        if (rev < 6)
            CHECK (before == 0 && after == 0); // (a project saved before: unreported, as it played)
        else
        {
            CHECK (before == after); // (known before the first block: the mixer's delay compensation plans with it)
            CHECK (after == 1441);   // (1 + the default 60 ms window / 2 at 48 kHz, fxprobe's measured delay)
        }
    }
}

// Round 190wv (W4 E-tempoMap): from Song::tempoRev 1 a moving tempo holds over each FL tick (the FL timing's PPQ; LYNX's
// own songs 96) at the tempo of the tick's start, as FL's render of a 90 → 180 BPM ramp does (W4: within 0.49 samples);
// the song position then no longer depends on the audio block. Revision 0 (a file saved before) holds each block's
// first tempo for the block, as it played.
namespace perf190wv
{
lynx::Song rampSong (int tempoRev, int flPpq)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    song.mode = PlayMode::song;
    song.bpm = 90.0;
    song.tempoRev = tempoRev;
    song.flAutomationPpq = flPpq;
    song.playlist.clear();
    song.automations.clear();
    Automation a;
    a.name = "Tempo";
    a.target = { AutomationTargetKind::tempo, 0 };
    a.points = { { 0, valueFromTempo (90.0) }, { 32 * ppq, valueFromTempo (180.0) } };
    song.automations.push_back (a);
    Clip c;
    c.kind = ClipKind::automation;
    c.automation = 0;
    c.track = 1;
    c.length = 64 * ppq;
    song.playlist.push_back (c);
    return song;
}

// the song position after each of `blocks` blocks of `block` samples, moving on as the transport does (the rack's tempo
// after the block)
std::vector<double> positions (const lynx::Song& song, int block, int samples)
{
    auto state = lynx::RackState::build (song, nullptr, 44100.0);
    lynx::RackRenderer renderer;
    renderer.prepare (44100.0, std::max (64, block));
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
    std::vector<double> at;
    double tick = 0.0;
    for (int done = 0; done < samples; done += block)
    {
        const auto n = std::min (block, samples - done);
        renderer.process (state.get(), true, tick, n, l.data(), r.data());
        tick += n * lynx::ticksPerSample (renderer.currentBpm(), 44100.0);
        at.push_back (tick);
    }
    return at;
}

// FL's law: tick j of the PPQ holds tempoAt (j × T); the position at sample s
double modelTick (const lynx::Song& song, int flPpq, double s)
{
    const auto T = (double) lynx::ppq / flPpq;
    auto t = 0.0; // the time (samples) where tick j starts
    for (int j = 0;; ++j)
    {
        const auto spt = 44100.0 * 60.0 / (lynx::tempomap::tempoAt (song, j * T) * flPpq); // (samples per FL tick)
        if (t + spt > s)
            return j * T + (s - t) / spt * T;
        t += spt;
    }
}
} // namespace perf190wv

TEST (perf190wv_tempo_ramp_holds_per_fl_tick_whatever_the_block)
{
    using namespace perf190wv;
    const auto samples = 44100 * 20; // (20 s: past the 32-beat ramp's end, ~16 s)
    for (const int flPpq : { 96, 0 })
    {
        const auto song = rampSong (1, flPpq);
        const auto ppqUsed = flPpq > 0 ? flPpq : 96;
        double worst = 0.0;
        for (const int block : { 512, 128, 37, 1024 })
        {
            const auto at = positions (song, block, samples);
            for (std::size_t k = 0; k < at.size(); k += 7)
            {
                const auto s = std::min ((double) samples, (double) (k + 1) * block);
                // (in samples at the tempo there: the onset error a note would show)
                const auto err = std::abs (at[k] - modelTick (song, ppqUsed, s)) / lynx::ticksPerSample (lynx::tempomap::tempoAt (song, at[k]), 44100.0);
                worst = std::max (worst, err);
            }
        }
        CHECK (worst < 0.05); // (samples; the block hold of revision 0 was up to 98 samples off FL at 512)
        if (worst >= 0.05)
            std::printf ("  FAIL tick law flPpq %d: worst %.3f samples\n", flPpq, worst);
    }
    // revision 0: the tempo at each block's start held for the block (as before 0.1.35): block size dependent
    const auto old = rampSong (0, 96);
    const auto a512 = positions (old, 512, 44100 * 12), a128 = positions (old, 128, 44100 * 12);
    const auto end512 = a512.back(), end128 = a128.back();
    CHECK (std::abs (end512 - end128) > 1.0);
    auto state = lynx::RackState::build (old, nullptr, 44100.0);
    lynx::RackRenderer renderer;
    renderer.prepare (44100.0, 512);
    std::vector<float> l (512), r (512);
    renderer.process (state.get(), true, 10 * lynx::ppq, 512, l.data(), r.data());
    CHECK (! renderer.tickExactBlock() && std::abs (renderer.currentBpm() - lynx::tempomap::tempoAt (old, 10 * lynx::ppq)) < 1.0e-9);
}

// Round 190wv: the notes of a ramp all play, once, on FL's sample. The renderer cuts a block where the tempo moves on
// (each FL tick), and such a piece starts between two samples of tick / tps's grid (ScopedTickFrame): a note on a tick's
// first sample played in neither piece before (an export of a 90 -> 180 BPM ramp lost 6 of its 32 beats). The pieces
// here follow FL's law on their own (tick j from fractional sample x_j at tempoAt (j x T)), whatever the block.
TEST (perf190wv_tempo_ramp_plays_every_note_once)
{
    using namespace lynx;
    auto song = perf190wv::rampSong (1, 96);
    if (song.channels.empty())
        song.channels.resize (1);
    Pattern p;
    p.name = "Beats";
    for (int k = 0; k < 32; ++k)
        for (const auto [key, at] : { std::pair { 60, 0 }, std::pair { 61, 37 } }) // (on the beat, and between two FL ticks)
        {
            Note n;
            n.key = key;
            n.start = k * ppq + at;
            n.length = ppq / 8;
            n.velocity = 0.8f;
            p.notes.push_back (n);
        }
    p.lengthTicks = 32 * ppq;
    song.patterns.push_back (p);
    Clip c;
    c.pattern = (int) song.patterns.size() - 1;
    c.track = 0;
    c.start = 0;
    c.length = 32 * ppq;
    song.playlist.push_back (c);
    const auto index = makeScheduleIndex (song);
    const auto T = (double) ppq / 96.0;
    for (const double sr : { 44100.0, 48000.0 })
    {
        // x[j]: FL tick j's start in (fractional) samples
        std::vector<double> x { 0.0 };
        while (x.back() < sr * 20.0)
            x.push_back (x.back() + sr * 60.0 / (tempomap::tempoAt (song, (double) (x.size() - 1) * T) * 96.0));
        const auto exactOf = [&] (double tick) {
            const auto j = (std::size_t) std::floor (tick / T + 1.0e-9);
            return x[j] + (tick - (double) j * T) / T * (x[j + 1] - x[j]);
        };
        for (const int block : { 512, 128, 37 })
        {
            std::vector<int> count (64, 0);
            double worst = 0.0;
            const ScopedTickFrame frame (true);
            EventBuffer ev;
            std::size_t j = 0;
            const auto total = (std::int64_t) std::ceil (x[(std::size_t) (32 * 96)]) + 100;
            for (std::int64_t s = 0; s < total;)
            {
                while (x[j + 1] <= (double) s)
                    ++j;
                const auto blockEnd = (s / block + 1) * block;
                const auto pieceEnd = std::min<std::int64_t> (blockEnd, (std::int64_t) std::ceil (x[j + 1] - 1.0e-9));
                const auto n = (int) std::max<std::int64_t> (1, pieceEnd - s);
                const auto tps = T / (x[j + 1] - x[j]);
                const auto tick = (double) j * T + ((double) s - x[j]) * tps;
                ev.clear();
                scheduleSong (song, tick, n, tps, ev, s == 0, &index, false);
                for (const auto& e : ev)
                    if (e.type == NoteEvent::Type::on && (e.key == 60 || e.key == 61))
                    {
                        const auto at = (double) (s + e.sampleOffset);
                        // the note it is: the one whose exact sample is nearest
                        auto best = 0;
                        auto bestErr = 1.0e9;
                        for (int k = 0; k < 32; ++k)
                            if (const auto err = std::abs (at - exactOf ((double) (k * ppq + (e.key == 61 ? 37 : 0)))); err < bestErr)
                            {
                                bestErr = err;
                                best = k;
                            }
                        ++count[(std::size_t) (best * 2 + (e.key == 61 ? 1 : 0))];
                        worst = std::max (worst, bestErr);
                    }
                s += n;
            }
            const auto once = std::all_of (count.begin(), count.end(), [] (int v) { return v == 1; });
            CHECK (once);
            CHECK (worst <= 0.5 + 1.0e-6); // (each on FL's own rounding of its exact sample)
            if (! once || worst > 0.5 + 1.0e-6)
            {
                std::printf ("  FAIL ramp notes %.0f Hz block %d: worst %.3f samples; counts", sr, block, worst);
                for (std::size_t k = 0; k < count.size(); ++k)
                    if (count[k] != 1)
                        std::printf (" [%d%s]=%d", (int) k / 2, k % 2 ? "+37" : "", count[k]);
                std::printf ("\n");
            }
        }
    }
}

// Round 190wv (final gold 32, Ookay - Thief): a tempo clip that holds one tempo plays every event on the sample a song
// without it does, FL's ties to even (flSampleOf) included. At 150 BPM, 44.1 kHz and FL's 96 PPQ a tick is 183.75
// samples, so FL ticks 2, 6, 10... land on a half sample (367.5 + 735 k). The tick frame (on for every block of a
// tempoRev 1 song with a tempo map) once rounded those upwards; then, past ~2 minutes, the drift of the added-up position
TEST (perf190wv_flat_tempo_clip_keeps_fl_ties)
{
    using namespace lynx;
    Song song;
    song.channels.resize (1);
    Pattern p;
    p.name = "Ties";
    const auto flTick = ppq / 96;
    for (int k = 0; k < 64; ++k)
    {
        Note n;
        n.key = 48 + k % 24;
        n.start = (4 * k + 2) * flTick;
        n.length = flTick;
        n.velocity = 0.8f;
        p.notes.push_back (n);
    }
    p.lengthTicks = 64 * 4 * flTick;
    song.patterns.push_back (p);
    // the clip 30 minutes in (4,500 beats = 79,380,000 samples), the position added up block by block as the renderer
    // does: its drift off whole samples (~1e-5 by then) must not move a tie either
    Clip c;
    c.pattern = 0;
    c.track = 0;
    c.start = 4500 * ppq;
    c.length = p.lengthTicks;
    song.playlist.push_back (c);
    const auto index = makeScheduleIndex (song);
    const auto spt = 44100.0 * 60.0 / (150.0 * 96.0); // samples per FL tick
    CHECK (spt == 183.75);
    const auto tps = (double) flTick / spt;
    const std::int64_t clipAt = 79380000;
    const auto total = clipAt + (std::int64_t) std::ceil (64.0 * 4.0 * spt);
    for (const int block : { 512, 128, 37 })
    {
        auto ons = 0, moved = 0, notEven = 0;
        auto tick = 0.0;
        std::int64_t s = 0;
        for (; s + 4096 <= clipAt - 4096; s += 4096)
            tick += 4096.0 * tps;
        for (; s < total;)
        {
            const auto n = (int) std::min<std::int64_t> (block, total - s);
            EventBuffer plain, framed;
            scheduleSong (song, tick, n, tps, plain, false, &index, false);
            {
                const ScopedTickFrame frame (true);
                scheduleSong (song, tick, n, tps, framed, false, &index, false);
            }
            tick += (double) n * tps;
            CHECK (plain.size() == framed.size());
            for (int i = 0; i < std::min (plain.size(), framed.size()); ++i)
            {
                const auto& x = plain.begin()[i];
                const auto& y = framed.begin()[i];
                moved += x.sampleOffset != y.sampleOffset || x.key != y.key || x.type != y.type ? 1 : 0;
                if (x.type == NoteEvent::Type::on)
                {
                    ++ons;
                    const auto at = (double) (s + x.sampleOffset - clipAt);
                    const auto j = std::floor ((at - 367.5) / 735.0 + 0.5);
                    notEven += at == std::nearbyint (367.5 + 735.0 * j) ? 0 : 1; // (FL's tie: to the even sample)
                }
            }
            s += n;
        }
        CHECK (ons == 64);
        CHECK (moved == 0);
        CHECK (notEven == 0);
        if (ons != 64 || moved != 0 || notEven != 0)
            std::printf ("  FAIL flat tempo ties block %d: %d notes, %d moved by the tick frame, %d not on FL's even sample\n", block, ons, moved, notEven);
    }
}

// Round 190wv (W4 P4, EffectSlot::engineRev 7): the LYNX reverbs' law 1 with its per-sample sines as rotations sounds
// the same as with std::sin (the plugin quality gate: the difference stays far under anything a score can see), and a
// slot saved before (revision 6) keeps std::sin
TEST (perf190wv_reverb_rotations_null_against_the_sines)
{
    using namespace lynx;
    for (const auto kind : { EffectKind::atrium, EffectKind::halo, EffectKind::horizon, EffectKind::epochVerb, EffectKind::nebula, EffectKind::foilPlate })
    {
        double peak = 0.0, worst = 0.0;
        std::vector<float> out[2][2];
        for (const int rev : { 6, 7 })
        {
            auto slot = makeEffectSlot (kind);
            slot.engineRev = rev;
            auto fx = makeEffect (slot);
            CHECK (fx != nullptr);
            if (fx == nullptr)
                continue;
            fx->prepare (48000.0);
            std::uint32_t seed = 12345u;
            auto& L = out[rev - 6][0];
            auto& R = out[rev - 6][1];
            for (int b = 0; b < 48000 * 3 / 512; ++b)
            {
                std::vector<float> l (512), r (512);
                for (int i = 0; i < 512; ++i)
                {
                    seed = seed * 1664525u + 1013904223u;
                    const auto burst = (b % 24) < 3 ? 0.3f : 0.0f; // (bursts, then the tail rings)
                    l[(std::size_t) i] = burst * ((float) (seed >> 9) / (float) (1u << 23) - 1.0f);
                    r[(std::size_t) i] = 0.7f * l[(std::size_t) i];
                }
                fx->process (l.data(), r.data(), 512, slot.params, 120.0);
                L.insert (L.end(), l.begin(), l.end());
                R.insert (R.end(), r.begin(), r.end());
            }
        }
        for (int c = 0; c < 2; ++c)
            for (std::size_t i = 0; i < out[0][c].size() && i < out[1][c].size(); ++i)
            {
                peak = std::max (peak, (double) std::abs (out[0][c][i]));
                worst = std::max (worst, (double) std::abs (out[0][c][i] - out[1][c][i]));
            }
        const auto db = 20.0 * std::log10 (std::max (1.0e-30, worst) / std::max (1.0e-30, peak));
        CHECK (peak > 1.0e-3);
        CHECK (db < -100.0);
        if (db >= -100.0)
            std::printf ("  FAIL reverb kind %d: rotations vs sines %.1f dB\n", (int) kind, db);
    }
}

// Round 190wv (W4 P15): Ogun's voices made off the audio thread sound the same as voices the audio thread makes itself
// (the same fresh voices in the same pool order), and with the maker, blocks paced like a playing engine, the audio
// thread no longer makes any (a 24-note run, one note every 50 ms, each held 1 s: up to 20 at once)
TEST (perf190wv_ogun_voices_made_off_the_audio_thread_sound_the_same)
{
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    const auto st = flq170i3::fstState (std::filesystem::path (realFlpDir) / "Patches" / "Plugin database" / "Generators"
                                        / "Synth special" / "Ogun.fst");
    if (st.empty())
        return;
    auto run = [&] (bool maker, long long& made) {
        ogun::setVoiceMaker (maker);
        const auto before = ogun::audioThreadVoiceCount();
        auto inst = makeOgunInstrument();
        ChannelDef c;
        c.instrument = InstrumentKind::ogun;
        c.pluginState = st;
        inst->prepare (44100.0);
        inst->configure (c, 120.0);
        inst->prepare (44100.0);
        std::vector<float> out, l (441), r (441);
        for (int b = 0; b < 300; ++b) // (blocks of 10 ms)
        {
            if (b % 5 == 0 && b / 5 < 24)
                inst->noteOn (48 + (b / 5 * 7) % 24, 0.8f);
            if (b >= 100 && (b - 100) % 5 == 0 && (b - 100) / 5 < 24)
                inst->noteOff (48 + ((b - 100) / 5 * 7) % 24);
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            inst->render (l.data(), r.data(), 441, 1.0f, 1.0f);
            out.insert (out.end(), l.begin(), l.end());
            out.insert (out.end(), r.begin(), r.end());
            if (maker)
                std::this_thread::sleep_for (std::chrono::milliseconds (1)); // (a playing engine waits for the device)
        }
        made = ogun::audioThreadVoiceCount() - before;
        return out;
    };
    long long made0 = 0, made1 = 0;
    const auto a = run (false, made0), b = run (true, made1);
    ogun::setVoiceMaker (true);
    double peak = 0.0;
    for (const auto v : a)
        peak = std::max (peak, (double) std::abs (v));
    CHECK (peak > 1.0e-3);
    CHECK (a == b);
    CHECK (made0 > 0);
    CHECK (made1 == 0);
    std::printf ("  ogun voices made by the audio thread: %lld without the maker, %lld with it\n", made0, made1);
}

// Round 190wv (#427): the playing misses in the issue's log (one each 2 s, three in a row, 11.6 ms blocks, the load
// average 12 %) start a render-ahead probe now; before, the 2 s average never passed 1 a second. One miss alone does not.
TEST (perf190wv_isolated_misses_start_a_render_ahead_probe)
{
    using lynx::RenderAhead;
    auto run = [] (std::vector<int> missAt) {
        const double s = 512.0 / 44100.0;
        double fast = 0.0, slow = 0.0;
        bool wanted = false, wantedBefore = false;
        for (int b = 0; b < (int) (8.0 / s); ++b)
        {
            const bool over = std::find (missAt.begin(), missAt.end(), b) != missAt.end();
            fast = RenderAhead::overrunAverage (fast, s, 2.0, over);
            slow = RenderAhead::overrunAverage (slow, s, RenderAhead::probeMissSeconds, over);
            wanted = wanted || RenderAhead::probeWanted (fast, slow, 0.12, 0.3);
            wantedBefore = wantedBefore || RenderAhead::probeWanted (fast, 0.0, 0.12, 0.3);
        }
        return std::make_pair (wanted, wantedBefore);
    };
    const int twoSeconds = (int) (2.0 / (512.0 / 44100.0));
    const auto three = run ({ 10, 10 + twoSeconds, 10 + 2 * twoSeconds });
    CHECK (three.first);
    CHECK (! three.second);
    CHECK (! run ({ 10 }).first);
    CHECK (! run ({ 10, 11 }).first); // (two at once: no probe)
    CHECK (! RenderAhead::probeWanted (0.0, 1.0, 0.1, 0.9)); // (serial work over the limit: still no probe)
}

#include "core/GlideTiming.h"

TEST (scroll_glide_takes_the_same_time_at_any_refresh_rate)
{
    using namespace lynx::gesture;
    Glide slow, fast;
    slow.target = fast.target = 1000.0;
    for (int i = 0; i < 6; ++i) // 100 ms at 60 Hz
        slow.step (glideFraction (1000.0 / 60.0), 0.5);
    for (int i = 0; i < 12; ++i) // 100 ms at 120 Hz
        fast.step (glideFraction (1000.0 / 120.0), 0.5);
    CHECK (std::abs (slow.current - fast.current) < 0.01);
    CHECK (slow.current > 800.0 && slow.current < 900.0);
}
