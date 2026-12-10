#include "core/ClipTools.h"

#include "core/Loudness.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace lynx::cliptools
{
namespace
{
constexpr double pi = 3.14159265358979323846;
constexpr float silentDb = -120.0f;

// RBJ cookbook high / low pass (a 4th-order Butterworth is two of them, Q 0.5412 and 1.3066)
loudness::Biquad pass (bool high, double hz, double q, double rate) noexcept
{
    loudness::Biquad b;
    const auto w = 2.0 * pi * hz / rate;
    const auto cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    const auto a0 = 1.0 + alpha;
    if (high)
    {
        b.b0 = (1.0 + cw) / 2.0 / a0;
        b.b1 = -(1.0 + cw) / a0;
    }
    else
    {
        b.b0 = (1.0 - cw) / 2.0 / a0;
        b.b1 = (1.0 - cw) / a0;
    }
    b.b2 = b.b0;
    b.a1 = -2.0 * cw / a0;
    b.a2 = (1.0 - alpha) / a0;
    return b;
}

std::int64_t hopFrames (double rate, double seconds) noexcept
{
    return std::max<std::int64_t> (1, (std::int64_t) std::llround (seconds * rate));
}

float dbOfPower (double power) noexcept
{
    return power > 1.0e-12 ? (float) (10.0 * std::log10 (power)) : silentDb;
}

// calls `progress` about every second of audio; false = cancelled
struct Ticker
{
    const Progress& progress;
    std::int64_t total, every, next;
    Ticker (const Progress& p, std::int64_t frames, double rate) : progress (p), total (std::max<std::int64_t> (1, frames)), every (std::max<std::int64_t> (1, (std::int64_t) rate)), next (every) {}
    bool at (std::int64_t done)
    {
        if (done < next || progress == nullptr)
            return true;
        next = done + every;
        return progress ((double) done / (double) total);
    }
};
} // namespace

// ---- sibilance ------------------------------------------------------------------------------------------------------
float ratioThreshold (float sensitivity) noexcept
{
    const auto s = std::clamp (std::isfinite (sensitivity) ? sensitivity : 50.0f, 0.0f, 100.0f) / 100.0f;
    return 0.6f * std::pow (0.25f, s);
}

float relativeDb (float sensitivity) noexcept
{
    const auto s = std::clamp (std::isfinite (sensitivity) ? sensitivity : 50.0f, 0.0f, 100.0f) / 100.0f;
    return 8.0f + 12.0f * s;
}

SibilanceFeatures analyseSibilance (const AudioView& audio, const Progress& progress)
{
    SibilanceFeatures f;
    if (audio.left == nullptr || audio.frames <= 0 || ! (audio.rate > 0.0))
        return f;
    const auto hop = hopFrames (audio.rate, sibilanceHop);
    f.hopSeconds = (double) hop / audio.rate;
    const auto count = (std::size_t) ((audio.frames + hop - 1) / hop);
    std::vector<double> band (count, 0.0), full (count, 0.0);
    f.zcr.assign (count, 0.0f);
    f.levelDb.assign (count, silentDb);
    f.bandDb.assign (count, silentDb);

    // the whole band without rumble (60 Hz), and 5–10 kHz (the top kept under 0.45 of the rate)
    auto rumble = pass (true, 60.0, 0.7071, audio.rate);
    const auto bandOk = sibilanceLowHz < 0.45 * audio.rate;
    auto h1 = pass (true, sibilanceLowHz, 0.5412, audio.rate), h2 = pass (true, sibilanceLowHz, 1.3066, audio.rate);
    const auto top = std::min (sibilanceHighHz, 0.45 * audio.rate);
    auto l1 = pass (false, top, 0.5412, audio.rate), l2 = pass (false, top, 1.3066, audio.rate);
    const auto lowPass = sibilanceHighHz < 0.45 * audio.rate;

    Ticker ticker (progress, audio.frames, audio.rate);
    double previous = 0.0;
    for (std::size_t frame = 0; frame < count; ++frame)
    {
        const auto first = (std::int64_t) frame * hop;
        const auto last = std::min (audio.frames, first + hop);
        double e = 0.0, eb = 0.0;
        int crossings = 0;
        for (auto i = first; i < last; ++i)
        {
            const double x = audio.right != nullptr ? 0.5 * ((double) audio.left[i] + (double) audio.right[i]) : (double) audio.left[i];
            const auto y = rumble.run (x);
            e += y * y;
            if ((y > 0.0) != (previous > 0.0) && y != 0.0)
                ++crossings;
            if (y != 0.0)
                previous = y;
            if (bandOk)
            {
                auto b = h2.run (h1.run (y));
                if (lowPass)
                    b = l2.run (l1.run (b));
                eb += b * b;
            }
        }
        const auto n = (double) std::max<std::int64_t> (1, last - first);
        full[frame] = e;
        band[frame] = eb;
        f.levelDb[frame] = dbOfPower (e / n);
        f.bandDb[frame] = dbOfPower (eb / n);
        f.zcr[frame] = (float) ((double) crossings / (n / audio.rate));
        if (! ticker.at (last))
        {
            f.cancelled = true;
            break;
        }
    }
    // the band's share over three frames (15 ms): one frame alone is too noisy a measure
    f.ratio.assign (count, 0.0f);
    for (std::size_t i = 0; i < count; ++i)
    {
        double e = 0.0, eb = 0.0;
        for (auto k = (i > 0 ? i - 1 : i); k <= std::min (count - 1, i + 1); ++k)
        {
            e += full[k];
            eb += band[k];
        }
        f.ratio[i] = e > 1.0e-12 ? (float) std::clamp (eb / e, 0.0, 1.0) : 0.0f;
    }
    std::vector<float> loud;
    for (auto db : f.levelDb)
        if (db > -70.0f)
            loud.push_back (db);
    if (! loud.empty())
    {
        const auto at = (std::size_t) std::floor (0.95 * (double) (loud.size() - 1));
        std::nth_element (loud.begin(), loud.begin() + (std::ptrdiff_t) at, loud.end());
        f.loudDb = loud[at];
    }
    // the voice around each frame: the loudest frame within ±0.75 s (a sliding maximum), within loudDb − 20 … loudDb
    f.refDb.assign (count, f.loudDb);
    {
        const auto reach = (std::size_t) std::llround (0.75 / f.hopSeconds);
        std::vector<std::size_t> window; // frame indices, their levels falling (a monotonic deque)
        std::size_t head = 0, added = 0;
        for (std::size_t i = 0; i < count; ++i)
        {
            for (; added < count && added <= i + reach; ++added)
            {
                while (window.size() > head && f.levelDb[window.back()] <= f.levelDb[added])
                    window.pop_back();
                if (window.size() < head)
                    head = window.size();
                window.push_back (added);
            }
            while (head < window.size() && window[head] + reach < i)
                ++head;
            const auto local = head < window.size() ? f.levelDb[window[head]] : silentDb;
            f.refDb[i] = std::clamp (local, f.loudDb - 20.0f, f.loudDb);
        }
    }
    return f;
}

void reverse (SibilanceFeatures& f)
{
    std::reverse (f.ratio.begin(), f.ratio.end());
    std::reverse (f.zcr.begin(), f.zcr.end());
    std::reverse (f.levelDb.begin(), f.levelDb.end());
    std::reverse (f.bandDb.begin(), f.bandDb.end());
    std::reverse (f.refDb.begin(), f.refDb.end());
}

bool sibilantFrame (const SibilanceFeatures& f, std::size_t i, float sensitivity) noexcept
{
    if (i >= f.size() || f.levelDb[i] < -60.0f)
        return false;
    const auto rel = relativeDb (sensitivity);
    const auto ref = i < f.refDb.size() ? f.refDb[i] : f.loudDb;
    if (f.ratio[i] >= ratioThreshold (sensitivity) && f.zcr[i] >= sibilanceZcr && f.bandDb[i] >= ref - rel - 10.0f)
        return true; // (a) on its own
    return f.ratio[i] >= overVoiceShare && f.bandDb[i] >= ref - rel; // (b) over a held vowel
}

std::vector<Region> findSibilance (const SibilanceFeatures& f, const SibilanceOptions& o)
{
    std::vector<Region> out;
    const auto threshold = ratioThreshold (o.sensitivity);
    const auto rel = relativeDb (o.sensitivity);
    const auto depth = std::clamp (o.depthDb, 0.0f, 48.0f);
    constexpr std::size_t joinGap = 2, shortest = 2; // frames: 10 ms
    std::size_t i = 0;
    const auto n = f.size();
    while (i < n)
    {
        if (! sibilantFrame (f, i, o.sensitivity))
        {
            ++i;
            continue;
        }
        auto end = i + 1; // one past the last counted frame
        // how far over its rule a frame is: 0 at the edge, 1 a quarter of the share or 6 dB past it
        const auto strengthOf = [&] (std::size_t k) {
            const auto byShare = (f.ratio[k] - threshold) / 0.25f;
            const auto byLevel = (f.bandDb[k] - ((k < f.refDb.size() ? f.refDb[k] : f.loudDb) - rel)) / 6.0f;
            return std::clamp (std::max (byShare, byLevel), 0.0f, 1.0f);
        };
        auto peak = strengthOf (i);
        for (auto k = i + 1; k < n && k <= end + joinGap; ++k) // (up to joinGap quiet frames between two counted ones)
            if (sibilantFrame (f, k, o.sensitivity))
            {
                end = k + 1;
                peak = std::max (peak, strengthOf (k));
            }
        if (end - i >= shortest)
        {
            // a strong ess gets the whole depth, a borderline one half
            out.push_back ({ (double) i * f.hopSeconds, (double) end * f.hopSeconds, depth * (0.5f + 0.5f * peak) });
        }
        i = end;
    }
    return out;
}

// ---- levelling ------------------------------------------------------------------------------------------------------
LevelFeatures analyseLevel (const AudioView& audio, const Progress& progress)
{
    LevelFeatures f;
    if (audio.left == nullptr || audio.frames <= 0 || ! (audio.rate > 0.0))
        return f;
    const auto hop = hopFrames (audio.rate, levelHop);
    f.hopSeconds = (double) hop / audio.rate;
    const auto count = (std::size_t) ((audio.frames + hop - 1) / hop);
    f.blockMs.assign (count, 0.0);
    loudness::Biquad shelfL, highL, shelfR, highR;
    loudness::kWeighting (audio.rate, shelfL, highL);
    loudness::kWeighting (audio.rate, shelfR, highR);
    Ticker ticker (progress, audio.frames, audio.rate);
    for (std::size_t step = 0; step < count; ++step)
    {
        const auto first = (std::int64_t) step * hop;
        const auto last = std::min (audio.frames, first + hop);
        double sum = 0.0;
        for (auto i = first; i < last; ++i)
        {
            const auto l = highL.run (shelfL.run ((double) audio.left[i]));
            sum += l * l;
            if (audio.right != nullptr)
            {
                const auto r = highR.run (shelfR.run ((double) audio.right[i]));
                sum += r * r;
            }
        }
        // a short last block counts as the silence after it would (BS.1770 measures whole blocks)
        f.blockMs[step] = sum / (double) hop;
        if (! ticker.at (last))
        {
            f.cancelled = true;
            break;
        }
    }
    return f;
}

void reverse (LevelFeatures& f)
{
    std::reverse (f.blockMs.begin(), f.blockMs.end());
}

ShortTerm shortTerm (const LevelFeatures& f, const std::vector<float>& gainDb)
{
    ShortTerm out;
    const auto n = f.size();
    out.lufs.assign (n, silentDb);
    if (n == 0)
        return out;
    std::vector<double> e (n);
    for (std::size_t k = 0; k < n; ++k)
    {
        const auto g = k < gainDb.size() ? std::pow (10.0, (double) gainDb[k] / 10.0) : 1.0; // (a power gain)
        e[k] = f.blockMs[k] * g;
    }
    // prefix sums: the 400 ms around step k = steps k − half … k + half − 1 (+ the step's own when odd)
    std::vector<double> sum (n + 1, 0.0);
    for (std::size_t k = 0; k < n; ++k)
        sum[k + 1] = sum[k] + e[k];
    const auto width = std::max<std::size_t> (1, (std::size_t) std::llround (levelWindow / f.hopSeconds));
    const auto before = width / 2, after = width - before; // [k − before, k + after)
    for (std::size_t k = 0; k < n; ++k)
    {
        const auto a = k >= before ? k - before : 0;
        const auto b = std::min (n, k + after);
        out.lufs[k] = (float) loudness::lufsOf ((sum[b] - sum[a]) / (double) (b - a));
    }
    // integrated: 400 ms blocks every 100 ms (75 % overlap), gated
    loudness::Histogram h;
    const auto stride = std::max<std::size_t> (1, width / 4);
    for (std::size_t a = 0; a + width <= n; a += stride)
        h.add ((sum[a + width] - sum[a]) / (double) width);
    if (h.size() == 0) // (shorter than one block: the whole of it)
        h.add (sum[n] / (double) n);
    out.integratedLufs = (float) h.gatedMean (10.0);
    return out;
}

bool levelVoiced (const ShortTerm& l, std::size_t i) noexcept
{
    return i < l.size() && l.lufs[i] > -70.0f && l.integratedLufs > -70.0f && l.lufs[i] > l.integratedLufs - levelGateLu;
}

std::vector<float> levelRide (const ShortTerm& l, const LevelOptions& o)
{
    const auto n = l.size();
    std::vector<float> ride (n, 0.0f);
    if (n == 0)
        return ride;
    const auto range = std::clamp (o.rangeDb, 0.0f, 24.0f);
    const auto target = std::isfinite (o.targetLufs) ? o.targetLufs : -18.0f;
    std::vector<char> voiced (n, 0);
    auto any = false;
    for (std::size_t k = 0; k < n; ++k)
        if (levelVoiced (l, k))
        {
            voiced[k] = 1;
            any = true;
            ride[k] = std::clamp (target - l.lufs[k], -range, range);
        }
    if (! any)
        return std::vector<float> (n, 0.0f);
    // the steps between: held across short pauses, never raised in long ones
    const auto longPause = (std::size_t) std::ceil (0.5 / levelHop);
    std::vector<char> inLongPause (n, 0);
    std::size_t k = 0;
    while (k < n)
    {
        if (voiced[k])
        {
            ++k;
            continue;
        }
        auto end = k;
        while (end < n && ! voiced[end])
            ++end;
        const auto hasLeft = k > 0, hasRight = end < n;
        for (auto j = k; j < end; ++j)
        {
            float v;
            if (hasLeft && hasRight)
            {
                const auto t = (float) (j - k + 1) / (float) (end - k + 1);
                v = ride[k - 1] + (ride[end] - ride[k - 1]) * t;
            }
            else
                v = hasLeft ? ride[k - 1] : ride[end];
            ride[j] = end - k >= longPause ? std::min (v, 0.0f) : v;
            inLongPause[j] = end - k >= longPause ? 1 : 0;
        }
        k = end;
    }
    // smoothed forwards and backwards (no lag: the ride is ready when the phrase starts)
    const auto tau = std::clamp ((double) o.smoothMs, 10.0, 10000.0) / 1000.0 / 2.0;
    const auto a = (float) std::exp (-levelHop / tau);
    auto y = ride[0];
    for (auto& v : ride)
        v = y = a * y + (1.0f - a) * v;
    y = ride[n - 1];
    for (auto j = n; j-- > 0;)
        ride[j] = y = a * y + (1.0f - a) * ride[j];
    // the smoothing must not carry a boost deep into a long pause: there a boost fades out over the smoothing time from
    // the voiced steps around it (the ride is ready when the voice comes back, the pause itself is not raised)
    std::vector<std::size_t> distance (n, n);
    for (std::size_t j = 0, last = n; j < n; ++j)
    {
        if (voiced[j])
            last = j;
        if (last < n)
            distance[j] = j - last;
    }
    for (std::size_t j = n, next = n; j-- > 0;)
    {
        if (voiced[j])
            next = j;
        if (next < n)
            distance[j] = std::min (distance[j], next - j);
    }
    const auto reach = std::max (1.0, (double) o.smoothMs / 1000.0 / levelHop);
    for (std::size_t j = 0; j < n; ++j)
    {
        auto v = std::clamp (ride[j], -range, range);
        if (inLongPause[j] && v > 0.0f)
            v *= (float) std::clamp (1.0 - (double) distance[j] / reach, 0.0, 1.0);
        ride[j] = v;
    }
    return ride;
}

float levelError (const LevelFeatures& f, const ShortTerm& before, const std::vector<float>& gainDb, float targetLufs)
{
    const auto after = shortTerm (f, gainDb);
    double sum = 0.0;
    std::size_t count = 0;
    for (std::size_t k = 0; k < before.size() && k < after.size(); ++k)
        if (levelVoiced (before, k))
        {
            sum += std::abs ((double) after.lufs[k] - (double) targetLufs);
            ++count;
        }
    return count > 0 ? (float) (sum / (double) count) : 0.0f;
}

// ---- the gain curve and the envelope ----------------------------------------------------------------------------------
float GainCurve::at (double seconds) const noexcept
{
    if (db.empty() || ! (step > 0.0))
        return 0.0f;
    const auto x = (seconds - origin) / step;
    if (! (x > 0.0))
        return db.front();
    const auto i = (std::size_t) x;
    if (i + 1 >= db.size())
        return db.back();
    const auto t = (float) (x - (double) i);
    return db[i] + (db[i + 1] - db[i]) * t;
}

GainCurve sibilanceCurve (const std::vector<Region>& regions, const SibilanceOptions& o, double seconds)
{
    GainCurve c;
    c.step = 0.001;
    const auto n = (std::size_t) std::ceil (std::max (0.0, seconds) / c.step) + 1;
    c.db.assign (n, 0.0f);
    const auto attack = std::clamp ((double) o.attackMs, 0.0, 500.0) / 1000.0;
    const auto release = std::clamp ((double) o.releaseMs, 0.0, 2000.0) / 1000.0;
    for (const auto& r : regions)
    {
        const auto a = r.start - attack, d = r.end + release;
        const auto first = (std::size_t) std::max (0.0, std::floor (a / c.step));
        const auto last = std::min (n - 1, (std::size_t) std::max (0.0, std::ceil (d / c.step)));
        for (auto k = first; k <= last; ++k)
        {
            const auto t = (double) k * c.step;
            double shape = 0.0;
            if (t >= r.start && t <= r.end)
                shape = 1.0;
            else if (t < r.start && t > a)
                shape = (t - a) / attack;
            else if (t > r.end && t < d)
                shape = 1.0 - (t - r.end) / release;
            c.db[k] = std::min (c.db[k], (float) (-r.dipDb * shape));
        }
    }
    return c;
}

GainCurve levelCurve (const std::vector<float>& ride, double hopSeconds)
{
    GainCurve c;
    c.step = hopSeconds > 0.0 ? hopSeconds : levelHop;
    c.origin = 0.5 * c.step;
    c.db = ride;
    return c;
}

float valueOfDb (float db) noexcept
{
    if (! (db < -1.0e-4f))
        return 1.0f;
    const auto g = std::pow (10.0, (double) db / 20.0);
    return (float) std::clamp (std::log (10.0 * g + 1.0) / std::log (11.0), 0.0, 1.0);
}

float dbOfValue (float value) noexcept
{
    const auto g = levelAdjustGain (std::clamp (std::isfinite (value) ? value : 1.0f, 0.0f, 1.0f));
    return g > 1.0e-5f ? 20.0f * std::log10 (g) : -100.0f;
}

LanePlan planToLane (const std::vector<AutomationPoint>& existing, std::int64_t firstTick, std::int64_t lastTick,
                     const std::function<float (double tick)>& addDb, double gridTicks, float toleranceDb)
{
    LanePlan plan;
    if (lastTick <= firstTick)
        lastTick = firstTick + 1;
    const auto grid = std::max (1.0, std::isfinite (gridTicks) ? gridTicks : 1.0);
    std::vector<std::int64_t> ticks;
    ticks.reserve ((std::size_t) ((double) (lastTick - firstTick) / grid) + existing.size() + 2);
    for (double t = (double) firstTick; t < (double) lastTick; t += grid)
        ticks.push_back ((std::int64_t) std::llround (t));
    ticks.push_back (lastTick);
    for (const auto& p : existing)
        if (p.tick > firstTick && p.tick < lastTick)
            ticks.push_back (p.tick);
    std::sort (ticks.begin(), ticks.end());
    ticks.erase (std::unique (ticks.begin(), ticks.end()), ticks.end());

    const auto n = ticks.size();
    std::vector<float> db (n);
    auto top = -1000.0f;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto t = (double) ticks[i];
        auto v = existing.empty() ? 0.0f : dbOfValue (automationCurveAt (existing, t));
        if (addDb != nullptr)
            v += addDb (t);
        db[i] = std::max (-96.0f, std::isfinite (v) ? v : 0.0f);
        top = std::max (top, db[i]);
    }
    plan.boostDb = std::max (0.0f, top);
    std::vector<float> value (n);
    plan.lowestDb = 0.0f;
    for (std::size_t i = 0; i < n; ++i)
    {
        db[i] = std::min (0.0f, db[i] - plan.boostDb);
        value[i] = valueOfDb (db[i]);
        plan.lowestDb = std::min (plan.lowestDb, db[i]);
    }

    // the fewest points the engine plays within the tolerance: it interpolates the VALUE linearly between points, so
    // a candidate segment is judged by that line's gain in dB against the wanted dB (both read from −60 dB up)
    std::vector<char> keep (n, 0);
    keep.front() = keep.back() = 1;
    const auto tol = std::max (0.01f, toleranceDb);
    std::vector<std::pair<std::size_t, std::size_t>> todo { { 0, n - 1 } };
    while (! todo.empty())
    {
        const auto [a, b] = todo.back();
        todo.pop_back();
        if (b <= a + 1)
            continue;
        auto worst = 0.0f;
        std::size_t at = a;
        const auto span = (double) (ticks[b] - ticks[a]);
        for (auto i = a + 1; i < b; ++i)
        {
            const auto x = span > 0.0 ? (double) (ticks[i] - ticks[a]) / span : 0.0;
            const auto line = (float) ((double) value[a] + ((double) value[b] - (double) value[a]) * x);
            const auto err = std::abs (std::max (-60.0f, dbOfValue (line)) - std::max (-60.0f, db[i]));
            if (err > worst)
            {
                worst = err;
                at = i;
            }
        }
        if (worst > tol)
        {
            keep[at] = 1;
            todo.push_back ({ a, at });
            todo.push_back ({ at, b });
        }
    }
    for (std::size_t i = 0; i < n; ++i)
        if (keep[i])
        {
            AutomationPoint p;
            p.tick = ticks[i];
            p.value = value[i];
            plan.points.push_back (p);
        }
    return plan;
}

float raisedGain (float gain, float db) noexcept
{
    const auto lo = std::pow (10.0f, -96.1f / 20.0f), hi = std::pow (10.0f, 36.0f / 20.0f);
    const auto g = (std::isfinite (gain) ? gain : 1.0f) * std::pow (10.0f, (std::isfinite (db) ? db : 0.0f) / 20.0f);
    return std::clamp (g, lo, hi);
}
} // namespace lynx::cliptools
