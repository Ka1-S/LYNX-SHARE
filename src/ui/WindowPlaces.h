#pragma once

// Round 190oa (DF-130, owner decision F3): plugin and channel windows keep their place with the project, as FL's do —
// FL writes each plugin's window position, size and open state into its wrapper record (event 0xD4: x / y at +36 / +40,
// width / height at +44 / +48, the flags at +16; Thief.flp's 122 records all carry a position, REA 190oa R3) and opens
// the project with those windows where they were. LYNX keeps the places of the windows a project shows (a channel's,
// a mixer slot's) in a registry keyed by what the window edits; the project file carries it next to the window layout
// (ProjectFile::WindowLayout::places) and a load opens the windows that were open, where they were.
//
// A window class calls tag() once it has its own default place: a known place moves it there, and its moves, resizes
// and closing are followed from then on. View state only: no undo step, the Song is untouched.

#include <map>
#include <optional>
#include <set>
#include <utility>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/NativeChild.h"

namespace lynx
{
class AudioEngine;
juce::Component* editorDockArea(); // (ui/WindowOwner.h)
juce::Point<int> sizeWithin (juce::Component& window, juce::Point<int> size, juce::Point<int> room, bool kept); // (ui/WindowOwner.h)
juce::Point<int> wantedSize (const juce::Component& window);                                                    // (ui/WindowOwner.h)
void noteFitted (juce::Component& window, juce::Point<int> wanted, juce::Point<int> fitted);                       // (ui/WindowOwner.h)
struct ShownPage
{
    juce::Point<int> size;   // (at the default scale; none while the window shows its caption alone)
    juce::Point<int> beside; // what the window has beside it
    juce::String kind;       // the instrument
};
ShownPage shownPage (const juce::Component& window); // (ui/WindowOwner.h)
}

namespace lynx::windowplaces
{
// Hotfix 0.1.31.1 (round 190qp, "plugin interfaces refuse to open after a few clicks"): a docked window (a native child
// window of the main window, ui/NativeChild.h; every docked editor on Windows) keeps its place in the editor dock's
// coordinates (`docked`). 0.1.31 kept its screen place and gave it back as the child window's bounds, which are relative
// to the main window: each reopen moved the window by the dock's place on the screen, until it opened outside the main
// window. A window of its own keeps its screen place, as before.
struct Place
{
    juce::Rectangle<int> bounds; // (round 192c: a window of its own with the size that was asked for, not the one it was fitted to)
    bool open = false;
    bool docked = false;
    // A channel's window of its own: the page that size belongs to. Drawn by hand it comes back as it was, but only for that
    // instrument (none: a project of 0.1.35.1 or older). An effect's and a plugin's window: whose size it is (belongsTo)
    juce::Point<int> page {};
    juce::String kind {};
};

// Round 192c, LYNX extra "plugins.drawnSizes" (Settings › LYNX extras, on by default, off in FL-exact): a channel's window of its own, and the
// window of one of LYNX's effects, opens at the size it was drawn to. Off: where it was, at its page's own size at the channel's Scaling (an effect: its usual size) (FL 2026 keeps a plug-in window's place with the
// project, not its drawn size: docs/analise/REA_rodada192c.md), and a size drawn meanwhile is not noted. While a window is open its size stays, also over its tabs
inline bool rememberDrawnSizes = true; // ("rememberDrawnSizes" in ui-options.txt)

namespace detail
{
// a window of its own now: where it is, with the size that was asked for
inline juce::Rectangle<int> ownBounds (const juce::Component& window)
{
    const auto size = wantedSize (window);
    return window.getScreenBounds().withSize (size.x, size.y);
}
// the dock a docked window lives in (nullptr: a window of its own, or drawn inside the main window)
inline juce::Component* dockOf (const juce::Component& window)
{
    return nativechild::isAttached (window) ? editorDockArea() : nullptr;
}
} // namespace detail

inline std::map<juce::String, Place>& all()
{
    static std::map<juce::String, Place> places;
    return places;
}

// Rollup 0.1.31 step 7 (PRs #248 / #256 by FKHR26): the gear in a docked channel or plugin window's title bar hides the
// window's header strip (tabs, presets, the channel's controls); shown by default, each window keeps its choice (the window
// kind and its place key), with the places: in the project as [key, "headerHidden"], an entry older LYNX skips
inline std::set<juce::String>& hiddenHeaders()
{
    static std::set<juce::String> keys;
    return keys;
}
inline juce::String headerKey (const char* kind, const juce::String& placeKey) { return placeKey.isEmpty() ? juce::String() : juce::String (kind) + "|" + placeKey; }
inline bool headerHidden (const juce::String& key) { return key.isNotEmpty() && hiddenHeaders().count (key) != 0; }
inline void setHeaderHidden (const juce::String& key, bool hidden)
{
    if (key.isEmpty())
        return;
    if (hidden)
        hiddenHeaders().insert (key);
    else
        hiddenHeaders().erase (key);
}

inline juce::String channelKey (std::uint64_t uid, int index) { return uid != 0 ? "ch:" + juce::String ((juce::int64) uid) : "chi:" + juce::String (index); }
// Whose window this is: a mixer slot's or a channel's place may be another effect's by now (replaced, moved up or down). The next
// one opens there with its own size, not with that of the one before
inline void belongsTo (juce::Component& window, const juce::String& effect) { window.getProperties().set ("lynxPlaceOf", effect); }
void belongsToSlot (juce::Component& window, AudioEngine& engine, int track, int slot, const juce::String& page = {}); // (ui/PluginEditors.cpp: the slot's effect now)
inline juce::String ownerOf (const juce::Component& window) { return window.getProperties()["lynxPlaceOf"].toString(); }
inline bool isOwnEffect (const juce::Component& window) { return (bool) window.getProperties().getWithDefault ("lynxOwnEffect", false); } // (belongsToSlot; a third-party plugin's is none)

inline juce::String slotKey (int track, int slot) { return "fx:" + juce::String (track) + ":" + juce::String (slot); }

namespace detail
{
class Follower final : public juce::ComponentListener
{
public:
    explicit Follower (juce::String k) : key (std::move (k)) {}
    void componentMovedOrResized (juce::Component& c, bool, bool) override { note (c); }
    void componentVisibilityChanged (juce::Component& c) override
    {
        if (c.isVisible())
            shownAt = juce::Time::getMillisecondCounter(), given.reset();
        note (c);
    }
    void componentBeingDeleted (juce::Component& c) override
    {
        if (auto it = all().find (key); it != all().end())
            it->second.open = false;
        c.removeComponentListener (this);
        followers().erase (&c);
    }
    static std::map<juce::Component*, std::unique_ptr<Follower>>& followers()
    {
        static std::map<juce::Component*, std::unique_ptr<Follower>> list;
        return list;
    }

    // `chosen`: the size it has now was asked for in LYNX (Scaling, the end of a drag where the system tells it)
    void note (juce::Component& c, bool chosen = false)
    {
        auto& place = all()[key];
        place.open = c.isVisible() && c.isOnDesktop();
        if (auto* dock = dockOf (c))
        {
            if (const auto r = nativechild::boundsIn (c, *dock); ! r.isEmpty())
                place.bounds = r, place.docked = true, place.page = {}, place.kind = {};
        }
        else if (c.isOnDesktop() && ! c.getScreenBounds().isEmpty())
            noteOwn (c, place, chosen);
    }

private:
    // Linux does not tell when a drag of the window's edge ends, nor who gave it a size, so every size is followed, with three
    // exceptions, for which the one kept before stays. The caption alone is no size of the page. A size the window got while it
    // was opening and still has is nobody's. And as long as it has only grown in height since LYNX gave it its size, with the page as
    // large as then, that is a window manager's (one that takes its title bar away leaves the window higher by it, on a busy
    // computer long after the opening: it would grow by it each time)
    void noteOwn (juce::Component& c, Place& place, bool chosen)
    {
        const auto before = std::exchange (place, Place { ownBounds (c), place.open, false, place.page, place.kind });
        if (! (bool) c.getProperties().getWithDefault ("lynxPageGivesSize", false))
        {
            place.page = {};
            place.kind = ownerOf (c);
            // (the extra is off: one of LYNX's effects keeps the size noted before, as an instrument below. The first note of an effect new in this slot,
            // or of a project that does not say whose size it has, is of the window as it opened: its usual size)
            if (! rememberDrawnSizes && isOwnEffect (c) && ! before.docked && ! before.bounds.isEmpty() && before.kind == place.kind)
                place.bounds.setSize (before.bounds.getWidth(), before.bounds.getHeight());
            return;
        }
        const auto keepSize = [&] { place.bounds.setSize (before.bounds.getWidth(), before.bounds.getHeight()); };
        const auto known = ! before.docked && ! before.bounds.isEmpty();
        const auto page = shownPage (c);
        if (page.size.isOrigin())
        {
            if (known)
                keepSize();
            return;
        }
        // (the extra is off: the place alone is noted; the size stays the one kept before, and whose it was. Else a size drawn now would come back once
        // the extra is on again, or on another computer. A size chosen in LYNX, its Scaling, is none that was drawn)
        if (! rememberDrawnSizes && known && ! chosen && before.kind == page.kind && ! before.page.isOrigin())
        {
            place.page = before.page;
            keepSize();
            return;
        }
        place.page = page.size;
        place.kind = page.kind;
        const juce::Point<int> now (c.getWidth(), c.getHeight());
        const auto opened = ! given;
        if (opened || chosen || page.size != before.page || page.kind != before.kind)
            given = now, touched = false;
        if (chosen || ! known || page.size != before.page || page.kind != before.kind)
        {
            atOpening.reset();
            return;
        }
        if (juce::Time::getMillisecondCounter() - shownAt < 1500)
            atOpening = now;
        if (atOpening == now)
        {
            keepSize();
            return;
        }
        atOpening.reset();
        const auto scaleOf = [&page] (juce::Point<int> s) { return juce::jmin ((s.x - page.beside.x) / (double) page.size.x, (s.y - page.beside.y) / (double) page.size.y); };
        touched = touched || now.x != given->x || now.y < given->y || std::abs (scaleOf (now) - scaleOf (*given)) * juce::jmax (page.size.x, page.size.y) > 0.5;
        if (! touched)
            keepSize();
    }

    juce::String key;
    juce::uint32 shownAt = juce::Time::getMillisecondCounter();
    std::optional<juce::Point<int>> atOpening;
    std::optional<juce::Point<int>> given; // the size LYNX gave it last, and whether somebody has changed it since
    bool touched = false;
};
} // namespace detail

// A window of its own (not docked) back at the place kept for `key`, kept on a display. False: no such place. (Round
// 190xm, issue #487: Linux puts a window there before it is first shown, ui/WindowHints.h; tag then finds it there.)
inline bool placeOwnWindow (juce::Component& window, const juce::String& key)
{
    const auto it = key.isEmpty() ? all().end() : all().find (key);
    if (it == all().end() || it->second.bounds.isEmpty() || it->second.docked)
        return false;
    auto r = it->second.bounds;
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    // a channel's window: its page and the channel's Scaling decide the size, as in the dock below, unless the kept one is
    // this instrument's (round 192c: Sytrus on a channel that had been a Kick opened as small as the Kick's window)
    if ((bool) window.getProperties().getWithDefault ("lynxPageGivesSize", false))
    {
        const auto& place = it->second;
        const auto page = shownPage (window);
        const juce::Point<int> had (r.getWidth(), r.getHeight());
        auto size = wantedSize (window);
        auto exact = false; // (the user's own size of this page: a strip they left beside it is theirs too)
        if (rememberDrawnSizes && page.size.x > 0 && page.size.y > 0)
        {
            // (a project of 0.1.35.1 or older does not say whose size it is: the page's own then, as there)
            if (place.kind == page.kind && place.page == page.size)
                size = had, exact = true;
            else if (place.kind == page.kind && place.page.x > 0 && place.page.y > 0) // (another tab: the same scale)
            {
                const auto scale = juce::jmin ((had.x - page.beside.x) / (double) place.page.x, (had.y - page.beside.y) / (double) place.page.y);
                if (scale > 0.0)
                    size = { juce::roundToInt (page.size.x * scale) + page.beside.x, juce::roundToInt (page.size.y * scale) + page.beside.y };
            }
        }
        r.setSize (size.x, size.y);
        // (its screen: by the size it will have on the one its corner is on. The full size may lie mostly on the screen beside it)
        auto shown = r;
        if (const auto* corner = displays.getDisplayForPoint (r.getPosition()); corner != nullptr)
        {
            const auto there = sizeWithin (window, size, { corner->userArea.getWidth(), corner->userArea.getHeight() }, ! exact);
            shown.setSize (there.x, there.y);
        }
        if (const auto* d = displays.getDisplayForRect (shown); d != nullptr)
        {
            // (larger than the screen, it takes the page's proportion: cut on each side alone, a strip of it stayed empty. The system's
            // title bar has its room too, once it is known: tag() places a second time, after the window is shown)
            auto room = d->userArea;
            if (auto* peer = window.getPeer())
                if (const auto frame = peer->getFrameSizeIfPresent())
                    room = frame->subtractedFrom (room);
            const auto fitted = sizeWithin (window, size, { room.getWidth(), room.getHeight() }, ! exact);
            noteFitted (window, size, fitted);
            // (as large as asked for: its page inside the screen, as in 0.1.35.1, the frame's sides may go past it. On Windows they are 8 px
            // that nobody sees: a window at the screen's edge opened 8 px further in. The title bar counts, and all of the frame where the
            // window had to be made smaller)
            r = r.withSize (fitted.x, fitted.y).constrainedWithin (fitted == size ? d->userArea.withTop (juce::jmin (room.getY(), d->userArea.getBottom() - fitted.y)) : room);
        }
    }
    else
    {
        // (another effect's place: its corner alone, and the size it has alone in a fresh slot. Cut to a screen it does not fit, Windows
        // gave Facet EQ and Visualizer the frame's 16 px less than there)
        const auto owner = ownerOf (window);
        // (and with the extra for drawn sizes off, each of LYNX's effects: where it was, at its usual size. A third-party plugin's as in 0.1.35.1)
        const auto another = (owner.isNotEmpty() && it->second.kind.isNotEmpty() && owner != it->second.kind) || (! rememberDrawnSizes && isOwnEffect (window));
        if (another)
            r.setSize (window.getWidth(), window.getHeight());
        if (const auto* d = displays.getDisplayForRect (r); d != nullptr)
        {
            const auto area = d->userArea;
            r = another ? r.withPosition (juce::jlimit (area.getX(), juce::jmax (area.getX(), area.getRight() - r.getWidth()), r.getX()),
                                          juce::jlimit (area.getY(), juce::jmax (area.getY(), area.getBottom() - r.getHeight()), r.getY()))
                        : r.constrainedWithin (area);
        }
    }
    window.setBounds (r);
    return true;
}

// `window`: a top-level window. A place known for `key` moves it there (kept on a display); then it is followed.
inline void tag (juce::Component& window, const juce::String& key)
{
    if (key.isEmpty())
        return;
    if (auto it = all().find (key); it != all().end() && ! it->second.bounds.isEmpty() && window.isOnDesktop())
    {
        if (auto* dock = detail::dockOf (window))
        {
            // docked: back where it was in the dock (its own size: the page it opens on decides it), kept inside the
            // dock. A place it had as a window of its own is not a place in the dock: the dock's placement stays.
            if (it->second.docked)
            {
                auto r = window.getBounds().withPosition (it->second.bounds.getPosition());
                const auto area = dock->getLocalBounds();
                r.setX (juce::jlimit (0, juce::jmax (0, area.getWidth() - r.getWidth()), r.getX()));
                r.setY (juce::jlimit (0, juce::jmax (0, area.getHeight() - r.getHeight()), r.getY()));
                nativechild::place (window, *dock, r);
            }
        }
        else
            placeOwnWindow (window, key);
    }
    auto& list = detail::Follower::followers();
    if (auto it = list.find (&window); it != list.end())
        window.removeComponentListener (it->second.get());
    auto follower = std::make_unique<detail::Follower> (key);
    window.addComponentListener (follower.get());
    all()[key].open = window.isVisible() && window.isOnDesktop();
    follower->note (window);
    list[&window] = std::move (follower);
}

// The size `window` has now was asked for in LYNX (its Scaling, a drag of its edge that has ended): kept at once
inline void sizeChosen (juce::Component& window)
{
    auto& list = detail::Follower::followers();
    if (auto it = list.find (&window); it != list.end())
        it->second->note (window, true);
}

// the registry as stored in a project: [[key, x, y, w, h, open], ...]; a docked window's place (in the dock's
// coordinates) has a 7th entry, "docked" (hotfix 0.1.31.1: 0.1.31 reads only six-entry places, so it skips them)
inline juce::var toVar()
{
    juce::Array<juce::var> list;
    for (const auto& [key, place] : all())
        if (! place.bounds.isEmpty())
        {
            juce::Array<juce::var> e { key, place.bounds.getX(), place.bounds.getY(), place.bounds.getWidth(), place.bounds.getHeight(), place.open };
            if (place.docked)
                e.add ("docked");
            list.add (e);
            if (! place.docked && (! place.page.isOrigin() || place.kind.isNotEmpty())) // (an entry of its own: 0.1.35.1 and older skip one of this length)
                list.add (juce::Array<juce::var> { key, "page", place.page.x, place.page.y, place.kind });
        }
    for (const auto& key : hiddenHeaders())
        list.add (juce::Array<juce::var> { key, "headerHidden" });
    return list.isEmpty() ? juce::var() : juce::var (list);
}

inline void fromVar (const juce::var& v)
{
    all().clear();
    hiddenHeaders().clear();
    if (const auto* list = v.getArray())
        for (const auto& e : *list)
            if (e.isArray() && (e.size() == 6 || (e.size() == 7 && e[6].toString() == "docked")))
                all()[e[0].toString()] = { { (int) e[1], (int) e[2], (int) e[3], (int) e[4] }, (bool) e[5], e.size() == 7 };
            else if (e.isArray() && e.size() == 5 && e[1].toString() == "page")
            {
                if (auto it = all().find (e[0].toString()); it != all().end() && ! it->second.docked)
                    it->second.page = { (int) e[2], (int) e[3] }, it->second.kind = e[4].toString();
            }
            else if (e.isArray() && e.size() == 2 && e[1].toString() == "headerHidden")
                hiddenHeaders().insert (e[0].toString());
}
} // namespace lynx::windowplaces
