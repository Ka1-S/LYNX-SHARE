// Round 191z (issues #539 / #540).
//
// #539 "Sytrus, Ogun, Autogun sounds odd": a new project on Windows 10 gave white noise (Sytrus) and noisy sounds (Ogun,
// Autogun) with every preset. These tests play the three engines' new channels without FL Studio (LYNX's own banks) at
// the sample rates a sound card may run at, at odd block sizes and at each CPU dispatch level, and check that a held
// note is a tone (low spectral flatness), finite and about as loud as at 44.1 kHz.

#include <complex>

#include "core/CpuFeatures.h"
#include "core/FlpExport.h"
#include "core/HostNotePitch.h"
#include "core/LynxBanks.h"
#include "core/NoteFinePitch.h"
#include "core/NoteTools.h"
#include "core/PianoRollTools.h"

namespace issues191z
{
// a held note's mono mix (left + right) through the instrument at `rate`, blocks of `block` samples
std::vector<float> hold (const lynx::ChannelDef& c, double rate, int block, int key = 60, double seconds = 0.6)
{
    auto inst = lynx::makeInstrument (c.instrument);
    std::vector<float> out;
    if (inst == nullptr)
        return out;
    inst->prepare (rate);
    inst->configure (c, 130.0);
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
    const auto total = (int) (seconds * rate);
    inst->noteOn (key, 0.8f);
    for (int done = 0; done < total; done += block)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        inst->render (l.data(), r.data(), block, 1.0f, 1.0f);
        for (int i = 0; i < block; ++i)
            out.push_back (0.5f * (l[(std::size_t) i] + r[(std::size_t) i]));
    }
    return out;
}

// the power spectrum (Hann window) of n samples from `from` (n a power of two), zero-padded to `padded`
std::vector<double> power (const std::vector<float>& x, std::size_t from, std::size_t n, std::size_t padded)
{
    std::vector<std::complex<double>> a (padded);
    for (std::size_t i = 0; i < n && from + i < x.size(); ++i)
        a[i] = (double) x[from + i] * (0.5 - 0.5 * std::cos (2.0 * 3.141592653589793 * (double) i / (double) n));
    for (std::size_t i = 1, j = 0; i < padded; ++i)
    {
        auto bit = padded >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }
    for (std::size_t len = 2; len <= padded; len <<= 1)
    {
        const auto w = std::polar (1.0, -2.0 * 3.141592653589793 / (double) len);
        for (std::size_t i = 0; i < padded; i += len)
        {
            std::complex<double> t (1.0, 0.0);
            for (std::size_t k = 0; k < len / 2; ++k, t *= w)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * t;
                a[i + k] = u + v, a[i + k + len / 2] = u - v;
            }
        }
    }
    std::vector<double> p (padded / 2);
    for (std::size_t k = 0; k < p.size(); ++k)
        p[k] = std::norm (a[k]);
    return p;
}

// spectral flatness (geometric / arithmetic mean of the power, Hann window) of 8 192 samples from `from`: a tone is
// near 0, white noise about 0.56
double flatness (const std::vector<float>& x, std::size_t from)
{
    constexpr std::size_t n = 8192;
    if (x.size() < from + n)
        return -1.0;
    const auto p = power (x, from, n, n);
    double logSum = 0.0, sum = 0.0;
    for (std::size_t k = 1; k < n / 2; ++k)
    {
        logSum += std::log (p[k] + 1e-30), sum += p[k] + 1e-30;
    }
    const auto m = (double) (n / 2 - 1);
    return std::exp (logSum / m) / (sum / m);
}

// the fundamental (Hz) of 16 384 samples from `from`: the lowest spectral peak within 40 % of the strongest between
// 40 Hz and 4 kHz, refined by a parabola through its bin and the two beside it
double fundamental (const std::vector<float>& x, std::size_t from, double rate)
{
    constexpr std::size_t n = 16384, padded = 1u << 18;
    const auto p = power (x, from, n, padded);
    const auto hz = rate / (double) padded;
    const auto lo = (std::size_t) (40.0 / hz), hi = std::min (p.size() - 2, (std::size_t) (4000.0 / hz));
    std::size_t best = lo;
    for (auto k = lo; k <= hi; ++k)
        if (p[k] > p[best])
            best = k;
    auto k = lo;
    while (k < best && p[k] < 0.4 * p[best])
        ++k;
    while (k < hi && p[k + 1] > p[k])
        ++k;
    const auto a = std::log (p[k - 1] + 1e-30), b = std::log (p[k] + 1e-30), c = std::log (p[k + 1] + 1e-30);
    const auto d = a - 2.0 * b + c;
    return ((double) k + (d != 0.0 ? 0.5 * (a - c) / d : 0.0)) * hz;
}

double rmsOf (const std::vector<float>& x, std::size_t from)
{
    double s = 0.0;
    std::size_t c = 0;
    for (std::size_t i = from; i < x.size(); ++i, ++c)
        s += (double) x[i] * x[i];
    return c == 0 ? 0.0 : std::sqrt (s / (double) c);
}

bool finite (const std::vector<float>& x)
{
    return std::all_of (x.begin(), x.end(), [] (float v) { return std::isfinite (v); });
}

struct Sound
{
    std::string name;
    lynx::ChannelDef channel;
};

// the new channels of Sytrus, Ogun and Autogun without FL Studio and the first presets of LYNX's own banks
std::vector<Sound> sounds (bool withBank)
{
    using namespace lynx;
    std::vector<Sound> out;
    for (const auto kind : { InstrumentKind::sytrus, InstrumentKind::ogun, InstrumentKind::autogun })
    {
        const auto* e = natives::instrumentEngine (kind);
        const auto c = natives::makeChannel (kind, {});
        if (e == nullptr || ! c)
            continue;
        out.push_back ({ std::string (e->name) + " (new, no FL)", *c });
        if (withBank && banks::hasBank (kind))
        {
            const auto& bank = banks::bankOf (kind);
            for (std::size_t k = 1; k < bank.size() && k < 4; ++k)
                if (const auto p = banks::withPreset (*c, (int) k))
                    out.push_back ({ std::string (e->name) + " / " + bank[k].name, *p });
        }
    }
    return out;
}
} // namespace issues191z

namespace issues191z
{
// spectral flatness of 4 096 samples from `from` (the window of the round's FL DLL comparison, see below)
double flatness4k (const std::vector<float>& x, std::size_t from)
{
    constexpr std::size_t n = 4096;
    if (x.size() < from + n)
        return -1.0;
    const auto p = power (x, from, n, n);
    double logSum = 0.0, sum = 0.0;
    for (std::size_t k = 1; k < n / 2; ++k)
        logSum += std::log (p[k] + 1e-30), sum += p[k] + 1e-30;
    const auto m = (double) (n / 2 - 1);
    return std::exp (logSum / m) / (sum / m);
}

// one run of a sound: a tone (flatness < 0.2), finite, and about as loud as at 44.1 kHz (within -20 dB…+12 dB)
bool tonal (const std::string& name, const std::vector<float>& y, double rate, int block, double refRms)
{
    const auto from = (std::size_t) (0.2 * rate);
    const auto f = flatness (y, from), r = rmsOf (y, from);
    const bool ok = finite (y) && f >= 0.0 && f < 0.2 && r > refRms * 0.1 && r < refRms * 4.0 + 1e-3;
    if (! ok)
        std::printf ("  NOT A TONE %-34s level %-8s rate %6.0f block %4d flatness %.3f rms %.4f (44.1k %.4f)\n", name.c_str(),
                     lynx::cpu::levelName (lynx::cpu::level()), rate, block, f, r, refRms);
    return ok;
}
} // namespace issues191z

// The cause: LYNX's own Sytrus bank (round 190rh: the presets a new Sytrus channel and its preset menu use when no FL
// Studio installation is found, so on most users' computers) wrote 128 into every operator's NOISE knob (full noise:
// the operator plays white noise instead of its waveform), so every preset, the new channel's "Pure Sine" too, was
// white noise. Its main pitch was also 0 where FL's new Sytrus has -12 (one octave above the presets' design). On a
// computer with FL Studio the new channel loads FL's own default state, so the tests above it never heard the bank.
// Every rate a sound card may run at (8 kHz…384 kHz at 256-sample blocks; odd block sizes at 44.1 / 48 / 96 kHz) and
// every CPU dispatch level (the hardware's, SSE2, the portable loops).
TEST (issues191z_539_sytrus_new_channel_and_bank_play_tones_at_every_rate_block_and_level)
{
    using namespace lynx;
    std::vector<issues191z::Sound> list;
    for (auto& s : issues191z::sounds (true))
        if (s.channel.instrument == InstrumentKind::sytrus)
            list.push_back (s);
    CHECK (list.size() == 4);
    const double rates[] { 8000.0, 11025.0, 16000.0, 22050.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0, 384000.0 };
    const int blocks[] { 441, 480, 7, 1024 };
    int bad = 0, runs = 0;
    for (const auto& s : list)
        for (const int level : { -1, (int) cpu::sse2, (int) cpu::baseline })
        {
            cpu::setLevelForTest (level);
            const auto ref = issues191z::hold (s.channel, 44100.0, 256);
            const auto refRms = issues191z::rmsOf (ref, 8820);
            for (const auto rate : rates)
            {
                // (0.6 s, longer at low rates: 0.2 s and the 8 192-sample window)
                const auto seconds = std::max (0.6, 0.25 + 8192.0 / rate);
                ++runs, bad += issues191z::tonal (s.name, issues191z::hold (s.channel, rate, 256, 60, seconds), rate, 256, refRms) ? 0 : 1;
                if (rate == 44100.0 || rate == 48000.0 || rate == 96000.0)
                    for (const auto block : blocks)
                        ++runs, bad += issues191z::tonal (s.name, issues191z::hold (s.channel, rate, block), rate, block, refRms) ? 0 : 1;
            }
        }
    cpu::setLevelForTest (-1);
    std::printf ("  #539 Sytrus: %d sounds, %d runs, %d not a tone\n", (int) list.size(), runs, bad);
    CHECK (bad == 0);
}

// every preset of LYNX's Sytrus bank is a tone at 48 kHz (but "Metal Storm", a noise effect by design: FL Studio's /R
// render of the bank exported as .flp has flatness 0.53 there as LYNX), and an operator at ratio 1 plays the key's own
// pitch as FL's new Sytrus (C4 = 261.6 Hz; "Sub Sine" at ratio 0.5 one octave below)
TEST (issues191z_539_sytrus_bank_presets_are_tones_at_the_keys_pitch)
{
    using namespace lynx;
    const auto base = natives::makeChannel (InstrumentKind::sytrus, {});
    CHECK (base.has_value());
    if (! base)
        return;
    const auto& bank = banks::bankOf (InstrumentKind::sytrus);
    CHECK (bank.size() >= 20);
    int tones = 0;
    for (std::size_t k = 0; k < bank.size(); ++k)
    {
        const auto c = banks::withPreset (*base, (int) k);
        CHECK (c.has_value());
        if (! c)
            continue;
        const auto y = issues191z::hold (*c, 48000.0, 480, 60, 0.8);
        const auto f = issues191z::flatness (y, 14400);
        CHECK (issues191z::finite (y));
        if (bank[k].name == "Metal Storm")
            continue;
        if (f < 0.2)
            ++tones;
        else
            std::printf ("  Sytrus bank preset '%s': flatness %.3f\n", bank[k].name.c_str(), f);
        if (bank[k].name == "Pure Sine")
            CHECK (std::abs (issues191z::fundamental (y, 14400, 48000.0) / 261.63 - 1.0) < 0.01);
        if (bank[k].name == "Sub Sine")
            CHECK (std::abs (issues191z::fundamental (y, 14400, 48000.0) / 130.81 - 1.0) < 0.01);
    }
    CHECK (tones == (int) bank.size() - 1);
}

// Ogun and Autogun (one engine): their new channels and bank presets are tones at 44.1 kHz and above at every block
// size and CPU dispatch level, and the dispatch levels give the same samples (round 191z: Ogun's AVX loops now follow
// core/CpuFeatures.h, so LYNX_CPU and these tests reach the plain loops too)
TEST (issues191z_539_ogun_autogun_play_tones_at_every_block_and_level)
{
    using namespace lynx;
    std::vector<issues191z::Sound> list;
    for (auto& s : issues191z::sounds (true))
        if (s.channel.instrument != InstrumentKind::sytrus)
            list.push_back (s);
    CHECK (list.size() >= 2);
    int bad = 0, runs = 0;
    for (const auto& s : list)
    {
        std::vector<float> first;
        for (const int level : { -1, (int) cpu::sse2, (int) cpu::baseline })
        {
            cpu::setLevelForTest (level);
            const auto ref = issues191z::hold (s.channel, 44100.0, 256);
            const auto refRms = issues191z::rmsOf (ref, 8820);
            if (level == -1)
                first = ref;
            else
                CHECK (ref == first);
            for (const auto rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
                for (const auto block : { 256, 441, 480, 7, 1024 })
                    if (block == 256 || rate == 48000.0)
                        ++runs, bad += issues191z::tonal (s.name, issues191z::hold (s.channel, rate, block), rate, block, refRms) ? 0 : 1;
        }
    }
    cpu::setLevelForTest (-1);
    std::printf ("  #539 Ogun / Autogun: %d sounds, %d runs, %d not a tone\n", (int) list.size(), runs, bad);
    CHECK (bad == 0);
}

// Below an internal rate of 88.2 kHz (quality 0 / 1 at 44.1 / 48 kHz, every quality at 22.05 / 32 kHz) Ogun's held
// note turns grainy, close to noise. FL's own Ogun_x64.dll does the same: run headless through REA round 37's harness
// (og.exe, the installation's DLL unmodified) on this new channel's state, a held C4 at velocity 0.8, 256-sample blocks,
// flatness of 4 096 samples at 0.3 s: quality 2 at 22 050 Hz 0.568, at 32 000 Hz 0.600, at 44 100 Hz 0.005 (LYNX 0.568
// / 0.600 / 0.006). So it stays: pinned here so a change shows.
TEST (issues191z_539_ogun_grain_below_88k_matches_fls_dll)
{
    using namespace lynx;
    const auto c = natives::makeChannel (InstrumentKind::ogun, {});
    CHECK (c.has_value());
    if (! c)
        return;
    const struct { double rate, dll; } cases[] { { 22050.0, 0.568 }, { 32000.0, 0.600 }, { 44100.0, 0.005 } };
    for (const auto& k : cases)
    {
        const auto y = issues191z::hold (*c, k.rate, 256, 60, 0.6);
        const auto f = issues191z::flatness4k (y, (std::size_t) (0.3 * k.rate));
        std::printf ("  Ogun new channel at %.0f Hz: flatness %.3f (FL's DLL %.3f)\n", k.rate, f, k.dll);
        CHECK (std::abs (f - k.dll) < 0.03);
    }
}

// ------------------------------------------------------------------------------------------------------------------
// #540 "Fine Pitch translates incorrectly": FL's note fine pitch is one byte, 120 = none, 10 cents a step (0…240 =
// −1200…+1200 cents; FL 2026's own offline render of notes with the bytes 108 / 132 / 150 / 90 / 240 / 0 played them
// at −120 / +120 / +300 / −300 / +1200 / −1200 cents). LYNX read one cent a step (a tenth) and kept ±120 cents.

TEST (issues191z_540_fl_byte_is_ten_cents_a_step)
{
    using namespace lynx;
    CHECK (finepitch::ofFlByte (120) == 0.0f && finepitch::ofFlByte (132) == 120.0f && finepitch::ofFlByte (108) == -120.0f);
    CHECK (finepitch::ofFlByte (150) == 300.0f && finepitch::ofFlByte (90) == -300.0f);
    CHECK (finepitch::ofFlByte (240) == 1200.0f && finepitch::ofFlByte (0) == -1200.0f && finepitch::ofFlByte (255) == 1200.0f);
    CHECK (finepitch::flByteOf (0.0) == 120 && finepitch::flByteOf (120.0) == 132 && finepitch::flByteOf (-1200.0) == 0);
    CHECK (finepitch::flByteOf (1200.0) == 240 && finepitch::flByteOf (5000.0) == 240 && finepitch::flByteOf (12.0) == 121);
    CHECK (finepitch::flByteOf (-12.0) == 119 && finepitch::flByteOf (std::nan ("")) == 120);
    CHECK (finepitch::clampCents (1500.0f) == 1200.0f && finepitch::clampCents (-300.0f) == -300.0f);
    // the lanes: FL's whole range (the piano roll's and the graph editor's fine pitch lane, notetools' Level)
    Note n;
    n.finePitch = 1200.0f;
    CHECK (notetools::levelValue (n, notetools::Level::finePitch) == 1.0f);
    n.finePitch = -1200.0f;
    CHECK (notetools::levelValue (n, notetools::Level::finePitch) == 0.0f);
    notetools::setLevelValue (n, notetools::Level::finePitch, 0.625f);
    CHECK (n.finePitch == 300.0f);
    CHECK (notetools::levelDefault (notetools::Level::finePitch) == 0.5f);
}

namespace issues191z
{
lynx::Song fineSong (lynx::InstrumentKind kind, const std::vector<float>& cents)
{
    using namespace lynx;
    Song s;
    s.bpm = 120.0;
    s.mode = PlayMode::pattern;
    s.mixer = Song::defaultMixer (1);
    ChannelDef c;
    c.name = "Fine";
    c.instrument = kind;
    c.volume = 1.0f;
    c.mixerTrack = 1;
    s.channels.push_back (c);
    s.patterns.emplace_back();
    std::int64_t at = 0;
    for (const auto f : cents)
    {
        Note n;
        n.start = at;
        n.length = ppq - ppq / 8;
        n.channel = 0;
        n.key = 60;
        n.velocity = 0.8f;
        n.finePitch = f;
        s.patterns[0].notes.push_back (n);
        at += ppq;
    }
    return s;
}
} // namespace issues191z

TEST (issues191z_540_flp_round_trip_keeps_fls_steps)
{
    using namespace lynx;
    const std::vector<float> cents { 0.0f, 12.0f, -12.0f, 120.0f, -120.0f, 300.0f, -300.0f, 1200.0f, -1200.0f, 250.0f };
    const auto song = issues191z::fineSong (InstrumentKind::synth, cents);
    flpexport::Options options;
    options.lynxOnly = flpexport::LynxOnly::substitute;
    flpexport::Report report;
    const auto project = flp::parseProject (flpexport::exportFlp (song, options, report));
    std::vector<int> bytes;
    for (const auto& p : project.patterns)
        for (const auto& n : p.notes)
            bytes.push_back ((int) n.finePitch);
    // FL's bytes: 10 cents a step (±12 cents is between FL's steps: the nearest, ±10)
    const std::vector<int> want { 120, 121, 119, 132, 108, 150, 90, 240, 0, 145 };
    CHECK (bytes == want);
    const auto back = importFlp (project, fx171e::importOptions());
    std::vector<float> got;
    for (const auto& p : back.patterns)
        for (const auto& n : p.notes)
            got.push_back (n.finePitch);
    const std::vector<float> wantCents { 0.0f, 10.0f, -10.0f, 120.0f, -120.0f, 300.0f, -300.0f, 1200.0f, -1200.0f, 250.0f };
    CHECK (got == wantCents);
    // and again: the same bytes
    flpexport::Report again;
    const auto second = flp::parseProject (flpexport::exportFlp (back, options, again));
    std::vector<int> bytes2;
    for (const auto& p : second.patterns)
        for (const auto& n : p.notes)
            bytes2.push_back ((int) n.finePitch);
    CHECK (bytes2 == want);
}

TEST (issues191z_540_fl_score_files_use_the_same_byte)
{
    using namespace lynx;
    // FL's piano roll score (.fsc, File › Save score as / Open score): the same 24-byte records, the same byte
    std::vector<Note> notes;
    for (const auto f : { 0.0f, 120.0f, -300.0f, 1200.0f })
    {
        Note n;
        n.start = (std::int64_t) notes.size() * ppq;
        n.finePitch = f;
        notes.push_back (n);
    }
    const auto bytes = prtools::writeScore (notes);
    const auto score = prtools::parseScore (bytes);
    CHECK (score.has_value());
    if (! score)
        return;
    const auto back = prtools::notesFromScore (*score, 0);
    std::vector<float> got;
    for (const auto& n : back)
        got.push_back (n.finePitch);
    CHECK ((got == std::vector<float> { 0.0f, 120.0f, -300.0f, 1200.0f }));
    const auto project = flp::parseProject (bytes);
    std::vector<int> fine;
    for (const auto& p : project.patterns)
        for (const auto& n : p.notes)
            fine.push_back ((int) n.finePitch);
    CHECK ((fine == std::vector<int> { 120, 132, 90, 240 }));
}

TEST (issues191z_540_hosted_plugin_gets_the_whole_offset)
{
    using namespace lynx;
    const auto up = hostpitch::of (60, 1200.0f, hostpitch::Format::vst3);
    CHECK (up.key == 72 && std::abs (up.tuning) < 1e-3f);
    const auto down = hostpitch::of (60, -300.0f, hostpitch::Format::midi);
    CHECK (down.key == 57);
    const auto part = hostpitch::of (60, 120.0f, hostpitch::Format::vst3);
    CHECK (part.key == 61 && std::abs (part.tuning - 20.0f) < 1e-3f);
}

// the render: a note's fine pitch reaches the engines whole (LYNX Synth, the Sampler-based natives, FL's natives)
TEST (issues191z_540_render_pitch_follows_fine_pitch)
{
    using namespace lynx;
    const std::vector<float> cents { 0.0f, 120.0f, 300.0f, 1200.0f, -1200.0f, -300.0f };
    std::vector<std::pair<std::string, ChannelDef>> list;
    {
        ChannelDef c;
        c.instrument = InstrumentKind::synth;
        list.push_back ({ "LYNX Synth", c });
    }
    for (const auto kind : { InstrumentKind::threeosc, InstrumentKind::sytrus })
        if (const auto c = natives::makeChannel (kind, {}))
            list.push_back ({ natives::instrumentEngine (kind)->name, *c });
    int checked = 0, wrong = 0;
    for (auto& [name, channel] : list)
    {
        auto song = issues191z::fineSong (channel.instrument, cents);
        channel.volume = 1.0f, channel.mixerTrack = 1;
        song.channels[0] = channel;
        const auto audio = follow191kc::renderSong (song, (int) cents.size() * 24000);
        const auto ref = issues191z::fundamental (audio, 4000, 48000.0);
        for (std::size_t i = 1; i < cents.size(); ++i)
        {
            const auto f = issues191z::fundamental (audio, i * 24000 + 4000, 48000.0);
            const auto measured = 1200.0 * std::log2 (f / ref);
            ++checked;
            if (std::abs (measured - (double) cents[i]) > 15.0)
            {
                ++wrong;
                std::printf ("  %s: note at %+.0f cents plays %+.1f cents (%.2f Hz vs %.2f Hz)\n", name.c_str(), cents[i], measured, f, ref);
            }
        }
        std::printf ("  %s: fine pitch checked on %d notes\n", name.c_str(), (int) cents.size() - 1);
    }
    CHECK (checked >= 5);
    CHECK (wrong == 0);
}
