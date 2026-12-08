#pragma once

// Round 190wt (audit 0.1.35 W3, K-typography: "the text-fit hook is blind to painted text"): the text-fit check of the
// picture routes (checkTextFit in Main.cpp) read only three standard widgets (Label, TextButton, ToggleButton), so the
// audit's language runs logged 0 cuts while the mixer showed "In..t 1" and Channel settings "F…". This probe paints a
// component tree the way a picture route does, into a throwaway image, through a graphics context that forwards every
// call unchanged and watches the glyphs: a text drawn with JUCE's "…" (drawText / drawFittedText with the ellipsis on,
// Label, TextCache) or with FL's middle ".." (theme::fitMiddle) is a cut, wherever it was painted.
//
// Only while paintedCuts runs: nothing changes for normal drawing (fitMiddle reads one flag).

#include <atomic>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::textfit
{
struct Cut
{
    juce::String text;           // as drawn, with its "…" or ".."
    juce::String full;           // the whole text where it is known (FL's middle ellipsis), else empty
    juce::String kind;           // "ellipsis" (JUCE's "…") or "middle" (FL's "..")
    juce::Rectangle<int> area;   // where it was drawn, in the root's coordinates
    juce::Component* component = nullptr; // the deepest showing component under it
};

// Paints `root` (and every showing child) at `scale` and returns the texts the painting cut, once each per component.
std::vector<Cut> paintedCuts (juce::Component& root, float scale = 1.0f);

// The names of the components from `root` down to `c` ("Mixer/strip 3"), else the class of `c`.
juce::String pathOf (const juce::Component& root, const juce::Component* c);

// theme::fitMiddle reports the texts it shortened while a probe runs
inline std::atomic<bool>& probingFlag() noexcept
{
    static std::atomic<bool> on { false };
    return on;
}
inline bool probing() noexcept { return probingFlag().load (std::memory_order_relaxed); }
void noteMiddleCut (const juce::String& shown, const juce::String& full);
} // namespace lynx::textfit
