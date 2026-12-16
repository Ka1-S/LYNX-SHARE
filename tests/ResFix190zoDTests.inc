// Round 190zo-D (D1): a sample over 30 s (SampleLibrary::streamAboveSeconds) is read from the memory-mapped disk cache:
// its SampleData vectors are empty and its audio is behind mappedLeft / mappedRight. FL Studio Mobile's DW Sampler and
// Slicer read the vectors directly, so such a sample played silent / was analysed empty there. These tests hand each
// player the same 35 s sample twice, held in RAM and "mapped" (the same floats behind the mapped pointers, empty
// vectors, as SampleLibrary's mapped copy): the output must be the same, sample for sample, and sound past 30 s.
// (The app's own check, --selftest resfix190zoD, does the same with the real SampleLibrary and a 35 s WAV.)

#include "core/FlmDwSampler.h"
#include "core/FlmSlicer.h"
#include "core/FruitySlicer.h"

namespace resfix190zoD
{
constexpr double rate = 44100.0;
constexpr int seconds = 35;

// 35 s stereo: a decaying noise hit every half second (left and right differ), so a slicer finds slices all along
inline std::shared_ptr<lynx::SampleData> longInRam()
{
    auto d = std::make_shared<lynx::SampleData>();
    d->sampleRate = rate;
    const auto frames = (std::size_t) (seconds * rate);
    d->left.resize (frames);
    d->right.resize (frames);
    std::uint32_t seed = 12345;
    const auto hitEvery = (std::size_t) (rate / 2);
    for (std::size_t i = 0; i < frames; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const auto noise = ((float) (seed >> 8) / 16777216.0f) * 2.0f - 1.0f;
        const auto since = (double) (i % hitEvery) / rate;
        const auto env = (float) std::exp (-since * 18.0);
        d->left[i] = 0.6f * env * noise;
        d->right[i] = 0.5f * env * noise + 0.05f * (float) std::sin ((double) i * 0.03);
    }
    return d;
}

// the same floats as SampleLibrary's mapped copy holds them: empty vectors, the audio behind the mapped pointers
inline std::shared_ptr<lynx::SampleData> mappedTwin (const lynx::SampleData& ram)
{
    struct Store
    {
        std::vector<float> l, r;
    };
    auto store = std::make_shared<Store>();
    store->l = ram.left;
    store->r = ram.right;
    auto d = std::make_shared<lynx::SampleData>();
    d->sampleRate = ram.sampleRate;
    d->mappedLeft = store->l.data();
    d->mappedRight = store->r.empty() ? nullptr : store->r.data();
    d->mappedFrames = store->l.size();
    d->mapping = store;
    return d;
}

inline bool sounds (const std::vector<float>& x, double fromSeconds, double toSeconds)
{
    const auto a = (std::size_t) (fromSeconds * rate), b = std::min (x.size(), (std::size_t) (toSeconds * rate));
    for (auto i = a; i < b; ++i)
        if (std::abs (x[i]) > 1.0e-3f)
            return true;
    return false;
}

// renders `inst` for `total` seconds in 512-frame blocks after the given notes
inline std::vector<float> play (lynx::Instrument& inst, std::initializer_list<int> keys, double total)
{
    for (const auto k : keys)
        inst.noteOn (k, 1.0f);
    const auto n = (int) (total * rate);
    std::vector<float> l ((std::size_t) n, 0.0f), r ((std::size_t) n, 0.0f);
    for (int at = 0; at < n; at += 512)
        inst.render (l.data() + at, r.data() + at, std::min (512, n - at), 1.0f, 1.0f);
    // left and right, one after the other: both compared
    l.insert (l.end(), r.begin(), r.end());
    return l;
}
} // namespace resfix190zoD

TEST (resfix190zoD_flm_dw_sampler_plays_a_mapped_sample_over_30_seconds)
{
    using namespace lynx;
    namespace t = resfix190zoD;
    const auto ram = t::longInRam();
    const auto mapped = t::mappedTwin (*ram);
    CHECK (mapped->isMapped() && mapped->left.empty() && mapped->frames() == ram->frames());

    // one zone over every key, root 60; the module's defaults (sustain full: the note holds the whole sample)
    const auto render = [] (std::shared_ptr<const SampleData> s, bool reverse) {
        std::vector<float> values (flmdw::defaults, flmdw::defaults + flmdw::paramCount);
        values[flmdw::param::reverse] = reverse ? 1.0f : 0.0f;
        ChannelDef c;
        c.instrument = InstrumentKind::sampler;
        c.modelParams = flmdw::channelParams (values, 2, false, { true });
        SampleZone z;
        z.path = "C:/long.wav";
        c.zones = { z };
        std::vector<flmdw::EngineZone> zones { { z, true, std::move (s) } };
        auto inst = flmdw::makeInstrument (std::move (zones));
        inst->prepare (t::rate);
        inst->configure (c, 120.0);
        return t::play (*inst, { 60 }, t::seconds + 0.5);
    };
    for (const bool reverse : { false, true })
    {
        const auto a = render (ram, reverse), b = render (mapped, reverse);
        CHECK (a == b);
        // it sounds past 30 s and up to the sample's end (forwards), and from the start (backwards: the end first)
        CHECK (t::sounds (b, 30.5, 31.0) && t::sounds (b, 34.5, 35.0) && t::sounds (b, 0.0, 0.5));
    }
}

TEST (resfix190zoD_flm_slicer_analyses_and_plays_a_mapped_sample_over_30_seconds)
{
    using namespace lynx;
    namespace t = resfix190zoD;
    const auto ram = t::longInRam();
    const auto mapped = t::mappedTwin (*ram);

    // the analysis: the same slices, and slices past 30 s (one hit every half second)
    const auto a = flmslicer::slices (*ram, 0.25f), b = flmslicer::slices (*mapped, 0.25f);
    CHECK (a == b);
    CHECK (b.size() >= 40 && b.back() > (std::int64_t) (30.0 * t::rate));

    // the voice: the last slice (past 30 s; Sust 0 = only its slice) and the first, held together
    const auto render = [&b] (std::shared_ptr<const SampleData> s) {
        ChannelDef c;
        c.instrument = InstrumentKind::sampler;
        c.modelParams = flmslicer::channelParams ({ 1.0f, 0.5f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f }, 0.25f, 0);
        auto inst = flmslicer::makeInstrument (std::move (s));
        inst->prepare (t::rate);
        inst->configure (c, 120.0);
        inst->settleNew();
        return t::play (*inst, { 0, (int) b.size() - 1 }, 1.0);
    };
    const auto x = render (ram), y = render (mapped);
    CHECK (x == y && t::sounds (y, 0.0, 0.2));
    // the last slice "to the end" (Sust 2: plays on to the sample's end): the sample's last half second sounds
    const auto toEnd = [&b] (std::shared_ptr<const SampleData> s) {
        ChannelDef c;
        c.instrument = InstrumentKind::sampler;
        c.modelParams = flmslicer::channelParams ({ 1.0f, 0.5f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f }, 0.25f, 0);
        auto inst = flmslicer::makeInstrument (std::move (s));
        inst->prepare (t::rate);
        inst->configure (c, 120.0);
        inst->settleNew();
        return t::play (*inst, { (int) b.size() - 2 }, 1.5);
    };
    const auto e1 = toEnd (ram), e2 = toEnd (mapped);
    CHECK (e1 == e2 && t::sounds (e2, 0.0, 0.3));
}

TEST (resfix190zoD_fruity_slicer_prepares_and_plays_a_mapped_sample_over_30_seconds)
{
    using namespace lynx;
    namespace t = resfix190zoD;
    const auto ram = t::longInRam();
    const auto mapped = t::mappedTwin (*ram);

    // a slice every 2 s (the last one at 34 s), one reversed, declick and fades: FL's edits on the whole sample
    auto state = fslicer::fresh ("C:\\loops\\long.wav", 44100);
    state.slices.clear();
    for (int s = 0; s < t::seconds; s += 2)
    {
        fslicer::Slice slice;
        slice.position = (std::int32_t) (s * t::rate);
        state.slices.push_back (slice);
    }
    state.slices[16].flags = 1;
    state.declick = 1;
    state.fadeInMs = 2;
    state.fadeOutMs = 20;
    const auto pa = fslicer::prepare (*ram, state), pb = fslicer::prepare (*mapped, state);
    CHECK (pa->left == pb->left && pa->right == pb->right && pb->frames() == ram->frames());
    // zero-cross check: the same starts
    std::vector<std::int32_t> starts;
    for (const auto& s : state.slices)
        starts.push_back (s.position);
    CHECK (fslicer::zeroCrossSlices (starts, *ram) == fslicer::zeroCrossSlices (starts, *mapped));

    // the instrument: the slices past 30 s (keys 60 + 15, 60 + 16 reversed, 60 + 17 the last) sound
    const auto render = [&state] (std::shared_ptr<const SampleData> prepared) {
        ChannelDef def;
        def.instrument = InstrumentKind::fruityslicer;
        def.pluginState = fslicer::write (state);
        auto inst = makeInstrument (InstrumentKind::fruityslicer, std::move (prepared));
        inst->prepare (t::rate);
        inst->configure (def, 120.0);
        inst->settleNew();
        return t::play (*inst, { fslicer::sliceKey (state, 15), fslicer::sliceKey (state, 16), fslicer::sliceKey (state, 17) }, 1.0);
    };
    const auto x = render (pa), y = render (pb);
    CHECK (x == y && t::sounds (y, 0.0, 0.5));
}
