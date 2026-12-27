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
#include <optional>

#if JUCE_LINUX || JUCE_BSD
namespace juce
{
void lynxWindowFrame (ComponentPeer&, BorderSize<int> physical); // (cmake/LynxPatchJuce.cmake, fix 730)
void lynxWindowKeepsCorner (ComponentPeer&);
}
#endif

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

// Issue #487: a frame (physical pixels) around one of LYNX's own windows, and what it depends on
struct FrameSeen
{
    std::optional<juce::BorderSize<int>> frame, announced; // (none: not known, no answer)
    int mainTitleBar = 0;
    double scale = 1.0;
    int putRightAfter = -1; // (ms after it was shown; -1: placed right at once)
    // (a main window without a title bar, in full screen say, tells nothing)
    bool sameDesktop (const FrameSeen& o) const { return announced == o.announced && scale == o.scale && (o.mainTitleBar == 0 || mainTitleBar == o.mainTitleBar); }
};

std::optional<FrameSeen>& lastSeen()
{
    static std::optional<FrameSeen> seen;
    return seen;
}

bool isNone (const juce::BorderSize<int>& frame) { return frame.getTopAndBottom() == 0 && frame.getLeftAndRight() == 0; }

// The frame the window will get. The window manager's announcement can't be relied on: GNOME answers "none" and then draws
// a title bar, Muffin at 200 % announces 82 px and draws 74. So, first the frame LYNX has seen on such a window of its own
// under the same conditions; then the announcement, unless the main window's title bar shows another height; then the
// main window's own frame. With none of these (the first window beside a main window without a title bar) the window is put
// right once it is on the screen; it is never hidden for that: a window nobody sees would still take clicks and keys.
FrameSeen frameToExpect (juce::ComponentPeer& peer, std::optional<juce::BorderSize<int>> announced)
{
    FrameSeen f;
    f.announced = announced;
    f.scale = peer.getPlatformScaleFactor();
    const auto around = x11::frameOf (mainWindowHandle(), true);
    f.mainTitleBar = around ? around->getTop() : 0;
    if (const auto& last = lastSeen(); last && last->sameDesktop (f))
        f.frame = last->frame;
    else
    {
        const auto* main = dynamic_cast<juce::ResizableWindow*> (mainWindowComponent());
        const auto differs = f.mainTitleBar > 0 && main != nullptr && ! main->isFullScreen() && announced && announced->getTop() != f.mainTitleBar;
        if (announced && ! isNone (*announced) && ! differs)
            f.frame = announced;
        else if (f.mainTitleBar > 0)
            f.frame = around;
    }
    return f;
}

// asks for the place again, also when JUCE holds it already
void moveTo (juce::Component& window, juce::Point<int> place)
{
    window.setTopLeftPosition (place.translated (1, 0));
    window.setTopLeftPosition (place);
}

// JUCE writes WM_NORMAL_HINTS again (position and size only) on every move or resize it asks for, and once more after
// the window's first paint (LinuxRepaintManager's forceSetBounds when it makes its image, no move message then): the
// limits follow the moves, and are checked a while after the window is shown
class SizeHintFollower final : public juce::ComponentListener,
                               private juce::Timer
{
public:
    explicit SizeHintFollower (juce::Component& w) : window (w) {}
    void componentMovedOrResized (juce::Component& c, bool, bool) override { applySizeHints (c); }
    void componentVisibilityChanged (juce::Component& c) override
    {
        if (! c.isVisible())
            return;
        watchAWhile();
        wanted = c.getPosition(); // (LYNX has placed it; the window manager has not had its say yet)
        shownAt = juce::Time::getMillisecondCounter();
    }
    // Issue #487: the frame the window was placed with, to be compared with the one it gets
    void expect (const FrameSeen& placedWith)
    {
        expected = placedWith;
        wanted = window.getPosition();
        shownAt = juce::Time::getMillisecondCounter();
        current.reset();
        drawn = false;
        changes = 0;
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
    // Issue #487: the real frame, known once the window is on the screen: remembered for the next windows, and a window
    // placed with another one is put where it was meant to be. Issue #582: a Cinnamon extension takes the title bar away
    // right after the window came up, so the frame is watched for a second.
    void compareFrame()
    {
        auto* peer = window.getPeer();
        if (! expected || peer == nullptr || ! window.isVisible())
            return;
        const auto now = juce::Time::getMillisecondCounter();
        const auto age = now - shownAt;
        const auto real = x11::frameOf (peer->getNativeHandle(), true);
        if ((! real || (isNone (*real) && ! drawn)) && age < 1500) // (GNOME says "none" for a moment; a window may really have none)
            return;
        if (! real)
            return expected.reset();
        drawn = true;
        if (! current || *current != *real)
        {
            changes += current ? 1 : 0;
            current = real;
            changedAt = now;
        }
        const auto wrong = ! expected->frame || *expected->frame != *real;
        if (wrong || changes > 0)
        {
            if (expected->frame && now - changedAt < 120)
                return; // (it may still change; with nothing known before, at once)
            changes = 0;
            if (wrong)
                juce::lynxWindowFrame (*peer, *real);
            if (wrong || window.getPosition() != wanted)
            {
                moveTo (window, wanted);
                applySizeHints (window);
                expected->putRightAfter = (int) age;
            }
            expected->frame = *real;
        }
        lastSeen() = expected;
        if (age > 1000)
            expected.reset();
    }
    void timerCallback() override
    {
        compareFrame();
        if (++ticks > 50) // (2 s)
            stopTimer();
        if (auto* peer = window.getPeer(); peer != nullptr && window.isVisible() && ! x11::hasSizeLimits (peer->getNativeHandle()))
            applySizeHints (window);
    }

    juce::Component& window;
    int ticks = 0;
    std::optional<FrameSeen> expected;
    std::optional<juce::BorderSize<int>> current; // (as last read, and since when)
    bool drawn = false;
    int changes = 0;
    juce::Point<int> wanted;
    juce::uint32 shownAt = 0, changedAt = 0;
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

// Issue #487: JUCE is told the frame the window will get before the window is shown, and asks for its place again with it
// (it subtracts the frame from the next request on).
void learnFrame (juce::Component& window)
{
    auto* peer = window.getPeer();
    if (peer == nullptr || (peer->getStyleFlags() & juce::ComponentPeer::windowHasTitleBar) == 0)
        return;
    if (frameKnown (*peer))
    {
        // hidden and shown again: a window manager that doesn't announce its frame may have moved it by that frame
        if (const auto& last = lastSeen(); last && (! last->announced || isNone (*last->announced)) && ! window.isVisible() && last->frame)
        {
            juce::lynxWindowFrame (*peer, *last->frame);
            moveTo (window, window.getPosition());
        }
        return;
    }
    static bool answeredOnce = false; // (the first request may wait for a busy window manager a little longer)
    const auto answered = x11::requestFrame (peer->getNativeHandle(), answeredOnce ? 60 : 150);
    answeredOnce = answeredOnce || answered;
    if (! secondaryTopLevel (window))
    {
        if (answered)
            moveTo (window, window.getPosition());
        return;
    }
    const auto expected = frameToExpect (*peer, x11::frameOf (peer->getNativeHandle(), false));
    if (! answered && ! expected.frame)
        return; // (no window manager, or one that says nothing: as JUCE has it)
    if (expected.frame)
    {
        juce::lynxWindowFrame (*peer, *expected.frame);
        moveTo (window, window.getPosition());
    }
    followSize (window);
    SizeHintFollower::all()[&window]->expect (expected);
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
    juce::lynxWindowKeepsCorner (*peer); // (issue #582: a new size never moves it)
    x11::setTransientDialog (peer->getNativeHandle(), mainWindowHandle(), (peer->getStyleFlags() & juce::ComponentPeer::windowHasTitleBar) == 0);
    applySizeHints (window);
    followSize (window);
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
    if (r.minMax)
        seen.largest = juce::jmax ((juce::int64) r.maxW + (r.hasFrame ? r.frameLeft + r.frameRight : 0), (juce::int64) r.maxH + (r.hasFrame ? r.frameTop + r.frameBottom : 0));
    seen.detail << "hints " << (r.minMax ? "" : "(no min/max) ") << r.minW << "x" << r.minH << " .. " << r.maxW << "x" << r.maxH << ", wanted "
                << l.min.x << "x" << l.min.y << " .. " << l.max.x << "x" << l.max.y;
    seen.frameKnown = frameKnown (*peer);
    if (r.hasFrame)
        seen.frame = { r.frameLeft, r.frameTop, r.frameRight, r.frameBottom };
    return seen;
}

bool frameAnnouncedForTest()
{
    const auto& last = lastSeen();
    return ! last || (last->announced && ! isNone (*last->announced));
}
juce::String frameNoteForTest()
{
    const auto text = [] (const std::optional<juce::BorderSize<int>>& f) { return f ? juce::String (f->getTop()) + "," + juce::String (f->getLeft()) : juce::String ("-"); };
    const auto& last = lastSeen();
    return last ? "announced " + text (last->announced) + ", got " + text (last->frame) + ", main window " + juce::String (last->mainTitleBar) + (last->putRightAfter < 0 ? juce::String() : ", put right after " + juce::String (last->putRightAfter) + " ms") : juce::String ("no frame seen");
}

void setTitleBarForTest (juce::Component& window, bool shown)
{
    if (auto* peer = window.getPeer())
        x11::setTitleBar (peer->getNativeHandle(), shown);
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
bool frameAnnouncedForTest() { return true; }
juce::String frameNoteForTest() { return {}; }
void setTitleBarForTest (juce::Component&, bool) {}
bool startMapSpyForTest() { return false; }
std::vector<MapSeen> stopMapSpyForTest() { return {}; }
void markSecondaryWindow (juce::Component&) {}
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
