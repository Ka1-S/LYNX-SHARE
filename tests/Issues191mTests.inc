// Round 191m: the 0.1.35 issues still open in RC-1.
//  - #468 (audio2000): a new Voice / audio or Guitar / bass track starts armed and an armed insert hears its input; with
//    ALSA's default input on PipeWire being the monitor of the output, the instrument's sound went round in a loop and
//    kept repeating. The input loop guard (core/LoopGuard.h) holds the monitoring when the output comes back on a
//    monitored input. Here: the detector on synthetic signals, and the loop reproduced through the renderer.
//  - #483 (yannikthegenius): each format of a several-format export fills its own name (core/ExportNaming.h).

#include "core/ExportNaming.h"
#include "core/ExportOptions.h"
#include "core/LoopGuard.h"

namespace
{
constexpr double pi191m = 3.141592653589793;

// A stand-in for "an instrument plays": a decaying chord every `period` samples (harmonics of three notes)
struct Synth191m
{
    double rate = 48000.0;
    int period = 24000;
    std::int64_t t = 0;
    float next()
    {
        const auto local = (double) (t % period) / rate;
        const auto env = std::exp (-4.0 * local);
        const double f[] = { 220.0, 277.18, 329.63 };
        double v = 0.0;
        for (const auto x : f)
            for (int h = 1; h <= 4; ++h)
                v += std::sin (2.0 * pi191m * x * h * local) / (h * 4.0);
        ++t;
        return (float) (0.25 * env * v);
    }
};

// A sung vowel: a 196 Hz sawtooth with vibrato and a little breath noise (strongly periodic: it resembles itself a
// period later, which a plain correlation takes for a loop)
struct Voice191m
{
    double rate = 48000.0, phase = 0.0;
    std::int64_t t = 0;
    std::uint32_t seed = 12345u;
    float next()
    {
        const auto f = 196.0 * (1.0 + 0.01 * std::sin (2.0 * pi191m * 5.5 * (double) t / rate));
        phase += f / rate;
        phase -= std::floor (phase);
        seed = seed * 1664525u + 1013904223u;
        ++t;
        return (float) (0.2 * (2.0 * phase - 1.0) + 0.01 * ((double) (seed >> 8) / 8388608.0 - 1.0));
    }
};

// One run of the guard over `seconds`: blocks of 256, an analysis every ~100 ms. `make (k, out history)` gives the input
// sample k from what went out before. The output is `music + monitored input` (monitoring stops once the guard holds).
// Returns the time of the trip (s) or -1.
template <typename In, typename Music>
double runGuard191m (lynx::loopguard::Guard& g, double rate, double seconds, In&& input, Music&& music, int pdc = 0)
{
    const int block = 256;
    std::vector<float> outs, ins;
    std::vector<float> in (block), out (block);
    const auto total = (std::int64_t) (seconds * rate);
    int sinceTick = 0;
    for (std::int64_t at = 0; at < total; at += block)
    {
        for (int i = 0; i < block; ++i)
        {
            const auto k = at + i;
            in[(std::size_t) i] = input (k, outs);
            ins.push_back (in[(std::size_t) i]);
            const auto monitored = ! g.isHeld() && k >= pdc ? ins[(std::size_t) (k - pdc)] : 0.0f;
            out[(std::size_t) i] = music (k) + monitored;
            outs.push_back (out[(std::size_t) i]);
        }
        const float* ip[] = { in.data() };
        const float* op[] = { out.data(), out.data() };
        g.push (ip, 1, g.isHeld() ? 0u : 1u, op, 2, block, rate);
        if ((sinceTick += block) >= (int) (rate / 10.0))
        {
            sinceTick = 0;
            if (g.update())
                return (double) at / rate;
        }
    }
    return -1.0;
}
} // namespace

TEST (issues191m_loop_guard_trips_on_a_monitor_of_the_output)
{
    // audio2000's case: the input is the output itself (PipeWire's monitor source), one round trip late (32 ms)
    lynx::loopguard::Guard g;
    Synth191m synth;
    const auto trip = runGuard191m (g, 48000.0, 4.0, [] (std::int64_t k, const std::vector<float>& outs) { return k >= 1536 ? outs[(std::size_t) (k - 1536)] : 0.0f; },
                                    [&] (std::int64_t) { return synth.next(); });
    CHECK (trip > 0.0 && trip < 1.2);
    CHECK (g.isHeld() && g.tripCount() == 1u);
    CHECK (std::abs (g.lastVerdict().lag - 1536 / 4) <= 2);
    // the person asks to hear it again: held no more, and the loop trips it again
    g.resume();
    CHECK (! g.isHeld());
}

TEST (issues191m_loop_guard_other_rates_delays_and_an_inverting_loop)
{
    // 44.1 kHz, a 2 x 1024 buffer round trip plus the PipeWire quantum, the monitored input 300 samples late (PDC), the loop
    // at -1 dB and inverted
    lynx::loopguard::Guard g;
    Synth191m synth;
    synth.rate = 44100.0;
    const auto trip = runGuard191m (g, 44100.0, 4.0, [] (std::int64_t k, const std::vector<float>& outs) { return k >= 3100 ? -0.89f * outs[(std::size_t) (k - 3100)] : 0.0f; },
                                    [&] (std::int64_t) { return synth.next(); }, 300);
    CHECK (trip > 0.0 && trip < 1.5);
    // 96 kHz (decimated by 9), a long round trip (0.2 s)
    lynx::loopguard::Guard h;
    Synth191m s96;
    s96.rate = 96000.0;
    s96.period = 48000;
    const auto trip96 = runGuard191m (h, 96000.0, 4.0, [] (std::int64_t k, const std::vector<float>& outs) { return k >= 19200 ? outs[(std::size_t) (k - 19200)] : 0.0f; },
                                      [&] (std::int64_t) { return s96.next(); });
    CHECK (trip96 > 0.0 && trip96 < 1.5);
}

TEST (issues191m_loop_guard_leaves_a_real_microphone_alone)
{
    // a singer monitored through the insert while the song plays: the output holds the voice (it is monitored), and the
    // voice resembles itself a period later; the input owes the output nothing else
    {
        lynx::loopguard::Guard g;
        Synth191m synth;
        Voice191m voice;
        std::vector<float> v;
        const auto trip = runGuard191m (g, 48000.0, 8.0, [&] (std::int64_t, const std::vector<float>&) { const auto x = voice.next(); v.push_back (x); return x; },
                                        [&] (std::int64_t) { return synth.next(); });
        CHECK (trip < 0.0 && ! g.isHeld());
    }
    // the same with a reverb-like echo of the voice in the output (30 ms and 70 ms), 5 ms of PDC
    {
        lynx::loopguard::Guard g;
        Synth191m synth;
        Voice191m voice;
        std::vector<float> v;
        const auto trip = runGuard191m (g, 48000.0, 8.0, [&] (std::int64_t, const std::vector<float>&) { const auto x = voice.next(); v.push_back (x); return x; },
                                        [&] (std::int64_t k) {
                                            auto echo = 0.0f;
                                            if (k >= 1440)
                                                echo += 0.4f * v[(std::size_t) (k - 1440)];
                                            if (k >= 3360)
                                                echo += 0.25f * v[(std::size_t) (k - 3360)];
                                            return synth.next() + echo;
                                        }, 240);
        CHECK (trip < 0.0 && ! g.isHeld());
    }
    // the voice alone (no song): the output is the input itself, nothing to tell apart: never a trip
    {
        lynx::loopguard::Guard g;
        Voice191m voice;
        const auto trip = runGuard191m (g, 48000.0, 6.0, [&] (std::int64_t, const std::vector<float>&) { return voice.next(); }, [] (std::int64_t) { return 0.0f; });
        CHECK (trip < 0.0);
    }
    // a microphone that hears the speakers quietly (-20 dB, 25 ms away) while the person sings
    {
        lynx::loopguard::Guard g;
        Synth191m synth;
        Voice191m voice;
        const auto trip = runGuard191m (g, 48000.0, 8.0, [&] (std::int64_t k, const std::vector<float>& outs) { return voice.next() + (k >= 1200 ? 0.1f * outs[(std::size_t) (k - 1200)] : 0.0f); },
                                        [&] (std::int64_t) { return synth.next(); });
        CHECK (trip < 0.0);
    }
    // nothing plays: nothing to compare
    {
        lynx::loopguard::Guard g;
        const auto trip = runGuard191m (g, 48000.0, 3.0, [] (std::int64_t k, const std::vector<float>& outs) { return k >= 1536 ? outs[(std::size_t) (k - 1536)] : 0.0f; },
                                        [] (std::int64_t) { return 0.0f; });
        CHECK (trip < 0.0);
    }
}

TEST (issues191m_loop_guard_switch_and_no_monitoring)
{
    // the LYNX extra off: never a trip
    lynx::loopguard::enabled().store (false);
    {
        lynx::loopguard::Guard g;
        Synth191m synth;
        const auto trip = runGuard191m (g, 48000.0, 3.0, [] (std::int64_t k, const std::vector<float>& outs) { return k >= 1536 ? outs[(std::size_t) (k - 1536)] : 0.0f; },
                                        [&] (std::int64_t) { return synth.next(); });
        CHECK (trip < 0.0 && ! g.isHeld());
    }
    lynx::loopguard::enabled().store (true);
    // no insert monitors an input (mask 0): the guard keeps nothing, so it never analyses
    lynx::loopguard::Guard g;
    std::vector<float> x (256, 0.3f);
    const float* p[] = { x.data(), x.data() };
    for (int b = 0; b < 400; ++b)
    {
        g.push (p, 2, 0u, p, 2, 256, 48000.0);
        CHECK (! g.update());
    }
    CHECK (! g.analyse().enough);
    // the extra is listed, on by default, off in FL-exact
    CHECK (lynx::extras::defaultOn ("audio.loopGuard") && ! lynx::extras::flExactOn ("audio.loopGuard"));
    CHECK (lynx::extras::titleOf ("audio.loopGuard") == "Input loop guard");
}

TEST (issues191m_armed_voice_track_loop_through_the_renderer)
{
    // The renderer as the live engine runs it, stopped, as in the report: insert 1 "Keys" hears input 3 (chords for 1 s:
    // what the on-screen keyboard plays), insert 2 "Voice" (a new Voice / audio track: input 1 mono, armed, "When armed")
    // hears input 1, and input 1 - 2 is the output, 1536 samples later (the monitor of the output).
    auto song = lynx::Song::makeDefault();
    song.channels.clear();
    song.playlist.clear();
    song.mixer = lynx::Song::defaultMixer (4);
    song.mixer[0].effects.clear();
    song.mixer[1].inputChannel = 2;
    song.mixer[1].inputStereo = false;
    song.mixer[1].monitor = lynx::InputMonitor::on;
    song.mixer[2].inputChannel = 0;
    song.mixer[2].inputStereo = false;
    auto state = lynx::RackState::build (song, nullptr, 48000.0);

    auto run = [&] (bool guard, double& tailRms, double& trippedAt) {
        lynx::RackRenderer renderer;
        lynx::LiveInput input;
        lynx::loopguard::Guard g;
        renderer.prepare (48000.0, 512);
        renderer.setLiveInput (&input);
        input.armed[2].store (true);
        const int block = 256, delay = 1536;
        std::vector<float> c0 (block), c1 (block), c2 (block), l (block), r (block), history;
        Synth191m synth;
        double tail = 0.0;
        std::int64_t tailCount = 0;
        trippedAt = -1.0;
        int sinceTick = 0;
        for (std::int64_t at = 0; at < 48000 * 3; at += block)
        {
            for (int i = 0; i < block; ++i)
            {
                const auto k = at + i;
                const auto back = k >= delay ? history[(std::size_t) (k - delay)] : 0.0f;
                c0[(std::size_t) i] = c1[(std::size_t) i] = back;
                c2[(std::size_t) i] = k < 48000 ? synth.next() : 0.0f; // (two chords: a loop that only repeats itself, the
                                                                         // same period over and over, cannot be told from a
                                                                         // monitored input with nothing new in it)
            }
            input.channels[0] = c0.data();
            input.channels[1] = c1.data();
            input.channels[2] = c2.data();
            input.numChannels = 3;
            input.monitorHeld.store (g.isHeld());
            renderer.process (state.get(), false, 0.0, block, l.data(), r.data());
            for (int i = 0; i < block; ++i)
                history.push_back (0.5f * (l[(std::size_t) i] + r[(std::size_t) i]));
            if (guard)
            {
                const float* ip[] = { c0.data(), c1.data(), c2.data() };
                const float* op[] = { l.data(), r.data() };
                g.push (ip, 3, input.monitoredMask.exchange (0), op, 2, block, 48000.0);
                if ((sinceTick += block) >= 4800)
                {
                    sinceTick = 0;
                    if (g.update() && trippedAt < 0.0)
                        trippedAt = (double) at / 48000.0;
                }
            }
            if (at >= 48000 * 2) // the last second: 1 s after the chords ended
                for (int i = 0; i < block; ++i, ++tailCount)
                    tail += (double) l[(std::size_t) i] * l[(std::size_t) i];
        }
        tailRms = std::sqrt (tail / (double) std::max<std::int64_t> (1, tailCount));
    };
    double loopTail = 0.0, guardedTail = 0.0, notTripped = 0.0, trippedAt = 0.0;
    run (false, loopTail, notTripped);
    run (true, guardedTail, trippedAt);
    // reproduced: without the guard the chords keep going round (still loud 1 s after they ended)
    CHECK (loopTail > 0.01);
    // with it: held within the first second, and silence once the chord is over
    CHECK (trippedAt > 0.0 && trippedAt < 1.0);
    CHECK (guardedTail < 1.0e-5);
}

// #483: WAV + MP3 in one render, a template with the format's wildcards: each file gets its own values
TEST (issues191m_483_each_format_fills_its_own_name)
{
    using namespace lynx::exportnaming;
    CHECK (hasFormatWildcard ("$project_$bitdepthunit"));
    CHECK (hasFormatWildcard ("$FORMAT/$project"));
    CHECK (hasFormatWildcard ("$bitdepth bit"));
    CHECK (! hasFormatWildcard ("$project_$bpm_$samplerateunit"));
    CHECK (! hasFormatWildcard ("$$bitdepth")); // (a literal "$")

    Context wav;
    wav.project = "My Song";
    wav.bpm = 120.0;
    wav.sampleRate = 48000;
    wav.bitDepth = "24bit";
    wav.format = "WAV";
    auto mp3 = wav;
    mp3.bitDepth = "320kbps";
    mp3.format = "MP3";

    const auto name = [] (const std::string& t, const Context& c, bool stems = false) { return resolveAt (t, c, stems, takeOf (t, c, stems)); };
    // yannikthegenius's case: "$bitdepthunit" in the name; the MP3 got the WAV's "24bit"
    {
        const std::string t = "$project - $bpm BPM - $bitdepthunit";
        const auto a = name (t, wav), b = name (t, mp3);
        CHECK (a == "My Song - 120 BPM - 24bit");
        CHECK (b == "My Song - 120 BPM - 320kbps");
        const auto r = formatRename (a, b);
        CHECK (applyRename ("/home/u/Music/" + a, r) == "/home/u/Music/" + b);
        // a stem's file is named from the main name: the same change ("$track" filled after)
        const auto stems = name (t + " - $track", wav, true);
        const auto stemsMp3 = name (t + " - $track", mp3, true);
        const auto rs = formatRename (stems, stemsMp3);
        CHECK (applyRename ("/x/My Song - 120 BPM - 24bit - 01 Kick", rs) == "/x/My Song - 120 BPM - 320kbps - 01 Kick");
    }
    // "$bitdepth bit": the number alone (24 / 320), the text around it stays
    {
        const std::string t = "$project $bitdepth bit";
        const auto r = formatRename (name (t, wav), name (t, mp3));
        CHECK (applyRename ("/m/My Song 24 bit", r) == "/m/My Song 320 bit");
    }
    // the format as a folder: each format in its own folder
    {
        const std::string t = "BOUNCE/$format/$project";
        const auto a = name (t, wav), b = name (t, mp3);
        CHECK (a == "BOUNCE/WAV/My Song");
        CHECK (b == "BOUNCE/MP3/My Song");
        CHECK (applyRename ("/m/BOUNCE/WAV/My Song", formatRename (a, b)) == "/m/BOUNCE/MP3/My Song");
        // (a folder of the user's own above with the same text: only the last place changes)
        CHECK (applyRename ("/m/WAV/BOUNCE/WAV/My Song", formatRename (a, b)) == "/m/WAV/BOUNCE/MP3/My Song");
    }
    // the same values (a template without them, or two formats with the same depth): no change
    CHECK (formatRename (name ("$project", wav), name ("$project", mp3)).from.empty());
    auto flac = wav;
    flac.format = "FLAC";
    CHECK (formatRename (name ("$project $bitdepthunit", wav), name ("$project $bitdepthunit", flac)).from.empty());
    CHECK (applyRename ("/m/My Song 24bit", FormatRename {}) == "/m/My Song 24bit");
    // a name the user typed in the file dialog (not from the template): left as it was
    CHECK (applyRename ("/m/final master", formatRename ("My Song 24bit", "My Song 320kbps")) == "/m/final master");
    // one name only added to: "$format" empty for one of them is not a case; the changed part is never empty
    const auto added = formatRename ("Song", "Song x");
    CHECK (! added.from.empty() && applyRename ("/m/Song", added) == "/m/Song x");
    // $take: the take of the main file for every format (WAV take 2 -> MP3 take 2 too)
    {
        const std::string t = "$project $format $take";
        auto c = wav;
        c.exists = [] (const std::string& n) { return n == "My Song WAV 1"; };
        auto m = mp3;
        m.exists = c.exists;
        const auto take = takeOf (t, c);
        CHECK (take == 2);
        CHECK (applyRename ("/m/My Song WAV 2", formatRename (resolveAt (t, c, false, take), resolveAt (t, m, false, take))) == "/m/My Song MP3 2");
    }
    // the options' renames are not part of what is saved (a preset or "Same as last time" never carries them)
    lynx::exportopts::Options o;
    o.formatRenames.resize ((std::size_t) lynx::exportopts::formatCount);
    o.formatRenames[1] = { "24bit", "320kbps" };
    CHECK (lynx::exportopts::lastExportToText ({ o, "/m/x.wav" }).find ("320kbps") == std::string::npos);
}
