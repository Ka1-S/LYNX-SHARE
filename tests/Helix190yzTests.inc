// Round 190yz (row A-Helix:6.0:30767e): Helix's sample / grain paths under tools/helixfuzz.cpp (scripts/helixfuzz-asan.sh:
// ASan + UBSan). Each finding's own case: the fuzzer's replay (`helixfuzz --mode … --seed … --iter …`) is in the round's
// NOTES. Uses the helpers of Helix190mtTests.inc and Helix190ocTests.inc. No data file.

#include <atomic>
#include <limits>
#include <thread>

#include "core/WavetableSynth.h"

namespace helix190yz
{
namespace w = lynx::wt;
// renders `n` samples in odd blocks (a control step stays open across the calls) and says whether all were finite and sane
inline bool play (w::Engine& e, int n, std::vector<float>* keep = nullptr)
{
    std::vector<float> l (4096), r (4096);
    bool ok = true;
    for (int done = 0, block = 37; done < n; done += block, block = block * 7 % 1013 + 1)
    {
        const auto c = std::min (block, n - done);
        std::fill (l.begin(), l.begin() + c, 0.0f), std::fill (r.begin(), r.begin() + c, 0.0f);
        e.render (l.data(), r.data(), c, 120.0, -1.0);
        for (int i = 0; i < c; ++i)
        {
            ok = ok && std::isfinite (l[(std::size_t) i]) && std::isfinite (r[(std::size_t) i]) && std::fabs (l[(std::size_t) i]) < 8.0f;
            if (keep != nullptr)
                keep->push_back (l[(std::size_t) i]);
        }
    }
    return ok;
}
} // namespace helix190yz

// helixfuzz (engine, ASan "heap-buffer-overflow" in grainStep's read): a backwards grain keeps its read position in the
// sample it started in; the sample replaced by a much shorter one while it played (another file dropped on the editor), it
// read from that position down, far past the new sample's end. Such a grain now ends (Engine::Impl::grainStep).
TEST (helix190yz_backwards_grains_survive_a_shorter_sample)
{
    namespace w = lynx::wt;
    for (const bool clean : { false, true }) // (the grains read the sample itself / its band-limited levels)
    {
        auto s = helix190oc::patch();
        helix190mt::x3 (s, w::ext3::grainOn, 1.0);
        helix190mt::x3 (s, w::ext3::grainSize, 0.4);
        helix190mt::x3 (s, w::ext3::grainPosition, 0.9);
        helix190mt::x3 (s, w::ext3::grainSpray, 0.0);
        helix190oc::x4 (s, w::ext4::grainReverse, 1.0);
        s[(std::size_t) (w::ext2Base + w::ext2::sampleRoot)] = 60.0;
        const auto longOne = helix190mt::saw (110.0, 4.0);
        const auto shortOne = helix190mt::saw (220.0, 0.25); // (the old grains sit at 3.6 s, far past its end)
        const auto longLevels = w::sampleLevels (longOne), shortLevels = w::sampleLevels (shortOne);
        w::Engine e;
        e.prepare (48000.0);
        e.setSample (&longOne);
        e.setSampleLevels (clean ? longLevels.get() : nullptr);
        e.setState (s.data());
        e.note (clean ? 84 : 60, 1.0f); // (84: two octaves up, the grains read a level)
        CHECK (helix190yz::play (e, 9000));
        e.setSample (&shortOne);
        e.setSampleLevels (clean ? shortLevels.get() : nullptr);
        std::vector<float> after;
        CHECK (helix190yz::play (e, 24000, &after));
        // the new sample's own grains go on (it holds whole grains)
        CHECK (helix190ja::rms (after, 12000, 24000, 1) > 1.0e-4);
    }
}

// helixfuzz (decode, ASan SEGV in sampleStepT's read): a sample whose rate in the channel's data is not a number
// (std::clamp lets a NaN through) made every read position NaN, and (int) NaN read the sample far outside it. The rate
// now decodes as 44.1 kHz, and a NaN position ends the read (Engine::Impl::sampleStepT).
TEST (helix190yz_a_sample_rate_that_is_not_a_number)
{
    namespace w = lynx::wt;
    w::HelixUserData d;
    d.sample = helix190mt::saw (220.0, 0.5);
    auto bytes = w::encodeUserData (d);
    // the SMPL chunk: tag, u32 size, u16 name length, the name, then the f64 rate
    bool patched = false;
    for (std::size_t i = 0; i + 16 < bytes.size() && ! patched; ++i)
        if (std::memcmp (bytes.data() + i, "SMPL", 4) == 0)
        {
            const auto nameLen = (std::size_t) bytes[i + 8] | ((std::size_t) bytes[i + 9] << 8);
            const auto nan = std::numeric_limits<double>::quiet_NaN();
            std::memcpy (bytes.data() + i + 10 + nameLen, &nan, 8);
            patched = true;
        }
    CHECK (patched);
    w::HelixUserData out;
    CHECK (w::decodeUserData (bytes, out) && out.sample.frames() == d.sample.frames() && out.sample.rate == 44100.0);

    // the engine handed such a sample directly (any caller): no read outside it, silence instead
    for (const bool clean : { false, true })
    {
        w::SampleBuffer bad = d.sample;
        bad.rate = std::numeric_limits<double>::quiet_NaN();
        auto s = helix190mt::patch();
        s[(std::size_t) (w::ext2Base + w::ext2::sampleOn)] = 1.0;
        s[(std::size_t) (w::ext2Base + w::ext2::sampleLoop)] = 1.0;
        helix190mt::x3 (s, w::ext3::sampleClean, clean ? 1.0 : 0.0);
        w::Engine e;
        e.prepare (48000.0);
        e.setSample (&bad);
        e.setState (s.data());
        e.note (60, 1.0f);
        CHECK (helix190yz::play (e, 4800));
    }
}

// The instrument hands the sample, its band-limited levels and its partials to the audio thread as one set (round 190yz,
// HelixInstrument::take): a sample replaced many times while notes play, from another thread, never plays with another
// sample's levels (the ASan run of `helixfuzz --mode inst` covers the race itself)
TEST (helix190yz_sample_swaps_from_another_thread)
{
    namespace w = lynx::wt;
    auto inst = lynx::makeHelixInstrument();
    lynx::ChannelDef ch;
    ch.instrument = lynx::InstrumentKind::helix;
    {
        const auto v = lynx::helixDefaults();
        ch.modelParams.assign (v.begin(), v.end());
    }
    ch.modelParams[(std::size_t) (w::ext2Base + w::ext2::sampleOn)] = 1.0f;
    ch.modelParams[(std::size_t) (w::ext3Base + w::ext3::grainOn)] = 1.0f;
    ch.modelParams[(std::size_t) (w::ext4Base + w::ext4::grainReverse)] = 0.5f;
    std::vector<std::vector<std::uint8_t>> datas;
    for (const double seconds : { 2.0, 0.02, 0.5, 0.004 })
    {
        w::HelixUserData d;
        d.sample = helix190mt::saw (110.0, seconds);
        datas.push_back (w::encodeUserData (d));
    }
    ch.pluginState = datas[0];
    inst->configure (ch, 120.0);
    inst->prepare (48000.0);
    std::atomic<bool> stop { false };
    std::thread ui ([&] {
        auto c = ch;
        for (int k = 0; ! stop.load(); ++k)
        {
            c.pluginState = datas[(std::size_t) (k % 4)];
            inst->configure (c, 120.0);
            std::this_thread::sleep_for (std::chrono::microseconds (300));
        }
    });
    std::vector<float> l (256), r (256);
    bool ok = true;
    for (int b = 0; b < 600; ++b)
    {
        if (b % 40 == 0)
            inst->noteOn (60 + b % 24, 1.0f);
        if (b % 40 == 30)
            inst->noteOff (60 + (b - 30) % 24);
        std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f);
        inst->render (l.data(), r.data(), 256, 1.0f, 1.0f);
        for (const auto v : l)
            ok = ok && std::isfinite (v) && std::fabs (v) < 8.0f;
    }
    stop.store (true);
    ui.join();
    CHECK (ok);
}
