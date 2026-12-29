#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "core/LiveEventQueue.h"
#include "core/MarkerPlan.h"
#include "core/RackRenderer.h"
#include "core/RenderAhead.h"
#include "core/SnapshotExchange.h"
#include "engine/Metronome.h"
#include "engine/Transport.h"

namespace lynx
{
// Graph node that plays the Channel Rack: takes the latest song snapshot
// and renders the built-in instruments with the sequencer.
class ChannelRackProcessor final : public juce::AudioProcessor
{
public:
    // `threadStart` runs on the render-ahead thread first (the workers' priority)
    ChannelRackProcessor (Transport& transport, SnapshotExchange<RackState>& exchange, LiveEventQueue& live,
                          LiveEventQueue& midiLive, MeterBank& meters, WorkerPool* workers = nullptr, std::function<void()> threadStart = {});

    const juce::String getName() const override { return "Channel Rack"; }

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    // Meters (for the UI); export turns them off to avoid wasting CPU.
    void setMetering (bool on) noexcept { metering.store (on); }

    // External audio input of the inserts (set before the device starts).
    void setLiveInput (LiveInput* input) noexcept
    {
        liveInput = input;
        renderer.setLiveInput (input);
        ahead->setLiveInput (input);
    }
    // Hardware output buses of the inserts (REA round 156).
    void setHardwareOutput (HardwareOutput* out) noexcept { renderer.setHardwareOutput (out); }
    void setPerformance (perf::Live* live) noexcept { renderer.setPerformance (live); }
    // The metronome (round 165z-a2): rendered here each block and added to the "Metronome track" by the mixer, as
    // FL plays it. Set before the device starts.
    void setMetronome (std::unique_ptr<Metronome> m) noexcept { metronome = std::move (m); }
    Metronome* getMetronome() noexcept { return metronome.get(); }
    // Off during an offline render: FL never exports the click.
    void setMetronomeAllowed (bool allowed) noexcept { metronomeAllowed.store (allowed); }
    // The renderer (its per-unit CPU profile, REA round 87).
    RackRenderer& getRenderer() noexcept { return renderer; }
    // round 190wv (W4 P7): both renderers (RackRenderer::armRenderModeSwitch)
    void armRenderModeSwitch (bool on) noexcept
    {
        renderer.armRenderModeSwitch (on);
        ahead->aheadRenderer().armRenderModeSwitch (on);
    }
    // Per instrument / effect processing time (Plugin performance monitor).
    ProcessTimes& processTimes() noexcept { return renderer.processTimes(); }

    // Render-ahead (round 190gq, core/RenderAhead.h): the live targets the engine publishes, the keys sounding on a
    // channel (whichever renderer renders it), the controls both renderers follow, the workers' parking
    void setRenderAheadTargets (const renderahead::Targets* targets) noexcept { ahead->setTargets (targets); }
    NoteMask soundingKeys (int channel) const noexcept { return ahead->rendererOf (channel).soundingKeys (channel); }
    std::uint32_t noteStrikes (int channel) const noexcept { return ahead->rendererOf (channel).noteStrikes (channel); }
    // round 190oa (DF-29): the voices sounding (each renderer counts the channels it renders)
    int voicesSounding() const noexcept { return renderer.voicesSounding() + ahead->aheadRenderer().voicesSounding(); }
    void setOverriddenSlots (const std::vector<int>& slots) noexcept { ahead->setOverriddenSlots (slots); }
    void setReleasedSlots (const std::vector<int>& slots) noexcept { ahead->setReleasedSlots (slots); }
    void setKeepReleasedOnPlay (bool keep) noexcept { ahead->setKeepReleasedOnPlay (keep); } // (round 190oa, DL-58)
    void setProfiling (bool on) noexcept { ahead->setProfiling (on); }
    void setStoppedSleep (bool on) noexcept { ahead->setStoppedSleep (on); } // round 190ts (RackRenderer::setStoppedSleep)
    bool renderAheadOwnsWorkers() const noexcept { return ahead->ownsWorkers(); }
    void haltRenderAhead() noexcept { ahead->halt(); }
    void startRenderAheadOver() noexcept { ahead->startOver(); } // (round 192b)
    // round 190px: render-ahead paces its catch-up while the UI starves (core/RenderAhead.h setUiGuard)
    void setUiGuard (OverloadGuard* guard, double (*clockMs)() noexcept) noexcept { ahead->setUiGuard (guard, clockMs); }
    void resumeRenderAhead() noexcept { ahead->resume(); } // (round 190jb: after an export's hold)
    void setRenderAheadAlways (bool always) noexcept { ahead->setAlwaysEngage (always); }
    const renderahead::Stats& renderAheadStats() const noexcept { return ahead->stats(); }

private:
    std::atomic<bool> metering { true };
    Transport& transport;
    SnapshotExchange<RackState>& exchange;
    LiveEventQueue& live;
    LiveEventQueue& midiLive;
    MeterBank& meters;
    RackRenderer renderer;
    std::unique_ptr<RenderAhead> ahead;
    LiveInput* liveInput = nullptr;
    renderahead::TransportModel model;
    MarkerPlan markers;
    std::uint32_t markerVersion = 0;
    juce::AudioBuffer<float> scratch; // for mono output
    std::unique_ptr<Metronome> metronome;
    std::atomic<bool> metronomeAllowed { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelRackProcessor)
};
} // namespace lynx
