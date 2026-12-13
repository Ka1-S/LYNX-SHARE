#include "core/FpcEnvelopeEdit.h"

// Issue #472 (round 190xm): see the header. Clean-room.

#include <algorithm>
#include <cmath>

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
} // namespace lynx::fpcenv
