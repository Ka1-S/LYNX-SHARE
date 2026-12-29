#pragma once

// Round 190qk (owner's policy, 2026-11-23): which LYNX extras (core/LynxExtras.h) are on by default, and how an existing
// profile follows a new default.
//
// The policy: an extra may be on by default when it is visual or pure QoL, does not change what FL users' keys, clicks
// or gestures do, and does not change saved files, .flp / .als / .dawproject round-trips or sound. Every extra keeps its
// switch in Settings › LYNX extras, and the page's "FL-exact" button turns every extra off (the ones FL Studio itself
// does stay on: Esc closes the focused window, the start page).
//
// Existing profiles: an extra the user never set follows the default of the LYNX that runs; one the user set keeps the
// user's choice. ui-options.txt keeps the ids the user set ("extrasUserSet=id,id,..."): when it is written, every extra
// whose value differs from its default joins the list (whatever switched it: the page, a menu, a key, the palette), and
// only the page's "Recommended" button empties it. A file written before 0.1.32 has no list: there an extra counts as
// set when its saved value differs from the default it had until 0.1.31.
//
// The values here must match each preference's own initial value (the variable the feature reads): tests check both.
// No JUCE: tests/Extras190qkTests.inc.

#include <iterator>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/LynxExtras.h"

namespace lynx::extras
{
// --- the defaults ----------------------------------------------------------------------------------------------------
// On by default since 0.1.32 (round 190qk; EXTRAS.md of the round has the reasons): visual only, no gesture, file or
// sound change, and no paint or idle cost over the gates (Shade faded audio was measured +1.3 % on Thief's Playlist, the
// value beside the mouse +0.6-1 % idle CPU in --uiperf: both stay off). Round 190ro (EXTRAS-2.md): the Mixer's peak values and
// correlation bars off again, the gain handle that stays in view and the Clip-launch strips of new projects on.
inline constexpr std::string_view onSince0132[] = {
    "pianoRoll.chordHighlight", // the Piano roll's rows light the Chord lane's chord (only a song with chords)
    "playlist.trackInserts",    // the effects column on linked track headers (only while tracks are linked)
    "simple.projectName",       // the project's name at the top of the Simple layout (BandLab)
    "controlBar.liveScale",     // Live 12's scale switch, root and mode in the Clip-launch control bar (Live)
    // rollup 0.1.32 step 2 (the owner's policy 11-23): visual only, on from the start
    // (PR #267's "playlist.dimUnselectedTracks" was on here in steps 2-4; round 190ro put it back off: with a track selected
    // its veil cost +17.7 % / +24.5 % a Playlist frame. On again in 0.1.33 once it is drawn into the cached picture)
    // (PR #268's "playlist.darkenMutedTracks" was on here in 0.1.32; issue #360, round 190ti, put it back off: with a track
    // soloed every other row went under its dark veil and their clips, already drawn as muted clips, almost vanished. FL 2026
    // (live check 11-30, solo by a right-click on a track's LED) greys only the switched-off tracks' clips (the veil and the X)
    // and their header plates (#485156 -> #3F484D), and leaves their lanes as they are)
    // (round 190qh's "mixer.peakValues" and "mixer.correlation" were on here in steps 2-4; round 190ro put them back off:
    // they shorten every FL Mixer fader and meter by 19 px and cost +1.6 % a playhead column, EXTRAS-2.md OFF-1)
    // rollup 0.1.32 step 3, the owner's decisions: #287 (FL ignores a .mid dropped on its Playlist, so no FL gesture
    // changes; on since 0.1.31.2's new profiles, here for every profile that kept 0.1.31's off), #238's track colors
    // (kept in the theme) and round 190qi's LYNX-only plugin / Browser lists, which were always on
    "playlist.midiDrop",            // #287: a .mid dropped on the Playlist becomes a pattern clip
    "theme.tracksFromAccent",       // #238 (PR #261-#266, round 190qj): tracks take a muted shade of the accent
    "plugins.recent",               // round 190qi: Recent in the plugin lists
    "plugins.oneRow",               // round 190qi: one row per plugin across VST / VST3 / CLAP
    "browser.midiPreview",          // round 190qi: a .mid clicked in the Browser plays
    "browser.tabCompletes",         // round 190qi: Tab completes the Browser's search
    // round 190ro (EXTRAS-2.md ON-1): the gain handle moves only while the clip's middle is out of view, where FL shows no
    // handle; a press next to its half circle still moves the clip (--extras2_190roshot checks it)
    "playlist.gainHandleFollowsView", // issue #274: the clip gain handle stays in view
    // round 190ro (EXTRAS-2.md ON-2): new, empty Clip-launch projects get a strip per track, as a new Live set; the
    // Pattern and Simple layouts and every existing project are unchanged (tests/Extras190roTests.inc)
    "project.clipLaunchStrips",       // round 190oo CS O-2
    // round 190rs (G-01, queue item 92): an unassigned Playlist track's header hint says where its clips are heard
    "playlist.routingHints",
};
// On by default since 0.1.33 (round 190so): new extras that show nothing until used (a pin) or take no FL gesture (FL does
// nothing on a double-click on its empty workspace)
inline constexpr std::string_view onSince0133[] = {
    "playlist.pinnedTracks",
    "general.emptyDoubleClick",
    "toolbar.meterValues", // (visual only; measured +0.2..0.5 % in the views under the toolbar)
    // round 190ss: shows nothing until something is pinned; a click FL leaves unused (live check 190ss); a wider header
    // (itself an extra, off by default) uses its room
    "toolbar.pinnedActions",
    "toolbar.keyboardMiddleClick",
    "playlist.headerRoom",
    "playlist.sliceEscape",    // round 190st (#339): FL does nothing with Escape while slicing
    "playlist.sliceHoverLine", // round 190st (#340): visual only, drawn while the Slice tool hovers
    "playlist.fileMarkerHints",   // round 190st (#316): hint text only
    "playlist.stretchSpeeds",     // round 190st (#314): visual only, while a stretch marker is pointed at or dragged
    "playlist.stretchGripOther",  // round 190st (#291): the Clip-launch and Simple layouts, no FL gesture there
    // round 190sv (issue #304): only a marker named "!..." or "=START" / "=END" does anything; FL's actions are unchanged
    "markers.commands",
    "markers.range",
    // round 190td (owner decision D1): LYNX's first Esc clears the selection (#217, as since 0.1.30), now with a switch;
    // the page's "FL-exact" button turns it off (FL closes the window and keeps the selection)
    "general.escClearsSelection",
    // round 190te (issue #356): the Clip-launch and Simple layouts only (the Pattern layout's switch stays off: an FL
    // project with a synced effect after a latent one would sound different from FL)
    "plugins.latencyTransportOther",
    // round 190tp: a header drag FL leaves unused (#365) and files FL's Ctrl+V ignores (#366); off with "FL-exact"
    "playlist.dragMovesTracks",
    "editing.pasteOsFiles",
    // round 190ua (#370): a slot's name dragged out of the Effects panel onto a strip, where FL does nothing; off with "FL-exact"
    "mixer.slotDragCopy",
    // round 190ut (#390): Shift+drag on a rack knob of a multi-selection, where FL's Shift does nothing (live check c06);
    // off with "FL-exact". (Its plain form, "rack.selectionControls", changes FL's plain drag and click: off.)
    "rack.shiftDragSelection",
};
// On by default since 0.1.34 (round 190ug, the owner's decision on the Live study's "best way?" row 1): dropped audio follows
// the tempo in the Clip-launch layout only, as in Live; the Pattern layout's own switch stays off (FL places audio at its
// own speed)
inline constexpr std::string_view onSince0134[] = {
    "audio.autoWarpDropClipLaunch",
    // round 190vj (the owner's 12-02 decision, option A of study 190uh): a Browser entry and a notice, no gesture, file or sound
    "browser.recentDownloads",
    // round 190vq (issue #407, the owner's brief): Clone leaves the other patterns' names; "FL-exact" turns it off
    "patterns.cloneKeepsNames",
};
// On by default since 0.1.35 (round 190wx, the 0.1.35 robustness brief): crash-prone plugins in a separate process
inline constexpr std::string_view onSince0135Hosting[] = { "plugins.crashProneSeparate" };
// Round 190y1 (pro audit C34, the owner's decision): the Master's loudness panel in the Simple layout (visual only; Simple is
// not FL, and the Pattern layout's own switch stays off)
inline constexpr std::string_view onSince0135Simple[] = { "mixer.loudnessSimple",
                                                          "simple.pastePreview" }; // (round 190yv, owner decision B-Q2: Simple only)
// On by default since 0.1.35 (round 190xm): visual only, drawn only in the case they name (a channel at -inf dB, a solo the
// Playlist doesn't show), the areas' tones; and the Simple layout's wheel scrolls a track a notch (issues #488 / #489; no
// FL gesture: the Pattern layout keeps FL's wheel)
inline constexpr std::string_view onSince0135[] = {
    "playlist.tempoBeatPreview", // round 190zk-C: visual only, a picture in the Tempo detection dialog
    "playlist.channelVolumeCue", // issue #376
    "playlist.insertSoloCue",    // issue #377
    "appearance.areaTones",      // issue #422: the areas' own tones (Theme.h colour::areas)
    "simple.wheelByTrack",       // issues #488 / #489
    "playlist.shortToolSets",    // round 190xw (B8): the Simple / Clip-launch layouts only; every tool key works
    "rack.stepLengths",          // issue #451 (round 190y6): a column and a menu; FL's 1/16 rows stay until one is changed
    // round 190wm (issue #468, the owner's decision): the output guard mutes only a signal that blew up (NaN / inf, +60 dBFS,
    // or over +24 dBFS for 0.3 s); a sane signal passes bit-exact. "FL-exact" turns it off
    "audio.outputGuard",
    "audio.loopGuard", // issue #468 (round 191m): holds the monitoring only when the output comes back on a monitored input
    "files.explainBlockedWrites", // round 191s (Discord): a refused recording / save / export says why; a dialog, no gesture or file change
    "appearance.panelFade",      // round 190yl (K-animation): LYNX's docked-panel fade, listed so FL-exact turns it off
    "playlist.trackSpacers",     // issue #503 (round 190yr): shows nothing until a spacer is inserted; FL-exact turns it off
    "mixer.trackSpacers",        // issue #503 (round 190yv): the Mixer's, the same
    // round 190yw (audit J-undo, the coordinator's decision): Undo / Undo backwards on top of the Piano roll's Edit menu
    // (FL has them only in its main Edit menu); two menu items, no gesture: "FL-exact" turns it off
    "pianoRoll.undoItems",
    "menus.shortcutsClose", // issue #533 (round 191j): shortcuts close an open menu and run (FL keeps them in the menu); FL-exact turns it off
    "midi.mapModesPattern", // round 193a (issue #497): MIDI Map Mode in the Pattern layout's Options menu, no key of FL's; "FL-exact" turns it off
    "record.captureReady", // round 190zb (F-captureMidi): a dot on Record, visual only; "FL-exact" turns it off
    // round 190zk (round 190zh's owner decision 1): a slot an automation clip switches (new in 0.1.35) crossfades as the
    // slot's own switch always did; "FL-exact" turns it off (FL's step)
    "mixer.automatedSlotFade",
    "mixer.sleepingSlots", // round 190zk (E-smartDisable a24bfd): a dim LED on a sleeping slot, visual only
    // round 190zg (owner decision D6 of round 190zb, option a): the audio editor's undo keys follow Alternate undo mode, and
    // undo for large samples starts on; "FL-exact" gives FL Edison's (Ctrl+Z toggles, the box starts unticked)
    "audioEditor.alternateUndo", "audioEditor.largeUndo",
    "plugins.formatInTitle", // issue #522 (round 190zs): "[VST3]" in plugin windows' titles, visual only; "FL-exact" turns it off
    "rack.stepPreview", // issue #536 (round 191k-B): a step turned on plays its channel once; "FL-exact" turns it off
    "plugins.popOutButton", // round 191u (d2): a button on docked plugin windows, visual only; "FL-exact" turns it off
    "plugins.drawnSizes",   // round 192c: a drawn instrument window comes back at its size; "FL-exact" turns it off (FL keeps the place alone)
    "toolbar.searchField",  // round 191u (a1): the palette's field, visual only
    "menus.lynxCategory",   // round 191u (b1): one more group at the top of the plugin menus, visual only
    "startPage.suggestions", // round 191u (b1): the start page's "Did you know" strip, visual only
    "toolbar.layoutSwitch",  // round 191u (c3, owner decision O1): a button by the menus, visual only
    "tips.layoutSuggest",    // round 191u (c4): a notice, at most twice ever
    "tips.didYouKnow",       // round 191u (f1): a notice, at most one a session
};
// On by default since 0.1.36 (round 192e): visual only, drawn only where an audio clip shows its samples
inline constexpr std::string_view onSince0136[] = {
    "playlist.softMiddleLine", // issue #277; FL-exact turns it off
    "playlist.patternRenamesTrack", // issues #563 / #557 (round 194t, the owner's decision): a track's default name follows its one pattern's
};
// On by default before 0.1.32 too: FL Studio's own behaviour (Esc, the start page), the Simple layout's loops (BandLab),
// and the stretched clips' loop (issue #25, the owner's choice)
// issue #501 (round 190yr): appearance.smoothView, the wheel's glide every version had (FL's own too), now with a switch
inline constexpr std::string_view onBefore0132[] = { "general.escCloses", "general.startPage", "simple.loopDetect", "general.stretchedClipsLoop",
                                                     "appearance.smoothView",
                                                     "general.tracker" }; // (#486, round 193d: the Tracker as every version since 0.1.31 had it)
// What FL Studio does: on for the two that are FL's own; every other extra off
inline constexpr std::string_view onInFlExact[] = { "general.escCloses", "general.startPage",
                                                    "appearance.smoothView", // (issue #501: FL's Playlist and Piano roll glide too)
                                                    "menus.flExact" }; // (round 191u: off by default; FL-exact puts the menus back)

// Round 190yl (audit K-lynxExtras d81b3a / 427811 / b44a9d): what the page says about the defaults. On by default and
// acting on a key, a click, a drag or the wheel (their lines say so; most use one FL Studio leaves unused, Esc clearing the
// selection is the owner's choice D1):
inline constexpr std::string_view gestureOn[] = {
    "general.emptyDoubleClick", "toolbar.keyboardMiddleClick", "toolbar.pinnedActions", "playlist.sliceEscape",
    "general.escClearsSelection", "playlist.dragMovesTracks", "editing.pasteOsFiles", "mixer.slotDragCopy",
    "rack.shiftDragSelection", "simple.wheelByTrack", "playlist.midiDrop", "browser.tabCompletes",
    "simple.pastePreview", // (round 190yv: Ctrl+V in the Simple layout)
    "audioEditor.alternateUndo", // (round 190zg: Ctrl+Z in the audio editor)
    "rack.stepPreview", // (issue #536, round 191k-B: a step click plays the channel)
    "general.tracker", // (#486, round 193d: off, Shift+F7 is the user's)
};
// On by default and changing the sound or its timing (the page's intro names each one, from this list)
inline constexpr std::string_view soundOn[] = {
    "general.stretchedClipsLoop", "simple.loopDetect", "audio.autoWarpDropClipLaunch", "plugins.latencyTransportOther",
};

constexpr bool listed (std::string_view id, const std::string_view* first, const std::string_view* last) noexcept
{
    for (auto* i = first; i != last; ++i)
        if (*i == id)
            return true;
    return false;
}
// the default of a new profile (and of an extra the user never set)
constexpr bool defaultOn (std::string_view id) noexcept
{
    return listed (id, std::begin (onSince0132), std::end (onSince0132)) || listed (id, std::begin (onSince0133), std::end (onSince0133))
           || listed (id, std::begin (onSince0134), std::end (onSince0134)) || listed (id, std::begin (onSince0135), std::end (onSince0135))
           || listed (id, std::begin (onSince0135Hosting), std::end (onSince0135Hosting))
           || listed (id, std::begin (onSince0135Simple), std::end (onSince0135Simple))
           || listed (id, std::begin (onSince0136), std::end (onSince0136))
           || listed (id, std::begin (onBefore0132), std::end (onBefore0132));
}
// the default through 0.1.31 (files without the user-set list)
constexpr bool defaultOnBefore0132 (std::string_view id) noexcept { return listed (id, std::begin (onBefore0132), std::end (onBefore0132)); }
constexpr bool gestureDefault (std::string_view id) noexcept { return listed (id, std::begin (gestureOn), std::end (gestureOn)); }
constexpr bool soundDefault (std::string_view id) noexcept { return listed (id, std::begin (soundOn), std::end (soundOn)); }
// the page's "FL-exact" button
constexpr bool flExactOn (std::string_view id) noexcept { return listed (id, std::begin (onInFlExact), std::end (onInFlExact)); }

// --- ui-options.txt ----------------------------------------------------------------------------------------------------
inline constexpr std::string_view userSetKey = "extrasUserSet";

// The ui-options.txt key of an extra ("ui-options.txt:shadeFadedAudio" -> "shadeFadedAudio"); empty when the
// preference lives in another file (the game controller: midi-settings.txt, never on by default).
constexpr std::string_view uiKeyOf (const Item& item) noexcept
{
    constexpr std::string_view file = "ui-options.txt:";
    return item.settingsKey.substr (0, file.size()) == file ? item.settingsKey.substr (file.size()) : std::string_view {};
}

// The ids the user set, this session (message thread only): read with the file, written with it
inline std::set<std::string>& userSet()
{
    static std::set<std::string> ids;
    return ids;
}

inline std::set<std::string> parseUserSet (std::string_view text)
{
    std::set<std::string> ids;
    while (! text.empty())
    {
        const auto comma = text.find (',');
        auto id = text.substr (0, comma);
        while (! id.empty() && (id.front() == ' ' || id.front() == '\t'))
            id.remove_prefix (1);
        while (! id.empty() && (id.back() == ' ' || id.back() == '\t' || id.back() == '\r'))
            id.remove_suffix (1);
        if (! id.empty())
            ids.insert (std::string (id));
        if (comma == std::string_view::npos)
            break;
        text.remove_prefix (comma + 1);
    }
    return ids;
}

inline std::string userSetText (const std::set<std::string>& ids)
{
    std::string text;
    for (const auto& id : ids)
        text += (text.empty() ? "" : ",") + id;
    return text;
}

namespace detail
{
inline std::string_view trimmed (std::string_view s) noexcept
{
    while (! s.empty() && (s.front() == ' ' || s.front() == '\t'))
        s.remove_prefix (1);
    while (! s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
        s.remove_suffix (1);
    return s;
}
// "key=value": the key and the value, trimmed (no '=': an empty key)
inline std::pair<std::string_view, std::string_view> keyValue (std::string_view line) noexcept
{
    const auto eq = line.find ('=');
    if (eq == std::string_view::npos)
        return {};
    return { trimmed (line.substr (0, eq)), trimmed (line.substr (eq + 1)) };
}
} // namespace detail

// Loading ui-options.txt: reads the user-set list into userSet() (or, from a file written before 0.1.32, works it out
// from the values that differ from the old defaults), then puts each extra the user never set at its default: its line
// gets the default's value. `lines` are the file's lines, changed in place before the loader reads them. A new profile
// (no file, no lines) keeps every preference's own initial value, which is the default.
inline void followDefaults (std::vector<std::string>& lines)
{
    auto& set = userSet();
    set.clear();
    bool known = false;
    for (const auto& line : lines)
        if (const auto [key, value] = detail::keyValue (line); key == userSetKey)
        {
            set = parseUserSet (value);
            known = true;
        }
    if (! known)
        for (const auto& item : items)
            if (const auto key = uiKeyOf (item); ! key.empty())
                for (const auto& line : lines)
                    if (const auto [k, value] = detail::keyValue (line); k == key && (value == "1") != defaultOnBefore0132 (item.id))
                        set.insert (std::string (item.id));
    for (const auto& item : items)
    {
        const auto key = uiKeyOf (item);
        if (key.empty() || set.count (std::string (item.id)) > 0)
            continue;
        for (auto& line : lines)
            if (const auto [k, value] = detail::keyValue (line); k == key && (value == "1") != defaultOn (item.id))
                line = std::string (key) + "=" + (defaultOn (item.id) ? "1" : "0");
    }
}

// Writing ui-options.txt: `text` is what is about to be written ("\nkey=value" lines); every extra whose value there
// differs from its default joins userSet(). Returns the line to append ("\nextrasUserSet=...").
inline std::string noteUserChoices (std::string_view text)
{
    std::map<std::string_view, std::string_view> values;
    for (std::string_view rest = text; ! rest.empty();)
    {
        const auto end = rest.find ('\n');
        if (const auto [k, value] = detail::keyValue (rest.substr (0, end)); ! k.empty())
            values[k] = value;
        if (end == std::string_view::npos)
            break;
        rest.remove_prefix (end + 1);
    }
    auto& set = userSet();
    for (const auto& item : items)
        if (const auto key = uiKeyOf (item); ! key.empty())
            if (const auto v = values.find (key); v != values.end() && (v->second == "1") != defaultOn (item.id))
                set.insert (std::string (item.id));
    return "\n" + std::string (userSetKey) + "=" + userSetText (set);
}
} // namespace lynx::extras
