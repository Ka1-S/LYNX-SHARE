// Round 190xm (issues #487, #499): see ui/WindowHints.h.
#include "ui/WindowHints.h"

#include "core/WindowSizeLimits.h"
#include "ui/NativeChild.h"
#include "ui/WindowHintsX11.h"
#include "ui/WindowOwner.h"
#include "ui/WindowPlaces.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <vector>
#include <optional>
#include <utility>

#if JUCE_LINUX || JUCE_BSD
namespace juce
{
void lynxWindowFrame (ComponentPeer&, BorderSize<int> physical); // (cmake/LynxPatchJuce.cmake, fix 730)
void lynxWindowKeepsCorner (ComponentPeer&);
int lynxPicturesMade (ComponentPeer&);
}
#endif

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

// Issue #487: a frame (physical pixels) around one of LYNX's own windows, and what it depends on
struct FrameSeen
{
    std::optional<juce::BorderSize<int>> frame, announced; // (none: not known, no answer)
    int mainTitleBar = 0;
    double scale = 1.0;
    int putRightAfter = -1; // (ms after it was shown; -1: placed right at once)
    // (`now` tells nothing with a main window without a title bar, in full screen say, nor with no announcement: a busy window
    // manager answered too late)
    bool sameDesktop (const FrameSeen& now) const { return (! now.announced || announced == now.announced) && scale == now.scale && (now.mainTitleBar == 0 || mainTitleBar == now.mainTitleBar); }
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
    void componentMovedOrResized (juce::Component& c, bool, bool) override
    {
        applySizeHints (c);
        watchScale();
        if (const juce::Point<int> size (c.getWidth(), c.getHeight()); shownAt != 0 && grownAt == 0 && size != wantedSize) // (this opening's first other size)
        {
            grownAt = juce::Time::getMillisecondCounter();
            grownTo = size;
        }
    }
    void componentVisibilityChanged (juce::Component& c) override
    {
        if (! c.isVisible())
            return;
        watchAWhile();
        beginOpening(); // (LYNX has placed it; the window manager has not had its say yet)
    }
    // Issue #487: the frame the window was placed with, to be compared with the one it gets
    void expect (const FrameSeen& placedWith)
    {
        expected = placedWith;
        guessed = placedWith.frame.has_value();
        beginOpening();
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
    void beginOpening()
    {
        wanted = window.getPosition();
        wantedSize = { window.getWidth(), window.getHeight() };
        shownAt = changedAt = juce::Time::getMillisecondCounter();
        grownAt = 0;
        drawn = corrected = trimmed = false;
        corrections = 0;
        framesBefore.clear();
    }
    // Issue #487: the real frame, known once the window is on the screen: remembered for the next windows. A window
    // placed with another one is off by the difference, and is put where it was meant to be: once for a frame, twice per opening
    // at most, and only when it is off by just that: by the frame it was placed with, or by one it had for a moment (LYNX's first
    // picture sends the place again, less the frame of that moment: a title bar an extension takes away 150 ms later). A window
    // that is anywhere else was put there by the user or by the window manager (a tiling one, or one that keeps it above its
    // panel), and stays. Issue #582: a Cinnamon extension or devilspie2 takes the title bar away just after the window came up. So
    // a window placed with a frame LYNX knew is looked at once that frame has settled; the first one of all, placed without any,
    // at once.
    void compareFrame()
    {
        auto* peer = window.getPeer();
        if (! expected || peer == nullptr || ! window.isVisible())
            return;
        const auto now = juce::Time::getMillisecondCounter();
        const auto age = now - shownAt;
        const auto late = age >= 1500;
        const auto real = x11::frameOf (peer->getNativeHandle(), true);
        if (real && (drawn || late || ! isNone (*real))) // (GNOME says "none" for a moment; a window may really have none)
        {
            drawn = true;
            const auto placedWith = expected->frame.value_or (juce::BorderSize<int>());
            if (*real != placedWith)
            {
                juce::lynxWindowFrame (*peer, *real);
                changedAt = now;
                framesBefore.push_back (placedWith);
                corrected = corrections >= 2; // (put right for a title bar that was there for a moment only: once more)
            }
            expected->frame = *real;
            const auto settled = ! guessed || (age >= 400 && now - changedAt >= 120);
            if (const auto pixels = peer->getPlatformScaleFactor() * juce::Desktop::getInstance().getGlobalScaleFactor(); settled && ! corrected && isOffByAFrame (*real, pixels))
            {
                corrected = true;
                ++corrections;
                moveTo (window, wanted);
                applySizeHints (window);
                expected->putRightAfter = (int) age;
            }
            if (const auto pixels = peer->getPlatformScaleFactor() * juce::Desktop::getInstance().getGlobalScaleFactor(); settled && ! trimmed && isLargerByAFrame (*real, pixels))
            {
                trimmed = true;
                window.setSize (wantedSize.x, wantedSize.y);
                applySizeHints (window);
            }
            if (const auto& last = lastSeen(); last && ! expected->announced && last->scale == expected->scale)
                expected->announced = last->announced; // (no answer this time: the last one stays)
            lastSeen() = expected;
        }
        if (late)
            expected.reset();
    }
    bool isOffByAFrame (const juce::BorderSize<int>& real, double pixels) const
    {
        const auto now = window.getPosition() - wanted;
        return ! now.isOrigin() && std::any_of (framesBefore.begin(), framesBefore.end(), [&] (const auto& before) {
            const juce::Point<int> off (real.getLeft() - before.getLeft(), real.getTop() - before.getTop());
            return ! off.isOrigin() && std::abs (now.x - off.x / pixels) <= 1.5 && std::abs (now.y - off.y / pixels) <= 1.5;
        });
    }
    // Issue #582: Muffin gives a window whose title bar is taken away the title bar's height: a grey bar below the page, and a window
    // that is opened again at the size kept grew by it each time. Only when it has no title bar any more, and its first other
    // size, sooner than anybody could have made it, is larger by just that frame. One as tall as the screen fits it, and stays.
    bool isLargerByAFrame (const juce::BorderSize<int>& real, double pixels) const
    {
        if (real.getTop() != 0 || grownAt == 0 || grownAt - shownAt > 800 || grownTo != juce::Point<int> (window.getWidth(), window.getHeight()))
            return false;
        if (auto* w = dynamic_cast<juce::ResizableWindow*> (&window); w != nullptr && w->isFullScreen())
            return false;
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (window.getBounds()); display == nullptr || grownTo.y >= display->userArea.getHeight() - 1)
            return false;
        const auto larger = [&] (const juce::BorderSize<int>& before) {
            const juce::Point<int> by (before.getLeftAndRight() - real.getLeftAndRight(), before.getTopAndBottom() - real.getTopAndBottom());
            return by.y > 0 && by.x >= 0 && std::abs (grownTo.x - wantedSize.x - by.x / pixels) <= 1.0 && std::abs (grownTo.y - wantedSize.y - by.y / pixels) <= 1.0;
        };
        // (opened again it is expected without a title bar, and has the one announced for a moment)
        return std::any_of (framesBefore.begin(), framesBefore.end(), larger) || (expected->announced && larger (*expected->announced));
    }
    // Issue #582: a window moved to a monitor of another scale, or whose desktop gets another one, keeps its size in points. X
    // reports the same pixels as before, half or twice as many points; JUCE's picture made anew after a rest used to send the size
    // from before, by chance, and with it the place. So LYNX asks for that size itself once the window has come to rest.
    void watchScale()
    {
        auto* peer = window.getPeer();
        if (peer == nullptr || &peer->getComponent() != &window || ! window.isVisible())
        {
            scaleAt = 0.0;
            sizeWanted.reset();
            return;
        }
        const auto scale = peer->getPlatformScaleFactor();
        const juce::Point<int> size (window.getWidth(), window.getHeight());
        const auto same = juce::approximatelyEqual (scale, scaleAt);
        // Nobody chose the size it has now when it has the same pixels as before, or when the window manager has raised it to the
        // least size it may have under this scale (Settings opens hardly larger than that). Only raised: a user who makes the
        // window as small as it goes has chosen that. A window that can't be resized has no least size, only the one it was given.
        const auto* resizable = dynamic_cast<juce::ResizableWindow*> (&window);
        const auto least = resizable != nullptr && resizable->isResizable() ? limitsOf (window, *peer).min : juce::Point<int>();
        const auto near = 2.0 * juce::jmax (scale, scaleAt);
        const auto nobodys = [&] (int now, int before, int limit) {
            const auto had = before * scaleAt, has = now * scale;
            return (same ? now == before : std::abs (has - had) <= near) || (had < limit && std::abs (has - limit) <= near);
        };
        const auto notAsked = nobodys (size.x, sizeAt.x, least.x) && nobodys (size.y, sizeAt.y, least.y);
        if (scaleAt > 0.0 && ! same && notAsked)
            sizeWanted = sizeWanted.value_or (sizeAt);
        else if (! same || ! notAsked) // (somebody gave it a size meanwhile)
            sizeWanted.reset();
        if (sizeWanted && std::abs (size.x - sizeWanted->x) <= 2 && std::abs (size.y - sizeWanted->y) <= 2) // (it came back before LYNX asked)
            sizeWanted.reset();
        scaleAt = scale;
        sizeAt = size;
        if (sizeWanted)
        {
            restedSince = juce::Time::getMillisecondCounter();
            watchAWhile();
        }
    }
    void keepSizeInPoints()
    {
        auto* peer = window.getPeer();
        if (! sizeWanted || peer == nullptr || juce::Time::getMillisecondCounter() - restedSince < 300)
            return;
        // (not where the new size would bring it back under the other monitor's scale: at the next move, then)
        const auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto global = (double) juce::Desktop::getInstance().getGlobalScaleFactor(), pixels = peer->getPlatformScaleFactor() * global;
        const auto then = displays.logicalToPhysical (peer->getBounds()).withSize (juce::roundToInt (sizeWanted->x * pixels), juce::roundToInt (sizeWanted->y * pixels));
        const auto* display = displays.getDisplayForRect (then, true);
        if (display == nullptr || std::abs (display->scale / global - peer->getPlatformScaleFactor()) > 0.01)
            return;
        const auto size = *std::exchange (sizeWanted, std::nullopt);
        window.setSize (size.x, size.y);
    }
    void timerCallback() override
    {
        compareFrame();
        keepSizeInPoints();
        if (++ticks > 50) // (2 s)
            stopTimer();
        if (auto* peer = window.getPeer(); peer != nullptr && window.isVisible() && ! x11::hasSizeLimits (peer->getNativeHandle()))
            applySizeHints (window);
    }

    juce::Component& window;
    int ticks = 0;
    std::optional<FrameSeen> expected;
    bool guessed = false, drawn = false, corrected = false, trimmed = false;
    juce::Point<int> wanted, wantedSize, grownTo; // (this opening's)
    double scaleAt = 0.0;                         // (issue #582, watchScale)
    juce::Point<int> sizeAt;                      // (in points, under scaleAt)
    std::optional<juce::Point<int>> sizeWanted;
    juce::uint32 restedSince = 0;
    int corrections = 0;
    std::vector<juce::BorderSize<int>> framesBefore; // (this opening's, before the one it has now; physical pixels)
    juce::uint32 shownAt = 0, changedAt = 0, grownAt = 0; // (changedAt: the frame)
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
    if (expected.frame)
    {
        juce::lynxWindowFrame (*peer, *expected.frame);
        moveTo (window, window.getPosition());
    }
    followSize (window);
    SizeHintFollower::all()[&window]->expect (expected); // (KWin 5 never answers: its frame is known once the window is shown)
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
    seen.mayResize = r.mayResize;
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
std::optional<juce::Point<int>> frameCornerForTest()
{
    const auto& last = lastSeen();
    return last && last->frame ? std::optional<juce::Point<int>> ({ last->frame->getLeft(), last->frame->getTop() }) : std::nullopt;
}
std::optional<PutRight> putRightForTest()
{
    const auto& last = lastSeen();
    if (! last || last->putRightAfter < 0 || ! last->frame)
        return {};
    const auto told = last->announced.value_or (juce::BorderSize<int>());
    return PutRight { { told.getLeft() - last->frame->getLeft(), told.getTop() - last->frame->getTop() }, last->putRightAfter };
}
juce::String frameNoteForTest()
{
    const auto text = [] (const std::optional<juce::BorderSize<int>>& f) { return f ? juce::String (f->getTop()) + "," + juce::String (f->getLeft()) : juce::String ("-"); };
    const auto& last = lastSeen();
    return last ? "announced " + text (last->announced) + ", got " + text (last->frame) + ", main window " + juce::String (last->mainTitleBar) + (last->putRightAfter < 0 ? juce::String() : ", put right after " + juce::String (last->putRightAfter) + " ms") : juce::String ("no frame seen");
}

void moveNativeForTest (juce::Component& window, int dy)
{
    if (auto* peer = window.getPeer())
        x11::moveBy (peer->getNativeHandle(), dy);
}

int picturesMadeForTest (juce::Component& window)
{
    auto* peer = window.getPeer();
    return peer != nullptr ? juce::lynxPicturesMade (*peer) : 0;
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
std::optional<juce::Point<int>> frameCornerForTest() { return {}; }
std::optional<PutRight> putRightForTest() { return {}; }
void moveNativeForTest (juce::Component&, int) {}
void setTitleBarForTest (juce::Component&, bool) {}
int picturesMadeForTest (juce::Component&) { return 0; }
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
