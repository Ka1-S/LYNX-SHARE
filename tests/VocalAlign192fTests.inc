// Round 192f (issue #550, step A): the aligner behind the ADR window's Align to the guide and the planned Vocal Align.
// Two separate performances of one sung line (own vibrato, own noise, own tuning), with every event's time known.
#include "core/DialogueAlign.h"

namespace vocalalign192f
{
struct SungNote { double start, length, hz; int vowel; }; // vowel 0…4; a 60 ms noise burst goes before each note
struct Singer { double vibratoCents = 0.0, vibratoHz = 5.5, phase = 0.0, noise = 0.001, transpose = 1.0; std::uint32_t seed = 1; };

inline std::vector<float> singLine (const std::vector<SungNote>& notes, const Singer& v, double seconds, double sr)
{
    constexpr double pi2 = 6.283185307179586;
    static const double formants[5][2] = { { 800, 1200 }, { 480, 1900 }, { 300, 2400 }, { 500, 900 }, { 340, 750 } };
    std::vector<float> x ((std::size_t) (seconds * sr), 0.0f);
    auto r = v.seed * 2654435761u + 1u;
    const auto white = [&r] { r = r * 1664525u + 1013904223u; return (double) (r >> 9) / 4194304.0 - 1.0; };
    for (auto& s : x)
        s = (float) (v.noise * white());
    for (const auto& n : notes)
    {
        double last = 0.0;
        for (auto i = (std::size_t) std::max (0.0, (n.start - 0.06) * sr); i < std::min (x.size(), (std::size_t) (n.start * sr)); ++i)
        {
            const auto w = white();
            x[i] += (float) (0.05 * (w - last)); // (a high noise: an s)
            last = w;
        }
        double phase = 0.0;
        for (auto i = (std::size_t) std::max (0.0, n.start * sr); i < std::min (x.size(), (std::size_t) std::max (0.0, (n.start + n.length) * sr)); ++i)
        {
            const auto t = (double) i / sr - n.start;
            const auto depth = v.vibratoCents * std::clamp ((t - 0.15) / 0.2, 0.0, 1.0);
            const auto f = n.hz * v.transpose * std::pow (2.0, depth * std::sin (pi2 * v.vibratoHz * t + v.phase) / 1200.0);
            phase += f / sr;
            const auto env = std::min ({ 1.0, t / 0.015, (n.length - t) / 0.025 });
            double y = 0.0;
            for (int h = 1; h * f < 3800.0; ++h)
            {
                double a = 0.02;
                for (const auto c : formants[n.vowel % 5])
                    a += std::exp (-0.5 * std::pow ((h * f - c) / 130.0, 2.0));
                y += a / std::sqrt ((double) h) * std::sin (pi2 * h * phase);
            }
            x[i] += (float) (0.12 * std::max (0.0, env) * y);
        }
    }
    return x;
}

inline std::vector<SungNote> sungLine()
{
    return { { 0.60, 0.25, 262, 0 }, { 0.95, 0.20, 294, 1 }, { 1.25, 1.60, 330, 2 }, { 3.30, 0.22, 349, 3 }, { 3.62, 0.30, 330, 4 }, { 4.02, 1.90, 294, 0 }, { 6.40, 0.25, 262, 1 }, { 6.75, 1.20, 294, 3 } };
}

// the same line with each note's start and end moved (seconds)
inline std::vector<SungNote> movedLine (std::vector<SungNote> notes, const std::vector<double>& start, const std::vector<double>& end)
{
    for (std::size_t k = 0; k < notes.size(); ++k)
    {
        const auto a = notes[k].start + start[k], b = notes[k].start + notes[k].length + end[k];
        notes[k].start = a;
        notes[k].length = b - a;
    }
    return notes;
}

// the largest error at the notes' starts and ends, seconds
inline double worstEvent (const lynx::align::Map& map, const std::vector<SungNote>& guide, const std::vector<SungNote>& take)
{
    double w = 0.0;
    for (std::size_t k = 0; k < guide.size(); ++k)
        for (const auto end : { 0.0, 1.0 })
            w = std::max (w, std::abs (map.takeAt (guide[k].start + end * guide[k].length) - (take[k].start + end * take[k].length)));
    return w;
}

// the largest move anywhere inside the notes, seconds
inline double largestMove (const lynx::align::Map& map, const std::vector<SungNote>& guide)
{
    double w = 0.0;
    for (const auto& n : guide)
        for (double t = n.start; t < n.start + n.length; t += 0.005)
            w = std::max (w, std::abs (map.takeAt (t) - t));
    return w;
}
} // namespace vocalalign192f

TEST (vocalalign192f_a_tight_double_is_left_alone)
{
    using namespace lynx;
    using namespace vocalalign192f;
    // the gate: a second performance already in time, with another vibrato (before round 192f the path followed the
    // vibrato's cycles and moved held notes by up to 0.3 s)
    constexpr double sr = 16000.0;
    const auto notes = sungLine();
    const auto guide = singLine (notes, { 45.0, 5.5, 0.0, 0.001, 1.0, 1 }, 8.6, sr);
    const Singer layers[] = { { 60.0, 5.1, 2.0, 0.001, 1.004, 2 }, { 30.0, 6.0, 4.0, 0.012, 0.996, 3 }, { 50.0, 5.3, 1.0, 0.001, 1.2599, 4 }, { 40.0, 5.7, 3.0, 0.001, 0.5, 5 } };
    const char* names[] = { "unison", "noise", "a third above", "an octave below" };
    for (std::size_t k = 0; k < 4; ++k)
    {
        const auto take = singLine (notes, layers[k], 8.6, sr);
        const auto map = align::align (guide, take, sr);
        CHECK (! map.empty());
        const auto move = largestMove (map, notes);
        std::printf ("  tight double, %s: moved by at most %.1f ms\n", names[k], move * 1000.0);
        CHECK (move < 0.012);
    }
    // a take that needs one offset or none is the take itself, not a stretched copy
    const auto same = align::align (guide, guide, sr);
    CHECK (align::warp (guide, sr, same, guide.size()) == guide);
}

TEST (vocalalign192f_a_loose_double_lines_up)
{
    using namespace lynx;
    using namespace vocalalign192f;
    constexpr double sr = 16000.0;
    const auto notes = sungLine();
    const auto guide = singLine (notes, { 45.0, 5.5, 0.0, 0.001, 1.0, 1 }, 8.6, sr);
    const auto played = movedLine (notes, { .07, .05, .06, -.08, -.06, -.05, .10, .08 }, { .06, .05, .16, -.07, -.05, -.12, .09, .20 });
    const Singer layers[] = { { 60.0, 5.1, 2.0, 0.001, 1.004, 2 }, { 30.0, 6.0, 4.0, 0.010, 0.996, 3 }, { 50.0, 5.3, 1.0, 0.001, 1.2599, 4 } };
    for (const auto& v : layers)
    {
        const auto take = singLine (played, v, 8.6, sr);
        const auto map = align::align (guide, take, sr);
        const auto before = worstEvent ({ { { 0.0, 0.0 }, { 9.0, 9.0 } } }, notes, played), after = worstEvent (map, notes, played);
        std::printf ("  loose double: worst event %.1f ms, before %.1f ms\n", after * 1000.0, before * 1000.0);
        CHECK (after < 0.040); // (the hardest: a held note let go 120 ms early)
        bool forward = true;
        for (std::size_t k = 1; k < map.points.size(); ++k)
            forward = forward && map.points[k].first > map.points[k - 1].first && map.points[k].second > map.points[k - 1].second;
        CHECK (forward);
    }
    // late as a whole and cut to the guide's length, as the ADR window passes its takes
    const auto late = movedLine (notes, std::vector<double> (8, 0.4), std::vector<double> (8, 0.4));
    const auto map = align::align (guide, singLine (late, { 50.0, 5.2, 1.5, 0.001, 1.0, 6 }, 8.6, sr), sr);
    CHECK (worstEvent (map, notes, late) < 0.020);
}

TEST (vocalalign192f_render_and_markers)
{
    using namespace lynx;
    using namespace vocalalign192f;
    constexpr double sr = 48000.0;
    // the render keeps the take's pitch and puts it where the map says: a 440 Hz tone, on for 0.5…2.5 s, played to 0.4…2.2 s
    std::vector<float> tone ((std::size_t) (3.0 * sr), 0.0f);
    for (auto i = (std::size_t) (0.5 * sr); i < (std::size_t) (2.5 * sr); ++i)
        tone[i] = (float) (0.3 * std::sin (6.283185307179586 * 440.0 * (double) i / sr));
    align::Map map;
    map.points = { { 0.0, 0.05 }, { 0.4, 0.5 }, { 2.2, 2.5 }, { 3.0, 3.2 } };
    const auto out = align::warp (tone, sr, map, tone.size());
    CHECK (out.size() == tone.size());
    const auto energy = [&] (double from, double to) {
        double e = 0.0;
        for (auto i = (std::size_t) (from * sr); i < (std::size_t) (to * sr); ++i)
            e += (double) out[i] * out[i] / ((to - from) * sr);
        return e;
    };
    CHECK (energy (0.45, 2.15) > 0.03 && energy (0.0, 0.34) < 0.001 && energy (2.26, 2.9) < 0.001);
    int crossings = 0;
    for (auto i = (std::size_t) (0.6 * sr); i < (std::size_t) (2.0 * sr); ++i)
        crossings += out[i - 1] < 0.0f && out[i] >= 0.0f ? 1 : 0;
    CHECK (std::abs (crossings / 1.4 - 440.0) < 2.0);
    // few points, all close to the full map (warp markers)
    const auto notes = sungLine();
    const auto played = movedLine (notes, { .07, .05, .06, -.08, -.06, -.05, .10, .08 }, { .06, .05, .16, -.07, -.05, -.12, .09, .20 });
    const auto full = align::align (singLine (notes, { 45.0, 5.5, 0.0, 0.001, 1.0, 1 }, 8.6, 16000.0), singLine (played, { 60.0, 5.1, 2.0, 0.001, 1.0, 2 }, 8.6, 16000.0), 16000.0);
    const auto few = align::simplified (full, 0.002);
    double off = 0.0;
    for (const auto& p : full.points)
        off = std::max (off, std::abs (few.takeAt (p.first) - p.second));
    std::printf ("  markers: %zu of %zu points, %.2f ms off at most\n", few.points.size(), full.points.size(), off * 1000.0);
    CHECK (off <= 0.0021 && few.points.size() * 8 < full.points.size());
    // nothing to align: silence and tiny inputs give no crash and move nothing
    const std::vector<float> silence (16000, 0.0f), tiny (100, 0.1f);
    CHECK (align::align (tiny, silence, 16000.0).empty() && align::align (silence, {}, 16000.0).empty());
    const auto quiet = align::align (silence, silence, 16000.0);
    CHECK (std::abs (quiet.takeAt (0.5) - 0.5) < 1.0e-9);
    CHECK (align::warp (silence, 16000.0, quiet, 16000) == silence && align::warp ({}, 16000.0, quiet, 10) == std::vector<float> (10, 0.0f));
}
