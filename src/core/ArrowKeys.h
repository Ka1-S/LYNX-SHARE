#pragma once

// Round 190tb (details pass for 0.1.33, capture 190tb A9x / B3x, FL 2026 checked live): in FL's Piano roll and Playlist
// the arrow keys without a modifier scroll the view — Up / Down three semitones in the Piano roll and one track in the
// Playlist, Left / Right a few pixels in the Piano roll — and leave the selection where it is; Shift+Up / Down transposes
// the selected notes a semitone (moves the selected clips a track), Shift+Left / Right shifts them, Ctrl+Up / Down
// transposes an octave. LYNX had the plain arrows move the selection as well (a LYNX extra since round 167j, Live's way),
// on in every layout. Now the Pattern layout scrolls as FL does; the Clip-launch and Simple layouts keep Live's plain
// arrows. The LYNX extra "Arrow keys move the selection without Shift" brings the plain arrows back in the Pattern layout.
// An app setting (ui-options.txt "plainArrowsMove"), off by default.

#include <atomic>

namespace lynx::arrowkeys
{
inline std::atomic<bool>& plainMovesFlag() noexcept
{
    static std::atomic<bool> on { false };
    return on;
}
inline bool plainMoves() noexcept { return plainMovesFlag().load (std::memory_order_relaxed); }
inline void setPlainMoves (bool on) noexcept { plainMovesFlag().store (on, std::memory_order_relaxed); }

// Whether an arrow key with no modifier scrolls the editor's view (FL) instead of moving the selection.
inline bool plainScrolls (bool patternLayout) noexcept { return patternLayout && ! plainMoves(); }

constexpr int pianoRollRowsPerKey = 3;   // FL: Up / Down = 54 px at 18 px a row (capture B3x)
constexpr int pianoRollPixelsPerKey = 3; // FL: Left / Right = 2-3 px (capture B3b / B3x)
} // namespace lynx::arrowkeys
