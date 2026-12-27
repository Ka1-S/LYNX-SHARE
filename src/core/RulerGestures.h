#pragma once

// What a press on the Playlist's ruler does, FL Studio 2026's rules, without JUCE (tests/Sel168tTests.inc).
//
// FL evidence [DECOMP FLEngine_x64.dll, docs/analise/REA_rodada168t.md §1]: TEventEditForm.TimePanelMouseDown
// (0xe56bf0) / TimePanelMouseMove (0xe57670) / TimePanelMouseUp (0xe58d10); tool numbers from the DFM (SelectBtn
// Tag 4, ZoomBtn Tag 5).
//   - right + Ctrl, or the Zoom tool (either button): a range drag that zooms the view to it on release;
//   - right (no Ctrl), outside the marker tags: a time selection drag; when a selection exists, the press moves its
//     nearer edge (the farther one stays the anchor);
//   - right on a marker tag (Select / Zoom tools excepted): the marker menu;
//   - left with Ctrl, Shift or a double click, or with the Select tool: a time selection drag, the clips in it
//     selected; Shift with a selection: the selection moves (its length kept); on a marker tag: the time between
//     that marker and the next one;
//   - plain left: on a marker tag, the marker; elsewhere the song position (scrub).
// LYNX-own on top of FL: a right click released in place with no selection opens LYNX's ruler menu (FL: nothing);
// Ctrl+Shift+drag inside the selection moves it WITH its clips (what LYNX's Shift+drag did before 168t).

#include <algorithm>
#include <cstdint>

#include "core/EditorGestures.h"
#include "core/ModifierMap.h"

namespace lynx::ruler
{
enum class Action
{
    seek,            // scrub the song position
    marker,          // the marker under the mouse (LYNX: go to it)
    markerMenu,      // the menu of the marker under the mouse
    markerSpan,      // time selection from this marker to the next one
    select,          // a new time selection, anchored at the press
    adjust,          // the nearer edge of the selection follows the mouse
    moveSelection,   // the time selection moves, keeping its length
    moveWithClips,   // LYNX: the time selection moves with the clips in it
    zoomRange        // a range that the view zooms to on release
};

struct Press
{
    modmap::Fl mods;
    int clicks = 1;            // 2 = the second press of a double click
    EditTool tool = EditTool::pencil;
    bool onMarkerTag = false;
    bool hasSelection = false;
    bool insideSelection = false;
    bool anyToolSeeks = false; // #227 (round 190nq): the LYNX extra below is on
    bool selectionDrag = false; // #409 (round 190vm): selectionDragsIn (the layout) — the plain drag moves / resizes
    int part = 0;               // #409: the SelectionPart under the press (selectionPartAt)
};

// #227 (round 190nq), a LYNX extra, off by default (FL 2026 checked: with the Select tool a click on the Playlist's ruler
// leaves the song position where it is, [SHOT] 190nq f03c / f04c; with the Paint tool it moves it, f05c): "A click on the
// ruler moves the song position with every tool". On: the Select and Zoom tools' plain left press on the ruler scrubs as
// the other tools' does (a Ctrl drag, a double click or the right button still select / zoom a range; issue #592, round 193c: a
// Ctrl+click released in place also moves the song position, in both editors, only while this is on). Settings › LYNX extras,
// ui-options.txt "rulerSeeksAnyTool". Playlist and Piano roll.
inline bool& seekWithAnyTool() noexcept
{
    static bool on = false;
    return on;
}

// Issue #409 (round 190vm, yannikthegenius), a LYNX extra, off by default in the Pattern layout (FL's plain press on the
// ruler sets the song position, even inside the selection): "Drag a time selection on the ruler: move it, or resize it at
// its edges". On, a plain left press (no modifier, one click, any tool but Zoom) inside the selection moves it (FL's
// Shift+drag) and one on its edge handle moves that edge (FL's right-drag). Always on in the Clip-launch and Simple
// layouts (Live drags its loop brace and its ends). Settings › LYNX extras, ui-options.txt "timeSelectionDrag".
inline bool& timeSelectionDrag() noexcept
{
    static bool on = false;
    return on;
}
inline bool selectionDragsIn (bool patternLayout) noexcept { return ! patternLayout || timeSelectionDrag(); }
// The edge handles' reach in px, either side of the edge (the selection narrower than two reaches: its inner half moves it)
constexpr int edgeHandleReach = 5;
enum class SelectionPart { none, inside, startEdge, endEdge };
// Which part of the selection [fromX, toX) a press at `x` is on
constexpr SelectionPart selectionPartAt (double x, double fromX, double toX) noexcept
{
    if (toX <= fromX)
        return SelectionPart::none;
    const auto reach = std::min ((double) edgeHandleReach, (toX - fromX) / 4.0);
    const auto dStart = x > fromX ? x - fromX : fromX - x, dEnd = x > toX ? x - toX : toX - x;
    if (dStart <= reach && dStart <= dEnd)
        return SelectionPart::startEdge;
    if (dEnd <= reach)
        return SelectionPart::endEdge;
    return x >= fromX && x < toX ? SelectionPart::inside : SelectionPart::none;
}

constexpr Action press (const Press& p) noexcept
{
    const auto selectTool = p.tool == EditTool::lasso, zoomTool = p.tool == EditTool::zoom;

    // #409 (round 190vm): the extra's plain drag on the selection or its edges
    if (p.selectionDrag && p.hasSelection && ! p.mods.right && ! p.mods.ctrl && ! p.mods.shift && p.clicks < 2 && ! zoomTool && ! p.onMarkerTag)
    {
        if (p.part == (int) SelectionPart::startEdge || p.part == (int) SelectionPart::endEdge)
            return Action::adjust;
        if (p.part == (int) SelectionPart::inside)
            return Action::moveSelection;
    }

    if (p.anyToolSeeks && (selectTool || zoomTool) && ! p.mods.right) // #227: as with every other tool
        return press (Press { p.mods, p.clicks, EditTool::pencil, p.onMarkerTag, p.hasSelection, p.insideSelection, false, p.selectionDrag, p.part });

    if (p.mods.right)
    {
        if (p.mods.ctrl || zoomTool)
            return Action::zoomRange;
        if (p.onMarkerTag && ! selectTool && ! zoomTool)
            return Action::markerMenu;
        return p.hasSelection ? Action::adjust : Action::select;
    }

    if (zoomTool)
        return Action::zoomRange;

    if (p.mods.ctrl || p.mods.shift || p.clicks >= 2 || selectTool)
    {
        if (p.mods.shift && p.hasSelection)
            return p.mods.ctrl && p.insideSelection ? Action::moveWithClips : Action::moveSelection;
        if (p.onMarkerTag)
            return Action::markerSpan;
        return Action::select;
    }

    return p.onMarkerTag ? Action::marker : Action::seek;
}

// The anchor of an `adjust` press at `tick`: the selection's edge farther from it.
constexpr std::int64_t adjustAnchor (std::int64_t from, std::int64_t to, std::int64_t tick) noexcept
{
    const auto toStart = tick > from ? tick - from : from - tick;
    const auto toEnd = tick > to ? tick - to : to - tick;
    return toEnd < toStart ? from : to;
}

// The time selection after moving [from, to) by `delta` ticks: never before the song's start, length kept.
struct Range
{
    std::int64_t from = 0, to = 0;
};

constexpr Range moved (std::int64_t from, std::int64_t to, std::int64_t delta) noexcept
{
    const auto d = std::max (delta, -from);
    return { from + d, to + d };
}

// FL's Shift+drag of a time selection (FUN_00e57670, its mode 2; REA_rodada192e.md): the distance from `anchor` to `here`
// goes to the nearest multiple of `step` (1: free), so a selection off the grid keeps its offset; the anchor follows by
// what the selection really moved, so past the start of the song it goes on in whole steps from there.
constexpr std::int64_t dragBy (std::int64_t from, std::int64_t& anchor, std::int64_t here, std::int64_t step) noexcept
{
    const auto s = std::max<std::int64_t> (1, step), distance = here - anchor;
    const auto steps = distance >= 0 ? (distance + s / 2) / s : -((-distance + s / 2) / s);
    const auto delta = std::max (steps * s, -from);
    anchor += delta;
    return delta;
}

// A right press released within `slop` pixels counts as a click (no drag).
constexpr bool isClick (int dx, int dy, int slop = 3) noexcept
{
    return dx * dx + dy * dy < slop * slop;
}
} // namespace lynx::ruler
