#include "core/DialogueAlign.h"

#include "core/TimeStretch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>

namespace lynx::align
{
namespace
{
constexpr int bandCount = 24;
constexpr double pi = 3.14159265358979323846;

} // namespace

struct Track
{
    std::vector<std::array<float, 2 * bandCount + 1>> frames; // shape, change, level
    std::vector<double> level, change, hold;                  // per frame, over the padding too
    std::size_t pad = 0;
};

namespace
{
// In-place radix-2 transform of `size` (a power of two) complex numbers, real and imaginary parts apart and each stage's
// factors in a row: a 4 minute take needs 12,000 of them, and the compiler can run four steps at once
class Fft
{
public:
    explicit Fft (std::size_t size) : n (size), re (size), im (size)
    {
        for (std::size_t len = 2; len <= n; len <<= 1)
            for (std::size_t k = 0; k < len / 2; ++k)
            {
                const auto w = std::polar (1.0, -2.0 * pi * (double) (k * (n / len)) / (double) n);
                wr.push_back (w.real());
                wi.push_back (w.imag());
            }
    }
    void run() noexcept
    {
        for (std::size_t i = 1, j = 0; i < n; ++i)
        {
            auto bit = n >> 1;
            for (; (j & bit) != 0; bit >>= 1)
                j ^= bit;
            j ^= bit;
            if (i < j)
            {
                std::swap (re[i], re[j]);
                std::swap (im[i], im[j]);
            }
        }
        const auto *c = wr.data(), *s = wi.data();
        for (std::size_t len = 2; len <= n; len <<= 1)
        {
            const auto half = len / 2;
            for (std::size_t i = 0; i < n; i += len)
            {
                auto *ar = re.data() + i, *ai = im.data() + i, *br = ar + half, *bi = ai + half;
                std::size_t k = 0;
                for (; k + lanes <= half; k += lanes)
                    steps<lanes> (ar + k, ai + k, br + k, bi + k, c + k, s + k);
                for (; k < half; ++k)
                    steps<1> (ar + k, ai + k, br + k, bi + k, c + k, s + k);
            }
            c += half;
            s += half;
        }
    }

    const std::size_t n;
    std::vector<double> re, im;

private:
    static constexpr std::size_t lanes = 4;
    template <std::size_t count>
    static void steps (double* ar, double* ai, double* br, double* bi, const double* c, const double* s) noexcept
    {
        double vr[count], vi[count], ur[count], ui[count];
        for (std::size_t q = 0; q < count; ++q)
            vr[q] = br[q] * c[q] - bi[q] * s[q];
        for (std::size_t q = 0; q < count; ++q)
            vi[q] = br[q] * s[q] + bi[q] * c[q];
        for (std::size_t q = 0; q < count; ++q)
            ur[q] = ar[q];
        for (std::size_t q = 0; q < count; ++q)
            ui[q] = ai[q];
        for (std::size_t q = 0; q < count; ++q)
            ar[q] = ur[q] + vr[q];
        for (std::size_t q = 0; q < count; ++q)
            ai[q] = ui[q] + vi[q];
        for (std::size_t q = 0; q < count; ++q)
            br[q] = ur[q] - vr[q];
        for (std::size_t q = 0; q < count; ++q)
            bi[q] = ui[q] - vi[q];
    }
    std::vector<double> wr, wi;
};

// The analysis and the path's costs (round 192f: chosen on lead / double pairs with known times, judged on others).
// Every rule here looks at ONE recording (its own floor, level, changes) or at the path alone (what a detour costs).
// Nothing measures how well a stretch of the guide and the take match in order to decide whether, or how much, that
// stretch is aligned; keep it so.
constexpr int cepstra = 10;             // the shape of a band spectrum without its harmonics (pitch, vibrato)
constexpr double windowSeconds = 0.030;
constexpr double rangeDb = 45.0;        // what counts below a band's own loud level
constexpr double floorAboveDb = 1.5;    // over the recording's own noise floor (the mean of its quietest frames)
constexpr double floorShare = 0.16;     // the share of the frames that floor is taken from
constexpr double soundLevel = 0.25;     // of the recording's loud level: below it a frame has no shape
constexpr int changeSpan = 4;           // frames before / after: the change that marks an event
constexpr int holdSpan = 12;            // and over more than half a vibrato cycle: the change a held note does not have
constexpr double shapeWeight = 1.0, levelWeight = 3.0, changeWeight = 2.7;
constexpr double stepCost = 2.25;       // a detour's cost per frame, and for starting one (in units of the distance)
constexpr double startCost = 2.0;
constexpr double quietCost = 0.6;       // ... in the recording's pauses, times this
constexpr double heldCost = 0.5;        // ... in its held notes, plus up to this times
constexpr double eventChange = 0.10, eventHold = 0.15; // an event of the guide: a peak of its change above these
constexpr int eventPeak = 4, eventMargin = 2;
constexpr double eventShare = 0.55;     // ... and of the largest change within holdSpan (not a vibrato swing beside a note's end)
constexpr int straightLeast = 6;        // frames between two events before the offset runs straight across
constexpr double clearlyBetter = 0.95;  // furtherOff(): an offset beyond the limit fits this much better than any inside
constexpr double padSeconds = 0.3;      // silence put around both, so a cut-off start or end has something to match

using Bands = std::array<double, bandCount>;

// Triangular mel bands, 80 Hz ... 8 kHz (below Nyquist), as mean powers
bool stopped (const std::atomic<bool>* stop) noexcept { return stop != nullptr && stop->load (std::memory_order_relaxed); }

std::vector<Bands> bandPowers (const std::vector<float>& x, double sr, const std::atomic<bool>* stop)
{
    const auto hop = std::max<std::size_t> (1, (std::size_t) std::lround (hopSeconds * sr));
    const auto win = std::max<std::size_t> (16, (std::size_t) std::lround (windowSeconds * sr));
    std::size_t nfft = 1;
    while (nfft < win)
        nfft <<= 1;
    const auto mel = [] (double f) { return 2595.0 * std::log10 (1.0 + f / 700.0); };
    const auto hz = [] (double m) { return 700.0 * (std::pow (10.0, m / 2595.0) - 1.0); };
    const auto lowest = mel (80.0), highest = mel (std::min (8000.0, sr * 0.45));
    const auto edge = [&] (int b) { return hz (lowest + (highest - lowest) * b / (bandCount + 1)); };
    std::array<std::vector<std::pair<std::size_t, double>>, bandCount> triangles;
    for (int b = 0; b < bandCount; ++b)
    {
        const auto lo = edge (b), mid = edge (b + 1), hi = edge (b + 2);
        auto& t = triangles[(std::size_t) b];
        double sum = 0.0;
        for (std::size_t k = 1; k <= nfft / 2; ++k)
        {
            const auto f = (double) k * sr / (double) nfft;
            const auto w = f <= lo || f >= hi ? 0.0 : f < mid ? (f - lo) / (mid - lo) : (hi - f) / (hi - mid);
            if (w > 0.0)
            {
                t.emplace_back (k, w);
                sum += w;
            }
        }
        for (auto& [k, w] : t)
            w /= sum;
    }
    std::vector<double> hann (win);
    for (std::size_t i = 0; i < win; ++i)
        hann[i] = 0.5 - 0.5 * std::cos (2.0 * pi * (double) i / (double) (win - 1));
    std::vector<Bands> out (x.size() / hop + 1);
    Fft fft (nfft);
    const auto sample = [&] (std::size_t f, std::size_t i) {
        const auto k = (long long) (f * hop + i) - (long long) (win / 2); // (centred on the frame's time)
        return k >= 0 && k < (long long) x.size() ? x[(std::size_t) k] * hann[i] : 0.0;
    };
    // two frames per transform, one as the real part and one as the imaginary part
    for (std::size_t f = 0; f < out.size(); f += 2)
    {
        if ((f & 255) == 0 && stopped (stop))
            break;
        std::fill (fft.re.begin(), fft.re.end(), 0.0);
        std::fill (fft.im.begin(), fft.im.end(), 0.0);
        for (std::size_t i = 0; i < win; ++i)
            fft.re[i] = sample (f, i);
        for (std::size_t i = 0; f + 1 < out.size() && i < win; ++i)
            fft.im[i] = sample (f + 1, i);
        fft.run();
        for (int b = 0; b < bandCount; ++b)
        {
            double first = 0.0, second = 0.0;
            for (const auto& [k, w] : triangles[(std::size_t) b])
            {
                const auto mirror = (nfft - k) % nfft;
                const std::complex<double> z (fft.re[k], fft.im[k]), m (fft.re[mirror], -fft.im[mirror]);
                first += w * 0.25 * std::norm (z + m);
                second += w * 0.25 * std::norm (z - m);
            }
            out[f][(std::size_t) b] = first;
            if (f + 1 < out.size())
                out[f + 1][(std::size_t) b] = second;
        }
    }
    return out;
}

Track analyse (const std::vector<float>& x, double sr, const std::atomic<bool>* stop)
{
    constexpr auto B = (std::size_t) bandCount;
    auto v = bandPowers (x, sr, stop);
    if (stopped (stop))
        return {};
    const auto n = v.size();
    // each band in dB above this recording's own floor
    std::array<double, B> low {}, high {};
    std::vector<double> sorted (n);
    double peak = 0.0;
    for (std::size_t b = 0; b < B; ++b)
    {
        for (std::size_t f = 0; f < n; ++f)
            sorted[f] = v[f][b];
        std::sort (sorted.begin(), sorted.end());
        const auto q = std::max<std::size_t> (1, (std::size_t) (floorShare * (double) n));
        for (std::size_t k = 0; k < q; ++k)
            low[b] += sorted[k] / (double) q;
        high[b] = sorted[(std::size_t) (0.97 * (double) (n - 1))];
        peak = std::max (peak, high[b]);
    }
    const auto db = [] (double d) { return std::pow (10.0, d / 10.0); };
    Track t;
    t.pad = (std::size_t) std::lround (padSeconds / hopSeconds);
    std::vector<double> level (n, 0.0);
    for (std::size_t b = 0; b < B; ++b)
    {
        const auto zero = std::max ({ low[b] * db (floorAboveDb), high[b] * db (-rangeDb), peak * db (-rangeDb - 15.0), 1.0e-14 });
        for (std::size_t f = 0; f < n; ++f)
        {
            v[f][b] = std::max (0.0, 10.0 * std::log10 (v[f][b] / zero + 1.0e-30));
            level[f] += v[f][b] / (double) B;
        }
    }
    sorted = level;
    std::sort (sorted.begin(), sorted.end());
    const auto loud = std::max (1.0e-6, sorted[(std::size_t) (0.95 * (double) (n - 1))]);
    // the shape: cosine-smoothed bands without their mean, each normalised over the sounding frames
    std::array<std::array<double, B>, cepstra> cosine;
    for (std::size_t k = 0; k < (std::size_t) cepstra; ++k)
        for (std::size_t b = 0; b < B; ++b)
            cosine[k][b] = std::sqrt (2.0 / (double) B) * std::cos (pi * (double) (k + 1) * ((double) b + 0.5) / (double) B);
    std::vector<std::array<double, cepstra>> c (n);
    std::vector<Bands> shape (n);
    std::size_t sounding = 0;
    for (std::size_t f = 0; f < n; ++f)
    {
        level[f] /= loud;
        sounding += level[f] > soundLevel ? 1 : 0;
        shape[f].fill (0.0);
        for (std::size_t k = 0; k < (std::size_t) cepstra; ++k)
        {
            double sum = 0.0;
            for (std::size_t b = 0; b < B; ++b)
                sum += v[f][b] * cosine[k][b];
            c[f][k] = sum;
            for (std::size_t b = 0; b < B; ++b)
                shape[f][b] += sum * cosine[k][b];
        }
    }
    const auto count = std::max (1.0, (double) sounding);
    for (std::size_t b = 0; b < B; ++b)
    {
        double mean = 0.0, var = 0.0;
        for (std::size_t f = 0; f < n; ++f)
            mean += level[f] > soundLevel ? shape[f][b] / count : 0.0;
        for (std::size_t f = 0; f < n; ++f)
            var += level[f] > soundLevel ? (shape[f][b] - mean) * (shape[f][b] - mean) / count : 0.0;
        for (std::size_t f = 0; f < n; ++f)
            shape[f][b] = (shape[f][b] - mean) / (std::sqrt (var) + 1.0);
    }
    const auto total = n + 2 * t.pad;
    t.frames.resize (total);
    t.level.assign (total, 0.0);
    t.change.assign (total, 0.0);
    t.hold.assign (total, 0.0);
    const auto levelAt = [&] (long long f) { return f < 0 || f >= (long long) n ? 0.0 : std::min (1.2, level[(std::size_t) f]); };
    const auto bandAt = [&] (long long f, std::size_t b) { return f < 0 || f >= (long long) n ? 0.0 : v[(std::size_t) f][b] / loud; };
    const auto inside = [&] (long long f) { return (std::size_t) std::clamp (f, 0LL, (long long) n - 1); };
    for (std::size_t i = 0; i < total; ++i)
    {
        const auto f = (long long) i - (long long) t.pad;
        auto& o = t.frames[i];
        o.fill (0.0f);
        const auto here = f >= 0 && f < (long long) n;
        const auto gate = shapeWeight * std::clamp ((levelAt (f) - soundLevel * 0.5) / soundLevel, 0.0, 1.0);
        double sum = 0.0;
        for (std::size_t b = 0; b < B; ++b)
        {
            double d = 0.0;
            for (int k = 1; k <= changeSpan; ++k)
                d += (bandAt (f + k, b) - bandAt (f - k, b)) / changeSpan;
            sum += d * d;
            o[b] = here ? (float) (gate * shape[(std::size_t) f][b]) : 0.0f;
            o[B + b] = (float) (changeWeight * d);
        }
        o[2 * B] = (float) (levelWeight * std::sqrt ((double) B) * levelAt (f));
        t.level[i] = levelAt (f);
        t.change[i] = std::sqrt (sum / (double) B);
        if (! here)
            continue;
        double slow = 0.0, rise = 0.0;
        for (std::size_t k = 0; k < 8; ++k)
        {
            double d = 0.0;
            for (int q = 1; q <= holdSpan; ++q)
                d += (c[inside (f + q)][k] - c[inside (f - q)][k]) / holdSpan;
            slow += d * d;
        }
        for (int q = 1; q <= holdSpan; ++q)
            rise += (levelAt (f + q) - levelAt (f - q)) / holdSpan;
        t.hold[i] = std::sqrt (slow / (double) B) / loud + std::abs (rise);
    }
    return t;
}

// How far apart two frames are
float apart (const std::array<float, 2 * bandCount + 1>& a, const std::array<float, 2 * bandCount + 1>& b) noexcept
{
    // (eight sums side by side: the compiler runs them in vector registers)
    constexpr std::size_t lanes = 8;
    static_assert (2 * bandCount % lanes == 0);
    std::array<float, lanes> sums {};
    for (std::size_t k = 0; k < 2 * (std::size_t) bandCount; k += lanes)
        for (std::size_t l = 0; l < lanes; ++l)
        {
            const auto e = a[k + l] - b[k + l];
            sums[l] += e * e;
        }
    const auto level = a[2 * bandCount] - b[2 * bandCount];
    const auto d = level * level + ((sums[0] + sums[4]) + (sums[1] + sums[5])) + ((sums[2] + sums[6]) + (sums[3] + sums[7]));
    return std::sqrt (d / (float) bandCount);
}

// What a detour costs at each frame, read off this recording alone: less in its pauses, more in its held notes
std::vector<float> detourCosts (const Track& t)
{
    std::vector<float> out (t.level.size());
    for (std::size_t k = 0; k < out.size(); ++k)
    {
        const auto sounds = std::clamp (t.level[k] / 0.4, 0.0, 1.0);
        const auto held = heldCost * sounds * std::clamp (1.0 - t.hold[k] / 0.26, 0.0, 1.0);
        out[k] = (float) ((1.0 + held) * (sounds + (1.0 - sounds) * quietCost));
    }
    return out;
}

// Between the guide's own events (the peaks of its change) the offset runs straight: a pause or a held note has nothing
// to line up inside, so it takes the difference of the events on its two sides evenly. Before the first event and after
// the last one the offset stays.
void straightenBetweenEvents (const Track& guide, std::vector<double>& offset, const std::vector<std::size_t>& fixed)
{
    const auto n = offset.size();
    std::vector<char> event (n, 0);
    for (std::size_t k = 0; k < n; ++k)
    {
        auto top = guide.hold[k] > eventHold && guide.change[k] > eventChange;
        for (auto q = k > (std::size_t) eventPeak ? k - eventPeak : 0; top && q <= std::min (n - 1, k + eventPeak); ++q)
            top = guide.change[q] <= guide.change[k];
        for (auto q = k > (std::size_t) holdSpan ? k - holdSpan : 0; top && q <= std::min (n - 1, k + holdSpan); ++q)
            top = eventShare * guide.change[q] <= guide.change[k];
        if (top)
            for (auto q = k > (std::size_t) eventMargin ? k - eventMargin : 0; q <= std::min (n - 1, k + eventMargin); ++q)
                event[q] = 1;
    }
    for (const auto k : fixed)
        event[k] = 1;
    for (std::size_t a = 0; a < n;)
    {
        if (event[a])
        {
            ++a;
            continue;
        }
        auto b = a;
        while (b < n && ! event[b])
            ++b;
        if (a == 0 && b == n)
            return; // (no event at all)
        const auto after = offset[b < n ? b : a - 1]; // (a > 0 when b == n, see above)
        const auto before = a > 0 ? offset[a - 1] : after;
        if (a == 0 || b == n || b - a >= (std::size_t) straightLeast)
            for (auto q = a; q < b; ++q)
                offset[q] = before + (after - before) * (double) (q - a + 1) / (double) (b - a + 1);
        a = b;
    }
}
// ---- the path of one section ----
struct Section
{
    std::size_t i0, i1, j0, j1; // frames, the last ones too; the path starts at (i0, j0) and ends at (i1, j1)
};

// Adds the path's offsets (take - guide, in frames) and its visits per guide frame. False: stopped, or there is none
bool match (const Track& G, const Track& T, const Section& s, const std::vector<float>& guideCost, const std::vector<float>& takeCost, const Options& o,
            std::vector<double>& offset, std::vector<int>& visits)
{
    const auto n = s.i1 - s.i0 + 1, m = s.j1 - s.j0 + 1;
    const auto band = std::max<std::size_t> (8, (std::size_t) std::lround (o.maxShift / hopSeconds) + (n > m ? n - m : m - n));
    const auto width = 2 * band + 1;
    // Dynamic time warping inside |j - i| <= band. A step of both costs twice the frames' distance, a step of one alone
    // costs it once plus the detour's cost; starting a detour costs extra. So the take keeps its own timing wherever
    // following the guide gains nothing (held notes, noise), and a take that is already in time is left alone.
    // Three states, by the last step: both (0), the guide alone (1), the take alone (2).
    constexpr float inf = std::numeric_limits<float>::infinity();
    std::array<std::vector<float>, 3> cost;    // two rows of each
    std::array<std::vector<float>, 3> last;
    for (std::size_t z = 0; z < 3; ++z)
    {
        cost[z].assign (width, inf);
        last[z].assign (width, inf);
    }
    std::vector<std::uint8_t> from (n * width, 0); // the state before, 2 bits per state
    const auto distance = [&] (std::size_t i, std::size_t j) { return apart (G.frames[s.i0 + i], T.frames[s.j0 + j]); };
    // (column k of row i is the take's frame i + k - band)
    for (std::size_t i = 0; i < n; ++i)
    {
        if ((i & 127) == 0 && stopped (o.stop))
            return false;
        std::swap (cost, last);
        for (auto& c : cost)
            std::fill (c.begin(), c.end(), inf);
        const auto k0 = i < band ? band - i : 0;
        for (auto k = k0; k < width && i + k - band < m; ++k)
        {
            const auto j = i + k - band;
            const auto d = distance (i, j);
            if (i == 0 && j == 0)
            {
                cost[0][k] = d;
                continue;
            }
            const auto own = 0.5f * (guideCost[s.i0 + i] + takeCost[s.j0 + j]);
            const auto step = d + (float) stepCost * own, start = (float) startCost * own;
            std::uint8_t f = 0;
            if (i > 0 && j > 0)
            {
                const auto a = last[0][k], b = last[1][k], c = last[2][k];
                const auto best = std::min ({ a, b, c });
                cost[0][k] = best + 2.0f * d;
                f = (std::uint8_t) (best == a ? 0 : best == b ? 1 : 2);
            }
            if (i > 0 && k + 1 < width)
            {
                const auto a = last[0][k + 1] + start, b = last[1][k + 1];
                cost[1][k] = std::min (a, b) + step;
                f = (std::uint8_t) (f | (a <= b ? 0 : 1) << 2);
            }
            if (j > 0 && k > 0)
            {
                const auto a = cost[0][k - 1] + start, b = cost[2][k - 1];
                cost[2][k] = std::min (a, b) + step;
                f = (std::uint8_t) (f | (a <= b ? 0 : 2) << 4);
            }
            from[i * width + k] = f;
        }
    }
    // the path back from the end; per guide frame the mean offset (take - guide, in frames) of the cells it visits
    auto i = n - 1, j = m - 1;
    const auto end = j + band - i;
    if (end >= width)
        return false;
    const auto best = std::min ({ cost[0][end], cost[1][end], cost[2][end] });
    if (! std::isfinite (best))
        return false;
    auto state = best == cost[0][end] ? 0 : best == cost[1][end] ? 1 : 2;
    for (;;)
    {
        offset[s.i0 + i] += (double) (s.j0 + j) - (double) (s.i0 + i);
        ++visits[s.i0 + i];
        if (i == 0 && j == 0)
            break;
        const auto was = state;
        state = from[i * width + (j + band - i)] >> (2 * was) & 3;
        if (was != 2)
            --i;
        if (was != 1)
            --j;
    }
    return true;
}

// ---- sync points ----
// Those that can hold: inside both signals, in order, and reachable from the one before within the speed limit
std::vector<std::pair<double, double>> usable (const Options& o, double guideSeconds, double takeSeconds)
{
    auto points = o.fixed;
    std::sort (points.begin(), points.end());
    std::vector<std::pair<double, double>> out;
    for (const auto& p : points)
    {
        if (! (p.first > 0.0 && p.second > 0.0 && p.first < guideSeconds && p.second < takeSeconds))
            continue;
        if (! out.empty())
        {
            const auto dg = p.first - out.back().first, dt = p.second - out.back().second;
            if (dg < 2.0 * hopSeconds || dt < dg / o.maxRate - 1.0e-9 || dt > dg * o.maxRate + 1.0e-9)
                continue;
        }
        out.push_back (p);
    }
    return out;
}

// The offset (seconds) nearest to `off` at the guide's second g from which the sync points are reached within the speed limit
double towardsFixed (double off, double g, const std::vector<std::pair<double, double>>& fixed, double maxRate)
{
    const auto up = maxRate - 1.0, down = 1.0 - 1.0 / maxRate;
    const auto after = std::upper_bound (fixed.begin(), fixed.end(), g, [] (double v, const std::pair<double, double>& p) { return v < p.first; });
    if (after != fixed.begin())
    {
        const auto& p = *(after - 1);
        off = std::clamp (off, p.second - p.first - (g - p.first) * down, p.second - p.first + (g - p.first) * up);
    }
    if (after != fixed.end())
        off = std::clamp (off, after->second - after->first - (after->first - g) * up, after->second - after->first + (after->first - g) * down);
    return off;
}

// The speed limit, from both sides, so a large move is centred on its place and not late (the mean of two offsets inside
// the limit is inside it too). `step`: from one value to the next, in the offsets' unit
std::vector<double> withinRate (const std::vector<double>& offset, double step, double maxRate)
{
    const auto slowest = (1.0 / maxRate - 1.0) * step, fastest = (maxRate - 1.0) * step;
    auto ahead = offset, back = offset;
    for (std::size_t k = 1; k < offset.size(); ++k)
        ahead[k] = std::clamp (offset[k], ahead[k - 1] + slowest, ahead[k - 1] + fastest);
    for (auto k = offset.size() - 1; k-- > 0;)
        back[k] = std::clamp (offset[k], back[k + 1] - fastest, back[k + 1] - slowest);
    for (std::size_t k = 0; k < offset.size(); ++k)
        ahead[k] = 0.5 * (ahead[k] + back[k]);
    return ahead;
}

// The point nearest to each sync point becomes that point
void exactAtFixed (Map& map)
{
    for (const auto& f : map.fixed)
    {
        const auto at = (std::size_t) std::clamp (std::lround ((f.first - map.points.front().first) / hopSeconds), 0L, (long) map.points.size() - 1);
        map.points[at] = f;
    }
}
} // namespace

double Map::takeAt (double g) const noexcept
{
    if (points.empty())
        return g;
    if (points.size() == 1 || g <= points.front().first)
        return points.front().second + (g - points.front().first);
    if (g >= points.back().first)
        return points.back().second + (g - points.back().first);
    const auto it = std::upper_bound (points.begin(), points.end(), g, [] (double v, const std::pair<double, double>& p) { return v < p.first; });
    const auto& b = *it;
    const auto& a = *(it - 1);
    const auto span = b.first - a.first;
    return span > 0.0 ? a.second + (b.second - a.second) * (g - a.first) / span : a.second;
}

Map align (const std::vector<float>& guide, const std::vector<float>& take, double sr, const Options& o)
{
    Map map;
    const auto hop = (std::size_t) std::max (1L, std::lround (hopSeconds * sr));
    if (guide.size() < 2 * hop || take.size() < 2 * hop)
        return map;
    return align (analyse (guide, sr, o.stop), analyse (take, sr, o.stop), o);
}

std::shared_ptr<const Track> analysed (const std::vector<float>& signal, double sr, const std::atomic<bool>* stop)
{
    if (signal.size() < 2 * (std::size_t) std::max (1L, std::lround (hopSeconds * sr)))
        return nullptr;
    auto t = std::make_shared<Track> (analyse (signal, sr, stop));
    return stopped (stop) ? nullptr : t;
}

Map align (const Track& G, const Track& T, const Options& o)
{
    Map map;
    if (stopped (o.stop) || G.frames.empty() || T.frames.empty())
        return map;
    const auto n = G.frames.size(), m = T.frames.size();
    const auto guideCost = detourCosts (G), takeCost = detourCosts (T);
    const auto points = usable (o, (double) (n - 2 * G.pad) * hopSeconds, (double) (m - 2 * T.pad) * hopSeconds);
    std::vector<std::size_t> pins; // guide frames
    // the take's offset per guide frame, from the start to the first point, from there to the next, and to the end
    const auto offsets = [&] (const std::vector<std::pair<double, double>>& through) {
        std::vector<double> offset (n, 0.0);
        std::vector<int> visits (n, 0);
        auto i0 = std::size_t { 0 }, j0 = std::size_t { 0 };
        for (const auto& p : through)
        {
            const auto i1 = G.pad + (std::size_t) std::lround (p.first / hopSeconds), j1 = T.pad + (std::size_t) std::lround (p.second / hopSeconds);
            if (i1 <= i0 || j1 <= j0 || i1 >= n - 1 || j1 >= m - 1)
                continue;
            if (! match (G, T, { i0, i1, j0, j1 }, guideCost, takeCost, o, offset, visits))
                return std::vector<double> {};
            map.fixed.push_back (p);
            pins.push_back (i1);
            i0 = i1;
            j0 = j1;
        }
        if (! match (G, T, { i0, n - 1, j0, m - 1 }, guideCost, takeCost, o, offset, visits))
            return std::vector<double> {};
        for (std::size_t k = 0; k < n; ++k)
            offset[k] /= std::max (1, visits[k]);
        for (std::size_t q = 0; q < pins.size(); ++q)
            offset[pins[q]] = (map.fixed[q].second - map.fixed[q].first) / hopSeconds;
        straightenBetweenEvents (G, offset, pins);
        return offset;
    };
    auto offset = offsets ({});
    if (offset.empty())
        return {};
    if (! points.empty())
    {
        // A sync point works outwards until the words lie where they lay without it; from there on nothing changes. (Where the
        // take has words of its own any path is a guess, and a point seconds away could tip it.)
        const auto through = offsets (points);
        if (through.empty())
            return {};
        std::vector<char> near (n, 0);
        constexpr int agree = 5; // frames in a row
        for (const auto pin : pins)
            for (const auto step : { -1L, 1L })
                for (auto k = (long) pin, same = 0L; k >= 0 && k < (long) n && same < agree; k += step)
                {
                    near[(std::size_t) k] = 1;
                    same = std::abs (through[(std::size_t) k] - offset[(std::size_t) k]) <= 1.0 ? same + 1 : 0;
                }
        for (std::size_t k = 0; k < n; ++k)
            if (near[k])
                offset[k] = through[k];
    }
    // smoothed, weighted by the guide's own loudness (the words count, not the pauses)
    const auto r = std::max<std::size_t> (1, (std::size_t) std::lround (o.smoothing / hopSeconds));
    std::vector<double> smooth (n);
    for (std::size_t k = 0; k < n; ++k)
    {
        double s = 0.0, w = 0.0;
        for (auto q = k > r ? k - r : 0; q <= std::min (n - 1, k + r); ++q)
        {
            const auto weight = 0.02 + G.level[q] * G.level[q];
            s += offset[q] * weight;
            w += weight;
        }
        smooth[k] = s / w;
    }
    if (! map.fixed.empty())
        for (std::size_t k = 0; k < n; ++k)
            smooth[k] = towardsFixed (smooth[k] * hopSeconds, ((double) k - (double) G.pad) * hopSeconds, map.fixed, o.maxRate) / hopSeconds;
    const auto even = withinRate (smooth, 1.0, o.maxRate);
    const auto strength = std::clamp (o.strength, 0.0, 1.0);
    map.points.reserve (n - 2 * G.pad);
    for (auto k = G.pad; k < n - G.pad; ++k)
    {
        const auto g = (double) (k - G.pad) * hopSeconds;
        const auto off = even[k] * strength;
        map.points.emplace_back (g, g + off * hopSeconds);
        const auto at = std::lround ((double) k + off);
        map.loud.push_back (at >= 0 && at < (long) m ? (float) std::clamp (T.level[(std::size_t) at], 0.0, 1.0) : 0.0f);
    }
    exactAtFixed (map);
    return map;
}

double furtherOff (const Track& G, const Track& T, double within, double most, const std::atomic<bool>* stop)
{
    const auto n = (long) G.frames.size(), m = (long) T.frames.size();
    const auto reach = std::lround (most / hopSeconds), inner = std::lround (within / hopSeconds);
    auto inside = std::numeric_limits<double>::max(), outside = inside;
    long best = 0;
    for (auto lag = -reach; lag <= reach; lag += 2)
    {
        if (stopped (stop))
            return 0.0;
        // the mean distance where either sounds (every other frame will do)
        double sum = 0.0, count = 0.0;
        for (auto i = std::max (0L, -lag); i < std::min (n, m - lag); i += 2)
            if (G.level[(std::size_t) i] > soundLevel || T.level[(std::size_t) (i + lag)] > soundLevel)
            {
                sum += apart (G.frames[(std::size_t) i], T.frames[(std::size_t) (i + lag)]);
                count += 1.0;
            }
        if (count < 25.0)
            continue;
        const auto mean = sum / count;
        if (std::abs (lag) <= inner)
            inside = std::min (inside, mean);
        else if (mean < outside)
        {
            outside = mean;
            best = lag;
        }
    }
    return outside < clearlyBetter * inside ? (double) best * hopSeconds : 0.0;
}

double lateness (const Map& map)
{
    std::vector<std::pair<double, double>> offsets; // (offset, weight)
    double all = 0.0;
    for (std::size_t k = 0; k < map.points.size(); ++k)
    {
        const auto l = k < map.loud.size() ? (double) map.loud[k] : 1.0;
        if (const auto w = l * l; w > 0.0)
        {
            offsets.emplace_back (map.points[k].second - map.points[k].first, w);
            all += w;
        }
    }
    std::sort (offsets.begin(), offsets.end());
    double sum = 0.0;
    for (const auto& [offset, w] : offsets)
        if (sum += w; sum >= 0.5 * all)
            return offset;
    return 0.0;
}

Map shaped (const Map& map, const Shape& shape)
{
    auto out = map;
    const auto late = lateness (map), share = std::clamp (shape.tightness, 0.0, 1.0);
    const auto up = std::max (1.0, shape.maxRate) - 1.0, down = 1.0 - 1.0 / std::max (1.0, shape.maxRate);
    const auto& fixed = map.fixed;
    auto next = fixed.begin(); // (the first sync point at or after g)
    for (auto& [g, t] : out.points)
    {
        while (next != fixed.end() && next->first < g)
            ++next;
        const auto before = next != fixed.begin() ? next[-1] : std::pair { g - syncReach, g - syncReach };
        const auto after = next != fixed.end() ? *next : std::pair { g + syncReach, g + syncReach };
        const auto near = fixed.empty() ? 0.0 : std::max (0.0, 1.0 - std::min (g - before.first, after.first - g) / syncReach);
        const auto offBefore = before.second - before.first, offAfter = after.second - after.first;
        auto off = late + (t - g - late) * (share + (1.0 - share) * near);
        if (shape.most > 0.0)
            off = std::clamp (off, std::min (offBefore, offAfter) - shape.most, std::max (offBefore, offAfter) + shape.most);
        // a kept range has offset 0; beside it the offset grows no faster than the speed limit allows
        for (const auto& [a, b] : shape.keep)
        {
            const auto past = std::max (0.0, g - b), ahead = std::max (0.0, a - g);
            off = std::clamp (off, -(past * down + ahead * up), past * up + ahead * down);
        }
        t = g + off;
    }
    if (! fixed.empty() && ! out.points.empty())
    {
        std::vector<double> offset;
        for (const auto& [g, t] : out.points)
            offset.push_back (towardsFixed (t - g, g, fixed, std::max (1.0, shape.maxRate)));
        offset = withinRate (offset, hopSeconds, std::max (1.0, shape.maxRate));
        for (std::size_t k = 0; k < offset.size(); ++k)
            out.points[k].second = out.points[k].first + offset[k];
        exactAtFixed (out);
    }
    return out;
}

Map simplified (const Map& map, double tolerance)
{
    const auto& p = map.points;
    if (p.size() < 3)
        return map;
    std::vector<char> keep (p.size(), 0);
    keep.front() = keep.back() = 1;
    std::vector<std::pair<std::size_t, std::size_t>> spans;
    auto from = std::size_t { 0 };
    for (std::size_t k = 1; k + 1 < p.size() && ! map.fixed.empty(); ++k)
        if (std::binary_search (map.fixed.begin(), map.fixed.end(), p[k])) // (a sync point stays, exactly)
        {
            keep[k] = 1;
            spans.emplace_back (from, k);
            from = k;
        }
    spans.emplace_back (from, p.size() - 1);
    while (! spans.empty())
    {
        const auto [a, b] = spans.back();
        spans.pop_back();
        double worst = tolerance;
        std::size_t at = 0;
        for (auto k = a + 1; k < b; ++k)
        {
            const auto line = p[a].second + (p[b].second - p[a].second) * (p[k].first - p[a].first) / (p[b].first - p[a].first);
            if (const auto e = std::abs (p[k].second - line); e > worst)
            {
                worst = e;
                at = k;
            }
        }
        if (at == 0)
            continue;
        keep[at] = 1;
        spans.emplace_back (a, at);
        spans.emplace_back (at, b);
    }
    Map out;
    out.fixed = map.fixed;
    for (std::size_t k = 0; k < p.size(); ++k)
        if (keep[k])
            out.points.push_back (p[k]);
    return out;
}

std::vector<float> warp (const std::vector<float>& take, double sr, const Map& map, std::size_t outLength)
{
    std::vector<float> out (outLength, 0.0f);
    if (take.empty() || outLength == 0)
        return out;
    const auto line = simplified (map, 0.001);
    // one offset throughout: the take itself, moved by whole samples (nothing is stretched, so nothing changes)
    const auto offsetAt = [&] (std::size_t k) { return line.points[k].second - line.points[k].first; };
    if (line.empty() || (line.points.size() == 2 && std::abs (offsetAt (0) - offsetAt (1)) < 0.001))
    {
        const auto shift = line.empty() ? 0LL : std::llround (0.5 * (offsetAt (0) + offsetAt (1)) * sr);
        for (std::size_t k = 0; k < outLength; ++k)
            if (const auto s = (long long) k + shift; s >= 0 && s < (long long) take.size())
                out[k] = take[(std::size_t) s];
        return out;
    }
    // Vocal / mono (Signalsmith Stretch with the attacks put back unstretched). Silence goes around the take so that its
    // ends fall outside the guide; `lead` = the source seconds played before the guide's zero.
    const auto seconds = (double) outLength / sr, first = map.takeAt (0.0);
    const auto pad = std::max (0.0, -first) + 0.5, tail = std::max (0.0, map.takeAt (seconds) - (double) take.size() / sr) + 0.5;
    const auto padFrames = (std::size_t) std::lround (pad * sr), tailFrames = (std::size_t) std::lround (tail * sr);
    SampleData source;
    source.sampleRate = sr;
    source.left.assign (padFrames + take.size() + tailFrames, 0.0f);
    std::copy (take.begin(), take.end(), source.left.begin() + (std::ptrdiff_t) padFrames);
    const auto lead = first * sr + (double) padFrames;
    StretchMap stretch { { 0.0, 0.0 } };
    const auto add = [&] (double g) {
        const auto s = map.takeAt (g) * sr + (double) padFrames, t = g * sr + lead;
        if (s > stretch.back().first + 1.0 && t > stretch.back().second + 1.0)
            stretch.emplace_back (s, t);
    };
    add (0.0);
    for (const auto& p : line.points)
        if (p.first > 0.0 && p.first < seconds)
            add (p.first);
    add (seconds);
    const auto frames = (double) source.left.size();
    stretch.emplace_back (frames, stretch.back().second + frames - stretch.back().first);
    const auto rendered = timeStretchMapped (source, stretch, StretchMethod::mono);
    if (rendered == nullptr)
        return out;
    const auto skip = std::llround (lead);
    for (std::size_t k = 0; k < outLength; ++k)
        if (const auto s = (long long) k + skip; s >= 0 && s < (long long) rendered->left.size())
            out[k] = rendered->left[(std::size_t) s];
    return out;
}
} // namespace lynx::align
