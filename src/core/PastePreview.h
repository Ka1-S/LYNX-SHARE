#pragma once

// Round 190yv (190vp owner question B-Q2, FL Studio Mobile 5.0's "paste preview"; rea034_190vp/static/bandlab-flm-gaps.md
// F4): in the Simple layout Ctrl+V first shows a ghost of the copied clips that follows the mouse along the timeline (on
// the grid, the clips keep their tracks and spacing); a click drops them there as one "paste" step, Enter drops them where
// the ghost is, Esc or a right-click cancels. The Pattern and Clip-launch layouts keep their paste at once (FL's rule,
// Live's insert marker: core/PastePlace.h). A LYNX extra, Settings › LYNX extras "Paste shows where the clips land
// first (Simple)" (ui-options.txt pastePreview), on by default: it changes what Ctrl+V does in Simple. No JUCE.

#include <cstdint>

namespace lynx::pastepreview
{
inline bool enabled = true;

// where the clips land: the ghost's start `at` for the copied clips whose earliest start is `first`, a clip's new start
constexpr std::int64_t landing (std::int64_t clipStart, std::int64_t first, std::int64_t at) noexcept { return clipStart - first + at; }
} // namespace lynx::pastepreview
