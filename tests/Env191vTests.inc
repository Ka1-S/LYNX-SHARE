// Round 191v: the Envelope / instrument tab as FL 2026's (FL's page on every Sampler and on LYNX Synth). A LYNX Sampler's
// own envelope, filter, modulation envelopes and LFOs seen as FL's values (core/FlpImport.h flVoiceFromLynxSampler), its
// first edit giving it FL's voice at LYNX's levels (SamplerSettings::flVoiceLynxLevels), LYNX Synth's FL voice layer
// (SynthSettings::flVoice). (The project file's part: the --selftest check round191v.)

#include "core/FlControlMenus.h"
#include "core/FlpExport.h"

namespace
{
std::shared_ptr<lynx::SampleData> tone191v()
{
    auto data = std::make_shared<lynx::SampleData>();
    data->sampleRate = 44100.0;
    for (int i = 0; i < 44100; ++i)
        data->left.push_back (0.5f * (float) std::sin (2.0 * 3.141592653589793 * 220.0 * i / 44100.0));
    return data;
}

// one note (velocity v) on a sampler channel, rendered for n samples; the RMS of the left side from `from`
double samplerRms191v (const lynx::ChannelDef& c, float velocity, int from, int n, float gain = 1.0f)
{
    auto inst = lynx::makeInstrument (lynx::InstrumentKind::sampler, tone191v());
    inst->prepare (44100.0);
    inst->configure (c, 120.0);
    inst->setSongPosition (0.0);
    inst->noteOn (60, velocity);
    std::vector<float> l ((std::size_t) n), r ((std::size_t) n);
    for (int pos = 0; pos < n; pos += 256)
        inst->render (l.data() + pos, r.data() + pos, std::min (256, n - pos), gain, gain);
    double sum = 0.0;
    for (int i = from; i < n; ++i)
        sum += (double) l[(std::size_t) i] * l[(std::size_t) i];
    return std::sqrt (sum / (double) (n - from));
}

std::vector<float> synthOut191v (const lynx::ChannelDef& c, int n)
{
    auto inst = lynx::makeInstrument (lynx::InstrumentKind::synth, nullptr);
    inst->prepare (44100.0);
    inst->configure (c, 120.0);
    inst->setSongPosition (0.0);
    inst->noteOn (57, 0.8f);
    std::vector<float> l ((std::size_t) n), r ((std::size_t) n);
    for (int pos = 0; pos < n; pos += 256)
        inst->render (l.data() + pos, r.data() + pos, std::min (256, n - pos), 1.0f, 1.0f);
    return l;
}

double rms191v (const std::vector<float>& x, int from, int to)
{
    double sum = 0.0;
    for (int i = from; i < to; ++i)
        sum += (double) x[(std::size_t) i] * x[(std::size_t) i];
    return std::sqrt (sum / (double) (to - from));
}
} // namespace

TEST (env191v_lynx_sampler_as_fl_values)
{
    using namespace lynx;
    // a Sampler at LYNX's defaults shows FL's new Sampler: the plugins' defaults (envelopes off, Mod X 100 %, Fast LP)
    SamplerSettings s;
    CHECK (flVoiceFromLynxSampler (s) == flvoice::read ({}));

    // its ADSR becomes FL's volume envelope (on, no hold, no tensions)
    s.attack = 0.1f, s.decay = 0.5f, s.sustain = 0.5f, s.release = 0.3f;
    auto v = flVoiceFromLynxSampler (s);
    const auto& vol = v.articulators[flvoice::volume];
    CHECK (vol.envelope && vol.hold == 100 && vol.sustain == 64 && vol.releaseTension == 0);
    CHECK (std::abs (flp::Channel::envelopeTime (vol.attack) - 0.1) < 1.0e-3);
    CHECK (std::abs (flp::Channel::envelopeTime (vol.release) - 0.3) < 1.0e-3);

    // its filter becomes FL's 12 dB filter of that kind, the cutoff and resonance back within the import's laws
    s.cutoff = 1000.0f, s.resonance = 0.4f, s.filterType = 2; // high-pass
    v = flVoiceFromLynxSampler (s);
    CHECK (v.filterType == 3);
    {
        float hz = 0.0f, res = 0.0f;
        int mode = -1;
        synthFilterFromChannel (v.modX, v.modY, v.filterType, hz, res, mode);
        CHECK (mode == 2);
        CHECK (std::abs (std::log2 (hz / 1000.0f)) < 0.05f);
        CHECK (std::abs (res - 0.4f) < 0.02f);
    }

    // the cutoff and pitch envelopes and the LFOs on their targets
    s.pitchEnv = { 3.0f, 0.0f, 0.0f, 0.2f, 0.0f, 0.1f };
    s.lfo[lfoPan] = { 0.5f, 0.25f, true, 1, 0.0f, 0.0f, true };
    s.lfo[lfoPitch] = { -1.0f, 0.5f, false, 2, 0.1f, 0.0f, false };
    v = flVoiceFromLynxSampler (s);
    const auto& pitch = v.articulators[flvoice::pitch];
    CHECK (pitch.envelope && pitch.amount == 300 && pitch.sustain == 0);
    CHECK (pitch.lfoAmount == -100 && pitch.lfoShape == 2 && ! pitch.lfoTempo());
    CHECK (std::abs (flp::Channel::envelopeTime (pitch.lfoSpeed) - 0.5) < 1.0e-3);
    const auto& pan = v.articulators[flvoice::pan];
    CHECK (pan.lfoAmount == 32 && pan.lfoShape == 1 && pan.lfoTempo() && pan.lfoGlobal());
    CHECK (std::abs (flp::Channel::envelopeTime (pan.lfoSpeed) * 2.0 - 0.25) < 1.0e-3); // (beats: FL's knob reads 2 per unit)

    // the 90 values: the block, PPQ 96, the pan law; read back the same
    const auto values = flChannelFromVoice (v, true);
    CHECK (values.size() == 90 && values[88] == 96 && values[89] == 2);
    SamplerSettings fl;
    fl.flChannel = values;
    CHECK (flsamplervoice::has (fl) && flsamplervoice::read (fl) == v);
}

// a LYNX Sampler given FL's voice by the tab keeps its loudness (LYNX's velocity and centre level); an FL project's
// Sampler (flVoiceLynxLevels off) keeps FL's (Init.Vol: velocity 100 = unity, FL's −3 dB pan law)
TEST (env191v_sampler_fl_voice_at_lynx_levels)
{
    using namespace lynx;
    ChannelDef lynxOwn;
    lynxOwn.instrument = InstrumentKind::sampler;
    auto adopted = lynxOwn;
    adopted.sampler.flChannel = flChannelFromVoice (flVoiceFromLynxSampler (lynxOwn.sampler), false);
    adopted.sampler.flVoiceLynxLevels = true;
    auto flLevels = adopted;
    flLevels.sampler.flVoiceLynxLevels = false;

    for (const auto velocity : { 100.0f / 127.0f, 0.5f, 1.0f })
    {
        const auto own = samplerRms191v (lynxOwn, velocity, 2000, 20000, 0.8f);
        const auto tab = samplerRms191v (adopted, velocity, 2000, 20000, 0.8f);
        CHECK (own > 0.05);
        CHECK (std::abs (20.0 * std::log10 (tab / own)) < 0.1); // the same loudness (FL's interpolator vs LYNX's: tiny)
    }
    // FL's own levels at velocity 100 (of 128): unity · cos(π/4) against LYNX's 100/128 · 1
    {
        const auto own = samplerRms191v (lynxOwn, 100.0f / 128.0f, 2000, 20000);
        const auto fl = samplerRms191v (flLevels, 100.0f / 128.0f, 2000, 20000);
        CHECK (std::abs (20.0 * std::log10 (fl / own) - 20.0 * std::log10 (0.70710678 / (100.0 / 128.0))) < 0.15);
    }
    // the tab's volume envelope works (FL's articulator: a short release ends the note)
    {
        auto withEnv = adopted;
        auto settings = flsamplervoice::read (withEnv.sampler);
        auto& vol = settings.articulators[flvoice::volume];
        vol.envelope = true;
        vol.attack = flpexport::envelopeTimeValue (0.2);
        flsamplervoice::write (withEnv.sampler, settings);
        const auto early = samplerRms191v (withEnv, 0.8f, 0, 2000);
        const auto late = samplerRms191v (withEnv, 0.8f, 18000, 20000);
        CHECK (early < late * 0.5); // the attack rises
    }
}

TEST (env191v_synth_fl_voice_layer)
{
    using namespace lynx;
    ChannelDef c;
    c.instrument = InstrumentKind::synth;
    c.synth.release = 0.05f;
    const auto plain = synthOut191v (c, 30000);

    // FL's voice at the plugins' defaults: no articulator moves anything, the filter is open: the same loudness
    auto layered = c;
    {
        const auto values = flChannelFromVoice (flvoice::read ({}), false);
        std::copy (values.begin(), values.end(), layered.synth.flVoice.begin());
        layered.synth.flVoiceOn = true;
    }
    const auto neutral = synthOut191v (layered, 30000);
    CHECK (rms191v (plain, 4000, 30000) > 0.01);
    CHECK (std::abs (20.0 * std::log10 (rms191v (neutral, 4000, 30000) / rms191v (plain, 4000, 30000))) < 0.1);

    // a volume LFO (amount 100 %, fast) makes the level move; Mod X at 20 % (Fast LP) makes it duller
    auto lfo = layered;
    {
        auto s = flsamplervoice::fromValues (lfo.synth.flVoice.data());
        s.articulators[flvoice::volume].lfoAmount = 128;
        s.articulators[flvoice::volume].lfoSpeed = flpexport::envelopeTimeValue (0.1);
        flsamplervoice::toValues (lfo.synth.flVoice.data(), s);
    }
    const auto moving = synthOut191v (lfo, 30000);
    double lo = 1e9, hi = 0.0;
    for (int from = 4000; from + 1100 <= 30000; from += 1100)
    {
        const auto x = rms191v (moving, from, from + 1100);
        lo = std::min (lo, x), hi = std::max (hi, x);
    }
    CHECK (hi > lo * 3.0);

    auto closed = layered;
    {
        auto s = flsamplervoice::fromValues (closed.synth.flVoice.data());
        s.modX = 50;
        flsamplervoice::toValues (closed.synth.flVoice.data(), s);
    }
    CHECK (rms191v (synthOut191v (closed, 30000), 4000, 30000) < rms191v (plain, 4000, 30000) * 0.7);
}
