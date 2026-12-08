#pragma once

// Issue #478 (round 190wp): the plugin sandbox's channel budget and its bus guard, apart from SandboxShared.h so code
// that only checks them (the self-test) does not pull in <windows.h> and its macros.

#include <juce_audio_processors/juce_audio_processors.h>

namespace lynx::sandboxipc
{
// the channels of the block LYNX and the plugin process share (SharedBlock::maxChannels). 32 until issue #478 (a bridged
// multi-output instrument kept 16 stereo outputs, issue #114); Kontakt 8 has 64 outputs and died in the child.
constexpr int blockChannels = 128;

// A plugin with more channels than the block has its extra buses switched off, the last ones first and never its main
// bus, until each side fits (an AudioBuffer has max(ins, outs) channels). True when the layout changed.
inline bool fitBusesToBlock (juce::AudioProcessor::BusesLayout& layout, int maxChannels = blockChannels)
{
    const auto total = [] (const juce::Array<juce::AudioChannelSet>& buses) {
        int n = 0;
        for (const auto& b : buses)
            n += b.size();
        return n;
    };
    bool changed = false;
    for (auto* buses : { &layout.outputBuses, &layout.inputBuses })
        for (int i = buses->size() - 1; i > 0 && total (*buses) > maxChannels; --i)
            if (! buses->getReference (i).isDisabled())
            {
                buses->getReference (i) = juce::AudioChannelSet::disabled();
                changed = true;
            }
    return changed;
}
} // namespace lynx::sandboxipc
