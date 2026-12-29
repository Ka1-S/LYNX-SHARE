// Round 190gh (B7, community complaint #9: "exports differ: stems out of sync, group FX dropped, render ≠ playback"):
// export parity through the real export path (ExportJob), as --selftest "export_parity" and --exportparitytest.
//
// The project: three sample channels (decaying sines and a click train written here, so every render is the same),
// inserts 1 and 2 sending to a bus (insert 3, with a delay), insert 2 with LYNX's Limiter (72 samples of look-ahead, so
// the delay compensation works; below its ceiling it only delays), insert 4 with an EQ and an automated fader. No
// Master effects: the parts add up to the mix. The checks:
//  1. the export (offline, blocks of 512) against playback: the live engine on a stand-in audio device whose callbacks
//     come in blocks of 441, its Master recorded by the real-time bounce's tap: the same samples, below −90 dBFS;
//  2. "One per mixer insert" and "One per channel" stems as the Export window makes them: every file as long as the
//     mix, the inserts on the Master (and the channels) adding up to the mix (so each starts at 0, the PDC trimmed as
//     in the mix), the bus's stem with its delay (group FX), and an insert fed only by a Fruity Send (an extra output)
//     exported with its sound;
//  3. the PDC trim: on, the mix starts where the project starts; off, the file starts with the 72 samples of latency.
// Round 190hn: the playback check again with the start (startRealtimeBounce's seek and play) landing inside a device
// callback, right after that callback took the position requests (AudioEngine::afterPositionRequests): the start must
// still play from its position in the first block, not one block late (the macOS release self-test of 0.1.29 found the
// real-time export one block late: "best lag 441"). (round 192a: the block is held open from the start's own
// seek on, AudioEngine::beforeBounceStarts; what comes before that waits for the callback.)

#include "core/LiveDeadline.h"
#include "core/Braid.h"
#include "core/EdisonFx.h"
#include "core/FmSynth.h"
#include "core/LynxBanks.h"
#include "core/NativeEngines.h"
#include "core/WavetableSynth.h"
#include "engine/AudioEngine.h"
#include "engine/SafeText.h"

#include "engine/ChannelRackProcessor.h"
#include "engine/Exporter.h"
#include "engine/PluginHost.h"
#include "engine/PluginSandbox.h"
#include "engine/ProjectFile.h"
#include "engine/SessionPack.h"
#include "ui/ExportDialog.h" // (round 190jx: Render to audio and Freeze, as the menus run them)

#include <cstdlib>
#include <thread>

#if JUCE_LINUX || JUCE_WINDOWS
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }
#endif

namespace lynx
{
namespace
{
// a stand-in audio device: callbacks of `block` samples from its own thread, about four times faster than real time
struct ParityDevice final : juce::AudioIODevice, private juce::Thread
{
    ParityDevice() : juce::AudioIODevice ("Parity device", "Export parity test"), juce::Thread ("parity device") {}
    ~ParityDevice() override { close(); }

    static constexpr double rate = 48000.0;
    static inline int block = 441; // (the test sets it before opening)
    // (round 190jb) called on the device thread before each callback while it runs: the callbacks so far
    static inline std::function<void (int)> beforeBlock;
    // (round 192a) and after each callback: what it played (the same rules: set before the device runs)
    static inline std::function<void (const juce::AudioBuffer<float>&)> afterBlock;

    juce::StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return { rate }; }
    juce::Array<int> getAvailableBufferSizes() override { return { block }; }
    int getDefaultBufferSize() override { return block; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger& outs, double, int) override
    {
        close();
        outsNow = outs;
        outsNow.setRange (2, juce::jmax (0, outsNow.getHighestBit() - 1), false);
        data.setSize (2, block);
        opened = true;
        startThread();
        return {};
    }
    void close() override
    {
        stop();
        stopThread (10000);
        opened = false;
    }
    bool isOpen() override { return opened; }
    void start (juce::AudioIODeviceCallback* cb) override
    {
        if (! opened || cb == nullptr)
            return;
        cb->audioDeviceAboutToStart (this);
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
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return block; }
    double getCurrentSampleRate() override { return rate; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return outsNow; }
    juce::BigInteger getActiveInputChannels() const override { return {}; }
    int getOutputLatencyInSamples() override { return block; }
    int getInputLatencyInSamples() override { return 0; }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            {
                const juce::ScopedLock sl (callbackLock);
                if (callback != nullptr)
                {
                    if (beforeBlock)
                        beforeBlock (blocks);
                    ++blocks;
                    callback->audioDeviceIOCallbackWithContext (nullptr, 0, data.getArrayOfWritePointers(), data.getNumChannels(), block, {});
                    if (afterBlock)
                        afterBlock (data);
                }
            }
            juce::Thread::sleep (2); // (a block is 9.2 ms: ~4× real time, well within the bounce tap's 5 s)
        }
    }

    juce::BigInteger outsNow;
    int blocks = 0;
    juce::AudioBuffer<float> data;
    juce::CriticalSection callbackLock;
    juce::AudioIODeviceCallback* callback = nullptr;
    bool opened = false;
};

struct ParityType final : juce::AudioIODeviceType
{
    ParityType() : juce::AudioIODeviceType ("Export parity test") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool input) const override { return input ? juce::StringArray() : juce::StringArray ("Parity device"); }
    int getDefaultDeviceIndex (bool input) const override { return input ? -1 : 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool input) const override { return d != nullptr && ! input ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
    {
        return out == "Parity device" ? new ParityDevice() : nullptr;
    }
};

bool writeSample (const juce::File& file, int kind)
{
    // kind 3 (round 190jz, issue #194): a steady 440 Hz tone of 2 s for the faded audio clip
    juce::AudioBuffer<float> b (1, kind == 3 ? 96000 : 24000);
    const double f = kind == 0 ? 220.0 : kind == 1 ? 331.0 : kind == 3 ? 440.0 : 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / 48000.0;
        b.setSample (0, i, kind == 3 ? (float) (0.2 * std::sin (2.0 * juce::MathConstants<double>::pi * f * t))
                           : f > 0.0 ? (float) (0.3 * std::sin (2.0 * juce::MathConstants<double>::pi * f * t) * std::exp (-3.0 * t))
                                     : (i % 2400 < 24 ? 0.25f : 0.0f));
    }
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (file.createOutputStream().release(), 48000.0, 1, 32, {}, 0));
    return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

Song paritySong (const juce::File& folder)
{
    Song s;
    s.mixer = Song::defaultMixer (5);
    s.mixer[0].effects.clear();
    for (int c = 0; c < 3; ++c)
    {
        ChannelDef ch;
        ch.instrument = InstrumentKind::sampler;
        ch.samplePath = folder.getChildFile (juce::String ("parity-") + juce::String (c) + ".wav").getFullPathName().toStdString();
        ch.name = c == 0 ? "Low" : c == 1 ? "High" : "Clicks";
        ch.volume = 0.8f;
        ch.mixerTrack = c == 0 ? 1 : c == 1 ? 2 : 4;
        s.channels.push_back (ch);
    }
    for (int t : { 1, 2 })
    {
        s.mixer[(std::size_t) t].toMaster = false;
        s.mixer[(std::size_t) t].sends.push_back ({ 3, 1.0f });
    }
    s.mixer[2].effects.push_back (makeEffectSlot (EffectKind::limiter)); // (latency, linear below its ceiling)
    s.mixer[3].name = "Bus";
    s.mixer[3].effects.push_back (makeEffectSlot (EffectKind::delay));
    s.mixer[4].effects.push_back (makeEffectSlot (EffectKind::eq));
    auto& p = s.patterns.emplace_back();
    for (int k = 0; k < 8; ++k)
        for (int c = 0; c < 3; ++c)
            p.notes.push_back ({ (std::int64_t) k * ppq / 2 + c * 37, ppq / 3, c, 60 + (k % 3) * 2, 0.7f + 0.03f * (float) k });
    p.sortNotes();
    Automation a;
    a.name = "Insert 4 volume";
    a.target = { AutomationTargetKind::mixerVolume, 4, 0, 0 };
    a.points = { { 0, 0.2f, 0.0f }, { 8 * ppq, 1.0f, 0.0f } };
    s.automations.push_back (a);
    Clip clip;
    clip.length = 8 * ppq;
    s.playlist.push_back (clip);
    // round 190jz (issue #194): an audio clip with both fades, each with its tension (FL's S curve bent, round 180d), on
    // insert 4: the Playlist's fade handles must sound the same in the export and in playback
    {
        ChannelDef audio;
        audio.instrument = InstrumentKind::audioClip;
        audio.samplePath = folder.getChildFile ("parity-3.wav").getFullPathName().toStdString();
        audio.name = "Faded clip";
        audio.mixerTrack = 4;
        s.channels.push_back (audio);
        Clip faded;
        faded.kind = ClipKind::audio;
        faded.channel = (int) s.channels.size() - 1;
        faded.track = 2;
        faded.start = 2 * ppq;
        faded.length = 4 * ppq;
        faded.fadeIn = ppq;
        faded.fadeInTension = 25.0f;
        faded.fadeOut = ppq + ppq / 2;
        faded.fadeOutTension = -40.0f;
        s.playlist.push_back (faded);
    }
    Clip lane;
    lane.kind = ClipKind::automation;
    lane.automation = 0;
    lane.track = 1;
    lane.length = 8 * ppq;
    s.playlist.push_back (lane);
    s.mode = PlayMode::song;
    return s;
}

struct Audio
{
    std::vector<float> l, r;
    juce::String error;
};

Audio readWav (const juce::File& file)
{
    Audio a;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
    if (reader == nullptr)
    {
        a.error = "can't read " + file.getFileName();
        return a;
    }
    juce::AudioBuffer<float> b ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&b, 0, b.getNumSamples(), 0, true, true);
    a.l.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    a.r.assign (b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0), b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0) + b.getNumSamples());
    return a;
}

float maxDiff (const Audio& a, const Audio& b, std::size_t n)
{
    float d = 0.0f;
    for (std::size_t i = 0; i < n && i < a.l.size() && i < b.l.size(); ++i)
        d = juce::jmax (d, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]));
    return d;
}

int firstSound (const Audio& a, float level = 1.0e-4f)
{
    for (std::size_t i = 0; i < a.l.size(); ++i)
        if (std::abs (a.l[i]) > level || std::abs (a.r[i]) > level)
            return (int) i;
    return -1;
}

juce::String db (float v) { return juce::String (juce::Decibels::gainToDecibels (v, -200.0f), 1) + " dBFS"; }

// the UI's start inside a device callback (round 190hn): the audio thread waits here, after its position requests, until
// the test thread has started playback
struct StartRace
{
    juce::WaitableEvent entered, go;
    std::atomic<bool> armed { false };
    static void hook (void* p)
    {
        auto* race = static_cast<StartRace*> (p);
        if (race->armed.exchange (false))
        {
            race->entered.signal();
            race->go.wait (5000);
        }
    }
};

// Round 192a: the UI does something exactly inside one block of the device callback. The device thread stops at `point`
// (AudioEngine::insideBlock) of the first playing block at or past `from` ticks that holds tick `tick` of the song folded to
// `length` ticks (`tick` < 0: any block), until the test thread has done it.
struct BlockMeeting
{
    explicit BlockMeeting (const Transport& t) : transport (t) {}
    const Transport& transport;
    double from = 0.0, tick = -1.0, length = 1.0;
    int holdMs = 0; // > 0: the block goes on by itself after this time (the UI may wait for its end)
    juce::WaitableEvent entered, go;
    std::atomic<int> point { 0 }; // 0: not armed

    static void hook (void* p, int where)
    {
        auto& m = *static_cast<BlockMeeting*> (p);
        if (m.point.load() != where || ! m.transport.playing.load())
            return;
        const auto at = m.transport.positionTicks.load();
        const auto folded = std::fmod (at, m.length);
        if (at < m.from || (m.tick >= 0.0 && (m.tick < folded || m.tick >= folded + ParityDevice::block * m.transport.ticksPerSample())))
            return;
        m.point = 0;
        m.entered.signal();
        if (m.holdMs > 0)
            juce::Thread::sleep (m.holdMs);
        else
            m.go.wait (10000);
    }
};

// Round 192a: what a Link session with other peers does to a start (AbletonLink::beginBlock): at the first block that
// plays, playback waits (`linkWaiting`, not `playing`) for `blocks` device blocks. At AudioEngine::afterPositionRequests.
struct ForcedLinkWait
{
    Transport& transport;
    int blocks = 40, left = -1;
    std::atomic<bool> waited { false };

    static void hook (void* p)
    {
        auto& w = *static_cast<ForcedLinkWait*> (p);
        if (w.left < 0 && w.transport.playing.load())
        {
            w.left = w.blocks;
            w.transport.playing = false;
            w.transport.linkWaiting = true;
            w.waited = true;
        }
        else if (w.left > 0 && --w.left == 0)
        {
            w.transport.linkWaiting = false;
            w.transport.playing = true;
        }
    }
};

// the loudest sample the stand-in device played since the last reset
struct PlayedPeak
{
    std::atomic<float> peak { 0.0f };
    // the next blocks alone (`left` of them, counted down), and what a plugin was told in the first one (round 192e)
    std::atomic<int> left { 0 };
    std::atomic<float> next { 0.0f };
    std::atomic<double> toldTick { -1.0 }, toldBpm { 0.0 };
    void listen()
    {
        ParityDevice::afterBlock = [this] (const juce::AudioBuffer<float>& b) {
            const auto p = b.getMagnitude (0, b.getNumSamples());
            if (const auto n = left.load(); n > 0)
            {
                if (toldTick.load() < 0.0)
                {
                    toldBpm = hostTimeline().bpm.load();
                    toldTick = hostTimeline().tick.load();
                }
                next = juce::jmax (next.load(), p);
                left = n - 1;
            }
            if (p > peak.load())
                peak = p;
        };
    }
};

exportopts::Options parityOptions()
{
    exportopts::Options o;
    o.format = exportopts::Format::wav;
    o.wavBits = 32; // float: no dither, no rounding
    o.sampleRate = ParityDevice::rate;
    o.tail = exportopts::TailMode::leave;
    o.hqAllPlugins = false;        // (the playback quality, as the real-time bounce)
    o.disableMaxPolyphony = false; // (as the real-time bounce)
    o.pluginWarmUp = false;
    return o;
}
} // namespace

// Round 192a. A device block reads several values the UI changes one after another: whether the song plays, whether it plays
// on past its end. A stop between two of these reads made the block play a piece of the song's start: 0.1.35's release CI
// found it as an echo of -28 dBFS in the next recording of the live export test. Here the order is forced each time.
juce::StringArray AudioEngine::insideBlockChecks (Song song, const juce::File& folder, const std::function<void (const juce::String&)>& say)
{
    juce::StringArray errors;
    ParityDevice::block = 441;
    const auto length = (double) song.songLength();
    const auto second = (double) ppq / 2; // (the second notes: what the past-the-end position folds back to)
    constexpr float silent = 1.0e-3f;

    // an engine on the stand-in device with `s`, its rack built. `prepare` runs before Play; `run` gets the engine and the meeting
    const auto with = [&] (const Song& s, const juce::String& what, const std::function<void (AudioEngine&, BlockMeeting&, PlayedPeak&)>& run) {
        PlayedPeak played;
        ParityDevice::beforeBlock = nullptr;
        played.listen();
        {
            AudioEngine live (false);
            live.player.setProcessor (&live.graph);
            live.deviceManager.addAudioDeviceType (std::make_unique<ParityType>());
            BlockMeeting meeting (live.transport);
            live.insideBlockContext = &meeting;
            live.insideBlock.store (&BlockMeeting::hook, std::memory_order_release);
            if (const auto e = live.deviceManager.initialise (0, 2, nullptr, true); e.isNotEmpty())
                errors.add (what + ": open the stand-in device: " + e);
            else
            {
                live.deviceManager.addAudioCallback (&live);
                live.setSong (s);
                for (int i = 0; i < 20; ++i)
                {
                    live.timerCallback();
                    juce::Thread::sleep (10);
                }
                run (live, meeting, played);
                meeting.point = 0;
                meeting.go.signal();
                live.stop();
                live.deviceManager.removeAudioCallback (&live);
                live.deviceManager.closeAudioDevice();
            }
        }
        ParityDevice::afterBlock = nullptr;
    };
    // the engine's timer runs until the meeting (`ticking`: false = the test plays the timer's part)
    const auto meet = [&] (AudioEngine& live, BlockMeeting& m, int point, const juce::String& what, bool ticking = true) {
        m.point = point;
        const auto since = juce::Time::getMillisecondCounter();
        std::vector<float> l, r;
        while (! m.entered.wait (ticking ? 10 : 50))
        {
            if (juce::Time::getMillisecondCounter() - since > 30000)
            {
                errors.add (what + ": the block to meet in did not come");
                return false;
            }
            if (ticking)
                live.timerCallback();
            if (live.bouncing) // (the tap's ring holds 5 s)
                live.pullRealtimeBounce (l, r);
        }
        return true;
    };
    const auto checkSilent = [&] (const juce::String& what, float peak) {
        say (what + ": the loudest sample after it " + db (peak));
        if (peak >= silent)
            errors.add (what + ": a piece of the song's start was played (" + db (peak) + ")");
    };

    // a) and b): a real-time export ends, played on past the song's end, its echoes long over. The stop comes between the callback's
    // two reads (any block: it went back to tick 0) and between the callback's and the rack's (the block the second notes fold into)
    for (const auto point : { 1, 2 })
    {
        const auto what = juce::String ("a real-time export that ends inside a block, ") + (point == 1 ? "between the callback's reads" : "between the callback's read and the rack's");
        with (song, what, [&] (AudioEngine& live, BlockMeeting& m, PlayedPeak& played) {
            m.from = 2.0 * length;
            m.length = length;
            m.tick = point == 1 ? -1.0 : second;
            if (const auto e = live.startRealtimeBounce (0.0); e.isNotEmpty())
            {
                errors.add (what + ": " + e);
                return;
            }
            if (! meet (live, m, point, what))
                return;
            const auto loud = played.peak.exchange (0.0f);
            live.finishRealtimeBounce();
            m.go.signal();
            juce::Thread::sleep (150); // (some 60 blocks: the piece itself and its first echo)
            if (loud < 0.05f)
                errors.add (what + ": the song itself was not heard before (" + db (loud) + "): the check can't tell");
            checkSilent (what, played.peak.load());
        });
    }

    // c) a real-time export starts while the song plays, inside a block: the recording holds nothing of that block. (the frames
    // recorded are those the position moved: the echoes of what played before do not matter here)
    {
        const juce::String what = "a real-time export that starts inside a playing block";
        with (song, what, [&] (AudioEngine& live, BlockMeeting& m, PlayedPeak&) {
            m.from = (double) ppq;
            m.holdMs = 100;
            live.play();
            if (! meet (live, m, 2, what))
                return;
            const auto started = live.startRealtimeBounce (0.0);
            if (started.isNotEmpty())
            {
                errors.add (what + ": " + started);
                return;
            }
            juce::Thread::sleep (200);
            live.stop();
            juce::Thread::sleep (50); // (the block in progress ends: recorded and moved on, both)
            std::vector<float> l, r;
            live.pullRealtimeBounce (l, r);
            const auto moved = (int) std::lround (live.transport.positionTicks.load() / live.transport.ticksPerSample());
            live.finishRealtimeBounce();
            say (what + ": " + juce::String ((int) l.size()) + " frames recorded, the song moved on by " + juce::String (moved));
            if (moved < ParityDevice::block)
                errors.add (what + ": the song did not play");
            if (std::abs ((int) l.size() - moved) > 1)
                errors.add (what + ": the recording is " + juce::String ((int) l.size() - moved) + " frames off (a block of what played before)");
        });
    }

    // d) and when that block does not end in time: no recording, and the export says so; it works again once the device is back
    {
        const juce::String what = "a real-time export with a device block that does not end";
        with (song, what, [&] (AudioEngine& live, BlockMeeting& m, PlayedPeak&) {
            m.from = (double) ppq;
            live.play();
            if (! meet (live, m, 2, what))
                return;
            const auto started = live.startRealtimeBounce (0.0);
            const auto open = live.meters.bounceTap.getSource() != AudioCapture::off;
            say (what + ": " + (started.isEmpty() ? juce::String ("started") : "\"" + started + "\""));
            if (started.isEmpty() || open || live.bouncing)
                errors.add (what + ": it started all the same");
            if (started.isEmpty())
                live.finishRealtimeBounce();
            m.go.signal();
            juce::Thread::sleep (50);
            if (const auto e = live.startRealtimeBounce (0.0); e.isNotEmpty())
                errors.add (what + ": not once the block had ended either (" + e + ")");
            else
                live.finishRealtimeBounce();
        });
    }

    // e) a take of an insert's own sound (Mixer › Record: Post EQ), played on past the song's end; the user switches a loop region
    // on inside a block: the take holds nothing of the song's start for that block
    {
        const juce::String what = "a loop region switched on inside a block of an insert's take";
        const auto recorded = folder.getChildFile ("Inside");
        auto armed = song;
        armed.mixer[1].recordSource = RecordSource::postEq;
        auto end = 0;
        with (armed, what, [&] (AudioEngine& live, BlockMeeting& m, PlayedPeak&) {
            m.from = 2.0 * length;
            m.length = length;
            m.tick = second;
            live.recordingSettings.format = takes::SampleFormat::float32;
            live.recordingNotice = {};
            live.setRecordingTarget (recorded, "inside");
            live.setInsertArmed (1, true);
            auto o = live.getRecordOptions();
            o.recordAudio = true;
            o.loopRecord = true;
            o.countInBars = o.preRollBars = o.postRollBars = 0;
            o.waitForInput = false;
            o.punchLoopRegion = false;
            live.setRecordOptions (o);
            live.setRecording (true);
            live.timerCallback(); // (the file opens before Play)
            live.startPlayback();
            if (! meet (live, m, 2, what))
                return;
            end = (int) live.takeFrames.load(); // (this block's last frame in the file: insert 1 has no effect, so nothing is dropped)
            live.editSong ([] (Song& s) {
                s.loopStart = 0;
                s.loopEnd = ppq;
                s.loopOff = false;
            });
            if (live.liveInput.linearSong.load())
                errors.add (what + ": the song still plays on past its end: the check can't tell");
            m.go.signal();
            for (int i = 0; i < 10; ++i)
            {
                live.timerCallback();
                juce::Thread::sleep (10);
            }
            live.stop();
            for (int i = 0; i < 10; ++i)
            {
                live.timerCallback();
                juce::Thread::sleep (10);
            }
            live.setRecording (false);
            live.timerCallback();
        });
        if (end > 0)
        {
            const auto files = recorded.findChildFiles (juce::File::findFiles, false, "*.wav");
            const auto take = files.size() == 1 ? readWav (files[0]) : Audio {};
            if (files.size() != 1 || (int) take.l.size() < end + ParityDevice::block)
                errors.add (what + ": no take to look at (" + juce::String (files.size()) + " files, " + juce::String ((int) take.l.size()) + " frames)");
            else
            {
                const auto peak = [&take] (int from, int to) {
                    float p = 0.0f;
                    for (auto i = from; i < to; ++i)
                        p = juce::jmax (p, std::abs (take.l[(std::size_t) i]), std::abs (take.r[(std::size_t) i]));
                    return p;
                };
                if (peak (0, 20000) < 0.05f)
                    errors.add (what + ": the insert's sound is not in the take: the check can't tell");
                checkSilent (what, peak (end - ParityDevice::block, end));
            }
        }
    }

    // f) Pattern mode, a note take with Loop record off plays the pattern once and on past its end (LiveInput::patternOrigin); its
    // end inside a block does not play a piece of the pattern again
    {
        const juce::String what = "a Pattern mode take that ends inside a block";
        auto pattern = song;
        pattern.mode = PlayMode::pattern;
        with (pattern, what, [&] (AudioEngine& live, BlockMeeting& m, PlayedPeak& played) {
            m.length = (double) std::as_const (live.song).activePattern().effectiveLength (live.song.meter());
            m.from = 4.0 * m.length;
            m.tick = second;
            live.liveInput.patternOrigin.store (0.0); // (no timer below: it would take it back, as no take runs)
            live.play();
            if (! meet (live, m, 2, what, false))
                return;
            const auto loud = played.peak.exchange (0.0f);
            live.stop();
            live.liveInput.patternOrigin.store (-1.0);
            m.go.signal();
            juce::Thread::sleep (150);
            if (loud < 0.05f)
                errors.add (what + ": the pattern itself was not heard before (" + db (loud) + "): the check can't tell");
            checkSilent (what, played.peak.load());
        });
    }
    // Round 192e: the Piano roll's time selection is part of the same reading (LiveInput::PlayFlags::patternRange). It is four
    // patterns long, and is taken away inside the block of the last one that would hold the pattern's only notes again: that
    // block still plays past the pattern's end. (Read again by the rack, a pass is one pattern long.) The three places that need
    // the range show one by one: the notes, the position plugins are told, and the pattern's events (its tempo). The block
    // after it goes back to the start; the notes come a quarter of a second later
    {
        const juce::String what = "a time selection taken away inside a block of Pattern mode";
        auto pattern = song;
        pattern.mode = PlayMode::pattern;
        auto& p = pattern.activePattern();
        std::erase_if (p.notes.edit(), [second] (const Note& n) { return (double) n.start < second || (double) n.start > second + 100.0; });
        const auto one = (double) std::as_const (pattern).activePattern().effectiveLength (pattern.meter());
        p.lengthTicks = (std::int64_t) one;
        PatternEvents tempo;
        tempo.target.kind = AutomationTargetKind::tempo;
        const auto before = valueFromTempo (120.0), after = valueFromTempo (122.0);
        pattern.bpm = 120.0;
        tempo.events = { { 0, before }, { (std::int64_t) (one * 0.75), after } };
        p.events.push_back (tempo);
        with (pattern, what, [&] (AudioEngine& live, BlockMeeting& m, PlayedPeak& played) {
            live.setPatternRange ({ 0, 4 * (std::int64_t) one });
            m.length = 4.0 * one;
            m.tick = 3.0 * one + second;
            live.play();
            if (! meet (live, m, 2, what))
                return;
            const auto loud = played.peak.load();
            live.setPatternRange ({});
            played.left = 8;
            m.go.signal();
            for (int i = 0; i < 400 && played.left.load() > 0; ++i)
                juce::Thread::sleep (5);
            if (loud < 0.05f || played.left.load() > 0)
                errors.add (what + ": the pattern itself was not heard before (" + db (loud) + "): the check can't tell");
            checkSilent (what, played.next.load());
            const auto tick = played.toldTick.load(), bpm = played.toldBpm.load();
            say (what + ": plugins were told tick " + juce::String (tick, 1) + " and " + juce::String (bpm, 2) + " BPM");
            if (std::abs (tick - m.tick) > 60.0)
                errors.add (what + ": plugins were told tick " + juce::String (tick, 1) + ", not " + juce::String (m.tick, 1));
            if (std::abs (bpm - tempoFromValue (after)) > 0.5)
                errors.add (what + ": the pattern's events went back to its start (" + juce::String (bpm, 2) + " BPM)");
        });
    }
    // g) a real-time export right after a playback whose echoes and released notes still sound: the same file as from silence
    {
        const juce::String what = "a real-time export while the sound from before still rings";
        auto ringing = song;
        for (auto& s : ringing.mixer[3].effects) // (the bus's delay: long and loud)
            if (s.kind == EffectKind::delay)
                s.params[1] = 0.95f, s.params[2] = 0.8f;
        ChannelDef string; // (a native voice that goes on after its note's end; it plays only behind the frames compared)
        string.instrument = InstrumentKind::plucked;
        string.name = "String";
        string.mixerTrack = 3;
        ringing.channels.push_back (string);
        ringing.patterns[0].notes.push_back ({ 4 * ppq, 4 * ppq, (int) ringing.channels.size() - 1, 45, 1.0f });
        ringing.patterns[0].sortNotes();
        const auto record = [&] (bool after) {
            Audio a;
            with (ringing, what, [&] (AudioEngine& live, BlockMeeting& m, PlayedPeak&) {
                if (after)
                {
                    m.from = 5.0 * ppq;
                    live.seek (3.0 * ppq);
                    live.play();
                    if (! meet (live, m, 2, what))
                        return;
                    m.go.signal();
                    if (live.voicesSounding() == 0)
                        errors.add (what + ": no voice sounds before it: the check can't tell");
                }
                if (const auto e = live.startRealtimeBounce (0.0); e.isNotEmpty())
                {
                    errors.add (what + ": " + e);
                    return;
                }
                const auto wanted = (std::size_t) (live.bounceLatency() + 2.0 * ppq / live.transport.ticksPerSample());
                const auto since = juce::Time::getMillisecondCounter();
                while (a.l.size() < wanted && juce::Time::getMillisecondCounter() - since < 20000)
                {
                    juce::Thread::sleep (20);
                    live.pullRealtimeBounce (a.l, a.r);
                }
                live.finishRealtimeBounce();
                if (a.l.size() < wanted)
                    errors.add (what + ": " + juce::String ((int) a.l.size()) + " frames recorded of " + juce::String ((int) wanted));
                a.l.resize (wanted);
                a.r.resize (wanted);
            });
            return a;
        };
        const auto clean = record (false), after = record (true);
        auto d = 0.0f, loud = 0.0f;
        for (std::size_t i = 0; i < juce::jmin (clean.l.size(), after.l.size()); ++i)
        {
            d = juce::jmax (d, std::abs (clean.l[i] - after.l[i]), std::abs (clean.r[i] - after.r[i]));
            loud = juce::jmax (loud, std::abs (clean.l[i]));
        }
        say (what + ": against one from silence " + db (d));
        if (clean.l.empty() || clean.l.size() != after.l.size() || loud < 0.05f)
            errors.add (what + ": nothing to compare");
        else if (d >= 3.16e-5f)
            errors.add (what + ": the file holds what rang before it (" + db (d) + ")");
    }

    // g2) every one of LYNX's own instruments at once, in the middle of a note, some with releases far longer than the time limit
    // (and Drumaxx, which has no note off at all): silence comes within the limit, nothing sounds later, and an Edison that
    // records beside them keeps its take and goes on
    {
        const juce::String what = "silence from all of LYNX's own instruments";
        auto all = song;
        all.channels.clear();
        all.patterns[0].notes.clear();
        all.playlist.erase (all.playlist.begin() + 1, all.playlist.end()); // (the pattern's clip stays)
        all.automations.clear();
        all.mixer[3].effects.clear(); // (the bus's echoes are case g)
        auto edison = makeEffectSlot (EffectKind::edison);
        edison.params[edisonfx::recordMode] = edisonfx::modeValue (edisonfx::Mode::now);
        all.mixer[0].effects.push_back (edison);
        juce::StringArray names;
        for (int k = 0; k <= (int) InstrumentKind::lynxModel; ++k)
        {
            const auto kind = (InstrumentKind) k;
            if (kind == InstrumentKind::plugin || kind == InstrumentKind::patcher || kind == InstrumentKind::layer || kind == InstrumentKind::videoplayer)
                continue;
            ChannelDef c;
            if (auto made = banks::defaultChannel (kind, {}))
                c = *made;
            c.instrument = kind;
            if (kind == InstrumentKind::sampler || kind == InstrumentKind::audioClip || kind == InstrumentKind::granulizer || kind == InstrumentKind::wavetraveller
                || kind == InstrumentKind::fruityslicer || kind == InstrumentKind::slicex)
                c.samplePath = folder.getChildFile ("parity-0.wav").getFullPathName().toStdString();
            c.volume = 0.3f;
            c.mixerTrack = 0;
            c.sampler.release = 4.0f;
            c.synth.release = 60.0f;
            constexpr double minute = 60000.0; // (ms; an engine takes what its own knob reaches)
            if (kind == InstrumentKind::tetra)
            {
                c.modelParams.assign (fm::defaults().begin(), fm::defaults().end());
                for (int o = 0; o < fm::opCount; ++o)
                    c.modelParams[(std::size_t) (fm::opBase (o) + fm::op::envBase + fm::env::release)] = (float) minute;
            }
            if (kind == InstrumentKind::helix)
            {
                c.modelParams.assign (wt::defaults().begin(), wt::defaults().end());
                c.modelParams[(std::size_t) (wt::envBase (0) + wt::env::release)] = (float) minute;
            }
            if (kind == InstrumentKind::braid)
            {
                c.modelParams.assign (braid::defaults().begin(), braid::defaults().end());
                for (int e : { 0, 1 })
                    c.modelParams[(std::size_t) (braid::engineBase (e) + braid::eng::ampRelease)] = (float) minute;
            }
            names.add (c.name.empty() ? "kind " + juce::String (k) : juce::String (c.name));
            all.patterns[0].notes.push_back ({ 0, 8 * ppq, (int) all.channels.size(), 60, 0.8f });
            all.channels.push_back (c);
        }
        all.patterns[0].sortNotes();
        with (all, what, [&] (AudioEngine& live, BlockMeeting& m, PlayedPeak& played) {
            const auto recorder = std::dynamic_pointer_cast<edisonfx::Processor> (live.getEffect (0, 0));
            if (recorder == nullptr)
            {
                errors.add (what + ": no Edison on the Master");
                return;
            }
            recorder->setRecording (true);
            m.from = (double) ppq;
            live.play();
            if (! meet (live, m, 2, what))
                return;
            const auto loud = played.peak.exchange (0.0f);
            std::vector<std::shared_ptr<Instrument>> before;
            for (int c = 0; c < names.size(); ++c)
                before.push_back (live.getChannelInstrument (c));
            m.go.signal();
            live.stop();
            const auto start = juce::Time::getMillisecondCounterHiRes();
            const auto silence = live.startFromSilence (start + 3000.0);
            const auto took = juce::Time::getMillisecondCounterHiRes() - start;
            juce::Thread::sleep (50); // (the block in progress and the clean one are out)
            played.peak = 0.0f;
            juce::Thread::sleep (700);
            juce::StringArray replaced;
            for (int c = 0; c < names.size(); ++c)
                if (live.getChannelInstrument (c) != before[(std::size_t) c])
                    replaced.add (names[c]);
            std::vector<float> l, r;
            std::vector<std::int64_t> jumps;
            const auto kept = recorder->drain (l, r, jumps, 0);
            say (what + ": " + juce::String (names.size()) + " instruments, " + db (loud) + " before, " + db (played.peak.load()) + " after, " + juce::String (took, 0)
                 + " ms; started anew: " + (replaced.isEmpty() ? juce::String ("none") : replaced.joinIntoString (", ")));
            if (loud < 0.05f)
                errors.add (what + ": they were not heard before");
            if (! silence)
                errors.add (what + ": not within the time limit");
            if (played.peak.load() >= 1.0e-5f)
                errors.add (what + ": something still sounds (" + db (played.peak.load()) + ")");
            // Edison: the same one, still recording, with everything since Record in its take (the song played for a beat, then 0.7 s; half of that, for a slow machine)
            const auto least = (int) (ppq / live.transport.ticksPerSample() + 0.35 * ParityDevice::rate);
            if (live.getEffect (0, 0) != std::shared_ptr<Effect> (recorder) || ! recorder->isRecording() || kept < least || recorder->droppedFrames() > 0)
                errors.add (what + ": Edison's take was touched (" + juce::String (kept) + " frames, at least " + juce::String (least) + " expected)");
            recorder->setRecording (false);
        });
    }

    // h) Ableton Link with another app in the session: the start waits for the session's phase; that is no stop. The wait
    // forced (no network), and with LYNX_LINK_PEER=1 a real peer in this process (it needs the local network's multicast)
    for (const auto peerRun : { false, true })
    {
        if (peerRun && juce::SystemStats::getEnvironmentVariable ("LYNX_LINK_PEER", {}).isEmpty())
            continue;
        const juce::String what = peerRun ? "a real-time export in a Link session" : "a real-time export whose start waits for Link";
        with (song, what, [&] (AudioEngine& live, BlockMeeting&, PlayedPeak&) {
            ForcedLinkWait wait { live.transport };
            std::shared_ptr<void> peer;
            if (peerRun)
            {
                peer = AbletonLink::makeTestPeer (97.0);
                live.abletonLink.setEnabled (true, live.song.bpm);
                const auto since = juce::Time::getMillisecondCounter();
                while (live.abletonLink.peers() == 0 && juce::Time::getMillisecondCounter() - since < 10000)
                    juce::Thread::sleep (50);
                if (live.abletonLink.peers() == 0)
                    errors.add (what + ": no peer found on this network");
            }
            else
            {
                live.afterPositionRequestsContext = &wait;
                live.afterPositionRequests.store (&ForcedLinkWait::hook, std::memory_order_release);
            }
            const auto file = folder.getChildFile ("link.wav");
            ExportJob job (live, parityOptions(), file);
            juce::String error;
            auto patient = false; // (a late plugin is waited for while the file is made, and not after)
            const auto done = job.run ([&] (double) {
                if (live.transport.linkWaiting.load())
                    wait.waited = true;
                patient = patient || livedeadline::patient().load();
                return true;
            }, error);
            live.afterPositionRequests.store (nullptr, std::memory_order_release);
            live.stop();
            live.waitForBlockEnd (juce::Time::getMillisecondCounterHiRes() + 5000.0); // (the hook reads `wait`)
            live.abletonLink.setEnabled (false, live.song.bpm);
            say (what + ": " + (done ? juce::String ("exported") : "\"" + error + "\"") + (wait.waited ? ", the start waited" : ", no wait seen"));
            if (! patient || livedeadline::patient().load())
                errors.add (what + ": late plugins are " + (patient ? "still waited for after it" : "not waited for"));
            if (! done)
                errors.add (what + ": " + error);
            else if (readWav (file).l.empty())
                errors.add (what + ": no file");
            if (! wait.waited && ! peerRun) // (a real session's phase can come at once)
                errors.add (what + ": the start did not wait: the check can't tell");
        });
    }
    return errors;
}

// Round 192b: "exporting twice in real time gives the same file". One engine on the stand-in device, the song exported in real time
// five times one after the other, with pauses of different lengths and once with a piece of playback before it: every file is the
// first one, sample for sample. `everyUnit`: each of LYNX's own instruments and effects alone (minutes), else all of them at once.
// LYNX_EXPORTTWICE_PROJECT=<project.lynx>: that project alone (its start takes how long?).
juce::String AudioEngine::exportTwiceSelfTest (bool everyUnit, const std::function<void (const juce::String&)>& log)
{
    const auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("lynx-exporttwice-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    folder.createDirectory();
    const auto sample = folder.getChildFile ("parity-1.wav");
    if (! writeSample (sample, 1))
        return "ERROR can't write the test sample in " + folder.getFullPathName();
    ParityDevice::block = 441;
    juce::StringArray errors;
    int seen = 0, silent = 0;

    // (round 192b: the part of the rack rendered ahead is on only under load: these checks are done with it always on as well, else a fast computer says nothing)
    auto renderAhead = false;
    const auto check = [&] (const Song& song, const juce::String& name, bool whole = false) {
        const auto what = name + (renderAhead ? ", rendered ahead" : "");
        ParityDevice::beforeBlock = nullptr;
        ParityDevice::afterBlock = nullptr;
        AudioEngine live (false);
        live.player.setProcessor (&live.graph);
        live.deviceManager.addAudioDeviceType (std::make_unique<ParityType>());
        if (const auto e = live.deviceManager.initialise (0, 2, nullptr, true); e.isNotEmpty())
        {
            errors.add (what + ": open the stand-in device: " + e);
            return;
        }
        live.deviceManager.addAudioCallback (&live);
        live.setSong (song);
        live.rackProcessor->setRenderAheadAlways (renderAhead);
        juce::String how; // (each start: from where, with how many units made ahead, render ahead on or off)
        const auto wait = [&live] (int times) {
            for (int i = 0; i < times; ++i)
            {
                live.timerCallback();
                juce::Thread::sleep (10);
            }
        };
        wait (12);
        const auto timed = juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTTWICE_PROJECT", {}).isNotEmpty(); // (its starts are measured)
        auto tries = 0;
        const auto record = [&] (bool ahead = false, bool playing = false) {
            Audio a;
            live.noHelpersForTest = ! timed && ++tries % 2 == 0; // (every second start as when the system has no thread left for the resets: the same file)
            if (ahead) // (as with the Export window open for a while)
            {
                if (playing) // (pressed while the song plays: a second set beside the one that plays)
                    live.play();
                live.prepareBounceUnits();
                if (! live.finishBounceUnits (20000))
                    a.error = "the units were not made ahead";
            }
            how = (live.transport.playing.load() ? "started while the song played at beat " : "started from a stop at beat ") + juce::String (live.transport.positionTicks.load() / ppq, 2) + ", "
                  + juce::String (live.bounceUnitsForTest()) + " units made ahead" + (live.bounceRackHeldForTest() ? " (in the rack, held)" : "") + ", render ahead "
                  + (live.rackProcessor->renderAheadStats().engaged.load() ? "on" : "off");
            const auto start = juce::Time::getMillisecondCounterHiRes();
            if (const auto e = live.startRealtimeBounce (0.0); e.isNotEmpty())
            {
                a.error = e;
                return std::pair { a, 0.0 };
            }
            const auto took = juce::Time::getMillisecondCounterHiRes() - start;
            auto firstMs = 0.0; // (until the first sound is recorded: what a user waits for)
            const auto wanted = (std::size_t) (live.bounceLatency() + 2.5 * ppq / live.transport.ticksPerSample());
            const auto since = juce::Time::getMillisecondCounter();
            while (a.l.size() < wanted && juce::Time::getMillisecondCounter() - since < 20000)
            {
                juce::Thread::sleep (firstMs == 0.0 ? 1 : 5);
                live.pullRealtimeBounce (a.l, a.r);
                if (firstMs == 0.0 && ! a.l.empty())
                    firstMs = juce::Time::getMillisecondCounterHiRes() - start;
            }
            live.finishRealtimeBounce();
            if (a.l.size() < wanted)
                a.error = juce::String ((int) a.l.size()) + " frames recorded of " + juce::String ((int) wanted);
            a.l.resize (wanted);
            a.r.resize (wanted);
            const auto& steps = live.bounceStepsForTest;
            how << "; " << (int) live.resetsForTest[0] << " effects reset in " << juce::String (live.resetsForTest[1], 1) << " ms" << (live.noHelpersForTest ? " (no second thread)" : "");
            how << "; stopped after " << juce::String (steps[1], 1) << ", units " << juce::String (steps[2], 1) << ", rack " << juce::String (steps[3], 1) << ", event " << juce::String (steps[4], 1)
                << ", started " << juce::String (steps[5], 1) << " (" << juce::String (took, 1) << "), heard " << juce::String (firstMs, 1) << " ms";
            return std::pair { a, firstMs };
        };
        // the export itself, as the Export window runs it: in real time twice, and offline with the same settings. All three files are equally long;
        // the two real-time ones are the same, and against the offline one nothing is left above -90 dBFS (the same limit as in the export against playback)
        const auto exported = [&] (const char* name, bool inRealTime) {
            const auto file = folder.getChildFile (juce::String (name) + ".wav");
            juce::String error;
            auto ok = false;
            if (inRealTime)
            {
                ExportJob job (live, parityOptions(), file);
                ok = job.run ([&live] (double) { live.timerCallback(); return true; }, error);
            }
            else
            {
                ExportJob job (song, parityOptions(), file);
                ok = job.run ([] (double) { return true; }, error);
            }
            auto a = ok ? readWav (file) : Audio {};
            if (! ok && a.error.isEmpty())
                a.error = juce::String (name) + ": " + error;
            return a;
        };
        juce::String files;
        if (whole)
        {
            const auto once = exported ("once", true), again = exported ("again", true), offline = exported ("offline", false);
            files << once.error << again.error << offline.error;
            if (files.isEmpty())
            {
                const auto n = juce::jmin (once.l.size(), offline.l.size());
                files << "; the files: " << (int) once.l.size() << " and " << (int) again.l.size() << " frames in real time, " << (int) offline.l.size() << " offline, apart "
                      << db (maxDiff (once, again, juce::jmin (once.l.size(), again.l.size()))) << " and " << db (maxDiff (once, offline, n));
                // (the music, and all the tail there may be: a file that long was not ended by its silence)
                std::int64_t musicTicks = 0, loopTicks = 0;
                const auto played = exportopts::makeRenderSong (song, parityOptions(), 0, musicTicks, loopTicks);
                const auto longestFile = (played.secondsForTicks (musicTicks) + parityOptions().maxTailSeconds) * ParityDevice::rate - AudioEngine::renderBlockSize;
                if ((double) offline.l.size() >= longestFile)
                    errors.add (what + ": the tail reached its limit, so the check can't tell" + files);
                else if (once.l.empty() || once.l.size() != again.l.size() || once.l.size() != offline.l.size())
                    errors.add (what + ": the files are not equally long" + files);
                else if (maxDiff (once, again, n) > 0.0f || maxDiff (once, offline, n) >= 3.16e-5f)
                    errors.add (what + ": not the same sound" + files);
            }
            else
                errors.add (what + ": " + files);
        }
        const auto first = record().first;
        auto problem = first.error;
        auto loud = 0.0f, worst = 0.0f;
        for (std::size_t i = 0; i < first.l.size(); ++i)
            loud = juce::jmax (loud, std::abs (first.l[i]), std::abs (first.r[i]));
        // how long each unit takes to be made: one that takes long holds up the message thread while the Export window is open
        auto slowest = 0.0;
        {
            RackState::MadeAhead made;
            made.sampleRate = live.transport.sampleRate.load();
            made.bpm = song.bpm;
            const auto factories = live.rackFactories();
            const auto timed = [&] (const auto& unit) {
                const auto began = juce::Time::getMillisecondCounterHiRes();
                RackState::makeAhead (made, unit, factories);
                slowest = juce::jmax (slowest, juce::Time::getMillisecondCounterHiRes() - began);
            };
            for (const auto& c : std::as_const (live.song).channels)
                if (RackRenderer::renewable (c))
                    timed (c);
            for (const auto& t : std::as_const (live.song).mixer)
                for (const auto& e : t.effects)
                    if (RackRenderer::renewable (e))
                        timed (e);
        }
        juce::StringArray each, starts;
        for (int n = 1; n < 5 && problem.isEmpty(); ++n)
        {
            wait (n * 3 - 2);
            if (n == 3) // (as somebody who listens to it in between)
            {
                live.seek (0.75 * ppq);
                live.play();
                wait (9);
            }
            const auto [again, took] = record (n % 2 == 0, n == 4);
            starts.add (juce::String (took, 1) + (n == 4 ? " playing" : n % 2 == 0 ? " ahead" : ""));
            problem = again.error;
            const auto d = again.error.isNotEmpty() || again.l.size() != first.l.size() ? 1.0f : maxDiff (first, again, first.l.size());
            worst = juce::jmax (worst, d);
            each.add (d == 0.0f ? juce::String ("same") : db (d));
            if (d > 0.0f || renderAhead || juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTTWICE_PROJECT", {}).isNotEmpty())
            {
                std::size_t from = 0, wrong = 0, last = 0;
                for (std::size_t i = juce::jmin (first.l.size(), again.l.size()); i-- > 0;)
                    if (first.l[i] != again.l[i] || first.r[i] != again.r[i])
                    {
                        from = i;
                        last = juce::jmax (last, i);
                        ++wrong;
                    }
                say ("     " + what + ", again " + juce::String (n) + ": " + how + ": "
                     + (d == 0.0f ? juce::String ("the same")
                                  : db (d) + ", " + juce::String ((int) wrong) + " frames differ, from frame " + juce::String ((int) from) + " (" + juce::String ((double) from * 1000.0 / live.transport.sampleRate.load(), 1)
                                        + " ms) to " + juce::String ((int) last)));
            }
        }
        live.stop();
        live.deviceManager.removeAudioCallback (&live);
        live.deviceManager.closeAudioDevice();
        ++seen;
        silent += loud < 1.0e-4f ? 1 : 0;
        say ((problem.isNotEmpty() || worst > 0.0f ? "FAIL " : "ok   ") + what + ": the first " + db (loud) + ", the others " + each.joinIntoString (", ") + "; first sound after "
             + starts.joinIntoString (", ") + " ms; the slowest unit made in " + juce::String (slowest, 1) + " ms" + files + (problem.isNotEmpty() ? "; " + problem : juce::String()));
        if (problem.isNotEmpty())
            errors.add (what + ": " + problem);
        else if (worst > 0.0f)
            errors.add (what + ": another file (" + db (worst) + ")");
    };

    Song empty;
    empty.mixer = Song::defaultMixer (2);
    empty.mixer[0].effects.clear();
    empty.patterns.emplace_back();
    Clip clip;
    clip.length = 4 * ppq;
    empty.playlist.push_back (clip);
    empty.mode = PlayMode::song;
    const auto addChannel = [] (Song& s, ChannelDef c) {
        c.mixerTrack = 1;
        for (const int key : { 60, 36, 48 }) // (a drum kit's own keys too)
            s.patterns[0].notes.push_back ({ (key == 60 ? 0 : key == 36 ? 2 : 4) * ppq / 4, ppq / 2, (int) s.channels.size(), key, 0.8f });
        s.channels.push_back (c);
        s.patterns[0].sortNotes();
    };
    if (const auto own = juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTTWICE_PROJECT", {}); own.isNotEmpty())
    {
        juce::String loadError;
        const auto loaded = ProjectFile::load (juce::File (own), loadError);
        if (! loaded)
            return "ERROR " + own + ": " + loadError;
        for (const auto on : { false, true })
        {
            renderAhead = on;
            check (*loaded, juce::File (own).getFileName(), juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTTWICE_FILES", {}) == "1");
        }
        folder.deleteRecursively();
        return errors.isEmpty() ? juce::String ("OK (exported in real time again: the same file)") : "ERROR " + errors.joinIntoString ("; ");
    }
    // Stop, an edit that deletes a note and Play from the same place, all while the device is between two blocks (it is held there), up to three blocks before
    // that note: with the rack rendered ahead it is in those blocks already, and it must not sound. Without the edit it has to. With render ahead and without
    for (const auto on : { false, true })
        for (const auto edited : { false, true })
        {
            auto one = empty;
            for (int k = 0; k < 3; ++k) // (the first one is selected and so stays in the live part: the others are what is rendered ahead)
            {
                one.patterns[0].notes.push_back ({ 2 * ppq, ppq / 2, k, 60 + 4 * k, 0.8f });
                ChannelDef c;
                c.instrument = InstrumentKind::synth;
                c.mixerTrack = 1;
                one.channels.push_back (c);
            }
            std::atomic<int> gate { 0 }; // (1: the device is asked to hold still at that place, 2: it does, 3: it goes on)
            std::atomic<float> peak { 0.0f };
            std::atomic<const AudioEngine*> playing { nullptr };
            const auto what = juce::String ("Stop, ") + (edited ? "an edit and Play between two blocks: the deleted note does not sound" : "and Play between two blocks: the note sounds")
                              + (on ? ", rendered ahead" : "");
            const auto blockTicks = ParityDevice::block / ParityDevice::rate * one.bpm / 60.0 * (double) ppq;
            ParityDevice::beforeBlock = [&gate, &playing, blockTicks] (int) {
                const auto* e = playing.load();
                if (e == nullptr || gate.load() != 1 || e->transport.positionTicks.load() < 2.0 * ppq - 3.0 * blockTicks)
                    return;
                gate = 2;
                while (gate.load() != 3)
                    juce::Thread::sleep (1);
            };
            ParityDevice::afterBlock = [&peak] (const juce::AudioBuffer<float>& b) { peak = juce::jmax (peak.load(), b.getMagnitude (0, b.getNumSamples())); };
            {
                AudioEngine live (false);
                live.player.setProcessor (&live.graph);
                live.deviceManager.addAudioDeviceType (std::make_unique<ParityType>());
                if (const auto e = live.deviceManager.initialise (0, 2, nullptr, true); e.isNotEmpty())
                    return "ERROR open the stand-in device: " + e;
                live.deviceManager.addAudioCallback (&live);
                live.setSong (one);
                live.rackProcessor->setRenderAheadAlways (on);
                const auto wait = [&live] (int times) {
                    for (int i = 0; i < times; ++i)
                    {
                        live.timerCallback();
                        juce::Thread::sleep (10);
                    }
                };
                wait (12);
                playing = &live;
                gate = 1;
                live.play();
                for (int i = 0; i < 600 && gate.load() != 2; ++i)
                    wait (1);
                const auto held = gate.load() == 2;
                const auto quiet = peak.exchange (0.0f); // (nothing has played yet)
                const auto engaged = live.rackProcessor->renderAheadStats().engaged.load();
                const auto at = live.transport.positionTicks.load();
                live.stop();
                if (edited)
                    live.editSong ([] (Song& s) { s.patterns[0].notes.clear(); }, false);
                live.play();
                gate = 3;
                wait (30);
                const auto after = peak.load();
                playing = nullptr;
                const auto right = held && engaged == on && at < 2.0 * ppq && quiet < 1.0e-6f && (edited ? after < 1.0e-6f : after > 1.0e-3f);
                say ((right ? "ok   " : "FAIL ") + what + ": held " + juce::String ((2.0 * ppq - at) / blockTicks, 1) + " blocks before it, silent until then (" + db (quiet) + "), then " + db (after)
                     + (held ? "" : "; the device was not held") + (engaged == on ? "" : "; render ahead was " + juce::String (engaged ? "on" : "off")));
                if (! right)
                    errors.add (what);
                live.stop();
                live.deviceManager.removeAudioCallback (&live);
                live.deviceManager.closeAudioDevice();
            }
            ParityDevice::beforeBlock = nullptr;
            ParityDevice::afterBlock = nullptr;
        }
    // LYNX ends while the rack is held for a start (its Export window was open a moment before). What went wrong here, a flag written into the
    // rack that was gone, shows only under a memory checker: tests/round/exportheld192b.sh; LYNX_EXPORTTWICE_ONLY=held: nothing else
    {
        auto one = empty;
        ChannelDef c;
        c.instrument = InstrumentKind::synth;
        addChannel (one, c);
        auto held = false;
        {
            ParityDevice::beforeBlock = nullptr;
            ParityDevice::afterBlock = nullptr;
            AudioEngine live (false);
            live.player.setProcessor (&live.graph);
            live.deviceManager.addAudioDeviceType (std::make_unique<ParityType>());
            if (live.deviceManager.initialise (0, 2, nullptr, true).isEmpty())
            {
                live.deviceManager.addAudioCallback (&live);
                live.setSong (one);
                for (int i = 0; i < 60; ++i) // (silent for a while: only then the rack itself is held)
                {
                    live.timerCallback();
                    juce::Thread::sleep (10);
                }
                live.prepareBounceUnits();
                held = live.finishBounceUnits (20000) && live.bounceRackHeldForTest();
                live.dropBounceUnits();
            }
        }
        say ((held ? "ok   " : "FAIL ") + juce::String ("the engine goes while its rack is held for a start") + (held ? "" : ": it was not held"));
        if (! held)
            errors.add ("the rack was not held");
        if (juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTTWICE_ONLY", {}) == "held")
        {
            folder.deleteRecursively();
            return errors.isEmpty() ? juce::String ("OK (the engine goes while its rack is held)") : "ERROR " + errors.joinIntoString ("; ");
        }
    }
    ChannelDef sampler;
    sampler.instrument = InstrumentKind::sampler;
    sampler.samplePath = sample.getFullPathName().toStdString();
    sampler.name = "Sample";
    auto together = empty;
    addChannel (together, sampler);
    for (int k = 0; k <= (int) InstrumentKind::lynxModel; ++k)
    {
        const auto kind = (InstrumentKind) k;
        if (kind == InstrumentKind::plugin || kind == InstrumentKind::layer || kind == InstrumentKind::videoplayer || kind == InstrumentKind::midiOut)
            continue;
        ChannelDef c;
        if (auto made = banks::defaultChannel (kind, {}))
            c = *made;
        else if (auto native = natives::makeChannel (kind, flStudioAccess()))
            c = *native;
        c.instrument = kind;
        if (c.samplePath.empty()
            && (kind == InstrumentKind::sampler || kind == InstrumentKind::audioClip || kind == InstrumentKind::granulizer || kind == InstrumentKind::wavetraveller
                || kind == InstrumentKind::fruityslicer || kind == InstrumentKind::slicex))
            c.samplePath = sampler.samplePath;
        c.volume = 0.3f;
        if (everyUnit)
        {
            auto s = empty;
            addChannel (s, c);
            check (s, "instrument " + juce::String (k) + " " + utf8text::toJuce (c.name));
        }
        else
            addChannel (together, c);
    }
    for (int k = 0; k <= (int) lastEffectKind; ++k)
    {
        const auto kind = (EffectKind) k;
        if (kind == EffectKind::plugin || kind == EffectKind::parallel || kind == EffectKind::hardwareInsert || kind == EffectKind::edison)
            continue;
        const auto slot = natives::newEffect (kind, flStudioAccess());
        if (! slot)
            continue;
        const auto name = "effect " + juce::String (k) + " " + juce::String::fromUTF8 (effectInfo (kind).name != nullptr ? effectInfo (kind).name : "?");
        if (everyUnit)
        {
            for (const auto moved : { false, true }) // (as it is added, and with every knob past its middle, so that what is off by itself runs)
            {
                auto s = empty;
                addChannel (s, sampler);
                s.mixer[1].effects.push_back (*slot);
                if (moved)
                    for (auto& p : s.mixer[1].effects.back().params)
                        p = 0.6f;
                check (s, name + (moved ? ", knobs moved" : ""));
            }
        }
        else if (kind == EffectKind::fruityFlanger || kind == EffectKind::chorus || kind == EffectKind::lofi || kind == EffectKind::reeverb2 || kind == EffectKind::pocketTapeDelay
                 || kind == EffectKind::vintagePhaser || kind == EffectKind::orbit || kind == EffectKind::geminiDoubler)
            together.mixer[1].effects.push_back (*slot);
    }
    {
        // a song with a tail: a decaying sample through an echo and a reverb (LYNX's own, which play the same offline and live)
        auto s = empty;
        addChannel (s, sampler);
        auto echo = makeEffectSlot (EffectKind::delay);
        echo.params[1] = 0.3f; // (the feedback: the tail is over long before its limit of 12 s)
        s.mixer[1].effects.push_back (echo);
        s.mixer[1].effects.push_back (makeEffectSlot (EffectKind::reverb));
        check (s, "a song with a tail, exported offline and in real time", true);
        s.mixer[1].effects.push_back (makeEffectSlot (EffectKind::limiter)); // (it reports a latency: both files are trimmed by it)
        check (s, "the same with a latency, exported offline and in real time", true);
    }
    {
        // levels and pans that move by automation: the first block began at the value of wherever playback had stopped before (round 192b)
        auto s = empty;
        addChannel (s, sampler);
        Automation a;
        a.points = { { 0, 0.2f, 0.0f }, { 4 * ppq, 0.9f, 0.0f } };
        for (const auto kind : { AutomationTargetKind::mixerVolume, AutomationTargetKind::mixerPan, AutomationTargetKind::channelPan })
        {
            a.name = "Moves " + std::to_string (s.automations.size());
            a.target = { kind, kind == AutomationTargetKind::channelPan ? 0 : 1, 0, 0 };
            s.automations.push_back (a);
            Clip lane;
            lane.kind = ClipKind::automation;
            lane.automation = (int) s.automations.size() - 1;
            lane.track = 1 + lane.automation;
            lane.length = 4 * ppq;
            s.playlist.push_back (lane);
        }
        check (s, "a sample whose insert's level and pan and whose own pan move by automation");
    }
    if (! everyUnit)
        for (const auto on : { false, true })
        {
            renderAhead = on;
            check (together, "all of LYNX's own instruments through eight moving effects");
        }
    folder.deleteRecursively();
    say (juce::String (seen) + " songs, " + juce::String (errors.size()) + " not the same again, " + juce::String (silent) + " silent");
    return errors.isEmpty() ? juce::String ("OK (exported in real time again: the same file)") : "ERROR " + errors.joinIntoString ("; ");
}

juce::String AudioEngine::exportParitySelfTest (const std::function<void (const juce::String&)>& log)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("lynx-exportparity-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    folder.createDirectory();
    struct Cleanup
    {
        juce::File f;
        ~Cleanup() { f.deleteRecursively(); }
    } cleanup { folder };
    for (int k = 0; k < 4; ++k)
        if (! writeSample (folder.getChildFile ("parity-" + juce::String (k) + ".wav"), k))
            return "ERROR can't write the test samples in " + folder.getFullPathName();
    auto song = paritySong (folder);
    // (round 190rm, the import / export sweep's "the export is what you hear": LYNX_EXPORTPARITY_PROJECT=<project.lynx> runs
    // part 1 on that project instead: its export against its playback through the stand-in device, nothing else;
    // LYNX_EXPORTPARITY_KEEP keeps both files for loudness measurements)
    const auto ownProject = juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTPARITY_PROJECT", {});
    if (ownProject.isNotEmpty())
    {
        juce::String loadError;
        auto loaded = ProjectFile::load (juce::File (ownProject), loadError);
        if (! loaded)
            return "ERROR " + ownProject + ": " + loadError;
        song = std::move (*loaded);
    }
    // (diagnosis: LYNX_EXPORTPARITY_CHANNELS="0,2" plays only those channels; LYNX_EXPORTPARITY_NOAUTO=1 drops the automation)
    if (const auto only = juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTPARITY_CHANNELS", {}); only.isNotEmpty())
        for (int c = 0; c < (int) song.channels.size(); ++c)
            song.channels[(std::size_t) c].muted = ! juce::StringArray::fromTokens (only, ",", {}).contains (juce::String (c));
    if (juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTPARITY_NOAUTO", {}) == "1")
    {
        song.automations.clear();
        song.playlist.pop_back();
    }
    const auto options = parityOptions();
    juce::StringArray errors, notes;

    auto exportSong = [&] (const Song& s, const exportopts::Options& o, const juce::String& name, std::int64_t exact, std::int64_t* frames) {
        const auto file = folder.getChildFile (name + ".wav");
        ExportJob job (s, o, file);
        job.setExactFrames (exact);
        juce::String error;
        if (! job.run ({}, error))
        {
            errors.add (name + ": " + error);
            return Audio {};
        }
        if (frames != nullptr)
            *frames = job.getWrittenFrames();
        auto a = readWav (file);
        if (a.error.isNotEmpty())
            errors.add (a.error);
        return a;
    };

    // --- 1. the export against playback -----------------------------------------------------------------------------
    std::int64_t mixFrames = 0;
    const auto mix = exportSong (song, options, "mix", 0, &mixFrames);
    if (mix.l.empty())
        return "ERROR the mix: " + errors.joinIntoString ("; ");
    // playback through a stand-in device with callbacks of `block` samples: what the real-time bounce's tap records (as
    // Export › "Render through the hardware in real time"), the message thread doing its part (the engine's timer)
    // `raced` (round 190hn): the start lands inside a callback, after it took the position requests (StartRace)
    // `switchAt` (round 190jb, seconds of the song, < 0 = none): render-ahead is switched on (`engage`) or off there, as
    // its load probe switches it in the middle of a song under load (the rare mid-song miss of 190hn / 190ip)
    auto playback = [&] (int block, juce::String& error, bool raced, double switchAt = -1.0, bool engage = true) {
        Audio played;
        ParityDevice::block = block;
        AudioEngine live (false);
        live.player.setProcessor (&live.graph);
        live.deviceManager.addAudioDeviceType (std::make_unique<ParityType>());
        int playingBlocks = 0;
        const auto switchBlock = switchAt >= 0.0 ? (int) std::lround (switchAt * ParityDevice::rate / block) : -1;
        // (set before the device runs, cleared after it is closed: only the device thread calls it)
        ParityDevice::beforeBlock = nullptr;
        if (switchBlock >= 0)
        {
            if (! engage && live.rackProcessor != nullptr)
                live.rackProcessor->setRenderAheadAlways (true);
            ParityDevice::beforeBlock = [&live, &playingBlocks, switchBlock, engage] (int) {
                if (live.rackProcessor == nullptr || ! live.transport.playing.load())
                    return;
                if (playingBlocks++ == switchBlock)
                    live.rackProcessor->setRenderAheadAlways (engage);
            };
        }
        if (const auto e = live.deviceManager.initialise (0, 2, nullptr, true); e.isNotEmpty())
        {
            error = "open the stand-in device: " + e;
            return played;
        }
        live.deviceManager.addAudioCallback (&live);
        // (diagnosis, round 190hn: LYNX_EXPORTPARITY_RENDERAHEAD=1 makes playback render ahead from its first block)
        if (live.rackProcessor != nullptr && juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTPARITY_RENDERAHEAD", {}) == "1")
            live.rackProcessor->setRenderAheadAlways (true);
        live.setSong (song);
        for (int i = 0; i < 20; ++i) // (the rack is built and published by the engine's timer)
        {
            live.timerCallback();
            juce::Thread::sleep (10);
        }
        StartRace race;
        if (raced)
        {
            live.afterPositionRequestsContext = &race;
            live.afterPositionRequests.store (&StartRace::hook, std::memory_order_release);
            // (armed once the start has waited for the block before it and emptied the rack: a block held open sooner
            // would keep that wait from ending; round 192a)
            live.beforeBounceStarts = [&race, &errors] {
                race.armed = true;
                if (! race.entered.wait (5000))
                    errors.add ("the start race's callback did not come");
            };
        }
        const auto started = live.startRealtimeBounce (0.0);
        race.go.signal();
        if (started.isNotEmpty())
        {
            live.afterPositionRequests.store (nullptr);
            live.deviceManager.closeAudioDevice();
            ParityDevice::beforeBlock = nullptr;
            error = "playback (real-time bounce): " + started;
            return played;
        }
        const auto latency = (std::int64_t) live.bounceLatency();
        const auto wanted = latency + (std::int64_t) mix.l.size();
        const auto since = juce::Time::getMillisecondCounter();
        // (60 s, or more for a whole song: the stand-in device runs about four times faster than real time)
        const auto limit = (juce::uint32) juce::jmax<std::int64_t> (60000, wanted / 48);
        while ((std::int64_t) played.l.size() < wanted && juce::Time::getMillisecondCounter() - since < limit && live.bounceStillPlaying())
        {
            live.timerCallback();
            juce::Thread::sleep (20);
            live.pullRealtimeBounce (played.l, played.r);
        }
        const auto dropouts = live.bounceDropouts();
        live.finishRealtimeBounce();
        live.afterPositionRequests.store (nullptr);
        live.deviceManager.removeAudioCallback (&live);
        live.deviceManager.closeAudioDevice();
        ParityDevice::beforeBlock = nullptr;
        if (switchBlock >= 0)
        {
            const auto engagements = live.rackProcessor != nullptr ? (int) live.rackProcessor->renderAheadStats().engagements.load() : -1;
            say ("  render-ahead " + juce::String (engage ? "engaged" : "released") + " at block " + juce::String (switchBlock) + " ("
                 + juce::String (switchAt, 2) + " s): " + juce::String (engagements) + " engagement(s)");
            if (engage && engagements < 1)
                notes.add ("render-ahead did not engage at " + juce::String (switchAt, 2) + " s");
        }
        if (dropouts > 0)
            notes.add (juce::String (dropouts) + " dropout(s) during playback");
        if ((std::int64_t) played.l.size() < wanted)
        {
            error = "playback: " + juce::String ((int) played.l.size()) + " frames recorded of " + juce::String ((int) wanted);
            return played;
        }
        played.l.erase (played.l.begin(), played.l.begin() + latency); // (the delay compensation's start, as the export trims it)
        played.r.erase (played.r.begin(), played.r.begin() + latency);
        played.l.resize (mix.l.size());
        played.r.resize (mix.r.size());
        say ("playback in blocks of " + juce::String (block) + (raced ? ", started inside a callback" : "") + ": " + juce::String ((int) latency) + " samples of delay compensation trimmed");
        // LYNX_EXPORTPARITY_KEEP=<folder>: the export and the playback kept as WAV files (for a closer look)
        if (const auto keep = juce::SystemStats::getEnvironmentVariable ("LYNX_EXPORTPARITY_KEEP", {}); juce::File::isAbsolutePath (keep))
        {
            const juce::File dir (keep);
            dir.createDirectory();
            folder.getChildFile ("mix.wav").copyFileTo (dir.getChildFile ("export.wav"));
            juce::AudioBuffer<float> b (2, (int) played.l.size());
            b.copyFrom (0, 0, played.l.data(), b.getNumSamples());
            b.copyFrom (1, 0, played.r.data(), b.getNumSamples());
            juce::WavAudioFormat wav;
            const auto out = dir.getChildFile ("playback-" + juce::String (block) + (raced ? "-raced" : "") + ".wav");
            out.deleteFile();
            if (std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.createOutputStream().release(), ParityDevice::rate, 2, 32, {}, 0)); w != nullptr)
                w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        return played;
    };
    // where two renders part: the first 10 ms window above −90 dBFS and the largest difference per pass of the pattern
    auto where = [] (const Audio& a, const Audio& b) {
        const auto n = juce::jmin (a.l.size(), b.l.size());
        juce::String text;
        for (std::size_t w = 0; w < n; w += 480)
        {
            float m = 0.0f;
            for (std::size_t i = w; i < juce::jmin (n, w + 480); ++i)
                m = juce::jmax (m, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]));
            if (m >= 3.16e-5f)
                return "first apart at " + juce::String ((double) w / 48000.0, 2) + " s (" + db (m) + ")";
        }
        return juce::String ("never apart");
    };
    // the playback (in blocks of 441) against the export; `how` names the variant in the error
    auto checkPlayback = [&] (bool raced, double switchAt = -1.0, bool engage = true) {
        const juce::String how = switchAt >= 0.0 ? "playback with render-ahead " + juce::String (engage ? "engaging" : "released") + " at "
                                                       + juce::String (switchAt, 2) + " s"
                                 : raced ? "playback started inside a callback"
                                         : "playback";
        juce::String playError;
        const auto played = playback (441, playError, raced, switchAt, engage);
        if (playError.isNotEmpty())
        {
            errors.add (playError);
            return;
        }
        const auto n = juce::jmin (mix.l.size(), played.l.size());
        const auto d = maxDiff (mix, played, n);
        say ("export vs " + how + ": " + juce::String ((int) mix.l.size()) + " / " + juce::String ((int) played.l.size()) + " frames, max difference " + db (d)
             + ", first sound at " + juce::String (firstSound (mix)) + " / " + juce::String (firstSound (played)));
        if (d >= 3.16e-5f)
        {
            // (what kind of difference: an offset, or something else)
            int bestLag = 0;
            float best = d;
            for (int lag = -4096; lag <= 4096; ++lag)
            {
                float m = 0.0f;
                for (std::size_t i = 4096; i + 4096 < n && m < best; i += 7)
                    m = juce::jmax (m, std::abs (mix.l[i] - played.l[(std::size_t) ((int) i + lag)]));
                if (m < best)
                    best = m, bestLag = lag;
            }
            std::size_t worst = 0;
            for (std::size_t i = 0; i < n; ++i)
                if (std::abs (mix.l[i] - played.l[i]) > std::abs (mix.l[worst] - played.l[worst]))
                    worst = i;
            say ("  best lag " + juce::String (bestLag) + " (" + db (best) + "), the largest difference at frame " + juce::String ((int) worst));
            juce::String e512;
            const auto same = playback (512, e512, raced, switchAt, engage);
            errors.add (how + " differs from the export by " + db (d) + " (best lag " + juce::String (bestLag) + ": " + db (best) + ", worst at frame "
                        + juce::String ((int) worst) + ", " + where (mix, played) + ", first sound at " + juce::String (firstSound (mix)) + " / "
                        + juce::String (firstSound (played)) + "; in blocks of 512: " + (e512.isNotEmpty() ? e512 : db (maxDiff (mix, same, n)) + ", " + where (mix, same))
                        + ")");
        }
    };
    checkPlayback (false);
    if (ownProject.isNotEmpty())
        return errors.isEmpty() ? juce::String ("OK ") + ownProject : "ERROR " + errors.joinIntoString ("; ");
    checkPlayback (true);
    // Round 190jb: render-ahead switched on, and off, in the middle of the song, as its load probe does under load (the rare
    // mid-song miss: 1 in ~100 runs under load, "first apart at 3.56 s"). LYNX_EXPORTPARITY_ENGAGE_AT / _RELEASE_AT =
    // seconds (the stress script draws them) replace the self-test's fixed points.
    {
        auto at = [] (const char* name, double fallback) {
            const auto v = juce::SystemStats::getEnvironmentVariable (name, {});
            return v.isNotEmpty() ? v.getDoubleValue() : fallback;
        };
        if (const auto engageAt = at ("LYNX_EXPORTPARITY_ENGAGE_AT", 3.5); engageAt >= 0.0)
            checkPlayback (false, engageAt, true);
        if (const auto releaseAt = at ("LYNX_EXPORTPARITY_RELEASE_AT", 2.0); releaseAt >= 0.0)
            checkPlayback (false, releaseAt, false);
    }

    // --- 2. stems ---------------------------------------------------------------------------------------------------
    auto checkSum = [&] (const juce::String& what, const std::vector<Audio>& parts) {
        Audio sum;
        sum.l.assign (mix.l.size(), 0.0f);
        sum.r.assign (mix.r.size(), 0.0f);
        for (const auto& p : parts)
        {
            if (p.l.size() != mix.l.size())
                errors.add (what + ": a stem of " + juce::String ((int) p.l.size()) + " frames, the mix has " + juce::String ((int) mix.l.size()));
            for (std::size_t i = 0; i < juce::jmin (p.l.size(), sum.l.size()); ++i)
                sum.l[i] += p.l[i], sum.r[i] += p.r[i];
        }
        const auto d = maxDiff (mix, sum, mix.l.size());
        say (what + ": " + juce::String ((int) parts.size()) + " stems, their sum against the mix " + db (d));
        if (d >= 3.16e-5f)
            errors.add (what + " don't add up to the mix (" + db (d) + ")");
    };
    {
        auto o = options;
        o.stems = exportopts::Stems::mixerTracks;
        const auto tracks = exportopts::stemTracks (song);
        if (tracks != std::vector<int> { 1, 2, 3, 4 })
            errors.add ("one per mixer insert: " + juce::String ((int) tracks.size()) + " inserts, expected 4");
        std::vector<Audio> onMaster; // (inserts 1 and 2 go to the bus: the bus and insert 4 make the mix)
        for (auto t : tracks)
        {
            auto stem = exportSong (makeBounceSong (song, t), o, "insert-" + juce::String (t), mixFrames, nullptr);
            if (stem.l.size() != mix.l.size())
                errors.add ("insert " + juce::String (t) + ": " + juce::String ((int) stem.l.size()) + " frames, the mix has " + juce::String ((int) mix.l.size()));
            if (song.mixer[(std::size_t) t].toMaster)
                onMaster.push_back (std::move (stem));
        }
        checkSum ("one per mixer insert (the inserts on the Master)", onMaster);
        // group FX: the bus's stem with its delay against the same without it
        auto dry = makeBounceSong (song, 3);
        dry.mixer[3].effects.clear();
        const auto wet = exportSong (makeBounceSong (song, 3), o, "bus", mixFrames, nullptr);
        const auto plain = exportSong (dry, o, "bus-dry", mixFrames, nullptr);
        if (maxDiff (wet, plain, wet.l.size()) < 1.0e-3f)
            errors.add ("the bus's stem lacks its delay (group FX)");
        // an insert fed only by an extra output (a Fruity Send on insert 4 to insert 5): it gets a stem, with sound
        auto sent = song;
        auto send = makeEffectSlot (EffectKind::fruitySend);
        send.params[3] = 5.0f / (float) (maxMixerTracks - 1);
        sent.mixer[4].effects.push_back (send);
        sent.mixer[5].name = "Send target";
        if (const auto withSend = exportopts::stemTracks (sent); withSend != std::vector<int> { 1, 2, 3, 4, 5 })
            errors.add ("one per mixer insert: insert 5, fed only by a send, has no stem");
        else if (firstSound (exportSong (makeBounceSong (sent, 5), o, "insert-5", mixFrames, nullptr)) < 0)
            errors.add ("insert 5 (fed only by a send) is silent");
    }
    // round 190gj (owner decision 2026-11-14, FL's split render): an insert whose compressor listens to another insert
    // keeps its ducking in its stem (the key plays unheard in the stem's render), so the stems still add up to the mix
    {
        auto o = options;
        o.stems = exportopts::Stems::mixerTracks;
        auto keyed = song;
        auto comp = makeEffectSlot (EffectKind::compressor);
        comp.params[0] = 0.1f; // (a low threshold and a high ratio: the key's hits are heard on insert 4)
        comp.params[1] = 0.8f;
        comp.sidechain = 1;
        keyed.mixer[4].effects.push_back (comp);
        std::int64_t keyedFrames = 0;
        const auto keyedMix = exportSong (keyed, options, "keyed-mix", 0, &keyedFrames);
        std::vector<Audio> parts;
        for (auto t : { 3, 4 }) // (the inserts on the Master)
            parts.push_back (exportSong (makeBounceSong (keyed, t), o, "keyed-insert-" + juce::String (t), keyedFrames, nullptr));
        Audio sum;
        sum.l.assign (keyedMix.l.size(), 0.0f);
        sum.r.assign (keyedMix.r.size(), 0.0f);
        for (const auto& p : parts)
            for (std::size_t i = 0; i < juce::jmin (p.l.size(), sum.l.size()); ++i)
                sum.l[i] += p.l[i], sum.r[i] += p.r[i];
        const auto d = maxDiff (keyedMix, sum, keyedMix.l.size());
        say ("side-chained insert: the stems' sum against the mix " + db (d));
        if (keyedMix.l.empty() || d >= 3.16e-5f)
            errors.add ("with a side-chained insert the stems don't add up to the mix (" + db (d) + ")");
        auto unkeyed = makeBounceSong (keyed, 4);
        unkeyed.mixer[4].effects.back().sidechain = -1;
        const auto plain = exportSong (unkeyed, o, "unkeyed-insert-4", keyedFrames, nullptr);
        if (parts.size() == 2 && maxDiff (parts[1], plain, plain.l.size()) < 1.0e-3f)
            errors.add ("the side-chained insert's stem is not ducked (its key is silent in its render)");
    }
    {
        auto o = options;
        o.stems = exportopts::Stems::channels;
        std::vector<Audio> parts;
        for (auto c : exportopts::stemChannels (song, o.range))
            parts.push_back (exportSong (exportopts::makeChannelStemSong (song, c), o, "channel-" + juce::String (c), mixFrames, nullptr));
        checkSum ("one per channel", parts);
    }

    // --- 3. the PDC trim ----------------------------------------------------------------------------------------------
    {
        auto o = options;
        o.trimPdc = false;
        const auto untrimmed = exportSong (song, o, "untrimmed", 0, nullptr);
        const auto on = firstSound (mix), off = firstSound (untrimmed);
        say ("PDC trim: the first sound at " + juce::String (on) + " (on) and " + juce::String (off) + " (off)");
        if (on > 2)
            errors.add ("with the PDC trim the mix starts at " + juce::String (on));
        if (off - on < 60)
            errors.add ("without the PDC trim the latency is not in the file (" + juce::String (off - on) + " samples)");
    }

    // --- 4. round 192a: what the UI does inside a block --------------------------------------------------------------------
    errors.addArray (insideBlockChecks (paritySong (folder), folder, say));

    // --- 5. round 192b: exported in real time again, the same file ---------------------------------------------------------
    if (const auto again = exportTwiceSelfTest (false, say); ! again.startsWith ("OK"))
        errors.add (again);

    if (! errors.isEmpty())
        return "ERROR " + errors.joinIntoString ("; ");
    return "OK (export = playback, also started inside a callback and with render-ahead switched mid-song, stems of 2 modes add up to the mix, side-chained stems ducked" + (notes.isEmpty() ? juce::String() : ", " + notes.joinIntoString (", ")) + ")";
}

// --- Round 190jb: exports with the live plugin instances ---------------------------------------------------------------
// The parity project plus a hosted instrument (each of `pluginFiles`' first instrument) on insert 5, played on the
// stand-in device by one live engine that stays open (its plugins keep running, as in the app):
//  1. an export without a hold: new instances, as before (its length is the playback's);
//  2. playback, recorded by the real-time bounce's tap;
//  3. an export with the Export window's hold (LiveExportHold): it must render with the live instance and equal the
//     playback, below -90 dBFS or within what two playbacks of the plugin differ by (a plugin may not repeat itself);
//  4. the hold given back: the engine plays again, the plugin at the device's rate in real-time mode;
//  5. playback again: the same as the first (the export changed nothing that is heard afterwards);
//  6. LYNX's own units with a plugin lent: insert 4's stem (sampler, EQ, automated fader) bit-identical with and without;
//  7. an export at 44.1 kHz with the hold: the plugin prepared at that rate and back at 48 kHz afterwards;
//  8. (round 190jx) Render to audio of the plugin's insert with the live instance (the Mixer menu's hold): playback
//     with the rendered audio in the insert's place = the first playback; with a new instance instead, it is not (the
//     seeded test synth); the render undone, playback = the first (the plugin given back as it was);
//  9. (round 190jx) Freeze of the plugin's channel with the live instance: playback of the frozen channel = the first
//     playback, and its audio differs from a freeze made with a new instance (the seeded test synth).
// With the LYNX Test Synth in its seeded mode (LYNX_TEST_SYNTH_SEED=1: a pitch per instance) the export without the
// hold must differ from the playback: proof that the instance, not just the plugin, is what renders.
juce::String AudioEngine::exportLiveSelfTest (const std::function<void (const juce::String&)>& log, const juce::StringArray& pluginFiles)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("lynx-exportlive-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    folder.createDirectory();
    struct Cleanup
    {
        juce::File f;
        ~Cleanup() { f.deleteRecursively(); }
    } cleanup { folder };
    for (int k = 0; k < 4; ++k) // (parity-3: round 190jz's faded audio clip)
        if (! writeSample (folder.getChildFile ("parity-" + juce::String (k) + ".wav"), k))
            return "ERROR can't write the test samples in " + folder.getFullPathName();

    juce::StringArray errors, notes, checked;
    // round 190zn (issue #517, step 7b): the test synth writes on which thread it is set up (its "S" lines)
    const auto synthLog = folder.getChildFile ("synth");
    struct SynthLog
    {
        bool set = false;
        ~SynthLog()
        {
            if (! set)
                return;
           #if JUCE_WINDOWS
            _putenv_s ("LYNX_TEST_SYNTH_LOG", "");
           #else
            unsetenv ("LYNX_TEST_SYNTH_LOG");
           #endif
        }
    } synthLogSet;
    if (std::getenv ("LYNX_TEST_SYNTH_LOG") == nullptr)
    {
       #if JUCE_WINDOWS
        _putenv_s ("LYNX_TEST_SYNTH_LOG", synthLog.getFullPathName().toRawUTF8());
       #else
        setenv ("LYNX_TEST_SYNTH_LOG", synthLog.getFullPathName().toRawUTF8(), 1);
       #endif
        synthLogSet.set = true;
    }
    // the hosted instruments: each file's first instrument
    std::vector<std::pair<juce::String, ChannelDef>> hosted;
    {
        AudioEngine scanner (false);
        for (const auto& path : pluginFiles)
        {
            const juce::File file (path);
            if (! file.exists())
            {
                notes.add ("not installed: " + file.getFileName());
                continue;
            }
            scanner.getPluginHost().addPluginFile (file);
            auto found = false;
            for (const auto& t : scanner.getPluginHost().getKnownPlugins().getTypes())
                if (t.isInstrument && juce::File (t.fileOrIdentifier).getFileName() == file.getFileName())
                {
                    ChannelDef c;
                    c.instrument = InstrumentKind::plugin;
                    c.plugin.id = t.createIdentifierString().toStdString();
                    c.plugin.name = t.name.toStdString();
                    hosted.push_back ({ t.name + " (" + t.pluginFormatName + ")", c });
                    found = true;
                    break;
                }
            if (! found)
                errors.add ("no instrument in " + file.getFileName());
        }
    }
    if (hosted.empty())
        return errors.isEmpty() ? "OK (no hosted instrument to check" + (notes.isEmpty() ? juce::String() : ": " + notes.joinIntoString (", ")) + ")"
                                : "ERROR " + errors.joinIntoString ("; ");

    auto options = parityOptions();
    options.pluginWarmUp = true; // (the Export window's default: new instances wait for their plugins, lent ones only settle)
    auto exportSong = [&] (const Song& s, const exportopts::Options& o, const juce::String& name, int* lent) {
        const auto file = folder.getChildFile (name + ".wav");
        Audio a;
        {
            ExportJob job (s, o, file); // (made on this thread, the message thread: it may take the hold)
            if (lent != nullptr)
                *lent = job.livePlugins();
            juce::String error;
            if (! job.run ({}, error))
            {
                errors.add (name + ": " + error);
                return a;
            }
        }
        a = readWav (file);
        if (a.error.isNotEmpty())
            errors.add (a.error);
        return a;
    };
    auto peakOf = [] (const Audio& a) {
        float p = 0.0f;
        for (std::size_t i = 0; i < a.l.size(); ++i)
            p = juce::jmax (p, std::abs (a.l[i]), std::abs (a.r[i]));
        return p;
    };

    for (const auto& [name, plugin] : hosted)
    {
        auto song = paritySong (folder);
        auto c = plugin;
        c.name = "Hosted";
        c.volume = 0.8f;
        c.mixerTrack = 5;
        // (its index: after paritySong's channels, which round 190jz's faded audio clip made four)
        const auto hostedChannel = (int) song.channels.size();
        song.channels.push_back (c);
        song.mixer[5].name = "Hosted";
        for (int k = 0; k < 8; ++k)
            song.patterns[0].notes.push_back ({ (std::int64_t) k * ppq / 2 + 11, ppq / 3, hostedChannel, 57 + (k % 4) * 3, 0.8f });
        song.patterns[0].sortNotes();
        const auto errorsBefore = errors.size();

        // 1. new instances (the old way); its length is what playback records
        const auto freshStart = juce::Time::getMillisecondCounterHiRes();
        const auto fresh = exportSong (song, options, "fresh", nullptr);
        const auto freshMs = juce::Time::getMillisecondCounterHiRes() - freshStart;
        if (fresh.l.empty())
            continue;

        ParityDevice::block = 441;
        ParityDevice::beforeBlock = nullptr;
        AudioEngine live (false);
        live.player.setProcessor (&live.graph);
        live.deviceManager.addAudioDeviceType (std::make_unique<ParityType>());
        if (const auto e = live.deviceManager.initialise (0, 2, nullptr, true); e.isNotEmpty())
            return "ERROR open the stand-in device: " + e;
        live.deviceManager.addAudioCallback (&live);
        live.setRecordingTarget (folder.getChildFile ("Audio").getChildFile ("Recorded"), "exportlive"); // (frozen audio: in the test's folder)
        live.setSong (song);
        for (int i = 0; i < 20; ++i)
        {
            live.timerCallback();
            juce::Thread::sleep (10);
        }
        juce::StringArray aheadCounts; // render-ahead's engagements so far, after each playback
        auto playOnce = [&] (const juce::String& what) {
          for (int attempt = 0;; ++attempt)
          {
            Audio played;
            const auto started = live.startRealtimeBounce (0.0);
            if (started.isNotEmpty())
            {
                errors.add (name + ", " + what + ": " + started);
                return played;
            }
            const auto latency = (std::int64_t) live.bounceLatency();
            const auto wanted = latency + (std::int64_t) fresh.l.size();
            const auto since = juce::Time::getMillisecondCounter();
            while ((std::int64_t) played.l.size() < wanted && juce::Time::getMillisecondCounter() - since < 60000 && live.bounceStillPlaying())
            {
                live.timerCallback();
                juce::Thread::sleep (20);
                live.pullRealtimeBounce (played.l, played.r);
            }
            const auto dropouts = live.bounceDropouts();
            live.finishRealtimeBounce();
            if (live.rackProcessor != nullptr) // (render-ahead may engage in the middle: its load probe)
                aheadCounts.add (what + " " + juce::String ((int) live.rackProcessor->renderAheadStats().engagements.load()));
            for (int i = 0; i < 10; ++i) // (the engine's timer after a stop)
            {
                live.timerCallback();
                juce::Thread::sleep (5);
            }
            if (dropouts > 0 && attempt < 3) // (the stand-in device's thread starved by the machine's load: again)
            {
                notes.add (name + ", " + what + ": " + juce::String (dropouts) + " dropout(s), played again");
                continue;
            }
            if ((std::int64_t) played.l.size() < wanted)
            {
                errors.add (name + ", " + what + ": " + juce::String ((int) played.l.size()) + " frames recorded of " + juce::String ((int) wanted));
                return Audio {};
            }
            played.l.erase (played.l.begin(), played.l.begin() + latency);
            played.r.erase (played.r.begin(), played.r.begin() + latency);
            played.l.resize (fresh.l.size());
            played.r.resize (fresh.r.size());
            return played;
          }
        };
        // where two renders part (the first 10 ms window above -90 dBFS), and how far apart their levels are: the
        // largest difference of 10 ms RMS windows (a plugin that does not repeat its waveform, Surge XT's oscillators'
        // phases, still repeats its level)
        auto apart = [] (const Audio& a, const Audio& b) {
            const auto n = juce::jmin (a.l.size(), b.l.size());
            for (std::size_t w = 0; w < n; w += 480)
            {
                float m = 0.0f;
                for (std::size_t i = w; i < juce::jmin (n, w + 480); ++i)
                    m = juce::jmax (m, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]));
                if (m >= 3.16e-5f)
                    return "apart from " + juce::String ((double) w / ParityDevice::rate, 2) + " s";
            }
            return juce::String ("never apart");
        };
        auto levels = [] (const Audio& a, const Audio& b) {
            const auto n = juce::jmin (a.l.size(), b.l.size());
            float worst = 0.0f;
            for (std::size_t w = 0; w < n; w += 480)
            {
                double ea = 0.0, eb = 0.0;
                const auto end = juce::jmin (n, w + 480);
                for (std::size_t i = w; i < end; ++i)
                {
                    ea += (double) a.l[i] * a.l[i] + (double) a.r[i] * a.r[i];
                    eb += (double) b.l[i] * b.l[i] + (double) b.r[i] * b.r[i];
                }
                const auto count = (double) (2 * (end - w));
                worst = juce::jmax (worst, (float) std::abs (std::sqrt (ea / count) - std::sqrt (eb / count)));
            }
            return worst;
        };
        auto hostedNow = [&]() -> juce::AudioPluginInstance* {
            auto* p = dynamic_cast<PluginInstrument*> (live.getChannelInstrument (hostedChannel).get());
            return p != nullptr ? &p->getInstance() : nullptr;
        };

        // 2. playback
        const auto first = playOnce ("first playback");
        if (hostedNow() == nullptr)
            errors.add (name + ": the plugin did not load in the live engine");

        // 3. the export with the hold (the Export window's)
        int lent = 0;
        Audio held;
        double heldMs = 0.0;
        {
            auto hold = LiveExportHold::open (live);
            if (hold == nullptr)
                errors.add (name + ": the live engine could not be held");
            else if (! live.heldForExport())
                errors.add (name + ": the hold is open but the engine is not held");
            const auto heldStart = juce::Time::getMillisecondCounterHiRes();
            held = exportSong (song, options, "held", &lent);
            heldMs = juce::Time::getMillisecondCounterHiRes() - heldStart;
            if (hold != nullptr && lent < 1)
                errors.add (name + ": the export did not take the live plugin (" + hold->lastRefusal() + ")");
        } // (4. the hold given back)
        if (live.heldForExport())
            errors.add (name + ": the engine is still held after the export");
        if (auto* p = hostedNow(); p != nullptr && (p->getSampleRate() != ParityDevice::rate || p->isNonRealtime()))
            errors.add (name + ": after the export the plugin runs at " + juce::String (p->getSampleRate()) + " Hz"
                        + (p->isNonRealtime() ? ", in offline mode" : ""));

        // 5. playback again
        const auto second = playOnce ("second playback");

        // 6. LYNX's own units with the plugin lent: insert 4's stem
        auto stemOptions = options;
        stemOptions.stems = exportopts::Stems::mixerTracks;
        const auto stemFresh = exportSong (makeBounceSong (song, 4), stemOptions, "stem-fresh", nullptr);
        Audio stemHeld;
        int stemLent = 0;
        {
            auto hold = LiveExportHold::open (live);
            stemHeld = exportSong (makeBounceSong (song, 4), stemOptions, "stem-held", &stemLent);
        }

        // 7. another sample rate
        auto at441 = options;
        at441.sampleRate = 44100.0;
        Audio other;
        int otherLent = 0;
        double rateDuring = 0.0;
        {
            auto hold = LiveExportHold::open (live);
            other = exportSong (song, at441, "at44100", &otherLent);
            if (auto* p = hostedNow())
                rateDuring = p->getSampleRate();
        }
        const auto rateAfter = hostedNow() != nullptr ? hostedNow()->getSampleRate() : 0.0;

        // 7b. round 190zn (issue #517): the held export from a thread of its own, as the Export window runs it, this (the
        // message) thread answering messages meanwhile. The plugin is set up for the render and back (VST3 setupProcessing
        // / setActive) on the message thread only: on the render's thread that set-up waited for the message thread, and a
        // plugin whose own messages run there (its window open) waited for it in turn — LYNX froze. Read from the test
        // synth's "S" lines; another plugin writes none (nothing to check then).
        juce::String setUpLine;
       #if JUCE_LINUX || JUCE_WINDOWS
        if (synthLogSet.set && name.startsWith ("LYNX Test Synth"))
        {
            const auto messageThread = (unsigned long long) (std::uintptr_t) juce::Thread::getCurrentThreadId();
            std::map<juce::String, juce::int64> sizes;
            for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, synthLog.getFileName() + ".*"))
                sizes[f.getFullPathName()] = f.getSize();
            auto ok = false;
            juce::String error;
            {
                auto hold = LiveExportHold::open (live);
                ExportJob job (song, options, folder.getChildFile ("threaded.wav"));
                std::atomic<bool> done { false };
                std::thread render ([&] {
                    ok = job.run ({}, error);
                    done = true;
                });
                const auto since = juce::Time::getMillisecondCounter();
                while (! done.load() && juce::Time::getMillisecondCounter() - since < 120000)
                {
                    for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    juce::Thread::sleep (2);
                }
                render.join();
            }
            for (int i = 0; i < 20; ++i) // (the hold's restore and the engine's timer)
            {
                for (int k = 0; k < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++k) {}
                live.timerCallback();
                juce::Thread::sleep (5);
            }
            int onMessage = 0, elsewhere = 0;
            for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, synthLog.getFileName() + ".*"))
            {
                auto in = f.createInputStream();
                if (in == nullptr)
                    continue;
                // (round 192a: the thread it was made on, which is the message thread of the process it runs in)
                const auto made = juce::StringArray::fromTokens (in->readNextLine(), " ", {});
                const auto own = made.size() > 3 && made[1] == "made" ? (unsigned long long) made[3].getLargeIntValue() : messageThread;
                in->setPosition (sizes.count (f.getFullPathName()) > 0 ? sizes[f.getFullPathName()] : 0);
                while (! in->isExhausted())
                {
                    const auto parts = juce::StringArray::fromTokens (in->readNextLine(), " ", {});
                    if (parts.size() < 4 || ! parts[0].startsWith ("S") || parts[1] == "made")
                        continue;
                    const auto thread = (unsigned long long) parts[3].getLargeIntValue();
                    (thread == own ? onMessage : elsewhere) += 1;
                }
            }
            setUpLine = "; from a thread of its own: " + juce::String (onMessage) + " set-up call(s) on the message thread, "
                        + juce::String (elsewhere) + " elsewhere";
            if (! ok)
                errors.add (name + ": the export from a thread of its own failed (" + error + ")");
            if (onMessage == 0 || elsewhere > 0)
                errors.add (name + ": the export from a thread of its own set the plugin up on its own thread (" + juce::String (elsewhere)
                            + " call(s); on the message thread " + juce::String (onMessage) + ")");
        }
       #endif

        // 8. Render to audio of insert 5 (round 190jx): first with new instances (the old way), then as the menu does it
        const auto renders = folder.getChildFile ("Renders");
        auto settle = [&live] {
            for (int i = 0; i < 20; ++i)
            {
                live.timerCallback();
                live.freeRetiredRacks();
                juce::Thread::sleep (5);
            }
        };
        juce::String renderLine;
        float renderFreshVsPlay = -1.0f, renderVsPlay = -1.0f, undoneVsPlay = -1.0f, frozenVsPlay = -1.0f, freezeStems = -1.0f;
        {
            if (const auto e = bounceInsertToAudioNow (live, 5, false, renders); e.isNotEmpty())
                errors.add (name + ", Render to audio with a new instance: " + e);
            settle();
            const auto played = playOnce ("playback after Render to audio (new instance)");
            if (! played.l.empty() && ! first.l.empty())
                renderFreshVsPlay = maxDiff (played, first, fresh.l.size());
            live.undo();
            settle();
        }
        {
            if (const auto e = bounceInsertToAudioNow (live, 5, true, renders); e.isNotEmpty())
                errors.add (name + ", Render to audio: " + e);
            if (live.heldForExport())
                errors.add (name + ": the engine is still held after Render to audio");
            if (auto* p = hostedNow(); p == nullptr || p->getSampleRate() != ParityDevice::rate || p->isNonRealtime())
                errors.add (name + ": after Render to audio the plugin is not back in real time at the device's rate");
            settle();
            const auto played = playOnce ("playback after Render to audio");
            if (! played.l.empty() && ! first.l.empty())
                renderVsPlay = maxDiff (played, first, fresh.l.size());
            live.undo();
            settle();
            const auto undone = playOnce ("playback after Render to audio, undone");
            if (! undone.l.empty() && ! first.l.empty())
                undoneVsPlay = maxDiff (undone, first, fresh.l.size());
        }
        // 9. Freeze of the hosted channel (`hostedChannel`; round 190jx, the index made relative at rollup step 6: round 190jz's
        // faded audio clip moved it from 3 to 4): a stem made with a new instance first (sessionpack, no hold)
        {
            const auto freshFolder = folder.getChildFile ("FrozenFresh");
            std::vector<StandIn> freshStems;
            juce::String error;
            Audio freshStem, heldStem;
            if (! sessionpack::renderFreeze (live.getSong(), hostedChannel, ParityDevice::rate, freshFolder, freshStems, {}, error) || freshStems.empty())
                errors.add (name + ", Freeze with a new instance: " + error);
            else
                freshStem = readWav (juce::File (lynx::utf8text::toJuce (freshStems.front().path)));
            if (const auto e = freezeChannelNow (live, hostedChannel, {}, true); e.isNotEmpty())
                errors.add (name + ", Freeze: " + e);
            else
            {
                const auto& f = live.getSong().channels[(std::size_t) hostedChannel].freeze;
                if (! f.on() || f.stems.empty())
                    errors.add (name + ": Freeze left the channel unfrozen");
                else
                    heldStem = readWav (juce::File (lynx::utf8text::toJuce (f.stems.front().path)));
            }
            if (live.heldForExport())
                errors.add (name + ": the engine is still held after Freeze");
            settle();
            const auto played = playOnce ("playback of the frozen channel");
            if (! played.l.empty() && ! first.l.empty())
                frozenVsPlay = maxDiff (played, first, fresh.l.size());
            if (! freshStem.l.empty() && ! heldStem.l.empty())
                freezeStems = maxDiff (freshStem, heldStem, juce::jmin (freshStem.l.size(), heldStem.l.size()));
        }
        // 10. (round 192a) a real-time export whose plugin runs in its own process and loses it on the way: no file with a silence
        // in it, but the plugin's name; the older file stays. (The channel frozen above is played again first.)
        {
            live.undo();
            settle();
            const auto mode = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::perPlugin);
            live.reloadHostedPlugins ({ { hostedChannel, -1, -1 } });
            settle();
            const auto file = folder.getChildFile ("realtime-lost.wav");
            file.replaceWithText ("an older file");
            juce::String error;
            auto cut = false;
            if (auto* p = hostedNow(); p != nullptr && isSandboxedPlugin (*p))
            {
                ExportJob job (live, options, file);
                const auto ok = job.run ([&] (double done) {
                    live.timerCallback();
                    if (auto* now = hostedNow(); done > 0.05 && now != nullptr && ! std::exchange (cut, true))
                        cutOffSandboxedPluginForTest (*now);
                    return true;
                }, error);
                if (! cut || ok || ! error.contains (p->getName()) || file.loadFileAsString() != "an older file")
                    errors.add (name + ": a real-time export whose plugin lost its process " + (ok ? juce::String ("wrote a file") : "said \"" + error + "\"") + (cut ? "" : " (it was not cut off)"));
                else
                    say (name + ": a real-time export whose plugin lost its process stops: \"" + error + "\"");
            }
            else
                errors.add (name + ": the plugin did not load in its own process");
            setPluginSandboxMode (mode);
        }
        renderLine = name + ": Render to audio with the live instance, playback after vs before " + db (renderVsPlay) + " (with a new instance "
                     + db (renderFreshVsPlay) + "), undone " + db (undoneVsPlay) + "; Freeze with the live instance, playback of the frozen channel vs before "
                     + db (frozenVsPlay) + ", its audio vs a new instance's " + db (freezeStems);
        say (renderLine);
        // (as the export: within what two playbacks of the plugin differ by, and at most -90 dBFS for one that repeats itself)
        const auto playAllowed = juce::jmax (3.16e-5f, maxDiff (second, first, fresh.l.size()) * 2.0f);
        if (renderVsPlay < 0.0f || renderVsPlay >= playAllowed)
            errors.add (name + ": playback after Render to audio differs from playback before by " + db (renderVsPlay));
        if (undoneVsPlay < 0.0f || undoneVsPlay >= playAllowed)
            errors.add (name + ": playback after Render to audio, undone, differs from playback before by " + db (undoneVsPlay));
        if (frozenVsPlay < 0.0f || frozenVsPlay >= playAllowed)
            errors.add (name + ": playback of the frozen channel differs from playback before by " + db (frozenVsPlay));
        if (std::getenv ("LYNX_TEST_SYNTH_SEED") != nullptr && name.startsWith ("LYNX Test Synth"))
        {
            if (renderFreshVsPlay >= 0.0f && renderFreshVsPlay < 1.0e-2f)
                errors.add (name + ": Render to audio with a new instance sounds like the live one (" + db (renderFreshVsPlay) + "): the check can't tell");
            if (freezeStems >= 0.0f && freezeStems < 1.0e-2f)
                errors.add (name + ": a freeze with a new instance sounds like the live one (" + db (freezeStems) + "): the check can't tell");
        }

        live.deviceManager.removeAudioCallback (&live);
        live.deviceManager.closeAudioDevice();
        if (errors.size() > errorsBefore || first.l.empty() || second.l.empty() || held.l.empty())
            continue;

        const auto n = fresh.l.size();
        const auto heldVsPlay = maxDiff (held, first, n);
        const auto playVsPlay = maxDiff (second, first, n);
        const auto freshVsPlay = maxDiff (fresh, first, n);
        const auto stemSame = maxDiff (stemHeld, stemFresh, juce::jmax (stemHeld.l.size(), stemFresh.l.size()));
        const auto heldLevels = levels (held, first), playLevels = levels (second, first);
        // (a plugin that does not repeat itself from one playback to the next is held to that much)
        const auto allowed = juce::jmax (3.16e-5f, playVsPlay * 2.0f);
        say (name + ": export with the live instance vs playback " + db (heldVsPlay) + " (" + juce::String (lent) + " plugin(s) lent), playback after it vs before "
             + db (playVsPlay) + " (" + apart (second, first) + "), export with a new instance vs playback " + db (freshVsPlay)
             + "; 10 ms levels: export vs playback " + db (heldLevels) + ", playback vs playback " + db (playLevels) + "; insert 4's stem with / without the hold "
             + db (stemSame) + " (" + juce::String (stemLent) + " lent); at 44.1 kHz: " + juce::String (otherLent) + " lent, the plugin at "
             + juce::String (rateDuring) + " Hz during the export's hold, " + juce::String (rateAfter) + " Hz after, peak " + db (peakOf (other))
             + "; render-ahead engagements after each playback: " + aheadCounts.joinIntoString (", ")
             + "; export time with new instances " + juce::String (freshMs, 0) + " ms, with the live ones " + juce::String (heldMs, 0) + " ms" + setUpLine);
        if (heldVsPlay >= allowed)
            errors.add (name + ": the export with the live instance differs from playback by " + db (heldVsPlay));
        // (a plugin that repeats itself: the export left nothing behind that playback hears afterwards)
        if (heldVsPlay < 3.16e-5f && playVsPlay >= 3.16e-5f)
            errors.add (name + ": playback after the export differs from playback before it by " + db (playVsPlay) + " (" + apart (second, first) + ")");
        if (heldLevels >= juce::jmax (3.16e-5f, playLevels * 2.0f))
            errors.add (name + ": the export's levels differ from playback's by " + db (heldLevels));
        if (playVsPlay >= 3.16e-5f && heldVsPlay >= 3.16e-5f)
            notes.add (name + " does not repeat itself (two playbacks differ by " + db (playVsPlay) + ")");
        if (stemHeld.l.size() != stemFresh.l.size() || stemSame > 0.0f)
            errors.add (name + ": LYNX's own units render differently with a plugin lent (" + db (stemSame) + ", "
                        + juce::String ((int) stemHeld.l.size()) + " / " + juce::String ((int) stemFresh.l.size()) + " frames)");
        if (stemLent < 1)
            errors.add (name + ": the stem's export did not take the live plugin");
        if (otherLent < 1 || rateAfter != ParityDevice::rate || peakOf (other) < 1.0e-3f)
            errors.add (name + ": the export at 44.1 kHz (" + juce::String (otherLent) + " lent, the plugin back at " + juce::String (rateAfter)
                        + " Hz, peak " + db (peakOf (other)) + ")");
        // the seeded test synth: a new instance plays other pitches, so the old way can't match playback
        if (std::getenv ("LYNX_TEST_SYNTH_SEED") != nullptr && name.startsWith ("LYNX Test Synth") && freshVsPlay < 1.0e-2f)
            errors.add (name + ": a new instance renders the same as the live one (" + db (freshVsPlay) + "): the seed is not per instance");
        checked.add (name + " " + db (heldVsPlay));
    }
    ParityDevice::beforeBlock = nullptr;
    if (! errors.isEmpty())
        return "ERROR " + errors.joinIntoString ("; ");
    return "OK (export, Render to audio and Freeze with the live instances = playback: " + checked.joinIntoString (", ") + "; restored after"
           + (notes.isEmpty() ? juce::String() : "; " + notes.joinIntoString (", ")) + ")";
}
juce::String AudioEngine::rateChangeSelfTest (const juce::String& pluginFile, const std::function<void (const juce::String&)>& log)
{
    PluginHost host (false);
    host.addPluginFile (juce::File (pluginFile));
    std::optional<juce::PluginDescription> type;
    for (const auto& t : host.getKnownPlugins().getTypes())
        if (t.isInstrument && ! type)
            type = t;
    if (! type)
        return "ERROR no instrument in " + pluginFile;
    setPluginSandboxAlerts (false);
    // the frequency of the left channel's zero crossings (one sine note) over its second half
    const auto hz = [] (const std::vector<float>& x, double rate) {
        int crossings = 0;
        std::size_t first = 0, last = 0;
        for (std::size_t i = x.size() / 2 + 1; i < x.size(); ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f)
            {
                if (crossings++ == 0)
                    first = i;
                last = i;
            }
        return crossings > 1 ? (crossings - 1) * rate / (double) (last - first) : 0.0;
    };
    juce::StringArray errors, lines;
    for (const auto separate : { false, true })
        for (const auto& [from, to] : { std::pair { 48000.0, 44100.0 }, std::pair { 44100.0, 48000.0 } })
        {
            const auto what = juce::String (separate ? "separate process" : "in process") + ", " + juce::String (from / 1000.0, 1) + " -> "
                              + juce::String (to / 1000.0, 1) + " kHz";
            juce::String error;
            auto instance = separate ? createSandboxedPlugin (*type, from, 512, {}, error) : host.getFormats().createPluginInstance (*type, from, 512, error);
            if (instance == nullptr)
            {
                errors.add (what + ": the plugin did not open (" + error + ")");
                continue;
            }
            preparePlugin (*instance, from, 512);
            PluginInstrument instrument (std::move (instance), 512);
            const auto play = [&instrument] (double rate) {
                std::vector<float> l ((std::size_t) rate), r ((std::size_t) rate);
                instrument.noteOn (69, 0.9f);
                for (std::size_t at = 0; at < l.size(); at += 512)
                    instrument.render (l.data() + at, r.data() + at, (int) std::min<std::size_t> (512, l.size() - at), 1.0f, 1.0f);
                instrument.allNotesOff();
                std::vector<float> tail (4096), tailR (4096);
                instrument.render (tail.data(), tailR.data(), 512, 1.0f, 1.0f);
                return l;
            };
            const auto before = hz (play (from), from);
            const auto changed = instrument.changeRate (to);
            // (round 192a: one in a separate process is set up there meanwhile and is silent live; this plays a second of audio in
            // no time, so it waits first, as an export does)
            for (int i = 0; i < 5000 && pluginSetUp (instrument.getInstance()) == PluginSetUp::waiting; ++i)
                juce::Thread::sleep (1);
            const auto after = hz (play (to), to);
            lines.add (what + ": " + juce::String (before, 2) + " Hz, then " + juce::String (after, 2) + " Hz");
            if (log)
                log (lines[lines.size() - 1]);
            if (! changed || before < 100.0 || std::abs (after / before - 1.0) > 0.003)
                errors.add (what + ": " + juce::String (before, 2) + " Hz before, " + juce::String (after, 2) + " Hz at the new rate"
                            + (changed ? juce::String() : juce::String (" (the rate was refused)")));
        }
    if (! errors.isEmpty())
        return "ERROR " + errors.joinIntoString ("; ");
    return "OK (" + lines.joinIntoString ("; ") + ")";
}
} // namespace lynx
