// Round 191m (issue #468, audio2000: "Intense noises occur at random actions"; the steps of the thread's last comment):
// ALSA on PipeWire, the default input being the monitor of the output; a new Voice / audio track starts armed, and an
// armed insert hears its input (FL's "When armed"). Playing the instrument on the on-screen keyboard then made "a kind of
// feedback loop of the sound made by the instrument" that stopped only when the track was disarmed.
//
// The check runs that through the live engine (AudioEngine's device callback, the renderer, the main window's timer step)
// on a stand-in device whose input is its own output 1536 samples later (the monitor of the output, one round trip late):
//  1. the input loop guard off (the LYNX extra): the chord keeps going round: still loud more than a second after it ended
//     (the report reproduced);
//  2. the guard on: it trips within the first second, no insert hears the input any more, the output is silent once the
//     chord has ended, the notice's "Hear the input again" lets the input be heard (and the loop trips it again);
//  3. a device restart hears the input again.
// --round191mtest and --selftest "round191m" (src/Round191mCheck.inc).

#include "engine/AudioEngine.h"
#include "core/LoopGuard.h"

namespace lynx
{
namespace
{
struct LoopDevice final : juce::AudioIODevice
{
    LoopDevice() : juce::AudioIODevice ("Loop test device", "Loop guard test") {}
    ~LoopDevice() override { close(); }

    static constexpr double rate = 48000.0;
    static constexpr int block = 256;
    static constexpr int roundTrip = 1536; // samples from the output back to the input

    juce::StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }
    juce::StringArray getInputChannelNames() override { return { "Monitor of Out 1", "Monitor of Out 2" }; }
    juce::Array<double> getAvailableSampleRates() override { return { rate }; }
    juce::Array<int> getAvailableBufferSizes() override { return { block }; }
    int getDefaultBufferSize() override { return block; }
    juce::String open (const juce::BigInteger& ins, const juce::BigInteger& outs, double, int) override
    {
        outsNow = outs;
        outsNow.setRange (2, juce::jmax (0, outsNow.getHighestBit() - 1), false);
        insNow = ins;
        insNow.setRange (2, juce::jmax (0, insNow.getHighestBit() - 1), false);
        output.setSize (2, block);
        input.setSize (2, block);
        history.assign (2, std::vector<float> ((std::size_t) roundTrip, 0.0f));
        opened = true;
        return {};
    }
    void close() override
    {
        stop();
        opened = false;
    }
    bool isOpen() override { return opened; }
    void start (juce::AudioIODeviceCallback* cb) override
    {
        if (! opened || cb == nullptr)
            return;
        cb->audioDeviceAboutToStart (this);
        callback = cb;
    }
    void stop() override
    {
        if (auto* old = std::exchange (callback, nullptr))
            old->audioDeviceStopped();
    }
    bool isPlaying() override { return callback != nullptr; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return block; }
    double getCurrentSampleRate() override { return rate; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return outsNow; }
    juce::BigInteger getActiveInputChannels() const override { return insNow; }
    int getOutputLatencyInSamples() override { return block; }
    int getInputLatencyInSamples() override { return block; }

    // One block, on the caller's thread: the input is what went out `roundTrip` samples ago. Returns the block's output RMS
    // (left).
    double step()
    {
        if (callback == nullptr)
            return 0.0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
                input.setSample (c, i, history[(std::size_t) c][(std::size_t) ((at + i) % roundTrip)]);
        output.clear();
        const float* in[2] = { input.getReadPointer (0), input.getReadPointer (1) };
        callback->audioDeviceIOCallbackWithContext (in, 2, output.getArrayOfWritePointers(), 2, block, {});
        double sum = 0.0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
            {
                const auto v = output.getSample (c, i);
                history[(std::size_t) c][(std::size_t) ((at + i) % roundTrip)] = v;
                if (c == 0)
                    sum += (double) v * v;
            }
        at += block;
        return std::sqrt (sum / block);
    }

    juce::BigInteger outsNow, insNow;
    juce::AudioBuffer<float> output, input;
    std::vector<std::vector<float>> history;
    std::int64_t at = 0;
    juce::AudioIODeviceCallback* callback = nullptr;
    bool opened = false;
};

struct LoopType final : juce::AudioIODeviceType
{
    LoopType() : juce::AudioIODeviceType ("Loop guard test") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool) const override { return juce::StringArray ("Loop test device"); }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool) const override { return d != nullptr ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
    {
        return out == "Loop test device" ? new LoopDevice() : nullptr;
    }
};

// insert 1 "Keys" (LYNX's synth, what the on-screen keyboard plays), insert 2 "Voice" (a new Voice / audio track: input 1
// mono, When armed)
Song loopSong()
{
    Song s;
    s.bpm = 120.0;
    s.mixer = Song::defaultMixer (4);
    s.mixer[0].effects.clear();
    ChannelDef keys;
    keys.instrument = InstrumentKind::synth;
    keys.name = "Keys";
    keys.mixerTrack = 1;
    s.channels.push_back (keys);
    s.mixer[1].name = "Keys";
    s.mixer[2].name = "Voice";
    s.mixer[2].inputChannel = 0;
    s.mixer[2].inputStereo = false;
    s.mixer[2].monitor = InputMonitor::whenArmed;
    return s;
}
} // namespace

juce::String AudioEngine::loopGuard191mSelfTest (const std::function<void (const juce::String&)>& log)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    juce::StringArray errors;
    auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        say ((ok ? "ok   " : "FAIL ") + what + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
        if (! ok)
            errors.add (what + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
    };
    const auto guardWas = loopguard::enabled().load();
    struct Restore
    {
        bool on;
        ~Restore() { loopguard::enabled().store (on); }
    } restore { guardWas };

    struct Run
    {
        double tailRms = 0.0, peak = 0.0, trippedAt = -1.0;
        bool heldAfter = false, heardAgain = false, trippedAgain = false, restartHeard = false;
        juce::String error;
        loopguard::Verdict verdict;
    };
    auto run = [&] (bool guard) {
        Run r;
        loopguard::enabled().store (guard);
        AudioEngine live (false);
        live.player.setProcessor (&live.graph);
        live.deviceManager.addAudioDeviceType (std::make_unique<LoopType>());
        if (const auto e = live.deviceManager.initialise (2, 2, nullptr, true); e.isNotEmpty())
        {
            r.error = "open the stand-in device: " + e;
            return r;
        }
        live.deviceManager.addAudioCallback (&live);
        auto* device = dynamic_cast<LoopDevice*> (live.deviceManager.getCurrentAudioDevice());
        if (device == nullptr)
        {
            r.error = "no stand-in device";
            return r;
        }
        live.setSong (loopSong());
        for (int i = 0; i < 20; ++i) // (the rack is built and published by the engine's timer)
        {
            live.timerCallback();
            juce::Thread::sleep (5);
        }
        live.setInsertArmed (2, true); // (SimpleWorkflow::add arms a new Voice / audio track)
        const int blocksPerTick = (int) (LoopDevice::rate / 10.0) / LoopDevice::block; // (the main window's ~10 Hz step)
        const auto blocks = (int) (3.0 * LoopDevice::rate) / LoopDevice::block;
        double tail = 0.0;
        int tailBlocks = 0;
        for (int b = 0; b < blocks; ++b)
        {
            const auto seconds = (double) b * LoopDevice::block / LoopDevice::rate;
            if (b == 0)
                for (const auto key : { 60, 64, 67 })
                    live.sendGuiNote (0, key, 0.8f, true);
            if (b == (int) (0.3 * LoopDevice::rate) / LoopDevice::block)
                for (const auto key : { 60, 64, 67 })
                    live.sendGuiNote (0, key, 0.8f, false);
            const auto rms = device->step();
            r.peak = juce::jmax (r.peak, rms);
            if (seconds >= 2.0)
            {
                tail += rms * rms;
                ++tailBlocks;
            }
            if (b % blocksPerTick == blocksPerTick - 1)
            {
                live.timerCallback();
                if (live.loopGuardTick (true) && r.trippedAt < 0.0)
                    r.trippedAt = seconds;
            }
        }
        r.tailRms = std::sqrt (tail / juce::jmax (1, tailBlocks));
        r.heldAfter = live.loopGuardHeld() && live.liveInput.monitorHeld.load();
        r.verdict = live.loopGuardVerdict();
        if (guard)
        {
            // the notice's button: heard again; a chord brings the loop back and the guard trips again
            live.resumeInputMonitoring();
            r.heardAgain = ! live.loopGuardHeld() && ! live.liveInput.monitorHeld.load();
            for (const auto key : { 62, 65 })
                live.sendGuiNote (0, key, 0.8f, true);
            for (int b = 0; b < (int) (2.0 * LoopDevice::rate) / LoopDevice::block && ! r.trippedAgain; ++b)
            {
                if (b == (int) (0.3 * LoopDevice::rate) / LoopDevice::block)
                    for (const auto key : { 62, 65 })
                        live.sendGuiNote (0, key, 0.8f, false);
                device->step();
                if (b % blocksPerTick == blocksPerTick - 1)
                {
                    live.timerCallback();
                    r.trippedAgain = live.loopGuardTick (true);
                }
            }
            // a device restart: the input is heard again
            auto* handler = device->callback; // (the device manager's)
            device->stop();
            device->start (handler);
            r.restartHeard = ! live.loopGuardHeld() && ! live.liveInput.monitorHeld.load();
        }
        live.deviceManager.removeAudioCallback (&live);
        live.deviceManager.closeAudioDevice();
        return r;
    };

    const auto open = run (false);
    if (open.error.isNotEmpty())
        return "ERROR " + open.error;
    check ("guard off: the chord sounds", open.peak > 0.01, juce::String (open.peak, 4));
    check ("guard off: reproduced, the chord keeps going round 1.7 s after it ended", open.tailRms > 0.003, juce::String (open.tailRms, 5));
    check ("guard off: never held", ! open.heldAfter && open.trippedAt < 0.0);

    const auto guarded = run (true);
    if (guarded.error.isNotEmpty())
        return "ERROR " + guarded.error;
    check ("guard on: the chord sounds", guarded.peak > 0.01, juce::String (guarded.peak, 4));
    check ("guard on: tripped within the first second", guarded.trippedAt > 0.0 && guarded.trippedAt < 1.0, juce::String (guarded.trippedAt, 2) + " s");
    check ("guard on: the lag is the round trip", std::abs (guarded.verdict.lag * 4 - LoopDevice::roundTrip) <= 8,
           juce::String (guarded.verdict.lag) + " (decimated), partial " + juce::String (guarded.verdict.partial, 3) + ", plain " + juce::String (guarded.verdict.plain, 3));
    check ("guard on: no insert hears the input any more", guarded.heldAfter);
    check ("guard on: silence once the chord ended", guarded.tailRms < 1.0e-5, juce::String (guarded.tailRms, 7));
    check ("guard on: Hear the input again lets it be heard", guarded.heardAgain);
    check ("guard on: ... and the loop trips it again", guarded.trippedAgain);
    check ("guard on: a device restart hears the input again", guarded.restartHeard);
    return errors.isEmpty() ? juce::String ("OK") : "ERROR " + errors.joinIntoString ("; ");
}
} // namespace lynx
