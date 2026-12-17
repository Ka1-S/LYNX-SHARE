#pragma once

// Round 190zu-A (190zq's owner decision 1): whether a song plays its automation inside the units it drives
// (RackState::unitSplit, core/RackRenderer.cpp) rather than on the whole-mix 128-sample grid: LYNX's own timing, every
// channel and effect slot at revision 23 or later, and only what that law covers. A render song standing in for another
// (stems, stand-ins, a Master-neutral render: Song::automationChunks) keeps the grid when its song does.

namespace lynx
{
struct Song;
bool unitSplitSong (const Song& song) noexcept;
} // namespace lynx
