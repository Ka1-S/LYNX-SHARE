#include "core/TempoDetect.h"

#include "core/AudioFeatures.h"
#include "core/ClipOps.h"
#include "core/Instruments.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <numeric>
#include <utility>

namespace lynx::tempodetect
{
std::vector<float> onsetCurve (const float* left, const float* right, std::size_t frames, double sampleRate, double hopSeconds)
{
    std::vector<float> curve;
    if (left == nullptr || frames == 0 || sampleRate <= 0.0)
        return curve;

    const auto hop = std::max<std::size_t> (16, (std::size_t) std::llround (hopSeconds * sampleRate));
    const auto hops = frames / hop;
    if (hops < 2)
        return curve;

    // three bands from two one-pole low-passes (~150 Hz and ~2 kHz): kick, body, hats
    const auto coefficient = [sampleRate] (double hz) { return (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * hz / sampleRate)); };
    const auto aLow = coefficient (150.0), aMid = coefficient (2000.0);
    float low = 0.0f, mid = 0.0f;
    std::vector<float> previous (3, 0.0f);
    curve.reserve (hops);

    for (std::size_t h = 0; h < hops; ++h)
    {
        double e[3] = { 0.0, 0.0, 0.0 };
        for (std::size_t i = h * hop, end = i + hop; i < end; ++i)
        {
            const auto x = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
            low += aLow * (x - low);
            mid += aMid * (x - mid);
            const float bands[3] = { low, mid - low, x - mid };
            for (int b = 0; b < 3; ++b)
                e[b] += (double) bands[b] * bands[b];
        }

        auto flux = 0.0f;
        for (int b = 0; b < 3; ++b)
        {
            const auto level = (float) std::log (1.0e-10 + e[b] / (double) hop);
            if (h > 0)
                flux += std::max (0.0f, level - previous[(std::size_t) b]);
            previous[(std::size_t) b] = level;
        }
        curve.push_back (flux);
    }

    // remove the local mean (~0.4 s) so sustained parts do not count as pulses
    const auto half = std::max<std::size_t> (1, (std::size_t) std::llround (0.2 / hopSeconds));
    std::vector<double> prefix (curve.size() + 1, 0.0);
    for (std::size_t i = 0; i < curve.size(); ++i)
        prefix[i + 1] = prefix[i] + curve[i];
    std::vector<float> out (curve.size());
    for (std::size_t i = 0; i < curve.size(); ++i)
    {
        const auto a = i > half ? i - half : 0, b = std::min (curve.size(), i + half + 1);
        const auto mean = (prefix[b] - prefix[a]) / (double) (b - a);
        out[i] = std::max (0.0f, curve[i] - (float) mean);
    }

    // a short triangular blur (~±15 ms): pulses a fraction of a hop apart still correlate, so the period can be
    // read between whole hops
    const auto radius = std::max<int> (1, (int) std::lround (0.015 / hopSeconds));
    std::vector<float> smooth (out.size(), 0.0f);
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        double sum = 0.0, weights = 0.0;
        for (int k = -radius; k <= radius; ++k)
        {
            const auto j = (long long) i + k;
            if (j < 0 || j >= (long long) out.size())
                continue;
            const auto w = (double) (radius + 1 - std::abs (k));
            sum += w * out[(std::size_t) j];
            weights += w;
        }
        smooth[i] = (float) (sum / weights);
    }
    return smooth;
}

namespace
{
// an onset curve with its local mean (±0.4 s) taken out, half-wave rectified and scaled to an RMS of 1
std::vector<double> prepared (const std::vector<float>& c, double hopSeconds)
{
    const auto n = c.size();
    std::vector<double> out (n, 0.0);
    if (n == 0)
        return out;
    const auto k = std::max<std::size_t> (1, (std::size_t) std::llround (0.4 / hopSeconds));
    std::vector<double> prefix (n + 1, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        prefix[i + 1] = prefix[i] + c[i];
    double energy = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto a = i >= k ? i - k : 0, b = std::min (n, i + k + 1);
        const auto mean = (prefix[b] - prefix[a]) / (double) (2 * k + 1); // (zeros beyond the ends)
        out[i] = std::max (0.0, (double) c[i] - mean);
        energy += out[i] * out[i];
    }
    const auto rms = std::sqrt (energy / (double) n) + 1.0e-12;
    for (auto& v : out)
        v /= rms;
    return out;
}

// autocorrelation per lag 0..maxLag, normalised by the overlap
std::vector<double> autocorrelation (const std::vector<double>& x, std::size_t maxLag)
{
    std::vector<double> r (maxLag + 1, 0.0);
    const auto n = x.size();
    for (std::size_t lag = 0; lag <= maxLag && lag < n; ++lag)
    {
        double sum = 0.0;
        for (std::size_t i = lag; i < n; ++i)
            sum += x[i] * x[i - lag];
        r[lag] = sum / (double) (n - lag);
    }
    return r;
}

double at (const std::vector<double>& r, double lag)
{
    if (lag < 0.0)
        return 0.0;
    const auto i = (std::size_t) lag;
    if (i + 1 >= r.size())
        return 0.0;
    const auto f = lag - (double) i;
    return r[i] * (1.0 - f) + r[i + 1] * f;
}

// a comb over the period's first four multiples, weights 1/k (Davies & Plumbley 2007)
double comb (const std::vector<double>& r, double period)
{
    double s = 0.0;
    for (int k = 1; k <= 4; ++k)
        s += at (r, period * k) / (double) k;
    return s;
}

// the mean of the curve at positions start, start + step, ... (linear interpolation)
double meanAt (const std::vector<double>& x, double start, double step)
{
    double sum = 0.0;
    int count = 0;
    for (auto p = start; p < (double) x.size() - 1.0; p += step)
    {
        const auto i = (std::size_t) p;
        const auto f = p - (double) i;
        sum += x[i] * (1.0 - f) + x[i + 1] * f;
        ++count;
    }
    return count > 0 ? sum / count : 0.0;
}

// The candidate scorer's weights: a conditional logit over each file's candidates, fitted on 100 GiantSteps tempo
// previews kept apart from the audit's 150 (round 190xh, tools in /mnt/e/lynx-work/smart035_190xh/tools: fitlogit.py).
// The tempo preference is a fixed log-normal around 120 BPM (its width fitted: σ ≈ 0.36 octave).
struct Weights
{
    double logFull = 1.4349, logLow = 0.6394, logHigh = 1.9853, full1 = -3.5193, low1 = 1.4682, half = 4.3314, low2 = -0.3093,
           lowHalf = -6.7389, lowThird = 4.6471, backbeat = 0.3725, octave2 = -3.9477;
};
constexpr double priorCentre = 120.0;
} // namespace

Result detect (const float* left, const float* right, std::size_t frames, double sampleRate, const Options& options)
{
    Result result;
    if (left == nullptr || sampleRate <= 0.0 || frames < (std::size_t) (2.0 * sampleRate))
        return result;
    // at most two minutes are read (enough for a steady tempo; a long file stays quick)
    const auto analysed = std::min (frames, (std::size_t) (120.0 * sampleRate));
    const features::Mono mono { left, right, analysed, sampleRate };

    // three onset curves at 100 per second: the whole band, the bass (kick) and the highs (snare, hats)
    features::FluxOptions full;
    full.framesPerSecond = 100.0;
    full.whiten = false;
    full.windowSeconds = 0.046;
    auto low = full;
    low.windowSeconds = 0.093;
    low.minHz = 30.0;
    low.maxHz = 200.0;
    low.maxFilterBands = 1;
    low.lagFrames = 1;
    auto high = full;
    high.minHz = 2000.0;
    const auto fFull = features::flux (mono, full, options.cancelled);
    const auto fLow = features::flux (mono, low, options.cancelled);
    const auto fHigh = features::flux (mono, high, options.cancelled);
    if (options.cancelled && options.cancelled())
        return result;
    const auto hop = fFull.hopSeconds;
    const auto x = prepared (fFull.curve, hop), xl = prepared (fLow.curve, hop), xh = prepared (fHigh.curve, hop);
    const auto n = std::min ({ x.size(), xl.size(), xh.size() });
    const auto minBpm = std::clamp (options.minBpm, 20.0, 400.0);
    const auto maxBpm = std::clamp (options.maxBpm, minBpm + 1.0, 800.0);
    const auto lo = std::min (50.0, minBpm), hi = std::max (220.0, maxBpm);
    const auto maxLag = (std::size_t) (4.0 * 60.0 / (std::min (40.0, lo) * hop)) + 4;
    if (n < maxLag / 2 + 8 || hop <= 0.0)
        return result;
    const auto r = autocorrelation (x, maxLag), rl = autocorrelation (xl, maxLag), rh = autocorrelation (xh, maxLag);
    if (r[0] <= 1.0e-9)
        return result;

    // 1. the comb over a log grid of tempos; its strongest local maxima are the candidates' seeds
    constexpr int grid = 600;
    std::vector<double> tempos (grid), scores (grid);
    double top = 0.0, inRangeTop = 0.0, inRangeSum = 0.0;
    int inRangeCount = 0;
    for (int i = 0; i < grid; ++i)
    {
        tempos[(std::size_t) i] = lo * std::pow (hi / lo, (double) i / (grid - 1));
        scores[(std::size_t) i] = comb (r, 60.0 / (tempos[(std::size_t) i] * hop));
        top = std::max (top, scores[(std::size_t) i]);
        if (tempos[(std::size_t) i] >= minBpm && tempos[(std::size_t) i] <= maxBpm)
        {
            inRangeTop = std::max (inRangeTop, scores[(std::size_t) i]);
            inRangeSum += scores[(std::size_t) i];
            ++inRangeCount;
        }
    }
    if (top <= 0.0)
        return result;
    // (the pulse's clarity, as before round 190xh: how much the best period in the range stands out of the comb)
    result.confidence = inRangeTop > 0.0 ? std::clamp ((inRangeTop - inRangeSum / std::max (1, inRangeCount)) / inRangeTop, 0.0, 1.0) : 0.0;
    std::vector<int> seeds;
    for (int i = 1; i + 1 < grid; ++i)
        if (scores[(std::size_t) i] >= scores[(std::size_t) i - 1] && scores[(std::size_t) i] >= scores[(std::size_t) i + 1])
            seeds.push_back (i);
    std::stable_sort (seeds.begin(), seeds.end(), [&] (int a, int b) { return scores[(std::size_t) a] > scores[(std::size_t) b]; });
    if (seeds.size() > 5)
        seeds.resize (5);
    std::vector<double> candidates;
    for (const auto i : seeds)
        for (const auto m : { 1.0, 2.0, 0.5, 1.5, 2.0 / 3.0, 3.0, 1.0 / 3.0, 4.0 / 3.0, 0.75 })
        {
            const auto t = std::round (tempos[(std::size_t) i] * m * 100.0) / 100.0;
            if (t >= lo && t <= hi && std::find (candidates.begin(), candidates.end(), t) == candidates.end())
                candidates.push_back (t);
        }
    if (candidates.empty())
        return result;

    // 2. each candidate's score: the curves' agreement with it and the preference for 120 BPM
    const Weights w;
    const auto lg = [] (double v) { return std::log (std::max (v, 1.0e-4)); };
    const auto r0 = r[0] + 1.0e-9, rl0 = rl[0] + 1.0e-9, rh0 = rh[0] + 1.0e-9;
    std::vector<double> value (candidates.size());
    for (std::size_t c = 0; c < candidates.size(); ++c)
    {
        const auto t = candidates[c];
        const auto p = 60.0 / (t * hop);
        // a backbeat: the kicks' strongest two-beat pulse, and the whole band between its beats against on them
        double bestKick = -1.0, phase = 0.0;
        for (int k = 0; k < (int) (2.0 * p); ++k)
            if (const auto v = meanAt (xl, k, 2.0 * p); v > bestKick)
                bestKick = v, phase = k;
        const auto backbeat = std::log ((meanAt (x, phase + p, 2.0 * p) + 1.0e-3) / (meanAt (x, phase, 2.0 * p) + 1.0e-3));
        const auto octaves = std::log2 (t / priorCentre);
        value[c] = w.logFull * lg (comb (r, p) / (top + 1.0e-9)) + w.logLow * lg (comb (rl, p) / rl0) + w.logHigh * lg (comb (rh, p) / rh0)
                   + w.full1 * at (r, p) / r0 + w.low1 * at (rl, p) / rl0 + w.half * at (r, p * 0.5) / r0 + w.low2 * at (rl, p * 2.0) / rl0
                   + w.lowHalf * at (rl, p * 0.5) / rl0 + w.lowThird * at (rl, p * 1.5) / rl0 + w.backbeat * backbeat + w.octave2 * octaves * octaves;
    }
    // 3. the best candidate; outside the range asked for, its octave in the range (the same pulse, counted twice as fast
    //    or half as fast: 75 BPM with off-beat hats is 150 in 90-180); a range narrower than an octave that misses it:
    //    the best candidate in the range, else the best one folded towards it
    const auto inRange = [&] (double t) { return t >= minBpm * 0.995 && t <= maxBpm * 1.005; };
    auto best = (std::size_t) (std::max_element (value.begin(), value.end()) - value.begin());
    double bpm = candidates[best];
    if (! inRange (bpm))
    {
        auto folded = bpm;
        while (folded < minBpm * 0.995)
            folded *= 2.0;
        while (folded > maxBpm * 1.005)
            folded *= 0.5;
        if (inRange (folded))
            bpm = folded;
        else
        {
            std::size_t inside = candidates.size();
            for (std::size_t c = 0; c < candidates.size(); ++c)
                if (inRange (candidates[c]) && (inside == candidates.size() || value[c] > value[inside]))
                    inside = c;
            if (inside < candidates.size())
                best = inside, bpm = candidates[inside];
            else
                bpm = folded < minBpm ? folded * 2.0 : folded;
        }
    }
    // how sure: the candidates' softmax share of this tempo (within 4 %)
    {
        const auto peak = *std::max_element (value.begin(), value.end());
        double all = 0.0, mine = 0.0;
        for (std::size_t c = 0; c < candidates.size(); ++c)
        {
            const auto e = std::exp (value[c] - peak);
            all += e;
            if (std::abs (candidates[c] / bpm - 1.0) <= 0.04)
                mine += e;
        }
        result.certainty = all > 0.0 ? mine / all : 0.0;
    }

    // 4. the fine tempo: the curve's correlation with itself over up to 16 periods, within ±0.8 %
    {
        const auto direct = [&x, n] (double lag) {
            const auto whole = (std::size_t) lag;
            const auto f = lag - (double) whole;
            if (whole + 2 >= n)
                return 0.0;
            double sum = 0.0;
            for (std::size_t i = whole + 1; i < n; ++i)
                sum += x[i] * (x[i - whole] * (1.0 - f) + x[i - whole - 1] * f);
            return sum / (double) (n - whole);
        };
        const auto periods = std::clamp ((int) ((double) n * 0.5 / (60.0 / (bpm * hop))), 1, 16);
        const auto fine = [&] (double b) {
            const auto p = 60.0 / (b * hop);
            double s = 0.0;
            for (int k = 1; k <= periods; ++k)
                s += direct (p * k);
            return s;
        };
        auto bestFine = fine (bpm);
        const auto centre = bpm;
        for (int step = -40; step <= 40; ++step)
        {
            const auto b = centre * (1.0 + 0.0002 * step);
            if (const auto s = fine (b); s > bestFine)
            {
                bestFine = s;
                bpm = b;
            }
        }
    }
    result.bpm = bpm;

    const auto seconds = (double) frames / sampleRate;
    if (options.snapToLength)
    {
        // a loop of whole beats: the length gives the exact tempo
        const auto beats = seconds * bpm / 60.0;
        const auto whole = std::round (beats);
        if (whole >= 4.0)
        {
            const auto exact = whole * 60.0 / seconds;
            if (std::abs (exact - bpm) / bpm < 0.002 && exact >= minBpm - 0.5 && exact <= maxBpm + 0.5)
                result.bpm = exact;
        }
    }
    if (options.wholeBpm)
        result.bpm = std::round (result.bpm);
    result.beats = seconds * result.bpm / 60.0;
    return result;
}

// the detector before round 190xh (one band-energy curve, a comb with a mild preference for the middle of the range):
// kept for the comparisons in the tests and the accuracy tools
Result detectLegacy (const float* left, const float* right, std::size_t frames, double sampleRate, const Options& options)
{
    Result result;
    if (sampleRate <= 0.0 || frames < (std::size_t) (2.0 * sampleRate))
        return result;
    // the hop in whole frames (as onsetCurve rounds it): its exact length in seconds keeps the tempo unbiased
    const auto hopFrames = std::max<long long> (16, std::llround (0.005 * sampleRate));
    const auto hopSeconds = (double) hopFrames / sampleRate;

    // at most two minutes are read (enough for a steady tempo; a long file stays quick)
    const auto analysed = std::min (frames, (std::size_t) (120.0 * sampleRate));
    const auto curve = onsetCurve (left, right, analysed, sampleRate, hopSeconds);
    const auto n = curve.size();
    const auto minBpm = std::clamp (options.minBpm, 20.0, 400.0);
    const auto maxBpm = std::clamp (options.maxBpm, minBpm + 1.0, 800.0);
    constexpr int harmonics = 4;
    const auto maxLag = (std::size_t) std::ceil (harmonics * 60.0 / (minBpm * hopSeconds)) + 2;
    if (n < maxLag + 8)
        return result;

    const auto energy = std::inner_product (curve.begin(), curve.end(), curve.begin(), 0.0);
    if (energy <= 1.0e-9)
        return result;

    // autocorrelation per lag, normalised by the overlap
    std::vector<double> r (maxLag + 1, 0.0);
    for (std::size_t lag = 1; lag <= maxLag; ++lag)
    {
        double sum = 0.0;
        for (std::size_t i = lag; i < n; ++i)
            sum += (double) curve[i] * curve[i - lag];
        r[lag] = sum / (double) (n - lag);
    }
    const auto at = [&r] (double lag) {
        const auto i = (std::size_t) lag;
        if (i + 1 >= r.size())
            return 0.0;
        const auto f = lag - (double) i;
        return r[i] * (1.0 - f) + r[i + 1] * f;
    };

    // a comb over the period and its multiples, with a mild preference for the middle of the range (geometric)
    const auto middle = std::sqrt (minBpm * maxBpm);
    auto score = [&] (double bpm) {
        const auto period = 60.0 / (bpm * hopSeconds);
        double s = 0.0;
        for (int k = 1; k <= harmonics; ++k)
            s += at (period * k) / (double) k;
        const auto octaves = std::log2 (bpm / middle);
        return s * std::exp (-0.5 * octaves * octaves / (1.2 * 1.2));
    };

    auto best = minBpm, bestScore = -1.0, total = 0.0;
    int count = 0;
    for (auto bpm = minBpm; bpm <= maxBpm + 1.0e-9; bpm += 0.05)
    {
        const auto s = score (bpm);
        total += s;
        ++count;
        if (s > bestScore)
        {
            bestScore = s;
            best = bpm;
        }
    }
    // refine the period on many beats (fractional-lag correlation of the curve itself, up to 16 periods):
    // a long lag reads the tempo far more precisely than one period
    const auto direct = [&curve, n] (double lag) {
        const auto whole = (std::size_t) lag;
        const auto f = (float) (lag - (double) whole);
        if (whole + 2 >= n)
            return 0.0;
        double sum = 0.0;
        for (std::size_t i = whole + 1; i < n; ++i)
            sum += (double) curve[i] * (curve[i - whole] * (1.0f - f) + curve[i - whole - 1] * f);
        return sum / (double) (n - whole);
    };
    {
        const auto period = 60.0 / (best * hopSeconds);
        const auto periods = std::clamp ((int) ((double) n * 0.5 / period), 1, 16);
        auto fine = [&] (double bpm) {
            const auto p = 60.0 / (bpm * hopSeconds);
            double s = 0.0;
            for (int k = 1; k <= periods; ++k)
                s += direct (p * k);
            return s;
        };
        auto bestFine = fine (best);
        const auto centre = best;
        for (int step = -40; step <= 40; ++step)
        {
            const auto bpm = centre * (1.0 + 0.0002 * step);
            if (const auto s = fine (bpm); s > bestFine)
            {
                bestFine = s;
                best = bpm;
            }
        }
    }

    const auto mean = total / std::max (1, count);
    if (bestScore <= 0.0)
        return result;
    result.confidence = std::clamp ((bestScore - mean) / bestScore, 0.0, 1.0);
    result.bpm = best;

    const auto seconds = (double) frames / sampleRate;
    if (options.snapToLength)
    {
        // a loop of whole beats: the length gives the exact tempo
        const auto beats = seconds * best / 60.0;
        const auto whole = std::round (beats);
        if (whole >= 4.0)
        {
            const auto exact = whole * 60.0 / seconds;
            if (std::abs (exact - best) / best < 0.002 && exact >= minBpm - 0.5 && exact <= maxBpm + 0.5)
                result.bpm = exact;
        }
    }
    if (options.wholeBpm)
        result.bpm = std::round (result.bpm);
    result.beats = seconds * result.bpm / 60.0;
    return result;
}

float fitBeatsOf (const SampleData* sample, double bpm)
{
    if (sample == nullptr || sample->frames() == 0 || ! (sample->sampleRate > 0.0))
        return 0.0f;
    const auto seconds = (double) sample->frames() / sample->sampleRate;
    double found = 0.0;
    if (sample->acidBeats <= 0.0f && seconds <= 120.0)
    {
        // round 190kx: the last few samples' tempos are kept (the clip menu asks twice: FL's Fit to tempo submenu and
        // the LYNX extras' one-click fit), keyed by the sample's data and length
        static std::mutex memoLock;
        // (with a fingerprint of 64 of its values: other data at the same address after a reload is not taken for it)
        static std::vector<std::pair<std::pair<const float*, std::pair<std::size_t, double>>, double>> memo;
        double print = sample->sampleRate;
        for (std::size_t i = 0; i < 64; ++i)
            print += (double) sample->leftData()[i * (sample->frames() - 1) / 63] * (double) (i + 1);
        const auto key = std::make_pair (sample->leftData(), std::make_pair (sample->frames(), print));
        bool known = false;
        {
            const std::lock_guard<std::mutex> hold (memoLock);
            for (const auto& [k, v] : memo)
                if (k == key)
                    found = v, known = true;
        }
        if (! known)
        {
            Options options;
            options.minBpm = 75.0; // FL's middle range; fitBeats takes the octave nearest the project tempo
            options.maxBpm = 150.0;
            found = detect (sample->leftData(), sample->isStereo() ? sample->rightData() : nullptr, sample->frames(), sample->sampleRate, options).bpm;
            const std::lock_guard<std::mutex> hold (memoLock);
            memo.insert (memo.begin(), { key, found });
            if (memo.size() > 8)
                memo.pop_back();
        }
    }
    return clipops::fitBeats (seconds, bpm, sample->acidBeats, found);
}
} // namespace lynx::tempodetect

