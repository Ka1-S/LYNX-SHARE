// --- Round 190sy (queue 0.1.33 item 2, Discord 10.net): LYNX's Kick, Snare, Clap and Hat get parameters and an editor
// (core/LynxDrums.h). The defaults are the engine's old constants: a project, a .blx drum track or a new Kick must sound
// bit for bit as before. The reference below is the engine as it was before this round (core/Instruments.cpp at
// d79cd3725), kept here verbatim apart from its names.

#include "core/BlxImport.h"
#include "core/LynxBanks.h"
#include "core/LynxDrums.h"
#include "core/ModelParams.h"
#include "core/PluginLayout.h"

namespace drums190sy
{
using namespace lynx;

struct OldVoice
{
    bool active = false;
    float level = 0.0f;
    float velocity = 0.0f;
    double phase = 0.0;
    double pitchEnv = 0.0;
    float filterState = 0.0f;
    float lastNoise = 0.0f;
    float lastHighPass = 0.0f;
    int age = 0;
    float panL = 1.0f, panR = 1.0f;
    double pitchRatio = 1.0;
};

inline float oldDecayCoefficient (double seconds, double sampleRate) noexcept
{
    return (float) std::exp (std::log (0.001) / (seconds * sampleRate));
}

inline void oldVoicePan (float pan, float& left, float& right) noexcept
{
    const auto angle = (std::clamp (pan, -1.0f, 1.0f) + 1.0f) * 0.25f * 3.14159265f;
    left = std::cos (angle) * 1.41421356f;
    right = std::sin (angle) * 1.41421356f;
}

// the drum engine before round 190sy
class OldDrum
{
public:
    explicit OldDrum (InstrumentKind k) : kind (k) {}

    void prepare (double sr) noexcept
    {
        sampleRate = sr;
        const double decaySeconds = kind == InstrumentKind::kick    ? 0.45
                                    : kind == InstrumentKind::snare ? 0.22
                                    : kind == InstrumentKind::clap  ? 0.30
                                                                    : 0.06;
        decay = oldDecayCoefficient (decaySeconds, sr);
        pitchDecay = oldDecayCoefficient (kind == InstrumentKind::kick ? 0.08 : 0.03, sr);
        for (auto& v : voices)
            v.active = false;
    }

    void noteOn (float velocity) noexcept
    {
        OldVoice* target = &voices[0];
        for (auto& v : voices)
        {
            if (! v.active)
            {
                target = &v;
                break;
            }
            if (v.age > target->age)
                target = &v;
        }
        *target = {};
        target->active = true;
        target->level = 1.0f;
        target->velocity = velocity;
        target->pitchEnv = 1.0;
        if (nextPan != 0.0f)
            oldVoicePan (nextPan, target->panL, target->panR);
        if (nextCents != 0.0f)
            target->pitchRatio = std::pow (2.0, (double) nextCents / 1200.0);
        nextPan = nextCents = 0.0f;
    }

    void setNextNoteExpression (float pan, float cents) noexcept
    {
        nextPan = std::isfinite (pan) ? std::clamp (pan, -1.0f, 1.0f) : 0.0f;
        nextCents = std::isfinite (cents) ? std::clamp (cents, -4800.0f, 4800.0f) : 0.0f;
    }

    void render (float* left, float* right, int n, float gl, float gr) noexcept
    {
        for (auto& v : voices)
        {
            if (! v.active)
                continue;
            for (int i = 0; i < n; ++i)
            {
                const auto s = nextSample (v) * v.velocity;
                left[i] += s * gl * v.panL;
                right[i] += s * gr * v.panR;
            }
            if (v.level < 0.0005f)
                v.active = false;
        }
    }

private:
    float nextSample (OldVoice& v) noexcept
    {
        constexpr double twoPi = 6.283185307179586;
        float out = 0.0f;
        switch (kind)
        {
            case InstrumentKind::kick:
            {
                const auto hz = (45.0 + 110.0 * v.pitchEnv) * v.pitchRatio;
                v.phase += twoPi * hz / sampleRate;
                out = (float) std::sin (v.phase) * v.level;
                break;
            }
            case InstrumentKind::snare:
            {
                const auto hz = (180.0 + 60.0 * v.pitchEnv) * v.pitchRatio;
                v.phase += twoPi * hz / sampleRate;
                const auto tone = (float) std::sin (v.phase) * (float) v.pitchEnv;
                const auto noise = highPass (v, noiseGen.next());
                out = (0.5f * tone + 0.7f * noise) * v.level;
                break;
            }
            case InstrumentKind::hat:
                out = 0.8f * highPass (v, noiseGen.next()) * v.level;
                break;
            case InstrumentKind::clap:
            {
                const auto ms = v.age * 1000.0 / sampleRate;
                const auto burst = ms < 30.0 ? (float) std::exp (-std::fmod (ms, 10.0) / 2.0) : 1.0f;
                out = 0.8f * bandPass (v, noiseGen.next()) * v.level * burst;
                break;
            }
            default:
                break;
        }
        v.level *= decay;
        v.pitchEnv *= pitchDecay;
        ++v.age;
        return out;
    }

    static float highPass (OldVoice& v, float x) noexcept
    {
        const auto y = 0.85f * (v.filterState + x - v.lastNoise);
        v.lastNoise = x;
        v.filterState = y;
        return y;
    }

    static float bandPass (OldVoice& v, float x) noexcept
    {
        const auto hp = highPass (v, x);
        const auto y = 0.5f * (hp + v.lastHighPass);
        v.lastHighPass = hp;
        return y;
    }

    InstrumentKind kind;
    double sampleRate = 44100.0;
    float decay = 0.999f;
    double pitchDecay = 0.999;
    std::array<OldVoice, 4> voices {};
    Noise noiseGen;
    float nextPan = 0.0f, nextCents = 0.0f;
};

// hits at these samples (velocity, pan, cents): overlaps, a stolen voice, panned and detuned notes
struct Hit
{
    int at;
    float velocity, pan, cents;
};
inline const std::vector<Hit>& hits()
{
    static const std::vector<Hit> h { { 0, 1.0f, 0.0f, 0.0f },     { 3000, 0.6f, 0.0f, 0.0f },  { 3100, 0.8f, -0.5f, 0.0f },
                                      { 9000, 0.9f, 0.3f, 250.0f }, { 9050, 0.4f, 0.0f, -700.0f }, { 9100, 1.0f, 0.0f, 0.0f },
                                      { 9150, 0.7f, 1.0f, 0.0f },   { 30000, 1.0f, 0.0f, 0.0f } };
    return h;
}

// a render in blocks of `block` samples, hits placed at the block they fall in (as the rack does)
template <typename Play, typename Render>
std::vector<float> renderWith (int length, int block, Play play, Render render)
{
    std::vector<float> out ((std::size_t) length * 2, 0.0f);
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
    std::size_t next = 0;
    for (int pos = 0; pos < length; pos += block)
    {
        const auto n = std::min (block, length - pos);
        while (next < hits().size() && hits()[next].at < pos + n)
            play (hits()[next++]);
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        render (l.data(), r.data(), n);
        for (int i = 0; i < n; ++i)
        {
            out[(std::size_t) (2 * (pos + i))] = l[(std::size_t) i];
            out[(std::size_t) (2 * (pos + i) + 1)] = r[(std::size_t) i];
        }
    }
    return out;
}

inline std::vector<float> oldRender (InstrumentKind kind, double rate, int length, int block)
{
    OldDrum d (kind);
    d.prepare (rate);
    return renderWith (length, block, [&d] (const Hit& h) { d.setNextNoteExpression (h.pan, h.cents); d.noteOn (h.velocity); },
                       [&d] (float* l, float* r, int n) { d.render (l, r, n, 0.8f, 0.7f); });
}

// mode 0: no configure; 1: configured from a channel without values (every project before this round); 2: configured
// with the defaults written out (a channel whose knobs were put back)
inline std::vector<float> newRender (InstrumentKind kind, double rate, int length, int block, int mode, const ChannelDef* channel = nullptr,
                                     int rev = -1)
{
    auto d = makeInstrument (kind);
    ChannelDef c;
    c.instrument = kind;
    if (rev >= 0) // (round 190yu: from revision 18 the voices end per sample and own their noise, see below)
        c.engineRev = rev;
    if (mode == 2)
        for (const auto& p : lynxdrums::params (kind))
            lynxdrums::setValue (c, p.index, lynxdrums::defaultValue (kind, p.index));
    if (mode >= 1)
        d->configure (channel != nullptr ? *channel : c, 120.0);
    d->prepare (rate);
    auto* raw = d.get();
    return renderWith (length, block, [raw] (const Hit& h) { raw->setNextNoteExpression (h.pan, h.cents, false); raw->noteOn (60, h.velocity); },
                       [raw] (float* l, float* r, int n) { raw->render (l, r, n, 0.8f, 0.7f); });
}

inline bool bitIdentical (const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && std::memcmp (a.data(), b.data(), a.size() * sizeof (float)) == 0;
}

inline double energy (const std::vector<float>& a, std::size_t from = 0, std::size_t to = std::string::npos)
{
    double e = 0.0;
    for (std::size_t i = from; i < std::min (to, a.size()); ++i)
        e += (double) a[i] * a[i];
    return e;
}

const InstrumentKind kinds[] = { InstrumentKind::kick, InstrumentKind::snare, InstrumentKind::clap, InstrumentKind::hat };
} // namespace drums190sy

TEST (drums190sy_defaults_render_bit_identical_to_the_old_engine)
{
    using namespace drums190sy;
    for (const auto kind : kinds)
        for (const auto rate : { 44100.0, 48000.0, 96000.0 })
            for (const auto block : { 64, 512 })
            {
                const auto old = oldRender (kind, rate, 48000, block);
                CHECK (energy (old) > 1.0); // (the reference plays)
                for (int mode = 0; mode <= 2; ++mode)
                {
                    const auto now = newRender (kind, rate, 48000, block, mode, nullptr, 17); // (a project saved before 190yu)
                    const auto same = bitIdentical (old, now);
                    CHECK (same);
                    if (! same)
                        std::printf ("  %s rate %.0f block %d mode %d differs\n", lynxdrums::drumName (kind), rate, block, mode);
                }
            }
}

// round 190yu (ChannelDef::engineRev 18): a voice ends at the sample its level runs out (before: at the end of the host
// block it ran out in) and owns its noise (before: one generator shared by the voices in the order the blocks reached
// them), so the drums render the same samples at every host block size
TEST (drums190yu_same_samples_at_every_block_size)
{
    using namespace drums190sy;
    for (const auto kind : kinds)
        for (const auto rate : { 44100.0, 96000.0 })
        {
            // (blocks that divide every hit's place, 50 samples apart at most, so the hits fall at the same samples)
            const auto ref = newRender (kind, rate, 48000, 50, 1);
            CHECK (energy (ref) > 1.0);
            for (const auto block : { 10, 25 })
            {
                const auto same = bitIdentical (ref, newRender (kind, rate, 48000, block, 1));
                CHECK (same);
                if (! same)
                    std::printf ("  %s rate %.0f block %d differs from block 50\n", lynxdrums::drumName (kind), rate, block);
            }
        }
}

TEST (drums190sy_parameters_change_the_sound)
{
    using namespace drums190sy;
    using namespace lynx;
    // each parameter moved away from its default changes the render; Level 0 silences it; a longer Amp decay rings longer
    for (const auto kind : kinds)
    {
        const auto base = newRender (kind, 44100.0, 30000, 256, 1);
        for (const auto& p : lynxdrums::params (kind))
        {
            ChannelDef c;
            c.instrument = kind;
            const auto d = lynxdrums::defaultValue (kind, p.index);
            lynxdrums::setValue (c, p.index, std::abs (d - p.high) > std::abs (d - p.low) ? p.high : p.low);
            const auto moved = newRender (kind, 44100.0, 30000, 256, 1, &c);
            CHECK (! bitIdentical (base, moved));
            if (bitIdentical (base, moved))
                std::printf ("  %s: %s changes nothing\n", lynxdrums::drumName (kind), p.name.c_str());
        }
        ChannelDef silent;
        silent.instrument = kind;
        lynxdrums::setValue (silent, lynxdrums::param::level, 0.0f);
        CHECK (energy (newRender (kind, 44100.0, 30000, 256, 1, &silent)) == 0.0);
        ChannelDef longer;
        longer.instrument = kind;
        lynxdrums::setValue (longer, lynxdrums::param::ampDecay, lynxdrums::defaultValue (kind, lynxdrums::param::ampDecay) * 3.0f);
        // (the tail after the first hit's first 50 ms, before the next hit at sample 3000)
        CHECK (energy (newRender (kind, 44100.0, 3000, 256, 1, &longer), 2 * 2205, 2 * 3000) > energy (newRender (kind, 44100.0, 3000, 256, 1), 2 * 2205, 2 * 3000));
    }
}

TEST (drums190sy_automation_moves_the_engine_live)
{
    using namespace lynx;
    // setParameter (0…1 over the range) acts on the next block without a rebuild, and only on the drum's own parameters
    auto kick = makeInstrument (InstrumentKind::kick);
    kick->prepare (44100.0);
    kick->noteOn (60, 1.0f);
    std::vector<float> l (256), r (256);
    kick->render (l.data(), r.data(), 256, 1.0f, 1.0f);
    kick->setParameter (lynxdrums::param::level, 0.0f); // Level 0 %
    std::fill (l.begin(), l.end(), 0.0f);
    kick->render (l.data(), r.data(), 256, 1.0f, 1.0f);
    CHECK (std::all_of (l.begin(), l.end(), [] (float v) { return v == 0.0f; }));
    kick->setParameter (lynxdrums::param::snaps, 1.0f); // (not a kick parameter: ignored)
    kick->setParameter (lynxdrums::param::level, 0.5f); // 100 %
    std::fill (l.begin(), l.end(), 0.0f);
    kick->render (l.data(), r.data(), 256, 1.0f, 1.0f);
    CHECK (std::any_of (l.begin(), l.end(), [] (float v) { return v != 0.0f; }));
}

TEST (drums190sy_tables_ranges_and_storage)
{
    using namespace drums190sy;
    using namespace lynx;
    CHECK (lynxdrums::params (InstrumentKind::kick).size() == 5 && lynxdrums::params (InstrumentKind::snare).size() == 8
           && lynxdrums::params (InstrumentKind::clap).size() == 5 && lynxdrums::params (InstrumentKind::hat).size() == 3);
    CHECK (lynxdrums::params (InstrumentKind::synth).empty() && ! lynxdrums::isDrum (InstrumentKind::fruitkick));
    for (const auto kind : kinds)
    {
        const auto* table = modelparams::tableOf (kind);
        CHECK (table != nullptr && table->params == &lynxdrums::params (kind));
        ChannelDef c;
        c.instrument = kind;
        int previous = -1;
        for (const auto& p : lynxdrums::params (kind))
        {
            CHECK (p.index > previous && p.index < lynxdrums::paramCount); // (sorted, in the index space)
            previous = p.index;
            const auto d = lynxdrums::defaultValue (kind, p.index);
            CHECK (std::isfinite (d) && d >= p.low && d <= p.high);
            // empty values read as the defaults; a value written reads back; out of range clamps
            CHECK (modelparams::rawValue (c, p.index) == d);
            CHECK (modelparams::value01 (c, p.index).has_value());
        }
        for (const auto& p : lynxdrums::params (kind))
        {
            CHECK (modelparams::setValue01 (c, p.index, 0.25f));
            CHECK (std::abs (*modelparams::rawValue (c, p.index) - p.raw (0.25f)) < 1e-3f);
            CHECK (lynxdrums::setValue (c, p.index, p.high * 10.0f) && lynxdrums::value (c, p.index) == p.high);
        }
        CHECK ((int) c.modelParams.size() == lynxdrums::paramCount);
        // a parameter the drum doesn't have is refused
        for (int i = 0; i < lynxdrums::paramCount; ++i)
            if (! std::isfinite (lynxdrums::defaultValue (kind, i)))
                CHECK (! lynxdrums::setValue (c, i, 1.0f) && modelparams::find (kind, i) == nullptr);
    }
    // the exact defaults (the old engine's constants)
    const auto s = lynxdrums::settingsOf (InstrumentKind::snare, {});
    CHECK (s.maxHz - s.minHz == 60.0 && s.minHz == 180.0 && s.ampDecayMs / 1000.0 == 0.22 && s.pitchDecayMs / 1000.0 == 0.03);
    CHECK (s.body == 0.5f && s.snap == 0.7f && s.highPass == 0.85f && s.level == 1.0f);
    const auto k = lynxdrums::settingsOf (InstrumentKind::kick, {});
    CHECK (k.maxHz - k.minHz == 110.0 && k.minHz == 45.0 && k.ampDecayMs / 1000.0 == 0.45 && k.pitchDecayMs / 1000.0 == 0.08);
    const auto c = lynxdrums::settingsOf (InstrumentKind::clap, {});
    CHECK ((double) c.snaps * c.spreadMs == 30.0 && c.spreadMs == 10.0 && c.ampDecayMs / 1000.0 == 0.3);
    CHECK (lynxdrums::settingsOf (InstrumentKind::hat, {}).ampDecayMs / 1000.0 == 0.06);
}

TEST (drums190sy_pages_show_every_parameter)
{
    using namespace drums190sy;
    using namespace lynx;
    for (const auto kind : kinds)
    {
        const auto* layout = plugui::instrumentLayout (kind);
        CHECK (layout != nullptr);
        if (layout == nullptr)
            continue;
        CHECK (std::find (plugui::instrumentLayoutKinds().begin(), plugui::instrumentLayoutKinds().end(), kind) != plugui::instrumentLayoutKinds().end());
        int pads = 0;
        std::set<std::string> shown;
        for (const auto& item : layout->items)
        {
            CHECK (item.x >= 0.0f && item.y >= 0.0f && item.x + item.w <= (float) layout->width + 0.5f && item.y + item.h <= (float) layout->height + 0.5f);
            if (item.type == plugui::Item::display && item.display != nullptr && std::string (item.display) == "drumhit")
                ++pads;
            if (item.type == plugui::Item::knob && item.param != nullptr)
            {
                CHECK (modelparams::findByName (kind, item.param) != nullptr);
                CHECK (shown.insert (item.param).second);
            }
        }
        CHECK (pads == 1);
        CHECK (shown.size() == lynxdrums::params (kind).size()); // every parameter has its knob, once
    }
}

TEST (drums190sy_banks)
{
    using namespace drums190sy;
    using namespace lynx;
    for (const auto kind : kinds)
    {
        CHECK (banks::hasBank (kind));
        const auto& bank = banks::bankOf (kind);
        CHECK (bank.size() >= 5 && bank.front().name == "Init");
        ChannelDef c;
        c.instrument = kind;
        c.name = "Mine";
        c.volume = 0.42f;
        std::set<std::vector<float>> sounds;
        for (int i = 0; i < (int) bank.size(); ++i)
        {
            const auto p = banks::withPreset (c, i);
            CHECK (p.has_value() && p->instrument == kind && p->volume == 0.42f);
            if (! p)
                continue;
            std::vector<float> values;
            for (const auto& q : lynxdrums::params (kind))
                values.push_back (lynxdrums::value (*p, q.index));
            CHECK (sounds.insert (values).second); // (every preset its own sound)
        }
        // Init is the engine's default: no values (as a new channel)
        const auto init = banks::withPreset (c, 0);
        CHECK (init && init->modelParams.empty());
    }
}

TEST (drums190sy_blx_drum_track_keeps_the_default_sound)
{
    using namespace lynx;
    // a BandLab drum track becomes LYNX's Kick / Snare / Clap / Hat with no values: the sound it always had
    const std::string json = R"({ "name": "Beat", "tempo": 100, "tracks": [
        { "id": "t1", "order": 0, "name": "Beat", "type": "drum-machine", "regions": [] } ] })";
    BlxImportOptions o;
    std::string error;
    const auto song = importBlxBytes (std::vector<std::uint8_t> (json.begin(), json.end()), o, &error);
    CHECK (song.has_value());
    if (! song)
        return;
    int drums = 0;
    for (const auto& c : song->channels)
        if (lynxdrums::isDrum (c.instrument))
        {
            ++drums;
            CHECK (c.modelParams.empty());
            for (const auto& p : lynxdrums::params (c.instrument))
                CHECK (*modelparams::rawValue (c, p.index) == lynxdrums::defaultValue (c.instrument, p.index));
        }
    CHECK (drums == 4);
}
