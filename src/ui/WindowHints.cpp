// Round 190xm (issues #487, #499): see ui/WindowHints.h.
#include "ui/WindowHints.h"

#include "core/WindowSizeLimits.h"
#include "ui/NativeChild.h"
#include "ui/WindowHintsX11.h"
#include "ui/WindowOwner.h"
#include "ui/WindowPlaces.h"

#include <algorithm>
#include <map>
#include <memory>

namespace lynx::windowhints
{
// COSMIC by name, because its compositor (Smithay) doesn't report its frames; once it sets _NET_FRAME_EXTENTS, namedBySystem
// covers it and this can go.
bool wantsSystemBar (const juce::String& windowManagerName) { return windowManagerName.containsIgnoreCase ("smithay"); }

bool systemBarOnDialogs()
{
    if (systemBarForTest >= 0)
        return systemBarForTest != 0;
   #if JUCE_LINUX || JUCE_BSD
    return wantsSystemBar (x11::windowManagerName());
   #else
    return false;
   #endif
}

namespace
{
const juce::Identifier frameTitle ("lynxFrameTitle");
#if JUCE_LINUX || JUCE_BSD
// what the window manager did with the last window that asked for no title bar (a new window manager: unknown again)
struct FramesSeen
{
    juce::String manager;
    bool titled = false, silent = false; // (silent: it reported nothing for one, so no window waits for it again)
};
FramesSeen& framesSeen()
{
    static FramesSeen seen;
    if (const auto name = x11::windowManagerName(); name != seen.manager)
        seen = { name, false, false };
    return seen;
}

void applyFrameTitle (juce::Component& window, bool titled)
{
    if ((bool) window.getProperties()[frameTitle] == titled)
        return;
    window.getProperties().set (frameTitle, titled);
    window.lookAndFeelChanged(); // (the dialogs lay themselves out again there)
}

// true: the window manager has said what frame the window has
bool readFrameTitle (juce::Component& window, int waitMs)
{
    auto* peer = window.getPeer();
    int top = 0, bottom = 0;
    if (peer == nullptr || ! x11::frameReported (peer->getNativeHandle(), waitMs, top, bottom))
        return false;
    const auto titled = isTitleBar (top, bottom);
    framesSeen().titled = titled;
    applyFrameTitle (window, titled);
    return true;
}

void lookAgain (juce::Component::SafePointer<juce::Component> window, int looks)
{
    juce::Timer::callAfterDelay (100, [window, looks] {
        if (window != nullptr && window->isShowing() && ! readFrameTitle (*window, 0) && looks > 1)
            lookAgain (window, looks - 1);
    });
}
#endif
} // namespace

bool namedBySystem (const juce::Component& window)
{
    if (const auto* top = dynamic_cast<const juce::TopLevelWindow*> (&window); top != nullptr && top->isUsingNativeTitleBar())
        return true;
   #if JUCE_LINUX || JUCE_BSD
    if (! x11::available())
        return false;
    auto& props = const_cast<juce::Component&> (window).getProperties();
    if (! props.contains (frameTitle))
        props.set (frameTitle, framesSeen().titled);
    return (bool) props[frameTitle];
   #else
    return false;
   #endif
}

void checkFrame (juce::Component& window, int waitMs)
{
   #if JUCE_LINUX || JUCE_BSD
    auto* top = dynamic_cast<juce::TopLevelWindow*> (&window);
    if (top == nullptr || top->isUsingNativeTitleBar() || ! x11::available() || ! top->isOnDesktop() || ! top->isVisible())
        return;
    auto& seen = framesSeen();
    if (readFrameTitle (window, seen.silent ? 0 : waitMs))
        return;
    seen.silent = true;
    if (x11::reportsFrames())
        lookAgain (&window, 10); // (1 s)
   #else
    juce::ignoreUnused (window, waitMs);
   #endif
}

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
    auto* c = resizable != nullptr && resizable->getConstrainer() != nullptr ? resizable->getConstrainer() : peer.getConstrainer();
    const juce::ComponentBoundsConstrainer noLimits;
    const auto& limits = c != nullptr ? *c : noLimits;
    const auto frame = peer.getFrameSize();
    const auto factor = peer.getPlatformScaleFactor();
    // (issue #581: never above X11's largest window, the frame included)
    const auto width = windowlimits::forWindow (limits.getMinimumWidth(), limits.getMaximumWidth(), factor, frame.getLeftAndRight());
    const auto height = windowlimits::forWindow (limits.getMinimumHeight(), limits.getMaximumHeight(), factor, frame.getTopAndBottom());
    l.min = { width.least, height.least };
    l.max = { width.most, height.most };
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

namespace
{
// Round 192b (Q59): one of LYNX's windows is "always on top" (a pinned plugin window): a dialog that is not came up behind it
bool aWindowIsOnTop (const juce::Component* but = nullptr)
{
    std::vector<void*> windows;
    auto& desktop = juce::Desktop::getInstance();
    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* c = desktop.getComponent (i); c != nullptr && c != but && c->isShowing())
            if (auto* peer = c->getPeer(); peer != nullptr && (peer->getStyleFlags() & juce::ComponentPeer::windowIsTemporary) == 0)
                windows.push_back (peer->getNativeHandle());
    return x11::anyOnTop (windows);
}
} // namespace

void setDialogOwner (juce::Component& dialog, juce::Component& owner)
{
    auto *peer = dialog.getPeer(), *above = owner.getPeer();
    if (peer != nullptr && above != nullptr && x11::available())
        x11::setTransientDialog (peer->getNativeHandle(), above->getNativeHandle(), (peer->getStyleFlags() & juce::ComponentPeer::windowHasTitleBar) == 0);
    if (peer != nullptr && x11::available() && aWindowIsOnTop (&dialog))
        x11::keepOnTop (peer->getNativeHandle());
}

namespace
{
void lookForDialogProgram (juce::Component::SafePointer<juce::Component> owner, std::weak_ptr<const DialogProcesses> wanted, int looks)
{
    juce::Timer::callAfterDelay (100, [owner, wanted = std::move (wanted), looks] {
        auto* peer = owner != nullptr ? owner->getPeer() : nullptr;
        const auto processes = wanted.lock();
        if (processes != nullptr && peer != nullptr && x11::available() && ! x11::tieDialogProgram (peer->getNativeHandle(), processes->ids, aWindowIsOnTop()) && looks > 1)
            lookForDialogProgram (owner, wanted, looks - 1);
    });
}
} // namespace

std::vector<unsigned long> childProcesses() { return x11::childProcesses(); }
void followDialogProgram (juce::Component& owner, std::weak_ptr<const DialogProcesses> wanted) { lookForDialogProgram (&owner, std::move (wanted), 150); }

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
    if (r.minMax)
        seen.largest = juce::jmax ((juce::int64) r.maxW + (r.hasFrame ? r.frameLeft + r.frameRight : 0), (juce::int64) r.maxH + (r.hasFrame ? r.frameTop + r.frameBottom : 0));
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
void setDialogOwner (juce::Component&, juce::Component&) {}
std::vector<unsigned long> childProcesses() { return {}; }
void followDialogProgram (juce::Component&, std::weak_ptr<const DialogProcesses>) {}
void markSecondaryWindow (juce::Component&) {}
void resizableChanged (juce::Component&) {}
void prepare (juce::Component&, const juce::String&) {}
Seen seenForTest (juce::Component&) { return {}; }
#endif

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

int motifItemsForTest (juce::Component& window)
{
   #if JUCE_LINUX || JUCE_BSD
    if (auto* peer = window.getPeer(); peer != nullptr && x11::available())
        return x11::motifItems (peer->getNativeHandle());
   #else
    juce::ignoreUnused (window);
   #endif
    return 0;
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
