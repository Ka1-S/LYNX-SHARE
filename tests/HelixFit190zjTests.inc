// Round 190zj (fit): Helix's laws fitted on Live Wavetable's W1 renders, live from ChannelDef::engineRev 21
// (wt::Engine::setLiveFit; /mnt/e/lynx-work/plugrest3035_190zj/fit/NOTES.md). Off, the engine plays as before, bit for bit.

#include "core/WavetableSynth.h"

namespace helixfit190zj
{
namespace w = lynx::wt;

struct N
{
    int start = 0, key = 60, release = -1;
};

inline std::vector<double> plain()
{
    std::vector<double> s (w::defaults().begin(), w::defaults().end());
    s[(std::size_t) (w::filterBase (0) + w::flt::on)] = 0.0;
    s[(std::size_t) (w::filterBase (1) + w::flt::on)] = 0.0;
    s[(std::size_t) w::oscBase (0) + w::osc::effectMode] = w::effectNone;
    s[(std::size_t) w::matrixIndex (w::tgt::amp, w::src::velocity)] = 0.0;
    s[(std::size_t) w::envBase (0) + w::env::sustain] = 1.0;
    s[(std::size_t) w::volume] = 1.0;
    return s;
}

// interleaved stereo, the engine driven as the instrument drives it (16-sample blocks)
inline std::vector<float> run (const std::vector<double>& s, bool fit, const std::vector<N>& notes, int length, double fs = 48000.0)
{
    for (int k = 0; k < 2; ++k)
    {
        const auto t = (int) std::lround (s[(std::size_t) w::oscTableIndex (k)]);
        (void) w::table (t);
        if (fit)
            (void) w::fitTable (t);
    }
    w::Engine e;
    e.prepare (fs);
    e.setLiveFit (fit);
    e.setState (s.data());
    std::vector<float> out ((std::size_t) (2 * length)), l (16), r (16);
    for (int i = 0; i < length; i += 16)
    {
        for (const auto& n : notes)
        {
            if (n.start >= i && n.start < i + 16)
                e.note (n.key, 1.0f);
            if (n.release >= i && n.release < i + 16)
                e.note (n.key, 0.0f);
        }
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        e.render (l.data(), r.data(), 16, 120.0, (double) i / fs * 2.0); // (as renderReference: the song's beat)
        for (int j = 0; j < 16 && i + j < length; ++j)
            out[(std::size_t) (2 * (i + j))] = l[(std::size_t) j], out[(std::size_t) (2 * (i + j) + 1)] = r[(std::size_t) j];
    }
    return out;
}

inline double rms (const std::vector<float>& x, int from, int to)
{
    double s = 0.0;
    for (int i = from; i < to; ++i)
        s += (double) x[(std::size_t) (2 * i)] * x[(std::size_t) (2 * i)];
    return std::sqrt (s / std::max (1, to - from));
}
inline double mean (const std::vector<float>& x, int from, int to)
{
    double s = 0.0;
    for (int i = from; i < to; ++i)
        s += x[(std::size_t) (2 * i)];
    return s / std::max (1, to - from);
}
// positive-going zero crossings → Hz over [from, to)
inline double hz (const std::vector<float>& x, int from, int to, double fs = 48000.0)
{
    double first = -1.0, last = -1.0;
    int count = 0;
    for (int i = from + 1; i < to; ++i)
    {
        const auto a = x[(std::size_t) (2 * i - 2)], b = x[(std::size_t) (2 * i)];
        if (a < 0.0f && b >= 0.0f)
        {
            const auto at = (double) (i - 1) + a / (a - b);
            if (first < 0.0)
                first = at;
            last = at;
            ++count;
        }
    }
    return count > 1 ? fs * (count - 1) / (last - first) : 0.0;
}
} // namespace helixfit190zj

TEST (helixfit190zj_off_is_bit_identical)
{
    using namespace helixfit190zj;
    // engineRev < 21 (fit off) renders exactly what renderReference (an engine that never heard of the fit) renders
    auto s = plain();
    s[(std::size_t) w::oscBase (0) + w::osc::position] = 0.5;
    s[(std::size_t) w::oscBase (0) + w::osc::effectMode] = w::effectClassic;
    s[(std::size_t) w::oscBase (0) + w::osc::effect1] = 0.5;
    const auto a = run (s, false, { { 0, 60, 24000 } }, 28800);
    w::RefNote n;
    n.key = 60;
    n.release = 24000;
    const auto b = w::renderReference (s, { n }, 48000.0, 28800, 16);
    CHECK (a.size() == b.size() && std::memcmp (a.data(), b.data(), a.size() * sizeof (float)) == 0);
}

TEST (helixfit190zj_tables_pw_glide_routing)
{
    using namespace helixfit190zj;
    // the fitted tables: "Shapes" keeps its sine / triangle frames and its saw rises; "White Noise" carries Live's DC
    const auto shapes = w::tableByName ("Shapes"), noise = w::tableByName ("White Noise");
    const auto* fs = w::fitTable (shapes);
    const auto& ts = w::table (shapes);
    CHECK (fs != nullptr && fs != &ts && w::fitTable (w::tableByName ("Pink Noise")) == nullptr);
    const auto len = w::mipLength (0);
    CHECK (std::memcmp (fs->frame (0, 0), ts.frame (0, 0), (std::size_t) len * sizeof (float)) == 0);
    const auto* saw = fs->frame (0, 42); // (frame 42 of 64: the saw key, 2 / 3 of the way)
    CHECK (saw[len / 4] > 0.3f && saw[3 * len / 4] < -0.3f); // rising through 0 at the start, jump at the middle
    const auto* fn = w::fitTable (noise);
    double dc = 0.0;
    for (int i = 0; i < len; ++i)
        dc += fn->frame (0, 0)[i];
    CHECK (std::fabs (dc / len + 0.0462) < 0.002);

    // Classic PW 1: Live's wave squeezed into 3 % of the cycle (before: silent)
    auto s = plain();
    s[(std::size_t) w::oscBase (0) + w::osc::effectMode] = w::effectClassic;
    s[(std::size_t) w::oscBase (0) + w::osc::effect1] = 1.0;
    const auto sine = rms (run (plain(), true, { { 0, 60 } }, 24000), 4800, 24000);
    CHECK (rms (run (s, false, { { 0, 60 } }, 24000), 4800, 24000) < 0.03 * sine); // (before: −37 dB, a click per cycle)
    const auto pw1 = rms (run (s, true, { { 0, 60 } }, 24000), 4800, 24000);
    CHECK (pw1 > 0.15 * sine && pw1 < 0.25 * sine); // (√0.03 = 0.17 of the sine's level)

    // Mono glide: legato notes glide, a note after a rest starts at its own pitch
    s = plain();
    s[(std::size_t) w::monoPoly] = 0.0;
    s[(std::size_t) w::glide] = 0.2;
    const auto g = run (s, true, { { 0, 48, 9600 }, { 24000, 72, 33600 } }, 33600);
    CHECK (std::fabs (hz (g, 24000, 26400) - 440.0 * std::pow (2.0, 3.0 / 12.0)) < 1.0);
    const auto g0 = run (s, false, { { 0, 48, 9600 }, { 24000, 72, 33600 } }, 33600);
    CHECK (hz (g0, 24000, 26400) < 500.0); // (before: it glided up from C3)

    // Parallel: half of each filter (both open wide here: half the oscillator)
    s = plain();
    s[(std::size_t) w::routing] = w::routeParallel;
    for (int k = 0; k < 2; ++k)
    {
        s[(std::size_t) (w::filterBase (k) + w::flt::on)] = 1.0;
        s[(std::size_t) (w::filterBase (k) + w::flt::type)] = 0.0; // low pass
        s[(std::size_t) (w::filterBase (k) + w::flt::freq)] = 20000.0;
    }
    const auto par = rms (run (s, true, { { 0, 48 } }, 24000), 4800, 24000), par0 = rms (run (s, false, { { 0, 48 } }, 24000), 4800, 24000);
    CHECK (std::fabs (20.0 * std::log10 (par / par0) + 6.02) < 0.1);
    (void) mean;
}
