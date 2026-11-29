#pragma once

// Round 190st (issues #339, #340): the Playlist's Slice tool (EditTool::knife). FL 2026 (live check 190st raw/g-s*)
// draws a thin blue vertical line at the pointer while the tool is held (from the top of the press's track to the bottom
// of the pointer's, a chevron at each end; slanted from the press point with Shift), none while it only hovers, and cuts
// on release: Escape does nothing there. Two LYNX extras, each in Settings › LYNX extras (ui/WorkflowExtras.cpp keeps them in
// ui-options.txt), on by default (the owner's extras rule of 2026-11-23: no FL gesture does anything there today, and the
// hover line only draws):
//  - sliceextras::escapeCancels (#339): Escape while the Slice tool is held drops the cut; nothing changes.
//  - sliceextras::hoverLine (#340): while the Slice tool only hovers the arrangement, the same line, fainter, shows where
//    a click would cut (snapped as the click would be).
// No JUCE.

namespace lynx::sliceextras
{
inline bool escapeCancels = true;
inline bool hoverLine = true;

// FL 2026's line while the Slice tool is held (190st raw/g-s1, g-s2, 1920 x 1080 at 100 %): 1 px #72a3ff with an
// anti-aliased #3c77f2 column on its left. The hover line is the same at this alpha.
inline constexpr unsigned lineColour = 0xff72a3ffu;
inline constexpr unsigned lineEdgeColour = 0xff3c77f2u;
inline constexpr float hoverAlpha = 0.45f;
} // namespace lynx::sliceextras
