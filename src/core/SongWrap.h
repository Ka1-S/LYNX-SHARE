#pragma once

// Round 190uq (round 190un's finding; Discord 12-03): where Song mode's transport goes back to the start.
// Song::songLength() is the end of the last clip, exactly where FL loops Song mode; with nothing arranged it is the current
// pattern's length (at least a bar), and the transport looped that bar. That wrap is a jump, and a jump ends every voice
// (RackRenderer: allNotesOff), so a key held live and a launched Clip-launch clip were cut at each bar line.
// Now nothing wraps while nothing is arranged: the position runs on. What is shown keeps each layout's model —
// AudioEngine::songPlayheadTicks: FL's empty song looping its bar in the Pattern and Simple layouts (FL 2026, round 190uq:
// 1:01 → 1:16 → 1:04 ...), Live's empty Arrangement running on in the Clip-launch layout (Live 12.4, loop off: 1.1.1 →
// 4.3.3). Plain functions of the song; no JUCE.

#include <cstdint>

#include "core/PatternBlocks.h"
#include "core/Song.h"
#include "core/VideoTrack.h"

namespace lynx::songwrap
{
// Something is arranged: a clip in the Playlist, a Pattern Block or a video clip (Song::songLength() is their end).
inline bool arranged (const Song& song) noexcept
{
    return ! song.playlist.empty() || patternblocks::end (song) > 0 || videotrack::videoEnd (song.videoTracks) > 0.0;
}

// Where Song mode's transport wraps: Song::songLength(), or 0 (no wrap: the position runs on) while nothing is arranged.
inline std::int64_t wrapLength (const Song& song) noexcept { return arranged (song) ? song.songLength() : 0; }
} // namespace lynx::songwrap

namespace lynx::songwrap
{
// Round 190us (queue item 134, 190uq's owner question 2): the Clip-launch layout plays on past the arranged song's end,
// as Ableton Live's Arrangement does with Loop off (Live 12, checked live in round 190us: the position runs on past the
// last clip and launched Session clips play on), so a launched clip is never cut by the song's wrap (a wrap is a jump,
// and a jump ends every voice). The loop region looping (Song::loopPlays) still loops; FL's Performance mode keeps its
// loop back to the Start marker. Pattern and Simple keep FL's Song mode, which loops at the song's end.
inline bool playsOnPastEnd (const Song& song, bool clipLaunchLayout) noexcept
{
    return clipLaunchLayout && song.mode == PlayMode::song && ! song.loopPlays() && ! song.performanceMode;
}
} // namespace lynx::songwrap
