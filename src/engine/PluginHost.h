#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <thread>

#include <juce_audio_processors/juce_audio_processors.h>

#include "core/Effects.h"
#include "core/PluginCatalog.h"
#include "core/FixedBlock.h"
#include "core/FlPluginDb.h"
#include "core/HostNotePitch.h"
#include "core/PluginSubstitutes.h"
#include "core/RemotePlugins.h"
#include "core/PluginHold.h"
#include "core/Instruments.h"
#include "core/OwnNotes.h"
#include "core/MidiControls.h"
#include "core/Mpe.h"
#include "core/Vfx.h"
#include "core/ModuleWarmup.h"
#include "core/GeneratorSmartDisable.h"

namespace lynx
{
struct PluginLoad;
// FL's "Notify about rendering mode" (wrapper option, on by default): tells the plugin an export is running
// (VST3 kOffline process mode, VST2 offline process level) so it can use its render quality. Re-prepares the plugin
// when the mode changes; call only while it is not processing (offline renders, before/after the render loop).
void setPluginRenderMode (juce::AudioPluginInstance& plugin, bool offline, int blockSize);

// Block length of "Use fixed size buffers" (PluginRef::fixedBuffers): 2 ms as FL's wrapper, or the audio device's
// buffer with "Process maximum size buffers" (flFixedBlockSize; set when the device starts, 512 / 44.1 kHz until
// then). Plugins created afterwards use it.
int fixedPluginBlock (bool maximumSize) noexcept;
void setFixedPluginBlock (int deviceBlock, double sampleRate) noexcept;

// Adapters: a JUCE plugin seen by the core as an Instrument/Effect.
// Notes become MIDI at the start of the next rendered chunk; since the core
// renders in chunks that start exactly at each event, timing is sample-accurate.
// Hosted plugins that crashed during this session (newest last; read from the UI thread): the plugin's name and the
// exception (platform/CrashGuard.h). `count` only grows, so the UI notices a new one by comparing it.
struct PluginCrash
{
    std::string plugin;
    std::uint32_t code = 0;
    // round 190dt: it crashed while its saved settings were being loaded into it (a project opening, an undo, a
    // reload): it was left out (the slot keeps those settings for the save) and reloading it would do the same again
    bool onLoad = false;
};
int pluginCrashCount() noexcept;
std::vector<PluginCrash> pluginCrashes();

// Round 190gg (B4): a call LYNX's UI makes into a hosted plugin (making its editor, loading a preset, a program or the
// spare state), under the crash guard like the audio calls. When it crashes, the plugin is switched off as after a crash
// inside an audio call (its PluginInstrument / PluginEffect never calls it again, the "Plugin crashed" prompt follows;
// a plugin no adapter holds is only reported) and the result is false. A plugin already switched off is not called
// (false as well). UI thread. `what` names the call in the session's steps ("loading a preset").
bool callPluginFromUi (juce::AudioPluginInstance& plugin, const char* what, const std::function<void()>& call);
// Round 192a: the plugin's settings for a preset or the spare state, read so. `state` is what the plugin has now only with
// `ok`: down = it crashed (or is switched off), notInTime = a separate process did not answer in time, nothing = its save
// failed (a plugin that never had a state is taken at its word: ok). UI thread.
enum class PluginStateRead { ok, down, notInTime, nothing };
PluginStateRead readPluginStateFromUi (juce::AudioPluginInstance& plugin, const char* what, juce::MemoryBlock& state);
// Round 192b: the name of a plugin that has been in the same block for `seconds` ("" when none). It knows only what it saw: ask it
// again and again while a render runs (ui/WindowOwner.cpp does, ten times a second). A plugin found so is not asked for its settings
// until it comes back; the project keeps the last ones it gave. UI thread.
juce::String pluginStuckInBlock (double seconds);
// The plugin's adapter crashed (or a UI call crashed it): it must not be called any more. UI thread.
bool pluginInstanceDown (const juce::AudioPluginInstance& plugin);
// Round 190gg (B4; Linux / macOS): faults on hosted plugins' own threads (platform/CrashGuard.h, watchPluginModule) that
// are new since the last call: every instance of that plugin's file is switched off (as above). Returns how many
// instances were switched off. UI thread (MainComponent's timer; the tests).
int switchOffPluginsOfThreadFaults();

// The audio thread cannot wait for hosted state access. Keep the last contended automation value per parameter,
// in storage allocated when the instance is created, and apply it before the next available processing block.
class HostedParameterChanges
{
public:
    explicit HostedParameterChanges (int count);
    bool contains (int index) const noexcept { return index >= 0 && index < count; }
    void defer (int index, float value) noexcept;
    void clear (int index) noexcept;
    float latest (int index) const noexcept;
    void observed (int index, float value) noexcept;
    void beginRestore() noexcept { restoreEpoch.fetch_add (1, std::memory_order_acq_rel); }
    bool takePending() noexcept { return pending.exchange (false, std::memory_order_acq_rel); }
    bool take (int index, float& value) noexcept;
    int size() const noexcept { return count; }
    // Round 190ox: while a state is captured with the modulated parameters at their base, the audio thread's values wait
    void hold (bool on) noexcept { holding.store (on, std::memory_order_release); }
    bool held() const noexcept { return holding.load (std::memory_order_acquire); }

private:
    struct Value
    {
        std::atomic<std::uint64_t> deferred { 0 }; // restore epoch and float bits, published as one value
        std::atomic<float> cached { -1.0f };
    };
    const int count;
    std::unique_ptr<Value[]> values;
    std::atomic<bool> pending { false };
    std::atomic<std::uint32_t> restoreEpoch { 1 };
    std::atomic<bool> holding { false };
};

// Round 192a: parameters moved while the plugin still loaded (PluginRef::moved), until an audio block has taken them to it: a
// plugin's settings read before that do not have them (no sound device, a process that is late), so the project keeps them.
// Message thread, but for blockDone
class MovedBeforeLoaded
{
public:
    void set (std::vector<std::pair<int, float>> v)
    {
        moved = std::move (v);
        since = blocks.load (std::memory_order_acquire);
    }
    void movedAgain (int index, float value)
    {
        for (auto& m : moved)
            if (m.first == index)
            {
                m.second = value;
                since = blocks.load (std::memory_order_acquire);
            }
    }
    void drop() { moved.clear(); } // (other settings were loaded)
    // `queued`: some still wait on the way to the plugin's process. (two blocks: one may have been under way)
    const std::vector<std::pair<int, float>>& notDelivered (bool queued)
    {
        if (! queued && blocks.load (std::memory_order_acquire) - since >= 2)
            moved.clear();
        return moved;
    }
    void blockDone() noexcept { blocks.fetch_add (1, std::memory_order_release); }

private:
    std::vector<std::pair<int, float>> moved;
    std::uint32_t since = 0;
    std::atomic<std::uint32_t> blocks { 0 };
};

// A hosted plugin's audio outputs as FL's wrapper lists them in Processing › Connections (round 188d, issue #114):
// one per output bus (bus 0 = the main output); a plugin with one bus of more than two channels (a bridged plugin)
// in stereo pairs. `channel` = its first channel in the plugin's buffer.
struct PluginOutputInfo
{
    juce::String name;
    int channel = 0, channels = 2;
    bool activeByDefault = true; // what the plugin declares (VST3 bus kDefaultActive, VST2 pin kVstPinIsActive)
};
std::vector<PluginOutputInfo> pluginOutputs (const juce::AudioPluginInstance& plugin);
// The same for the inputs (an effect's: input 1 = its main input, input 2 = the side input), every bus listed whether
// enabled or not (LYNX turns a side bus on only while it is fed)
std::vector<PluginOutputInfo> pluginInputs (const juce::AudioPluginInstance& plugin);

// FL's wrapper options a hosted plugin follows while it runs (REA round 151; PluginRef has them, saved per plugin)
struct HostedOptions
{
    bool releaseVelocity = true, sendBendRange = false, modXAftertouch = false, allNotesOffOnStop = true, resetOnFlush = true,
         sendLoopPosition = true;
    int bendRange = 12;
    bool mpe = false; // issue #108: one member channel per note (core/Mpe.h)
    static HostedOptions of (const PluginRef& ref) noexcept
    {
        return { ref.releaseVelocity, ref.sendBendRange, ref.modXAftertouch, ref.allNotesOffOnStop, ref.resetOnFlush, ref.sendLoopPosition, ref.bendRange,
                 ref.mpe };
    }
};

// Round 190jg (sample-accurate automation, engine/TimedParameters.h): a hosted plugin's parameter changes inside the
// chunk being rendered, kept by its adapter. The renderer adds them before the chunk's blocks (audio thread, the
// renderer's); each block of the plugin then publishes its own on the thread while it runs (Scope).
class TimedParameterQueue
{
public:
    static constexpr int capacity = 512;
    // whether this plugin can take them: CLAP or VST3, in LYNX's process or a separate one (not the 32-bit bridge)
    static bool supports (const juce::AudioPluginInstance& plugin);
    void add (int index, float value, int offset) noexcept;
    // the changes in [from, from + count) of the current chunk (offsets made relative to `from`) published for one
    // plugin block; the earlier ones are dropped. A new chunk (another chunk count) drops what is left of the last one.
    class Scope
    {
    public:
        Scope (TimedParameterQueue& queue, int from, int count) noexcept;
        ~Scope();
        Scope (const Scope&) = delete;
        Scope& operator= (const Scope&) = delete;
    private:
        int previousCount;
        const int *previousIndices, *previousOffsets;
        const float* previousValues;
    };

private:
    std::uint64_t chunk = 0;
    int count = 0;
    std::array<int, capacity> indices {}, offsets {};
    std::array<float, capacity> values {};
    std::array<int, capacity> blockIndices {}, blockOffsets {};
    std::array<float, capacity> blockValues {};
};

class PluginInstrument final : public Instrument
{
public:
    // fixedBlock > 0: FL's "Use fixed size buffers" — the plugin always gets blocks of that length (+ that much latency)
    PluginInstrument (std::unique_ptr<juce::AudioPluginInstance> instance, int maxBlockSize, int fixedBlock = 0, HostedOptions options = {});
    ~PluginInstrument() override;

    juce::AudioPluginInstance& getInstance() noexcept { return *plugin; }

    void prepare (double) noexcept override {} // prepared at creation (off the audio thread)
    void noteOn (int key, float velocity) noexcept override;
    void noteOff (int key) noexcept override;
    void allNotesOff() noexcept override;
    void setNextNoteModulation (float modX, float modY) noexcept override { nextModX = modX, nextModY = modY; }
    // issue #108 (MPE on): the note's bend / timbre / pressure on its member channel
    void noteExpression (int key, int prop, float value, float baseCents) noexcept override;
    void setNextNoteRelease (float velocity) noexcept override { nextRelease = velocity; }
    // issue #63: the note's own fine pitch, sent as FL's wrapper sends it (core/HostNotePitch.h)
    void setNextNoteFinePitch (float cents) noexcept override { nextFine = cents; }
    // Song::flPluginLevels (round 190ad): note velocities go out as FL's wrapper sends them
    void setFlWrapperVelocity (bool on) noexcept override { flVelocity.store (on, std::memory_order_relaxed); }
    void transportStopped() noexcept override;
    void panic() noexcept override;
    void transportReset() noexcept override { panic(); }
    void render (float* left, float* right, int n, float gainLeft, float gainRight) noexcept override;
    void setParameter (int index, float value) noexcept override;
    bool takesTimedParameters() const noexcept override { return timedOk && fixed == nullptr && sampleAccurateAutomation(); }
    void setParameterAt (int index, float value, int offset) noexcept override { timed.add (index, value, offset); }
    float parameterValue (int index) const noexcept override;
    int latencySamples() const noexcept override
    {
        return crashed.load (std::memory_order_relaxed) ? 0 : plugin->getLatencySamples() + (fixed != nullptr ? fixed->latency() : 0);
    }

    // The plugin crashed inside a call (caught by platform/CrashGuard.h): it is never called again, the slot plays
    // through (effect) or stays silent (instrument) and the UI is told (pluginCrashes()).
    bool hasCrashed() const noexcept { return crashed.load (std::memory_order_relaxed); }
    // The plugin's state for saving (base64, as capturePluginState), or nullopt after a crash (keep the saved one).
    std::optional<std::string> captureState();
    // Round 190ox: the same with these parameters at the values given (the modulated ones at their base: the saved state
    // holds the user's value, not a moment of the modulation); the audio thread's changes wait meanwhile.
    std::optional<std::string> captureState (const std::vector<std::pair<int, float>>& bases);
    // State restoration is serialized with this instance's processing by its callback lock (capture is not: it runs
    // beside processing, as on JUCE's own hosts; round 190ha).
    bool restoreState (const std::string& state);
    // Takes no lock (round 190ha): the audio keeps processing while the UI moves a knob.
    void setParameterFromUi (int index, float value);
    void setMovedBeforeLoaded (const std::vector<std::pair<int, float>>& moved);      // round 192a
    const std::vector<std::pair<int, float>>& movedNotDelivered();
    void setRenderMode (bool offline);
    void resetForExport(); // UI thread, before an export (the audio is not running through it)
    // Round 190jb: an export at another sample rate renders with this running instance (FL renders with the instances
    // that play): the plugin is prepared again at `rate` (and back after the export). Message thread, while nothing
    // processes it. False when it crashed or did not take the rate.
    bool changeRate (double rate);
    bool usesFixedBlocks() const noexcept { return fixed != nullptr; }
    // The MIDI "parameters" (core/MidiControls.h): CC / aftertouch / pitch bend values last asked for.
    float midiControlValue (int index) const noexcept { return midiControls.value (index); }
    void noteOnMidi (int key, float velocity, int midiChannel) noexcept override;
    void noteOffMidi (int key, int midiChannel) noexcept override;
    void midiMessage (const std::uint8_t* bytes, int size) noexcept override { queueMidi (bytes, size); }
    void pitchBend (float) noexcept override {} // (the plugin takes the raw MIDI pitch bend, midiMessage)
    int takeMidiOutput (MidiOutNote* out, int max) noexcept override;
    // round 190jl: the plugin's MIDI output to the hardware outputs on its wrapper output port (FL's Options › MIDI ›
    // Output "Port"): every short channel message, at its sample in the chunk
    void setHardwareMidi (bool on) noexcept override { hardwareOut = on; }
    int takeHardwareMidi (HardwareMidi* out, int max) noexcept override;
    // GitHub #198 (round 190ks): the notes the plugin plays from its own window, for a take (Instrument::takeOwnNotes)
    void setRecordOwnNotes (bool on) noexcept override { recordOwn = on; }
    int takeOwnNotes (OwnNote* out, int max) noexcept override;
    // Issue #14: the channel's PITCH knob, fine tune and main pitch reach the plugin as MIDI pitch bend (scaled by the
    // wrapper's pitch bend range), and a slide note bends the sounding notes to its key over its length
    void setLivePitch (float cents) noexcept override { livePitch = cents; }
    void slideTo (int key, float cents, float samples) noexcept override;
    // FL's channel Porta / Mono (round 168l): a new note starts bent from the previous note's pitch and bends back
    bool followsChannelPorta() const noexcept override { return true; }
    int sentPitchBend() const noexcept { return sentBend; } // the last 14-bit bend sent (8192 = centre), for the tests

    // FL's wrapper Processing › Connections (round 188d, issue #114): each output of the plugin plays on the channel's
    // insert + its offset (offset 0: the channel's own audio), an inactive one is silent; the channel's volume and
    // pan apply to all of them, as FL [EXEC]. configure() takes the routes (UI thread; the audio thread reads atomics).
    const std::vector<PluginOutputInfo>& outputs() const noexcept { return outs; }
    void configure (const ChannelDef& channel, double bpm) noexcept override;
    void beginChunk (int n) noexcept override;
    int auxOutputCount() const noexcept override { return anyAux.load (std::memory_order_acquire) ? (int) outs.size() : 0; }
    int auxOutputTrack (int k) const noexcept override;
    const float* auxOutputData (int k, int side) const noexcept override;
    std::uint8_t transportNeeds() const noexcept override { return transportNone; } // (round 190zj: reads no transport call)
    // Round 190ok (owner decision D2): FL's generator smart disable (core/GeneratorSmartDisable.h). With the channel's
    // "Smart disable" on (ChannelDef::smartDisable, taken by configure), the wrapper's "Allow smart disable" and the
    // global switch, the plugin sleeps after 4 s of silent output with nothing sent to it: idle() then tells the rack not
    // to call it until a note or MIDI message comes.
    bool idle() const noexcept override;
    bool smartDisableActive() const noexcept { return smartOn.load (std::memory_order_relaxed); } // (tests)
    bool sleeping() const noexcept { return idle(); }                                                // (tests)

private:
    std::atomic<bool> smartOn { false };
    std::atomic<std::int64_t> smartHold { gensmart::holdSamples (44100.0) };
    gensmart::State smart; // audio thread
    void noteSmartBlock (int n, bool events, const float* const* channels, int numChannels) noexcept;
    void mixOutputs (const float* const* channels, int numChannels, int at, int count, float gl, float gr, float* left, float* right) noexcept;
    friend juce::String pluginStateContentionSelfTest();
    std::vector<PluginOutputInfo> outs;
    std::unique_ptr<std::atomic<int>[]> routeOffset;   // [output]
    std::unique_ptr<std::atomic<bool>[]> routeActive;  // [output]
    std::atomic<int> channelTrack { 0 };
    std::atomic<bool> anyAux { false };                // an output plays somewhere else than the channel's insert
    static constexpr int auxCapacity = 16384;
    std::vector<std::array<std::vector<float>, 2>> aux; // [output] this chunk's audio for its insert
    int auxCursor = 0, chunkBase = 0;

    void failed (std::uint32_t code) noexcept;
    void addBend (int offset) noexcept;         // the bend the pitch asks for now, if it changed
    void bendBlock (juce::MidiBuffer& into, int base, int count) noexcept; // advances a slide over `count` samples
    float livePitch = 0.0f;                     // cents
    float slideNow = 0.0f, slideTarget = 0.0f;  // semitones away from the last note's key
    float slideLeft = 0.0f;                     // samples
    int lastKey = -1, sentBend = 8192;
    juce::MidiBuffer* bendInto = nullptr;
    void flushMidiControls() noexcept;
    void collectMidiOutput (const juce::MidiBuffer& buffer) noexcept; // the plugin's MIDI output (wrapper Output port)
    bool producesMidi = false;
    std::array<MidiOutNote, 256> midiOut {};
    int midiOutCount = 0;
    // round 190jl: the hardware outputs' copy (collectMidiOutput, with the block's start in the chunk)
    bool hardwareOut = false;
    std::array<HardwareMidi, 512> hardwareMidi {};
    int hardwareMidiCount = 0, hardwareBlockAt = 0;
    bool hardwarePositions = true; // false: a fixed block's events (their samples are the fixed block's, not the chunk's)
    // GitHub #198 (round 190ks): the notes it sends on its own while a take records (collectMidiOutput); the echo guard
    // keeps when each key's note on last went in (samplesSeen) and which keys' note ons were its own
    bool recordOwn = false;
    std::array<OwnNote, 256> ownNotes {};
    int ownNoteCount = 0;
    std::int64_t samplesSeen = 0;
    ownnotes::EchoGuard echoGuard;
    HostedOptions options;
    std::atomic<bool> flVelocity { false };
    juce::uint8 midiVelocity (float velocity) const noexcept;
    float nextModX = 0.5f, nextModY = 0.5f, nextRelease = 0.5f, nextFine = 0.0f;
    mpe::Allocator mpeNotes;      // issue #108 (the wrapper's MPE switch): each note's member channel
    void sendExpression (int channel, mpe::Expr expr, float value) noexcept; // on a member channel (0-based)
    hostpitch::SentKeys sentKeys; // issue #63: the key each note went out on; the VST3 tunings waiting for the host
    void tagSent (bool noteOn, int channel, int key, std::uint32_t note) noexcept; // round 190fg (SentKeys::tag)
    hostpitch::Format noteFormat = hostpitch::Format::midi; // how FL's wrapper sends this format's notes
    bool takesTuning = false;     // a VST3 plugin (its note ons carry the tuning)
    bool bendRangeSent = false;
    std::atomic<bool> resetPending { false };     // panic with "Reset plugin": reset at the next render (audio thread)
    HostedKeys heldKeys; // per MIDI channel: the notes on (their note offs on stop / jump, round 169c)
    void hold (int channel, int key, bool on) noexcept { heldKeys.set (channel, key, on); }
    void releaseHeldKeys() noexcept; // a note off for each held key
    // false when the bounded queue refused the event (round 190ha: then no round-190fg note tag is queued for it)
    bool queueMidi (const void* bytes, int size, int offset = 0) noexcept;
    bool queueMidi (const juce::MidiMessage& message, int offset = 0) noexcept { return queueMidi (message.getRawData(), message.getRawDataSize(), offset); }
    void rememberMidi (const juce::MidiBuffer& messages) noexcept;
    void recoverMidi() noexcept;
    HostedKeys deliveredKeys; // note-ons actually sent, so an overflow can release them without replaying missed notes
    bool midiOverflow = false, recoveryMidi = false;
    HostBlockClock blockClock; // where each plugin block starts in the renderer's chunk (the play head's position)

    TimedParameterQueue timed; // round 190jg
    bool timedOk = false;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    mutable HostedParameterChanges parameterChanges;
    MovedBeforeLoaded movedBeforeLoaded;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    midictl::State midiControls;
    int blockSize;
    std::string name;
    std::atomic<bool> crashed { false };
    std::atomic<std::uint32_t> blocks { 0 }; // (round 192b: odd while the plugin is in a block, see pluginStuckInBlock)
    std::unique_ptr<FixedBlock> fixed;
    std::vector<float> scratch; // fixed blocks: the delayed output before it is mixed in
    juce::MidiBuffer pending; // fixed blocks: MIDI waiting for the block being collected, at its offsets in it
};

class PluginEffect final : public Effect
{
public:
    // fixedBlock > 0: FL's "Use fixed size buffers" — the plugin always gets blocks of that length (+ that much latency)
    PluginEffect (std::unique_ptr<juce::AudioPluginInstance> instance, int maxBlockSize, int fixedBlock = 0, HostedOptions options = {});
    ~PluginEffect() override;

    juce::AudioPluginInstance& getInstance() noexcept { return *plugin; }

    void prepare (double) noexcept override {}
    void reset() noexcept override {}
    // "Reset plugins on transport" (round 167k): with the wrapper's "Reset plugin when FL Studio resets", the plugin is
    // reset before its next block
    void transportReset() noexcept override
    {
        if (options.resetOnFlush)
            resetPending.store (true, std::memory_order_relaxed);
    }
    void process (float* left, float* right, int n, const EffectParams& params, double bpm) noexcept override;
    void setParameter (int index, float value) noexcept override;
    bool takesTimedParameters() const noexcept override { return timedOk && fixed == nullptr && sampleAccurateAutomation(); }
    void setParameterAt (int index, float value, int offset) noexcept override { timed.add (index, value, offset); }
    float parameterValue (int index) const noexcept override;
    int latencySamples() const noexcept override
    {
        return crashed.load (std::memory_order_relaxed) ? 0 : plugin->getLatencySamples() + (fixed != nullptr ? fixed->latency() : 0);
    }
    // Round 190jg: a CLAP plugin's declared tail (clap.tail) plus its latency, for smart disable (−1: none declared, or an
    // infinite one: the fixed 4 s hold, as for every other plugin)
    int tailSamples() const noexcept override;

    // The plugin crashed inside a call (caught by platform/CrashGuard.h): it is never called again, the slot plays
    // through (effect) or stays silent (instrument) and the UI is told (pluginCrashes()).
    bool hasCrashed() const noexcept { return crashed.load (std::memory_order_relaxed); }
    // The plugin's state for saving (base64, as capturePluginState), or nullopt after a crash (keep the saved one).
    std::optional<std::string> captureState();
    // Round 190ox: the same with these parameters at the values given (the modulated ones at their base: the saved state
    // holds the user's value, not a moment of the modulation); the audio thread's changes wait meanwhile.
    std::optional<std::string> captureState (const std::vector<std::pair<int, float>>& bases);
    // State restoration is serialized with this instance's processing by its callback lock (capture is not: it runs
    // beside processing, as on JUCE's own hosts; round 190ha).
    bool restoreState (const std::string& state);
    // Takes no lock (round 190ha): the audio keeps processing while the UI moves a knob.
    void setParameterFromUi (int index, float value);
    void setMovedBeforeLoaded (const std::vector<std::pair<int, float>>& moved);      // round 192a
    const std::vector<std::pair<int, float>>& movedNotDelivered();
    void setRenderMode (bool offline);
    void resetForExport(); // UI thread, before an export (the audio is not running through it)
    // Round 190jb: an export at another sample rate renders with this running instance (FL renders with the instances
    // that play): the plugin is prepared again at `rate` (and back after the export). Message thread, while nothing
    // processes it. False when it crashed or did not take the rate.
    bool changeRate (double rate);
    bool usesFixedBlocks() const noexcept { return fixed != nullptr; }
    // Round 177b: a plugin with a second input bus (its sidechain input) gets the slot's sidechain there; a slot without
    // one (or a silent source) feeds it silence, as before.
    void setSidechain (const float* left, const float* right) noexcept override
    {
        sideL = left;
        sideR = right;
    }
    bool hasSideInput() const noexcept { return sideChannel >= 0; }
    // Issue #109: the plugin has a side input bus. It is on only while the slot has a sidechain source
    // (setSideInputActive, called by the rack build, never on the audio thread; the block that meets the change plays dry).
    bool canTakeSideInput() const noexcept { return sideBus; }
    void setSideInputActive (bool on) override;
    float midiControlValue (int index) const noexcept { return midiControls.value (index); }
    // Processing › Connections (round 189j, core/Song.h SlotConnections [EXEC FL 2026]): with them set, every output
    // pair at index 0 is summed into the insert, one at another index goes to its extra output (the renderer's tap
    // for the track it names), an inactive one is silent; input 1 may come from another insert (setMainInput).
    void setConnections (const SlotConnections& c) override;
    void setMainInput (const float* left, const float* right) noexcept override
    {
        mainSet = true;
        mainL = left;
        mainR = right;
    }
    void setExtraOutput (int output, float* left, float* right) noexcept override
    {
        if (output >= 0 && output < maxPluginConnections)
        {
            extraL[(std::size_t) output] = left;
            extraR[(std::size_t) output] = right;
        }
    }
    const std::vector<PluginOutputInfo>& outputs() const noexcept { return outs; }

private:
    friend juce::String pluginStateContentionSelfTest();
    void failed (std::uint32_t code) noexcept;
    void flushMidiControls() noexcept;
    void findSideChannel() noexcept;

    TimedParameterQueue timed; // round 190jg
    bool timedOk = false;
    bool declaresTail = false; // round 190jg: a CLAP plugin with clap.tail
    double tailRate = 44100.0;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    mutable HostedParameterChanges parameterChanges;
    MovedBeforeLoaded movedBeforeLoaded;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    midictl::State midiControls;
    int blockSize;
    bool sideBus = false;   // the plugin has a second input bus (issue #109)
    std::mutex layoutLock;  // held by process() (try_lock) and by setSideInputActive while it lays the buses out again
    std::string name;
    std::atomic<bool> crashed { false };
    std::atomic<std::uint32_t> blocks { 0 }; // (round 192b: odd while the plugin is in a block, see pluginStuckInBlock)
    std::unique_ptr<FixedBlock> fixed;
    HostedOptions options;
    std::atomic<bool> resetPending { false }; // "Reset plugins on transport": reset before the next block (audio thread)
    int sideChannel = -1, sideCount = 0;      // the side input bus in the process buffer (round 177b); -1 = none
    const float* sideL = nullptr;             // this block's sidechain (set before process(), cleared after it)
    const float* sideR = nullptr;
    std::vector<float> sideScratch;           // fixed blocks: the sidechain copied (FixedBlock writes its io in place);
                                              // routed, output pair 2 comes back there
    // Connections (round 189j)
    void routeOutputs (const float* const* ch, int numChannels, int at, int count, float* left, float* right, bool taps) noexcept;
    std::vector<PluginOutputInfo> outs;       // the output pairs (pluginOutputs), fixed at construction
    std::atomic<bool> routed { false };
    std::array<std::atomic<int>, maxPluginConnections> outputMode {}; // −1 into the insert, −2 silent, ≥ 0 elsewhere
    std::array<float*, maxPluginConnections> extraL {}, extraR {};
    bool mainSet = false;                     // this block's input 1 from another insert (set before process())
    const float* mainL = nullptr;
    const float* mainR = nullptr;
};

// Round 177b: the channels of a plugin's second input bus (its sidechain input), 0 when it has none (or it is off).
int sideInputChannels (const juce::AudioPluginInstance& plugin);
// The plugin has a second input bus, on or off (issue #109: what decides whether the "Sidechain from" picker shows).
bool hasSideBus (const juce::AudioPluginInstance& plugin);
// --selftest: a stand-in plugin with a stereo sidechain bus (it outputs its side input) inside PluginEffect, plain and
// with fixed blocks: the slot's sidechain reaches the bus, and silence once the slot has none. "OK" or what failed.
juce::String pluginSidechainSelfTest();
juce::String pluginStateContentionSelfTest();
// round 190ok (D2): FL's generator smart disable through PluginInstrument ("OK …" or "ERROR …")
juce::String generatorSmartDisableSelfTest();

// Plugin formats, known-plugin list (saved in AppData) and instance creation.
// UI thread, except the scan functions (any thread; one scan at a time) and the background scan.
class PluginHost
{
public:
    // persistent = read and write the list in %APPDATA%\LYNX (false in tests).
    explicit PluginHost (bool persistent = true);
    ~PluginHost();

    juce::KnownPluginList& getKnownPlugins() noexcept { return known; }
    juce::AudioPluginFormatManager& getFormats() noexcept { return formats; }

    static juce::File settingsFolder();          // %APPDATA%\LYNX
    // Did this process load any third-party plugin module (instance or in-process scan)? (then it ends without
    // unloading them, platform/CrashGuard.h exitNow)
    static bool pluginsWereLoaded() noexcept;
    static juce::FileSearchPath defaultSearchPath(); // default VST3 folders

    // The folders LYNX scans: the user's list (setup wizard / %APPDATA%\LYNX\plugin-folders.txt), else suggestedFolders().
    juce::FileSearchPath pluginFolders() const;
    void setPluginFolders (const juce::FileSearchPath& folders);
    // The standard VST3/CLAP folders plus the folders FL Studio uses on this PC (its configured VST folders and
    // the folders of the plugins in its plugin database), existing ones only.
    juce::FileSearchPath suggestedFolders();

    // FL Studio's plugin database on this PC (read once, on first use; empty without FL Studio). Thread-safe.
    const FlPluginDb& flPluginDatabase();
    int flPluginDatabaseFiles() { flPluginDatabase(); return flDbFiles; }

    // Scans the folders for plugins. `progress(0..1, file)` returns false to cancel.
    // Each file is examined in a separate process (LYNX.exe --scan-one): a plugin that
    // hangs or crashes the process doesn't take LYNX down; it is blacklisted and skipped
    // in later scans. Incremental: files already listed and unchanged since are skipped.
    int scan (const juce::FileSearchPath& paths, const std::function<bool (float, const juce::String&)>& progress);
    // The same for a given list of plugin files (targeted scan).
    // (round 190ql: saveUnchanged false = plugins.xml is written only when the scan changed the list; the start-up's
    // JSFX listing used to rewrite the whole file, ~0.5 MB with a large plugin list, at every start)
    int scanFiles (const juce::StringArray& files, const std::function<bool (float, const juce::String&)>& progress, bool saveUnchanged = true);
    // JSFX scripts (round 190pj, issue #241): writes the bundled pack when this build's is newer, then lists the scripts
    // of the JSFX roots (Settings › File › JSFX folders) in this process — a header is read, nothing runs — and drops
    // the listed scripts that are gone. Returns how many were added. Any thread (as the scans).
    int scanJsfx();

    // Background scan of pluginFolders() (or `paths`): never blocks the caller; poll backgroundScan() for progress.
    struct ScanState
    {
        bool running = false;
        float progress = 0.0f;
        juce::String file;  // being examined
        int found = 0;      // new plugins of the last (or current) background scan
        int finished = 0;   // how many background scans finished since start (changes when one ends)
        bool waitingForWindow = false; // round 190wx: the plugin being examined shows a window (a licence box): the scan waits for the user
    };
    // Round 190wx (C14): why the scan could not use a plugin file ("Failed to load" rows), empty when not known
    juce::String scanFailureReason (const juce::String& file) const;
    // round 190wx (C13): the plugin being examined shows a window: stop waiting for it (it is listed as failed)
    void skipScanWindow() noexcept { skipScanFile = true; }
    void startBackgroundScan (const juce::FileSearchPath& paths);
    void startBackgroundScan() { startBackgroundScan (pluginFolders()); }
    ScanState backgroundScan() const;
    void cancelBackgroundScan();

    // Background scan of these files only (Plugin manager: "Try again", "Add plugin file").
    void startBackgroundScanOfFiles (const juce::StringArray& files);

    // Round 190zb_c (H-scan ac4ab4): FL's fast scan ("Find installed plugins" with "Verify plugins" off, "Refresh plugin
    // list (fast scan)"): the folders' new plugin files without running any of them. VST3 bundles with a
    // moduleinfo.json and JSFX scripts are described from their data (core/PluginScanPolicy.h fastScanKind); the other
    // files are kept as "Not verified" (plugins-unverified.txt) until a verifying scan examines them. Returns how many
    // files it found (described + not verified). Any thread (as the scans).
    int fastScan (const juce::FileSearchPath& paths, const std::function<bool (float, const juce::String&)>& progress);
    void startBackgroundFastScan (const juce::FileSearchPath& paths);
    void startBackgroundFastScan() { startBackgroundFastScan (pluginFolders()); }
    // the files a fast scan listed that no scan has described or marked as failed since
    juce::StringArray unverifiedFiles() const;
    // round 191k-B (191h D3): the plugin files the latest fast scan found (described or not): FL's Installed › New folders
    juce::StringArray newPluginFiles() const;
    // FL's "Verify plugins" check box (on by default; plugin-scan.txt "verify=0" when off). UI thread.
    bool verifyPlugins() const;
    void setVerifyPlugins (bool on);

    // Plugin manager: forgets a plugin file (its plugins and its failed-scan mark, so a later scan examines it
    // again), or everything (before a full rescan). UI thread, not while a scan runs.
    void forgetFile (const juce::String& file);
    void forgetAll();

    // Favourite plugins (identifier strings), listed first by the plugin menus and the quick-add palette.
    // Saved in %APPDATA%\LYNX\plugin-favourites.txt. UI thread.
    const std::set<std::string>& favourites() const noexcept { return favouriteIds; }
    void setFavourite (const std::string& id, bool favourite);

    // Round 190qi (core/PluginPicks.h, LYNX-own): the plugins picked last (keys: identifier strings, or "lynx:fx:" /
    // "lynx:gen:" keys of LYNX's own), newest first, at most 8; and the plugins the user hid from the pickers in the
    // Plugin manager (projects still load them). Saved in plugin-recent.txt / plugin-hidden.txt. UI thread.
    const std::vector<std::string>& recentPlugins() const noexcept { return recentKeys; }
    void notePluginPicked (const std::string& key);
    const std::set<std::string>& hiddenPlugins() const noexcept { return hiddenIds; }
    bool isHidden (const std::string& id) const { return hiddenIds.count (id) > 0; }
    void setHidden (const std::string& id, bool hidden);

    // Names the user gave plugins (FL's renamed Plugin database entries, issue #11; core/Preferences.h): the
    // Browser's Plugin database shows them and the slot / channel menus list them first, picked by their first
    // character. Saved in %APPDATA%\LYNX\plugin-names.txt. UI thread.
    const std::map<std::string, std::string>& pluginNames() const noexcept { return userNames; }
    void setPluginName (const std::string& key, const std::string& name); // "" = the original name again

    // The user's Plugin database folders (round 166f, issue #16; core/PluginCatalog.h): the slot / channel menus
    // list the plugins of each folder under its heading. Saved in %APPDATA%\LYNX\plugin-folders.txt. UI thread.
    // Since round 190ba (issue #104) the folders, the places and the names live in the Plugin database folder on disk
    // (core/PluginDbFolder.h, Documents/LYNX/Plugin database): a change made here (setDatabaseFolders, setPluginName)
    // is written to that folder by `onDatabaseEdited` (set by the UI, which knows the plugins), and what the folder
    // says is taken in with adoptDatabase. The settings keep a copy (plugin-database.txt, plugin-names.txt); until
    // 0.1.25 the folders were saved in plugin-folders.txt, the file of the scan folders, and each wrote over the other.
    const plugincatalog::Folders& databaseFolders() const noexcept { return userFolders; }
    void setDatabaseFolders (const plugincatalog::Folders& folders);
    void adoptDatabase (const plugincatalog::Folders& folders, const std::map<std::string, std::string>& names);
    std::function<void()> onDatabaseEdited;
    std::function<void()> onDatabaseRead; // round 192b: the folder said something else than the model did (message thread)
    std::weak_ptr<int> lifeToken() const noexcept { return life; } // (expires with this host: an answer for it is dropped)
    bool isPersistent() const noexcept { return persistent; }

    // How many scan child processes this host has started (--lv2scantest).
    int scanChildrenStarted() const noexcept { return scanChildren; }

    // Scan child mode: describes a file's plugins into `output` (XML). Returns the number found.
    static int scanOneFile (const juce::String& formatName, const juce::String& file, const juce::File& output);

    // (the parent waits core/PluginScanPolicy.h's time for each file; the child first reports a VST3's class count)

    // Adds a specific file (e.g. a .vst3 outside the default folders; an .lv2 bundle adds the plugins its manifest lists).
    int addPluginFile (const juce::File& file);

    // Lets the LV2 format find plugins by URI in every LV2 folder LYNX scans (a host that is not `keep` skips this at
    // construction: the sandbox child calls it before opening an LV2 plugin; round 161).
    void findLv2Plugins();

    std::unique_ptr<juce::PluginDescription> find (const juce::String& id) const;

    // FL's "Combine 32 and 64 bit versions of a plugin" (round 176a): what the 32-bit and the 64-bit build of one plugin
    // share (format, ID, name), and the other build of `description` when both are installed (null: there is none).
    static std::string bitnessKey (const juce::PluginDescription& description);
    std::unique_ptr<juce::PluginDescription> otherBuild (const juce::PluginDescription& description) const;
    // The build `ref` loads: its "Bit size" (Native = the 64-bit build when there is one, else the one there is).
    std::unique_ptr<juce::PluginDescription> buildFor (const PluginRef& ref) const;

    // Online Sessions (round 168a). The plugin of `ref` is installed here (scanned, its file still there); when it is
    // not, a part that has a stand-in render plays that instead (core/StandIns.h).
    bool isInstalled (const PluginRef& ref);
    // A plugin as another computer can find it (JUCE's identifier string holds a hash of the file's path, which differs
    // from PC to PC): format, unique ids, name, vendor, version, role and file name.
    struct Identity
    {
        juce::String ref, name, format, manufacturer, version, file;
        int uniqueId = 0, deprecatedUid = 0;
        bool instrument = false;
    };
    std::optional<Identity> portableIdentity (const PluginRef& ref) const;

    // Online Sessions P5-A1 (round 190ai, core/RemotePlugins.h). In a live session this computer is participant
    // `tag` (0: no session): a plugin reference played by another participant is never loaded here, even when the
    // same plugin is installed — it counts as not installed and its stand-ins play.
    void setSessionTag (std::uint32_t tag) noexcept { sessionTag.store (tag, std::memory_order_relaxed); }
    bool playedElsewhere (const PluginRef& ref) const noexcept
    {
        const auto me = sessionTag.load (std::memory_order_relaxed);
        return me != 0 && ref.playedBy != 0 && ref.playedBy != me;
    }
    // What a host tells its guests about a plugin it shares: the name, the vendor and the parameter list of a fresh
    // instance (created and released here; message thread). nullopt: not installed or it did not load (`error`).
    std::optional<remoteplug::Shared> describeForSharing (const std::string& id, juce::String* error = nullptr);
    // A hosted plugin's parameter values (PluginRef::values) put on a running instance (indices the plugin does not
    // have are ignored), and read back: every automatable parameter that is not at its default.
    static void applyValues (juce::AudioPluginInstance& plugin, const std::vector<std::pair<int, float>>& values);
    // (`fresh`: the plugin as it was described for sharing — a value counts when it differs from a fresh instance's)
    static std::vector<std::pair<int, float>> readValues (juce::AudioPluginInstance& plugin, const remoteplug::Shared* fresh = nullptr);
    // The installed plugin of an identity: the same format and unique id, else the same name and vendor in the same
    // role (another format: its state may not carry over).
    std::optional<juce::PluginDescription> findByIdentity (const Identity& identity, bool* sameFormat = nullptr);

    // Third-party plugins from an imported .flp (ForeignPlugin): finds the same plugin among the
    // scanned ones (VST3 by class ID, CLAP by id; then the file FL Studio's plugin database lists for it; then
    // VST2 by its ID; by name as a fallback) and carries the state over (VST3: JUCE's format; VST2: FL's layout as is).
    // Matched channels become plugin channels; unmatched effect slots are dropped. Returns how many were matched.
    // `matched` gets one "name → file (how)" line per plugin found.
    // `withoutState` gets the plugins found whose saved settings couldn't be carried over (VST2 <-> VST3 swap).
    // Effect slots whose plugin is missing become their LYNX substitute (core/PluginSubstitutes.h) when
    // pluginSubstitutesEnabled(); `substituted` gets one "name -> LYNX effect" line each (they are not in `missing`).
    int adoptFlPlugins (Song& song, juce::StringArray* missing = nullptr, juce::StringArray* matched = nullptr,
                        juce::StringArray* withoutState = nullptr, juce::StringArray* substituted = nullptr);
    // The state in JUCE's format that `plugin` (FL's wrapper record of a project or an .fst preset) gives the plugin
    // `d` (VST3: component + controller; VST2: FL's layout; CLAP: the plugin's bytes); empty when it can't be carried
    // over (VST2 <-> VST3). Base64, as PluginRef::state.
    static std::string stateFromFlWrapper (const ForeignPlugin& plugin, const juce::PluginDescription& d);

    // Export to FL Studio (round 171e): a plugin of this PC as FL's Fruity Wrapper keeps it — the format, its identifier
    // (VST2 id, VST3 class TUID from FL's plugin database or the module's factory, CLAP id), name, path and the state
    // in FL's layout (VST3: component + controller records; VST2: FL's layout, which LYNX's VST2 host already keeps;
    // CLAP: u32 0 + the plugin's bytes). nullopt = not in the plugin list, or its identifier can't be read.
    std::optional<ForeignPlugin> flWrapperRecord (const PluginRef& ref, bool instrument);

    // A .lynx song just loaded: substitute slots whose original plugin is now installed go back to it (always: the
    // original is preferred); plugin effect slots whose plugin isn't installed get their LYNX substitute (when
    // pluginSubstitutesEnabled()). Returns how many slots changed; `restored` / `substituted` count each kind.
    int applySubstitutes (Song& song, int* restored = nullptr, int* substituted = nullptr);

    // What a substitute is matched on for a saved reference: its .flp record when it has one, else the format, name
    // and (decoded) state of the LYNX reference.
    static PluginIdentity identityOf (const PluginRef& ref);
    std::optional<juce::PluginDescription> findForeign (const ForeignPlugin& plugin, bool instrument, juce::String* how = nullptr);

    // Plugin files worth a targeted scan so a project's plugins can be found: for each plugin not known yet, the
    // file FL's database or the project names, and same-named VST3/CLAP files in pluginFolders(). Cheap (no loading).
    juce::StringArray filesToScanFor (const std::vector<FlpPluginUse>& uses);

    // Plugins of the song that are known but failed to load ("name: reason"; they play silence / are bypassed).
    // Kept until clearLoadFailures (a new project). Any thread.
    juce::StringArray getLoadFailures() const;
    void clearLoadFailures();

    std::shared_ptr<Instrument> makeInstrument (const PluginRef& ref, double sampleRate, juce::String* error = nullptr);
    std::shared_ptr<Effect> makeEffect (const PluginRef& ref, double sampleRate, juce::String* error = nullptr);
    // Round 192a2 (engine/PluginLoads.h): a plugin that gets a process of its own starts to load there, and the slot gets a unit that
    // stands for it. nullptr: this one is made here and now (makeInstrument / makeEffect). Message thread.
    std::shared_ptr<Instrument> loadInstrumentAside (const PluginRef& ref, double sampleRate);
    std::shared_ptr<Effect> loadEffectAside (const PluginRef& ref, double sampleRate);
    // What such a load brought: the next makeInstrument / makeEffect for this plugin takes it (or fails with its reason)
    void takeLoaded (const PluginRef& ref, double sampleRate, PluginLoad& load);

    // Round 192a: while plugins are made for an edit that can be taken back as a whole, the user may cancel one that waits for
    // its turn in its group's process (PluginCreationWatch::line). It is then not made, nor is any after it, and that is no
    // load failure. takeCancel ends the offer and says whether it was used. Message thread.
    void offerCancel() noexcept { cancelOffered = true; cancelled = false; }
    bool takeCancel() noexcept { cancelOffered = false; return std::exchange (cancelled, false); }

    static constexpr int maxBlockSize = 4096;

    // Opening a project (round 112): its hosted plugins are created one at a time before the rack is built, so a
    // progress window can say which one is loading; makeInstrument/makeEffect then take the ready instance (same id,
    // state and rate) instead of creating another. A failure is kept too, so a broken plugin is tried once. The rate
    // is the one the rack will be built at (also used by the VST3 automation remap, which reuses the same instance).
    // Message thread.
    void setPreloadRate (double sampleRate) noexcept { preloadRate = sampleRate; }
    // `wanted`: how many ready instances of this exact plugin+state the rack needs so far (one the VST3 automation
    // remap already created counts, so it is not created twice)
    void preload (const PluginRef& ref, int wanted = 1);
    // Prepare one exact instance before an atomic control edit. A failure is reported
    // to the caller and is not cached; the next rack build consumes the ready instance.
    bool preloadChecked (const PluginRef& ref, double sampleRate, juce::String& error,
                         const std::function<bool (juce::AudioPluginInstance&, juce::String&)>& validate = {});
    void discardPreloaded (const PluginRef& ref, double sampleRate);
    void clearPreloaded();
    int preloadedCount() const;
    // Called on the message thread just before a hosted plugin is created (the progress panel names it and repaints).
    std::function<void (const juce::String& name)> onInstantiate;

    // Slow modules started ahead, on a thread of their own (round 121, core/ModuleWarmup.h): a Waves shell's first
    // factory call waits ~10 s for the vendor's service. Call as soon as an open knows its plugins (any thread);
    // the panel then waits for `modulesStarting()` without blocking. Not with the plugin sandbox (the child loads it).
    void startModulesFor (const std::vector<FlpPluginUse>& uses);
    void startModulesFor (const std::vector<PluginRef>& refs);
    static modulewarm::Waiting modulesStarting();
    // "Continue without it": the modules still starting are left out of this open (their slots get substitutes)
    static void skipStartingModules();
    static void newOpen(); // a new project open: forgets the skips
    // (the modules started ahead stay loaded for the session: a process that loaded plugins ends without their
    // teardown, round 111)

    // Targeted scans on open (round 112): a project plugin that one targeted scan could not find is not searched
    // again on every open (it walked the plugin folders and rescanned files each time); a full scan, or a week,
    // forgets this. Files a scan described with no plugin at all are skipped until they change on disk.
    bool recentlyMissed (const FlpPluginUse& use) const;
    void rememberMisses (const std::vector<FlpPluginUse>& uses);
    void forgetMisses();

private:
    std::unique_ptr<juce::AudioPluginInstance> instantiate (const PluginRef& ref, double sampleRate, juce::String* error);
    std::unique_ptr<juce::AudioPluginInstance> instantiateOnce (const PluginRef& ref, double sampleRate, juce::String* error); // (preloaded or new)
    std::unique_ptr<juce::AudioPluginInstance> createInstance (const PluginRef& ref, double sampleRate, juce::String* error);
    static std::string preloadKey (const PluginRef& ref, double sampleRate);
    // Where a plugin runs (each question reads a settings file: once per creation)
    struct WhereItRuns
    {
        bool separate = false, bits32 = false;
        bool crashProne = false; // in a process of its own only for that: LYNX may open it itself when the process can't
        juce::String group;      // (of a separate one; empty: a process of its own)
    };
    static WhereItRuns whereItRuns (const PluginRef& ref, const juce::PluginDescription& description);
    static int preparedBlockOf (const PluginRef& ref);
    static void notePluginRuns (const juce::PluginDescription& description, const WhereItRuns& where);
    std::shared_ptr<PluginLoad> loadAside (const PluginRef& ref, double sampleRate);
    std::set<std::string> hereInstead; // (preloadKey; message thread: takeLoaded, the process could not run it)
    bool cancelOffered = false, cancelled = false; // (offerCancel; message thread: a clip render on another thread is not part of it)
    static bool isUiThread()
    {
        const auto* mm = juce::MessageManager::getInstanceWithoutCreating();
        return mm != nullptr && mm->isThisTheMessageThread();
    }
    bool wasCancelled() const { return isUiThread() && cancelled; }
    struct Preloaded
    {
        std::unique_ptr<juce::AudioPluginInstance> instance;
        juce::String error;
    };
    std::map<std::string, std::vector<Preloaded>> preloaded;
    mutable std::mutex preloadLock;
    double preloadRate = 44100.0;
    bool emptyScanIsCurrent (const juce::String& file);
    // a plugin described from this file: the same path, or a module inside this bundle folder (round 165i)
    static bool sameModule (const juce::PluginDescription& d, const juce::String& file);
    bool fileStillThere (const juce::String& file); // cached until clearPreloaded (one check per file per open)
    std::map<juce::String, bool> existsCache;
    std::mutex existsLock;
    void rememberEmptyScan (const juce::String& file);
    void rememberScanReason (const juce::String& file, const juce::String& reason); // (round 190wx)
    mutable std::mutex reasonsLock;
    mutable juce::StringPairArray reasons { false };
    mutable bool reasonsRead = false;
    std::atomic<bool> scanWaitsForWindow { false }, skipScanFile { false };
    bool describeLv2 (const juce::FileSearchPath& paths, const std::function<bool (float, const juce::String&)>& progress);
    void save();
    bool scanOne (juce::AudioPluginFormat& format, const juce::String& file, const std::function<bool()>& keepGoing = {});

    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList known;
    std::atomic<std::uint32_t> sessionTag { 0 };
    bool persistent = true;

    std::mutex scanLock, saveLock, flDbLock;
    std::atomic<bool> stopScan { false };
    std::atomic<int> scanChildren { 0 };
    FlPluginDb flDb;
    int flDbFiles = 0;
    bool flDbLoaded = false;

    std::set<std::string> favouriteIds;
    std::vector<std::string> recentKeys; // round 190qi
    std::set<std::string> hiddenIds;
    std::map<std::string, std::string> userNames;
    std::shared_ptr<int> life = std::make_shared<int> (0);
    plugincatalog::Folders userFolders;

    mutable std::mutex unverifiedLock; // (round 190zb_c: plugins-unverified.txt)
    class BackgroundScan;
    std::unique_ptr<BackgroundScan> background;
    // reads FL's plugin database a few seconds after start, off the message thread: it took 2 s (hundreds of small
    // .fst / .nfo files) the first time Settings opened, and froze the window (issue #13 investigation)
    std::atomic<bool> warmupQuit { false };
    std::thread flDbWarmup;
    mutable std::mutex failuresLock;
    juce::StringArray loadFailures;
    mutable std::mutex stateLock;
    ScanState state;
};

// "Open without third-party plugins" (round 190ap, core/PluginHold.h): this session's switched-off plugins. While it is
// on, no hosted plugin that is off is created by any PluginHost of this process (the project's engine, an export's
// engine, a thumbnail's): createInstance answers "switched off" before it touches the plugin's file, nothing is
// preloaded or started ahead, and no substitute takes a slot's place. Any thread.
bool pluginsHeld();                              // the mode is on
bool pluginHeld (const std::string& id);         // this plugin is off now
pluginhold::State pluginHoldState();             // a copy, for the lists
void holdPlugins();                              // all off
void releasePlugin (const std::string& id);      // this one back on (the caller rebuilds its slots)
void endPluginHold();                            // the mode off: everything loads again

// Settings → "Substitute missing plugins with LYNX equivalents" (default on; %APPDATA%\LYNX\substitutes.txt).
bool pluginSubstitutesEnabled();
void setPluginSubstitutesEnabled (bool enabled);

// createPluginInstance, checked: a VST3 shell that hands out another of its plugins than the one asked for (a Waves
// shell's first instance in a process, round 121) is created once more.
std::unique_ptr<juce::AudioPluginInstance> createRightInstance (juce::AudioPluginFormatManager& formats, const juce::PluginDescription& description,
                                                                double sampleRate, int blockSize, juce::String& error);

// Round 190zo: createRightInstance under the crash guard, for a creation outside PluginHost::createInstance (an ARA
// plugin's document controller, engine/AraHost.cpp). A plugin that faults or throws while it is made is switched off:
// never called again (not even to delete it), the crash recorded as createInstance records it (pluginCrashes(), on
// load: the app's prompt, crashed-plugins.txt), nullptr and `error` saying so.
std::unique_ptr<juce::AudioPluginInstance> createRightInstanceGuarded (juce::AudioPluginFormatManager& formats, const juce::PluginDescription& description,
                                                                       double sampleRate, int blockSize, juce::String& error);

// Stereo layout (if the plugin accepts it), rate and block size; calls prepareToPlay.
// `sideInput`: the second input bus (a sidechain input) on; off by default (issue #109).
void preparePlugin (juce::AudioPluginInstance& plugin, double sampleRate, int blockSize, bool sideInput = false);

// Current plugin state as base64 (for saving in the project).
std::string capturePluginState (juce::AudioPluginInstance& plugin);
// Round 192a: captureState() gave nullopt because the plugin's last save gave nothing (it failed): the state known stays
bool pluginSavedNothing (const juce::AudioPluginInstance& plugin);

// Round 190kx (engine/AraHost.cpp, ARA playback renderers): the song's play head as hosted generators see it (without
// the loop), and one processBlock call under the plugin crash guard (non-zero: it crashed; `crashed` is then set and
// the crash is recorded under `name`). Audio thread.
juce::AudioPlayHead& songPlayHead();
std::uint32_t processGuarded (juce::AudioPluginInstance& plugin, juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi,
                              std::atomic<bool>& crashed, const std::string& name) noexcept;
} // namespace lynx
