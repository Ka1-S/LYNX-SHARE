#include "core/AudioFeatures.h"

#include "core/SpectralCore.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numeric>

namespace lynx::features
{
namespace
{
constexpr double pi = 3.14159265358979323846;
}

bool spectra (const Mono& audio, std::size_t first, std::size_t last, int size, int hop,
              const std::function<void (std::size_t, const std::vector<float>&)>& visit, const Cancelled& cancelled)
{
    last = std::min (last, audio.frames);
    if (audio.left == nullptr || size < 16 || hop < 1 || last <= first)
        return true;
    // frame k is centred on first + k * hop (zeros outside [first, last)): a hit at time t shows in the frame around t
    const auto count = (last - first + (std::size_t) hop - 1) / (std::size_t) hop;
    spectral::Fft fft;
    fft.prepare (size);
    std::vector<float> window ((std::size_t) size);
    for (int i = 0; i < size; ++i)
        window[(std::size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / size));
    std::vector<spectral::cpx> z ((std::size_t) size);
    const auto bins = (std::size_t) size / 2 + 1;
    std::vector<float> a (bins), b (bins);
    const auto fill = [&] (std::size_t k, bool imaginary) {
        const auto centre = (long long) first + (long long) k * hop;
        for (int i = 0; i < size; ++i)
        {
            const auto at = centre - size / 2 + i;
            const auto x = at >= (long long) first && at < (long long) last ? audio.at ((std::size_t) at) * window[(std::size_t) i] : 0.0f;
            if (imaginary)
                z[(std::size_t) i].imag (x);
            else
                z[(std::size_t) i] = { x, 0.0f };
        }
    };
    // two real frames in one complex FFT: X = (Z[k] + conj Z[N-k]) / 2, Y = (Z[k] - conj Z[N-k]) / 2i
    for (std::size_t k = 0; k < count; k += 2)
    {
        if (cancelled && (k & 63) == 0 && cancelled())
            return false;
        const auto pair = k + 1 < count;
        fill (k, false);
        if (pair)
            fill (k + 1, true);
        fft.run (z.data(), false);
        for (std::size_t j = 0; j < bins; ++j)
        {
            const auto zk = z[j], zn = std::conj (z[(j == 0 ? 0 : (std::size_t) size - j)]);
            a[j] = 0.5f * std::abs (zk + zn);
            b[j] = 0.5f * std::abs (zk - zn);
        }
        visit (k, a);
        if (pair)
            visit (k + 1, b);
    }
    return true;
}

std::vector<Peak> peaks (const std::vector<float>& m, double sampleRate, int fftSize, double minHz, double maxHz, int maxPeaks, float floorRatio)
{
    std::vector<Peak> out;
    if (m.size() < 4)
        return out;
    const auto binHz = sampleRate / fftSize;
    const auto lo = std::max<std::size_t> (1, (std::size_t) std::floor (minHz / binHz));
    const auto hi = std::min (m.size() - 2, (std::size_t) std::ceil (maxHz / binHz));
    float top = 0.0f;
    for (auto k = lo; k <= hi; ++k)
        top = std::max (top, m[k]);
    if (top <= 1.0e-9f)
        return out;
    const auto floor = top * floorRatio;
    for (auto k = lo; k <= hi; ++k)
    {
        const auto v = m[k];
        if (v < floor || v <= m[k - 1] || v < m[k + 1])
            continue;
        // parabolic interpolation of the dB magnitudes
        const auto a = 20.0 * std::log10 (std::max (1.0e-12f, m[k - 1])), b = 20.0 * std::log10 (v), c = 20.0 * std::log10 (std::max (1.0e-12f, m[k + 1]));
        const auto denom = a - 2.0 * b + c;
        const auto d = denom < 0.0 ? std::clamp (0.5 * (a - c) / denom, -0.5, 0.5) : 0.0;
        const auto db = b - 0.25 * (a - c) * d;
        out.push_back ({ (float) (((double) k + d) * binHz), (float) std::pow (10.0, db / 20.0) });
    }
    if ((int) out.size() > maxPeaks)
    {
        std::nth_element (out.begin(), out.begin() + maxPeaks, out.end(), [] (const Peak& x, const Peak& y) { return x.magnitude > y.magnitude; });
        out.resize ((std::size_t) maxPeaks);
    }
    return out;
}

double tuningCents (const std::vector<std::vector<Peak>>& frames)
{
    // circular mean of each peak's distance from the A440 semitone grid (a cent off a semitone wraps at ±50)
    double re = 0.0, im = 0.0;
    for (const auto& f : frames)
        for (const auto& p : f)
        {
            if (p.hz <= 0.0f)
                continue;
            const auto semis = 12.0 * std::log2 (p.hz / 440.0);
            const auto angle = 2.0 * pi * (semis - std::round (semis));
            re += p.magnitude * std::cos (angle);
            im += p.magnitude * std::sin (angle);
        }
    if (re == 0.0 && im == 0.0)
        return 0.0;
    return std::atan2 (im, re) / (2.0 * pi) * 100.0;
}

Chroma chroma (const Mono& audio, const ChromaOptions& o, const Cancelled& cancelled)
{
    Chroma out;
    const auto rate = audio.sampleRate > 0.0 ? audio.sampleRate : 44100.0;
    auto first = std::min (audio.frames, (std::size_t) std::llround (o.startSeconds * rate));
    auto last = o.maxSeconds > 0.0 ? std::min (audio.frames, first + (std::size_t) std::llround (o.maxSeconds * rate)) : audio.frames;
    if (last <= first || last - first < (std::size_t) o.fftSize / 2)
        return out;
    out.hopSeconds = o.hop / rate;
    std::vector<std::vector<Peak>> pitched, low;
    std::vector<float> level;
    const auto ok = spectra (audio, first, last, o.fftSize, o.hop, [&] (std::size_t, const std::vector<float>& m) {
        double e = 0.0;
        for (auto v : m)
            e += (double) v * v;
        level.push_back ((float) std::sqrt (e / (double) m.size()));
        pitched.push_back (peaks (m, rate, o.fftSize, o.minHz, o.maxHz));
        low.push_back (peaks (m, rate, o.fftSize, o.bassMinHz, o.bassMaxHz, 8, 1.0e-2f));
    }, cancelled);
    if (! ok)
        return out;
    out.tuningCents = o.estimateTuning ? tuningCents (pitched) : 0.0;
    const auto reference = 440.0 * std::pow (2.0, out.tuningCents / 1200.0);
    const auto half = o.windowSemitones * 0.5;
    const auto add = [&] (std::array<float, 12>& to, double semis, double w) {
        // semitones from the reference A: pitch class = (semis + 9) mod 12 (A = 9)
        const auto pcPos = semis + 9.0;
        const auto base = (int) std::floor (pcPos - half) - 1;
        for (int p = base; p <= base + (int) std::ceil (o.windowSemitones) + 2; ++p)
        {
            const auto d = pcPos - (double) p;
            if (std::abs (d) >= half)
                continue;
            const auto c = std::cos (pi * 0.5 * d / half);
            to[(std::size_t) (((p % 12) + 12) % 12)] += (float) (w * c * c);
        }
    };
    out.pitch.resize (pitched.size());
    out.bass.resize (pitched.size());
    out.level = std::move (level);
    for (std::size_t f = 0; f < pitched.size(); ++f)
    {
        auto& row = out.pitch[f];
        row.fill (0.0f);
        for (const auto& p : pitched[f])
        {
            const auto w = o.squareMagnitude ? (double) p.magnitude * p.magnitude : (double) p.magnitude;
            const auto semis = 12.0 * std::log2 (p.hz / reference);
            for (int h = 1; h <= std::max (1, o.harmonics); ++h)
                add (row, semis - 12.0 * std::log2 ((double) h), w * std::pow (o.harmonicDecay, h - 1));
        }
        auto& b = out.bass[f];
        b.fill (0.0f);
        for (const auto& p : low[f])
            add (b, 12.0 * std::log2 (p.hz / reference), o.squareMagnitude ? (double) p.magnitude * p.magnitude : (double) p.magnitude);
    }
    return out;
}

Flux flux (const Mono& audio, const FluxOptions& o, const Cancelled& cancelled)
{
    Flux out;
    const auto rate = audio.sampleRate > 0.0 ? audio.sampleRate : 44100.0;
    const auto hop = std::max (16, (int) std::lround (rate / o.framesPerSecond));
    out.hopSeconds = hop / rate;
    if (audio.frames < (std::size_t) hop * 4)
        return out;
    int fftSize = 256;
    while (fftSize < 16384 && std::abs (fftSize * 2 / rate - o.windowSeconds) < std::abs (fftSize / rate - o.windowSeconds))
        fftSize *= 2;
    // measured on synthetic hits (noise and tone bursts with an instant attack, round 190xh): with a 23 ms frame centred
    // on its time and a lag of two frames, the curve peaks about 4 ms before the attack
    out.latencySeconds = 0.004;
    // the logarithmic filterbank: triangular filters between band centres `bandsPerOctave` per octave, on whole bins,
    // duplicates (low bands narrower than a bin) merged; each filter's area 1
    const auto bins = fftSize / 2 + 1;
    const auto binHz = rate / fftSize;
    std::vector<int> centres;
    for (auto hz = o.minHz; hz <= std::min (o.maxHz, rate * 0.5); hz *= std::pow (2.0, 1.0 / o.bandsPerOctave))
    {
        const auto k = (int) std::lround (hz / binHz);
        if (k >= 1 && k < bins - 1 && (centres.empty() || k > centres.back()))
            centres.push_back (k);
    }
    struct Band
    {
        int from = 0;
        std::vector<float> weights;
    };
    std::vector<Band> bands;
    for (std::size_t i = 1; i + 1 < centres.size(); ++i)
    {
        Band band;
        band.from = centres[i - 1];
        const auto mid = centres[i], to = centres[i + 1];
        double area = 0.0;
        for (int k = band.from; k <= to; ++k)
        {
            const auto w = k <= mid ? (double) (k - band.from + 1) / (mid - band.from + 1) : (double) (to - k + 1) / (to - mid + 1);
            band.weights.push_back ((float) w);
            area += w;
        }
        for (auto& w : band.weights)
            w = (float) (w / area);
        bands.push_back (std::move (band));
    }
    const auto nb = bands.size();
    if (nb < 4)
        return out;
    const auto decay = (float) std::pow (10.0, -60.0 / 20.0 / (o.whitenSeconds * o.framesPerSecond));
    std::vector<float> memory ((std::size_t) bins, 0.0f), white ((std::size_t) bins);
    std::vector<std::vector<float>> history; // the last lagFrames + 1 filtered frames
    const auto lag = std::max (1, o.lagFrames);
    const auto radius = std::max (0, o.maxFilterBands / 2);
    out.curve.reserve (audio.frames / (std::size_t) hop + 1);
    const auto ok = spectra (audio, 0, audio.frames, fftSize, hop, [&] (std::size_t, const std::vector<float>& m) {
        const std::vector<float>* src = &m;
        if (o.whiten)
        {
            for (int k = 0; k < bins; ++k)
            {
                auto& p = memory[(std::size_t) k];
                p = std::max ({ m[(std::size_t) k], (float) o.whitenFloor, decay * p });
                white[(std::size_t) k] = m[(std::size_t) k] / p;
            }
            src = &white;
        }
        std::vector<float> f (nb);
        for (std::size_t b = 0; b < nb; ++b)
        {
            double s = 0.0;
            const auto& band = bands[b];
            for (std::size_t j = 0; j < band.weights.size(); ++j)
                s += band.weights[j] * (*src)[(std::size_t) band.from + j];
            f[b] = (float) std::log1p ((o.whiten ? 100.0 : 1.0) * s);
        }
        float v = 0.0f;
        if ((int) history.size() >= lag)
        {
            const auto& back = history[history.size() - (std::size_t) lag];
            for (std::size_t b = 0; b < nb; ++b)
            {
                float mx = back[b];
                for (int r = 1; r <= radius; ++r)
                {
                    if (b >= (std::size_t) r)
                        mx = std::max (mx, back[b - (std::size_t) r]);
                    if (b + (std::size_t) r < nb)
                        mx = std::max (mx, back[b + (std::size_t) r]);
                }
                v += std::max (0.0f, f[b] - mx);
            }
        }
        out.curve.push_back (v);
        history.push_back (std::move (f));
        if ((int) history.size() > lag + 1)
            history.erase (history.begin());
    }, cancelled);
    if (! ok)
        out.curve.clear();
    return out;
}

std::vector<std::size_t> pickPeaks (const std::vector<float>& c, double hopSeconds, const PickOptions& o)
{
    std::vector<std::size_t> out;
    if (c.empty() || hopSeconds <= 0.0)
        return out;
    const auto frames = [hopSeconds] (double s) { return (std::size_t) std::lround (s / hopSeconds); };
    const auto preMax = frames (o.preMax), postMax = frames (o.postMax), preAvg = frames (o.preAvg), postAvg = frames (o.postAvg);
    const auto combine = frames (o.combine);
    std::vector<double> prefix (c.size() + 1, 0.0);
    for (std::size_t i = 0; i < c.size(); ++i)
        prefix[i + 1] = prefix[i] + c[i];
    bool any = false;
    std::size_t last = 0;
    for (std::size_t i = 0; i < c.size(); ++i)
    {
        const auto v = c[i];
        if (v <= 0.0f)
            continue;
        const auto a = i >= preMax ? i - preMax : 0, b = std::min (c.size() - 1, i + postMax);
        bool isMax = true;
        for (auto j = a; j <= b && isMax; ++j)
            isMax = c[j] <= v;
        if (! isMax)
            continue;
        const auto a2 = i >= preAvg ? i - preAvg : 0, b2 = std::min (c.size() - 1, i + postAvg);
        const auto mean = (prefix[b2 + 1] - prefix[a2]) / (double) (b2 - a2 + 1);
        if ((double) v < mean + o.delta)
            continue;
        if (any && i - last < combine)
            continue;
        out.push_back (i);
        last = i;
        any = true;
    }
    return out;
}
} // namespace lynx::features
