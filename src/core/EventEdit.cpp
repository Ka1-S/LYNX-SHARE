#include "core/EventEdit.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace lynx::eventedit
{
namespace
{
void sortLane (PatternEvents& lane)
{
    std::stable_sort (lane.events.begin(), lane.events.end(), [] (const PatternEvent& a, const PatternEvent& b) { return a.tick < b.tick; });
}

float clamp01 (float v) noexcept
{
    return std::clamp (v, 0.0f, 1.0f);
}
} // namespace

PatternEvents* findLane (Pattern& pattern, const AutomationTarget& target) noexcept
{
    for (auto& l : pattern.events)
        if (l.target == target)
            return &l;
    return nullptr;
}

const PatternEvents* findLane (const Pattern& pattern, const AutomationTarget& target) noexcept
{
    for (const auto& l : pattern.events)
        if (l.target == target)
            return &l;
    return nullptr;
}

PatternEvents& laneFor (Pattern& pattern, const AutomationTarget& target)
{
    if (auto* l = findLane (pattern, target))
        return *l;

    pattern.events.push_back ({ target, {} });
    return pattern.events.back();
}

void removeEmptyLanes (Pattern& pattern)
{
    pattern.events.erase (std::remove_if (pattern.events.begin(), pattern.events.end(),
                                          [] (const PatternEvents& l) { return l.events.empty() || l.target.kind == AutomationTargetKind::none; }),
                          pattern.events.end());
}

void setEvent (PatternEvents& lane, std::int64_t tick, float value)
{
    tick = std::max<std::int64_t> (0, tick);
    auto it = std::lower_bound (lane.events.begin(), lane.events.end(), tick, [] (const PatternEvent& e, std::int64_t t) { return e.tick < t; });

    if (it != lane.events.end() && it->tick == tick)
        it->value = clamp01 (value);
    else
        lane.events.insert (it, { tick, clamp01 (value) });
}

void erase (PatternEvents& lane, std::int64_t from, std::int64_t to)
{
    lane.events.erase (std::remove_if (lane.events.begin(), lane.events.end(), [from, to] (const PatternEvent& e) { return e.tick >= from && e.tick < to; }),
                       lane.events.end());
}

void fill (PatternEvents& lane, std::int64_t from, std::int64_t to, float value, std::int64_t step)
{
    line (lane, from, to, value, value, step);
}

void line (PatternEvents& lane, std::int64_t from, std::int64_t to, float v0, float v1, std::int64_t step)
{
    step = std::max<std::int64_t> (1, step);
    from = std::max<std::int64_t> (0, from);

    if (to <= from)
        to = from + step;

    erase (lane, from, to);
    const auto span = (double) std::max<std::int64_t> (1, to - from - step);

    for (auto t = from; t < to; t += step)
    {
        const auto f = to - from > step ? (double) (t - from) / span : 0.0;
        lane.events.push_back ({ t, clamp01 ((float) (v0 + (v1 - v0) * std::min (1.0, f))) });
    }

    sortLane (lane);
}

void scale (PatternEvents& lane, std::int64_t from, std::int64_t to, float factor, float offset, bool bipolar)
{
    const auto centre = bipolar ? 0.5f : 0.0f;

    for (auto& e : lane.events)
        if (e.tick >= from && e.tick < to)
            e.value = clamp01 (centre + (e.value - centre) * factor + offset);
}

void randomize (PatternEvents& lane, std::int64_t from, std::int64_t to, float amount, std::uint32_t seed)
{
    std::mt19937 random (seed);
    std::uniform_real_distribution<float> spread (-1.0f, 1.0f);

    for (auto& e : lane.events)
        if (e.tick >= from && e.tick < to)
            e.value = clamp01 (e.value + spread (random) * amount);
}

void applyLfo (PatternEvents& lane, std::int64_t from, std::int64_t to, const prtools::LfoOptions& options, std::int64_t step)
{
    step = std::max<std::int64_t> (1, step);
    from = std::max<std::int64_t> (0, from);

    if (to <= from)
        return;

    const auto curve = prtools::lfoCurve (options, to - from);
    erase (lane, from, to);

    for (auto t = from; t < to; t += step)
        lane.events.push_back ({ t, curve[(std::size_t) (t - from)] });

    sortLane (lane);
}
std::vector<AutomationPoint> toAutomationPoints (const PatternEvents& lane, float sensitivity)
{
    std::vector<AutomationPoint> pts;
    const auto& ev = lane.events;
    if (ev.empty())
        return pts;
    // full sensitivity: a step per event (the value jumps at the event: two points at the same tick, then holds);
    // lower: a point per event joined by lines, which the simplification below thins out
    const auto exact = sensitivity >= 0.999f;
    for (std::size_t i = 0; i < ev.size(); ++i)
    {
        if (i == 0)
            pts.push_back ({ ev[i].tick, ev[i].value, 0.0f });
        else if (std::abs (ev[i].value - ev[i - 1].value) > 1.0e-6f)
        {
            if (exact)
                pts.push_back ({ ev[i].tick, ev[i - 1].value, 0.0f });
            pts.push_back ({ ev[i].tick, ev[i].value, 0.0f });
        }
    }
    if (pts.back().tick != ev.back().tick)
        pts.push_back ({ ev.back().tick, ev.back().value, 0.0f });
    // simplification: points within `eps` of the line through their neighbours go (Ramer-Douglas-Peucker on value)
    const auto eps = (1.0 - std::clamp ((double) sensitivity, 0.4, 1.0)) / 0.6 * 0.08; // 1 -> exact, 0.4 -> 8 %
    if (eps <= 0.0 || pts.size() < 3)
        return pts;
    std::vector<bool> keep (pts.size(), false);
    keep.front() = keep.back() = true;
    std::vector<std::pair<std::size_t, std::size_t>> stack { { 0, pts.size() - 1 } };
    while (! stack.empty())
    {
        const auto [a, b] = stack.back();
        stack.pop_back();
        double worst = -1.0;
        std::size_t at = a;
        for (auto k = a + 1; k < b; ++k)
        {
            const auto span = (double) (pts[b].tick - pts[a].tick);
            const auto t = span > 0.0 ? (double) (pts[k].tick - pts[a].tick) / span : 0.5;
            const auto d = std::abs ((double) pts[k].value - ((double) pts[a].value + ((double) pts[b].value - pts[a].value) * t));
            if (d > worst)
            {
                worst = d;
                at = k;
            }
        }
        if (worst > eps)
        {
            keep[at] = true;
            stack.push_back ({ a, at });
            stack.push_back ({ at, b });
        }
    }
    std::vector<AutomationPoint> out;
    for (std::size_t k = 0; k < pts.size(); ++k)
        if (keep[k])
            out.push_back (pts[k]);
    return out;
}
// --- round 190zc-W (C-eventEditor 2a7f23): FL's event editor Edit menu, Relocate events, Auto smoothing -------------------

std::vector<PatternEvent> copyRange (const PatternEvents& lane, std::int64_t from, std::int64_t to)
{
    std::vector<PatternEvent> out;
    for (const auto& e : lane.events)
        if (e.tick >= from && e.tick < to)
            out.push_back ({ e.tick - from, e.value });
    return out;
}

void insertSpace (PatternEvents& lane, std::int64_t at, std::int64_t length)
{
    if (length <= 0)
        return;
    for (auto& e : lane.events)
        if (e.tick >= at)
            e.tick += length;
}

void deleteSpace (PatternEvents& lane, std::int64_t from, std::int64_t to)
{
    if (to <= from)
        return;
    erase (lane, from, to);
    for (auto& e : lane.events)
        if (e.tick >= to)
            e.tick -= to - from;
}

void remove (PatternEvents& lane, std::int64_t from, std::int64_t to, bool relocate)
{
    if (relocate)
        deleteSpace (lane, from, to);
    else
        erase (lane, from, to);
}

void paste (PatternEvents& lane, std::int64_t at, std::int64_t span, const std::vector<PatternEvent>& clip, bool relocate)
{
    if (clip.empty())
        return;
    at = std::max<std::int64_t> (0, at);
    std::int64_t clipLength = 1;
    for (const auto& e : clip)
        clipLength = std::max (clipLength, e.tick + 1);
    span = span > 0 ? span : clipLength;
    // (FL: the room made is the selection's, the events written stop at its end)
    if (relocate)
        insertSpace (lane, at, span);
    const auto end = at + std::min (span, clipLength);
    erase (lane, at, end);
    for (const auto& e : clip)
        if (at + e.tick < end)
            setEvent (lane, at + e.tick, e.value);
}

namespace
{
// FL's curve: control points P[0..m+1] of a uniform cubic B-spline that passes through the m data points (rows 1/6 4/6 1/6,
// the end rows and three coincident points as identity rows, solved as FL does by elimination); the two outer points
// mirror the ends so the curve starts and stops on them (LYNX's choice for the ends)
struct SplinePoint { double x = 0.0, y = 0.0; };
std::vector<SplinePoint> interpolatingControls (const std::vector<SplinePoint>& d)
{
    const auto m = d.size();
    std::vector<double> a (m, 0.0), b (m, 1.0), c (m, 0.0);
    for (std::size_t i = 1; i + 1 < m; ++i)
        a[i] = 1.0 / 6.0, b[i] = 4.0 / 6.0, c[i] = 1.0 / 6.0;
    for (std::size_t i = 2; i + 2 < m; ++i)
    {
        const auto still = [&] (std::size_t p, std::size_t q) { return std::abs (d[q].x - d[p].x) < 1.0e-5 && std::abs (d[q].y - d[p].y) < 1.0e-5; };
        if (still (i - 1, i) && still (i, i + 1))
            for (auto k = i - 1; k <= i + 1; ++k)
                a[k] = 0.0, b[k] = 1.0, c[k] = 0.0;
    }
    // (tridiagonal elimination)
    std::vector<SplinePoint> r (d);
    for (std::size_t i = 1; i < m; ++i)
    {
        const auto f = a[i] / b[i - 1];
        b[i] -= f * c[i - 1];
        r[i].x -= f * r[i - 1].x;
        r[i].y -= f * r[i - 1].y;
    }
    std::vector<SplinePoint> p (m + 2);
    p[m] = { r[m - 1].x / b[m - 1], r[m - 1].y / b[m - 1] };
    for (std::size_t i = m - 1; i-- > 0;)
        p[i + 1] = { (r[i].x - c[i] * p[i + 2].x) / b[i], (r[i].y - c[i] * p[i + 2].y) / b[i] };
    p[0] = { 2.0 * p[1].x - p[2].x, 2.0 * p[1].y - p[2].y };
    p[m + 1] = { 2.0 * p[m].x - p[m - 1].x, 2.0 * p[m].y - p[m - 1].y };
    return p;
}

SplinePoint splineAt (const std::vector<SplinePoint>& p, double t)
{
    const auto m = (double) (p.size() - 2);
    const auto s = (m - 1.0) * t + 1.0;
    SplinePoint out;
    for (auto i = std::max (0, (int) std::floor (s - 2.0)); i <= std::min ((int) p.size() - 1, (int) std::floor (s) + 2); ++i)
    {
        const auto u = std::abs ((double) i - s);
        if (u >= 2.0)
            continue;
        const auto w = u < 1.0 ? 2.0 / 3.0 - u * u + 0.5 * u * u * u : (2.0 - u) * (2.0 - u) * (2.0 - u) / 6.0;
        out.x += p[(std::size_t) i].x * w;
        out.y += p[(std::size_t) i].y * w;
    }
    return out;
}

void smoothChunk (PatternEvents& lane, const std::vector<SplinePoint>& d, std::int64_t step)
{
    const auto first = (std::int64_t) std::llround (d.front().x), last = (std::int64_t) std::llround (d.back().x);
    const auto controls = interpolatingControls (d);
    const auto n = std::max<std::int64_t> (1, (last - first) / step / 2); // (FL: half the span's steps)
    std::vector<SplinePoint> samples;
    samples.push_back ({ (double) first, d.front().y });
    for (std::int64_t k = 1; k <= n; ++k)
    {
        auto q = splineAt (controls, (double) k / (double) n);
        q.x = std::min ((double) last, std::max (q.x, samples.back().x));
        q.y = std::clamp (q.y, 0.0, 1.0);
        samples.push_back (q);
    }
    samples.back() = { (double) last, d.back().y };
    erase (lane, first, last + 1);
    std::size_t seg = 0;
    for (auto tick = first; tick <= last; tick += step)
    {
        while (seg + 2 < samples.size() && samples[seg + 1].x < (double) tick)
            ++seg;
        const auto& a = samples[seg];
        const auto& b = samples[std::min (seg + 1, samples.size() - 1)];
        const auto span = b.x - a.x;
        const auto f = span > 1.0e-9 ? std::clamp (((double) tick - a.x) / span, 0.0, 1.0) : 1.0;
        setEvent (lane, tick, (float) (a.y + (b.y - a.y) * f));
    }
    setEvent (lane, last, (float) d.back().y); // (the last drawn point stays, also off the step grid)
}
} // namespace

void autoSmooth (PatternEvents& lane, std::int64_t from, std::int64_t to, std::int64_t step)
{
    step = std::max<std::int64_t> (1, step);
    std::vector<SplinePoint> points;
    for (const auto& e : lane.events)
        if (e.tick >= from && e.tick < to)
            points.push_back ({ (double) e.tick, (double) e.value });
    // (FL smooths 100 points at a time, each run starting on the last point of the one before)
    for (std::size_t begin = 0; begin + 2 < points.size();)
    {
        const auto end = std::min (points.size(), begin + 100);
        smoothChunk (lane, std::vector<SplinePoint> (points.begin() + (std::ptrdiff_t) begin, points.begin() + (std::ptrdiff_t) end), step);
        if (end == points.size())
            break;
        begin = end - 1;
    }
}
} // namespace lynx::eventedit
