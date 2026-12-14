#pragma once

// Round 190zb (audit F-midiLearn:4.5:a0b90c): FL Studio's "Note on velocity mapping" curve. FL's Options › MIDI has, beside
// "Link note on velocity to", a button "Edit mapping curve" (DFM TMIDIForm NoteOnVelCurveBtn, hint "|Edit mapping curve";
// ReleaseVelCurveBtn the same for the release velocity) whose handler (FLEngine 0x1366d70) opens the "Mapping" window
// (DFM TEnvMapForm: an envelope editor 225 × 243 at the top, Reset at the left and Accept at the right under it; FLEngine
// 0xfe0650 creates it modal) captioned "Note on velocity mapping" / "Release velocity mapping". The curve is one of FL's
// envelopes (the shipped defaults System\Config\Mapping\Vel curve 0.env / 1.env hold two points, (0, 0) and (1, 1): a
// straight line); every incoming note-on velocity goes through it. This is the curve as LYNX keeps it: points (x, y,
// tension) from x = 0 to x = 1, each segment shaped by FL's single-curve law (core/FlCurve.h) with the tension of the
// point that ends it. LYNX's own velocity box (Soft / Hard / Fixed) applies after it. No JUCE: tests/Midi190zbaTests.inc.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "core/FlCurve.h"

namespace lynx::velmap
{
struct Point
{
    float x = 0.0f, y = 0.0f, tension = 0.0f; // tension −1…1: the curve of the segment that ends here
    bool operator== (const Point&) const = default;
};

inline std::vector<Point> straight() { return { { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } }; }
constexpr int maxPoints = 64;

// A curve as the settings keep it (an empty list = the straight line).
inline std::vector<Point> fromPrefs (const std::vector<std::array<float, 3>>& saved)
{
    std::vector<Point> p;
    for (const auto& s : saved)
        p.push_back ({ std::clamp (s[0], 0.0f, 1.0f), std::clamp (s[1], 0.0f, 1.0f), std::clamp (s[2], -1.0f, 1.0f) });
    std::stable_sort (p.begin(), p.end(), [] (const Point& a, const Point& b) { return a.x < b.x; });
    if (p.size() < 2 || p.size() > (std::size_t) maxPoints)
        return straight();
    p.front().x = 0.0f;
    p.back().x = 1.0f;
    return p;
}
inline bool isStraight (const std::vector<Point>& p) { return p == straight(); }
inline std::vector<std::array<float, 3>> toPrefs (const std::vector<Point>& p)
{
    std::vector<std::array<float, 3>> out;
    if (isStraight (p))
        return out;
    for (const auto& q : p)
        out.push_back ({ q.x, q.y, q.tension });
    return out;
}

// The curve's value at x (0…1).
inline float evaluate (const std::vector<Point>& p, float x)
{
    if (p.empty())
        return std::clamp (x, 0.0f, 1.0f);
    x = std::clamp (x, 0.0f, 1.0f);
    if (x <= p.front().x)
        return p.front().y;
    for (std::size_t i = 1; i < p.size(); ++i)
        if (x <= p[i].x)
        {
            const auto& a = p[i - 1];
            const auto& b = p[i];
            const auto span = b.x - a.x;
            if (span <= 1.0e-6f)
                return b.y;
            const auto shape = (float) flcurve::shape (flcurve::singleCurve, b.tension, (double) ((x - a.x) / span));
            return std::clamp (a.y + (b.y - a.y) * shape, 0.0f, 1.0f);
        }
    return p.back().y;
}

// The table the MIDI thread reads: entry v (1…127) is the mapped velocity of a note-on with velocity v (never below 1/127:
// a note-on stays a note-on); entry 0 stays 0.
inline std::array<float, 128> table (const std::vector<Point>& p)
{
    std::array<float, 128> t {};
    for (int v = 1; v < 128; ++v)
        t[(std::size_t) v] = std::max (1.0f / 127.0f, evaluate (p, (float) v / 127.0f));
    return t;
}

// --- editing (the Mapping window) -------------------------------------------------------------------------------------
// A new point at (x, y) between its neighbours (never before the first or after the last); its index, -1 when full.
inline int addPoint (std::vector<Point>& p, float x, float y)
{
    if ((int) p.size() >= maxPoints || p.size() < 2)
        return -1;
    x = std::clamp (x, 0.0f, 1.0f);
    std::size_t at = 1;
    while (at < p.size() - 1 && p[at].x <= x)
        ++at;
    p.insert (p.begin() + (std::ptrdiff_t) at, Point { x, std::clamp (y, 0.0f, 1.0f), 0.0f });
    return (int) at;
}
// The first and the last point stay (the curve spans 0…1).
inline bool removePoint (std::vector<Point>& p, int i)
{
    if (i <= 0 || i >= (int) p.size() - 1)
        return false;
    p.erase (p.begin() + i);
    return true;
}
// Moves a point: the first stays at x 0, the last at x 1, the others between their neighbours.
inline void movePoint (std::vector<Point>& p, int i, float x, float y)
{
    if (i < 0 || i >= (int) p.size())
        return;
    auto& q = p[(std::size_t) i];
    q.y = std::clamp (y, 0.0f, 1.0f);
    if (i == 0)
        q.x = 0.0f;
    else if (i == (int) p.size() - 1)
        q.x = 1.0f;
    else
        q.x = std::clamp (x, p[(std::size_t) (i - 1)].x, p[(std::size_t) (i + 1)].x);
}
inline void setTension (std::vector<Point>& p, int i, float tension)
{
    if (i > 0 && i < (int) p.size())
        p[(std::size_t) i].tension = std::clamp (tension, -1.0f, 1.0f);
}
} // namespace lynx::velmap
