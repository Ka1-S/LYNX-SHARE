#pragma once

// Issue #277 (round 192e): the middle line over audio clips. FL Studio's Playlist draws a line of one screen pixel through
// the middle of every audio clip, in the waveform's own color. Zoomed in until the samples themselves are drawn
// (ui::sampleDetailFrames) the wave is a line of one pixel too, and the two can't be told apart. Playlist > View > "Middle
// line over audio clips": as in FL; soft (the default: over the samples the line steps back and the wave is a little
// stronger, zoomed out it is FL's picture); off. A view option (ui-options.txt "softMiddleLine", "hideMiddleLine"). No JUCE.

namespace lynx::middleline
{
enum class Law { asInFl, soft, off };

inline bool softOn = true;  // "playlist.softMiddleLine" (LYNX extra)
inline bool hidden = false; // the menu's Off

inline Law law() noexcept { return hidden ? Law::off : softOn ? Law::soft : Law::asInFl; }
inline void set (Law l) noexcept
{
    hidden = l == Law::off;
    softOn = l == Law::soft;
}

struct Look
{
    float line = 1.0f; // the line's opacity, of the waveform's color (0: no line)
    float wave = 1.0f; // the samples' line, in screen pixels
};
// `samples`: the samples themselves are drawn
constexpr Look look (Law l, bool samples) noexcept
{
    if (l == Law::off)
        return { 0.0f, 1.0f };
    if (l == Law::soft && samples)
        return { 0.35f, 1.5f };
    return {};
}
} // namespace lynx::middleline
