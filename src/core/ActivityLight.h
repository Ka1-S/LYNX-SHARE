#pragma once

// The Channel rack's activity light (round 190ih, PLAN R4: DC-8, DE-6). FL's manual (Channel Rack, "Channel Selector
// (outer border) / Activity indicator (inner region)") and the 190if capture of FL 2026
// (shots/fl-rack-selector-typingkey-before-during-after.png): a typing-keyboard note lights the channel's selector
// brightly at note-on, it dims while the note is held and goes dark after the release. The light follows every note
// the channel plays (song, pattern, typing keyboard, MIDI, Piano roll preview), not only the steps.
//
// One step per UI frame. `strikes` is the engine's per-channel counter of blocks that struck a note
// (AudioEngine::noteStrikes): a change is a new note-on, even one shorter than a frame. With Settings › Animations off
// the light is steady: on while a note sounds (or for the one frame of a short note), off otherwise.
// The decay constants are LYNX's reading of the capture (FL's exact timing is REA question Q-3, still open). They are
// per 1/30 s (the rack's 30 Hz timer, which stepped them before round 190xz); `elapsedMs` applies them per second of
// display time, so the Channel rack's display-rate frames (ui/FrameTicker.h) fade the light at the same speed. A step
// of exactly 1/30 s is bit for bit the old per-tick law.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lynx::activity
{
constexpr float peak = 1.0f;        // at note-on
constexpr float held = 0.4f;        // a held note dims to this
constexpr float holdDecay = 0.78f;  // per frame, towards `held` (≈ 0.13 s to settle at 30 Hz)
constexpr float releaseDecay = 0.55f; // per frame after the release (dark in ≈ 0.15 s)
constexpr float off = 0.04f;        // below this the light is out

struct Light
{
    float level = 0.0f;
    std::uint32_t seen = 0;
    bool primed = false; // the first look only learns the counter (opening the rack lights nothing)
};

constexpr double tickMs = 1000.0 / 30.0; // (the period the decay constants are written for)

// a per-tick decay over `elapsedMs` of display time (exactly `perTick` for one tick)
inline float decayFor (float perTick, double elapsedMs) noexcept
{
    const auto ticks = std::clamp (elapsedMs / tickMs, 0.0, 30.0);
    return ticks == 1.0 ? perTick : (float) std::pow ((double) perTick, ticks);
}

// advances one frame of `elapsedMs` (default: one 30 Hz tick); returns the new level (0 … 1)
inline float step (Light& light, std::uint32_t strikes, bool sounding, bool fade, double elapsedMs = tickMs) noexcept
{
    const auto struck = light.primed && strikes != light.seen;
    light.seen = strikes;
    light.primed = true;
    if (! fade)
        light.level = struck || sounding ? peak : 0.0f;
    else if (struck)
        light.level = peak;
    else if (sounding)
        light.level = light.level > held ? held + (light.level - held) * decayFor (holdDecay, elapsedMs) : light.level;
    else
    {
        const auto next = light.level * decayFor (releaseDecay, elapsedMs);
        light.level = next < off ? 0.0f : next;
    }
    return light.level;
}

// the drawn shade (a repaint only when it changes)
inline int shade (float level) noexcept { return (int) (level * 24.0f + 0.5f); }

// nothing to draw at the next step without a new strike: out, or a held note's steady shade
inline bool resting (const Light& light, bool sounding, bool fade) noexcept
{
    if (! sounding)
        return light.level <= 0.0f;
    return ! fade || shade (light.level) == shade (held);
}

// a step would change what is drawn: a new strike, a note starting or ending, a light still fading (the rack's frame
// ticker keeps running while one does)
inline bool wantsStep (const Light& light, std::uint32_t strikes, bool sounding, bool fade) noexcept
{
    if (! light.primed || strikes != light.seen)
        return true;
    if (! fade)
        return (light.level > 0.0f) != sounding;
    return ! resting (light, sounding, fade);
}
} // namespace lynx::activity
