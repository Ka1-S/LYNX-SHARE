#pragma once

// Round 190y7 (0.1.35 performance part 4), from the Playlist's rollup 0.1.30 check: a view, or one of its parents, lies
// wholly under a LATER, visible, opaque sibling (a maximised panel's frame over the other panels): a repaint of it would
// only make that sibling paint the same pixels again, so live repaints (a playhead step, a light) can wait until it shows.
// A template over the component type so the rule is checked without a window (tests/Perf190y7Tests.inc); the app calls
// it through ui::hiddenBehindOpaque (ui/ShotShowing.h) with juce::Component.
// `C` needs getParentComponent(), getIndexOfChildComponent(), getNumChildComponents(), getChildComponent(), isVisible(),
// isOpaque() and getBounds() (its parent's coordinates) with a contains() of the same rectangle type.

namespace lynx::covered
{
template <typename C>
bool behindOpaqueSibling (const C& c)
{
    for (const auto* a = &c; a->getParentComponent() != nullptr; a = a->getParentComponent())
    {
        const auto* parent = a->getParentComponent();
        for (int i = parent->getIndexOfChildComponent (a) + 1; i < parent->getNumChildComponents(); ++i)
            if (const auto* s = parent->getChildComponent (i); s->isVisible() && s->isOpaque() && s->getBounds().contains (a->getBounds()))
                return true;
    }
    return false;
}
} // namespace lynx::covered
