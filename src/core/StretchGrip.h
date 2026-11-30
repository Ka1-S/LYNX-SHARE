#pragma once

// Issue #291 (round 190st, the owner's decision of 2026-11-29): stretch a long audio clip at any zoom. A LYNX extra: with
// the Playlist's STRETCH switch on (FL's ClipStretchBtn), the band under an audio clip's title is a grip:
//  - drag: the clip stretches from its start so that the grabbed point of its audio follows the mouse (grab a beat you can
//    see, drop it on the grid line you want); it snaps to the grid, Alt = no snap (FL's convention), Shift = fine (a tenth
//    of the mouse move);
//  - wheel: one grid step at the pointer (the point under the mouse moves one step), Alt = a tenth of a step;
//  - keys (Manage shortcuts, unbound): the selected audio clips one grid step (or a tenth) longer / shorter.
// FL 2026 (live check 190st, raw/g-c0123, g-d123): with STRETCH on, a drag in that band moves the clip and the wheel
// scrolls; Ctrl+Alt+drag is FL's selection box and Ctrl+Alt+wheel zooms. So the grip changes an FL gesture: off by
// default in the Pattern layout, on in the Clip-launch and Simple layouts (each its own switch in Settings › LYNX
// extras; ui/WorkflowExtras.cpp keeps them in ui-options.txt). Not saved in projects. No JUCE.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lynx::stretchgrip
{
inline bool patternOn = false; // "playlist.stretchGrip": the Pattern (FL) layout
inline bool otherOn = true;    // "playlist.stretchGripOther": the Clip-launch and Simple layouts

inline bool enabled (bool patternLayout) noexcept { return patternLayout ? patternOn : otherOn; }

inline constexpr int bandHeight = 8;     // px under the clip's title (the warp markers' flag strip)
inline constexpr double fineFactor = 0.1; // Shift (drag) / Alt (wheel, keys): a tenth
inline constexpr double minStretch = 0.01, maxStretch = 100.0; // Clip::stretch's own range

// The new length of a clip of `length` ticks whose audio point `grab` ticks from its start is dropped `target` ticks from
// its start (both > 0), kept within the clip stretch's range around `stretch` (the clip's stretch before). 0: no change.
inline std::int64_t lengthFor (std::int64_t length, double grab, double target, double stretch = 1.0) noexcept
{
    if (length <= 0 || ! (grab > 0.0) || ! (target > 0.0))
        return 0;
    auto ratio = target / grab;
    ratio = std::clamp (ratio, minStretch / std::max (1.0e-9, stretch), maxStretch / std::max (1.0e-9, stretch));
    return std::max<std::int64_t> (1, (std::int64_t) std::llround ((double) length * ratio));
}

// The target of a drag: where the grabbed point goes. `pointer` is the tick under the mouse now, `down` the tick under
// it at the press (= `grab` + start), `fine`: a tenth of the move.
inline double dragTarget (double grabTick, double downTick, double pointerTick, bool fine) noexcept
{
    return fine ? grabTick + (pointerTick - downTick) * fineFactor : pointerTick;
}

// The new length for `notches` wheel notches (or key presses; > 0 longer) of `step` ticks at the point `grab` ticks from
// the clip's start (the end itself for the keys: grab = length)
inline std::int64_t lengthForSteps (std::int64_t length, double grab, double step, double notches, double stretch = 1.0) noexcept
{
    return lengthFor (length, grab, grab + step * notches, stretch);
}
} // namespace lynx::stretchgrip
