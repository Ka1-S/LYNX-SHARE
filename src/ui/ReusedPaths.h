#pragma once

// Round 190vf (QUEUE-0.1.34 #16): Graphics::fillEllipse, drawEllipse, fillRoundedRectangle, drawRoundedRectangle and drawLine
// (with a thickness) as JUCE's software renderer draws them — the bodies of juce::LowLevelGraphicsContext, which the software
// renderer does not override — on paths kept between calls. JUCE builds a new juce::Path for every such call and grows it
// point by point (the stroke too): the Channel rack's automation buttons and the toolbar's rounded wells reallocated paths
// ~7,800 times per playhead frame (round 190tz). Here the paths keep their storage, so after the first calls nothing is
// allocated for them; the points, the stroke and the fill are JUCE's own, so the pixels are the same. A shape the clip region
// misses is skipped before any path is built (it would draw nothing). Other contexts (Direct2D, Core Graphics) have their own
// ellipse and rounded-rectangle drawing: there the calls go to juce::Graphics as before.
// LYNX_PAINT_CACHE=0 (diagnostics): straight to juce::Graphics.

#include <juce_graphics/juce_graphics.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <typeinfo>

#include "ui/PaintAB.h"

namespace lynx::ui::paths
{
namespace detail
{
struct Scratch
{
    juce::Path shape, stroke;
};

inline Scratch& scratch()
{
    thread_local Scratch s; // (a paint on another thread — a picture rendered off the message thread — has its own)
    return s;
}

// Is the context JUCE's software renderer? Asked per shape, so the answer is kept per context TYPE (round 190wa): a failing
// dynamic_cast walks the class hierarchy comparing type names, ~30 ns per call with the Windows build's C++ runtime (zig,
// x86_64-windows-gnu, libc++), where every window paints on Direct2D: thousands of shapes per Channel rack frame paid it
// (0.1.34 RC, Windows). typeid of a polymorphic object is one load from its vtable, and one dynamic type has one type_info
// object, so comparing the pointers gives exactly the dynamic_cast's answer for that type. One slot for the software
// renderer, a few for the other context types (Direct2D's window and image contexts); atomics, as pictures may be painted
// off the message thread. A slot overwritten by a race only costs one more dynamic_cast.
inline bool softwareRenderer (juce::LowLevelGraphicsContext& context)
{
    static std::atomic<const std::type_info*> software { nullptr };
    static std::atomic<const std::type_info*> others[4] {};
    static std::atomic<unsigned> nextOther { 0 };
    const auto* type = &typeid (context);
    if (type == software.load (std::memory_order_relaxed))
        return true;
    for (auto& o : others)
        if (type == o.load (std::memory_order_relaxed))
            return false;
    const auto isSoftware = dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&context) != nullptr;
    if (isSoftware)
        software.store (type, std::memory_order_relaxed);
    else
        others[nextOther.fetch_add (1, std::memory_order_relaxed) % 4].store (type, std::memory_order_relaxed);
    return isSoftware;
}

inline bool reuse (juce::Graphics& g)
{
    return ui::paintCache() && softwareRenderer (g.getInternalContext());
}

// the shape's pixels lie inside its bounds; a stroke's within half its thickness of them (a miter a little more)
inline bool visible (const juce::Graphics& g, juce::Rectangle<float> bounds, float margin)
{
    return g.clipRegionIntersects (bounds.expanded (margin).getSmallestIntegerContainer());
}

inline juce::Path& freshShape()
{
    auto& p = scratch().shape;
    p.clear(); // (keeps the storage)
    p.setUsingNonZeroWinding (true); // (as a new path)
    return p;
}

// Round 190ys: the strokes of the last shapes, each kept with the shape, thickness and pixel scale it was made from (64
// slots, chosen by the shape's bounds). A whole repaint strokes the same outlines at the same places again (the Playlist's
// clip outlines: ~11,000 instructions a clip to make each stroke); a shape equal point for point, at the same thickness
// and scale, gets the very stroke createStrokedPath would make, and JUCE's fillPath (fix 150: its edge table kept too)
// draws the same pixels.
struct KeptStroke
{
    juce::Path shape, stroke;
    juce::Rectangle<float> bounds;
    float thickness = -1.0f, scale = 0.0f;
};

inline const juce::Path& keptStroke (const juce::Path& shape, float lineThickness, float scale)
{
    thread_local std::array<KeptStroke, 64> kept;
    const auto b = shape.getBounds();
    std::uint32_t h = 2166136261u;
    for (const auto v : { b.getX(), b.getY(), b.getWidth(), b.getHeight(), lineThickness, scale })
    {
        std::uint32_t u;
        std::memcpy (&u, &v, sizeof (u));
        h = (h ^ u) * 16777619u;
    }
    auto& k = kept[(std::size_t) ((h ^ (h >> 16)) & 63u)];
    if (k.thickness == lineThickness && k.scale == scale && k.bounds == b && k.shape == shape)
        return k.stroke;
    k.shape = shape;
    k.bounds = b;
    k.thickness = lineThickness;
    k.scale = scale;
    juce::PathStrokeType (lineThickness).createStrokedPath (k.stroke, shape, {}, scale);
    return k.stroke;
}

inline void strokeShape (juce::Graphics& g, const juce::Path& shape, float lineThickness)
{
    // LowLevelGraphicsContext::strokePath: the stroke made at the context's pixel scale, then filled
    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    static const bool keep = [] { // (LYNX_STROKE_CACHE=0: made each time, for A/B)
        const auto* v = std::getenv ("LYNX_STROKE_CACHE");
        return v == nullptr || std::strcmp (v, "0") != 0;
    }();
    if (keep)
    {
        g.getInternalContext().fillPath (keptStroke (shape, lineThickness, scale), {});
        return;
    }
    auto& stroke = scratch().stroke;
    juce::PathStrokeType (lineThickness).createStrokedPath (stroke, shape, {}, scale);
    g.getInternalContext().fillPath (stroke, {});
}
} // namespace detail

inline void fillEllipse (juce::Graphics& g, juce::Rectangle<float> area)
{
    if (! detail::reuse (g))
    {
        g.fillEllipse (area);
        return;
    }
    if (! detail::visible (g, area, 1.0f))
        return;
    auto& p = detail::freshShape();
    p.addEllipse (area);
    g.getInternalContext().fillPath (p, {});
}

inline void drawEllipse (juce::Graphics& g, juce::Rectangle<float> area, float lineThickness)
{
    if (! detail::reuse (g))
    {
        g.drawEllipse (area, lineThickness);
        return;
    }
    if (! detail::visible (g, area, lineThickness + 2.0f))
        return;
    auto& p = detail::freshShape();
    if (juce::approximatelyEqual (area.getWidth(), area.getHeight()))
    {
        // (JUCE's way for a circle: two rings filled with the even-odd rule, no stroke)
        p.addEllipse (area.expanded (lineThickness * 0.5f));
        p.addEllipse (area.reduced (lineThickness * 0.5f));
        p.setUsingNonZeroWinding (false);
        g.getInternalContext().fillPath (p, {});
    }
    else
    {
        p.addEllipse (area);
        detail::strokeShape (g, p, lineThickness);
    }
}

inline void fillRoundedRectangle (juce::Graphics& g, juce::Rectangle<float> r, float cornerSize)
{
    if (! detail::reuse (g))
    {
        g.fillRoundedRectangle (r, cornerSize);
        return;
    }
    if (! detail::visible (g, r, 1.0f))
        return;
    auto& p = detail::freshShape();
    p.addRoundedRectangle (r, cornerSize);
    g.getInternalContext().fillPath (p, {});
}

inline void drawRoundedRectangle (juce::Graphics& g, juce::Rectangle<float> r, float cornerSize, float lineThickness)
{
    if (! detail::reuse (g))
    {
        g.drawRoundedRectangle (r, cornerSize, lineThickness);
        return;
    }
    if (! detail::visible (g, r, lineThickness + 2.0f))
        return;
    auto& p = detail::freshShape();
    p.addRoundedRectangle (r, cornerSize);
    detail::strokeShape (g, p, lineThickness);
}

// Round 190yn: Graphics::strokePath (path, PathStrokeType (thickness)) — a plain stroke, no transform — with the stroke's
// path kept between calls (JUCE's LowLevelGraphicsContext::strokePath makes a new one each time) and a path the clip
// region misses skipped
inline void strokePath (juce::Graphics& g, const juce::Path& path, float lineThickness)
{
    if (! detail::reuse (g))
    {
        g.strokePath (path, juce::PathStrokeType (lineThickness));
        return;
    }
    if (path.isEmpty() || ! detail::visible (g, path.getBounds(), lineThickness + 2.0f))
        return;
    detail::strokeShape (g, path, lineThickness);
}

// Round 190yn: Graphics::drawRect (Rectangle<int>, int) as four whole-pixel rectangles. JUCE's LowLevelGraphicsContext::drawRect
// (the software renderer's) fills its four sides as a RectangleList<float>, which the renderer turns into an edge table as
// tall as the whole rectangle and then clips: ~650 k instructions for a panel's 1 px frame even when a 14 px playhead
// strip is all that is repainted (round 190yn, --paintbench's playhead column). The same four rectangles (JUCE's
// removeFromTop / Bottom / Left / Right order), each filled once: the same pixels.
inline void drawRect (juce::Graphics& g, juce::Rectangle<int> r, int lineThickness)
{
    if (! detail::reuse (g))
    {
        g.drawRect (r, lineThickness);
        return;
    }
    auto& context = g.getInternalContext();
    for (const auto side : { r.removeFromTop (lineThickness), r.removeFromBottom (lineThickness), r.removeFromLeft (lineThickness),
                             r.removeFromRight (lineThickness) })
        if (! side.isEmpty())
            context.fillRect (side, false);
}

inline void drawLine (juce::Graphics& g, juce::Line<float> line, float lineThickness)
{
    if (! detail::reuse (g))
    {
        g.drawLine (line, lineThickness);
        return;
    }
    if (! detail::visible (g, juce::Rectangle<float> (line.getStart(), line.getEnd()), lineThickness + 2.0f))
        return;
    auto& p = detail::freshShape();
    p.addLineSegment (line, lineThickness);
    g.getInternalContext().fillPath (p, {});
}
} // namespace lynx::ui::paths
