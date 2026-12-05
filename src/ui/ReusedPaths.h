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

inline bool reuse (juce::Graphics& g)
{
    return ui::paintCache() && dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) != nullptr;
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

inline void strokeShape (juce::Graphics& g, const juce::Path& shape, float lineThickness)
{
    // LowLevelGraphicsContext::strokePath: the stroke made at the context's pixel scale, then filled
    auto& stroke = scratch().stroke;
    juce::PathStrokeType (lineThickness).createStrokedPath (stroke, shape, {}, g.getInternalContext().getPhysicalPixelScaleFactor());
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
