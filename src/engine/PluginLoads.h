#pragma once

#include "core/CowVector.h"
#include "core/Effects.h"
#include "core/Instruments.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <memory>
#include <utility>
#include <vector>

namespace lynx
{
// Round 192a2: a plugin that gets a process of its own loads there while LYNX's window goes on (adding, replacing or duplicating
// one, Reload, undo and redo; opening a project waits as before). Its slot has a unit that says so and does nothing: an effect
// lets the sound through, an instrument is silent. When the plugin is there the engine builds the slot again with it
// (AudioEngine::takeLoadedPlugins), which is no edit: no undo step, the project is not marked as changed.
struct PluginLoad
{
    juce::String name; // (the plugin's, for "Loading <plugin>...")
    double startedMs = juce::Time::getMillisecondCounterHiRes();
    std::atomic<bool> cancelled { false }; // its slot is gone: nobody takes what comes
    std::atomic<bool> done { false };      // what follows is written before this and read after it
    std::unique_ptr<juce::AudioPluginInstance> instance;
    juce::String error;
    bool hereInstead = false; // its process could not run it, and this plugin may run in LYNX's own (PluginHost::createInstance)
    CowString state;          // message thread: the settings it starts with (an undo step may bring the slot others meanwhile)
    bool taken = false;       // message thread: its slot has the plugin now, or plays without it when there is none
    bool failed() const { return taken && ! hereInstead && error.isNotEmpty(); } // (message thread) its slot plays without it
    bool broughtBack = false; // message thread: LYNX started it again by itself (AudioEngine::noteBroughtBack)
};

// What a slot holds meanwhile. The load goes with it: a slot that is removed, or whose edit is undone, wants no plugin any more
class LoadingUnit
{
public:
    explicit LoadingUnit (std::shared_ptr<PluginLoad> l) : load (std::move (l)) {}
    virtual ~LoadingUnit() { load->cancelled = true; }
    LoadingUnit (const LoadingUnit&) = delete;
    LoadingUnit& operator= (const LoadingUnit&) = delete;

    const std::shared_ptr<PluginLoad> load;

    // A parameter moved meanwhile (a knob in the Browser, a linked controller): the plugin gets it when it is there. Message thread
    void setParameterFromUi (int index, float value)
    {
        for (auto& c : changes)
            if (c.first == index)
            {
                c.second = value;
                return;
            }
        changes.push_back ({ index, value });
    }
    float changedTo (int index) const noexcept // (-1: it was not moved)
    {
        for (const auto& c : changes)
            if (c.first == index)
                return c.second;
        return -1.0f;
    }
    std::vector<std::pair<int, float>> changes;
};

class LoadingInstrument final : public Instrument, public LoadingUnit
{
public:
    using LoadingUnit::LoadingUnit;
    void prepare (double) noexcept override {}
    void noteOn (int, float) noexcept override {} // (one let go before the plugin is there never sounds)
    void noteOff (int) noexcept override {}
    void allNotesOff() noexcept override {}
    void render (float*, float*, int, float, float) noexcept override {}
    std::uint8_t transportNeeds() const noexcept override { return transportNone; }
    bool stillLoads() const noexcept override { return true; } // (what comes after it plays the notes held then)
};

class LoadingEffect final : public Effect, public LoadingUnit
{
public:
    using LoadingUnit::LoadingUnit;
    void prepare (double) noexcept override {}
    void reset() noexcept override {}
    void process (float*, float*, int, const EffectParams&, double) noexcept override {}
};

// The load a unit stands for; nullptr: it is no loading one
inline LoadingUnit* loadingUnit (Instrument* unit) noexcept { return dynamic_cast<LoadingInstrument*> (unit); }
inline LoadingUnit* loadingUnit (Effect* unit) noexcept { return dynamic_cast<LoadingEffect*> (unit); }
} // namespace lynx
