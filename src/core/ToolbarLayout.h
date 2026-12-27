#pragma once

// The user's main-toolbar layout (no JUCE): which panel groups are shown and in which order, the icon size
// and the global UI scale. Saved as one line of text in the UI options. Like FL Studio's toolbar editing
// (docs/WORKFLOW_FL.md section 5.1), groups can be hidden and reordered; the menu with the hint bar under it
// always comes first and cannot be hidden. LYNX keeps it simple: no free spacers or presets, but a
// right-click menu on the toolbar and a "Customize toolbar" dialog.

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "core/LayoutStyle.h"
#include "core/SafeNumbers.h"

#ifndef TR_NOOP
#define TR_NOOP(text) text // marks the names for translation (ui/I18n.h defines the same)
#endif

namespace lynx::toolbarlayout
{
enum class Group
{
    transport, // Pattern/Song, play, stop, record, tempo, time display and song position
    master,    // master volume over master pitch
    record,    // metronome, wait for input, count-in, blend; what to record, typing piano, tempo tapper, MIDI light
    snap,      // global snap over the pattern selector
    windows,   // Playlist, Channel Rack, Piano Roll, Mixer, Browser, plugin picker
    file,      // new, open, save, export, undo, redo
    meters,    // CPU / memory / polyphony
    output,    // output scope and peak meter
    chord,     // FL's Chord detection panel: the chord being played (round 181b)
    multilink, // FL's Multilink controllers switch (MultiLinkBtn; round 177b-4): hidden by default, as in FL
    key,       // the project key button (round 184a S11; LYNX's own): hidden by default; Simple and Clip-launch show it
    link,      // Ableton Link's toggle and peer count (round 190gl): the reference DAW shows it first in its control bar
               // ("Show Link Toggle", on there); FL has none, so the Pattern layout hides it until the user shows it
    pinned,    // round 190ss (#352, LYNX extra): the actions pinned from the command palette, as a panel of buttons. Hidden
               // by default: the pinned actions then show in their own row under the toolbar (only while any is pinned)
    worktime,  // round 190ss (#306, LYNX extra): the project's working time (FL's Project info value); hidden by default
    count_
};

constexpr int groupCount = (int) Group::count_;

// The id used in the settings line (stable; never translated).
inline const char* groupId (Group g)
{
    static constexpr std::array<const char*, groupCount> ids { "transport", "master", "record", "snap", "windows", "file", "meters", "output", "chord", "multilink", "key", "link", "pinned", "worktime" };
    return ids[(std::size_t) g];
}

// The English name shown in the menu and the dialog (translated by the UI).
inline const char* groupName (Group g)
{
    static constexpr std::array<const char*, groupCount> names {
        TR_NOOP ("Transport"), TR_NOOP ("Master volume and pitch"), TR_NOOP ("Recording options"), TR_NOOP ("Snap and pattern"),
        TR_NOOP ("Window shortcuts"), TR_NOOP ("File and undo"), TR_NOOP ("CPU, memory and polyphony"), TR_NOOP ("Output monitor"), TR_NOOP ("Chord detection"),
        TR_NOOP ("Multilink to controllers"), TR_NOOP ("Project key"), TR_NOOP ("Ableton Link"), TR_NOOP ("Pinned actions"), TR_NOOP ("Working time")
    };
    return names[(std::size_t) g];
}

// When the window is too narrow, the group with the lowest priority is dropped first. The transport stays.
// Round 170e2: the recording options outlast the file buttons (FL users look for them on the toolbar; New / Open /
// Save / Undo are also in the File and Edit menus and their keys).
inline int groupPriority (Group g)
{
    // (round 190ss: Pinned actions 85: shown only on purpose, the user's own buttons; Working time 52)
    static constexpr std::array<int, groupCount> p { 100, 80, 70, 90, 75, 60, 55, 50, 45, 65, 72, 74, 85, 52 }; // (Multilink: one button, shown only on request; Key: shown only in the workflows that use it, round 184a S11; Link: one switch, round 190gl)
    return p[(std::size_t) g];
}

// Groups that sit at the right end of the toolbar (after the spare room) by default.
inline bool rightAligned (Group g) { return g == Group::meters || g == Group::output || g == Group::chord || g == Group::worktime; }

// Shown on a new install: every group but the Multilink switch (FL keeps its MultiLinkBtn off the default toolbar; it
// is shown from the toolbar's edit mode). Round 184a: the Key button is LYNX's own, so FL's Pattern workflow opens
// without it; the Simple and Clip-launch workflows show it (MainComponent::setLayoutStyle) until the user decides.
// Round 190gl: the Ableton Link toggle likewise (the Clip-launch workflow shows it, as the reference DAW does).
// Round 190ss: the Pinned actions panel and the Working time panel are LYNX's own, hidden until the user shows them.
inline bool shownByDefault (Group g) { return g != Group::multilink && g != Group::key && g != Group::link && g != Group::pinned && g != Group::worktime; }

// The toolbar's order on a new install. Round 181b: FL has its Chord detection panel on the default toolbar, on the
// left of its meters (seen in FL 2026's toolbar edit mode).
inline const std::array<Group, groupCount>& defaultOrder()
{
    // round 177b-4: FL's MultiLinkBtn sits in its bottom toolbar after the window, pattern and edit buttons (DFM:
    // ... ParamCtrlBigBtn, DownloaderBtn, MultiLinkBtn, GopherBtn); LYNX's nearest neighbour is the window shortcuts
    // round 190gl: the Link toggle comes first, left of the transport, as the reference DAW's control bar starts with it
    // round 190ss: the Pinned actions panel after the File panel, the Working time panel left of the CPU panel
    static constexpr std::array<Group, groupCount> order { Group::link, Group::transport, Group::master, Group::record, Group::snap, Group::windows,
                                                           Group::multilink, Group::file, Group::key, Group::pinned, Group::chord, Group::worktime,
                                                           Group::meters, Group::output };
    return order;
}

enum class IconSize
{
    small,
    medium,
    large
};

// Height of one toolbar row and the share of a button's height its icon takes, per icon size.
// Medium is the default. Round 170e3 (coordinator review: "16 px icons read as tiny at 1920"): 19 px icons on 31 px
// rows (was 16 on 28), still drawn with one fine line (ui/Icons.h strokeWidth). For comparison, FL Studio 2026 at 100%
// draws its toolbar glyphs at roughly 16-20 px on buttons about 26-30 px apart (docs/analise/UI_toolbar_study.md).
inline int rowHeight (IconSize s) { return s == IconSize::small ? 26 : s == IconSize::medium ? 31 : 37; }
inline float iconFraction (IconSize) { return 0.62f; }
inline float iconMaxPx (IconSize s) { return s == IconSize::small ? 15.0f : s == IconSize::medium ? 19.0f : 22.0f; }
// Editor tool strips (inside the panel title row): icon box in px and button width.
inline float toolIconPx (IconSize s) { return s == IconSize::small ? 16.0f : s == IconSize::medium ? 20.0f : 22.0f; }
inline int toolButtonWidth (IconSize s, int height) { return height + (s == IconSize::small ? 0 : s == IconSize::medium ? 2 : 4); }

// Round 170e3: on a very wide window (a 4K screen at 100 %) the default size grows one step, so the toolbar and the
// editors' tool strips use the width instead of leaving a gap; small and large stay as picked.
constexpr int wideWindowPx = 2400;
inline IconSize effectiveIconSize (IconSize chosen, int windowWidth) noexcept
{
    return chosen == IconSize::medium && windowWidth >= wideWindowPx ? IconSize::large : chosen;
}

// Round 170e3: the room left after the panels and the hint column is shared out as wider gaps between the panels
// (up to `maxExtra` px each) before the rest goes in front of the right-hand meters.
inline int extraGap (int spare, int gaps, int maxExtra = 28) noexcept
{
    return gaps <= 0 || spare <= 0 ? 0 : std::min (maxExtra, spare / gaps);
}

constexpr std::array<int, 9> uiScales { 80, 90, 100, 110, 125, 150, 175, 200, 250 };
inline int clampScale (int percent) { return std::clamp (percent, 75, 250); }

struct Entry
{
    Group group;
    bool shown = true;
};

// --- round 190ss (#352, LYNX extra): an action pinned from the command palette ---------------------------------------
// `id` is the palette entry's id (a key-map action "view.mixer", "extra:<id>", "settings:<page>", "menu:<path>"...), `name`
// the text its button shows (the palette's name when it was pinned, or the user's own name), `icon` whether the button
// shows the action's icon when it has one (else its name).
struct Pin
{
    std::string id;
    std::string name;
    bool renamed = false; // the user gave it its own name
    // round 190xm (LYNX's own): #430 the pin's colour (0xAARRGGBB; 0 = none, the bar's own look); #458 the pin page it is
    // on (0 = the first)
    std::uint32_t colour = 0;
    int page = 0;
    std::string info; // round 193b (#553): the user's own note, the last line of its tooltip ("" = none)
    bool operator== (const Pin&) const = default;
};

// --- round 190ss (nynsai, QUEUE 6/39): panels resized by hand ---------------------------------------------------------
// FL 2026's toolbar edit mode drags the right edge of its hint, position, pattern, output monitor and online panels (live
// check 11-29, /mnt/e/lynx-work/custom_190ss/raw/fl-10-resize.png); its time, CPU, snap and button panels keep their
// width. LYNX's panels that hold FL's: the hint column (`Layout::hintWidth`), the transport (FL's time + position), the
// snap and pattern panel (FL's pattern panel), the output monitor; and LYNX's own text panels.
inline bool resizable (Group g) noexcept
{
    return g == Group::transport || g == Group::snap || g == Group::output || g == Group::chord || g == Group::key || g == Group::pinned
           || g == Group::worktime;
}
constexpr int maxPanelWidth = 900; // (a width set by hand, at 100 %)
constexpr int maxPinPages = 16;     // (round 190xm, #458)
constexpr int maxPinInfo = 300;     // (round 193b, #553: letters of a pin's note)

struct Layout
{
    std::vector<Entry> entries; // every group exactly once, in toolbar order
    IconSize iconSize = IconSize::medium;
    int uiScale = 100; // percent
    bool separators = true; // hairlines between the panels (FL's "Separators")
    bool visible = true;    // the whole toolbar (Ctrl+F11 hides it, as in FL)
    // Round 190qg (Discord #feedback 11-23): FL's "Single line" toolbar preset puts every panel on one ~41 px row (the
    // menus, the hint panel, then the panels); LYNX's two rows stay the default
    bool oneRow = false;
    // Round 190qg: the "Grouped" look (LYNX's own): every panel in a raised frame, the frames evenly spaced and packed
    // left and right of one spacer, so nothing drifts while the window is resized. Off by default.
    bool grouped = false;
    // Round 190ss: widths set by hand in the edit mode, per panel (0 = the toolbar's own width; resizable panels only) and
    // the hint column's (0 = its own)
    std::array<int, groupCount> widths {};
    int hintWidth = 0;
    // Round 190ss (#352): the pinned actions, in their order (the Pinned actions panel shows them, else their own row)
    std::vector<Pin> pins;
    // Round 190xm (#458, LYNX's own): pin pages. `pinPages` pages (1 = no pages, the bar as before; a page may be empty),
    // the bar shows `pinPage`; a page's pins are the pins with that `page`, in the pins' order. `pinPageNames`: the
    // user's names ("" = "Page N"). #425: `pinKeys` the pins show their shortcuts (on by default).
    int pinPages = 1;
    int pinPage = 0;
    std::vector<std::string> pinPageNames;
    bool pinKeys = true;

    int widthOf (Group g) const noexcept { return resizable (g) ? widths[(std::size_t) g] : 0; }
    void setWidth (Group g, int px) noexcept
    {
        if (resizable (g))
            widths[(std::size_t) g] = px <= 0 ? 0 : std::min (px, maxPanelWidth);
    }
    bool hasHandWidths() const noexcept { return hintWidth > 0 || std::any_of (widths.begin(), widths.end(), [] (int w) { return w > 0; }); }
    // where the pinned actions show: the panel when the user shows it, else their own row (while any is pinned)
    bool pinsInRow() const noexcept { return ! pins.empty() && ! isShown (Group::pinned); }
    int indexOfPin (const std::string& id) const noexcept
    {
        for (std::size_t i = 0; i < pins.size(); ++i)
            if (pins[i].id == id)
                return (int) i;
        return -1;
    }

    // round 190xm: the pins and their pages and options from `o` (a preset or Reset keeps the user's pins: #352)
    void keepPinsOf (const Layout& o)
    {
        pins = o.pins;
        pinPages = o.pinPages;
        pinPage = o.pinPage;
        pinPageNames = o.pinPageNames;
        pinKeys = o.pinKeys;
    }
    // --- round 190xm (#458): pin pages ---
    int pinPageCount() const noexcept
    {
        auto n = std::max (1, pinPages);
        for (const auto& p : pins)
            n = std::max (n, p.page + 1);
        return std::min (n, maxPinPages);
    }
    int shownPinPage() const noexcept { return std::clamp (pinPage, 0, pinPageCount() - 1); }
    // the indices into `pins` of the pins on `page`, in order
    std::vector<int> pinsOnPage (int page) const
    {
        std::vector<int> out;
        const auto last = pinPageCount() - 1;
        for (std::size_t i = 0; i < pins.size(); ++i)
            if (std::clamp (pins[i].page, 0, last) == page)
                out.push_back ((int) i);
        return out;
    }
    std::string pinPageName (int page) const
    {
        return page >= 0 && page < (int) pinPageNames.size() ? pinPageNames[(std::size_t) page] : std::string();
    }
    void setPinPageName (int page, const std::string& name)
    {
        if (page < 0 || page >= maxPinPages)
            return;
        if ((int) pinPageNames.size() <= page)
            pinPageNames.resize ((std::size_t) page + 1);
        pinPageNames[(std::size_t) page] = name;
        while (! pinPageNames.empty() && pinPageNames.back().empty())
            pinPageNames.pop_back();
    }
    // a new empty page after the last one, shown; false when there are maxPinPages already
    bool addPinPage()
    {
        const auto n = pinPageCount();
        if (n >= maxPinPages)
            return false;
        pinPages = n + 1;
        pinPage = n;
        return true;
    }
    // removes `page`: its pins go to the page before it (the first page's to the next one, which becomes the first);
    // the pages after it move down one. The last page left is never removed.
    bool removePinPage (int page)
    {
        const auto n = pinPageCount();
        if (n <= 1 || page < 0 || page >= n)
            return false;
        for (auto& p : pins)
        {
            p.page = std::clamp (p.page, 0, n - 1);
            if (p.page > page || (p.page == page && page > 0))
                --p.page;
        }
        if (page < (int) pinPageNames.size())
            pinPageNames.erase (pinPageNames.begin() + page);
        pinPages = n - 1;
        if (pinPage >= page && pinPage > 0)
            --pinPage;
        pinPage = std::clamp (pinPage, 0, pinPages - 1);
        return true;
    }
    // the page `delta` pages away from the shown one, round (the bar's arrows)
    void stepPinPage (int delta)
    {
        const auto n = pinPageCount();
        pinPage = ((shownPinPage() + delta) % n + n) % n;
    }
    // the pin on the same page `delta` places away from pins[index] (-1: none); Move left / right swap with it
    int pinNeighbour (int index, int delta) const
    {
        if (index < 0 || index >= (int) pins.size())
            return -1;
        const auto page = pinsOnPage (std::clamp (pins[(std::size_t) index].page, 0, pinPageCount() - 1));
        const auto at = (int) (std::find (page.begin(), page.end(), index) - page.begin());
        const auto to = at + delta;
        return to >= 0 && to < (int) page.size() ? page[(std::size_t) to] : -1;
    }
    // a chip dragged from place `from` to place `to` of `page` (places as after taking it out, as PinnedBar::onMove): the
    // page's pins keep their slots in `pins`, only their order on the page changes
    void movePinOnPage (int page, int from, int to)
    {
        const auto slots = pinsOnPage (page);
        if (from < 0 || from >= (int) slots.size() || to < 0 || to >= (int) slots.size() || from == to)
            return;
        std::vector<Pin> order;
        for (const auto i : slots)
            order.push_back (pins[(std::size_t) i]);
        const auto moved = order[(std::size_t) from];
        order.erase (order.begin() + from);
        order.insert (order.begin() + to, moved);
        for (std::size_t k = 0; k < slots.size(); ++k)
            pins[(std::size_t) slots[k]] = order[k];
    }

    static Layout makeDefault()
    {
        Layout l;
        for (auto g : defaultOrder())
            l.entries.push_back ({ g, shownByDefault (g) });
        return l;
    }

    bool isShown (Group g) const
    {
        for (const auto& e : entries)
            if (e.group == g)
                return e.shown;
        return false;
    }

    void setShown (Group g, bool shown)
    {
        for (auto& e : entries)
            if (e.group == g)
                e.shown = shown;
    }

    int indexOf (Group g) const
    {
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (entries[i].group == g)
                return (int) i;
        return -1;
    }

    // Moves a group by `delta` places (clamped); returns true if it moved.
    bool move (Group g, int delta)
    {
        const auto from = indexOf (g);
        if (from < 0)
            return false;
        const auto to = std::clamp (from + delta, 0, (int) entries.size() - 1);
        if (to == from)
            return false;
        const auto e = entries[(std::size_t) from];
        entries.erase (entries.begin() + from);
        entries.insert (entries.begin() + to, e);
        return true;
    }

    // Moves `g` so that it sits just before `before` (nullptr: at the end). Returns true if the order changed.
    // Used by the toolbar's edit mode, where a panel is dropped between two others.
    bool placeBefore (Group g, const Group* before)
    {
        const auto from = indexOf (g);
        if (from < 0 || (before != nullptr && *before == g))
            return false;
        const auto old = entries;
        const auto e = entries[(std::size_t) from];
        entries.erase (entries.begin() + from);
        auto to = before != nullptr ? indexOf (*before) : -1;
        if (to < 0)
            entries.push_back (e);
        else
            entries.insert (entries.begin() + to, e);
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (entries[i].group != old[i].group)
                return true;
        return false;
    }

    bool isDefault() const
    {
        const auto d = makeDefault();
        if (iconSize != d.iconSize || uiScale != d.uiScale || separators != d.separators || visible != d.visible || oneRow != d.oneRow
            || grouped != d.grouped || hasHandWidths())
            return false; // (round 190ss: the pinned actions are the user's, not the layout's look: "Reset" keeps them)
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (entries[i].group != d.entries[i].group || entries[i].shown != d.entries[i].shown)
                return false;
        return true;
    }

    // "transport,-master,record,...", where "-" marks a hidden group.
    std::string orderToString() const
    {
        std::string s;
        for (const auto& e : entries)
        {
            if (! s.empty())
                s += ',';
            if (! e.shown)
                s += '-';
            s += groupId (e.group);
        }
        return s;
    }

    // Reads an order line. Unknown ids are ignored, duplicates keep the first, and groups missing from the
    // line (e.g. added in a newer version) are appended at their default place, shown as on a new toolbar.
    void orderFromString (const std::string& text)
    {
        std::vector<Entry> parsed;
        std::stringstream in (text);
        std::string item;

        while (std::getline (in, item, ','))
        {
            bool shown = true;
            while (! item.empty() && (item.front() == ' ' || item.front() == '-'))
            {
                if (item.front() == '-')
                    shown = false;
                item.erase (item.begin());
            }
            while (! item.empty() && (item.back() == ' ' || item.back() == '\r'))
                item.pop_back();

            for (int i = 0; i < groupCount; ++i)
                if (item == groupId ((Group) i)
                    && std::none_of (parsed.begin(), parsed.end(), [i] (const Entry& e) { return e.group == (Group) i; }))
                    parsed.push_back ({ (Group) i, shown });
        }

        // Round 181b: the Chord detection panel is new. A line that is just the old default gets it as a new install
        // does; a customised toolbar stays as its user made it (FL saves the list of placed panels, so one that isn't
        // listed stays in the toolbar's edit mode). It can be shown from there.
        const auto plainOldDefault = [&parsed] {
            const std::array<Group, 8> old { Group::transport, Group::master, Group::record, Group::snap, Group::windows, Group::file, Group::meters, Group::output };
            if (parsed.empty())
                return true;
            if (parsed.size() != old.size())
                return false;
            for (std::size_t i = 0; i < old.size(); ++i)
                if (parsed[i].group != old[i] || ! parsed[i].shown)
                    return false;
            return true;
        }();

        const auto& order = defaultOrder();
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            const auto group = order[i];
            if (std::any_of (parsed.begin(), parsed.end(), [group] (const Entry& e) { return e.group == group; }))
                continue;

            // after the group that precedes it by default, if present
            auto at = i == 0 ? parsed.begin() : parsed.end();
            for (std::size_t before = i; before-- > 0;)
            {
                const auto previous = order[before];
                auto it = std::find_if (parsed.begin(), parsed.end(), [previous] (const Entry& e) { return e.group == previous; });
                if (it != parsed.end())
                {
                    at = it + 1;
                    break;
                }
            }
            parsed.insert (at, { group, shownByDefault (group) && (group != Group::chord || plainOldDefault) });
        }

        entries = parsed;
    }

    static const char* iconSizeId (IconSize s) { return s == IconSize::small ? "small" : s == IconSize::medium ? "medium" : "large"; }

    static IconSize iconSizeFromString (const std::string& s)
    {
        if (s == "small")
            return IconSize::small;
        if (s == "large")
            return IconSize::large;
        return IconSize::medium;
    }
};

// Where a panel dragged in the toolbar's edit mode lands: `shown` lists the panels on the toolbar, left to right,
// with the x of their centres; the dragged panel goes before the first other panel whose centre is right of `x`
// (none: at the end). Returns that panel, or groupCount for "at the end".
inline int dropBefore (const std::vector<std::pair<Group, int>>& shown, Group dragged, int x)
{
    for (const auto& [group, centre] : shown)
        if (group != dragged && centre > x)
            return (int) group;
    return groupCount;
}

// Ready-made layouts (LYNX's own, like FL's toolbar presets): which groups show, in the default order.
enum class Preset
{
    standard,  // every group
    compact,   // transport, master, snap and pattern, windows
    minimal,   // transport and windows
    mixing,    // transport, master, windows, meters, output
    flClassic, // round 190qg: FL's "Single line" preset, one row in FL's order (flClassicOrder)
    count_
};

constexpr int presetCount = (int) Preset::count_;

inline const char* presetName (Preset p)
{
    static constexpr std::array<const char*, presetCount> names { TR_NOOP ("Default (everything)"), TR_NOOP ("Compact"),
                                                                  TR_NOOP ("Minimal"), TR_NOOP ("Mixing"), TR_NOOP ("FL classic (one row)") };
    return names[(std::size_t) p];
}

// Round 190qg: FL Studio 2026's "Single line" toolbar preset (System/Config/Toolbar presets, captured in FL at 1920 px:
// /mnt/e/lynx-work/toolbar_190qg/raw/fs-1920.png): the menus, the hint panel, then PAT/SONG with play / stop / record and
// the tempo, the time, the output monitor, the pattern and snap selectors, the Playlist / Piano roll / Channel rack /
// Mixer / Browser buttons and the CPU panel, on one row. LYNX's groups in that order; the rest stay hidden (they can be
// shown, and then follow in the default order).
inline const std::array<Group, groupCount>& flClassicOrder()
{
    static constexpr std::array<Group, groupCount> order { Group::transport, Group::output, Group::snap, Group::windows, Group::meters,
                                                           Group::link, Group::master, Group::record, Group::multilink, Group::file, Group::key, Group::chord,
                                                           Group::pinned, Group::worktime };
    return order;
}
constexpr int flClassicShownCount = 5; // the first five of flClassicOrder

// The preset applied to `from` (icon size, UI scale and the other options are kept; the FL classic preset also turns the
// one-row toolbar on, the others turn it off). Round 190ss: a factory preset puts the panels back to their own widths and
// keeps the pinned actions (they are the user's); the Pinned actions panel keeps being shown or not.
inline Layout applyPreset (Layout from, Preset p)
{
    const auto d = Layout::makeDefault();
    const auto pinnedPanel = from.isShown (Group::pinned);
    from.entries = d.entries;
    from.widths = {};
    from.hintWidth = 0;
    from.oneRow = p == Preset::flClassic;
    auto show = [&from] (std::initializer_list<Group> groups) {
        for (auto& e : from.entries)
            e.shown = std::find (groups.begin(), groups.end(), e.group) != groups.end();
    };
    switch (p)
    {
        case Preset::compact: show ({ Group::transport, Group::master, Group::snap, Group::windows }); break;
        case Preset::minimal: show ({ Group::transport, Group::windows }); break;
        case Preset::mixing: show ({ Group::transport, Group::master, Group::windows, Group::meters, Group::output }); break;
        case Preset::flClassic:
        {
            from.entries.clear();
            const auto& order = flClassicOrder();
            for (std::size_t i = 0; i < order.size(); ++i)
                from.entries.push_back ({ order[i], (int) i < flClassicShownCount });
            break;
        }
        case Preset::standard:
        case Preset::count_: break;
    }
    from.setShown (Group::pinned, pinnedPanel);
    return from;
}

// The preset the layout's groups match, or presetCount (a custom layout).
inline int matchingPreset (const Layout& l)
{
    for (int p = 0; p < presetCount; ++p)
        if (const auto a = applyPreset (l, (Preset) p); a.orderToString() == l.orderToString() && a.oneRow == l.oneRow && ! l.hasHandWidths())
            return p;
    return presetCount;
}

// Round 190qg: the shown groups at the toolbar's right end, after its one spacer: the run of right-aligned groups
// (rightAligned) that ends the shown order. The default order ends with Chord, CPU and Output (as before); FL's one-row
// order ends with the CPU panel alone, as FL's "Single line" (its last spacer sits before the CPU panel).
inline int firstOfRightRun (const Layout& l, const std::array<bool, groupCount>& visible)
{
    int first = -1;
    for (int i = (int) l.entries.size(); i-- > 0;)
    {
        const auto g = l.entries[(std::size_t) i].group;
        if (! visible[(std::size_t) g])
            continue;
        if (! rightAligned (g))
            break;
        first = i;
    }
    return first; // an index into l.entries, -1: none
}

// --- round 190qg: nothing on the toolbar is hidden silently ------------------------------------------------------------
// Discord #feedback (11-23): "when Interface size changes, toolbar elements appear or disappear depending on the space,
// and that is confusing". Everything the window has no room for goes to an overflow button ("»") at the toolbar's right
// end, which lists it with its icon and name. FL 2026 does the same for its buttons (a ▸ at the right end opens "More
// actions", raw/fs-1280-arrow.png) but drops its panels (monitor, CPU, snap) silently; LYNX lists those too.
//
// Every item of the Pattern-layout toolbar, by group, in toolbar order.
enum class Item
{
    patternSong, play, stop, record, tempo, tapTempo, time, songPosition,                                 // transport
    masterVolume, masterPitch,                                                                             // master
    metronome, waitInput, countIn, blend, typingPiano, loopRecord, stepEdit, punch, recordMenu, midiLight, // record
    snap, pattern, patternMenu,                                                                            // snap (+ its buttons; patternMenu: the "…" beside the box, round 190sc)
    playlist, channelRack, pianoRoll, mixer, browser, pluginPicker,                                        // windows
    newFile, open, save, exportFile, undo, redo, audioEditor,                                              // file
    meters, output, chord, multilink, key, link,
    pinned, worktime, // round 190ss
    count_
};
constexpr int itemCount = (int) Item::count_;

inline Group groupOf (Item i) noexcept
{
    if (i <= Item::songPosition) return Group::transport;
    if (i <= Item::masterPitch) return Group::master;
    if (i <= Item::midiLight) return Group::record;
    if (i <= Item::patternMenu) return Group::snap;
    if (i <= Item::pluginPicker) return Group::windows;
    if (i <= Item::audioEditor) return Group::file;
    switch (i)
    {
        case Item::meters: return Group::meters;
        case Item::output: return Group::output;
        case Item::chord: return Group::chord;
        case Item::multilink: return Group::multilink;
        case Item::key: return Group::key;
        case Item::pinned: return Group::pinned;
        case Item::worktime: return Group::worktime;
        default: return Group::link;
    }
}

// A stable id (tests, reports).
inline const char* itemId (Item i)
{
    static constexpr std::array<const char*, itemCount> ids {
        "patternSong", "play", "stop", "record", "tempo", "tapTempo", "time", "songPosition", "masterVolume", "masterPitch",
        "metronome", "waitInput", "countIn", "blend", "typingPiano", "loopRecord", "stepEdit", "punch", "recordMenu", "midiLight",
        "snap", "pattern", "patternMenu", "playlist", "channelRack", "pianoRoll", "mixer", "browser", "pluginPicker",
        "newFile", "open", "save", "export", "undo", "redo", "audioEditor", "meters", "output", "chord", "multilink", "key", "link",
        "pinned", "worktime"
    };
    return ids[(std::size_t) i];
}

// The name the overflow menu shows (translated by the UI). Window names stay FL's (not translated: tr() is not applied
// to them, as in the rest of LYNX).
inline const char* itemName (Item i)
{
    static constexpr std::array<const char*, itemCount> names {
        TR_NOOP ("Pattern / Song"), TR_NOOP ("Play"), TR_NOOP ("Stop"), TR_NOOP ("Record"), TR_NOOP ("Tempo"), TR_NOOP ("Tap tempo"),
        TR_NOOP ("Time"), TR_NOOP ("Song position"), TR_NOOP ("Master volume"), TR_NOOP ("Master pitch"),
        TR_NOOP ("Metronome"), TR_NOOP ("Wait for input"), TR_NOOP ("Count-in"), TR_NOOP ("Blend recorded notes"), TR_NOOP ("Typing keyboard to piano"),
        TR_NOOP ("Loop record"), TR_NOOP ("Step edit"), TR_NOOP ("Punch in / out"), TR_NOOP ("Recording options: what to record"), TR_NOOP ("MIDI input activity"),
        TR_NOOP ("Snap"), TR_NOOP ("Patterns"), TR_NOOP ("Pattern options"), "Playlist", "Channel rack", "Piano roll", "Mixer", "Browser", TR_NOOP ("Plugin picker"),
        TR_NOOP ("New"), TR_NOOP ("Open..."), TR_NOOP ("Save"), TR_NOOP ("Export"), TR_NOOP ("Undo"), TR_NOOP ("Redo"), TR_NOOP ("Audio editor"),
        TR_NOOP ("CPU, memory and polyphony"), TR_NOOP ("Output monitor"), TR_NOOP ("Chord detection"), TR_NOOP ("Multilink to controllers"),
        TR_NOOP ("Project key"), TR_NOOP ("Ableton Link"), TR_NOOP ("Pinned actions"), TR_NOOP ("Working time")
    };
    return names[(std::size_t) i];
}

// The overflow list: every item of a group the user shows that the window had no room for (whole groups, in toolbar
// order), then the single items a tighter form of a shown panel left out (`droppedInside`, e.g. the typing-piano switch
// of the four-column recording panel). Groups the user hid are not listed (the toolbar menu shows them again).
inline std::vector<Item> overflowItems (const Layout& l, const std::array<bool, groupCount>& visible, const std::vector<Item>& droppedInside)
{
    std::vector<Item> out;
    if (! l.visible)
        return out; // (Ctrl+F11: the panels are hidden on purpose; the toolbar menu brings them back)
    for (const auto& e : l.entries)
        if (e.shown && ! visible[(std::size_t) e.group])
            for (int i = 0; i < itemCount; ++i)
                if (groupOf ((Item) i) == e.group)
                    out.push_back ((Item) i);
    for (const auto& e : l.entries)
        if (e.shown && visible[(std::size_t) e.group])
            for (auto i : droppedInside)
                if (groupOf (i) == e.group && std::find (out.begin(), out.end(), i) == out.end())
                    out.push_back (i);
    return out;
}

// The overflow button's width at a row height (a column at the toolbar's right end).
inline int overflowWidth (int rowHeight) noexcept { return std::max (18, rowHeight * 2 / 3); }

// The one-row toolbar's height for a row height: FL's "Single line" row is 41 px at 100 % (raw/fs-1920.png, the band
// y 0..40); LYNX's medium row (31) + 10 gives the same.
inline int oneRowHeight (int rowHeight) noexcept { return rowHeight + 10; }

// Decides which groups are visible for `room` px: every shown group needs widths[group] (+ `gap`); while
// they don't fit with `minFlexible` px left for the hint column, the shown group with the lowest priority
// (never the transport) is dropped. Returns visibility per group.
inline std::array<bool, groupCount> fit (const Layout& layout, const std::array<int, groupCount>& widths, int gap, int room, int minFlexible)
{
    std::array<bool, groupCount> visible {};
    for (const auto& e : layout.entries)
        visible[(std::size_t) e.group] = e.shown;

    auto used = [&] {
        int total = 0;
        for (int i = 0; i < groupCount; ++i)
            total += visible[(std::size_t) i] ? widths[(std::size_t) i] + gap : 0;
        return total;
    };

    while (used() + minFlexible > room)
    {
        int lowest = -1;
        for (int i = 0; i < groupCount; ++i)
            if (visible[(std::size_t) i] && groupPriority ((Group) i) < 100
                && (lowest < 0 || groupPriority ((Group) i) < groupPriority ((Group) lowest)))
                lowest = i;
        if (lowest < 0)
            break;
        visible[(std::size_t) lowest] = false;
    }

    return visible;
}
// Round 190qg: FL's one-row toolbar drops its panels from the right end (FL 2026 "Single line", raw/fs-*.png: at 1600 px
// the CPU panel goes, at 1366 the window buttons, at 1280 the snap, at 1024 the monitor and the pattern selector); the
// transport stays. Returns visibility per group.
inline std::array<bool, groupCount> fitFromTheRight (const Layout& layout, const std::array<int, groupCount>& widths, int gap, int room, int minFlexible)
{
    std::array<bool, groupCount> visible {};
    for (const auto& e : layout.entries)
        visible[(std::size_t) e.group] = e.shown;
    for (;;)
    {
        int total = 0;
        for (int i = 0; i < groupCount; ++i)
            total += visible[(std::size_t) i] ? widths[(std::size_t) i] + gap : 0;
        if (total + minFlexible <= room)
            break;
        int last = -1;
        for (int i = (int) layout.entries.size(); i-- > 0;)
            if (const auto g = layout.entries[(std::size_t) i].group; visible[(std::size_t) g] && g != Group::transport)
            {
                last = (int) g;
                break;
            }
        if (last < 0)
            break;
        visible[(std::size_t) last] = false;
    }
    return visible;
}

// Round 190qg: the two-row toolbar when the overflow button needs its room: while the panels and the hint column's
// minimum do not fit `room`, the shown panel with the lowest priority goes too (never the transport). `windowsFirst`: the
// narrow toolbar's rule (round 170e5: on a 1280 px window the window buttons go before the recording switches, F5-F9
// open the same windows).
inline void dropUntilFits (std::array<bool, groupCount>& visible, const std::array<int, groupCount>& widths, int gap, int room, int minFlexible,
                           bool windowsFirst = false)
{
    const auto priority = [windowsFirst] (int i) {
        return windowsFirst && (Group) i == Group::windows ? groupPriority (Group::record) - 1 : groupPriority ((Group) i);
    };
    for (;;)
    {
        int total = 0, lowest = -1;
        for (int i = 0; i < groupCount; ++i)
            if (visible[(std::size_t) i])
            {
                total += widths[(std::size_t) i] + gap;
                if (priority (i) < 100 && (lowest < 0 || priority (i) < priority (lowest)))
                    lowest = i;
            }
        if (total + minFlexible <= room || lowest < 0)
            return;
        visible[(std::size_t) lowest] = false;
    }
}

// --- round 190ss: the toolbar's whole look as one line of text (user presets, #297; pins, #352; widths) --------------
// "v1|<order>|<icons>|<separators>|<visible>|<one row>|<grouped>|<widths>|<pins>": widths "hint:400,snap:196" (0 / missing =
// the panel's own), pins "<id>:<name>:<renamed>" percent-encoded, comma separated. The Interface size is not kept (it is the
// screen's: a preset that changed it would resize every window). Unknown or damaged parts keep the default's value.
namespace text
{
inline std::string escape (const std::string& in)
{
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (const auto c : in)
    {
        const auto u = (unsigned char) c;
        if (u < 0x20 || c == '%' || c == '|' || c == ',' || c == ':' || c == '\t' || c == '\n' || c == '=')
        {
            out += '%';
            out += hex[u >> 4];
            out += hex[u & 15];
        }
        else
            out += c;
    }
    return out;
}

inline std::string unescape (const std::string& in)
{
    const auto value = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    std::string out;
    for (std::size_t i = 0; i < in.size(); ++i)
    {
        if (in[i] == '%' && i + 2 < in.size())
            if (const auto hi = value (in[i + 1]), lo = value (in[i + 2]); hi >= 0 && lo >= 0)
            {
                out += (char) (hi * 16 + lo);
                i += 2;
                continue;
            }
        out += in[i];
    }
    return out;
}

inline std::vector<std::string> split (const std::string& in, char by)
{
    std::vector<std::string> parts;
    std::string part;
    for (const auto c : in)
    {
        if (c == by)
        {
            parts.push_back (part);
            part.clear();
        }
        else
            part += c;
    }
    parts.push_back (part);
    return parts;
}
} // namespace text

inline std::string widthsToString (const Layout& l)
{
    std::string s;
    const auto add = [&s] (const char* id, int px) {
        if (px <= 0)
            return;
        if (! s.empty())
            s += ',';
        s += std::string (id) + ':' + std::to_string (px);
    };
    add ("hint", l.hintWidth);
    for (int g = 0; g < groupCount; ++g)
        add (groupId ((Group) g), l.widthOf ((Group) g));
    return s;
}

inline void widthsFromString (Layout& l, const std::string& line)
{
    l.widths = {};
    l.hintWidth = 0;
    if (line.empty())
        return;
    for (const auto& item : text::split (line, ','))
    {
        const auto parts = text::split (item, ':');
        if (parts.size() != 2 || parts[1].empty() || parts[1].size() > 4
            || ! std::all_of (parts[1].begin(), parts[1].end(), [] (char c) { return c >= '0' && c <= '9'; }))
            continue;
        const auto px = std::min (safenum::toInt (parts[1]), maxPanelWidth);
        if (parts[0] == "hint")
            l.hintWidth = px;
        for (int g = 0; g < groupCount; ++g)
            if (parts[0] == groupId ((Group) g))
                l.setWidth ((Group) g, px);
    }
}

inline std::string pinsToString (const std::vector<Pin>& pins)
{
    std::string s;
    for (const auto& p : pins)
    {
        if (! s.empty())
            s += ',';
        s += text::escape (p.id) + ':' + text::escape (p.name) + ':' + (p.renamed ? "1" : "0");
        // round 190xm: ":<colour>:<page>" only when set (#430, #458): a pin without them is written as before
        // round 193b (#553): ":<colour>:<page>:<info>" when it has a note (a LYNX before 0.1.36 doesn't read the last part)
        if (p.colour != 0 || p.page > 0 || ! p.info.empty())
        {
            static constexpr char hex[] = "0123456789ABCDEF";
            s += ':';
            if (p.colour != 0)
                for (int shift = 28; shift >= 0; shift -= 4)
                    s += hex[(p.colour >> shift) & 15];
            if (p.page > 0 || ! p.info.empty())
                s += ':' + std::to_string (std::max (0, p.page));
            if (! p.info.empty())
                s += ':' + text::escape (p.info);
        }
    }
    return s;
}

// round 190xm: a number of the pins' texts (digits only, at most `digits` of them; -1 otherwise)
inline long long pinNumber (const std::string& t, int base, std::size_t digits)
{
    if (t.empty() || t.size() > digits)
        return -1;
    long long v = 0;
    for (const auto c : t)
    {
        const auto d = c >= '0' && c <= '9' ? c - '0' : base == 16 && c >= 'A' && c <= 'F' ? c - 'A' + 10 : base == 16 && c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0)
            return -1;
        v = v * base + d;
    }
    return v;
}

inline std::vector<Pin> pinsFromString (const std::string& line)
{
    std::vector<Pin> pins;
    if (line.empty())
        return pins;
    for (const auto& item : text::split (line, ','))
    {
        const auto parts = text::split (item, ':');
        if (parts.size() < 2 || parts[0].empty())
            continue;
        Pin p { text::unescape (parts[0]), text::unescape (parts[1]), parts.size() > 2 && parts[2] == "1" };
        if (parts.size() > 3) // (round 190xm: colour, page)
            p.colour = (std::uint32_t) std::max (0LL, pinNumber (parts[3], 16, 8));
        if (parts.size() > 4)
            p.page = (int) std::clamp (pinNumber (parts[4], 10, 2), 0LL, (long long) maxPinPages - 1);
        if (parts.size() > 5) // (round 193b: the note)
            p.info = text::unescape (parts[5]);
        if (std::none_of (pins.begin(), pins.end(), [&p] (const Pin& q) { return q.id == p.id; }))
            pins.push_back (std::move (p));
    }
    return pins;
}

// round 190xm (#458, #425): the pin pages and options, "pages:3,page:1,keys:0,name0:Mixing" (only what is not the default;
// "" = one page, the first shown, keys on, no names)
inline std::string pinOptionsToString (const Layout& l)
{
    std::string s;
    const auto add = [&s] (const std::string& item) { s += (s.empty() ? "" : ",") + item; };
    if (const auto n = l.pinPageCount(); n > 1)
        add ("pages:" + std::to_string (n));
    if (l.shownPinPage() > 0)
        add ("page:" + std::to_string (l.shownPinPage()));
    if (! l.pinKeys)
        add ("keys:0");
    for (std::size_t i = 0; i < l.pinPageNames.size(); ++i)
        if (! l.pinPageNames[i].empty())
            add ("name" + std::to_string (i) + ':' + text::escape (l.pinPageNames[i]));
    return s;
}

inline void pinOptionsFromString (Layout& l, const std::string& line)
{
    l.pinPages = 1;
    l.pinPage = 0;
    l.pinKeys = true;
    l.pinPageNames.clear();
    if (line.empty())
        return;
    for (const auto& item : text::split (line, ','))
    {
        const auto parts = text::split (item, ':');
        if (parts.size() != 2)
            continue;
        const auto& key = parts[0];
        if (key == "pages")
            l.pinPages = (int) std::clamp (pinNumber (parts[1], 10, 2), 1LL, (long long) maxPinPages);
        else if (key == "page")
            l.pinPage = (int) std::clamp (pinNumber (parts[1], 10, 2), 0LL, (long long) maxPinPages - 1);
        else if (key == "keys")
            l.pinKeys = parts[1] != "0";
        else if (key.rfind ("name", 0) == 0)
            if (const auto page = pinNumber (key.substr (4), 10, 2); page >= 0 && page < maxPinPages)
                l.setPinPageName ((int) page, text::unescape (parts[1]));
    }
    l.pinPage = l.shownPinPage();
}

inline std::string toString (const Layout& l)
{
    auto s = "v1|" + l.orderToString() + '|' + Layout::iconSizeId (l.iconSize) + '|' + (l.separators ? "1" : "0") + '|' + (l.visible ? "1" : "0") + '|'
             + (l.oneRow ? "1" : "0") + '|' + (l.grouped ? "1" : "0") + '|' + widthsToString (l) + '|' + pinsToString (l.pins);
    if (const auto options = pinOptionsToString (l); ! options.empty()) // (round 190xm: only when set, so older lines stay as they were)
        s += '|' + options;
    return s;
}

// `uiScale` is not in the text: the result keeps `keepScale`
inline Layout fromString (const std::string& line, int keepScale = 100)
{
    auto l = Layout::makeDefault();
    l.uiScale = keepScale;
    const auto parts = text::split (line, '|');
    if (parts.empty() || parts[0] != "v1")
        return l;
    const auto part = [&parts] (std::size_t i) { return i < parts.size() ? parts[i] : std::string(); };
    if (! part (1).empty())
        l.orderFromString (part (1));
    if (! part (2).empty())
        l.iconSize = Layout::iconSizeFromString (part (2));
    l.separators = part (3) != "0";
    l.visible = part (4) != "0";
    l.oneRow = part (5) == "1";
    l.grouped = part (6) == "1";
    widthsFromString (l, part (7));
    l.pins = pinsFromString (part (8));
    pinOptionsFromString (l, part (9)); // (round 190xm)
    return l;
}

// A layout the user saved under a name (FL's "User Presets", toolbar menu › Presets › "Save preset as...").
struct UserPreset
{
    std::string name;
    Layout layout;
};

// Two layouts look the same on the toolbar (the Interface size aside): the user preset that matches is ticked.
inline bool sameLook (const Layout& a, const Layout& b)
{
    return a.orderToString() == b.orderToString() && a.iconSize == b.iconSize && a.separators == b.separators && a.oneRow == b.oneRow
           && a.grouped == b.grouped && a.widths == b.widths && a.hintWidth == b.hintWidth && a.pins == b.pins
           && a.pinPageCount() == b.pinPageCount() && a.pinPageNames == b.pinPageNames && a.pinKeys == b.pinKeys; // (round 190xm; the page shown aside)
}

inline int matchingUserPreset (const std::vector<UserPreset>& presets, const Layout& l)
{
    for (std::size_t i = 0; i < presets.size(); ++i)
        if (sameLook (presets[i].layout, l))
            return (int) i;
    return -1;
}

// A user preset applied: its whole look, the current Interface size and toolbar visibility kept.
inline Layout applyUserPreset (const Layout& from, const UserPreset& p)
{
    auto l = p.layout;
    l.uiScale = from.uiScale;
    l.visible = true;
    return l;
}

// The settings file's lines ("<escaped name>=<layout text>"), one per preset, in the user's order.
inline std::string presetsToText (const std::vector<UserPreset>& presets)
{
    std::string s;
    for (const auto& p : presets)
        s += text::escape (p.name) + '=' + toString (p.layout) + '\n';
    return s;
}

inline std::vector<UserPreset> presetsFromText (const std::string& file, int keepScale = 100)
{
    std::vector<UserPreset> out;
    for (auto line : text::split (file, '\n'))
    {
        while (! line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        const auto eq = line.find ('=');
        if (eq == std::string::npos || eq == 0)
            continue;
        auto name = text::unescape (line.substr (0, eq));
        if (name.empty() || std::any_of (out.begin(), out.end(), [&name] (const UserPreset& p) { return p.name == name; }))
            continue;
        out.push_back ({ std::move (name), fromString (line.substr (eq + 1), keepScale) });
    }
    return out;
}

// "Save preset as...": a new name is added at the end; an existing one (same text, any case) is replaced in its place.
// Returns its index.
inline int savePreset (std::vector<UserPreset>& presets, const std::string& name, const Layout& l)
{
    const auto lower = [] (std::string x) {
        for (auto& c : x)
            c = (char) std::tolower ((unsigned char) c);
        return x;
    };
    for (std::size_t i = 0; i < presets.size(); ++i)
        if (lower (presets[i].name) == lower (name))
        {
            presets[i] = { name, l };
            return (int) i;
        }
    presets.push_back ({ name, l });
    return (int) presets.size() - 1;
}

// --- round 190iv: one toolbar, a different layout per layout style (design190ia PLAN §2 "Toolbar per layout style") ---
// The Pattern (FL) layout keeps the toolbar above exactly as it is: two rows of panels, the menu over the hint bar at
// the left. The Simple layout keeps that frame with BandLab's landmarks (slice SG-A): the transport as one 40 px capsule
// where FL's transport sits, a metronome / tempo / time signature capsule, the Key capsule, a "Last saved" status and
// Finish at the right. The Clip-launch layout replaces it with Live's one-row control bar (slice CL-G): the menus on
// their own 23 px row, then a 38 px band of 17 px boxes in Live's order; LYNX's own items go into a "⋯" menu.
enum class Look
{
    fl,     // Pattern layout: FL's two-row toolbar (the default, unchanged)
    simple, // Simple layout: FL's frame with BandLab's capsules
    live    // Clip-launch layout: Live's control bar
};

constexpr Look lookFor (layoutstyle::Style s) noexcept
{
    return s == layoutstyle::Style::simple ? Look::simple : s == layoutstyle::Style::clipLaunch ? Look::live : Look::fl;
}

// The id a toolbar widget keeps in its properties ("lynxToolbarLook"); the FL look sets none, so its paint is untouched.
constexpr const char* lookId (Look l) noexcept { return l == Look::simple ? "simple" : l == Look::live ? "live" : ""; }

// Which of round 190ih's transport live states (PLAN details190if R3: Play shows a green Pause while playing, Record blinks
// while it records) a look shows. R3 found them in FL 2026 only; BandLab's and Live's captures keep their own (Play
// lit, Record lit), so the Simple capsule and the Live bar draw "lit" from the same buttons' states. R3's code asks here
// instead of testing for the Pattern layout (its merge note in /mnt/e/lynx-work/toolbar190iv/HANDOFF.md).
// Round 190jj (capture190ji §1d, shots/bl-d-transport-states.png): BandLab's capsule also turns Play into Pause while
// it plays or counts in, and Back-to-start into Stop; its Record is steady (a red square in a dark-red disc while it
// records), as Live's (§2). So Simple has the Pause and the Stop swap, and only FL blinks.
struct TransportStates
{
    bool pauseWhilePlaying = false;
    bool recordBlinks = false;
    bool stopWhilePlaying = false; // the second button shows Back-to-start while stopped, Stop while it runs (BandLab)
};
constexpr TransportStates transportStates (Look l) noexcept
{
    return l == Look::fl ? TransportStates { true, true, false } : l == Look::simple ? TransportStates { true, false, true } : TransportStates {};
}

// The Simple top bar (SG-1). The groups it shows when the user's layout shows them; the others are one click away in
// its "⋯" menu (windows, recording options, snap and pattern, meters, output, chord, Multilink). The metronome moves
// into the tempo capsule, as BandLab's.
constexpr bool simpleShows (Group g) noexcept
{
    return g == Group::transport || g == Group::master || g == Group::file || g == Group::key || g == Group::link;
}

namespace simplebar
{
// BandLab's capsules (design190ia SG-1, ref/bandlab-instrument-dock.png 340,48,1120,102): 40 px tall, radius 20,
// segments 44 px wide with 1 px dividers
inline constexpr int capsuleHeight = 40, radius = 20, segment = 44, divider = 1;
inline constexpr int timeWidth = 112, tempoWidth = 92, signatureWidth = 56, keyWidth = 112;
inline constexpr int statusWidth = 172, statusHeight = 24, finishWidth = 92, moreWidth = 32;
inline constexpr int gap = 12; // between capsules
inline constexpr int chevronWidth = 28; // round 190ld (DS-1): BandLab's ▾ beside the metronome (B07: a 28 px segment)
// glyphs (SG-1): play 14 x 16, stop 12 x 12, record ⌀ 14 (as icon boxes on LYNX's 24-unit grid)
inline constexpr float playBox = 25.0f, stopBox = 22.0f, recordBox = 24.0f; // (round 190jj: Back-to-start in the stop box)

enum class Part
{
    transport, // play / stop / record + the time
    tempo,     // metronome / tempo / time signature
    key,
    master,
    file,
    link,
    more,      // "⋯"
    status,    // "Last saved"
    finish,
    tuner,     // round 190ke: GarageBand's Tuner button, a one-segment capsule after the tempo capsule
    count_
};
inline constexpr int partCount = (int) Part::count_;

// What stays when the room is short: the lowest first goes (the transport, the menu and Finish stay).
inline int priority (Part p) noexcept
{
    // (round 190qg: "⋯" 95 -> 100, it holds what the bar leaves out, so it never goes itself)
    static constexpr std::array<int, partCount> pr { 100, 90, 70, 40, 50, 45, 100, 60, 100, 55 };
    return pr[(std::size_t) p];
}

// `widths` per part (0 = not wanted), `room` after the menu / hint column's minimum: which parts show.
inline std::array<bool, partCount> fit (const std::array<int, partCount>& widths, int gapPx, int room)
{
    std::array<bool, partCount> shown {};
    for (int i = 0; i < partCount; ++i)
        shown[(std::size_t) i] = widths[(std::size_t) i] > 0;
    auto used = [&] {
        int total = 0;
        for (int i = 0; i < partCount; ++i)
            total += shown[(std::size_t) i] ? widths[(std::size_t) i] + gapPx : 0;
        return total;
    };
    while (used() > room)
    {
        int lowest = -1;
        for (int i = 0; i < partCount; ++i)
            if (shown[(std::size_t) i] && priority ((Part) i) < 100 && (lowest < 0 || priority ((Part) i) < priority ((Part) lowest)))
                lowest = i;
        if (lowest < 0)
            break;
        shown[(std::size_t) lowest] = false;
    }
    return shown;
}
} // namespace simplebar

// The Simple "Last saved" status (SG-17): four states, each with its own icon.
enum class SaveState
{
    fresh,    // a new project with nothing in it yet: nothing to save
    unsaved,  // changes not saved nor backed up ("Not saved yet")
    backedUp, // changes kept by LYNX's own backup ("Backed up 2 min ago")
    saved     // the file holds everything ("All changes saved")
};
constexpr SaveState saveState (bool modified, bool hasFile, bool backedUp) noexcept
{
    return ! modified ? (hasFile ? SaveState::saved : SaveState::fresh) : backedUp ? SaveState::backedUp : SaveState::unsaved;
}

namespace livebar
{
// Live 12.4's control bar (design190ia CL-2, ref/live-session.png 0,48,1920,82): the menus on their own 23 px row, then
// one 38 px band; every control a 17 px box with 2 px gaps.
inline constexpr int menuRow = 23, band = 38, box = 17, gap = 2, sectionGap = 14;
// Live's loop / punch group (loop start, punch-in, loop switch, punch-out, loop length: x 1033..1267 at 1920 px); its
// transport group is centred together with it (round 190yl: the two boxes too, capture 190yl L2)
inline constexpr int loopSectionWidth = 234;

enum class Item
{
    // left (round 190mv, DL-51: Live's two phase-nudge buttons right of the tempo box, capture 190mv B2)
    link, browser, tap, tempo, nudgeDown, nudgeUp, signature, metronome, quantisation, key,
    // centre
    // (round 190oa, DL-58: Live's Automation Arm and Re-Enable Automation after the overdub "+")
    backToArrangement, position, play, stop, record, overdub, automationArm, reEnableAutomation, capture, sessionRecord,
    // after the transport (Live: loop / punch; round 190lx DL-61: Punch-In, Loop, Punch-Out as Live's three switches)
    // (round 190yl, audit C-liveArrangement 2c7ece: Live's Loop Start and Loop Length boxes around them)
    loopStart, punch, loopSwitch, punchOut, loopLength,
    // right
    draw, computerKeys, keyMap, midiMap, cpu, more, sessionView, arrangementView,
    count_
};
inline constexpr int itemCount = (int) Item::count_;

enum class Section { left, centre, loop, right };
inline Section sectionOf (Item i) noexcept
{
    return i <= Item::key ? Section::left : i <= Item::sessionRecord ? Section::centre : i <= Item::loopLength ? Section::loop : Section::right;
}

// Live's measured widths at 100 % (CL-2): the boxes, text fields and glyph buttons.
inline int defaultWidth (Item i) noexcept
{
    static constexpr std::array<int, itemCount> w {
        // link browser tap tempo nudge- nudge+ sig metro quant key
        0, 18, 25, 41, 16, 16, 41, 38, 44, 112,
        // back pos play stop rec overdub arm re-enable capture sessionRec (capture 190oa L1: 20 px apart)
        20, 82, 20, 20, 20, 16, 18, 18, 16, 16,
        // loopStart punch-in loop punch-out loopLength (capture190ji live-loop-punch-z3: 21 px switches; the boxes fill
        // Live's 234 px group: 82 + 3 x 20 + 82 + 4 gaps of 2 = 232)
        82, 20, 20, 20, 82,
        // draw keys keyMap midiMap cpu more session arrangement
        16, 16, 26, 30, 54, 18, 16, 16
    };
    return w[(std::size_t) i];
}

// When the window is narrow, the lowest goes to the "⋯" menu first; the transport, the position, the tempo, the view
// selector and "⋯" stay.
inline int priority (Item i) noexcept
{
    static constexpr std::array<int, itemCount> p {
        58, 42, 50, 100, 38, 38, 60, 80, 75, 70,
        85, 100, 100, 100, 100, 45, 41, 42, 40, 78,
        34, 35, 36, 35, 33,
        55, 52, 30, 30, 65, 100, 100, 100
    };
    return p[(std::size_t) i];
}

// `widths` per item (0 = not wanted), the gap per item, the gaps between the four sections: which items show in `room`.
inline std::array<bool, itemCount> fit (const std::array<int, itemCount>& widths, int room)
{
    std::array<bool, itemCount> shown {};
    for (int i = 0; i < itemCount; ++i)
        shown[(std::size_t) i] = widths[(std::size_t) i] > 0;
    auto used = [&] {
        int total = 4 * sectionGap;
        for (int i = 0; i < itemCount; ++i)
            total += shown[(std::size_t) i] ? widths[(std::size_t) i] + gap : 0;
        return total;
    };
    while (used() > room)
    {
        int lowest = -1;
        for (int i = 0; i < itemCount; ++i)
            if (shown[(std::size_t) i] && priority ((Item) i) < 100 && (lowest < 0 || priority ((Item) i) < priority ((Item) lowest)))
                lowest = i;
        if (lowest < 0)
            break;
        shown[(std::size_t) lowest] = false;
    }
    return shown;
}
} // namespace livebar
} // namespace lynx::toolbarlayout
