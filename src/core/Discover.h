#pragma once

// Round 191u (0.1.35, the owner's ask: "LYNX's own features must be shown and suggested; someone coming from Ableton can't
// guess they must switch the layout; the menus may need a better distribution"; study /mnt/e/lynx-work/ux036_191r/
// PROPOSAL.md). The switches and the small rules of the discoverability package: every new visual element is a LYNX extra
// (Settings › LYNX extras, core/LynxExtras.h) on by default, and the FL-exact preset turns them all off and puts the menus
// back exactly as 0.1.34 built them ("menus.flExact"). No FL gesture or shortcut changes.
//
// No JUCE: tests/Discover191uTests.inc.

#include <string>

#include "core/LayoutStyle.h"

#ifndef TR_NOOP
#define TR_NOOP(text) text
#endif

namespace lynx::discover
{
// --- the switches (ui-options.txt keys; the default-on ones are written only when off) ---------------------------------
// "plugins.popOutButton" (item d2): a pop-out button in a docked plugin window's title strip, left of minimise and ×; on a
// detached window the wrapper header has "Dock back" beside the pin. FL's docked title has no such button (its ▸ menu's
// "Detached" stays).
inline bool popOutButton = true; // "pluginPopOutButton"
// "menus.flExact" (items c1, c2, e1): off by default. On (and in the FL-exact preset) the menu bar is 0.1.34's: Layout style
// in the middle of View with its old names, Help's "Welcome..." without Work like, no LYNX SHARE sections.
inline bool menusFlExact = false; // "menusFlExact"

// "toolbar.searchField" (round 2, item a1; owner decision O2): the command palette's magnifier is a field reading
// "Search ( ? )" where the row has room (the icon alone below that). Off: the plain magnifier of 0.1.34.
inline bool searchField = true; // "toolbarSearchField"
// "menus.lynxCategory" (round 2, item b1): the Add and mixer slot menus start with a "LYNX SHARE" group of LYNX's own
// instruments and effects (they stay in their FL folders too), and the Plugin picker has a "LYNX" chip.
inline bool lynxCategory = true; // "menusLynxCategory"
// "startPage.suggestions" (round 2, item b1): the start page's "Did you know" strip (three of LYNX's own features, Try it
// and ×) and its "Choose a layout" way to start. The strip's own tick hides the cards too (did-you-know.txt "show").
inline bool startSuggestions = true; // "startPageSuggestions"
// "toolbar.layoutSwitch" (round 3, item c3; owner decision O1): a compact "<icon> Pattern" button right of the menus that
// opens the three layouts and Work like (Logic's mode badge). On in every layout; the FL-exact preset turns it off.
inline bool layoutSwitch = true; // "toolbarLayoutSwitch"
// "toolbar.litPinCue" (issue #588, round 193c): a pinned action that is on also shows a 3 px accent bar at its left edge and
// its name in bold, so "on" is not told by colour alone (a pin with an orange or yellow colour of its own looked lit).
// Visual only, on by default; the FL-exact preset turns it off (the accent fill and border alone, as before).
inline bool litPinCue = true; // "toolbarLitPinCue"
// "tips.layoutSuggest" (round 3, item c4): "Coming from Ableton Live?" once an .als opens in the Pattern / Simple layout or
// Live keys are pressed there (core/Onboarding.h canSuggestLayout has the limits)
inline bool layoutSuggest = true; // "tipsLayoutSuggest"
// "tips.didYouKnow" (round 3, item f1): one "Did you know" tip a session when what you do shows a feature would help
// (core/FeatureMap.h tipTriggers)
inline bool didYouKnow = true; // "tipsDidYouKnow"

// The menus as 0.1.34 built them
inline bool flExactMenus() noexcept { return menusFlExact; }
// The "LYNX SHARE" groups of the plugin menus (FL-exact menus leave them out too)
inline bool lynxCategoryShown() noexcept { return lynxCategory && ! menusFlExact; }

// --- View › Layout (item c2) ---------------------------------------------------------------------------------------------
// The layout's short name for the row at the top of View ("Layout: Pattern") and the toolbar's switch
inline const char* layoutShortName (layoutstyle::Style s) noexcept
{
    switch (s)
    {
        case layoutstyle::Style::clipLaunch: return TR_NOOP ("Clip-launch");
        case layoutstyle::Style::simple: return TR_NOOP ("Simple");
        default: return TR_NOOP ("Pattern");
    }
}

// The submenu's names say what each layout is like (product names as plain text, as the welcome card has them)
inline const char* layoutMenuName (layoutstyle::Style s) noexcept
{
    switch (s)
    {
        case layoutstyle::Style::clipLaunch: return TR_NOOP ("Clip-launch (Ableton Live)");
        case layoutstyle::Style::simple: return TR_NOOP ("Simple (BandLab)");
        default: return TR_NOOP ("Pattern (FL Studio)");
    }
}

// 0.1.34's names, kept for "menus.flExact"
inline const char* layoutMenuNameFlExact (layoutstyle::Style s) noexcept
{
    switch (s)
    {
        case layoutstyle::Style::clipLaunch: return TR_NOOP ("Clip-launch workflow");
        case layoutstyle::Style::simple: return TR_NOOP ("Simple workflow");
        default: return TR_NOOP ("Pattern workflow (default)");
    }
}
} // namespace lynx::discover
