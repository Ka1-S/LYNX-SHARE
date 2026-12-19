#pragma once

// Issue #536 (round 191k-B, LYNX extra "rack.stepPreview", on by default): a step turned on in the Channel rack's step
// sequencer plays its channel's sound once, so a drum pattern can be built by ear. FL Studio 2026 has no such option: its
// step clicks are silent, stopped or playing, and only Ctrl+click on the channel button auditions (REA_rodada165a row 2,
// REA_rodada165z-b row 2, FL captures fs1-fs3). LYNX's preview: one note at the step's own pitch (a new step's note is C5,
// key 60) and velocity, through the channel's mixer track as any live note, held until the mouse button is released
// (the rack's step previews); only for a step the click turns ON, never while the song plays, and no undo entry (it
// changes nothing in the song). Off ("FL-exact"): FL's silent steps.
// No JUCE: tested in tests/Follow191kBTests.inc. Message thread only.

namespace lynx::steppreview
{
// the switch (Settings › LYNX extras, ui-options.txt "rackStepPreview"); a new profile starts with it on
inline bool& enabled()
{
    static bool on = true;
    return on;
}

// whether a step click plays the channel: the switch on, the click turned the step on (it was off), the song stopped
constexpr bool shouldPreview (bool switchOn, bool turnsOn, bool wasOn, bool playing) noexcept
{
    return switchOn && turnsOn && ! wasOn && ! playing;
}
} // namespace lynx::steppreview
