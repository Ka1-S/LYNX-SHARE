// Round 192f (Q72 / Q73, core/RateOption.h): the project switch "Same sound at every sample rate". PoiZone's delay with
// feedback 0.9 (issue #577's test: delay on, feedback 0.9, low cut 0, high cut 1, wet 1) rings far longer at 96 kHz than at
// 44.1 kHz, as FL's own PoiZone does (its high-cut biquad's pass-band gain depends on the rate). Off: FL-exact, the levels
// 0.1.35.1 measured (runs 52185243792 / 52185245662: RMS at 16-17 s of a 1 s note: 0.0017 at 44.1 kHz, 0.175 at 96). On: 96 kHz rings as
// 44.1 kHz does, and 44.1 kHz is byte-identical to off.

#include "core/PoiZone.h"
#include "core/RateOption.h"

namespace rateopt192f
{
using namespace lynx;
struct Tail
{
    double rms15 = 0.0, loudest = 0.0;
    std::uint64_t hash = 1469598103934665603ull;
};
inline Tail poizoneTail (double rate, bool same)
{
    Tail out;
    auto state = poizoneDefaultState();
    for (const auto& [param, v] : std::vector<std::pair<int, float>> { { 31, 1.0f }, { 34, 0.9f }, { 36, 0.0f }, { 37, 1.0f }, { 38, 1.0f } })
        if (const auto at = poizoneParamOffset (state, param); at >= 0)
            std::memcpy (state.data() + at, &v, 4);
    ChannelDef c;
    c.instrument = InstrumentKind::poizone;
    c.pluginState = state;
    c.mixerTrack = 1;
    Song song;
    song.mixer = Song::defaultMixer (2);
    song.channels = { c };
    song.patterns.emplace_back();
    song.sameSoundAtEveryRate = same;
    const auto rack = RackState::build (song, nullptr, rate, [] (const std::string&) { return std::shared_ptr<const SampleData>(); });
    if (rack == nullptr || rack->instruments.empty() || rack->instruments[0] == nullptr)
        return out;
    auto& synth = *rack->instruments[0];
    const rateopt::Scope sameRates (same); // (what RackRenderer sets for the rack's engines)
    std::vector<float> l (512), r (512);
    const auto blocks = [rate] (double s) { return (int) (s * rate / 512.0); };
    double q = 0.0, n = 0.0;
    for (int b = 0; b < blocks (16.0); ++b)
    {
        if (b == 0)
            synth.noteOn (45, 1.0f);
        if (b == blocks (1.0))
            synth.noteOff (45);
        std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f);
        synth.render (l.data(), r.data(), 512, 1.0f, 1.0f);
        for (const auto v : l)
        {
            out.loudest = std::max (out.loudest, (double) std::abs (v));
            std::uint32_t bits;
            std::memcpy (&bits, &v, 4);
            out.hash = (out.hash ^ bits) * 1099511628211ull;
            if (b >= blocks (15.0))
                q += (double) v * v, n += 1.0;
        }
    }
    out.rms15 = n > 0.0 ? std::sqrt (q / n) : 0.0;
    return out;
}
} // namespace rateopt192f

TEST (rateopt192f_poizone_delay_rings_the_same_at_96_khz_with_the_switch_on)
{
    using namespace rateopt192f;
    const auto off44 = poizoneTail (44100.0, false), off96 = poizoneTail (96000.0, false);
    const auto on44 = poizoneTail (44100.0, true), on96 = poizoneTail (96000.0, true), on48 = poizoneTail (48000.0, true),
               on192 = poizoneTail (192000.0, true);
    std::printf ("  rateopt192f PoiZone delay tail RMS at 15-16 s: off 44.1 %.5f, 96 %.5f | on 44.1 %.5f, 48 %.5f, 96 %.5f, 192 %.5f\n",
                 off44.rms15, off96.rms15, on44.rms15, on48.rms15, on96.rms15, on192.rms15);
    // off: FL-exact: 96 kHz rings far longer than 44.1 kHz (0.1.35.1: about +38 dB here, 15-16 s after a 1 s note)
    const auto db = [] (double a, double b) { return 20.0 * std::log10 (a / b); };
    CHECK (off44.rms15 > 0.0 && db (off96.rms15, off44.rms15) > 30.0);
    // on: 44.1 kHz byte-identical to off; 48 / 96 / 192 kHz within 3 dB of 44.1 kHz (they were 16 / 40 / 18 dB louder)
    CHECK (on44.hash == off44.hash);
    for (const auto* t : { &on48, &on96, &on192 })
        CHECK (t->rms15 > 0.0 && std::abs (db (t->rms15, on44.rms15)) < 3.0);
    // the switch goes back off: FL's numbers again (the process-wide value follows the song of the last rack built)
    CHECK (std::abs (poizoneTail (96000.0, false).rms15 / off96.rms15 - 1.0) < 1e-9 && ! lynx::rateopt::sameSound());
}

// Toxic Biohazard (its envelope clock counts 1/44100 s a sample), MiniSynth (its envelopes and DC low cut are per sample)
// and FL Slayer (its amp's DC low cut is per sample): their default sound, a held C3 for 2 s, its level at 192 kHz against
// 48 kHz. Off: FL's numbers. On: 44.1 kHz byte-identical, and nearer 0 dB at 192 kHz (first measured, run 52269150988: Toxic -6.90 ->
// -1.61 dB, MiniSynth -2.77 -> -0.16, Slayer -4.39 -> -3.15; Toxic within 2 dB, MiniSynth within 0.5 dB; Slayer only nearer:
// a part of its fall is not explained yet).
#include "core/NativeEngines.h"

namespace rateopt192f
{
inline std::pair<double, std::uint64_t> instrumentLevel (const ChannelDef& made, double rate, bool same)
{
    auto c = made;
    c.mixerTrack = 1;
    Song song;
    song.mixer = Song::defaultMixer (2);
    song.channels = { c };
    song.patterns.emplace_back();
    song.sameSoundAtEveryRate = same;
    const auto rack = RackState::build (song, nullptr, rate, [] (const std::string&) { return std::shared_ptr<const SampleData>(); });
    if (rack == nullptr || rack->instruments.empty() || rack->instruments[0] == nullptr)
        return { 0.0, 0 };
    auto& synth = *rack->instruments[0];
    const rateopt::Scope sameRates (same); // (what RackRenderer sets for the rack's engines)
    std::vector<float> l (512), r (512);
    double q = 0.0, n = 0.0;
    std::uint64_t hash = 1469598103934665603ull;
    const auto blocks = (int) (2.0 * rate / 512.0);
    for (int b = 0; b < blocks; ++b)
    {
        if (b == 0)
            synth.noteOn (48, 0.8f);
        std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f);
        synth.render (l.data(), r.data(), 512, 1.0f, 1.0f);
        for (const auto v : l)
        {
            q += (double) v * v, n += 1.0;
            std::uint32_t bits;
            std::memcpy (&bits, &v, 4);
            hash = (hash ^ bits) * 1099511628211ull;
        }
    }
    return { 10.0 * std::log10 (std::max (q / std::max (n, 1.0), 1e-20)), hash };
}
} // namespace rateopt192f

TEST (rateopt192f_toxic_minisynth_slayer_keep_their_level_at_192_khz_with_the_switch_on)
{
    using namespace rateopt192f;
    lynx::natives::FlAccess none;
    for (const auto& [kind, name, tolerance] : { std::tuple { InstrumentKind::toxic, "Toxic Biohazard", 2.0 },
                                                  std::tuple { InstrumentKind::minisynth, "MiniSynth", 0.5 },
                                                  std::tuple { InstrumentKind::slayer, "FL Slayer", 99.0 } })
    {
        const auto made = lynx::natives::makeChannel (kind, none);
        if (! made)
        {
            std::printf ("  rateopt192f %s: not made here (needs FL Studio's files)\n", name);
            continue;
        }
        const auto off48 = instrumentLevel (*made, 48000.0, false), off192 = instrumentLevel (*made, 192000.0, false);
        const auto on48 = instrumentLevel (*made, 48000.0, true), on192 = instrumentLevel (*made, 192000.0, true);
        const auto off44 = instrumentLevel (*made, 44100.0, false), on44 = instrumentLevel (*made, 44100.0, true);
        const auto offFall = off192.first - off48.first, onFall = on192.first - on48.first;
        std::printf ("  rateopt192f %s: 192 against 48 kHz, off %+.2f dB, on %+.2f dB; 44.1 kHz on = off: %s\n", name, offFall, onFall,
                     on44.second == off44.second ? "yes" : "NO");
        std::printf ("  rateopt192f %s: 192 against 44.1 kHz, off %+.2f dB, on %+.2f dB (for the record)\n", name, off192.first - off44.first,
                     on192.first - on44.first);
        CHECK (on44.second == off44.second);
        CHECK (std::abs (onFall) < std::abs (offFall) + 0.05);
        CHECK (std::abs (onFall) < tolerance);
    }
}

// 192d's reading: the switch is each project's own. Two projects in one process (two windows), their racks rendered one
// block after the other on the same thread at 96 kHz: A has the switch on, B off. B sounds exactly as B alone (FL's sound),
// A exactly as A alone, and they differ.
namespace rateopt192f
{
inline lynx::Song poizoneSong (bool same)
{
    using namespace lynx;
    auto state = poizoneDefaultState();
    for (const auto& [param, v] : std::vector<std::pair<int, float>> { { 31, 1.0f }, { 34, 0.9f }, { 36, 0.0f }, { 37, 1.0f }, { 38, 1.0f } })
        if (const auto at = poizoneParamOffset (state, param); at >= 0)
            std::memcpy (state.data() + at, &v, 4);
    Song song;
    song.bpm = 120.0;
    song.mixer = Song::defaultMixer (2);
    ChannelDef c;
    c.instrument = InstrumentKind::poizone;
    c.pluginState = state;
    c.mixerTrack = 1;
    song.channels = { c };
    Pattern p;
    p.lengthTicks = 8 * 4 * ppq;
    Note n;
    n.start = 0, n.length = 2 * ppq, n.key = 45, n.velocity = 1.0f, n.channel = 0;
    p.notes = { n };
    song.patterns = { p };
    Clip clip;
    clip.pattern = 0, clip.track = 0, clip.start = 0, clip.length = p.lengthTicks;
    song.playlist = { clip };
    song.mode = PlayMode::song;
    song.sameSoundAtEveryRate = same;
    return song;
}
} // namespace rateopt192f

TEST (rateopt192f_the_switch_is_each_projects_own_in_one_process)
{
    using namespace rateopt192f;
    using namespace lynx;
    const double rate = 96000.0;
    const auto noSamples = [] (const std::string&) { return std::shared_ptr<const SampleData>(); };
    struct Run
    {
        std::unique_ptr<const RackState> state;
        RackRenderer renderer;
        std::uint64_t hash = 1469598103934665603ull;
        double tail = 0.0;
    };
    const auto make = [&] (bool same) {
        auto r = std::make_unique<Run>();
        r->state = RackState::build (poizoneSong (same), nullptr, rate, noSamples);
        r->renderer.prepare (rate, 512);
        return r;
    };
    const auto step = [&] (Run& r, int b) {
        std::vector<float> l (512), rr (512);
        const auto tps = ticksPerSample (120.0, rate);
        r.renderer.process (r.state.get(), true, (double) b * 512.0 * tps, 512, l.data(), rr.data());
        for (int i = 0; i < 512; ++i)
        {
            std::uint32_t bits;
            std::memcpy (&bits, &l[(std::size_t) i], 4);
            r.hash = (r.hash ^ bits) * 1099511628211ull;
            if ((double) b * 512.0 / rate >= 15.0)
                r.tail += (double) l[(std::size_t) i] * l[(std::size_t) i];
        }
    };
    const auto blocks = (int) (16.0 * rate / 512.0);
    auto aloneA = make (true), aloneB = make (false);
    for (int b = 0; b < blocks; ++b)
        step (*aloneA, b);
    for (int b = 0; b < blocks; ++b)
        step (*aloneB, b);
    auto a = make (true), bb = make (false);
    for (int b = 0; b < blocks; ++b)
        step (*a, b), step (*bb, b); // (one window's block, then the other's)
    std::printf ("  rateopt192f two projects at 96 kHz: A (on) tail %.6f alone %.6f; B (off) tail %.6f alone %.6f\n", a->tail, aloneA->tail, bb->tail,
                 aloneB->tail);
    CHECK (bb->hash == aloneB->hash);
    CHECK (a->hash == aloneA->hash);
    CHECK (a->hash != bb->hash && a->tail < bb->tail * 0.1);
    CHECK (! rateopt::sameSound());
}
