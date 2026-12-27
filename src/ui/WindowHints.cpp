// Round 190xm (issues #487, #499): see ui/WindowHints.h.
#include "ui/WindowHints.h"

#include "ui/NativeChild.h"
#include "ui/WindowHintsX11.h"
#include "ui/WindowOwner.h"
#include "ui/WindowPlaces.h"

#include <algorithm>
#include <map>
#include <memory>

namespace lynx::windowhints
{
#if JUCE_LINUX || JUCE_BSD
namespace
{
// a top-level window of LYNX's other than the main window, with a frame of the window manager's (menus, tooltips and
// call-out boxes are override-redirect windows the window manager never sees; docked windows are child windows)
bool secondaryTopLevel (juce::Component& window)
{
    auto* peer = window.getPeer();
    if (peer == nullptr || &peer->getComponent() != &window || window.getParentComponent() != nullptr)
        return false;
    if ((peer->getStyleFlags() & juce::ComponentPeer::windowIsTemporary) != 0 || nativechild::isAttached (window))
        return false;
    auto* main = mainWindowComponent();
    return main != nullptr && main != &window && main->getPeer() != nullptr;
}

// what WM_NORMAL_HINTS should say now: JUCE's position and size, and the size limits JUCE's updateConstraints gives
// (fixed for a window that can't be resized; else its constrainer's, less the frame)
struct Limits
{
    juce::Rectangle<int> bounds;
    juce::Point<int> min, max;
};

Limits limitsOf (juce::Component& window, juce::ComponentPeer& peer)
{
    Limits l;
    l.bounds = juce::Desktop::getInstance().getDisplays().logicalToPhysical (peer.getBounds());
    // (JUCE never gives a Linux peer windowIsResizable: Desktop::supportsBorderlessNonClientResize is false there, and
    // the window draws its own resize border. A ResizableWindow says itself whether it can be resized.)
    auto* resizable = dynamic_cast<juce::ResizableWindow*> (&window);
    const auto canResize = resizable != nullptr ? resizable->isResizable() : (peer.getStyleFlags() & juce::ComponentPeer::windowIsResizable) != 0;
    if (! canResize)
    {
        l.min = l.max = { l.bounds.getWidth(), l.bounds.getHeight() };
        return l;
    }
    l.min = { 1, 1 };
    l.max = { 32767, 32767 };
    auto* c = resizable != nullptr && resizable->getConstrainer() != nullptr ? resizable->getConstrainer() : peer.getConstrainer();
    if (c != nullptr)
    {
        const auto frame = peer.getFrameSize();
        const auto factor = peer.getPlatformScaleFactor();
        l.min = { std::max (1, (int) (factor * c->getMinimumWidth()) - frame.getLeftAndRight()),
                  std::max (1, (int) (factor * c->getMinimumHeight()) - frame.getTopAndBottom()) };
        l.max = { std::max (l.min.x, (int) (factor * c->getMaximumWidth()) - frame.getLeftAndRight()),
                  std::max (l.min.y, (int) (factor * c->getMaximumHeight()) - frame.getTopAndBottom()) };
    }
    return l;
}

void applySizeHints (juce::Component& window)
{
    if (auto* peer = window.getPeer(); peer != nullptr && secondaryTopLevel (window))
    {
        const auto l = limitsOf (window, *peer);
        x11::setSizeHints (peer->getNativeHandle(), l.bounds, l.min, l.max);
    }
}

// JUCE writes WM_NORMAL_HINTS again (position and size only) on every move or resize it asks for, and once more after
// the window's first paint (LinuxRepaintManager's forceSetBounds when it makes its image, no move message then): the
// limits follow the moves, and are checked a while after the window is shown or resized
class SizeHintFollower final : public juce::ComponentListener,
                               private juce::Timer
{
public:
    explicit SizeHintFollower (juce::Component& w) : window (w) {}
    void componentMovedOrResized (juce::Component& c, bool, bool resized) override
    {
        applySizeHints (c);
        if (resized && c.isVisible())
            watchAWhile(); // (round 192a: a paint after the resize could send the place again, without the limits; since JUCE fix 663 only the first one)
    }
    void componentVisibilityChanged (juce::Component& c) override
    {
        if (c.isVisible())
            watchAWhile();
    }
    void componentBeingDeleted (juce::Component& c) override
    {
        stopTimer();
        c.removeComponentListener (this);
        all().erase (&c); // deletes this
    }
    void watchAWhile()
    {
        ticks = 0;
        startTimer (40);
    }
    static std::map<juce::Component*, std::unique_ptr<SizeHintFollower>>& all()
    {
        static std::map<juce::Component*, std::unique_ptr<SizeHintFollower>> list;
        return list;
    }

private:
    void timerCallback() override
    {
        if (++ticks > 50) // (2 s)
            stopTimer();
        if (auto* peer = window.getPeer(); peer != nullptr && window.isVisible() && ! x11::hasSizeLimits (peer->getNativeHandle()))
            applySizeHints (window);
    }

    juce::Component& window;
    int ticks = 0;
};

void followSize (juce::Component& window)
{
    auto& list = SizeHintFollower::all();
    if (list.count (&window) != 0)
        return;
    auto follower = std::make_unique<SizeHintFollower> (window);
    window.addComponentListener (follower.get());
    if (window.isVisible())
        follower->watchAWhile();
    list[&window] = std::move (follower);
}

bool frameKnown (juce::ComponentPeer& peer)
{
    const auto frame = peer.getFrameSizeIfPresent();
    return frame && (frame->getTopAndBottom() != 0 || frame->getLeftAndRight() != 0);
}

// Issue #487: JUCE learns the frame the window manager will give the window before the window is shown. JUCE reads
// _NET_FRAME_EXTENTS after each of its own position requests and uses it from the next one on, so the window is moved
// by a pixel and back once the window manager has answered.
void learnFrame (juce::Component& window)
{
    auto* peer = window.getPeer();
    if (peer == nullptr || (peer->getStyleFlags() & juce::ComponentPeer::windowHasTitleBar) == 0 || frameKnown (*peer))
        return;
    static bool answeredOnce = false; // (the first request may wait for a busy window manager a little longer)
    if (! x11::requestFrame (peer->getNativeHandle(), answeredOnce ? 60 : 150))
        return;
    answeredOnce = true;
    const auto bounds = window.getBounds();
    window.setBounds (bounds.translated (1, 0));
    window.setBounds (bounds);
}
} // namespace

void markSecondaryWindow (juce::Component& window)
{
    if (! x11::available() || ! secondaryTopLevel (window))
        return;
    auto* peer = window.getPeer();
    const auto stamp = (juce::int64) (juce::pointer_sized_int) peer;
    if ((juce::int64) window.getProperties().getWithDefault ("lynxHintsPeer", 0) == stamp)
        return;
    window.getProperties().set ("lynxHintsPeer", stamp);
    x11::setTransientDialog (peer->getNativeHandle(), mainWindowHandle(), (peer->getStyleFlags() & juce::ComponentPeer::windowHasTitleBar) == 0);
    applySizeHints (window);
    followSize (window);
}

void resizableChanged (juce::Component& window)
{
    if (x11::available())
        applySizeHints (window);
}

void prepare (juce::Component& window, const juce::String& placeKey)
{
    if (! x11::available())
        return;
    auto addedNow = false;
    if (! window.isOnDesktop() && window.getParentComponent() == nullptr)
        if (auto* top = dynamic_cast<juce::TopLevelWindow*> (&window))
        {
            top->addToDesktop();
            addedNow = true;
        }
    auto* peer = window.getPeer();
    if (peer == nullptr || &peer->getComponent() != &window)
        return;
    // a window that was on the desktop while hidden may have been mapped by JUCE already (LinuxComponentPeer::toFront,
    // from recreateDesktopWindow): it is shown again below, by the caller, with its hints and at its place
    if (! addedNow && ! window.isVisible() && secondaryTopLevel (window))
        x11::withdraw (peer->getNativeHandle());
    markSecondaryWindow (window);
    if (placeKey.isNotEmpty())
        windowplaces::placeOwnWindow (window, placeKey);
    learnFrame (window);
    applySizeHints (window);
}

Seen seenForTest (juce::Component& window)
{
    Seen seen;
    auto* peer = window.getPeer();
    if (peer == nullptr || ! x11::available())
        return seen;
    const auto r = x11::read (peer->getNativeHandle(), mainWindowHandle());
    seen.transientForMain = r.transientForParent;
    seen.dialogType = r.dialogType;
    seen.fixedSize = r.fixedSize;
    const auto l = limitsOf (window, *peer);
    seen.sizeHintsMatch = r.minMax && r.minW == l.min.x && r.minH == l.min.y && r.maxW == l.max.x && r.maxH == l.max.y;
    seen.detail << "hints " << (r.minMax ? "" : "(no min/max) ") << r.minW << "x" << r.minH << " .. " << r.maxW << "x" << r.maxH << ", wanted "
                << l.min.x << "x" << l.min.y << " .. " << l.max.x << "x" << l.max.y;
    seen.frameKnown = frameKnown (*peer);
    if (r.hasFrame)
        seen.frame = { r.frameLeft, r.frameTop, r.frameRight, r.frameBottom };
    return seen;
}

bool startMapSpyForTest() { return x11::startMapSpy(); }
std::vector<MapSeen> stopMapSpyForTest()
{
    std::vector<MapSeen> out;
    for (const auto& m : x11::stopMapSpy())
        out.push_back ({ (void*) m.window, m.bounds, m.last });
    return out;
}
#else
bool startMapSpyForTest() { return false; }
std::vector<MapSeen> stopMapSpyForTest() { return {}; }
void markSecondaryWindow (juce::Component&) {}
void resizableChanged (juce::Component&) {}
void prepare (juce::Component&, const juce::String&) {}
Seen seenForTest (juce::Component&) { return {}; }
#endif

bool fillsItsScreen (juce::Component& window)
{
    auto* peer = window.getPeer();
    if (auto* w = dynamic_cast<juce::ResizableWindow*> (&window); w != nullptr && (w->isFullScreen() || w->isMinimised()))
        return true;
    if (peer == nullptr)
        return false;
   #if JUCE_LINUX || JUCE_BSD
    if (x11::available() && x11::isMaximised (peer->getNativeHandle())) // (JUCE hears nothing of the window manager's)
        return true;
   #endif
    const auto frame = peer->getFrameSizeIfPresent();
    const auto bounds = frame ? frame->addedTo (window.getScreenBounds()) : window.getScreenBounds();
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (bounds);
    return display != nullptr && (bounds.getWidth() >= display->userArea.getWidth() - 8 || bounds.getHeight() >= display->userArea.getHeight() - 8);
}

void setTitle (juce::Component& window, const juce::String& title, bool again)
{
    const auto changed = window.getName() != title;
    window.setName (title); // (JUCE: the peer's title, X11 WM_NAME)
   #if JUCE_LINUX || JUCE_BSD
    if (auto* peer = window.getPeer(); peer != nullptr && &peer->getComponent() == &window && x11::available() && (changed || again))
    {
        if (! changed)
            peer->setTitle (title); // (WM_NAME written again: a property change the window manager sees)
        x11::setName (peer->getNativeHandle(), title);
    }
   #else
    juce::ignoreUnused (changed, again);
   #endif
}

juce::String titleSeenForTest (juce::Component& window)
{
   #if JUCE_LINUX || JUCE_BSD
    if (auto* peer = window.getPeer(); peer != nullptr && x11::available())
        return x11::readNames (peer->getNativeHandle());
   #else
    juce::ignoreUnused (window);
   #endif
    return {};
}

void show (juce::Component& window, const juce::String& placeKey)
{
    prepare (window, placeKey);
    window.setVisible (true);
}

juce::DialogWindow* launchAsync (juce::DialogWindow::LaunchOptions& options)
{
    auto* dialog = options.create(); // (as JUCE's launchAsync)
    prepare (*dialog);
    dialog->enterModalState (true, nullptr, true);
    return dialog;
}
} // namespace lynx::windowhints
