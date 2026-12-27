#include "core/InnerRate.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "core/Song.h"

namespace lynx::innerrate
{
namespace
{
constexpr int block = 2048;    // samples at a time (a longer block is taken in pieces)
constexpr int longHalf = 63;   // the filter next to the effect: flat to 0.22 x its outer rate (at 352.8 kHz 79 kHz)
constexpr int shortHalf = 15;  // one further out, which only has to keep that range clean

bool needs (const EffectSlot& slot) noexcept
{
    switch (slot.kind)
    {
        // the program's own limit is 192 kHz
        case EffectKind::flLowLifter: case EffectKind::transmitter: case EffectKind::flTransporter: case EffectKind::spreader: case EffectKind::pocketSpreader:
        // FL's line of 4096 samples
        case EffectKind::fruityChorus:
        // filter values for 22.05, 44.1, 48, 88.2, 96 and 192 kHz only
        case EffectKind::luxeVerb: case EffectKind::flPitchShifter:
        // feedback filters made for 44.1 kHz at every rate: their 10 Hz is 44 Hz at 192 kHz (FL's sound) and would be 87 Hz at 384
        case EffectKind::fruityDelay3:
        // likewise its fixed values: the 7 bands designed for 44.1 kHz, the phaser's all-pass coefficients, the shifters' 90 degree
        // networks (and FL's low-pass before one), the chorus's noise gate counted in samples
        case EffectKind::fl7BandEq: case EffectKind::fruityPhaser: case EffectKind::flFrequencyShifter: case EffectKind::freqShift: case EffectKind::hyperChorus:
        // looks at its input every 256 samples only
        case EffectKind::pocketGate:
        // frames of 2048 and up to 4096 samples: at twice the rate half as long, and coarser in the bass
        case EffectKind::harmonia: case EffectKind::timeprism:
        // LYNX's own pitch detectors, made for up to 192 kHz
        case EffectKind::lynxTune: case EffectKind::voiceShift:
            return true;
        // a container adds its branches up without lining them up: it runs inside as a whole
        case EffectKind::parallel:
            for (const auto& branch : slot.branches)
                for (const auto& child : branch.chain)
                    if (needs (child))
                        return true;
            return false;
        default:
            return false;
    }
}

// LuxeVerb and Pitch Shifter have values for 88.2 kHz but not for 176.4 (there FL takes those of 44.1 kHz)
bool knows88 (const EffectSlot& slot) noexcept
{
    if (slot.kind == EffectKind::parallel)
        return std::any_of (slot.branches.begin(), slot.branches.end(),
                            [] (const auto& branch) { return std::any_of (branch.chain.begin(), branch.chain.end(), [] (const auto& child) { return knows88 (child); }); });
    return slot.kind == EffectKind::luxeVerb || slot.kind == EffectKind::flPitchShifter;
}

// A linear-phase half-band low-pass (Kaiser window, 100 dB): every second tap is 0 but the middle one, 0.5
struct Taps
{
    int half;
    std::vector<float> odd; // h[1], h[3], ... h[half]
    explicit Taps (int m) : half (m)
    {
        auto bessel = [] (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 40; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
        constexpr double beta = 10.06;
        std::vector<double> h;
        double sum = 0.0;
        for (int j = 1; j <= m; j += 2)
        {
            const auto w = (double) j / (m + 1);
            h.push_back (std::sin (0.5 * 3.14159265358979323846 * j) / (3.14159265358979323846 * j) * bessel (beta * std::sqrt (1.0 - w * w)) / bessel (beta));
            sum += h.back();
        }
        for (const auto v : h)
            odd.push_back ((float) (v * 0.25 / sum)); // (the taps add up to exactly 1: 0.5 + 2 x 0.25)
    }
};
const Taps& taps (bool shortOne)
{
    static const Taps a (longHalf), b (shortHalf);
    return shortOne ? b : a;
}

// One signal down to half the rate: a sample comes out at every even one
struct Down
{
    std::vector<float> x;
    void allocate (int half) { x.assign ((std::size_t) (2 * half + block), 0.0f); }
    void reset() noexcept { std::fill (x.begin(), x.end(), 0.0f); }
    int process (const Taps& t, const float* in, int n, bool odd, float* out) noexcept // `in` may be null: silence
    {
        const auto keep = 2 * t.half;
        if (in != nullptr)
            std::copy (in, in + n, x.begin() + keep);
        else
            std::fill (x.begin() + keep, x.begin() + keep + n, 0.0f);
        int m = 0;
        for (int i = odd ? 1 : 0; i < n; i += 2)
        {
            const auto* at = x.data() + keep + i - t.half;
            auto y = 0.5f * at[0];
            for (std::size_t k = 0; k < t.odd.size(); ++k)
                y += t.odd[k] * (at[-(2 * (int) k + 1)] + at[2 * (int) k + 1]);
            out[m++] = y;
        }
        std::copy (x.begin() + n, x.begin() + n + keep, x.begin());
        return m;
    }
};

// and back up
struct Up
{
    std::vector<float> u;
    void allocate (int half) { u.assign ((std::size_t) (half + block / 2 + 1), 0.0f); }
    void reset() noexcept { std::fill (u.begin(), u.end(), 0.0f); }
    // `m` samples in for `n` out (those Down gave for this block); add: into what `out` holds
    void process (const Taps& t, const float* in, int m, bool odd, float* out, int n, bool add) noexcept
    {
        std::copy (in, in + m, u.begin() + t.half);
        for (int i = 0; i < n; ++i)
        {
            const auto even = ((i + (odd ? 1 : 0)) & 1) == 0;
            const auto* at = u.data() + t.half + (i + (odd ? 1 : 2)) / 2 - 1; // the newest sample of the inner rate at this one
            float y;
            if (even)
            {
                y = 0.0f;
                for (std::size_t k = 0; k < t.odd.size(); ++k)
                    y += t.odd[k] * (at[-(t.half + 2 * (int) k + 1) / 2] + at[-(t.half - 2 * (int) k - 1) / 2]);
                y *= 2.0f;
            }
            else
                y = at[-(t.half - 1) / 2];
            out[i] = add ? out[i] + y : y;
        }
        std::copy (u.begin() + m, u.begin() + m + t.half, u.begin());
    }
};

class HalfRate final : public Effect
{
public:
    HalfRate (std::shared_ptr<Effect> e, bool shortOne) : fx (std::move (e)), nested (dynamic_cast<HalfRate*> (fx.get())), t (taps (shortOne))
    {
        for (auto* pair : { &in, &side, &side2 })
            for (auto& d : *pair)
                d.allocate (t.half);
        for (auto* pair : { &out, &sent[0], &sent[1] })
            for (auto& u : *pair)
                u.allocate (t.half);
        for (auto& s : scratch)
            s.assign ((std::size_t) (block / 2 + 1), 0.0f);
    }

    void prepare (double rate) noexcept override { set (rate, rate > limit, false); }
    void prepareInPlace (double rate) noexcept override { set (rate, rate > limit, true); }
    bool holdsRate (double rate) const noexcept override { return rate > limit && holds (rate); }
    int innerHalvings() const noexcept override { return 1 + fx->innerHalvings(); }
    const Effect* insideRate() const noexcept override { return fx->insideRate(); }

    void reset() noexcept override { clear(), fx->reset(); }
    void transportReset() noexcept override { clear(), fx->transportReset(); }

    void process (float* l, float* r, int n, const EffectParams& params, double bpm) noexcept override
    {
        if (! halved) // (a snapshot made for a higher rate, until the next one)
        {
            fx->process (l, r, n, params, bpm);
            return;
        }
        const auto perSample = bpm * (double) ppq / (60.0 * outer);
        for (int done = 0; done < n; done += block)
        {
            const auto count = std::min (block, n - done);
            piece (l + done, r + done, count, done, params, bpm, std::max (0.0, ticks + (done - t.half) * perSample));
        }
        ticks += n * perSample; // (a second call for the same block goes on from here)
    }

    // the slot's Mix, for the blocks from here on: inside, dry and wet are equally late (with two converters inside the inner one:
    // the outer one's own dry sound would be earlier by the inner filter)
    bool takeSlotMix (float wet) noexcept override
    {
        if (nested != nullptr)
            return nested->takeSlotMix (wet);
        mix = wet;
        return true;
    }

    int latencySamples() const noexcept override { return halved ? 2 * t.half + 2 * fx->latencySamples() : fx->latencySamples(); }
    int tailSamples() const noexcept override
    {
        const auto tail = fx->tailSamples();
        return tail < 0 || ! halved ? tail : 2 * tail + 4 * t.half + 2;
    }

    void setSongPosition (double at) noexcept override
    {
        ticks = at;
        if (! halved)
            fx->setSongPosition (at);
    }
    // (an effect may tell "no side input" from "a silent one": it hears of one only when the renderer says so)
    void setSidechain (const float* l, const float* r) noexcept override
    {
        sideL = l, sideR = r, keyed = true;
        if (! halved)
            fx->setSidechain (l, r);
    }
    void setSidechain2 (const float* l, const float* r) noexcept override
    {
        side2L = l, side2R = r, keyed2 = true;
        if (! halved)
            fx->setSidechain2 (l, r);
    }
    void setSendOutput (float* l, float* r) noexcept override { setExtraOutput (0, l, r); }
    void setExtraOutput (int o, float* l, float* r) noexcept override
    {
        if (o < 0 || o >= 2) // (the Transmitter's two are the most)
            return;
        sendL[(std::size_t) o] = l, sendR[(std::size_t) o] = r;
        if (! halved)
            fx->setExtraOutput (o, l, r);
    }

    // the rest as it is
    void setParameter (int index, float value) noexcept override { fx->setParameter (index, value); }
    void setEngineRev (int rev) noexcept override { fx->setEngineRev (rev); }
    bool takesTimedParameters() const noexcept override { return fx->takesTimedParameters(); }
    void setParameterAt (int index, float value, int offset) noexcept override { fx->setParameterAt (index, value, halved ? offset / 2 : offset); }
    float parameterValue (int index) const noexcept override { return fx->parameterValue (index); }
    float controlOutput (int o) const noexcept override { return fx->controlOutput (o); }
    bool controlSent (int o) const noexcept override { return fx->controlSent (o); }
    void setMetersShown (bool shown) noexcept override { fx->setMetersShown (shown); }
    void setPlaying (bool on) noexcept override { fx->setPlaying (on); }
    void flRenderEnd() noexcept override { fx->flRenderEnd(); }
    void setSideInputActive (bool on) override { fx->setSideInputActive (on); }
    void setHeldNotes (const NoteMask* channels, int count) noexcept override { fx->setHeldNotes (channels, count); }
    bool followsHeldNotes() const noexcept override { return fx->followsHeldNotes(); }
    bool followsHeldNotesWith (const EffectParams& params) const noexcept override { return fx->followsHeldNotesWith (params); }
    void midiNote (int key, int velocity, int channel) noexcept override { fx->midiNote (key, velocity, channel); }
    bool acceptState (const std::vector<std::uint8_t>& state) noexcept override { return fx->acceptState (state); }

private:
    // (one inside another halves when the outer one does, also from 176.4 to 88.2 kHz)
    void set (double rate, bool halve, bool inPlace) noexcept
    {
        outer = rate > 0.0 ? rate : 44100.0;
        halved = halve;
        const auto inner = halved ? outer * 0.5 : outer;
        clear();
        if (nested != nullptr)
            nested->set (inner, halved, inPlace);
        else if (inPlace)
            fx->prepareInPlace (inner);
        else
            fx->prepare (inner);
    }
    bool holds (double rate) const noexcept { return nested != nullptr ? nested->holds (rate * 0.5) : fx->holdsRate (rate * 0.5); }
    void clear() noexcept
    {
        for (auto* pair : { &in, &side, &side2 })
            for (auto& d : *pair)
                d.reset();
        for (auto* pair : { &out, &sent[0], &sent[1] })
            for (auto& u : *pair)
                u.reset();
        odd = false;
    }

    void piece (float* l, float* r, int n, int done, const EffectParams& params, double bpm, double at) noexcept
    {
        auto buffer = [this] (int k) { return scratch[(std::size_t) k].data(); };
        const auto m = in[0].process (t, l, n, odd, buffer (0));
        in[1].process (t, r, n, odd, buffer (1));
        auto sideInput = [&] (std::array<Down, 2>& down, const float* a, const float* b, int first) {
            down[0].process (t, a != nullptr ? a + done : nullptr, n, odd, buffer (first));
            down[1].process (t, b != nullptr ? b + done : nullptr, n, odd, buffer (first + 1));
            return a != nullptr && b != nullptr;
        };
        if (keyed)
        {
            const auto on = sideInput (side, sideL, sideR, 2);
            fx->setSidechain (on ? buffer (2) : nullptr, on ? buffer (3) : nullptr);
        }
        if (keyed2)
        {
            const auto on = sideInput (side2, side2L, side2R, 4);
            fx->setSidechain2 (on ? buffer (4) : nullptr, on ? buffer (5) : nullptr);
        }
        const auto partial = mix < 0.999f;
        if (partial)
            for (int c = 0; c < 2; ++c)
                std::copy (buffer (c), buffer (c) + m, buffer (6 + c));
        for (int o = 0; o < 2; ++o)
        {
            const auto on = sendL[(std::size_t) o] != nullptr && sendR[(std::size_t) o] != nullptr;
            for (int c = 0; c < 2; ++c)
                std::fill (buffer (8 + 2 * o + c), buffer (8 + 2 * o + c) + m, 0.0f);
            fx->setExtraOutput (o, on ? buffer (8 + 2 * o) : nullptr, on ? buffer (9 + 2 * o) : nullptr);
        }
        if (m > 0) // (a single odd sample brings none)
        {
            fx->setSongPosition (at);
            fx->process (buffer (0), buffer (1), m, params, bpm);
        }
        if (partial)
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < m; ++i)
                    buffer (c)[i] = buffer (6 + c)[i] + (buffer (c)[i] - buffer (6 + c)[i]) * mix;
        out[0].process (t, buffer (0), m, odd, l, n, false);
        out[1].process (t, buffer (1), m, odd, r, n, false);
        for (int o = 0; o < 2; ++o)
            if (sendL[(std::size_t) o] != nullptr && sendR[(std::size_t) o] != nullptr)
            {
                sent[(std::size_t) o][0].process (t, buffer (8 + 2 * o), m, odd, sendL[(std::size_t) o] + done, n, true);
                sent[(std::size_t) o][1].process (t, buffer (9 + 2 * o), m, odd, sendR[(std::size_t) o] + done, n, true);
            }
        odd = odd != ((n & 1) != 0);
    }

    std::shared_ptr<Effect> fx;
    HalfRate* const nested; // `fx`, when it is a converter too
    const Taps& t;
    std::array<Down, 2> in, side, side2;
    std::array<Up, 2> out;
    std::array<std::array<Up, 2>, 2> sent;
    std::array<std::vector<float>, 12> scratch; // at the inner rate: in/out, side, side 2, dry, two sends
    const float *sideL = nullptr, *sideR = nullptr, *side2L = nullptr, *side2R = nullptr;
    std::array<float*, 2> sendL {}, sendR {};
    double outer = 44100.0, ticks = 0.0;
    float mix = 1.0f;
    bool keyed = false, keyed2 = false; // a side input was set
    bool halved = false, odd = false; // odd: the next sample is an odd one
};
} // namespace

int halvings (const EffectSlot& slot, double rate) noexcept
{
    if (rate <= limit || ! needs (slot))
        return 0;
    int n = 0;
    for (; rate > limit; rate *= 0.5)
        ++n;
    return n + (std::lround (rate) == 176400 && knows88 (slot) ? 1 : 0);
}

int latencyOf (int n) noexcept
{
    int latency = 0;
    for (int k = 0; k < n; ++k) // (from the inside out: the long filter is the innermost)
        latency = 2 * latency + 2 * (k == 0 ? longHalf : shortHalf);
    return latency;
}

std::shared_ptr<Effect> around (std::shared_ptr<Effect> effect, int n)
{
    for (int k = 0; k < n && effect != nullptr; ++k)
        effect = std::make_shared<HalfRate> (std::move (effect), k > 0);
    return effect;
}

std::shared_ptr<Effect> make (const EffectSlot& slot, double rate)
{
    auto effect = around (makeEffect (slot), halvings (slot, rate));
    if (effect != nullptr)
        effect->prepare (rate);
    return effect;
}

bool fits (const EffectSlot& slot, const Effect& effect, double rate) noexcept
{
    return effect.innerHalvings() == halvings (slot, rate) && effect.holdsRate (rate);
}
} // namespace lynx::innerrate
