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
    // a take that lies further off than it may move is told, one inside is not; in two steps the map is the same
    const auto lead = singLine (notes, { 45.0, 5.5, 0.0, 0.001, 1.0, 1 }, 9.6, 16000.0), layer = singLine (played, { 60.0, 5.1, 2.0, 0.001, 1.0, 2 }, 9.6, 16000.0);
    const auto leadTrack = align::analysed (lead, 16000.0), layerTrack = align::analysed (layer, 16000.0);
    CHECK (leadTrack != nullptr && layerTrack != nullptr && align::align (*leadTrack, *layerTrack).points == align::align (lead, layer, 16000.0).points);
    CHECK (align::furtherOff (*leadTrack, *layerTrack, 0.3) == 0.0);
    for (const auto late : { 0.5, 1.0 })
    {
        std::vector<float> moved ((std::size_t) (late * 16000.0), 0.0f);
        moved.insert (moved.end(), layer.begin(), layer.end() - (std::ptrdiff_t) moved.size());
        const auto track = align::analysed (moved, 16000.0);
        const auto told = align::furtherOff (*leadTrack, *track, 0.3), inside = align::furtherOff (*leadTrack, *track, 1.5);
        std::printf ("  %.0f ms later: told %.0f ms\n", late * 1000.0, told * 1000.0);
        CHECK (std::abs (told - late) < 0.15 && inside == 0.0);
    }
    // sync points: hit exactly at any tightness and through the markers, and only the words beside one feel it; points that
    // can't hold (crossing, too fast from one to the next, outside) are left out; without any the map is what it was
    {
        align::Options o;
        const auto plain = align::align (*leadTrack, *layerTrack, o);
        const auto at = 4.0, there = plain.takeAt (at) + 0.09;
        o.fixed = { { at, there }, { at + 1.0, there - 0.5 }, { at + 0.05, there + 0.5 }, { 50.0, 50.0 } };
        const auto map = align::align (*leadTrack, *layerTrack, o);
        CHECK (map.fixed.size() == 1);
        for (const auto tight : { 0.0, 0.8, 1.0 })
        {
            align::Shape s;
            s.tightness = tight;
            s.most = 0.05; // (less than the point asks for: the point wins)
            const auto got = align::shaped (map, s), few = align::simplified (got, 0.002);
            CHECK (std::abs (got.takeAt (at) - there) < 1.0e-9 && std::abs (few.takeAt (at) - there) < 1.0e-9);
            auto slowest = 10.0, fastest = 0.0;
            for (std::size_t k = 1; k < got.points.size(); ++k)
            {
                const auto speed = (got.points[k].second - got.points[k - 1].second) / (got.points[k].first - got.points[k - 1].first);
                slowest = std::min (slowest, speed);
                fastest = std::max (fastest, speed);
            }
            std::printf ("  a sync point at tightness %.1f: speed %.2f to %.2f\n", tight, slowest, fastest);
            CHECK (slowest > 0.3 && fastest < 3.1); // (the point itself lies between two 10 ms steps)
        }
        auto beyond = 0.0;
        for (double g = 0.5; g < 8.0; g += 0.01)
            if (std::abs (g - at) > 1.0)
                beyond = std::max (beyond, std::abs (map.takeAt (g) - plain.takeAt (g)));
        std::printf ("  over 1 s from it: %.1f ms\n", beyond * 1000.0);
        CHECK (beyond < 0.02);
        auto reached = 0.0; // (outwards only until the words lie where they lay without it)
        for (std::size_t k = 0; k < plain.points.size(); ++k)
            if (std::abs (map.points[k].second - plain.points[k].second) > 1.0e-9)
                reached = std::max (reached, std::abs (map.points[k].first - at));
        std::printf ("  it changes nothing over %.2f s from it\n", reached);
        CHECK (reached < 3.0);
        o.fixed.clear();
        CHECK (align::align (*leadTrack, *layerTrack, o).points == plain.points);
    }
    // nothing to align: silence and tiny inputs give no crash and move nothing
    const std::vector<float> silence (16000, 0.0f), tiny (100, 0.1f);
    CHECK (align::align (tiny, silence, 16000.0).empty() && align::align (silence, {}, 16000.0).empty());
    const std::atomic<bool> stop { true }; // (a window that closes)
    align::Options given;
    given.stop = &stop;
    CHECK (align::align (silence, silence, 16000.0, given).empty() && ! align::align (silence, silence, 16000.0).empty());
    const auto quiet = align::align (silence, silence, 16000.0);
    CHECK (std::abs (quiet.takeAt (0.5) - 0.5) < 1.0e-9);
    CHECK (align::warp (silence, 16000.0, quiet, 16000) == silence && align::warp ({}, 16000.0, quiet, 10) == std::vector<float> (10, 0.0f));
}

// ---- the controls and the song side (core/VocalAlign.h) ----
#include "core/RackRenderer.h"
#include "core/VocalAlign.h"

namespace vocalalign192f
{
constexpr double songRate = 48000.0;

// 8 s: a short burst every 0.5 s from 0.25 s on (their places are easy to find in a render), over a quiet 330 Hz tone
inline std::shared_ptr<const lynx::SampleData> burstFile()
{
    static const auto data = [] {
        auto s = std::make_shared<lynx::SampleData>();
        s->sampleRate = songRate;
        s->left.assign ((std::size_t) (8.0 * songRate), 0.0f);
        for (std::size_t i = 0; i < s->left.size(); ++i)
        {
            const auto t = (double) i / songRate, u = std::fmod (t + 0.25, 0.5);
            s->left[i] = (float) (0.01 * std::sin (6.283185307179586 * 330.0 * t) + (u < 0.03 ? 0.6 * std::sin (6.283185307179586 * 1500.0 * u) : 0.0));
        }
        return s;
    }();
    return data;
}

inline lynx::Song valignSong (double clipSeconds = 6.0)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.bpm = 96.0;
    s.mode = PlayMode::song;
    s.playlist.clear();
    s.channels.clear();
    s.patterns = { Pattern {} }; // (no notes: nobody else plays the clip's channel)
    s.channels.push_back ({});
    s.channels.back().name = "Double";
    s.channels.back().instrument = InstrumentKind::audioClip;
    s.channels.back().samplePath = "bursts";
    Clip c;
    c.kind = ClipKind::audio;
    c.channel = 0;
    c.track = 2;
    c.start = 2 * ppq;
    c.offset = ppq; // (its first beat hidden)
    c.length = std::llround (clipSeconds * s.bpm / 60.0 * ppq);
    c.uid = 7;
    s.playlist.push_back (c);
    return s;
}

// A map that moves everything: late by 60 ms, more in the middle, early at the end; seconds from `from`
inline lynx::align::Map bentMap (double from, double seconds)
{
    lynx::align::Map m;
    for (double g = 0.0; g < seconds; g += 0.01)
    {
        const auto s = from + g;
        m.points.emplace_back (g, g + 0.06 + 0.05 * std::sin (1.3 * s) - 0.04 * std::max (0.0, s - 4.0) / 3.0);
        m.loud.push_back (1.0f);
    }
    return m;
}

inline std::vector<float> renderSong (const lynx::Song& s, double seconds)
{
    using namespace lynx;
    const int block = 256;
    RackState::Factories f;
    f.samples = [] (const std::string&) { return burstFile(); };
    f.stretchedSamples = [] (const std::string&, double ratio, StretchMethod method, double semitones, const StretchMap& map, const StretchOptions& options) -> std::shared_ptr<const SampleData> {
        return map.empty() ? timeStretch (*burstFile(), ratio, method, semitones, options) : timeStretchMapped (*burstFile(), map, method, semitones, options);
    };
    auto state = RackState::build (s, nullptr, songRate, f);
    RackRenderer r;
    r.prepare (songRate, block);
    const auto blocks = (int) (seconds * songRate / block);
    std::vector<float> left ((std::size_t) blocks * (std::size_t) block), right (left.size());
    const auto tps = ticksPerSample (s.bpm, songRate);
    for (int b = 0; b < blocks; ++b)
        r.process (state.get(), true, (double) b * block * tps, block, left.data() + (std::size_t) b * (std::size_t) block, right.data() + (std::size_t) b * (std::size_t) block);
    return left;
}

// the middles of the bursts in a render (seconds)
inline std::vector<double> burstsIn (const std::vector<float>& x)
{
    std::vector<double> out;
    const auto win = (std::size_t) (0.03 * songRate);
    std::vector<double> sum (x.size() + 1, 0.0);
    for (std::size_t i = 0; i < x.size(); ++i)
        sum[i + 1] = sum[i] + (double) x[i] * x[i];
    double top = 0.0;
    for (std::size_t i = 0; i + win < x.size(); ++i)
        top = std::max (top, sum[i + win] - sum[i]);
    for (std::size_t i = 0; i + win < x.size(); ++i)
        if (sum[i + win] - sum[i] > 0.25 * top)
        {
            const auto a = i, b = std::min (x.size() - 1, i + 4 * win);
            double e = 0.0, m = 0.0;
            for (auto k = a; k < b; ++k)
            {
                e += (double) x[k] * x[k];
                m += (double) x[k] * x[k] * (double) k;
            }
            out.push_back (m / e / songRate);
            i = b + win;
        }
    return out;
}

// after the plan, each song second plays the file second the map says (the clip's own stretch and markers under it)
inline double worstTiming (const lynx::Song& before, const lynx::Song& after, const std::vector<int>& layer, const lynx::align::Map& map, double from)
{
    using namespace lynx;
    vocalalign::Timing was, is;
    CHECK (vocalalign::timingOf (before, layer.front(), burstFile(), was));
    double worst = 0.0;
    for (const auto i : layer)
    {
        CHECK (vocalalign::timingOf (after, i, burstFile(), is));
        for (double s = is.start; s < is.end(); s += 0.013)
            if (const auto want = was.fileAt (from + map.takeAt (s - from)); want > 0.0 && want < was.fileSeconds)
                worst = std::max (worst, std::abs (is.fileAt (s) - want));
    }
    return worst;
}
} // namespace vocalalign192f

TEST (vocalalign192f_tightness_and_kept_ranges)
{
    using namespace lynx;
    align::Map m;
    for (int k = 0; k <= 1000; ++k)
    {
        const auto g = 0.01 * k;
        m.points.emplace_back (g, g + 0.2 + (k > 300 && k < 500 ? 0.05 : 0.0));
        m.loud.push_back (k < 900 ? 0.8f : 0.0f);
    }
    CHECK (std::abs (align::lateness (m) - 0.2) < 1.0e-9);
    // the lateness goes at every setting, the rest by the share asked for
    for (const auto share : { 0.0, 0.5, 1.0 })
    {
        const auto s = align::shaped (m, { share, 2.0, 0.0, {} });
        CHECK (std::abs (s.points[100].second - s.points[100].first - 0.2) < 1.0e-9);
        CHECK (std::abs (s.points[400].second - s.points[400].first - (0.2 + 0.05 * share)) < 1.0e-9);
    }
    // nothing moves further than allowed
    const auto near = align::shaped (m, { 1.0, 2.0, 0.06, {} });
    CHECK (std::abs (near.points[400].second - near.points[400].first - 0.06) < 1.0e-9 && std::abs (near.points[100].second - near.points[100].first - 0.06) < 1.0e-9);
    // a kept range stays where it was, its neighbours inside the speed limit, the far ones as before
    const auto k = align::shaped (m, { 1.0, 2.0, 0.0, { { 6.0, 7.0 } } });
    for (std::size_t i = 1; i < k.points.size(); ++i)
    {
        const auto rate = (k.points[i].second - k.points[i - 1].second) / (k.points[i].first - k.points[i - 1].first);
        if (i <= 280 || i >= 520)
            CHECK (rate > 0.4999 && rate < 2.0001);
        if (k.points[i].first >= 6.0 && k.points[i].first <= 7.0)
            CHECK (std::abs (k.points[i].second - k.points[i].first) < 1.0e-9);
    }
    CHECK (std::abs (k.points[100].second - m.points[100].second) < 1.0e-9 && std::abs (k.points[950].second - m.points[950].second) < 1.0e-9);
}

TEST (vocalalign192f_the_markers_keep_what_the_clip_had)
{
    using namespace lynx;
    using namespace vocalalign192f;
    // the same bend on a plain clip, a stretched one, a warped one, one with its own clip stretch, one that resamples, one
    // whose pitch knob resamples, and one that shows its file from the start
    for (int kind = 0; kind < 8; ++kind)
    {
        auto song = valignSong();
        auto& sampler = song.channels[0].sampler;
        auto& clip = song.playlist[0];
        const auto beats = 8.0 * song.bpm / 60.0;
        if (kind == 1)
            sampler.keepPitch = true, sampler.stretchBeats = (float) (beats * 1.25), sampler.stretchMethod = StretchMethod::tones;
        if (kind == 2)
        {
            sampler.keepPitch = true;
            sampler.warp = { { 0.0, 0.0 }, { 2.0, 3.5 }, { 3.0, 4.6 }, { 5.0, 8.4 }, { 8.0, 13.0 } };
            warpedit::syncLength (sampler, 8.0);
        }
        if (kind == 3)
            sampler.keepPitch = true, clip.stretch = 1.2;
        if (kind == 4)
            sampler.stretchBeats = (float) (beats * 0.9);
        if (kind == 5)
            sampler.pitch = -2.0f;
        if (kind == 6)
            clip.offset = 0;
        if (kind == 7)
            clip.stretch = 0.8;
        vocalalign::Timing t;
        CHECK (vocalalign::timingOf (song, 0, burstFile(), t));
        CHECK (vocalalign::obstacleOf (song, 0, burstFile()) == vocalalign::Obstacle::none);
        const auto window = vocalalign::windowOf (t, t, 0.3);
        const auto map = bentMap (window.from, window.seconds);
        const auto plan = vocalalign::planOf (song, { 0 }, t, map, window.from);
        CHECK (plan.valid());
        auto done = song;
        CHECK (vocalalign::apply (done, plan));
        CHECK (done.channels.size() == 1); // (nobody else plays it: no copy)
        const auto& s = done.channels[0].sampler;
        CHECK (s.warp.size() >= 6 && s.warp.front().seconds == 0.0 && std::abs (s.warp.back().seconds - 8.0) < 1.0e-9);
        for (std::size_t i = 1; i < s.warp.size(); ++i)
            CHECK (s.warp[i].seconds > s.warp[i - 1].seconds && s.warp[i].beats > s.warp[i - 1].beats);
        const auto worst = worstTiming (song, done, { 0 }, map, window.from);
        std::printf ("  clip kind %d: %zu markers, %.2f ms off the map at most, late %.0f ms, moved %.0f ms\n", kind, s.warp.size(), worst * 1000.0, plan.late * 1000.0, plan.most * 1000.0);
        CHECK (worst < 0.0045);
        // the audio it shows is the audio it showed
        vocalalign::Timing after;
        CHECK (vocalalign::timingOf (done, 0, burstFile(), after));
        CHECK (std::abs (after.fileAt (after.start) - t.fileAt (t.start)) < 0.003);
        CHECK (std::abs (std::min (8.0, after.fileAt (after.end())) - std::min (8.0, t.fileAt (t.end()))) < 0.003);
        // its stretch mode stays when it had one, else Vocal; a resampled clip keeps its pitch as a pitch shift
        CHECK (s.keepPitch && s.stretchMethod == (kind == 1 ? StretchMethod::tones : kind == 2 || kind == 3 ? StretchMethod::general : StretchMethod::mono));
        const auto pitch = kind == 4 ? 12.0 * std::log2 (1.0 / 0.9) : kind == 5 ? -2.0 : kind == 7 ? 12.0 * std::log2 (1.0 / 0.8) : 0.0;
        CHECK (std::abs (s.pitch - pitch) < 1.0e-4);
        if (kind == 2) // (its own markers are still there, on the same places of the file)
            for (const auto own : { 2.0, 3.0, 5.0 })
                CHECK (std::any_of (s.warp.begin(), s.warp.end(), [&] (const WarpPoint& p) { return std::abs (p.seconds - own) < 1.0e-6; }));
        // aligning again with nothing to move changes nothing audible
        align::Map still { { { 0.0, 0.0 }, { 20.0, 20.0 } }, { 1.0f, 1.0f } };
        const auto again = vocalalign::planOf (done, { 0 }, after, still, 0.0);
        auto twice = done;
        CHECK (again.valid() && vocalalign::apply (twice, again));
        CHECK (worstTiming (done, twice, { 0 }, still, 0.0) < 0.001);
        CHECK (twice.playlist[0].start == done.playlist[0].start && std::abs (twice.playlist[0].length - done.playlist[0].length) <= 1);
    }
}

TEST (vocalalign192f_shared_cut_and_blocked_clips)
{
    using namespace lynx;
    using namespace vocalalign192f;
    // a take cut in three, the same channel on another track, and a neighbour touching the take's end
    auto song = valignSong (2.0);
    auto piece = song.playlist[0];
    for (int k = 1; k < 3; ++k)
    {
        piece.start += piece.length;
        piece.offset += piece.length;
        piece.uid = (std::uint64_t) (7 + k);
        song.playlist.push_back (piece);
    }
    auto other = song.playlist[0];
    other.track = 5;
    other.uid = 20;
    song.playlist.push_back (other);
    auto neighbour = piece;
    neighbour.start = song.playlist[2].end();
    neighbour.offset = 0;
    neighbour.uid = 21;
    song.playlist.push_back (neighbour);
    const auto layers = vocalalign::layersOf (song, { 2, 0, 1, 3 });
    CHECK (layers.size() == 2 && layers[0] == (std::vector<int> { 0, 1, 2 }) && layers[1] == (std::vector<int> { 3 }));
    vocalalign::Timing a, b;
    CHECK (vocalalign::timingOf (song, 0, burstFile(), a) && vocalalign::timingOf (song, 2, burstFile(), b));
    const auto window = vocalalign::windowOf (a, b, 0.3);
    const auto map = bentMap (window.from, window.seconds);
    const auto plan = vocalalign::planOf (song, layers[0], a, map, window.from);
    // a volume envelope on the middle piece, a dip on the audio at one place
    auto& env = clipenv::own (song, song.playlist[1]);
    AutomationPoint p;
    p.value = 0.4f;
    p.tick = song.playlist[1].offset + 700;
    env.volume = { p };
    vocalalign::Timing mid;
    CHECK (vocalalign::timingOf (song, 1, burstFile(), mid));
    const auto dip = warpedit::secondsAt (mid.map, (double) p.tick / ppq);
    auto done = song;
    CHECK (vocalalign::apply (done, plan));
    CHECK (done.channels.size() == 2 && done.playlist[0].channel == 1 && done.playlist[1].channel == 1 && done.playlist[2].channel == 1);
    CHECK (done.playlist[3].channel == 0 && done.playlist[4].channel == 0 && done.channels[0] == song.channels[0]);
    CHECK (done.playlist[0].end() == done.playlist[1].start && done.playlist[1].end() == done.playlist[2].start);
    CHECK (clipops::continuesClip (done.playlist[0], done.playlist[1]) && clipops::continuesClip (done.playlist[1], done.playlist[2]));
    CHECK (done.playlist[2].end() == song.playlist[2].end()); // (the neighbour touches it: that edge stays)
    CHECK (done.playlist[0].start != song.playlist[0].start);
    CHECK (worstTiming (song, done, layers[0], map, window.from) < 0.0045);
    CHECK (vocalalign::timingOf (done, 1, burstFile(), mid));
    CHECK (std::abs (warpedit::secondsAt (mid.map, (double) clipenv::of (done, done.playlist[1])->volume[0].tick / ppq) - dip) < 0.002);
    // a clip that went away meanwhile: nothing happens
    auto gone = song;
    gone.playlist.erase (gone.playlist.begin());
    const auto was = gone;
    CHECK (! vocalalign::apply (gone, plan) && gone.playlist == was.playlist && gone.channels == was.channels);
    // the lead to start with: the track above, a name that says so, the top of several selected tracks
    CHECK (vocalalign::pickLead (song, { 3 }) == 2 && vocalalign::pickLead (song, { 0 }) == 5 && vocalalign::pickLead (song, { 0, 3 }) == 2);
    auto named = song;
    named.playlistTracks.resize (6);
    named.playlistTracks[5].name = "LEAD vox";
    CHECK (vocalalign::pickLead (named, { 0, 3 }) == 5 && vocalalign::pickLead (valignSong(), { 0 }) == -1);
    CHECK (vocalalign::leadClips (song, 2, { 1 }) == (std::vector<int> { 0, 2, 4 }));
    // what can't be aligned says why
    using O = vocalalign::Obstacle;
    auto x = valignSong();
    x.playlist[0].reversed = true;
    CHECK (vocalalign::obstacleOf (x, 0, burstFile()) == O::reversed);
    x = valignSong();
    x.channels[0].sampler.stretchBeats = 1.0f;
    CHECK (vocalalign::obstacleOf (x, 0, burstFile()) == O::pitch);
    x = valignSong();
    x.channels[0].ara.pluginId = "x";
    CHECK (vocalalign::obstacleOf (x, 0, burstFile()) == O::ara);
    CHECK (vocalalign::obstacleOf (x, 0, nullptr) == O::notAudio && vocalalign::obstacleOf (x, 5, burstFile()) == O::notAudio);
}

TEST (vocalalign192f_the_song_plays_the_map)
{
    using namespace lynx;
    using namespace vocalalign192f;
    // through the real renderer: every burst lands where the map puts it, for a plain clip, a warped one and a resampled one
    for (int kind = 0; kind < 3; ++kind)
    {
        auto song = valignSong();
        auto& sampler = song.channels[0].sampler;
        if (kind == 1)
        {
            sampler.keepPitch = true;
            sampler.warp = { { 0.0, 0.0 }, { 2.0, 3.5 }, { 5.0, 8.0 }, { 8.0, 13.0 } };
            warpedit::syncLength (sampler, 8.0);
        }
        if (kind == 2)
            sampler.stretchBeats = (float) (8.0 * song.bpm / 60.0 * 0.95);
        vocalalign::Timing t;
        CHECK (vocalalign::timingOf (song, 0, burstFile(), t));
        const auto window = vocalalign::windowOf (t, t, 0.3);
        const auto map = bentMap (window.from, window.seconds);
        auto done = song;
        CHECK (vocalalign::apply (done, vocalalign::planOf (song, { 0 }, t, map, window.from)));
        const auto before = burstsIn (renderSong (song, 7.4)), after = burstsIn (renderSong (done, 7.4));
        CHECK (before.size() >= 10 && after.size() + 1 >= before.size());
        double worst = 0.0, moved = 0.0;
        for (std::size_t k = 1; k + 1 < after.size(); ++k) // (the first and last may be cut by the clip's edges)
        {
            const auto want = window.from + map.takeAt (after[k] - window.from);
            const auto near = *std::min_element (before.begin(), before.end(), [&] (double x, double y) { return std::abs (x - want) < std::abs (y - want); });
            worst = std::max (worst, std::abs (want - near));
            moved = std::max (moved, std::abs (after[k] - near));
        }
        std::printf ("  rendered, kind %d: %zu bursts moved by up to %.0f ms, %.1f ms off the map at most\n", kind, after.size(), moved * 1000.0, worst * 1000.0);
        CHECK (worst < 0.006 && moved > 0.05);
    }
}

TEST (vocalalign192f_the_lead_can_follow_the_tempo_too)
{
    using namespace lynx;
    using namespace vocalalign192f;
    // a lead at its file's own speed, made to follow the tempo: nothing changes at the tempo the song has
    for (const auto bpm : { 96.0, 133.7, 174.23, 59.999 })
    {
        auto song = valignSong();
        song.bpm = bpm;
        song.playlist[0].length = std::llround (6.0 * bpm / 60.0 * ppq);
        CHECK (! vocalalign::followsTempo (song, 0) && vocalalign::canFollowTempo (song, 0, burstFile()));
        auto done = song;
        vocalalign::followTempoToo (done, { { 0, 8.0 } });
        CHECK (vocalalign::followsTempo (done, 0));
        const auto a = renderSong (song, 7.0), b = renderSong (done, 7.0);
        auto most = 0.0f, level = 0.0f;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            most = std::max (most, std::abs (a[i] - b[i]));
            level = std::max (level, std::abs (a[i]));
        }
        std::printf ("  at %.3f BPM: %.2g of %.2g off at most\n", bpm, (double) most, (double) level);
        CHECK (level > 0.1f && most < 1.0e-4f * level);
        // and after a tempo change it still is where the aligned layer is: both keep their beats
        auto layer = song;
        vocalalign::Timing t;
        CHECK (vocalalign::timingOf (song, 0, burstFile(), t));
        const auto window = vocalalign::windowOf (t, t, 0.3);
        align::Map same;
        for (double g = 0.0; g < window.seconds; g += 0.01)
        {
            same.points.emplace_back (g, g);
            same.loud.push_back (1.0f);
        }
        CHECK (vocalalign::apply (layer, vocalalign::planOf (song, { 0 }, t, same, window.from)));
        clipops::followTempo (layer, bpm * 1.1);
        clipops::followTempo (done, bpm * 1.1);
        const auto x = burstsIn (renderSong (done, 6.0)), y = burstsIn (renderSong (layer, 6.0));
        auto worst = 0.0;
        for (const auto v : x)
            if (v > 1.5 && v < 5.5)
                worst = std::max (worst, std::abs (v - *std::min_element (y.begin(), y.end(), [v] (double p, double q) { return std::abs (p - v) < std::abs (q - v); })));
        std::printf ("  a tenth faster: lead and layer %.1f ms apart at most (%zu bursts)\n", worst * 1000.0, x.size());
        CHECK (x.size() > 5 && worst < 0.004);
    }
    // the lead's channel also plays elsewhere: those clips and notes stay as they are, also after a tempo change
    {
        auto song = valignSong();
        auto other = song.playlist[0];
        other.start += 40 * ppq;
        other.uid = 8;
        song.playlist.push_back (other); // the same recording later on, no layer beside it
        other.track = 5;
        other.uid = 9;
        song.playlist.push_back (other);
        auto done = song, notes = valignSong();
        vocalalign::followTempoToo (done, { { 0, 8.0 } });
        CHECK (done.channels.size() == 2 && done.playlist[0].channel == 1 && vocalalign::followsTempo (done, 0));
        CHECK (done.playlist[1].channel == 0 && done.playlist[2].channel == 0 && ! vocalalign::followsTempo (done, 1) && done.channels[0].sampler == song.channels[0].sampler);
        auto plain = song;
        clipops::followTempo (plain, 120.0);
        clipops::followTempo (done, 120.0);
        for (const auto i : { 1u, 2u })
            CHECK (done.playlist[i].start == plain.playlist[i].start && done.playlist[i].length == plain.playlist[i].length && done.playlist[i].offset == plain.playlist[i].offset);
        // two pieces of the lead beside layers share one copy
        auto both = song;
        vocalalign::followTempoToo (both, { { 0, 8.0 }, { 1, 8.0 } });
        CHECK (both.channels.size() == 2 && both.playlist[0].channel == 1 && both.playlist[1].channel == 1 && both.playlist[2].channel == 0);
        Note n;
        n.channel = 0;
        notes.patterns[0].notes.push_back (n);
        vocalalign::followTempoToo (notes, { { 0, 8.0 } });
        CHECK (notes.channels.size() == 2 && notes.playlist[0].channel == 1 && notes.channels[0].sampler.stretchBeats == 0.0f);
    }
    // not when that would be heard
    auto pitched = valignSong();
    pitched.channels[0].sampler.pitch = 2.0f;
    CHECK (! vocalalign::canFollowTempo (pitched, 0, burstFile()));
    auto stretched = valignSong();
    stretched.playlist[0].stretch = 1.1;
    CHECK (! vocalalign::canFollowTempo (stretched, 0, burstFile()));
}
