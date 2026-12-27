#include "core/LynxTune.h"
#include "core/PoiZone.h"
#include "core/VoiceShift.h"

// Round 192f (discussion #577): what a built-in finds in its input has to be the same above 192 kHz. A sung note 30 cents flat
// through LYNX Tune and Voice Shift, as the mixer runs them: at 352.8 kHz their detectors took it for a note 10.53 semitones
// lower (the result was 47 cents off), at 384 kHz for one an octave lower (a low voice was no longer found). And PoiZone's
// delay with its low cut at the bottom left an offset behind.
namespace pitchrates192f
{
using namespace lynx;
using Edit = std::function<void (EffectSlot&)>;

// `seconds` of a voice: harmonics with one formant, nothing above 8 kHz
inline std::vector<float> voice (double hz, double rate, double seconds)
{
    std::vector<float> x ((std::size_t) (seconds * rate));
    for (int k = 1; k * hz < 8000.0; ++k)
    {
        const auto away = (k * hz - 700.0) / 350.0, level = 0.12 / k * (1.0 + 5.0 * std::exp (-away * away));
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] += (float) (level * std::sin (2.0 * 3.14159265358979323846 * k * hz * (double) i / rate));
    }
    return x;
}

// the sound of insert 1's effect on that voice, played through the rack
inline std::vector<float> play (EffectKind kind, const Edit& edit, double hz, double rate, double seconds)
{
    auto factories = mixerqol190qh::factories();
    factories.samples = [=] (const std::string&) {
        auto d = std::make_shared<SampleData>();
        d->sampleRate = rate;
        d->left = voice (hz, rate, seconds + 0.2);
        return std::shared_ptr<const SampleData> (d);
    };
    Song s;
    s.mixer = Song::defaultMixer (2);
    s.channels = { mixerqol190qh::sampler ("voice", 1) };
    auto slot = makeEffectSlot (kind);
    edit (slot);
    s.mixer[1].effects.push_back (slot);
    s.patterns.emplace_back();
    uids::normalize (s);
    const auto state = RackState::build (s, nullptr, rate, factories);
    auto renderer = std::make_unique<RackRenderer>();
    renderer->prepare (rate, 512);
    LiveEventQueue live;
    NoteEvent on;
    on.channel = 0, on.key = 60, on.velocity = 1.0f;
    live.push (on);
    std::vector<float> out, l (512), r (512);
    for (bool first = true; out.size() < (std::size_t) (seconds * rate); first = false)
    {
        renderer->process (state.get(), false, 0.0, 512, l.data(), r.data(), first ? &live : nullptr);
        out.insert (out.end(), l.begin(), l.end());
    }
    return out;
}

// the pitch of the last 0.5 s (Hz, 60 - 1000): the first strong peak of the autocorrelation, then the one near 8 periods
inline double pitchOf (const std::vector<float>& all, double rate)
{
    const auto step = std::max (1, (int) std::lround (rate / 48000.0));
    const auto low = rate / step;
    std::vector<double> x;
    for (auto i = all.size() - (std::size_t) (0.5 * rate); i + (std::size_t) step <= all.size(); i += (std::size_t) step)
        x.push_back (std::accumulate (all.begin() + (std::ptrdiff_t) i, all.begin() + (std::ptrdiff_t) (i + (std::size_t) step), 0.0) / step);
    auto same = [&x] (int lag) {
        double ab = 0.0, aa = 1.0e-20, bb = 1.0e-20;
        for (std::size_t i = 0; i + (std::size_t) lag < x.size(); ++i)
            ab += x[i] * x[i + (std::size_t) lag], aa += x[i] * x[i], bb += x[i + (std::size_t) lag] * x[i + (std::size_t) lag];
        return ab / std::sqrt (aa * bb);
    };
    auto top = [&same] (double at, int around) { // the best lag near `at`, between the samples
        int best = std::max (2, (int) std::lround (at) - around);
        for (int lag = best; lag <= (int) std::lround (at) + around; ++lag)
            if (same (lag) > same (best))
                best = lag;
        const auto a = same (best - 1), b = same (best), c = same (best + 1), d = a - 2.0 * b + c;
        return best + (d != 0.0 ? 0.5 * (a - c) / d : 0.0);
    };
    std::vector<double> values;
    for (int lag = (int) (low / 1000.0); lag <= (int) (low / 60.0); ++lag)
        values.push_back (same (lag));
    const auto best = *std::max_element (values.begin(), values.end());
    if (best < 0.5)
        return 0.0;
    std::size_t first = 1;
    while (first + 1 < values.size() && ! (values[first] > 0.9 * best && values[first] >= values[first - 1] && values[first] >= values[first + 1]))
        ++first;
    return 8.0 * low / top (8.0 * top (low / 1000.0 + (double) first, 2), 6);
}

inline double cents (double hz, double from) { return hz > 0.0 ? 1200.0 * std::log2 (hz / from) : -9999.0; }
} // namespace pitchrates192f

TEST (issue577_a_sung_note_is_tuned_to_the_same_pitch_above_192_khz)
{
    using namespace pitchrates192f;
    const auto flat = std::exp2 (-30.0 / 1200.0), a3 = 220.0, g2 = 440.0 * std::exp2 (-26.0 / 12.0), c4 = 440.0 * std::exp2 (-9.0 / 12.0);
    struct Case { const char* name; EffectKind kind; Edit edit; double sung, wanted; };
    const auto mode = [] (float v) { return [v] (EffectSlot& s) { s.params[voiceshift::mode] = v; }; };
    const std::vector<Case> cases {
        { "LYNX Tune, A3 30 cents flat", EffectKind::lynxTune, [] (EffectSlot&) {}, a3 * flat, a3 },
        { "LYNX Tune, G2 30 cents flat", EffectKind::lynxTune, [] (EffectSlot&) {}, g2 * flat, g2 },
        { "Voice Shift Quantize, A3 30 cents flat", EffectKind::voiceShift, mode (0.5f), a3 * flat, a3 },
        { "Voice Shift Quantize, G2 30 cents flat", EffectKind::voiceShift, mode (0.5f), g2 * flat, g2 },
        { "Voice Shift Robot, A3 30 cents flat", EffectKind::voiceShift, mode (1.0f), a3 * flat, c4 },
        { "Voice Shift Robot, G2 30 cents flat", EffectKind::voiceShift, mode (1.0f), g2 * flat, c4 },
    };
    for (const auto& c : cases)
    {
        double at96 = 0.0;
        for (const double rate : { 96000.0, 352800.0, 384000.0 })
        {
            const auto off = cents (pitchOf (play (c.kind, c.edit, c.sung, rate, 2.0), rate), c.wanted);
            if (rate == 96000.0)
                at96 = off;
            std::printf ("  %-40s %5.1f kHz: %+8.2f cents from the wanted note\n", c.name, rate / 1000.0, off);
            CHECK (std::abs (off) < 5.0);
            CHECK (std::abs (off - at96) < 2.0);
        }
    }
}

TEST (issue577_poizones_delay_leaves_no_offset_at_its_lowest_low_cut)
{
    using namespace lynx;
    auto state = poizoneDefaultState();
    const auto set = [&state] (int param, float v) {
        const auto at = poizoneParamOffset (state, param);
        CHECK (at >= 0);
        if (at >= 0)
            std::memcpy (state.data() + at, &v, 4);
    };
    set (31, 1.0f), set (34, 0.4f), set (37, 1.0f), set (38, 1.0f); // delay on, feedback, high cut, wet
    for (const double rate : { 96000.0, 192000.0, 352800.0, 384000.0 })
        for (const float cut : { 0.0f, 0.02f, 0.04f, 0.06f }) // 10 to 15 Hz
        {
            set (36, cut);
            ChannelDef c;
            c.instrument = InstrumentKind::poizone;
            c.pluginState = state;
            c.mixerTrack = 1;
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels = { c };
            song.patterns.emplace_back();
            const auto rack = RackState::build (song, nullptr, rate, [] (const std::string&) { return std::shared_ptr<const SampleData>(); });
            CHECK (rack != nullptr && ! rack->instruments.empty() && rack->instruments[0] != nullptr);
            if (rack == nullptr || rack->instruments.empty() || rack->instruments[0] == nullptr)
                return;
            auto& synth = *rack->instruments[0];
            std::vector<float> l (512), r (512);
            double loudest = 0.0, sum = 0.0, seen = 0.0;
            const auto blocks = [rate] (double s) { return (int) (s * rate / 512.0); };
            for (int b = 0; b < blocks (7.0); ++b)
            {
                if (b == 0)
                    synth.noteOn (45, 1.0f);
                if (b == blocks (1.0))
                    synth.noteOff (45);
                std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f);
                synth.render (l.data(), r.data(), 512, 1.0f, 1.0f);
                for (const auto v : l)
                {
                    loudest = std::max (loudest, (double) std::abs (v));
                    if (b >= blocks (6.5))
                        sum += v, seen += 1.0;
                }
            }
            const auto offset = std::abs (sum / seen);
            std::printf ("  PoiZone %5.1f kHz, low cut %.1f Hz: loudest %.3f, offset 5.5 s after the note %.2g\n", rate / 1000.0, 10.0 * std::exp2 (10.0 * cut), loudest, offset);
            CHECK (loudest > 0.05 && loudest < 2.0);
            CHECK (offset < 0.0005 * loudest);
        }
}
