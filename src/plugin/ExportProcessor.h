#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/ExportCatalog.h"

namespace lynx::plugexport
{
// A LYNX engine as a juce::AudioProcessor. The audio runs through the same RackRenderer as the app, on a one-channel or
// one-slot Song; the editor is the app's own, built on an engine that plays nothing and exists only while it is open.
// The saved state is that Song as a .lynx project.
juce::AudioProcessor* makeProcessor (const Entry& entry);
juce::AudioProcessor* makeProcessorAt (int catalogIndex); // the VST3 entry declares this one itself
// setStateInformation with its answer: false = not a state of this plugin (nothing changed)
bool loadState (juce::AudioProcessor& processor, const void* data, int size);

// Round 192a: a latency that changed while the plugin plays (a setting moved by the host or in the editor). The processor
// looks for it five times a second and tells its host, on the message thread. For a host that runs no timers for it:
struct LiveLatency
{
    virtual ~LiveLatency() = default;
    virtual bool latencyMoved() const noexcept = 0; // the last block played with another latency than the host was told (audio thread)
    virtual void tellLatency() = 0;                 // tells it, once it has stayed the same for a moment (message thread)
};
} // namespace lynx::plugexport
