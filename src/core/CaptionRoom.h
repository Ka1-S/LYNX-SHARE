#pragma once

// Round 190zp-a (text-fit gate, the plugin editors' generic captions): the room a caption that does not fit its box may
// take beside it. FL's own faces print a knob's caption wider than the knob where the panel has room ("START PHASE" over
// a 29 px knob); LYNX's generic editors kept each caption inside its item and cut it with "…" at the 7 px floor.
//
// The caption box grows, only sideways, up to halfway to the nearest item on each side whose rectangle shares the
// caption's rows (two neighbours that both grow never meet), inside `bounds` (the editor) and inside the section around
// the item, and at most `maxGrow` px past the item's own sides (the editors' partial repaints redraw an item with a
// margin around it). A centred caption grows evenly (its centre stays); a left / right aligned one grows only away from
// its edge. The box is never made narrower than the one given. JUCE-free (unit tests: tests/Look190zpATests.inc).

#include <algorithm>

namespace lynx::captionroom
{
struct Box
{
    float left = 0, top = 0, right = 0, bottom = 0;
    float width() const noexcept { return right - left; }
    float centreX() const noexcept { return (left + right) * 0.5f; }
    bool contains (float x, float y) const noexcept { return x >= left && x < right && y >= top && y < bottom; }
};

enum class Align
{
    left,
    centre,
    right
};

// `forEachOther (visit)` calls visit (box, isSection) for every OTHER item drawn now (hidden ones left out).
template <typename ForEachOther>
Box widen (Box caption, Box own, Box bounds, float maxGrow, float pad, Align align, ForEachOther&& forEachOther)
{
    auto left = bounds.left + pad, right = bounds.right - pad;
    const auto cx = own.centreX(), cy = (own.top + own.bottom) * 0.5f;
    const auto top = caption.top + 1.0f, bottom = caption.bottom - 1.0f;
    forEachOther ([&] (Box other, bool section) {
        if (other.contains (cx, cy))
        {
            if (section) // the box around the item: its caption stays inside
            {
                left = std::max (left, other.left + pad);
                right = std::min (right, other.right - pad);
            }
            return; // (an item drawn over this one, e.g. a display behind a knob, is no neighbour)
        }
        if (other.bottom <= top || other.top >= bottom)
            return; // not on the caption's rows
        if (other.right <= cx)
            left = std::max (left, (other.right + own.left) * 0.5f + pad * 0.5f);
        else if (other.left >= cx)
            right = std::min (right, (other.left + own.right) * 0.5f - pad * 0.5f);
    });
    left = std::min (caption.left, std::max (left, own.left - maxGrow));
    right = std::max (caption.right, std::min (right, own.right + maxGrow));
    if (align == Align::left)
        caption.right = right;
    else if (align == Align::right)
        caption.left = left;
    else
    {
        const auto half = std::max (caption.width() * 0.5f, std::min (caption.centreX() - left, right - caption.centreX()));
        const auto c = caption.centreX();
        caption.left = c - half;
        caption.right = c + half;
    }
    return caption;
}
} // namespace lynx::captionroom
