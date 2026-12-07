#include "ui/CoachFind.h"

#include "ui/NativeChild.h"

namespace lynx::coach
{
juce::Component* findShowingIn (juce::Component& root, const Match& match, const juce::StringArray& skip)
{
    for (auto* c : root.getChildren())
    {
        if (skip.contains (c->getComponentID()) || ! c->isVisible())
            continue;
        if (! c->getLocalBounds().isEmpty() && match (*c)) // (its parents up to the window are visible: checked on the way down)
            return c;
        if (auto* inner = findShowingIn (*c, match, skip))
            return inner;
    }
    return nullptr;
}

juce::Component* findShowing (juce::Component& window, const Match& match, const juce::StringArray& skip)
{
    if (auto* c = findShowingIn (window, match, skip))
        return c;
    if (auto* peer = window.getPeer())
        for (auto* attached : nativechild::attachedChildren (peer->getNativeHandle()))
            if (attached != nullptr && attached->isVisible() && ! skip.contains (attached->getComponentID()))
                if (auto* c = match (*attached) ? attached : findShowingIn (*attached, match, skip))
                    return c;
    return nullptr;
}

juce::Rectangle<int> areaIn (juce::Component& window, juce::Component& c)
{
    auto* top = c.getTopLevelComponent();
    auto* main = window.getTopLevelComponent();
    if (top == nullptr || main == nullptr || top == main || ! nativechild::isAttached (*top))
        return window.getLocalArea (&c, c.getLocalBounds());
    return window.getLocalArea (main, top->getLocalArea (&c, c.getLocalBounds()) + top->getPosition());
}

bool asNativeWindows (const juce::Component& window)
{
    return nativechild::dockingEnabled() && window.getPeer() != nullptr;
}

bool attachFloater (juce::Component& c, juce::Component& window, juce::Rectangle<int> bounds, bool passThrough)
{
    if (auto* p = c.getParentComponent())
        p->removeChildComponent (&c);
    if (! nativechild::isAttached (c))
    {
        c.setAlwaysOnTop (false); // (a flag for siblings in one window; it would make a child window "topmost")
        c.setBounds (bounds);
        const auto flags = passThrough ? (int) juce::ComponentPeer::windowIgnoresMouseClicks : 0;
        if (! nativechild::attach (c, window, flags))
            return false;
        if (passThrough)
            nativechild::passInputThrough (c);
        nativechild::addFloater (c);
    }
    else
        nativechild::reattachIfNeeded (c, window);
    c.setVisible (true);
    return true;
}

void removeFromWindow (juce::Component& c)
{
    if (auto* p = c.getParentComponent())
        p->removeChildComponent (&c);
    if (nativechild::isAttached (c))
    {
        nativechild::removeFloater (c);
        nativechild::detach (c);
        c.setVisible (false);
    }
}
} // namespace lynx::coach
