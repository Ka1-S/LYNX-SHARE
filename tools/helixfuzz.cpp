// helixfuzz: crash / UB / NaN fuzzer for Helix (core/WavetableSynth.*), round 190yz (row A-Helix:6.0:30767e).
//
// Helix had five field crashes in its sample / grain paths (0.1.30 … 0.1.33: rounds 190rb, 190rf and the tests of
// Helix190ja/mi/ml/mt/oc). genfuzz plays FL's engines and .flp channels and never reaches Helix's sample oscillator,
// grains or partials, so this harness drives Helix alone, three ways:
//   engine   wt::Engine directly: random states (every automatable value in its range, matrix cells, tables, the
//            revision blocks 0 … 4; with --extreme also values far out of range), random samples (length 0 … 200 000,
//            mono / stereo, 1 kHz … 768 kHz, noise / saws / silence / denormals) with their band-limited levels and
//            partials, swapped / removed / replaced while voices play (the sample and its levels / partials also
//            arriving one call apart, as HelixInstrument::take hands them over), user tables, note storms over the whole
//            key range, MPE pitch / slide / pressure, slides, extreme channel pitch and bend, prepare at another rate
//            while voices sound, blocks of 1 … 4096 samples, tempo 1 … 999
//   inst     HelixInstrument (makeHelixInstrument) as the app drives it: a UI thread calls configure() with random
//            values and new / corrupt / no sample data (pluginState) while the audio thread plays notes and renders
//   decode   decodeUserData on mutated / truncated / random bytes, then the decoded data played
// Every output must be finite and below 1e4 (a blow-up); sub-normal output values are counted (a denormal tail costs
// CPU). Built with -fsanitize=address,undefined (scripts/helixfuzz-asan.sh) any memory error or UB aborts the run.
//
// Usage: helixfuzz [--mode engine|inst|decode|all] [--seed n] [--iters n] [--iter n (that one only)] [--seconds s (inst)]
//                  [--extreme] [--verbose]
// Each iteration draws from its own seed (seed × 1000003 + iteration), so `--iter n` replays a finding alone.
// Exit code: 0 = clean, 1 = a non-finite / exploding output (crashes and sanitizer reports abort on their own).

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "core/Song.h"
#include "core/WavetableSynth.h"

namespace
{
namespace w = lynx::wt;
int problems = 0;
long long subnormals = 0;
bool verbose = false, extreme = false;
thread_local std::mt19937 rng { 190 }; // (each thread its own: the UI thread of `inst` seeds its own)

float uni() { return std::uniform_real_distribution<float> (0.0f, 1.0f) (rng); }
int pick (int lo, int hi) { return std::uniform_int_distribution<int> (lo, hi) (rng); }
bool chance (float p) { return uni() < p; }

double randomRate()
{
    static const double rates[] { 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 192000.0, 8000.0, 11025.0, 384000.0 };
    return rates[(std::size_t) (chance (0.85f) ? pick (0, 5) : pick (6, 8))];
}

w::SampleBuffer randomSample()
{
    w::SampleBuffer b;
    static const double rates[] { 1000.0, 8000.0, 22050.0, 44100.0, 48000.0, 96000.0, 192000.0, 768000.0 };
    b.rate = rates[(std::size_t) pick (0, 7)];
    const int lens[] { 0, 1, 2, 3, 4, 5, 8, 9, 16, 100, 1000, 4410, 30000, 200000 };
    const auto n = lens[(std::size_t) pick (0, 13)];
    const bool stereo = chance (0.4f);
    b.l.resize ((std::size_t) n);
    if (stereo)
        b.r.resize ((std::size_t) n);
    const auto kind = pick (0, 4);
    const auto hz = 20.0 + 4000.0 * uni();
    for (int i = 0; i < n; ++i)
    {
        float y = 0.0f;
        switch (kind)
        {
            case 0: y = 2.0f * uni() - 1.0f; break;                                         // noise
            case 1: y = (float) (2.0 * std::fmod (hz * i / b.rate, 1.0) - 1.0); break;     // a raw saw
            case 2: y = 0.0f; break;                                                        // silence
            case 3: y = (i & 1) ? 1.0e-38f : -1.0e-39f; break;                              // denormals
            default: y = (i % 64) < 32 ? 1.0f : -1.0f; break;                               // a square at full scale
        }
        b.l[(std::size_t) i] = y;
        if (stereo)
            b.r[(std::size_t) i] = kind == 0 ? 2.0f * uni() - 1.0f : -y;
    }
    return b;
}

w::UserTable randomUserTable()
{
    w::UserTable t;
    t.name = "fuzz";
    t.partials = pick (1, chance (0.2f) ? w::maxUserPartials : 64);
    t.amp.resize ((std::size_t) (w::frameCount * t.partials));
    t.phase.resize (t.amp.size());
    for (std::size_t i = 0; i < t.amp.size(); ++i)
        t.amp[i] = chance (0.3f) ? 0.0f : (2.0f * uni() - 1.0f) / (float) (1 + (int) (i % (std::size_t) t.partials)),
        t.phase[i] = 6.2831853f * uni();
    return t;
}

// a random state: every value at its default, in its range, or (--extreme) out of it
std::vector<double> randomState()
{
    const auto& d = w::defaults();
    std::vector<double> s (d.begin(), d.end());
    const auto& params = lynx::helixEngineParams();
    const float pChange = uni();
    for (const auto& p : params)
        if (chance (pChange))
        {
            auto v = (double) p.low + (double) uni() * (double) (p.high - p.low);
            if (p.stepped)
                v = std::round (v);
            if (chance (0.1f))
                v = chance (0.5f) ? p.low : p.high;
            if (extreme && chance (0.02f))
                v = chance (0.5f) ? (double) p.low - 1000.0 * uni() : (double) p.high + 1000.0 * uni();
            s[(std::size_t) p.index] = v;
        }
    // the revision blocks (0 … 4: a project of any round)
    s[(std::size_t) (w::extBase + w::ext::revision)] = (double) pick (0, w::currentRevision);
    // the tables (an unknown index too: a project of a later version)
    for (int k = 0; k < w::oscCount; ++k)
        s[(std::size_t) w::oscTableIndex (k)] = chance (0.05f) ? (double) pick (-3, w::tableCount() + 3) : (double) pick (0, w::tableCount() - 1);
    for (int k = 0; k < w::oscCount; ++k)
        s[(std::size_t) (w::ext2Base + w::ext2::userTable + k)] = chance (0.3f) ? 1.0 : 0.0;
    s[(std::size_t) (w::ext2Base + w::ext2::sampleRoot)] = extreme && chance (0.05f) ? -500.0 + 1000.0 * uni() : (double) pick (0, 127);
    // the matrix: a few cells live
    const int cells = pick (0, 24);
    for (int c = 0; c < cells; ++c)
    {
        const auto t = pick (0, w::allTargetCount - 1), src = pick (0, w::allSourceCount - 1);
        s[(std::size_t) w::cellIndex (t, src)] = extreme && chance (0.05f) ? -50.0 + 100.0 * uni() : 2.0 * uni() - 1.0;
    }
    // the sources a lot of paths hinge on: the sample, the grains, the partials on more often than chance
    if (chance (0.6f))
        s[(std::size_t) (w::ext2Base + w::ext2::sampleOn)] = 1.0;
    if (chance (0.5f))
        s[(std::size_t) (w::ext3Base + w::ext3::grainOn)] = 1.0;
    if (chance (0.4f))
        s[(std::size_t) (w::ext3Base + w::ext3::specOn)] = 1.0;
    if (chance (0.5f))
        s[(std::size_t) (w::ext3Base + w::ext3::sampleClean)] = 1.0;
    return s;
}

void check (const float* l, const float* r, int n, const char* where, int iter, int step)
{
    for (int i = 0; i < n; ++i)
    {
        const auto a = l[i], b = r[i];
        if (! std::isfinite (a) || ! std::isfinite (b) || std::fabs (a) > 1.0e4f || std::fabs (b) > 1.0e4f)
        {
            std::printf ("BAD OUTPUT  %s  iter %d step %d sample %d: %g %g\n", where, iter, step, i, (double) a, (double) b);
            ++problems;
            return;
        }
        if (std::fpclassify (a) == FP_SUBNORMAL || std::fpclassify (b) == FP_SUBNORMAL)
            ++subnormals;
    }
}

// --- the engine directly
struct Data
{
    std::shared_ptr<w::SampleBuffer> sample;
    std::shared_ptr<const w::SampleLevels> levels;
    std::shared_ptr<w::SpectralData> spectral;
};
Data randomData()
{
    Data d;
    if (chance (0.15f))
        return d;
    d.sample = std::make_shared<w::SampleBuffer> (randomSample());
    if (d.sample->frames() > 0 && chance (0.8f))
        d.levels = w::sampleLevels (*d.sample);
    if (d.sample->frames() > 0 && chance (0.7f))
        d.spectral = std::make_shared<w::SpectralData> (w::analyseSpectrum (*d.sample));
    return d;
}

void engineRound (int iter)
{
    w::Engine e;
    auto rate = randomRate();
    e.prepare (rate);
    e.seed ((std::uint32_t) rng());
    auto state = randomState();
    std::vector<Data> keep; // (everything the engine was handed stays alive to the end: the caller's contract)
    keep.push_back (randomData());
    std::vector<std::shared_ptr<const w::Table>> tables;
    for (int k = 0; k < w::oscCount; ++k)
        if (chance (0.3f))
        {
            tables.push_back (w::userTableBuilt (randomUserTable()));
            e.setUserTable (k, tables.back().get());
        }
    e.setSample (keep.back().sample.get());
    e.setSampleLevels (keep.back().levels.get());
    e.setSpectral (keep.back().spectral.get());
    e.setState (state.data());
    std::vector<float> l (4096), r (4096);
    const int steps = pick (20, 120);
    for (int step = 0; step < steps; ++step)
    {
        const int events = pick (0, 6);
        for (int ev = 0; ev < events; ++ev)
        {
            const auto key = chance (0.1f) ? (chance (0.5f) ? 0 : 127) : pick (0, 127);
            switch (pick (0, 17))
            {
                case 0: case 1: case 2: case 3:
                    e.note (key, chance (0.1f) ? 1.0f / 127.0f : uni(), chance (0.2f) ? 48.0f * (2.0f * uni() - 1.0f) : 0.0f,
                            chance (0.5f) ? -1.0f : uni(), uni());
                    break;
                case 4: case 5: e.note (key, 0.0f); break;
                case 6: e.notePitch (key, 96.0f * (2.0f * uni() - 1.0f)); break;
                case 7: e.noteSlide (key, uni()); break;
                case 8: e.notePressure (key, uni()); break;
                case 9: e.slideTo ((float) pick (-12, 140) + uni(), chance (0.2f) ? 0.0f : 20000.0f * uni()); break;
                case 10: e.setPitchOffset (chance (0.1f) ? 120.0f * (2.0f * uni() - 1.0f) : 2.0f * uni() - 1.0f); break;
                case 11: e.setPitchBend (48.0f * (2.0f * uni() - 1.0f), (float) pick (1, 48)); break;
                case 12: e.setModWheel (uni()); e.setPressure (uni()); break;
                case 13: // one automatable value
                {
                    const auto& params = lynx::helixEngineParams();
                    const auto& p = params[(std::size_t) pick (0, (int) params.size() - 1)];
                    auto v = (double) p.low + (double) uni() * (double) (p.high - p.low);
                    if (extreme && chance (0.05f))
                        v = (double) p.high * 100.0;
                    e.setParam (p.index, v);
                    break;
                }
                case 14: // the sample changes while the voices play: all at once, or the sample first and its levels /
                         // partials a call later (HelixInstrument hands them over as they are made), or removed
                {
                    keep.push_back (randomData());
                    const auto& d = keep.back();
                    e.setSample (d.sample.get());
                    const auto how = pick (0, 2);
                    e.setSampleLevels (how == 0 ? d.levels.get() : nullptr);
                    e.setSpectral (how == 0 ? d.spectral.get() : how == 1 ? nullptr : d.spectral.get());
                    if (how == 1)
                    {
                        const auto n = pick (1, 700);
                        std::fill (l.begin(), l.begin() + n, 0.0f), std::fill (r.begin(), r.begin() + n, 0.0f);
                        e.render (l.data(), r.data(), n, 120.0, -1.0);
                        check (l.data(), r.data(), n, "engine/swap", iter, step);
                        e.setSampleLevels (d.levels.get());
                        e.setSpectral (d.spectral.get());
                    }
                    break;
                }
                case 15: // a whole new state (a preset applied while notes sound)
                    if (chance (0.3f))
                    {
                        state = randomState();
                        e.setValues (state.data());
                    }
                    break;
                case 16:
                    if (chance (0.2f))
                        e.allNotesOff();
                    else if (chance (0.05f))
                        e.reset();
                    break;
                default: // another rate while voices sound (a device change)
                    if (chance (0.15f))
                        e.prepare (rate = randomRate());
                    break;
            }
        }
        const auto n = chance (0.1f) ? pick (1, 7) : chance (0.2f) ? 4096 : pick (8, 1024);
        std::fill (l.begin(), l.begin() + n, 0.0f), std::fill (r.begin(), r.begin() + n, 0.0f);
        const auto tempo = chance (0.05f) ? (double) pick (1, 999) : 120.0;
        e.render (l.data(), r.data(), n, tempo, chance (0.5f) ? (double) step * 0.37 : -1.0);
        check (l.data(), r.data(), n, "engine", iter, step);
    }
    // the release: every note off, a few seconds of tail
    for (int k = 0; k < 128; ++k)
        e.note (k, 0.0f);
    for (int i = 0; i < (int) (2.0 * rate) / 4096; ++i)
    {
        std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f);
        e.render (l.data(), r.data(), 4096, 120.0, -1.0);
        check (l.data(), r.data(), 4096, "engine/release", iter, -1);
    }
    if (verbose)
        std::printf ("  engine iter %d ok (rate %.0f, %zu data sets)\n", iter, rate, keep.size());
}

// --- the instrument as the app drives it, configure() on a second thread
std::vector<std::uint8_t> randomBytes()
{
    w::HelixUserData d;
    const auto kind = pick (0, 4);
    if (kind == 0)
        return {};
    d.sample = randomSample();
    if (chance (0.3f) && d.sample.frames() > 0)
        d.spectral = w::analyseSpectrum (d.sample);
    if (chance (0.3f))
        d.tables[0] = randomUserTable();
    auto bytes = w::encodeUserData (d);
    if (kind == 4 && ! bytes.empty()) // corrupt
        for (int i = 0; i < 8; ++i)
            bytes[(std::size_t) pick (0, (int) bytes.size() - 1)] = (std::uint8_t) pick (0, 255);
    return bytes;
}

void instRound (int iter, double seconds)
{
    auto inst = lynx::makeHelixInstrument();
    lynx::ChannelDef ch;
    ch.instrument = lynx::InstrumentKind::helix;
    {
        const auto v = lynx::helixDefaults();
        ch.modelParams.assign (v.begin(), v.end());
    }
    auto rate = 48000.0;
    inst->configure (ch, 120.0);
    inst->prepare (rate);
    std::atomic<bool> stop { false };
    const auto uiSeed = (std::uint32_t) rng();
    std::thread ui ([&inst, &stop, uiSeed, ch]() mutable {
        rng.seed (uiSeed);
        while (! stop.load())
        {
            const auto what = pick (0, 3);
            if (what == 0)
                ch.pluginState = randomBytes();
            else if (what == 1)
            {
                const auto s = randomState();
                ch.modelParams.assign (s.begin(), s.end());
            }
            else if (what == 2) // a sound source on / off (the levels and partials made on demand)
            {
                const int idx[] { w::ext2Base + w::ext2::sampleOn, w::ext3Base + w::ext3::grainOn, w::ext3Base + w::ext3::specOn,
                                  w::ext3Base + w::ext3::sampleClean };
                ch.modelParams[(std::size_t) idx[pick (0, 3)]] = chance (0.5f) ? 1.0f : 0.0f;
                ch.modelParams[(std::size_t) (w::extBase + w::ext::revision)] = (float) w::currentRevision;
            }
            inst->configure (ch, 60.0 + 120.0 * uni());
            std::this_thread::sleep_for (std::chrono::microseconds (pick (0, 3000)));
        }
    });
    std::vector<float> l (4096), r (4096);
    const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double> (seconds);
    int step = 0;
    while (std::chrono::steady_clock::now() < until)
    {
        for (int ev = pick (0, 4); ev > 0; --ev)
        {
            const auto key = pick (0, 127);
            switch (pick (0, 7))
            {
                case 0: case 1: case 2: inst->noteOn (key, uni()); break;
                case 3: case 4: inst->noteOff (key); break;
                case 5: inst->pitchBend (24.0f * (2.0f * uni() - 1.0f)); break;
                case 6:
                {
                    const auto& params = lynx::helixEngineParams();
                    const auto& p = params[(std::size_t) pick (0, (int) params.size() - 1)];
                    inst->setParameter (p.index, uni());
                    break;
                }
                default: inst->slideTo (key, 0.0f, 2000.0f * uni()); break;
            }
        }
        const auto n = chance (0.1f) ? pick (1, 7) : pick (8, 2048);
        std::fill (l.begin(), l.begin() + n, 0.0f), std::fill (r.begin(), r.begin() + n, 0.0f);
        inst->render (l.data(), r.data(), n, 1.0f, 1.0f);
        check (l.data(), r.data(), n, "inst", iter, step++);
    }
    stop.store (true);
    ui.join();
    if (verbose)
        std::printf ("  inst iter %d ok (%d blocks)\n", iter, step);
}

// --- decodeUserData on bad bytes, then the data played
void decodeRound (int iter)
{
    w::HelixUserData d;
    d.sample = randomSample();
    if (chance (0.5f) && d.sample.frames() > 0)
        d.spectral = w::analyseSpectrum (d.sample);
    if (chance (0.5f))
        d.tables[(std::size_t) pick (0, 2)] = randomUserTable();
    auto bytes = w::encodeUserData (d);
    if (bytes.empty())
        bytes = { 'H', 'L', 'X', '2', 1, 0 };
    const auto how = pick (0, 3);
    if (how == 0)
        bytes.resize ((std::size_t) pick (0, (int) bytes.size()));
    else if (how == 1)
        for (int i = pick (1, 32); i > 0; --i)
            bytes[(std::size_t) pick (0, (int) bytes.size() - 1)] = (std::uint8_t) pick (0, 255);
    else if (how == 2) // the sample's rate as a NaN / inf / huge double (the bytes after the name)
    {
        for (std::size_t i = 0; i + 8 < bytes.size(); ++i)
            if (std::memcmp (bytes.data() + i, "SMPL", 4) == 0)
            {
                const double bad[] { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -1.0, 0.0, 1.0e300 };
                const auto v = bad[(std::size_t) pick (0, 4)];
                std::uint16_t nameLen = 0; // (encodeUserData: tag, u32 size, u16 name length, the name, f64 rate)
                std::memcpy (&nameLen, bytes.data() + i + 8, 2);
                const auto at = i + 8 + 2 + (std::size_t) nameLen;
                if (nameLen < 1024 && at + 8 <= bytes.size())
                    std::memcpy (bytes.data() + at, &v, 8);
                break;
            }
    }
    else
        for (auto& b : bytes)
            if (chance (0.01f))
                b = (std::uint8_t) pick (0, 255);
    w::HelixUserData out;
    (void) w::decodeUserData (bytes, out);
    // play it through the instrument (configure decodes it again and makes the levels / partials)
    auto inst = lynx::makeHelixInstrument();
    lynx::ChannelDef ch;
    ch.instrument = lynx::InstrumentKind::helix;
    const auto v = lynx::helixDefaults();
    ch.modelParams.assign (v.begin(), v.end());
    ch.modelParams[(std::size_t) (w::oscBase (0) + w::osc::on)] = 0.0f;
    ch.modelParams[(std::size_t) (w::ext2Base + w::ext2::sampleOn)] = 1.0f;
    ch.modelParams[(std::size_t) (w::ext3Base + w::ext3::grainOn)] = chance (0.5f) ? 1.0f : 0.0f;
    ch.modelParams[(std::size_t) (w::ext3Base + w::ext3::specOn)] = chance (0.5f) ? 1.0f : 0.0f;
    ch.modelParams[(std::size_t) (w::ext4Base + w::ext4::grainReverse)] = chance (0.5f) ? 1.0f : 0.0f;
    for (int k = 0; k < w::oscCount; ++k)
        ch.modelParams[(std::size_t) (w::ext2Base + w::ext2::userTable + k)] = 1.0f;
    ch.pluginState = bytes;
    inst->prepare (48000.0);
    inst->configure (ch, 120.0);
    std::vector<float> l (512), r (512);
    inst->noteOn (pick (20, 100), 1.0f);
    for (int i = 0; i < 40; ++i)
    {
        std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f);
        inst->render (l.data(), r.data(), 512, 1.0f, 1.0f);
        check (l.data(), r.data(), 512, "decode", iter, i);
    }
}
} // namespace

int main (int argc, char** argv)
{
    std::string mode = "all";
    int iters = 200, only = -1;
    std::uint32_t seed = 190;
    double seconds = 5.0;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        const auto next = [&] { return i + 1 < argc ? std::string (argv[++i]) : std::string(); };
        if (a == "--mode")
            mode = next();
        else if (a == "--seed")
            seed = (std::uint32_t) std::stoul (next());
        else if (a == "--iter")
            only = std::stoi (next());
        else if (a == "--iters")
            iters = std::stoi (next());
        else if (a == "--seconds")
            seconds = std::stod (next());
        else if (a == "--extreme")
            extreme = true;
        else if (a == "--verbose")
            verbose = true;
        else
        {
            std::printf ("usage: helixfuzz [--mode engine|inst|decode|all] [--seed n] [--iters n] [--seconds s] [--extreme] [--verbose]\n");
            return 2;
        }
    }
    (void) w::table (0);
    const auto t0 = std::chrono::steady_clock::now();
    const auto run = [&] (const char* name, int count, auto&& round) {
        if (mode != name && mode != "all")
            return;
        for (int i = 0; i < count; ++i)
            if (only < 0 || only == i)
            {
                std::fprintf (stderr, "%s iter %d\n", name, i);
                rng.seed (seed * 1000003u + (std::uint32_t) i);
                round (i);
            }
    };
    run ("engine", iters, [] (int i) { engineRound (i); });
    run ("decode", iters, [] (int i) { decodeRound (i); });
    run ("inst", std::max (1, iters / 50), [seconds] (int i) { instRound (i, seconds); });
    const auto secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("helixfuzz %s: %d problem(s), %lld sub-normal output values, %.1f s\n", mode.c_str(), problems, subnormals, secs);
    return problems > 0 ? 1 : 0;
}
