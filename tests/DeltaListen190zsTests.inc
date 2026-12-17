// Round 190zs (issue #524, LYNX extra, core/DeltaListen.h): Delta listen per effect slot. A slot listened to as its
// delta plays its output minus its input delayed by its latency as the PDC plan counts it: a slot that changes nothing
// (a gain of 1 with any latency, a switched-off slot) gives exact silence. Only the live engine's state has it
// (RackState::Factories::deltaUnits); without it every render is what it was.

#include "core/DeltaListen.h"

namespace delta190zs
{
using namespace lynx;

// a gain with a latency: out(t) = gain * in(t - latency)
class GainLatent final : public Effect
{
public:
    GainLatent (float g, int samples) : gain (g), latency (samples), line (std::max (1, samples)) {}
    void prepare (double) noexcept override {}
    void reset() noexcept override {}
    void process (float* l, float* r, int n, const EffectParams&, double) noexcept override
    {
        if (latency > 0)
            line.process (l, r, n);
        for (int k = 0; k < n; ++k)
        {
            l[k] *= gain;
            r[k] *= gain;
        }
    }
    int latencySamples() const noexcept override { return latency; }

private:
    float gain;
    int latency;
    DelayLine line;
};

// noise from channel 0 into insert 1, whose slot 0 is the plugin `unit`
inline Song song (bool slotOn = true)
{
    Song s;
    s.mixer = Song::defaultMixer (2);
    s.bpm = 120.0;
    ChannelDef c;
    c.instrument = InstrumentKind::sampler;
    c.samplePath = "noise";
    c.volume = 1.0f;
    c.mixerTrack = 1;
    s.channels.push_back (c);
    s.patterns.emplace_back();
    EffectSlot fx;
    fx.kind = EffectKind::plugin;
    fx.plugin.id = "unit";
    fx.smartDisable = false;
    fx.enabled = slotOn;
    s.mixer[1].effects.push_back (fx);
    return s;
}

inline RackState::Factories factories (std::shared_ptr<Effect> unit, bool delta)
{
    RackState::Factories f;
    f.samples = [] (const std::string&) {
        auto d = std::make_shared<SampleData>();
        d->sampleRate = 48000.0;
        d->left.resize (96000);
        std::uint32_t x = 12345u;
        for (auto& v : d->left)
        {
            x = x * 1664525u + 1013904223u;
            v = (float) ((int) (x >> 8) - (1 << 23)) / (float) (1 << 24); // (-0.5 .. 0.5)
        }
        return std::shared_ptr<const SampleData> (d);
    };
    f.pluginEffects = [unit] (const PluginRef&, double) { return unit; };
    if (delta)
        f.deltaUnits = { unit.get() };
    return f;
}

// the Master's left output of `blocks` blocks of 256, a note held on channel 0 from the start; `rebuildAt` > 0: the rack
// is built again (with the one before) at that block, as an unrelated edit does
inline std::vector<float> render (const Song& s, std::shared_ptr<Effect> unit, bool delta, int blocks = 40, int rebuildAt = 0)
{
    auto state = RackState::build (s, nullptr, 48000.0, factories (unit, delta));
    RackRenderer renderer;
    renderer.prepare (48000.0, 256);
    LiveEventQueue live;
    NoteEvent on;
    on.channel = 0;
    on.key = 60;
    on.velocity = 1.0f;
    live.push (on);
    std::vector<float> out, l (256), r (256);
    for (int b = 0; b < blocks; ++b)
    {
        if (rebuildAt > 0 && b == rebuildAt)
            state = RackState::build (s, state.get(), 48000.0, factories (unit, delta));
        renderer.process (state.get(), false, 0.0, 256, l.data(), r.data(), &live, nullptr);
        out.insert (out.end(), l.begin(), l.end());
    }
    return out;
}

inline float peak (const std::vector<float>& x)
{
    float p = 0.0f;
    for (const auto v : x)
        p = std::max (p, std::abs (v));
    return p;
}
} // namespace delta190zs

TEST (delta190zs_transparent_slot_is_exact_silence_at_any_latency)
{
    using namespace delta190zs;
    for (const auto latency : { 0, 1, 64, 256, 300, 1024, 4800 })
    {
        auto unit = std::make_shared<GainLatent> (1.0f, latency);
        const auto normal = render (song(), unit, false);
        CHECK (peak (normal) > 0.1f); // (the noise plays through it)
        auto fresh = std::make_shared<GainLatent> (1.0f, latency);
        const auto delta = render (song(), fresh, true);
        CHECK (peak (delta) == 0.0f); // gain 1: it changes nothing, exactly (latency-aligned)
    }
}

TEST (delta190zs_plays_only_what_the_slot_changes)
{
    using namespace delta190zs;
    // a gain of 0.5 with 300 samples of latency: the delta is -0.5 x the input, i.e. exactly minus the normal output
    const auto normal = render (song(), std::make_shared<GainLatent> (0.5f, 300), false);
    const auto delta = render (song(), std::make_shared<GainLatent> (0.5f, 300), true);
    CHECK (normal.size() == delta.size());
    CHECK (peak (normal) > 0.05f);
    bool negated = true;
    for (std::size_t i = 0; i < normal.size(); ++i)
        negated = negated && delta[i] == -normal[i];
    CHECK (negated);
}

TEST (delta190zs_switched_off_slot_is_silence_and_off_renders_as_before)
{
    using namespace delta190zs;
    // a switched-off slot changes nothing: silence while its delta is listened to
    CHECK (peak (render (song (false), std::make_shared<GainLatent> (0.5f, 64), true)) == 0.0f);
    // without Delta listen (every export, every render): the same samples as a rack that never knew about it
    const auto a = render (song(), std::make_shared<GainLatent> (0.5f, 64), false);
    auto unit = std::make_shared<GainLatent> (0.5f, 64);
    RackState::Factories f = factories (unit, false);
    CHECK (f.deltaUnits.empty());
    CHECK (a == render (song(), unit, false));
    // a rack built without it has no stage at all
    const auto state = RackState::build (song(), nullptr, 48000.0, factories (std::make_shared<GainLatent> (1.0f, 0), false));
    CHECK (state->deltaSlots.empty() && state->deltaStages.empty());
    CHECK (deltalisten::stageFor (*state, 1, 0) == nullptr);
}

TEST (delta190zs_rebuild_keeps_the_stage_no_click)
{
    using namespace delta190zs;
    // an unrelated edit rebuilds the rack: the stage (and the input it holds) goes on, the delta stays exact silence
    auto unit = std::make_shared<GainLatent> (1.0f, 1000);
    CHECK (peak (render (song(), unit, true, 40, 13)) == 0.0f);
    const auto first = RackState::build (song(), nullptr, 48000.0, factories (unit, true));
    const auto second = RackState::build (song(), first.get(), 48000.0, factories (unit, true));
    CHECK (deltalisten::stageFor (*first, 1, 0) != nullptr);
    CHECK (deltalisten::stageFor (*first, 1, 0) == deltalisten::stageFor (*second, 1, 0));
    CHECK (deltalisten::stageFor (*second, 1, 0)->latency == 1000);
}
