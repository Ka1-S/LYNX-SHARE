#pragma once

// Round 190zk-C (ledger D-slicing:6.0:070676, "no preview of the slices before commit"): the slices of a sample are shown
// before they are made. The Channel rack's "Slice sample (slicer)" and "Slice to Drum Rack" open this dialog instead of
// slicing at once: the waveform with the slice markers, a Sensitivity slider that moves the markers live (Ableton Live's
// Simpler in Slice mode: its Sensitivity redraws the transient slices as it moves; LYNX's way, not an FL screen: FL's
// Channel rack has no such command), the number of slices, a click on a slice plays it, and OK makes the slices (one
// undo step, as before), Cancel leaves the channel as it was.
//
// The onset curve is computed once on a worker (ui/SmartJob, as before); moving the slider only picks the peaks again
// (core/Slicer detectSlices with the curve), so the markers follow the slider at once. A spoken .speech sample keeps its
// words (no dialog). In off-screen checks and command-line routes (smart jobs inline) no window opens: the slices at the
// default sensitivity are made at once, as before.

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/Instruments.h"

namespace lynx
{
class AudioEngine;
}

namespace lynx::ui
{
struct SlicePreviewRequest
{
    juce::String title;                               // the command's name ("Slice", "Slice to Drum Rack")
    std::shared_ptr<const SampleData> sample;
    int maxSlices = 64;
    float regionStart = 0.0f, regionEnd = 1.0f;       // the channel's played region (shown; slices outside it are dimmed)
    std::function<void (std::vector<float> slices)> commit; // OK: the slice starts, fractions of the sample (first = 0)
};

// The default sensitivity (the one the commands used before the dialog) and the last one chosen in this session
inline constexpr float defaultSliceSensitivity = 0.5f;
float lastSliceSensitivity() noexcept;

// Finds the onset curve on a worker, then opens the dialog (or, inline, commits the default slices at once).
void showSlicePreview (AudioEngine& engine, SlicePreviewRequest request);

// --- tests / shots ---------------------------------------------------------------------------------------------------
// The dialog's content without a window (the curve computed on the calling thread)
std::unique_ptr<juce::Component> makeSlicePreviewPanel (AudioEngine& engine, SlicePreviewRequest request);
// Sets the panel's sensitivity (0..1) as the slider would; returns the number of slices it shows then
int setSlicePreviewSensitivity (juce::Component& panel, float sensitivity);
// The slices the panel shows now
std::vector<float> slicePreviewSlices (juce::Component& panel);
// Presses OK (true) or Cancel (false)
void pressSlicePreview (juce::Component& panel, bool ok);
} // namespace lynx::ui
