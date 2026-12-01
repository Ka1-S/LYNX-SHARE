#pragma once

// Issue #365 (round 190tp): moving a Playlist track by dragging its header. Round 190jf (B17) made Alt+drag move a track
// with its folder (FL 2026's Alt+press on a header is a plain click and its drag does nothing). FL 2026 (live check,
// docs/analise/REA_rodada190tp.md) does nothing either when the plain area of a header is dragged without a modifier: the
// press selects the track alone and the drag goes nowhere (FL reorders tracks with Shift+wheel over the headers and the
// track menu's Move up / down; its only header drags are Ctrl's range, Ctrl+Shift's add / remove, the right-edge strip's
// range and the bottom edge's resize). So a plain drag is free, and the LYNX extra "playlist.dragMovesTracks" (on by
// default, Settings › LYNX extras; ui-options.txt "trackDragMoves") makes it move the track as Alt+drag does. Off: FL's
// way (only Alt+drag moves). The Simple layout's headers keep their own presses (no move there, as before).
//
// No JUCE: tests/TrackMove190tpTests.inc.

namespace lynx::trackmovedrag
{
inline bool plainDragMoves = true;

// Whether a left press on a header's plain area (not its LED, buttons, arrow or resize band) starts the move drag.
// A press that does not leave its row moves nothing (core/FolderDrag.h: the drop changes nothing), so a click stays a click.
constexpr bool startsMove (bool alt, bool ctrl, bool shift, bool plainDragOn, bool simpleHeaders) noexcept
{
    if (simpleHeaders || ctrl || shift)
        return false;
    return alt || plainDragOn;
}
} // namespace lynx::trackmovedrag
