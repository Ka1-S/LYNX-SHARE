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
#include <set>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/NativeChild.h"

namespace lynx
{
juce::Component* editorDockArea(); // (ui/WindowOwner.h)
juce::Point<int> sizeWithin (juce::Component& window, juce::Point<int> size, juce::Point<int> room, bool kept); // (ui/WindowOwner.h)
juce::Point<int> wantedSize (const juce::Component& window);                                                    // (ui/WindowOwner.h)
void setFittedBounds (juce::Component& window, juce::Point<int> wanted, juce::Rectangle<int> bounds);               // (ui/WindowOwner.h)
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
    // (while LYNX runs) the size somebody asked for, and what the window that was here last made of it: the page's height for that width, its
    // smallest size; before a fit to the screen. The next effect in the slot begins with the larger of the two on each side: a tall
    // page opened in between takes nothing from the size a user gave, and what it added is not lost at once
    juce::Point<int> asked, made;
    // what the window that is open now was given, and the wish that came from. Linux reports a size late: while a page is fitted
    // to the screen its window has an older size for a moment, which nobody asked for. Back at the given size, the wish is the old one
    juce::Point<int> given, givenFor;
};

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
// a window of its own as it is now into its place
inline void keep (Place& place, const juce::Component& window)
{
    place.bounds = ownBounds (window);
    place.docked = false;
    const juce::Point<int> size (place.bounds.getWidth(), place.bounds.getHeight());
    const auto is = [size] (juce::Point<int> other) { return std::abs (size.x - other.x) <= 2 && std::abs (size.y - other.y) <= 2; };
    if (place.given != juce::Point<int>() && is (place.given))
        place.asked = place.givenFor, place.made = place.given;
    else if (place.asked == juce::Point<int>() || ! is (place.made))
        place.asked = place.made = size;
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
inline juce::String slotKey (int track, int slot) { return "fx:" + juce::String (track) + ":" + juce::String (slot); }

namespace detail
{
class Follower final : public juce::ComponentListener
{
public:
    explicit Follower (juce::String k) : key (std::move (k)) {}
    void componentMovedOrResized (juce::Component& c, bool, bool) override { note (c); }
    void componentVisibilityChanged (juce::Component& c) override { note (c); }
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

private:
    void note (juce::Component& c)
    {
        auto& place = all()[key];
        place.open = c.isVisible() && c.isOnDesktop();
        if (auto* dock = dockOf (c))
        {
            if (const auto r = nativechild::boundsIn (c, *dock); ! r.isEmpty())
                place.bounds = r, place.docked = true;
        }
        else if (c.isOnDesktop() && ! c.getScreenBounds().isEmpty())
            keep (place, c);
    }
    juce::String key;
};
} // namespace detail

// A window of its own (not docked) back at the place kept for `key`, kept on a display. False: no such place. (Round
// 190xm, issue #487: Linux puts a window there before it is first shown, ui/WindowHints.h; tag then finds it there.)
inline bool placeOwnWindow (juce::Component& window, const juce::String& key)
{
    const auto it = key.isEmpty() ? all().end() : all().find (key);
    if (it == all().end() || it->second.bounds.isEmpty() || it->second.docked)
        return false;
    auto& place = it->second;
    auto r = place.bounds;
    const auto pageGivesSize = (bool) window.getProperties().getWithDefault ("lynxPageGivesSize", false);
    // a channel's window: its page and the channel's Scaling decide the size, as in the dock below; the kept one may be
    // another instrument's (round 192c: Sytrus on a channel that had been a Kick opened as small as the Kick's window)
    if (pageGivesSize)
    {
        const auto size = wantedSize (window);
        r.setSize (size.x, size.y);
    }
    else
    {
        if (place.asked == juce::Point<int>())
            place.asked = place.made = { r.getWidth(), r.getHeight() };
        const auto size = sizeWithin (window, { juce::jmax (place.asked.x, place.made.x), juce::jmax (place.asked.y, place.made.y) }, { 1 << 20, 1 << 20 }, true);
        r.setSize (size.x, size.y);
        place.made = place.given = size;
        place.givenFor = place.asked;
    }
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    if (const auto* d = displays.getDisplayForRect (r); d != nullptr)
    {
        // (round 192c: a page of a fixed proportion, larger than the screen, keeps it; the kept size may be a larger screen's, or
        // that of another effect that was in this slot. What was asked for stays the kept size, the fit is only this window's)
        // The system's title bar has its room too, once it is known (tag() places a second time, after the window is shown)
        auto room = d->userArea;
        if (auto* peer = window.getPeer())
            if (const auto frame = peer->getFrameSizeIfPresent())
                room = frame->subtractedFrom (room);
        const juce::Point<int> wanted (r.getWidth(), r.getHeight());
        const auto size = sizeWithin (window, wanted, { room.getWidth(), room.getHeight() }, true);
        setFittedBounds (window, wanted, r.withSize (size.x, size.y).constrainedWithin (room));
        return true;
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
    auto& place = all()[key];
    place.open = window.isVisible() && window.isOnDesktop();
    if (auto* dock = detail::dockOf (window))
        place.bounds = nativechild::boundsIn (window, *dock), place.docked = true;
    else if (window.isOnDesktop())
        detail::keep (place, window);
    list[&window] = std::move (follower);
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
            else if (e.isArray() && e.size() == 2 && e[1].toString() == "headerHidden")
                hiddenHeaders().insert (e[0].toString());
}
} // namespace lynx::windowplaces
