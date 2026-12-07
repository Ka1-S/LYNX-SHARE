// Round 190vd (issue #399, "Morphine plays only the last note of a chord; deleted notes keep playing, keys stay lit").
// FL (FL 2026 command-line renders, /mnt/e/lynx-work/morphine399_190vd/): FL's own "LED Machina 1 FG" is a Mono preset
// (Polyphony A3 = 0, Glide mode "Held ST"): of a C5-E5-G5 chord only the last note sounds (the others -56 / -65 dB), and
// at a held note's end the voice returns to the nearest held key; "LED Simple But Nice MC" (32 voices) plays the chord.
// LYNX matched those renders already. The stuck notes: render-ahead (core/RenderAhead.h) — when a channel moved from the
// part rendered ahead back to the live renderer (a preview click on its keys, a partition change), the notes the ahead
// part had started stayed in its ledger (ScheduledNotes) and the live renderer never ended them: a chord deleted within
// the render-ahead window before the pattern's wrap kept sounding with its keys lit.

#include "core/LynxBanks.h"
#include "core/Morphine.h"
#include "core/ModelParamsSynths.h"
#include "core/PluginLayout.h"

namespace morphine399
{
using namespace lynx;

// a Morphine channel from LYNX's bank (its effects off), Mono (Polyphony A3 = 0, Glide mode A2 = 3 "Held ST", as FL's "LED Machina 1 FG")
// or 32 voices
inline ChannelDef channel (bool mono)
{
    auto c = *banks::defaultChannel (InstrumentKind::morphine, "Morphine");
    auto& st = c.pluginState;
    const auto put = [&st] (int index, float v) {
        if (const auto at = morphineParamOffset (st, index); at >= 0)
            std::memcpy (st.data() + at, &v, 4);
    };
    put (3, mono ? 0.0f : 31.0f);
    put (2, mono ? 3.0f : 0.0f);
    for (const auto fx : { 16, 22, 26 }) // chorus, delay and reverb off: the voices' own ends are measured
        put (fx, 0.0f);
    put (1, 0.0f);  // no glide time (the key moves at once)
    put (12, 0.0f); // the master envelope's shortest release
    return c;
}

// one Morphine channel in Pattern mode at 120 BPM, `keys` held over the whole one-bar pattern (16 steps)
inline Song song (bool mono, const std::vector<int>& keys)
{
    Song s;
    s.bpm = 120.0;
    s.mixer = Song::defaultMixer (2);
    s.channels.push_back (channel (mono));
    auto& p = s.patterns.emplace_back();
    for (const auto k : keys)
    {
        Note n;
        n.channel = 0;
        n.start = 0;
        n.length = 4 * ppq;
        n.key = k;
        n.velocity = 0.78f;
        p.notes.push_back (n);
    }
    s.mode = PlayMode::pattern;
    s.currentPattern = 0;
    return s;
}

inline int lit (const NoteMask& m) { return std::popcount (m[0]) + std::popcount (m[1]); }

constexpr double rate = 44100.0;

// the energy of x[from, to) at `hz` (Goertzel, Hann window)
inline double tone (const std::vector<float>& x, std::size_t from, std::size_t to, double hz)
{
    to = std::min (to, x.size());
    const auto n = (double) (to - from);
    const auto w = 2.0 * std::cos (2.0 * 3.141592653589793 * hz / rate);
    double s1 = 0.0, s2 = 0.0;
    for (auto i = from; i < to; ++i)
    {
        const auto s0 = (0.5 - 0.5 * std::cos (2.0 * 3.141592653589793 * (double) (i - from) / n)) * (double) x[i] + w * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return s1 * s1 + s2 * s2 - w * s1 * s2;
}

// a key's level (its fundamental in either octave convention), dB
inline double keyDb (const std::vector<float>& x, std::size_t from, std::size_t to, int key)
{
    const auto f = 440.0 * std::pow (2.0, (key - 69) / 12.0);
    return 10.0 * std::log10 (std::max ({ tone (x, from, to, f), tone (x, from, to, 2.0 * f), 1.0e-30 }));
}

inline double energy (const std::vector<float>& x, std::size_t from, std::size_t to)
{
    double e = 0.0;
    for (auto i = from; i < std::min (to, x.size()); ++i)
        e += (double) x[i] * x[i];
    return e;
}

// The Morphine instrument alone: `steps` (seconds, key, on, note id) played, `seconds` rendered (the left channel);
// `allOffAt` > 0: all notes off there (Stop)
struct Step
{
    double at;
    int key;
    bool on;
    std::uint32_t id = 0;
};
inline std::vector<float> play (bool mono, const std::vector<Step>& steps, double seconds, double allOffAt = -1.0)
{
    auto inst = makeInstrument (InstrumentKind::morphine);
    inst->prepare (rate);
    inst->configure (channel (mono), 120.0);
    std::vector<float> out, l (64), r (64);
    std::size_t next = 0;
    auto offDone = false;
    const auto total = (int) (seconds * rate);
    for (int done = 0; done < total; done += 64)
    {
        while (next < steps.size() && steps[next].at * rate <= (double) done)
        {
            const auto& s = steps[next++];
            if (s.on)
            {
                inst->setNextNoteId (s.id);
                inst->noteOn (s.key, 0.8f);
                inst->setNextNoteId (0);
            }
            else
            {
                inst->setNextNoteOffId (s.id);
                inst->noteOff (s.key);
                inst->setNextNoteOffId (0);
            }
        }
        if (allOffAt > 0.0 && ! offDone && allOffAt * rate <= (double) done)
        {
            inst->allNotesOff();
            offDone = true;
        }
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        inst->render (l.data(), r.data(), 64, 1.0f, 1.0f);
        out.insert (out.end(), l.begin(), l.end());
    }
    return out;
}

inline std::size_t at (double seconds) { return (std::size_t) (seconds * rate); }
} // namespace morphine399

// FL's renders (round 190vd): a Mono Morphine plays a chord's last note only, a preset with voices plays the chord
TEST (morphine399_poly_plays_chords_mono_plays_the_last_note)
{
    using namespace morphine399;
    const std::vector<Step> chord { { 0.0, 60, true }, { 0.0, 64, true }, { 0.0, 67, true } };
    {
        const auto x = play (false, chord, 1.5);
        const auto k60 = keyDb (x, at (0.5), at (1.5), 60), k64 = keyDb (x, at (0.5), at (1.5), 64), k67 = keyDb (x, at (0.5), at (1.5), 67);
        const auto top = std::max ({ k60, k64, k67 });
        std::printf ("  32 voices: key 60 %.1f, 64 %.1f, 67 %.1f dB\n", k60 - top, k64 - top, k67 - top);
        CHECK (k60 > top - 20.0 && k64 > top - 20.0 && k67 > top - 20.0);
    }
    {
        const auto x = play (true, chord, 1.5);
        const auto k60 = keyDb (x, at (0.5), at (1.5), 60), k64 = keyDb (x, at (0.5), at (1.5), 64), k67 = keyDb (x, at (0.5), at (1.5), 67);
        const auto top = std::max ({ k60, k64, k67 });
        std::printf ("  Mono: key 60 %.1f, 64 %.1f, 67 %.1f dB (FL's LED Machina 1 FG: -56.2, -65.0, 0.0)\n", k60 - top, k64 - top, k67 - top);
        CHECK (k67 == top && k60 < top - 25.0 && k64 < top - 25.0);
    }
}

// Mono's held keys: a held note's end returns the voice to the nearest held key (FL's render: key 60 again after 67's
// end), the last end releases it; a key retaken by a newer note ends only at that note's end (round 190ej); all notes
// off releases a legato voice whatever is held
TEST (morphine399_mono_note_off_bookkeeping)
{
    using namespace morphine399;
    {
        const auto x = play (true, { { 0.0, 60, true }, { 0.5, 67, true }, { 1.0, 67, false }, { 2.0, 60, false } }, 3.5);
        const auto back = keyDb (x, at (1.3), at (1.9), 60) - keyDb (x, at (1.3), at (1.9), 67);
        const auto quiet = energy (x, at (3.0), at (3.5)), loud = energy (x, at (1.3), at (1.8));
        std::printf ("  after 67's end: key 60 %.1f dB over 67; 1 s after the last end %.1f dB\n", back, 10.0 * std::log10 (quiet / loud + 1e-30));
        CHECK (back > 10.0); // (60's third harmonic lies 1 Hz from 67's octave: the margin is what the window resolves)
        CHECK (quiet < loud * 1.0e-8);
    }
    for (const auto& order : std::vector<std::array<int, 3>> { { 60, 64, 67 }, { 67, 64, 60 }, { 64, 60, 67 } })
    {
        // three keys legato, ended in any order: silent after the last end
        const auto x = play (true, { { 0.0, 60, true }, { 0.0, 64, true }, { 0.0, 67, true }, { 0.6, order[0], false }, { 0.8, order[1], false },
                                     { 1.0, order[2], false } }, 2.5);
        CHECK (energy (x, at (2.0), at (2.5)) < energy (x, at (0.2), at (0.6)) * 1.0e-8);
    }
    {
        // the key taken by a newer note (id 2): the older note's end (id 1) does nothing, the newer one's ends it
        const auto x = play (true, { { 0.0, 60, true, 1 }, { 0.3, 60, true, 2 }, { 0.6, 60, false, 1 }, { 1.2, 60, false, 2 } }, 2.7);
        CHECK (energy (x, at (0.8), at (1.1)) > energy (x, at (0.1), at (0.3)) * 0.1);
        CHECK (energy (x, at (2.2), at (2.7)) < energy (x, at (0.1), at (0.3)) * 1.0e-8);
    }
    {
        // all notes off with three keys held legato (Stop): silent
        const auto x = play (true, { { 0.0, 60, true }, { 0.0, 64, true }, { 0.0, 67, true } }, 3.0, 1.0);
        CHECK (energy (x, at (2.5), at (3.0)) < energy (x, at (0.5), at (1.0)) * 1.0e-8);
    }
}

// The ledger of started notes hands the notes of moved channels over to the renderer that takes them (core/Scheduler.h)
TEST (morphine399_scheduled_notes_follow_their_channel)
{
    using namespace lynx;
    const double tps = ticksPerSample (120.0, 44100.0);
    const auto on = [] (int channel, int key, float length) {
        NoteEvent e;
        e.type = NoteEvent::Type::on;
        e.channel = channel;
        e.key = key;
        e.velocity = 0.8f;
        e.lengthTicks = length;
        return e;
    };
    ScheduledNotes ahead, live;
    EventBuffer b;
    b.add (on (0, 60, 960.0f)); // channel 0 (rendered ahead): a note the live ledger never saw
    b.add (on (1, 62, 960.0f)); // channel 1 (live) in both
    ahead.process (b, 64, tps);
    EventBuffer b2;
    b2.add (on (1, 62, 960.0f));
    live.process (b2, 64, tps);
    CHECK (ahead.sounding() == 2 && live.sounding() == 1);
    std::array<char, 64> channels {};
    channels[0] = 1;
    live.adoptChannels (ahead, channels.data(), 64);
    CHECK (live.sounding() == 2);
    // the adopted note's "off" comes where it was going to end (960 ticks = 0.5 s), with its own id
    int offs = 0, offAt = -1;
    std::uint32_t offId = 0;
    for (int block = 1; block < 400 && offs == 0; ++block)
    {
        EventBuffer e;
        live.process (e, 64, tps);
        for (const auto& ev : e)
            if (ev.type == NoteEvent::Type::off && ev.channel == 0)
                ++offs, offAt = block * 64 + ev.sampleOffset, offId = ev.noteId;
    }
    CHECK (offs == 1 && std::abs (offAt - (int) std::lround (960.0 / tps)) <= 3 && offId != 0);
    // forgotten channels: no "off" (their sound was ended where they were silenced)
    ScheduledNotes f;
    EventBuffer b3;
    b3.add (on (0, 60, 960.0f));
    f.process (b3, 64, tps);
    f.forgetChannels (channels.data(), 64);
    CHECK (f.sounding() == 0);
}

// The reporter's case: a chord held over the whole pattern, render-ahead running, the notes deleted just before the
// pattern wraps, then a click on the Piano roll's keys (a preview: the channel joins the live part). Before: the chord
// the part rendered ahead had started again sounded on for good, its three keys lit. Also deleting anywhere else, on the
// real-time path, with and without render-ahead: every voice ends, no key stays lit; Stop clears everything.
TEST (morphine399_notes_deleted_while_playing_end)
{
    using namespace lynx;
    for (const auto mono : { true, false })
        for (const auto aheadMode : { 0, 1, 2 }) // the real-time path; render-ahead; render-ahead + a preview click
            for (const auto deleteAt : { 150, 1366, 1374, 1377 }) // mid-bar; within the window before the wrap (block 1378)
            {
                auto song = morphine399::song (mono, { 60, 64, 67 });
                auto empty = song;
                empty.patterns[0].notes.clear();
                const int blocks = 5700, stopAt = 5200; // (a chord the part rendered ahead had already started plays to its end: render-ahead hears an edit up to a window late)
                std::vector<float> l, r;
                double tail = 0.0, playing = 0.0, afterStop = 0.0;
                int litAfter = -1, litAtStop = -1;
                const auto look = [&] (int k, const float* x, int n, const NoteMask& keys) {
                    const auto e = ra190gq::energy (x, n);
                    if (k > 100 && k < 150)
                        playing += e;
                    if (k >= 5000 && k < stopAt)
                        tail += e;
                    if (k >= stopAt + 300)
                        afterStop += e;
                    if (k == stopAt - 1)
                        litAfter = morphine399::lit (keys);
                    if (k == blocks - 1)
                        litAtStop = morphine399::lit (keys);
                };
                if (aheadMode == 0)
                {
                    auto a = RackState::build (song, nullptr, 44100.0);
                    auto b = RackState::build (empty, a.get(), 44100.0);
                    RackRenderer renderer;
                    renderer.prepare (44100.0, 2048);
                    LiveEventQueue live;
                    MeterBank meters;
                    ra190gq::Callback cb (song, 64, 0.0);
                    cb.run (blocks, l, r, [&] (double start, int n, double, float* x, float* y, int k) {
                        renderer.process (k < deleteAt ? a.get() : b.get(), k < stopAt, start, n, x, y, &live, &meters, nullptr);
                        look (k, x, n, renderer.soundingKeys (0));
                    });
                }
                else
                {
                    ra190gq::AheadRig rig (song, 0, {});
                    ra190gq::Callback cb (song, 64, 0.0);
                    cb.beforeBlock = [&] (int k) {
                        if (aheadMode == 2 && (k == deleteAt + 60 || k == deleteAt + 70))
                        {
                            NoteEvent e;
                            e.type = k == deleteAt + 60 ? NoteEvent::Type::on : NoteEvent::Type::off;
                            e.channel = 0;
                            e.key = 72;
                            e.velocity = 0.8f;
                            rig.live.push (e);
                        }
                        if (k == deleteAt)
                            rig.exchange.publish (RackState::build (empty, rig.ahead.currentState(), 44100.0));
                    };
                    cb.run (blocks, l, r, [&] (double start, int n, double tps, float* x, float* y, int k) {
                        std::this_thread::sleep_for (std::chrono::microseconds (30));
                        rig.block (cb, start, n, tps, x, y, k < stopAt);
                        look (k, x, n, rig.ahead.rendererOf (0).soundingKeys (0));
                    });
                    if (aheadMode == 2)
                        CHECK (rig.ahead.stats().promoted.load() >= 1);
                }
                const auto quiet = tail < playing * 1.0e-6;
                const auto stopped = afterStop < playing * 1.0e-8; // (-80 dB: the effects' tails die away)
                if (! quiet || litAfter != 0 || litAtStop != 0 || ! stopped)
                    std::printf ("  Mono %d, mode %d, deleted at block %d: tail %.3g (playing %.3g), lit %d, after Stop %.3g lit %d\n", (int) mono,
                                 aheadMode, deleteAt, tail, playing, litAfter, afterStop, litAtStop);
                CHECK (playing > 0.0);
                CHECK (quiet);
                CHECK (litAfter == 0);
                CHECK (litAtStop == 0 && stopped);
            }
}

// Stop in the middle of the chord (on both paths): the keys go out and the channel falls silent
TEST (morphine399_stop_releases_everything_and_clears_the_lit_keys)
{
    using namespace lynx;
    for (const auto mono : { true, false })
        for (const auto ahead : { false, true })
        {
            const auto song = morphine399::song (mono, { 56, 60, 72 }); // (the reporter's lit keys: G#4, C5, C6)
            std::vector<float> l, r;
            int litPlaying = 0, litStopped = -1;
            double after = 0.0, playing = 0.0;
            const int stopAt = 700, blocks = 3000;
            const auto look = [&] (int k, const float* x, int n, const NoteMask& keys) {
                if (k == stopAt - 1)
                    litPlaying = morphine399::lit (keys);
                if (k == stopAt + 20)
                    litStopped = morphine399::lit (keys);
                if (k >= blocks - 500)
                    after += ra190gq::energy (x, n);
                if (k > 100 && k < 150)
                    playing += ra190gq::energy (x, n);
            };
            if (! ahead)
            {
                auto a = RackState::build (song, nullptr, 44100.0);
                RackRenderer renderer;
                renderer.prepare (44100.0, 2048);
                LiveEventQueue live;
                MeterBank meters;
                ra190gq::Callback cb (song, 64, 0.0);
                cb.run (blocks, l, r, [&] (double start, int n, double, float* x, float* y, int k) {
                    renderer.process (a.get(), k < stopAt, start, n, x, y, &live, &meters, nullptr);
                    look (k, x, n, renderer.soundingKeys (0));
                });
            }
            else
            {
                ra190gq::AheadRig rig (song, 0, {});
                ra190gq::Callback cb (song, 64, 0.0);
                cb.run (blocks, l, r, [&] (double start, int n, double tps, float* x, float* y, int k) {
                    std::this_thread::sleep_for (std::chrono::microseconds (30));
                    rig.block (cb, start, n, tps, x, y, k < stopAt);
                    look (k, x, n, rig.ahead.rendererOf (0).soundingKeys (0));
                });
            }
            std::printf ("  Mono %d, render-ahead %d: lit %d playing, %d after Stop; %.1f dB 2.5 s after Stop\n", (int) mono, (int) ahead, litPlaying,
                         litStopped, 10.0 * std::log10 (after / std::max (playing, 1e-30) + 1e-30));
            CHECK (playing > 0.0);
            CHECK (litPlaying == 3);
            CHECK (litStopped == 0);
            CHECK (after < playing * 1.0e-8);
        }
}

// FL's top bar lists (REA: Morphine_x64.dll FUN_1800fd2a0): Polyphony "Mono", 2…32 and Glide mode, now in LYNX's panel
TEST (morphine399_panel_shows_polyphony_and_glide_mode)
{
    using namespace lynx;
    const auto& params = morphineEngineParams();
    const auto find = [&params] (const char* name) -> const EngineParam* {
        for (const auto& p : params)
            if (p.name == name)
                return &p;
        return nullptr;
    };
    const auto* poly = find ("Polyphony");
    const auto* glide = find ("Glide mode");
    CHECK (poly != nullptr && poly->index == 3 && poly->low == 0.0f && poly->high == 31.0f && poly->stepped);
    CHECK (glide != nullptr && glide->index == 2 && glide->low == 0.0f && glide->high == 3.0f && glide->stepped);
    const auto* layout = plugui::instrumentLayout (InstrumentKind::morphine);
    CHECK (layout != nullptr);
    int menus = 0;
    if (layout != nullptr)
        for (const auto& item : layout->items)
            if (item.type == plugui::Item::menu && item.param != nullptr)
            {
                const std::string p = item.param, options = item.options != nullptr ? item.options : "";
                if (p == "Polyphony")
                {
                    ++menus;
                    CHECK (options.rfind ("Mono|2|3|", 0) == 0 && options.size() > 3 && options.substr (options.size() - 3) == "|32");
                    CHECK (std::abs (plugui::optionValue (item, 0)) < 1e-6f && std::abs (plugui::optionValue (item, 31) - 1.0f) < 1e-6f);
                }
                if (p == "Glide mode")
                {
                    ++menus;
                    CHECK (options == "Bend VT|Held VT|Bend ST|Held ST");
                }
            }
    CHECK (menus == 2);
}
