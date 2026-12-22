#include "core/FpcEnvelopeEdit.h"
#include <optional>
#include <cstring>

// Issue #472 (round 190xm): see the header. Clean-room.

#include <algorithm>
#include <cmath>
#include <set>

#include "core/FpcEnvelope.h"
#include "core/GrossBeat.h"

namespace lynx::fpcenv
{
namespace
{
constexpr int tailOn = 1, tailMarkers = 2, tailKnobs = 5;

int count (const fpc::Envelope& e) noexcept { return (int) e.points.size(); }
} // namespace

fpc::Envelope defaultEnvelope (int index)
{
    const auto kit = fpc::emptyKit();
    for (const auto& e : kit.pads.front().envelopes)
        if (e.index == index)
            return e;
    fpc::Envelope e;
    e.index = index;
    e.points = { { 0.0, index == 1 ? 0.5 : 0.0, 0.2f, 0 } };
    return e;
}

const fpc::Envelope* findEnvelope (const fpc::Pad& pad, int index) noexcept
{
    for (const auto& e : pad.envelopes)
        if (e.index == index)
            return &e;
    return nullptr;
}

fpc::Envelope& envelopeOf (fpc::Pad& pad, int index)
{
    // (FL's pads always carry both, volume then pan: a pad read without them gets FL's new ones)
    for (int k = 0; k <= std::max (1, index); ++k)
        if (findEnvelope (pad, k) == nullptr)
            pad.envelopes.push_back (defaultEnvelope (k));
    for (auto& e : pad.envelopes)
        if (e.index == index)
            return e;
    return pad.envelopes.back(); // (not reached)
}

bool editable (const fpc::Envelope& e) noexcept { return e.unparsed.empty(); }

bool enabled (const fpc::Envelope& e) noexcept { return editable (e) && e.tail[tailOn] != 0; }
void setEnabled (fpc::Envelope& e, bool on) noexcept { e.tail[tailOn] = on ? -1 : 0; }

int knob (const fpc::Envelope& e, Knob k) noexcept { return e.tail[(std::size_t) (tailKnobs + (int) k)]; }
void setKnob (fpc::Envelope& e, Knob k, int value) noexcept
{
    e.tail[(std::size_t) (tailKnobs + (int) k)] = std::clamp (value, knobMin (k), knobMax (k));
}

int marker (const fpc::Envelope& e, Marker m) noexcept
{
    const auto v = e.tail[(std::size_t) (tailMarkers + (int) m)];
    return v >= 0 && v < count (e) ? v : -1;
}

void toggleMarker (fpc::Envelope& e, Marker m, int point) noexcept
{
    if (point < 0 || point >= count (e))
        return;
    auto& v = e.tail[(std::size_t) (tailMarkers + (int) m)];
    v = v == point ? -1 : point;
}

double startOf (const fpc::Envelope& e, int point) noexcept
{
    double t = 0.0;
    for (int k = 1; k <= point && k < count (e); ++k)
        t += std::max (0.0, e.points[(std::size_t) k].time);
    return t;
}

double length (const fpc::Envelope& e) noexcept { return startOf (e, count (e) - 1); }

void movePoint (fpc::Envelope& e, int i, double t, double level, bool slide) noexcept
{
    if (i < 0 || i >= count (e))
        return;
    auto& p = e.points[(std::size_t) i];
    p.value = std::clamp (level, 0.0, 1.0);
    if (i == 0)
        return; // (the first point's time is the start)
    const auto before = startOf (e, i - 1);
    auto dt = std::max (0.0, t - before);
    if (! slide && i + 1 < count (e))
    {
        const auto gap = p.time + e.points[(std::size_t) i + 1].time;
        dt = std::min (dt, gap);
        e.points[(std::size_t) i + 1].time = gap - dt;
    }
    p.time = dt;
}

int addPoint (fpc::Envelope& e, double t, double level)
{
    t = std::max (0.0, t);
    // the point it goes before: the first whose start is after t
    int at = count (e);
    double sum = 0.0;
    for (int k = 1; k < count (e); ++k)
    {
        if (sum + e.points[(std::size_t) k].time > t)
        {
            at = k;
            break;
        }
        sum += e.points[(std::size_t) k].time;
    }
    if (e.points.empty())
        at = 0;
    fpc::EnvelopePoint p;
    p.time = at == 0 ? 0.0 : t - sum;
    p.value = std::clamp (level, 0.0, 1.0);
    // the shape of the segment it splits (else of the last segment)
    const auto& like = at < count (e) ? e.points[(std::size_t) at] : (e.points.empty() ? p : e.points.back());
    p.tension = like.tension;
    p.type = count (e) > 1 || at > 0 ? like.type : 0;
    if (at < count (e) && at > 0)
        e.points[(std::size_t) at].time -= p.time;
    e.points.insert (e.points.begin() + at, p);
    for (int m = 0; m < 3; ++m)
        if (auto& v = e.tail[(std::size_t) (tailMarkers + m)]; v >= at && v >= 0)
            ++v;
    return at;
}

bool deletePoint (fpc::Envelope& e, int i)
{
    if (i <= 0 || i >= count (e))
        return false;
    if (i + 1 < count (e))
        e.points[(std::size_t) i + 1].time += e.points[(std::size_t) i].time;
    e.points.erase (e.points.begin() + i);
    for (int m = 0; m < 3; ++m)
    {
        auto& v = e.tail[(std::size_t) (tailMarkers + m)];
        v = v == i ? -1 : (v > i ? v - 1 : v);
    }
    return true;
}

void setTension (fpc::Envelope& e, int i, float tension) noexcept
{
    if (i > 0 && i < count (e))
        e.points[(std::size_t) i].tension = std::clamp (tension, -1.0f, 1.0f);
}

int mode (const fpc::Envelope& e, int i) noexcept
{
    return i >= 0 && i < count (e) ? (int) (e.points[(std::size_t) i].type & 0xFFu) : 0;
}

void setMode (fpc::Envelope& e, int i, int m) noexcept
{
    if (i >= 0 && i < count (e) && m >= 0 && m <= 12)
    {
        auto& type = e.points[(std::size_t) i].type;
        type = (type & ~0xFFu) | (std::uint32_t) m;
    }
}
// ---- round 191s (issue #472's rest) ---------------------------------------------------------------------------------
namespace
{
// a point with its time from the start and the ADSR markers on it (bit m: marker m)
struct Abs
{
    double t = 0.0;
    fpc::EnvelopePoint p;
    int marks = 0;
};

std::vector<Abs> toAbs (const fpc::Envelope& e)
{
    std::vector<Abs> out;
    double t = 0.0;
    for (int i = 0; i < count (e); ++i)
    {
        if (i > 0)
            t += std::max (0.0, e.points[(std::size_t) i].time);
        Abs a { t, e.points[(std::size_t) i], 0 };
        for (int m = 0; m < 3; ++m)
            if (marker (e, (Marker) m) == i)
                a.marks |= 1 << m;
        out.push_back (a);
    }
    return out;
}

void fromAbs (fpc::Envelope& e, std::vector<Abs> a)
{
    std::stable_sort (a.begin(), a.end(), [] (const Abs& x, const Abs& y) { return x.t < y.t; });
    e.points.clear();
    for (int m = 0; m < 3; ++m)
        e.tail[(std::size_t) (tailMarkers + m)] = -1;
    double prev = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        auto p = a[i].p;
        const auto t = i == 0 ? 0.0 : std::max (prev, a[i].t);
        p.time = i == 0 ? 0.0 : t - prev;
        prev = t;
        e.points.push_back (p);
        for (int m = 0; m < 3; ++m)
            if ((a[i].marks & (1 << m)) != 0 && e.tail[(std::size_t) (tailMarkers + m)] < 0)
                e.tail[(std::size_t) (tailMarkers + m)] = (int) i;
    }
}

std::vector<int> sortedSelection (const fpc::Envelope& e, const std::vector<int>& selected)
{
    std::set<int> s;
    for (const auto i : selected)
        if (i >= 0 && i < count (e))
            s.insert (i);
    return { s.begin(), s.end() };
}

bool isIn (const std::vector<int>& sorted, int i) { return std::binary_search (sorted.begin(), sorted.end(), i); }

std::vector<Abs> clipAbs (const PointClip& clip, double start)
{
    std::vector<Abs> out;
    double t = start;
    for (std::size_t k = 0; k < clip.points.size(); ++k)
    {
        if (k > 0)
            t += std::max (0.0, clip.points[k].time);
        out.push_back ({ t, clip.points[k], 0 });
    }
    return out;
}
} // namespace

double PointClip::length() const noexcept
{
    double t = 0.0;
    for (std::size_t k = 1; k < points.size(); ++k)
        t += std::max (0.0, points[k].time);
    return t;
}

PointClip copyPoints (const fpc::Envelope& e, const std::vector<int>& selected)
{
    PointClip clip;
    const auto sel = sortedSelection (e, selected);
    const auto a = toAbs (e);
    for (std::size_t k = 0; k < sel.size(); ++k)
    {
        auto p = a[(std::size_t) sel[k]].p;
        p.time = k == 0 ? 0.0 : a[(std::size_t) sel[k]].t - a[(std::size_t) sel[k - 1]].t;
        clip.points.push_back (p);
    }
    return clip;
}

void deletePoints (fpc::Envelope& e, const std::vector<int>& selected)
{
    const auto sel = sortedSelection (e, selected);
    for (auto it = sel.rbegin(); it != sel.rend(); ++it)
        deletePoint (e, *it);
}

void cutPoints (fpc::Envelope& e, const std::vector<int>& selected)
{
    auto sel = sortedSelection (e, selected);
    sel.erase (std::remove (sel.begin(), sel.end(), 0), sel.end()); // (the first point stays)
    if (sel.empty())
        return;
    const auto a = toAbs (e);
    const auto prevT = a[(std::size_t) sel.front() - 1].t;
    const auto next = sel.back() + 1;
    const auto gap = next < (int) a.size() ? a[(std::size_t) next].t - prevT : 0.0;
    std::vector<Abs> out;
    for (int i = 0; i < (int) a.size(); ++i)
    {
        if (isIn (sel, i))
            continue;
        auto x = a[(std::size_t) i];
        if (i > sel.back())
            x.t = std::max (prevT, x.t - gap);
        out.push_back (x);
    }
    fromAbs (e, std::move (out));
}

std::vector<int> pasteInsert (fpc::Envelope& e, const std::vector<int>& selected, const PointClip& clip, double at)
{
    const auto sel = sortedSelection (e, selected);
    if (clip.points.empty() || e.points.empty())
        return sel;
    const auto a = toAbs (e);
    const auto last = sel.empty() ? -1 : sel.back();
    const auto anchor = last >= 0 ? a[(std::size_t) last].t : std::max (0.0, at);
    const auto shift = clip.length();
    std::vector<Abs> before, after;
    for (int i = 0; i < (int) a.size(); ++i)
    {
        const auto isBefore = last >= 0 ? i <= last : (i == 0 || a[(std::size_t) i].t <= anchor);
        if (isBefore)
            before.push_back (a[(std::size_t) i]);
        else
        {
            auto x = a[(std::size_t) i];
            x.t += shift;
            after.push_back (x);
        }
    }
    const auto pasted = clipAbs (clip, anchor);
    std::vector<int> picked;
    std::vector<Abs> out = before;
    for (const auto& p : pasted)
    {
        picked.push_back ((int) out.size());
        out.push_back (p);
    }
    out.insert (out.end(), after.begin(), after.end());
    fromAbs (e, std::move (out)); // (already in order: the stable sort keeps it)
    return picked;
}

std::vector<int> pasteReplace (fpc::Envelope& e, const std::vector<int>& selected, const PointClip& clip)
{
    const auto sel = sortedSelection (e, selected);
    if (clip.points.empty() || sel.empty())
        return sel;
    const auto a = toAbs (e);
    const auto start = a[(std::size_t) sel.front()].t;
    const auto shift = clip.length() - (a[(std::size_t) sel.back()].t - start);
    std::vector<Abs> out;
    for (int i = 0; i < sel.front(); ++i)
        out.push_back (a[(std::size_t) i]);
    std::vector<int> picked;
    for (const auto& p : clipAbs (clip, start))
    {
        picked.push_back ((int) out.size());
        out.push_back (p);
    }
    const auto clipEnd = start + clip.length();
    for (int i = sel.front() + 1; i < (int) a.size(); ++i)
    {
        if (isIn (sel, i))
            continue;
        auto x = a[(std::size_t) i];
        x.t = i > sel.back() ? x.t + shift : std::min (std::max (x.t, start), clipEnd); // (one left inside the selection stays in it)
        out.push_back (x);
    }
    fromAbs (e, std::move (out));
    return picked;
}

std::vector<int> duplicatePoints (fpc::Envelope& e, const std::vector<int>& selected)
{
    const auto sel = sortedSelection (e, selected);
    if (sel.empty())
        return sel;
    return pasteInsert (e, sel, copyPoints (e, sel), 0.0);
}

void moveGroup (fpc::Envelope& e, const fpc::Envelope& original, const std::vector<int>& selected, double dt, double dLevel, bool slide)
{
    e = original;
    const auto sel = sortedSelection (e, selected);
    if (sel.empty())
        return;
    auto a = toAbs (e);
    const auto n = (int) a.size();
    // the levels: the group's lowest stays ≥ 0 and its highest ≤ 1
    auto lo = 1.0, hi = 0.0;
    for (const auto i : sel)
        lo = std::min (lo, a[(std::size_t) i].p.value), hi = std::max (hi, a[(std::size_t) i].p.value);
    dLevel = std::clamp (dLevel, -lo, 1.0 - hi);
    // the times: the moved points (the first never), held by the points that stay
    std::vector<char> moves ((std::size_t) n, 0);
    for (const auto i : sel)
        if (i > 0)
            moves[(std::size_t) i] = 1;
    if (slide)
        for (int i = sel.back() + 1; i < n; ++i)
            moves[(std::size_t) i] = 1;
    auto low = -1.0e300, high = 1.0e300;
    for (int i = 1; i < n; ++i)
    {
        if (! moves[(std::size_t) i])
            continue;
        if (! moves[(std::size_t) i - 1])
            low = std::max (low, a[(std::size_t) i - 1].t - a[(std::size_t) i].t);
        if (i + 1 < n && ! moves[(std::size_t) i + 1])
            high = std::min (high, a[(std::size_t) i + 1].t - a[(std::size_t) i].t);
    }
    dt = std::clamp (dt, std::min (0.0, low), std::max (0.0, high));
    for (int i = 0; i < n; ++i)
    {
        if (moves[(std::size_t) i])
            a[(std::size_t) i].t += dt;
        if (isIn (sel, i))
            a[(std::size_t) i].p.value = std::clamp (a[(std::size_t) i].p.value + dLevel, 0.0, 1.0);
    }
    fromAbs (e, std::move (a));
}

void setLevels (fpc::Envelope& e, const std::vector<int>& points, double level)
{
    for (const auto i : sortedSelection (e, points))
        e.points[(std::size_t) i].value = std::clamp (level, 0.0, 1.0);
}

void pasteState (fpc::Envelope& e, const fpc::Envelope& copied)
{
    if (! editable (copied) || copied.points.empty())
        return;
    e.points = copied.points;
    for (int m = 0; m < 3; ++m)
        e.tail[(std::size_t) (tailMarkers + m)] = copied.tail[(std::size_t) (tailMarkers + m)];
}

std::optional<fpc::Envelope> readStateFile (const std::uint8_t* d, std::size_t size, const fpc::Envelope& into)
{
    const auto i32 = [d] (std::size_t at) {
        std::int32_t v;
        std::memcpy (&v, d + at, 4);
        return v;
    };
    constexpr std::size_t tailBytes = 9 * 4;
    if (d == nullptr || size < 12 + tailBytes || i32 (0) != 1)
        return std::nullopt;
    const auto version = i32 (4), count = i32 (8);
    if (version < 0 || version > 3 || count < 1 || count > 100000)
        return std::nullopt;
    const auto pointBytes = (std::size_t) (version < 2 ? 8 : 16) + (std::size_t) (version < 1 ? 4 : 8);
    if (12 + (std::size_t) count * pointBytes + tailBytes != size)
        return std::nullopt;
    auto e = into;
    e.unparsed.clear();
    e.points.assign ((std::size_t) count, {});
    auto pos = (std::size_t) 12;
    for (int i = 0; i < count; ++i)
    {
        auto& p = e.points[(std::size_t) i];
        if (version < 2)
        {
            float t, v;
            std::memcpy (&t, d + pos, 4);
            std::memcpy (&v, d + pos + 4, 4);
            p.time = t, p.value = v;
            pos += 8;
        }
        else
        {
            std::memcpy (&p.time, d + pos, 8);
            std::memcpy (&p.value, d + pos + 8, 8);
            pos += 16;
        }
        std::memcpy (&p.tension, d + pos, 4);
        if (version >= 1)
            std::memcpy (&p.type, d + pos + 4, 4);
        else
            p.type = i == 0 ? 0u : 0x01000000u;
        pos += version < 1 ? 4 : 8;
        if (! std::isfinite (p.time) || p.time < 0.0 || i == 0)
            p.time = 0.0;
        if (! std::isfinite (p.value))
            p.value = 0.0;
        p.value = std::clamp (p.value, 0.0, 1.0);
        if (! std::isfinite (p.tension))
            p.tension = 0.0f;
    }
    std::memcpy (e.tail.data(), d + pos, tailBytes);
    return e;
}

std::vector<std::uint8_t> writeStateFile (const fpc::Envelope& e)
{
    std::vector<std::uint8_t> out;
    const auto put = [&out] (const void* v, std::size_t n) {
        const auto* b = (const std::uint8_t*) v;
        out.insert (out.end(), b, b + n);
    };
    const std::int32_t head[3] { 1, 3, (std::int32_t) e.points.size() };
    put (head, sizeof (head));
    for (const auto& p : e.points)
    {
        put (&p.time, 8);
        put (&p.value, 8);
        put (&p.tension, 4);
        put (&p.type, 4);
    }
    put (e.tail.data(), 9 * 4);
    return out;
}

void makeAllLoop (fpc::Envelope& e)
{
    if (e.points.empty())
        return;
    e.points.push_back ({ 0.0, e.points.front().value, 0.0f, 2u });
    e.tail[(std::size_t) (tailMarkers + (int) loopStart)] = 0;
    e.tail[(std::size_t) (tailMarkers + (int) sustainPoint)] = (std::int32_t) e.points.size() - 1;
}

void flipLevels (fpc::Envelope& e) noexcept
{
    for (auto& p : e.points)
        p.value = 1.0 - std::clamp (p.value, 0.0, 1.0), p.tension = -p.tension;
}

void normalizeLevels (fpc::Envelope& e) noexcept
{
    if (e.points.empty())
        return;
    auto lo = e.points.front().value, hi = lo;
    for (const auto& p : e.points)
        lo = std::min (lo, p.value), hi = std::max (hi, p.value);
    if (hi - lo <= 1.0e-9)
        return;
    for (auto& p : e.points)
        p.value = (p.value - lo) / (hi - lo);
}

void makePointsSmooth (fpc::Envelope& e) noexcept
{
    for (int i = 0; i < count (e); ++i)
        setMode (e, i, 10); // (FL's "Smooth")
}

double levelAt (const fpc::Envelope& e, double t)
{
    if (e.points.empty())
        return 0.0;
    const FpcEnvelope played (e, false);
    for (int i = 1; i < count (e); ++i)
    {
        const auto a = startOf (e, i - 1), b = startOf (e, i);
        if (t <= b && b > a)
        {
            const auto x = std::clamp ((t - a) / (b - a), 0.0, 1.0);
            const auto from = e.points[(std::size_t) i - 1].value, to = e.points[(std::size_t) i].value;
            return std::clamp (from + (to - from) * (double) played.shape (i, x), 0.0, 1.0);
        }
    }
    return std::clamp (t <= 0.0 ? e.points.front().value : e.points.back().value, 0.0, 1.0);
}

void fromLevels (fpc::Envelope& e, const std::vector<float>& peaks, double span)
{
    span = std::max (0.25, span);
    std::vector<Abs> out;
    for (const auto& p : grossbeat::envelopeFromLevels (peaks)) // (over Gross Beat's bar: here over `span`)
    {
        Abs a;
        a.t = p.x / grossbeat::barBeats * span;
        a.p.value = std::clamp ((double) p.y, 0.0, 1.0);
        a.p.tension = p.tension;
        a.p.type = 0; // (FL's Single curve)
        out.push_back (a);
    }
    if (out.empty())
        return;
    fromAbs (e, std::move (out));
}
} // namespace lynx::fpcenv
