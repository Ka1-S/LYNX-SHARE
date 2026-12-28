#pragma once

// Round 193c (issue #589): Tools › Global sampler. The last seconds LYNX kept (core/GlobalSampler.h) as one strip that
// scrolls; a drag over it selects, a drag that starts in the selection takes that part onto the Playlist (an audio clip; a
// WAV in the project's Audio/Recorded folder, as a recording). Its switch, the track it listens to (the Master or a
// mixer insert) and the length are at its top. Message thread only.

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
class AudioEngine;
}

namespace lynx::globalsamplerui
{
// Opens the window (an open one comes to the front and shows what is kept now)
void open (AudioEngine& engine);

// --- tests ---------------------------------------------------------------------------------------------------------------
std::unique_ptr<juce::Component> makePanel (AudioEngine& engine);
// The panel's strip: what it shows (frames, rate), the selection in frames, and the file a drag out would write (written)
struct StateForCheck
{
    long long frames = 0, selectionStart = 0, selectionEnd = 0;
    double rate = 0.0;
};
StateForCheck stateForCheck (juce::Component& panel);
void refreshForCheck (juce::Component& panel);
void selectForCheck (juce::Component& panel, long long from, long long to);
juce::File writeSelectionForCheck (juce::Component& panel);
} // namespace lynx::globalsamplerui
