// Issue #134 ("Switching audio output mid project crashes the DAW"): the audio device changed under a playing project.
//
// AudioEngine::deviceChangeSelfTest() runs the engine as the app does (the device manager, the processor player, the
// engine's callback and its timer's work) on stand-in devices whose callbacks come from a real thread, and switches
// between them the way Settings › Audio does: another output device, another sample rate, another buffer size, a
// device that appears (headphones plugged in), the open device going away, and a device that will not open. The
// devices differ in what a pair of speakers and a headset differ in: 8 kHz mono (a Bluetooth hands-free headset) up
// to 192 kHz with 8 outputs, buffers from 32 to 8192 samples, and callbacks that deliver more samples than the device
// announced. The project plays every instrument and effect LYNX can make on this machine.
//
// After every switch the song must still sound (finite samples, not silence), the transport must run at the new
// device's rate and the engine must have rebuilt its plugins for it.

#include "engine/AudioEngine.h"
#include <atomic>
#include <thread>
#include "engine/Exporter.h"
#include "engine/DeviceGuard.h"
#include "engine/SafeText.h"
#if JUCE_LINUX || JUCE_WINDOWS
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); } // (juce_Messaging_*.cpp)
#endif

#include "engine/ChannelRackProcessor.h"

namespace lynx
{
namespace
{
struct StandIn
{
    const char* name;
    double rate;
    int buffer;
    int outputs;
    int extra;    // samples a callback may deliver beyond the announced buffer (0: never)
    bool plugged; // listed from the start (the others appear later, as headphones being plugged in)
};

constexpr StandIn standIns[] = {
    { "Speakers", 48000.0, 480, 2, 0, true },
    { "Headphones", 44100.0, 1024, 2, 0, false },
    { "Hands-free headset", 8000.0, 80, 1, 0, false },
    { "Headset", 16000.0, 160, 1, 0, false },
    { "Interface", 96000.0, 32, 8, 0, true },
    { "Interface HD", 192000.0, 8192, 2, 0, true },
    { "USB headphones", 44100.0, 441, 2, 448, false }, // (a shared-mode period that is not a power of two, and uneven calls)
    { "Monitor", 22050.0, 4096, 2, 0, true },
};

struct StandInState
{
    juce::CriticalSection lock;
    juce::StringArray plugged;
    juce::String refuses; // a device whose open() fails
    std::atomic<bool> paced { false }; // round 192e: the devices keep real time (the export row; else they play as fast as rendered)
    juce::String opensLate; // round 192e: a device that is open (and starts) only 2 s after open() returned, as a slow driver
    juce::String opensSlowly; // round 192e: a device whose open() itself takes 3 s (a slow driver behind DeviceGuard's limit)
    juce::String stopsItself; // round 192e: a device that stops by itself 200 blocks after each start (an endpoint invalidated)
    // what the device threads saw since the last reset
    std::atomic<std::int64_t> blocks { 0 }, frames { 0 }, nonFinite { 0 };
    std::atomic<float> peak { 0.0f };
    void reset()
    {
        blocks = 0;
        frames = 0;
        nonFinite = 0;
        peak = 0.0f;
    }
};
StandInState& standInState()
{
    static StandInState state;
    return state;
}

const StandIn* standInNamed (const juce::String& name)
{
    for (const auto& s : standIns)
        if (name == s.name)
            return &s;
    return nullptr;
}

// A device with its own thread: the callbacks come as fast as the engine renders them (no pacing: more switches
// meet a callback in progress), each with the announced size or, for the uneven ones, anything up to `extra`.
struct StandInDevice final : juce::AudioIODevice, private juce::Thread
{
    explicit StandInDevice (const StandIn& s) : juce::AudioIODevice (s.name, "Device change test"), juce::Thread ("stand-in device"), spec (s) {}
    ~StandInDevice() override { close(); }

    juce::StringArray getOutputChannelNames() override
    {
        juce::StringArray names;
        for (int c = 0; c < spec.outputs; ++c)
            names.add ("Out " + juce::String (c + 1));
        return names;
    }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return { spec.rate, spec.rate * 2.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { spec.buffer, spec.buffer * 2 }; }
    int getDefaultBufferSize() override { return spec.buffer; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger& outs, double rate, int size) override
    {
        close();
        if (standInState().refuses == spec.name)
            return lastError = "the stand-in refuses to open";
        if (standInState().opensSlowly == spec.name)
            juce::Thread::sleep (3000);
        lastError = {};
        rateNow = rate > 0.0 ? rate : spec.rate;
        sizeNow = size > 0 ? size : spec.buffer;
        outsNow = outs;
        outsNow.setRange (spec.outputs, juce::jmax (0, outsNow.getHighestBit() + 1 - spec.outputs), false);
        const auto longest = sizeNow + spec.extra;
        data.setSize (juce::jmax (1, outsNow.countNumberOfSetBits()), longest);
        opened = true;
        openedAtMs = juce::Time::getMillisecondCounterHiRes();
        startThread();
        return {};
    }
    bool late() const { return standInState().opensLate == spec.name && juce::Time::getMillisecondCounterHiRes() - openedAtMs < 2000.0; }
    void close() override
    {
        stop();
        stopThread (10000);
        opened = false;
    }
    bool isOpen() override { return opened && ! late(); }
    void start (juce::AudioIODeviceCallback* cb) override
    {
        if (! opened || cb == nullptr)
            return;
        if (late()) // (round 192e: started by the device's thread once it is open)
        {
            pendingStart = cb;
            return;
        }
        cb->audioDeviceAboutToStart (this); // (as JUCE's own devices: before the callbacks begin)
        const juce::ScopedLock sl (callbackLock);
        callback = cb;
    }
    void stop() override
    {
        juce::AudioIODeviceCallback* old = nullptr;
        {
            const juce::ScopedLock sl (callbackLock);
            old = std::exchange (callback, nullptr);
        }
        if (old != nullptr)
            old->audioDeviceStopped();
    }
    bool isPlaying() override { return callback != nullptr; }
    juce::String getLastError() override { return lastError; }
    int getCurrentBufferSizeSamples() override { return sizeNow; }
    double getCurrentSampleRate() override { return rateNow; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return outsNow; }
    juce::BigInteger getActiveInputChannels() const override { return {}; }
    int getOutputLatencyInSamples() override { return sizeNow; }
    int getInputLatencyInSamples() override { return 0; }

private:
    void run() override
    {
        auto& state = standInState();
        juce::Random random (juce::String (spec.name).hashCode());
        int sinceStart = 0;
        while (! threadShouldExit())
        {
            if (auto* cb = pendingStart.load(); cb != nullptr && ! late())
            {
                pendingStart = nullptr;
                cb->audioDeviceAboutToStart (this);
                const juce::ScopedLock sl (callbackLock);
                callback = cb;
            }
            // (round 192e: as JUCE's WASAPI device with fix 735 when its endpoint is invalidated: the callback stops, the
            // device closes itself and is no longer open)
            if (state.stopsItself == spec.name && callback != nullptr && ++sinceStart > 200)
            {
                stop();
                opened = false;
                return;
            }
            {
                const juce::ScopedLock sl (callbackLock);
                if (callback != nullptr)
                {
                    const auto n = spec.extra > 0 ? 1 + random.nextInt (sizeNow + spec.extra) : sizeNow;
                    callback->audioDeviceIOCallbackWithContext (nullptr, 0, data.getArrayOfWritePointers(), data.getNumChannels(), n, {});
                    auto peak = state.peak.load (std::memory_order_relaxed);
                    for (int c = 0; c < data.getNumChannels(); ++c)
                        for (int i = 0; i < n; ++i)
                        {
                            const auto v = data.getSample (c, i);
                            if (! std::isfinite (v))
                                state.nonFinite.fetch_add (1, std::memory_order_relaxed);
                            else
                                peak = juce::jmax (peak, std::abs (v));
                        }
                    state.peak.store (peak, std::memory_order_relaxed);
                    state.frames.fetch_add (n, std::memory_order_relaxed);
                    state.blocks.fetch_add (1, std::memory_order_relaxed);
                }
            }
            juce::Thread::yield();
            // (round 192e: a paced device waits until the clock has caught up with the frames it played; 192a's reading)
            if (state.paced.load (std::memory_order_relaxed) && rateNow > 0.0)
            {
                if (pacedSince <= 0.0)
                    pacedSince = juce::Time::getMillisecondCounterHiRes(), pacedFrames = 0;
                pacedFrames += sizeNow;
                const auto due = pacedSince + 1000.0 * (double) pacedFrames / rateNow;
                while (! threadShouldExit() && juce::Time::getMillisecondCounterHiRes() < due)
                    juce::Thread::sleep (1);
            }
            else
                pacedSince = 0.0;
        }
    }
    double pacedSince = 0.0;
    std::int64_t pacedFrames = 0;
    double openedAtMs = 0.0;
    std::atomic<juce::AudioIODeviceCallback*> pendingStart { nullptr };

    const StandIn spec;
    double rateNow = 0.0;
    int sizeNow = 0;
    juce::BigInteger outsNow;
    juce::AudioBuffer<float> data;
    juce::CriticalSection callbackLock;
    juce::AudioIODeviceCallback* callback = nullptr;
    juce::String lastError;
    std::atomic<bool> opened { false };
};

struct StandInType final : juce::AudioIODeviceType
{
    StandInType() : juce::AudioIODeviceType ("Device change test") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool input) const override
    {
        const juce::ScopedLock sl (standInState().lock);
        return input ? juce::StringArray() : standInState().plugged;
    }
    int getDefaultDeviceIndex (bool input) const override { return input ? -1 : 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool input) const override
    {
        return d != nullptr && ! input ? getDeviceNames (false).indexOf (d->getName()) : -1;
    }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
    {
        const auto* spec = standInNamed (out);
        return spec != nullptr && getDeviceNames (false).contains (out) ? new StandInDevice (*spec) : nullptr;
    }
    // a device plugged in or removed: the list changes and the listeners hear of it, as from the system
    void setPlugged (const juce::String& name, bool on)
    {
        {
            const juce::ScopedLock sl (standInState().lock);
            auto& list = standInState().plugged;
            if (on)
                list.addIfNotAlreadyThere (name);
            else
                list.removeString (name);
        }
        callDeviceChangeListeners();
    }
};

// Every instrument and effect LYNX can make here, each channel playing a short note per beat into one of the inserts
// that hold the effects (all of them with `everyUnit`; else a handful, for the selftest).
Song testSong (bool everyUnit)
{
    const auto& fl = flStudioAccess();
    auto song = Song::makeDefault();
    song.channels.clear();
    song.patterns.clear();
    auto& pattern = song.patterns.emplace_back();
    pattern.name = "Device change";

    std::vector<EffectSlot> effects;
    for (int k = 0; k <= (int) lastEffectKind; ++k)
    {
        const auto kind = (EffectKind) k;
        if (kind == EffectKind::plugin || kind == EffectKind::patcher || kind == EffectKind::parallel)
            continue;
        if (! everyUnit && kind != EffectKind::eq && kind != EffectKind::compressor && kind != EffectKind::delay && kind != EffectKind::reverb
            && kind != EffectKind::limiter && kind != EffectKind::chorus && kind != EffectKind::pitchShift && kind != EffectKind::facetEq
            && kind != EffectKind::apexLimiter && kind != EffectKind::reeverb2 && kind != EffectKind::fruityDelay3 && kind != EffectKind::maximus)
            continue;
        if (auto slot = natives::newEffect (kind, fl))
            effects.push_back (std::move (*slot));
    }

    constexpr int perInsert = 4;
    const auto inserts = juce::jmax (1, ((int) effects.size() + perInsert - 1) / perInsert);
    song.mixer = Song::defaultMixer (inserts);
    for (std::size_t i = 0; i < effects.size(); ++i)
        song.mixer[1 + i / perInsert].effects.push_back (effects[i]);
    {
        EffectSlot limiter; // (the default project's Master limiter)
        limiter.kind = EffectKind::limiter;
        limiter.params = { 11.7f / 12.0f, 0.0f, 0.5f };
        song.mixer[0].effects.push_back (limiter);
    }

    const InstrumentKind basic[] = { InstrumentKind::kick, InstrumentKind::snare, InstrumentKind::hat, InstrumentKind::clap, InstrumentKind::synth };
    auto add = [&] (ChannelDef c) {
        const auto index = (int) song.channels.size();
        c.mixerTrack = 1 + index % inserts;
        c.volume = 0.6f;
        song.channels.push_back (std::move (c));
        for (int beat = 0; beat < 4; ++beat)
        {
            Note n;
            n.channel = index;
            n.key = 48 + (index * 7) % 24;
            n.start = (std::int64_t) beat * ppq + (std::int64_t) (index % 4) * (ppq / 4);
            n.length = ppq / 2;
            n.velocity = 0.8f;
            pattern.notes.push_back (n);
        }
    };
    for (const auto kind : basic)
    {
        ChannelDef c;
        c.instrument = kind;
        c.name = "basic";
        add (std::move (c));
    }
    for (const auto& engine : natives::instrumentEngines())
    {
        if (! everyUnit && engine.kind != InstrumentKind::threeosc && engine.kind != InstrumentKind::plucked && engine.kind != InstrumentKind::dx10
            && engine.kind != InstrumentKind::harmless && engine.kind != InstrumentKind::minisynth)
            continue;
        if (engine.kind == InstrumentKind::plugin || engine.kind == InstrumentKind::patcher || engine.kind == InstrumentKind::videoplayer
            || engine.kind == InstrumentKind::fruitydance)
            continue;
        if (auto c = natives::makeChannel (engine.kind, fl))
            add (std::move (*c));
    }
    pattern.sortNotes();
    song.mode = PlayMode::pattern;
    song.currentPattern = 0;
    return song;
}
} // namespace

juce::String AudioEngine::deviceChangeSelfTest (int switches, bool everyUnit, const juce::StringArray& pluginFiles,
                                                const std::function<void (const juce::String&)>& log)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    auto& state = standInState();
    {
        const juce::ScopedLock sl (state.lock);
        state.plugged.clear();
        for (const auto& s : standIns)
            if (s.plugged)
                state.plugged.add (s.name);
        state.refuses = {};
    }
    state.reset();

    AudioEngine engine (false);
    auto typeOwner = std::make_unique<StandInType>();
    auto* type = typeOwner.get();
    auto& devices = engine.deviceManager;
    // what the engine's constructor does for the app, on the stand-in devices instead of the machine's
    engine.player.setProcessor (&engine.graph);
    devices.addAudioDeviceType (std::move (typeOwner));
    if (const auto error = devices.initialise (0, 2, nullptr, true); error.isNotEmpty())
        return "ERROR open: " + error;
    devices.addAudioCallback (&engine);
    if (engine.rackProcessor != nullptr)
        engine.rackProcessor->getRenderer().setProfiling (true);

    auto song = testSong (everyUnit);
    // hosted plugins (--devicechangetest --plugin file): the first instrument and the first effect of each file
    int hostedInstruments = 0, hostedEffects = 0;
    for (const auto& path : pluginFiles)
    {
        engine.plugins.addPluginFile (juce::File (path));
        bool gotInstrument = false, gotEffect = false;
        for (const auto& t : engine.plugins.getKnownPlugins().getTypes())
        {
            if (juce::File (t.fileOrIdentifier).getFileName() != juce::File (path).getFileName())
                continue;
            if (t.isInstrument && ! gotInstrument)
            {
                gotInstrument = true;
                ChannelDef c;
                c.instrument = InstrumentKind::plugin;
                c.plugin.id = t.createIdentifierString().toStdString();
                c.plugin.name = t.name.toStdString();
                c.name = c.plugin.name;
                c.mixerTrack = 1;
                const auto index = (int) song.channels.size();
                song.channels.push_back (c);
                for (int beat = 0; beat < 4; ++beat)
                    song.patterns[0].notes.push_back ({ (std::int64_t) beat * ppq, ppq / 2, index, 60, 0.8f });
                ++hostedInstruments;
            }
            if (! t.isInstrument && ! gotEffect)
            {
                gotEffect = true;
                EffectSlot slot;
                slot.kind = EffectKind::plugin;
                slot.plugin.id = t.createIdentifierString().toStdString();
                slot.plugin.name = t.name.toStdString();
                song.mixer[1].effects.push_back (slot);
                ++hostedEffects;
            }
        }
    }
    // two instruments and an effect whose plugin is not installed here: the rack asks the plugin host for them at
    // every rate (as for installed ones), which is where `duringPluginCreation` stands in for a plugin that runs the
    // message loop while it is created (a licence box, COM, a splash window): the engine's timer runs inside it
    constexpr int askedPlugins = 3;
    for (int k = 0; k < 2; ++k)
    {
        ChannelDef c;
        c.instrument = InstrumentKind::plugin;
        c.plugin.id = "VST3-NotInstalled-" + std::to_string (k) + "-0-0";
        c.plugin.name = "Not installed " + std::to_string (k);
        c.name = c.plugin.name;
        c.mixerTrack = 1;
        song.channels.push_back (c);
    }
    {
        EffectSlot slot;
        slot.kind = EffectKind::plugin;
        slot.plugin.id = "VST3-NotInstalledFx-0-0";
        slot.plugin.name = "Not installed effect";
        song.mixer[2 < (int) song.mixer.size() ? 2 : 1].effects.push_back (slot);
    }
    struct Creations
    {
        int total = 0, depth = 0, deepest = 0;
    } creations;
    engine.duringPluginCreation = [&engine, &creations] {
        ++creations.total;
        creations.deepest = std::max (creations.deepest, ++creations.depth);
        if (creations.depth <= 8) // (a real plugin nests as deep as the stack allows; 8 shows it)
            engine.timerCallback(); // the message loop ran: the timer's tick, inside the creation
        --creations.depth;
    };
    song.patterns[0].sortNotes();
    int nativeEffects = 0;
    for (const auto& t : song.mixer)
        nativeEffects += (int) t.effects.size();
    say ("project: " + juce::String ((int) song.channels.size()) + " channels, " + juce::String (nativeEffects) + " effect slots on "
         + juce::String ((int) song.mixer.size() - 1) + " inserts (" + juce::String (hostedInstruments) + " hosted instruments, "
         + juce::String (hostedEffects) + " hosted effects)");
    engine.setSong (std::move (song));

    // the message loop's part while the device threads run: the engine's timer (it rebuilds the rack for a new rate)
    // (`seconds` of audio through the device, at its rate; returns what came)
    auto settle = [&engine, &state] (double seconds, int maxMs) {
        const auto start = juce::Time::getMillisecondCounter();
        const auto from = state.frames.load();
        auto played = [&] { return (double) (state.frames.load() - from) / juce::jmax (1.0, engine.transport.sampleRate.load()); };
        while (juce::Time::getMillisecondCounter() - start < (juce::uint32) maxMs)
        {
            engine.timerCallback();
            engine.rackDisposer.flush();
            if (played() >= seconds && std::abs (engine.transport.sampleRate.load() - engine.lastPublishedShape.sampleRate) < 0.5)
                break;
            juce::Thread::sleep (2);
        }
        return played();
    };

    juce::String failures;
    int done = 0;
    auto builtRate = engine.transport.sampleRate.load(); // the rate the plugins were last made for
    auto fail = [&] (const juce::String& what) {
        failures << (failures.isEmpty() ? "" : "; ") << what;
        say ("  FAILED: " + what);
    };
    // the engine after a change: running at the device's rate, rebuilt for it, sounding, finite
    auto check = [&] (const juce::String& what, bool expectSound) {
        state.reset();
        const auto crashesBefore = pluginCrashCount();
        const auto nonFiniteBefore = RackRenderer::nonFiniteEffectBlocks();
        constexpr double wanted = 0.75; // (more than a beat: every channel played)
        const auto ran = settle (wanted, everyUnit ? 120000 : 30000);
        engine.timerCallback();
        auto* device = devices.getCurrentAudioDevice();
        juce::String line = what + ": ";
        if (device == nullptr)
        {
            fail (what + ": no device is open");
            return;
        }
        line << device->getName() << " " << device->getCurrentSampleRate() << " Hz, buffer " << device->getCurrentBufferSizeSamples() << ", "
             << device->getActiveOutputChannels().countNumberOfSetBits() << " out; " << (juce::int64) state.blocks.load() << " callbacks, "
             << juce::String (ran, 2) << " s, peak "
             << juce::String (state.peak.load(), 4);
        if (const auto muted = RackRenderer::nonFiniteEffectBlocks() - nonFiniteBefore; muted > 0)
            line << ", " << (juce::int64) muted << " effect blocks muted for non-finite output";
        say (line);
        if (ran < wanted)
            fail (what + ": only " + juce::String (ran, 3) + " s of audio came (" + juce::String ((juce::int64) state.blocks.load()) + " callbacks)");
        if (std::abs (engine.transport.sampleRate.load() - device->getCurrentSampleRate()) > 0.5)
            fail (what + ": the transport runs at " + juce::String (engine.transport.sampleRate.load()) + " Hz");
        if (std::abs (engine.lastPublishedShape.sampleRate - device->getCurrentSampleRate()) > 0.5)
            fail (what + ": the rack is still built for " + juce::String (engine.lastPublishedShape.sampleRate) + " Hz");
        if (state.nonFinite.load() > 0)
            fail (what + ": " + juce::String ((juce::int64) state.nonFinite.load()) + " non-finite samples went to the device");
        if (expectSound && state.peak.load() < 0.01f)
        {
            // quiet: does the song come back by itself?
            const auto first = state.peak.load();
            const auto positionBefore = engine.transport.positionTicks.load();
            state.reset();
            settle (2.0, everyUnit ? 120000 : 30000);
            say ("    quiet (peak " + juce::String (first, 6) + "); 2 s later: peak " + juce::String (state.peak.load(), 6) + ", playing "
                 + juce::String (engine.transport.playing.load() ? 1 : 0) + ", position " + juce::String (positionBefore, 1) + " -> "
                 + juce::String (engine.transport.positionTicks.load(), 1) + " ticks, non-finite effect blocks "
                 + juce::String ((juce::int64) (RackRenderer::nonFiniteEffectBlocks() - nonFiniteBefore)));
            if (state.peak.load() < 0.01f)
                fail (what + ": the song went silent (peak " + juce::String (state.peak.load(), 6) + ")");
        }
        if (pluginCrashCount() != crashesBefore)
            fail (what + ": a hosted plugin crashed");
        // the plugins were asked for once per rate, never one inside another's creation (a rebuild nested in a rebuild)
        const auto rateNow = device->getCurrentSampleRate();
        const auto expected = std::abs (rateNow - builtRate) > 0.5 ? askedPlugins + hostedInstruments + hostedEffects : 0;
        builtRate = rateNow;
        if (creations.total != expected)
            fail (what + ": the rack asked for " + juce::String (creations.total) + " plugins, expected " + juce::String (expected));
        if (creations.deepest > 1)
            fail (what + ": a plugin was created inside another plugin's creation, " + juce::String (creations.deepest)
                  + " deep (a rack rebuild nested in a rebuild)");
        creations.total = creations.deepest = 0;
        ++done;
    };
    auto choose = [&] (const std::function<void (juce::AudioDeviceManager::AudioDeviceSetup&)>& change) {
        // (Settings › Audio: AudioPage::apply)
        auto setup = devices.getAudioDeviceSetup();
        change (setup);
        return devices.setAudioDeviceSetup (setup, true);
    };

    creations.total = creations.deepest = 0; // (the project's own creation)
    engine.play();
    check ("start", true);

    juce::Random random (134);
    juce::StringArray everyDevice;
    for (const auto& s : standIns)
        everyDevice.add (s.name);
    for (int k = 0; k < switches; ++k)
    {
        const auto& spec = standIns[(std::size_t) (k < (int) std::size (standIns) ? (k + 1) % (int) std::size (standIns)
                                                                                 : random.nextInt ((int) std::size (standIns)))];
        const juce::String name (spec.name);
        // the headphones are plugged in while the song plays: the list is refreshed, then they are chosen
        if (! type->getDeviceNames (false).contains (name))
        {
            type->setPlugged (name, true);
            engine.timerCallback();
        }
        // now and then stopped (a project that is only open), edited, or mid-way through a rack rebuild
        const auto mode = k % 5;
        if (mode == 3)
            engine.stop();
        if (mode == 4)
            engine.editSong ([] (Song& s) { s.bpm = s.bpm > 150.0 ? 120.0 : s.bpm + 7.0; }, false);
        if (const auto error = choose ([&name] (auto& s) { s.outputDeviceName = name; }); error.isNotEmpty())
            fail ("switch to " + name + ": " + error);
        if (mode == 3)
        {
            settle (0.05, 5000);
            engine.play();
        }
        check ("switch " + juce::String (k + 1) + " to " + name, true);

        // the same device at its other rate / buffer (the Sample rate and Buffer boxes)
        if (k % 3 == 1)
        {
            if (const auto error = choose ([&spec] (auto& s) { s.sampleRate = spec.rate * 2.0; }); error.isNotEmpty())
                fail ("rate of " + name + ": " + error);
            check ("  rate x2", true);
        }
        if (k % 3 == 2)
        {
            if (const auto error = choose ([&spec] (auto& s) { s.bufferSize = spec.buffer * 2; }); error.isNotEmpty())
                fail ("buffer of " + name + ": " + error);
            check ("  buffer x2", true);
        }
        // the device in use is unplugged: JUCE reopens what is left (the default one)
        if (k % 4 == 3 && type->getDeviceNames (false).size() > 1)
        {
            type->setPlugged (name, false);
            check ("  " + name + " unplugged", true);
        }
        // a device that will not open (in use by another program): the error is reported, nothing plays, and the
        // next choice works again
        if (k % 7 == 5)
        {
            const auto other = juce::String (standIns[(std::size_t) ((k + 3) % (int) std::size (standIns))].name);
            if (! type->getDeviceNames (false).contains (other))
                type->setPlugged (other, true);
            if (other != (devices.getCurrentAudioDevice() != nullptr ? devices.getCurrentAudioDevice()->getName() : juce::String()))
            {
                state.refuses = other;
                const auto error = choose ([&other] (auto& s) { s.outputDeviceName = other; });
                state.refuses = {};
                for (int i = 0; i < 5; ++i)
                    engine.timerCallback();
                say ("  " + other + " refuses to open: \"" + error + "\", device " + (devices.getCurrentAudioDevice() != nullptr ? "open" : "closed"));
                if (error.isEmpty())
                    fail ("a device that refuses to open reported no error");
                if (const auto again = choose ([] (auto& s) { s.outputDeviceName = standIns[0].name; }); again.isNotEmpty())
                    fail ("back to " + juce::String (standIns[0].name) + ": " + again);
                check ("  back to " + juce::String (standIns[0].name), true);
            }
        }
    }

    engine.stop();
    devices.closeAudioDevice();
    engine.rackDisposer.flush();
    return failures.isEmpty() ? "OK (" + juce::String (done) + " device changes)" : "ERROR " + failures;
}
// Round 190rp (0.1.32 Q4, decision O-4 (a)): the device in use is unplugged while recording, while playing and while
// stopped (AudioEngine::watchAudioDevice). A recording stops with the transport and the notice says so; the device is
// opened again when it is back, unless another one was chosen meanwhile; with no device left, it reopens as well.
juce::String AudioEngine::deviceLostSelfTest()
{
    auto& state = standInState();
    {
        const juce::ScopedLock sl (state.lock);
        state.plugged = { "Speakers", "Interface" };
        state.refuses = {};
    }
    state.reset();
    AudioEngine engine (false);
    auto typeOwner = std::make_unique<StandInType>();
    auto* type = typeOwner.get();
    auto& devices = engine.deviceManager;
    engine.player.setProcessor (&engine.graph);
    devices.addAudioDeviceType (std::move (typeOwner));
    if (const auto error = devices.initialise (0, 2, nullptr, true); error.isNotEmpty())
        return "ERROR open: " + error;
    devices.addAudioCallback (&engine);
    auto song = Song::makeDefault();
    engine.setSong (std::move (song));

    juce::StringArray lost, back;
    bool stoppedRecording = false;
    engine.onAudioDeviceLost = [&] (const juce::String& d, bool rec, const juce::String&) {
        lost.add (d);
        stoppedRecording = rec;
    };
    engine.onAudioDeviceBack = [&] (const juce::String& d) { back.add (d); };
    auto name = [&devices] { return devices.getCurrentAudioDevice() != nullptr ? devices.getCurrentAudioDevice()->getName() : juce::String ("none"); };
    // the message loop's part: the engine's timer (30 times a second) for up to `ms`, until `done`
    auto run = [&engine] (int ms, const std::function<bool()>& done) {
        const auto start = juce::Time::getMillisecondCounter();
        while (juce::Time::getMillisecondCounter() - start < (juce::uint32) ms)
        {
            engine.timerCallback();
            engine.rackDisposer.flush();
            if (done && done())
                return true;
            juce::Thread::sleep (5);
#if JUCE_LINUX || JUCE_WINDOWS
            // (round 192e: the messages too, as the app's loop would: a real-time export's job waits on the message thread)
            for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#endif
        }
        return done == nullptr;
    };
    auto choose = [&devices] (const juce::String& out) {
        auto setup = devices.getAudioDeviceSetup();
        setup.outputDeviceName = out;
        return devices.setAudioDeviceSetup (setup, true);
    };
    juce::StringArray problems;
    auto expect = [&problems] (bool ok, const juce::String& what) {
        if (! ok)
            problems.add (what);
    };

    // 1. recording on the interface; it is unplugged: the recording and the transport stop, the notice names it
    expect (choose ("Interface").isEmpty(), "Interface did not open");
    run (700, {});
    engine.play();
    engine.setRecording (true);
    run (700, {});
    type->setPlugged ("Interface", false);
    expect (run (3000, [&] { return ! lost.isEmpty(); }), "the loss while recording was not seen (device " + name() + ")");
    expect (lost.size() == 1 && lost[0] == "Interface" && stoppedRecording, "lost: " + lost.joinIntoString (",") + (stoppedRecording ? " (recording stopped)" : ""));
    expect (! engine.isRecording() && ! engine.transport.playing.load(), "still recording / playing after the loss");
    // ... plugged in again: opened again with its settings
    type->setPlugged ("Interface", true);
    expect (run (6000, [&] { return ! back.isEmpty(); }) && name() == "Interface", "not reopened (device " + name() + ", back: " + back.joinIntoString (",") + ")");

    // 2. playing only: the transport goes on (on the device JUCE opened instead), the notice says nothing was stopped;
    // another device chosen while the interface is away stays when it comes back
    lost.clear();
    back.clear();
    engine.play();
    run (700, {});
    type->setPlugged ("Interface", false);
    expect (run (3000, [&] { return ! lost.isEmpty(); }) && ! stoppedRecording, "the loss while playing: " + lost.joinIntoString (","));
    expect (engine.transport.playing.load(), "playback stopped by a loss without recording");
    expect (choose ("Speakers").isEmpty(), "Speakers did not open");
    run (700, {});
    type->setPlugged ("Monitor", true);
    expect (choose ("Monitor").isEmpty(), "Monitor did not open");
    run (700, {});
    type->setPlugged ("Interface", true);
    run (3500, {});
    expect (back.isEmpty() && name() == "Monitor", "the chosen device was replaced (device " + name() + ")");
    engine.stop();

    // 3. stopped, and no device left at all: nothing open, then the interface again when it is back
    lost.clear();
    back.clear();
    expect (choose ("Interface").isEmpty(), "Interface did not open (3)");
    run (700, {});
    type->setPlugged ("Speakers", false);
    type->setPlugged ("Monitor", false);
    run (700, {});
    type->setPlugged ("Interface", false);
    expect (run (3000, [&] { return ! lost.isEmpty(); }) && ! stoppedRecording && name() == "none", "the loss with no device left: " + lost.joinIntoString (",") + ", device " + name());
    type->setPlugged ("Interface", true);
    expect (run (6000, [&] { return ! back.isEmpty(); }) && name() == "Interface", "not reopened with no device left (device " + name() + ")");

    // 4. (round 192e, issue #493) the device stops by itself while it is still listed (Windows Audio after its service
    // restarted): it is opened again, once; one that keeps stopping is closed after its third stop within a minute, with
    // a word, and nothing more is opened by itself (0.1.35.1: it stayed closed, silent, with no word)
    juce::StringArray restless;
    engine.onAudioDeviceRestless = [&] (const juce::String& d) { restless.add (d); };
    lost.clear();
    back.clear();
    type->setPlugged ("Speakers", true);
    expect (choose ("Interface").isEmpty(), "Interface did not open (4)");
    run (700, {});
    engine.play();
    run (500, {});
    state.stopsItself = "Interface";
    expect (run (4000, [&] { return ! back.isEmpty(); }) && name() == "Interface", "stopped by itself, not opened again (device " + name()
                                                                                  + ", lost: " + lost.joinIntoString (",") + ", back: " + back.joinIntoString (",") + ")");
    const auto startsBefore = engine.deviceStarts.load();
    expect (run (15000, [&] { return ! restless.isEmpty(); }), "a device that keeps stopping by itself was opened again and again (back " + juce::String (back.size())
                                                                + " times, " + juce::String (engine.deviceStarts.load() - startsBefore) + " starts)");
    expect (back.size() <= 3 && engine.deviceStarts.load() - startsBefore <= 3, "too many reopens: back " + juce::String (back.size()) + " times, "
                                                                                + juce::String (engine.deviceStarts.load() - startsBefore) + " starts");
    const auto startsRestless = engine.deviceStarts.load();
    run (5000, {});
    expect (engine.deviceStarts.load() == startsRestless && name() == "none", "after it gave up: " + juce::String (engine.deviceStarts.load() - startsRestless)
                                                                                 + " more starts, device " + name());
    state.stopsItself = {};
    expect (choose ("Interface").isEmpty(), "Interface did not open by hand after it gave up");
    run (1500, {});
    expect (name() == "Interface" && devices.getCurrentAudioDevice() != nullptr && devices.getCurrentAudioDevice()->isOpen(), "not open after it was chosen again");
    engine.stop();

    // 5. (round 192e) unplugged while playing with Speakers left: the notice names the device playing in its place
    juce::String playingOn;
    engine.onAudioDeviceLost = [&] (const juce::String& d, bool, const juce::String& instead) {
        lost.add (d);
        playingOn = instead;
    };
    lost.clear();
    back.clear();
    engine.play();
    run (500, {});
    type->setPlugged ("Interface", false);
    expect (run (3000, [&] { return ! lost.isEmpty(); }) && playingOn == "Speakers", "the notice did not name the device playing instead: \"" + playingOn + "\"");
    type->setPlugged ("Interface", true);
    expect (run (6000, [&] { return ! back.isEmpty(); }) && name() == "Interface", "not back on Interface (device " + name() + ")");

    // 7. (round 192e) the device stops by itself and leaves the list at once (a Windows Audio endpoint hidden: the device
    // closes, then the list changes and JUCE opens the default): LYNX plays on the default, says so, and goes back to
    // the chosen device when it is listed again (before: the default was taken for the user's choice and kept)
    lost.clear();
    back.clear();
    playingOn = {};
    restless.clear();
    engine.play();
    run (500, {});
    state.stopsItself = "Interface";
    run (300, {});
    type->setPlugged ("Interface", false);
    state.stopsItself = {};
    expect (run (4000, [&] { return name() == "Speakers" && playingOn == "Speakers"; }), "after a stop by itself and the unplug: device " + name() + ", playing on \""
                                                                                         + playingOn + "\", lost: " + lost.joinIntoString (","));
    type->setPlugged ("Interface", true);
    expect (run (6000, [&] { return ! back.isEmpty() && name() == "Interface"; }), "not back on Interface after a stop by itself (device " + name() + ", back: "
                                                                                + back.joinIntoString (",") + ")");
    expect (restless.isEmpty(), "taken for a restless device");
    engine.stop();

#if JUCE_LINUX || JUCE_WINDOWS // (no message pump in the self-test on macOS: the export's job waits on the message thread)
    // 8. (round 192e, 192d's reading) a device that is not reopened is no restless one: (a) the chosen device stops by
    // itself and will not open again, LYNX gives up after its 10 tries; (b) a device chosen by hand stops by itself
    // before LYNX saw it play. Neither is a loop of LYNX's own: no "restless" (before: every tick with a closed device
    // counted, and after 1.5 s it was called restless and closed)
    {
        restless.clear();
        lost.clear();
        back.clear();
        engine.deviceClosedAt = {}; // (the stops of the rows before count toward a minute too)
        expect (choose ("Interface").isEmpty(), "Interface did not open (8)");
        run (700, {});
        state.refuses = "Interface";
        state.stopsItself = "Interface";
        run (24000, {}); // (10 tries, 2 s apart)
        expect (restless.isEmpty(), "(a) a device that would not open again was called restless after the reopen gave up");
        state.refuses = {};
        state.stopsItself = {};
        restless.clear();
        engine.deviceClosedAt = {};
        expect (choose ("Interface").isEmpty(), "Interface did not open (8b)");
        run (700, {});
        state.stopsItself = "Speakers";
        expect (choose ("Speakers").isEmpty(), "Speakers did not open (8b)");
        run (3000, {});
        expect (restless.isEmpty(), "(b) a device chosen by hand that stopped by itself at once was called restless");
        state.stopsItself = {};
        expect (choose ("Interface").isEmpty(), "Interface did not open after (8)");
        run (1500, {});
    }

    // 9. (round 192e, 192a's reading) a recording running when the device is closed as restless ends there: the third stop
    // by itself comes while it records (the loss's own branch, which stops a recording, is skipped for a restless device)
    {
        restless.clear();
        lost.clear();
        back.clear();
        engine.deviceClosedAt = {}; // (the stops of the rows before count toward a minute too)
        state.paced = true;          // (200 blocks after each start: about 2.3 s, room to start the recording)
        expect (choose ("Interface").isEmpty(), "Interface did not open (9)");
        run (700, {});
        engine.play();
        run (300, {});
        state.stopsItself = "Interface";
        expect (run (20000, [&] { return back.size() >= 2 && restless.isEmpty(); }), "(9) not reopened twice: back " + juce::String (back.size())
                                                                                       + ", restless " + juce::String (restless.size()));
        // (a take: the armed insert 1 records what reaches it, silence too, with no input device: FL 2026's rule, round 190ub)
        const auto takesFolder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                     .getChildFile ("lynx-192e-devloss-takes-" + juce::String (juce::Time::currentTimeMillis()));
        takesFolder.createDirectory();
        engine.recordingSettings.format = takes::SampleFormat::float32;
        engine.setRecordingTarget (takesFolder, "devloss");
        auto options = engine.getRecordOptions();
        options.recordAudio = true;
        options.countInBars = 0;
        options.waitForInput = false;
        engine.setRecordOptions (options);
        engine.setInsertArmed (1, true);
        const auto channelsBefore = engine.getSong().channels.size();
        // (as round 190ub's recording: stopped, recording on, the files open, then Play)
        engine.stop();
        run (200, {});
        engine.setRecording (true);
        run (100, {});
        engine.startPlayback();
        run (600, {});
        expect (engine.isRecording() && engine.takeCount > 0, "(9) the recording did not start a take (" + engine.recordingError + ", "
                                                                + juce::String (engine.takeCount) + " takes)");
        expect (run (15000, [&] { return ! restless.isEmpty(); }), "(9) the device was not closed as restless");
        expect (! engine.isRecording() && ! engine.transport.playing.load(), "(9) still recording / playing after the device was closed as restless");
        // the take is kept: its clip's file is there, closed and readable, with what was recorded
        run (1500, {});
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        int takesFound = 0;
        const auto& after = engine.getSong();
        for (auto c = channelsBefore; c < after.channels.size(); ++c)
        {
            const juce::File take (lynx::utf8text::toJuce (after.channels[c].samplePath));
            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (take));
            expect (reader != nullptr && reader->lengthInSamples > 0, "(9) the take " + take.getFullPathName() + " is not readable"
                                                                        + (reader != nullptr ? " (" + juce::String (reader->lengthInSamples) + " frames)" : juce::String()));
            ++takesFound;
        }
        expect (takesFound > 0, "(9) no take was kept");
        engine.setInsertArmed (1, false);
        state.stopsItself = {};
        state.paced = false;
        engine.setRecording (false);
        engine.stop();
        expect (choose ("Interface").isEmpty(), "Interface did not open after (9)");
        run (1500, {});
    }

    // 10. (round 192e, coordinator's decision (c)) a device chosen by hand that stops by itself before the watch saw it play
    // is a lost device like any other: the same notice and the same bounded reopen (0.1.35.1 and before: silent, no word)
    {
        restless.clear();
        lost.clear();
        back.clear();
        engine.deviceClosedAt = {};
        expect (choose ("Interface").isEmpty(), "Interface did not open (10)");
        run (700, {});
        state.stopsItself = "Speakers";
        expect (choose ("Speakers").isEmpty(), "Speakers did not open (10)");
        expect (run (3000, [&] { return lost.contains ("Speakers"); }), "(10) a device chosen by hand that stopped at once: no word (lost: "
                                                                        + lost.joinIntoString (",") + ")");
        state.stopsItself = {};
        expect (run (6000, [&] { return back.contains ("Speakers") && name() == "Speakers"; }), "(10) not opened again (device " + name() + ", back: "
                                                                                              + back.joinIntoString (",") + ")");
        expect (restless.isEmpty(), "(10) called restless");
    }
    // 11. (round 192e, a guard for 10) a device still opening (a slow driver: open 2 s after its open() returned) is no lost
    // one: no notice while it opens, and it plays when it is open
    {
        restless.clear();
        lost.clear();
        expect (choose ("Interface").isEmpty(), "Interface did not open (11)");
        run (700, {});
        state.opensLate = "Speakers";
        expect (choose ("Speakers").isEmpty(), "Speakers did not open (11)");
        run (1500, {});
        expect (lost.isEmpty(), "(11) a device still opening was taken for lost: " + lost.joinIntoString (","));
        expect (run (3000, [&] { return devices.getCurrentAudioDevice() != nullptr && devices.getCurrentAudioDevice()->isOpen(); }) && lost.isEmpty(),
                "(11) the slow device did not open, or was taken for lost: " + lost.joinIntoString (","));
        state.opensLate = {};
        expect (choose ("Interface").isEmpty(), "Interface did not open after (11)");
        run (1500, {});
    }

    // 11b. (round 192e, coordinator) the real start-up path: AudioEngine::openAudioDevice with the saved device behind
    // DeviceGuard (deviceguard::wrap), its open taking 3 s: no notice of a lost device then, and it plays (the open waits on
    // the message thread, so the watch starts after it; this row keeps it so)
    {
        const auto file = PluginHost::settingsFolder().getChildFile ("audio-device.xml");
        const auto had = file.existsAsFile();
        const auto keep = had ? file.loadFileAsString() : juce::String();
        file.replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<DEVICESETUP deviceType=\"Device change test\" audioOutputDeviceName=\"Speakers\" "
                              "audioDeviceRate=\"44100.0\" audioDeviceOutChans=\"11\"/>\n");
        {
            AudioEngine slow (true, -1, false, true); // (the app's start: the device opens when openAudioDevice() is called)
            slow.deviceManager.addAudioDeviceType (deviceguard::wrap (std::make_unique<StandInType>()));
            juce::StringArray slowLost;
            slow.onAudioDeviceLost = [&slowLost] (const juce::String& d, bool, const juce::String&) { slowLost.add (d); };
            state.opensSlowly = "Speakers";
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            slow.openAudioDevice();
            const auto took = juce::Time::getMillisecondCounterHiRes() - t0;
            state.opensSlowly = {};
            for (int i = 0; i < 120; ++i) // (3 s of the watch: twice a second)
            {
                slow.timerCallback();
                juce::Thread::sleep (25);
            }
            auto* d = slow.deviceManager.getCurrentAudioDevice();
            expect (d != nullptr && d->isOpen() && d->getName() == "Speakers" && slowLost.isEmpty(),
                    "(11b) the slow device at start (" + juce::String (took, 0) + " ms): device " + (d != nullptr ? d->getName() : juce::String ("none"))
                        + (d != nullptr && d->isOpen() ? " open" : " not open") + ", lost: " + slowLost.joinIntoString (","));
            slow.onAudioDeviceLost = nullptr;
            slow.deviceManager.closeAudioDevice();
        }
        if (had)
            file.replaceWithText (keep);
        else
            file.deleteFile();
    }

    // 6. (round 192e, issue #493, asked by 192a / 192b) the device is unplugged during a real-time export: the export ends
    // within seconds with a word and leaves no file (0.1.35.1: it waited for frames that never came)
    {
        engine.stop();
        run (500, {});
        engine.editSong ([] (Song& s) {
            s.mode = PlayMode::song;
            Clip c;
            c.pattern = 0;
            c.length = 64 * ppq; // (32 s at 120 BPM, played in real time)
            s.playlist.edit().push_back (c);
        });
        run (300, {});
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-192e-device-export.wav");
        file.deleteFile();
        state.paced = true;
        exportopts::Options o;
        auto job = std::make_unique<ExportJob> (engine, o, file);
        std::atomic<bool> done { false };
        juce::String error;
        auto ok = true;
        std::thread worker ([&] { ok = job->run ({}, error); done = true; });
        // (the device keeps real time here: unpaced, the stand-in played the whole song before the unplug came, 192a)
        run (5000, [&] { return engine.isBouncing() && engine.transport.playing.load(); });
        run (500, {});
        const auto runningAtUnplug = ! done.load();
        expect (runningAtUnplug, "the export was over before the unplug: nothing tried");
        type->setPlugged (name(), false);
        const auto ended = run (8000, [&] { return done.load(); });
        if (! ended)
        {
            engine.stop(); // (so the old code's wait ends: its "Playback was stopped" answer, too late)
            run (5000, [&] { return done.load(); });
        }
        worker.join();
        expect (ended, "a real-time export with its device unplugged did not end within 8 s");
        expect (! ok && error.contains ("audio device"), "the export's answer: " + juce::String (ok ? "ok" : "failed") + " \"" + error + "\"");
        expect (! file.existsAsFile(), "a file was left: " + file.getFullPathName() + " (" + juce::String (file.getSize()) + " bytes)");
        file.deleteFile();
        state.paced = false;
        type->setPlugged ("Interface", true);
        run (4000, {});
    }
#endif

    engine.onAudioDeviceLost = nullptr;
    engine.onAudioDeviceBack = nullptr;
    engine.onAudioDeviceRestless = nullptr;
    engine.stop();
    devices.closeAudioDevice();
    engine.rackDisposer.flush();
    return problems.isEmpty() ? juce::String ("OK (4 losses, 3 reopened, 1 kept the chosen device, a restless device closed after "
                                              + juce::String (back.size()) + " reopens)")
                              : "ERROR " + problems.joinIntoString ("; ");
}
} // namespace lynx
