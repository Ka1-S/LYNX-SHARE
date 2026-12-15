// Round 190wy (audit 0.1.35 Wave 6), lane F: headless measuring routes (see AuditW6.h). Owned by lane F only.
//
// Every route plays the real live engine (AudioEngine) on an in-process "loopback" audio device of this file: its
// callbacks come from its own thread at a chosen pace (real time or faster), its two inputs carry what the engine put on
// output 1 one block + `extra` samples earlier (a digital loopback cable: round trip = block + extra samples), and it
// logs, per callback, the device frame, the wall time and the transport's position. No driver, no window, no network.
//
//   LYNX --recaccuracy out.json [--quick]          audio recording placement through the loopback: plain, punch in/out,
//                                                  loop recording (take passes), count-in, a driver that reports no
//                                                  latency + the latency ping; 44.1 / 48 kHz x 64 / 256 / 1024 (+96 kHz)
//   LYNX --recchild <folder> [seconds]             records the loopback in real time until killed (kill -9 test); writes
//                                                  <folder>/child-progress.txt
//   LYNX --recrecover <folder> out.json            after the kill: the take file as left on disk (header vs bytes), then
//                                                  the engine's crash recovery (journal -> repaired WAV -> placed clip) and
//                                                  the recovered clip's click placement
//   LYNX --midiintiming out.json [--notes N]       timestamped notes injected through the engine's MIDI input handler
//                                                  (the device callback's path: AudioEngine::injectMidiInput) while it
//                                                  records in real time at 64 / 256 / 1024 samples: note time error vs
//                                                  the render clock, velocity, note-off pairing
//   ... --midiintiming out.json --port NAME        (round 190zm) the same through a real MIDI port pair (loopMIDI): sent on
//                                                  the output NAME, received from the input NAME (JUCE's MidiInput, its
//                                                  time stamps) into the engine's MIDI device callback; plus the port's own
//                                                  latency / jitter per message and a CC 1 ramp (values, order, timing)
//   LYNX --metrotiming out.json                    metronome clicks vs the beat grid and count-in lengths (live engine)
//   LYNX --linkprobe out.tsv [seconds] [tempoAt]   LYNX's Link (engine/AbletonLink, as the engine drives it: beginBlock per
//                                                  simulated 64-frame callback at 48 kHz, real time) against a peer in
//                                                  another process (linkpeer); logs per block the steady_clock time of the
//                                                  block's end, LYNX's beat there, the session tempo and the peers. At
//                                                  `tempoAt` s LYNX's project tempo becomes 110 BPM (propagation the other way)
//
// Routes are audit tools: they change no app behaviour and write only where they are told to (the profile is the
// caller's LYNX_PROFILE_DIR).

#include "engine/AuditW6.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <numeric>
#include <thread>
#include <vector>

#include "core/MetronomeVoice.h"
#include "core/Song.h"
#include "core/TakeRecording.h"
#include "engine/AbletonLink.h"
#include "engine/AudioEngine.h"
#include "engine/Metronome.h"

namespace lynx::auditw6
{
namespace
{
using Clock = std::chrono::steady_clock;

// ---------------------------------------------------------------------------------------------------------------------
// the loopback device
struct Cfg
{
    double rate = 48000.0;
    int block = 256;
    int extra = 37;          // samples of the "cable" beyond one block
    int repIn = 0, repOut = 0; // what the driver reports
    int inputs = 2;
    double speed = 4.0;      // x real time (1 = real time)
};
Cfg cfg;

struct BlockLog
{
    juce::int64 frame = 0;
    double pos = 0.0, countIn = 0.0;
    bool playing = false, recording = false;
    double wallMs = 0.0;
};

struct Shared
{
    std::vector<float> hist; // output 1 (the Master's left), every frame since the device opened
    std::vector<BlockLog> log;
    std::atomic<juce::int64> frames { 0 };
    std::atomic<int> lateBlocks { 0 };
    double t0Ms = 0.0; // wall time of frame 0
    std::atomic<AudioEngine*> engine { nullptr };
    void reset (double seconds)
    {
        hist.clear();
        hist.reserve ((std::size_t) (cfg.rate * seconds) + 8192);
        log.clear();
        log.reserve ((std::size_t) (cfg.rate * seconds / juce::jmax (16, cfg.block)) + 64);
        frames = 0;
        lateBlocks = 0;
    }
};
Shared shared;

struct LoopDevice final : juce::AudioIODevice, private juce::Thread
{
    LoopDevice() : juce::AudioIODevice ("W6F loop device", "W6F loopback"), juce::Thread ("W6F loop device") {}
    ~LoopDevice() override { close(); }

    juce::StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }
    juce::StringArray getInputChannelNames() override { return cfg.inputs > 0 ? juce::StringArray ("In 1", "In 2") : juce::StringArray(); }
    juce::Array<double> getAvailableSampleRates() override { return { cfg.rate }; }
    juce::Array<int> getAvailableBufferSizes() override { return { cfg.block }; }
    int getDefaultBufferSize() override { return cfg.block; }
    juce::String open (const juce::BigInteger& ins, const juce::BigInteger& outs, double, int) override
    {
        close();
        outsNow = outs;
        outsNow.setRange (2, juce::jmax (0, outsNow.getHighestBit() - 1), false);
        insNow = ins;
        insNow.setRange (cfg.inputs, juce::jmax (0, insNow.getHighestBit() + 1 - cfg.inputs), false);
        data.setSize (2, cfg.block);
        input.setSize (2, cfg.block);
        opened = true;
        startThread (juce::Thread::Priority::highest);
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
    int getCurrentBufferSizeSamples() override { return cfg.block; }
    double getCurrentSampleRate() override { return cfg.rate; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return outsNow; }
    juce::BigInteger getActiveInputChannels() const override { return insNow; }
    int getOutputLatencyInSamples() override { return cfg.repOut; }
    int getInputLatencyInSamples() override { return cfg.repIn; }

private:
    void run() override
    {
        const auto D = cfg.block;
        const auto delay = (juce::int64) D + cfg.extra;
        shared.t0Ms = juce::Time::getMillisecondCounterHiRes();
        const auto t0 = Clock::now();
        while (! threadShouldExit())
        {
            const auto F = shared.frames.load();
            for (int i = 0; i < D; ++i)
            {
                const auto n = F + i - delay;
                const auto v = n >= 0 && n < (juce::int64) shared.hist.size() ? shared.hist[(std::size_t) n] : 0.0f;
                input.setSample (0, i, v);
                input.setSample (1, i, v);
            }
            BlockLog b;
            b.frame = F;
            b.wallMs = juce::Time::getMillisecondCounterHiRes();
            if (auto* e = shared.engine.load())
            {
                const auto& t = e->getTransport();
                b.pos = t.positionTicks.load();
                b.countIn = t.countIn.load();
                b.playing = t.playing.load();
                b.recording = t.recording.load();
            }
            {
                const juce::ScopedLock sl (callbackLock);
                if (callback != nullptr)
                {
                    const float* in[2] = { input.getReadPointer (0), input.getReadPointer (1) };
                    callback->audioDeviceIOCallbackWithContext (in, insNow.countNumberOfSetBits(), data.getArrayOfWritePointers(), 2, D, {});
                }
                else
                    data.clear();
            }
            if (shared.hist.size() + (std::size_t) D <= shared.hist.capacity())
                shared.hist.insert (shared.hist.end(), data.getReadPointer (0), data.getReadPointer (0) + D);
            if (shared.log.size() < shared.log.capacity())
                shared.log.push_back (b);
            shared.frames.store (F + D);
            // pacing: frame F + D is due at t0 + (F + D) / rate / speed
            const auto due = t0 + std::chrono::duration_cast<Clock::duration> (std::chrono::duration<double> ((double) (F + D) / cfg.rate / cfg.speed));
            const auto now = Clock::now();
            if (now < due)
                std::this_thread::sleep_until (due);
            else if (now - due > std::chrono::duration<double> ((double) D / cfg.rate / cfg.speed))
                shared.lateBlocks.fetch_add (1);
        }
    }

    juce::BigInteger outsNow, insNow;
    juce::AudioBuffer<float> data, input;
    juce::CriticalSection callbackLock;
    juce::AudioIODeviceCallback* callback = nullptr;
    bool opened = false;
};

struct LoopType final : juce::AudioIODeviceType
{
    LoopType() : juce::AudioIODeviceType ("W6F loopback") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool input) const override
    {
        return input && cfg.inputs == 0 ? juce::StringArray() : juce::StringArray ("W6F loop device");
    }
    int getDefaultDeviceIndex (bool input) const override { return input && cfg.inputs == 0 ? -1 : 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool input) const override { return d != nullptr && (! input || cfg.inputs > 0) ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
    {
        return out == "W6F loop device" || out.isEmpty() ? new LoopDevice() : nullptr;
    }
};

// the engine plays on the loop device (its callback registered through openStandInDevice, then the type switched)
juce::String openOnLoop (AudioEngine& e)
{
    auto& dm = e.getDeviceManager();
    dm.addAudioDeviceType (std::make_unique<LoopType>());
    if (const auto err = e.openStandInDevice (cfg.rate, cfg.block); err.isNotEmpty())
        return "standin: " + err;
    dm.setCurrentAudioDeviceType ("W6F loopback", true);
    auto setup = dm.getAudioDeviceSetup();
    setup.outputDeviceName = "W6F loop device";
    setup.inputDeviceName = cfg.inputs > 0 ? "W6F loop device" : juce::String();
    setup.sampleRate = cfg.rate;
    setup.bufferSize = cfg.block;
    setup.useDefaultInputChannels = false;
    setup.inputChannels.clear();
    if (cfg.inputs > 0)
        setup.inputChannels.setRange (0, cfg.inputs, true);
    setup.useDefaultOutputChannels = false;
    setup.outputChannels.clear();
    setup.outputChannels.setRange (0, 2, true);
    if (const auto err = dm.setAudioDeviceSetup (setup, true); err.isNotEmpty())
        return "setup: " + err;
    auto* d = dm.getCurrentAudioDevice();
    if (d == nullptr || d->getName() != "W6F loop device")
        return "the loop device did not open (" + (d != nullptr ? d->getName() : juce::String ("none")) + ")";
    return {};
}

void pump (AudioEngine& e, int times, int ms = 10)
{
    for (int i = 0; i < times; ++i)
    {
        e.timerCallbackForTests();
        juce::Thread::sleep (ms);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// small JSON / statistics helpers
juce::var obj() { return juce::var (new juce::DynamicObject()); }
void put (juce::var& o, const juce::String& k, const juce::var& v) { o.getDynamicObject()->setProperty (k, v); }
juce::var arr (const std::vector<double>& v, int maxItems = 64)
{
    juce::Array<juce::var> a;
    for (std::size_t i = 0; i < v.size() && (int) i < maxItems; ++i)
        a.add (std::round (v[i] * 1000.0) / 1000.0);
    return a;
}
double pct (std::vector<double> v, double p)
{
    if (v.empty())
        return 0.0;
    std::sort (v.begin(), v.end());
    const auto k = juce::jlimit<std::size_t> (0, v.size() - 1, (std::size_t) std::llround (p / 100.0 * (double) (v.size() - 1)));
    return v[k];
}
juce::var stats (const std::vector<double>& v)
{
    auto o = obj();
    put (o, "n", (int) v.size());
    if (v.empty())
        return o;
    std::vector<double> a;
    for (auto x : v)
        a.push_back (std::abs (x));
    const auto mean = std::accumulate (v.begin(), v.end(), 0.0) / (double) v.size();
    put (o, "mean", mean);
    put (o, "median", pct (v, 50));
    put (o, "min", *std::min_element (v.begin(), v.end()));
    put (o, "max", *std::max_element (v.begin(), v.end()));
    put (o, "abs_median", pct (a, 50));
    put (o, "abs_p99", pct (a, 99));
    put (o, "abs_max", *std::max_element (a.begin(), a.end()));
    std::vector<double> dev;
    const auto med = pct (v, 50);
    for (auto x : v)
        dev.push_back (std::abs (x - med));
    put (o, "jitter_p99_about_median", pct (dev, 99));
    return o;
}

bool writeJson (const juce::File& f, const juce::var& v)
{
    f.getParentDirectory().createDirectory();
    return f.replaceWithText (juce::JSON::toString (v, false, 6));
}

// ---------------------------------------------------------------------------------------------------------------------
// recording accuracy
juce::File writeClicks (const juce::File& folder, double rate, int beats)
{
    const auto clickFile = folder.getChildFile ("clicks-" + juce::String ((int) rate) + ".wav");
    if (clickFile.existsAsFile())
        return clickFile;
    takes::WavTakeWriter w;
    w.open (clickFile.getFullPathName().toStdString(), rate, 1, takes::SampleFormat::float32);
    const auto total = (juce::int64) std::llround ((double) beats * rate / 2.0);
    std::vector<float> block (4096);
    for (juce::int64 at = 0; at < total; at += (juce::int64) block.size())
    {
        std::fill (block.begin(), block.end(), 0.0f);
        for (int k = 0; k < (int) block.size(); ++k)
        {
            const auto f = at + k;
            const auto beat = (juce::int64) std::floor ((double) f / (rate / 2.0));
            const auto rel = f - (juce::int64) std::llround ((double) beat * rate / 2.0);
            static constexpr float shape[] { 0.25f, 0.75f, 1.0f, 0.75f, 0.25f };
            if (rel >= 0 && rel < 5)
                block[(std::size_t) k] = 0.5f * shape[rel];
        }
        const float* d[] { block.data() };
        w.write (d, (int) std::min<juce::int64> ((juce::int64) block.size(), total - at));
    }
    w.close();
    return clickFile;
}

Song clickSong (const juce::File& clicks, int beats, int mode)
{
    Song song = Song::makeDefault();
    song.bpm = 120.0;
    song.mode = PlayMode::song;
    song.playlist.clear();
    for (auto& p : song.patterns)
        p.notes.clear();
    ChannelDef c;
    c.name = "Clicks";
    c.instrument = InstrumentKind::audioClip;
    c.samplePath = clicks.getFullPathName().toStdString();
    c.mixerTrack = 0;
    c.volume = 1.0f;
    song.channels.push_back (c);
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = (int) song.channels.size() - 1;
    clip.track = 0;
    clip.start = 0;
    clip.length = (std::int64_t) beats * ppq;
    song.playlist.push_back (clip);
    if (mode == 1) // loop recording over bars 2-3
    {
        song.loopStart = 4 * ppq;
        song.loopEnd = 12 * ppq;
    }
    else if (mode == 2) // punch in/out on bars 3-4
    {
        song.loopStart = 8 * ppq;
        song.loopEnd = 16 * ppq;
    }
    if (song.mixer.size() > 1)
    {
        song.mixer[1].name = "Loop In";
        song.mixer[1].monitor = InputMonitor::off;
        song.mixer[1].recordSource = RecordSource::externalInput;
    }
    return song;
}

// the recorded clicks of every take clip against the beat grid (as --rectest), plus what each clip covers
juce::var analyseTakes (const Song& s, double rate, std::vector<double>& errorsOut, int& clicksOut)
{
    auto out = obj();
    const auto tps = s.bpm * ppq / (60.0 * rate);
    juce::Array<juce::var> clipsJ;
    int take = -1;
    for (int ch = 0; ch < (int) s.channels.size(); ++ch)
        if (s.channels[(std::size_t) ch].instrument == InstrumentKind::audioClip && s.channels[(std::size_t) ch].name != "Clicks")
            take = ch;
    if (take < 0)
    {
        put (out, "take", "none");
        return out;
    }
    std::vector<std::vector<float>> audio;
    double takeRate = 0.0;
    const auto& path = s.channels[(std::size_t) take].samplePath;
    takes::readWav (path, audio, &takeRate);
    const auto frames = audio.empty() ? (juce::int64) 0 : (juce::int64) audio[0].size();
    put (out, "take_frames", (juce::int64) frames);
    put (out, "take_rate", takeRate);
    float top = 0.0f;
    if (! audio.empty())
        for (auto x : audio[0])
            top = std::max (top, std::abs (x));
    put (out, "take_peak", top);
    std::vector<juce::int64> peaks;
    if (! audio.empty() && top > 0.0f)
        for (juce::int64 f = 1; f + 1 < frames; ++f)
        {
            const auto x = std::abs (audio[0][(std::size_t) f]);
            if (x > 0.5f * top && x >= std::abs (audio[0][(std::size_t) f - 1]) && x > std::abs (audio[0][(std::size_t) f + 1])
                && (peaks.empty() || f - peaks.back() > (juce::int64) (rate / 8)))
                peaks.push_back (f);
        }
    put (out, "clicks_in_file", (int) peaks.size());
    int clips = 0, checked = 0;
    for (const auto& c : s.playlist)
    {
        if (c.kind != ClipKind::audio || c.channel != take)
            continue;
        ++clips;
        const auto skip = ((double) c.offset + (double) c.offsetFraction) / tps;
        int here = 0;
        std::vector<double> errs;
        for (const auto f : peaks)
        {
            const auto intoClip = (double) f - skip;
            if (intoClip < 0.0 || intoClip * tps >= (double) c.length)
                continue;
            const auto songTick = (double) c.start + intoClip * tps - 2.0 * tps;
            const auto beat = std::round (songTick / ppq) * ppq;
            const auto error = (songTick - beat) / tps;
            errs.push_back (error);
            errorsOut.push_back (error);
            ++here;
            ++checked;
        }
        auto cj = obj();
        put (cj, "track", c.track);
        put (cj, "start", (juce::int64) c.start);
        put (cj, "end", (juce::int64) (c.start + c.length));
        put (cj, "offset", (juce::int64) c.offset);
        put (cj, "offset_fraction", c.offsetFraction);
        put (cj, "muted", c.muted);
        put (cj, "clicks", here);
        put (cj, "error_samples", stats (errs));
        clipsJ.add (cj);
    }
    clicksOut = checked;
    put (out, "clips", clipsJ);
    put (out, "clip_count", clips);
    return out;
}

// the output's click pulses (the reference) on the song grid, through the device's block log: proves the clip plays
// its clicks on the beats (so the take's error is the recording's)
juce::var analyseOutput (double rate, double bpm)
{
    const auto tps = bpm * ppq / (60.0 * rate);
    const auto& h = shared.hist;
    const auto& L = shared.log;
    float top = 0.0f;
    for (auto x : h)
        top = std::max (top, std::abs (x));
    std::vector<double> errs;
    std::size_t k = 0;
    juce::int64 last = -100000;
    for (juce::int64 f = 1; f + 1 < (juce::int64) h.size(); ++f)
    {
        const auto x = std::abs (h[(std::size_t) f]);
        if (top <= 0.0f || ! (x > 0.5f * top && x >= std::abs (h[(std::size_t) f - 1]) && x > std::abs (h[(std::size_t) f + 1])) || f - last < (juce::int64) (rate / 8))
            continue;
        last = f;
        while (k + 1 < L.size() && L[k + 1].frame <= f)
            ++k;
        if (k + 1 >= L.size() || ! L[k].playing || ! L[k + 1].playing)
            continue;
        const auto expectNext = L[k].pos + (double) (L[k + 1].frame - L[k].frame) * tps;
        if (std::abs (L[k + 1].pos - expectNext) > 0.01) // (a jump / loop wrap inside this block: no mapping)
            continue;
        const auto tick = L[k].pos + (double) (f - L[k].frame) * tps - 2.0 * tps;
        const auto beat = std::round (tick / ppq) * ppq;
        errs.push_back ((tick - beat) / tps);
    }
    return stats (errs);
}

struct RecCase
{
    juce::String name;
    double rate;
    int block;
    int mode; // 0 plain, 1 loop, 2 punch, 3 count-in, 4 ping (driver reports 0)
    double seconds;
};

juce::var runRecCase (const RecCase& c, const juce::File& base)
{
    auto r = obj();
    put (r, "case", c.name);
    put (r, "rate", c.rate);
    put (r, "block", c.block);
    cfg.rate = c.rate;
    cfg.block = c.block;
    cfg.extra = 37;
    cfg.inputs = 2;
    cfg.speed = 4.0;
    const auto trueRoundTrip = c.block + cfg.extra;
    cfg.repOut = c.mode == 4 ? 0 : cfg.extra / 2;
    cfg.repIn = c.mode == 4 ? 0 : trueRoundTrip - cfg.repOut;
    put (r, "true_round_trip_samples", trueRoundTrip);
    put (r, "reported_in_out", juce::String (cfg.repIn) + "+" + juce::String (cfg.repOut));
    shared.reset (c.seconds + 20.0);
    const auto folder = base.getChildFile (c.name);
    folder.deleteRecursively();
    folder.createDirectory();
    const auto beats = (int) std::ceil (c.seconds * 2.0) + 16;
    const auto clicks = writeClicks (base, c.rate, 160);
    AudioEngine e (false);
    shared.engine = &e;
    struct Detach
    {
        ~Detach() { shared.engine = nullptr; }
    } detach;
    if (const auto err = openOnLoop (e); err.isNotEmpty())
    {
        put (r, "error", err);
        return r;
    }
    e.setSong (clickSong (clicks, juce::jmin (beats, 150), c.mode));
    pump (e, 20);
    const auto in = e.openAudioInput ("W6F loop device");
    put (r, "input_issue", (int) in.issue);
    e.setInsertInput (1, 0, false);
    auto rs = e.getRecordingSettings();
    rs.format = takes::SampleFormat::float32;
    rs.useMeasured = c.mode == 4;
    rs.measured.clear();
    rs.manualOffset = 0;
    e.setRecordingSettings (rs);
    e.setRecordingTarget (folder.getChildFile ("Recorded"), "w6f");
    pump (e, 5);
    if (c.mode == 4)
    {
        const auto perr = e.startLatencyPing();
        put (r, "ping_start_error", perr);
        const auto since = juce::Time::getMillisecondCounter();
        while (e.isPinging() && juce::Time::getMillisecondCounter() - since < 30000)
            pump (e, 1);
        const auto pr = e.finishLatencyPing();
        auto pj = obj();
        put (pj, "ok", pr.ok);
        put (pj, "samples", pr.samples);
        put (pj, "spread", pr.spread);
        put (pj, "found", pr.found);
        put (pj, "sent", pr.sent);
        put (pj, "problem", juce::String (pr.problem));
        put (pj, "error_vs_true_samples", pr.samples - trueRoundTrip);
        put (r, "ping", pj);
    }
    const auto lat = e.currentLatency();
    put (r, "compensation_samples", lat.total());
    put (r, "compensation_minus_true", lat.total() - trueRoundTrip);
    e.setInsertArmed (1, true);
    auto o = e.getRecordOptions();
    o.recordAudio = true;
    o.recordNotes = true;
    o.countInBars = c.mode == 3 ? 1 : 0;
    o.waitForInput = false;
    o.punchLoopRegion = c.mode == 2;
    o.preRollBars = c.mode == 2 ? 1 : 0;
    o.postRollBars = c.mode == 2 ? 1 : 0;
    o.loopRecord = true;
    o.mode = RecordMode::overdub;
    o.askWhatToRecord = false;
    e.setRecordOptions (o);
    e.getTransport().metronome.store (false); // (the count-in clicks anyway; off after it, so the take holds the pulses only)
    e.stop();
    e.rewind();
    pump (e, 3);
    e.setRecording (true);
    pump (e, 3);
    const auto startFrame = shared.frames.load();
    e.startPlayback();
    const auto want = (juce::int64) (c.seconds * c.rate);
    const auto since = juce::Time::getMillisecondCounter();
    bool stoppedByPostRoll = false;
    while (juce::Time::getMillisecondCounter() - since < 180000)
    {
        pump (e, 1, 5);
        const auto done = shared.frames.load() - startFrame;
        if (c.mode == 2 && done > (juce::int64) c.rate && ! e.getTransport().playing.load() && ! e.isCountingIn())
        {
            stoppedByPostRoll = true;
            break;
        }
        if (done >= want)
            break;
    }
    put (r, "audio_seconds_played", (double) (shared.frames.load() - startFrame) / c.rate);
    if (c.mode == 2)
        put (r, "stopped_by_post_roll", stoppedByPostRoll);
    e.stop();
    pump (e, 30);
    e.setRecording (false);
    pump (e, 10);
    put (r, "lost_frames", (juce::int64) e.getLostRecordingFrames());
    put (r, "recording_error", e.getLastRecordingError());
    put (r, "late_device_blocks", shared.lateBlocks.load());
    e.closeStandInDevice();
    const auto& s = e.getSong();
    std::vector<double> errs;
    int checked = 0;
    auto takesJ = analyseTakes (s, c.rate, errs, checked);
    put (r, "takes", takesJ);
    put (r, "clicks_checked", checked);
    put (r, "placement_error_samples", stats (errs));
    put (r, "output_reference_error_samples", analyseOutput (c.rate, 120.0));
    // per mode checks
    const auto tps = 120.0 * ppq / (60.0 * c.rate);
    juce::StringArray fails;
    double worst = 0.0;
    for (auto x : errs)
        worst = std::max (worst, std::abs (x));
    if (checked == 0)
        fails.add ("no click recorded");
    if (worst > 0.5)
        fails.add ("placement error " + juce::String (worst, 3) + " samples");
    if (e.getLostRecordingFrames() != 0)
        fails.add ("lost frames");
    auto isTake = [&s] (const Clip& clip) {
        return clip.kind == ClipKind::audio && clip.channel >= 0 && clip.channel < (int) s.channels.size()
               && s.channels[(std::size_t) clip.channel].name != "Clicks";
    };
    int clipCount = 0;
    juce::Array<juce::var> passes;
    for (const auto& clip : s.playlist)
        if (isTake (clip))
        {
            ++clipCount;
            passes.add (juce::String ((juce::int64) clip.start) + "-" + juce::String ((juce::int64) (clip.start + clip.length)));
        }
    if (c.mode == 2)
    {
        bool exact = false;
        for (const auto& clip : s.playlist)
            if (isTake (clip))
                exact = clip.start == s.loopStart && clip.start + clip.length == s.loopEnd;
        put (r, "punch_clip_equals_range", exact);
        put (r, "punch_clip_range_ticks", passes.isEmpty() ? juce::var() : juce::var (passes[0]));
        if (! exact || clipCount != 1)
            fails.add ("punch clip != range");
        if (checked != 8)
            fails.add ("punch clicks " + juce::String (checked) + " (8 expected)");
    }
    if (c.mode == 1)
    {
        // passes: every pass's clip covers the loop region (the first may start at the region start after pre-roll)
        int inside = 0;
        for (const auto& clip : s.playlist)
            if (isTake (clip))
                inside += (clip.start == s.loopStart && clip.start + clip.length <= s.loopEnd) ? 1 : 0;
        put (r, "loop_passes", clipCount);
        put (r, "loop_passes_starting_at_region", inside);
        put (r, "loop_region", juce::String ((juce::int64) s.loopStart) + "-" + juce::String ((juce::int64) s.loopEnd));
    }
    put (r, "clip_ranges_ticks", passes);
    if (c.mode == 3)
    {
        // the count-in as the audio thread counted it: the first block that counted, its ticks left, the block that played
        double first = -1.0;
        juce::int64 firstFrame = -1, playFrame = -1;
        for (std::size_t k = 0; k < shared.log.size(); ++k)
        {
            const auto& b = shared.log[k];
            if (firstFrame < 0 && b.countIn > 0.0 && ! b.playing)
            {
                first = b.countIn;
                firstFrame = b.frame;
            }
            if (firstFrame >= 0 && playFrame < 0 && b.playing)
                playFrame = b.frame;
        }
        const auto expect = 4.0 * ppq; // 1 bar of 4/4
        put (r, "countin_ticks_at_first_block", first);
        put (r, "countin_expected_ticks", expect);
        put (r, "countin_error_samples", first < 0.0 ? juce::var() : juce::var ((first - expect) / tps));
        put (r, "countin_blocks_frames", juce::String (firstFrame) + " -> " + juce::String (playFrame));
        if (first < 0.0 || std::abs (first - expect) / tps > 1.0)
            fails.add ("count-in length");
    }
    if (c.mode == 4)
        if (const auto* p = r.getProperty ("ping", {}).getDynamicObject(); p == nullptr || ! (bool) p->getProperty ("ok"))
            fails.add ("ping failed");
    put (r, "fails", fails.joinIntoString ("; "));
    put (r, "result", fails.isEmpty() ? "OK" : "FAIL");
    folder.getChildFile ("Recorded").deleteRecursively(); // (WAVs are not kept)
    return r;
}

int runRecAccuracy (const juce::File& out, bool quick)
{
    const auto base = out.getSiblingFile (out.getFileNameWithoutExtension() + "-work");
    base.createDirectory();
    std::vector<RecCase> cases;
    const double rates[] = { 44100.0, 48000.0 };
    const int blocks[] = { 64, 256, 1024 };
    const char* names[] = { "plain", "loop", "punch", "countin", "ping" };
    const double secs[] = { 10.0, 16.0, 14.0, 8.0, 8.0 };
    for (auto rate : rates)
        for (auto block : blocks)
            for (int m = 0; m < 5; ++m)
            {
                if (quick && (block != 256 || rate != 48000.0))
                    continue;
                cases.push_back ({ juce::String (names[m]) + "-" + juce::String ((int) rate) + "-" + juce::String (block), rate, block, m, secs[m] });
            }
    if (! quick)
    {
        cases.push_back ({ "plain-96000-256", 96000.0, 256, 0, 8.0 });
        cases.push_back ({ "punch-96000-512", 96000.0, 512, 2, 14.0 });
    }
    auto root = obj();
    put (root, "tool", "LYNX --recaccuracy (src/engine/AuditW6F.cpp, round 190wy)");
    put (root, "method", "live AudioEngine on an in-process loopback device (output 1 -> inputs 1-2, one block + 37 samples later); "
                         "a click on every beat (5-sample pulse, peak at +2) from an audio clip on the Master; insert 1 records input 1 "
                         "(External input only, monitor off); each recorded click's song position (clip start/offset) vs its beat");
    put (root, "date", juce::Time::getCurrentTime().toISO8601 (true));
    juce::Array<juce::var> results;
    int fails = 0;
    for (const auto& c : cases)
    {
        auto r = runRecCase (c, base);
        fails += r.getProperty ("result", "") == juce::var ("OK") ? 0 : 1;
        std::printf ("%s %s worst %.3f clicks %d %s\n", c.name.toRawUTF8(), r.getProperty ("result", "?").toString().toRawUTF8(),
                     (double) r.getProperty ("placement_error_samples", {}).getProperty ("abs_max", -1.0), (int) r.getProperty ("clicks_checked", 0),
                     r.getProperty ("fails", "").toString().toRawUTF8());
        std::fflush (stdout);
        results.add (r);
        put (root, "cases", results);
        put (root, "failed_cases", fails);
        writeJson (out, root);
    }
    return fails == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------------------------------------------------------
// kill -9 during a recording
int runRecChild (const juce::File& folder, double maxSeconds)
{
    folder.createDirectory();
    cfg.rate = 48000.0;
    cfg.block = 256;
    cfg.extra = 37;
    cfg.inputs = 2;
    cfg.speed = 1.0;
    cfg.repOut = 18;
    cfg.repIn = cfg.block + cfg.extra - cfg.repOut;
    shared.reset (maxSeconds + 10.0);
    const auto clicks = writeClicks (folder, cfg.rate, 160);
    AudioEngine e (false);
    shared.engine = &e;
    if (const auto err = openOnLoop (e); err.isNotEmpty())
    {
        folder.getChildFile ("child-progress.txt").replaceWithText ("error=" + err + "\n");
        return 1;
    }
    e.setSong (clickSong (clicks, 150, 0));
    pump (e, 20);
    e.openAudioInput ("W6F loop device");
    e.setInsertInput (1, 0, false);
    auto rs = e.getRecordingSettings();
    rs.format = takes::SampleFormat::pcm24; // (the default format)
    rs.useMeasured = false;
    e.setRecordingSettings (rs);
    e.setRecordingTarget (folder.getChildFile ("Recorded"), "w6fkill");
    e.setInsertArmed (1, true);
    auto o = e.getRecordOptions();
    o.recordAudio = true;
    o.countInBars = 0;
    o.waitForInput = false;
    o.punchLoopRegion = false;
    o.preRollBars = o.postRollBars = 0;
    o.askWhatToRecord = false;
    e.setRecordOptions (o);
    e.stop();
    e.rewind();
    pump (e, 3);
    e.setRecording (true);
    pump (e, 3);
    const auto startFrame = shared.frames.load();
    e.startPlayback();
    const auto since = juce::Time::getMillisecondCounter();
    int n = 0;
    while (juce::Time::getMillisecondCounter() - since < (juce::uint32) (maxSeconds * 1000.0))
    {
        pump (e, 1, 10);
        if (++n % 10 == 0)
            folder.getChildFile ("child-progress.txt")
                .replaceWithText ("frames=" + juce::String (shared.frames.load() - startFrame) + "\nms=" + juce::String (juce::Time::getMillisecondCounter() - since)
                                  + "\nlost=" + juce::String (e.getLostRecordingFrames()) + "\nerror=" + e.getLastRecordingError() + "\n");
    }
    // (not killed in time: end normally)
    e.stop();
    pump (e, 30);
    e.setRecording (false);
    e.closeStandInDevice();
    shared.engine = nullptr;
    return 2;
}

juce::var wavOnDisk (const juce::File& wav)
{
    auto o = obj();
    put (o, "file", wav.getFileName());
    juce::MemoryBlock mb;
    wav.loadFileAsData (mb);
    const auto* p = static_cast<const unsigned char*> (mb.getData());
    const auto size = (juce::int64) mb.getSize();
    put (o, "file_bytes", size);
    auto u32 = [p] (juce::int64 at) { return (juce::uint32) p[at] | ((juce::uint32) p[at + 1] << 8) | ((juce::uint32) p[at + 2] << 16) | ((juce::uint32) p[at + 3] << 24); };
    auto u16 = [p] (juce::int64 at) { return (int) p[at] | ((int) p[at + 1] << 8); };
    if (size < 44 || std::memcmp (p, "RIFF", 4) != 0 || std::memcmp (p + 8, "WAVE", 4) != 0)
    {
        put (o, "valid_header", false);
        return o;
    }
    put (o, "riff_size_field", (juce::int64) u32 (4));
    juce::int64 at = 12;
    int channels = 0, bits = 0;
    while (at + 8 <= size)
    {
        const auto id = juce::String::fromUTF8 ((const char*) p + at, 4);
        const auto len = (juce::int64) u32 (at + 4);
        if (id == "fmt ")
        {
            channels = u16 (at + 10);
            bits = u16 (at + 22);
            put (o, "sample_rate", (int) u32 (at + 12));
        }
        if (id == "data")
        {
            const auto bytesPerFrame = juce::jmax (1, channels * bits / 8);
            const auto avail = size - (at + 8);
            put (o, "valid_header", true);
            put (o, "channels", channels);
            put (o, "bits", bits);
            put (o, "data_size_field", len);
            put (o, "frames_by_header", len / bytesPerFrame);
            put (o, "frames_in_file", avail / bytesPerFrame);
            put (o, "frames_after_header_count", (avail - len) / bytesPerFrame);
            break;
        }
        at += 8 + len + (len & 1);
    }
    return o;
}

int runRecRecover (const juce::File& folder, const juce::File& out)
{
    auto root = obj();
    put (root, "tool", "LYNX --recrecover (src/engine/AuditW6F.cpp, round 190wy)");
    put (root, "progress_at_kill", folder.getChildFile ("child-progress.txt").loadFileAsString());
    const auto recorded = folder.getChildFile ("Recorded");
    juce::Array<juce::var> files;
    for (const auto& f : recorded.findChildFiles (juce::File::findFiles, false, "*"))
        files.add (juce::String (f.getFileName()) + " " + juce::String (f.getSize()));
    put (root, "files", files);
    const auto wavs = recorded.findChildFiles (juce::File::findFiles, false, "*.wav");
    juce::Array<juce::var> raw;
    for (const auto& w : wavs)
    {
        auto j = wavOnDisk (w);
        // as a strict reader sees the file before any repair: frames JUCE's WAV reader gets
        juce::WavAudioFormat fmt;
        if (std::unique_ptr<juce::AudioFormatReader> rd (fmt.createReaderFor (w.createInputStream().release(), true)); rd != nullptr)
            put (j, "juce_reader_frames", (juce::int64) rd->lengthInSamples);
        else
            put (j, "juce_reader_frames", "unreadable");
        raw.add (j);
    }
    put (root, "before_recovery", raw);
    cfg.rate = 48000.0;
    const auto clicks = writeClicks (folder, cfg.rate, 160);
    AudioEngine e (false);
    e.setSong (clickSong (clicks, 150, 0));
    pump (e, 10);
    const auto journals = e.recoverInterruptedTakes ({ recorded });
    put (root, "journals_found", (int) journals.size());
    const auto placed = e.placeRecoveredTakes (journals);
    put (root, "takes_placed", placed);
    pump (e, 5);
    std::vector<double> errs;
    int checked = 0;
    put (root, "recovered", analyseTakes (e.getSong(), cfg.rate, errs, checked));
    put (root, "clicks_checked", checked);
    put (root, "placement_error_samples", stats (errs));
    juce::Array<juce::var> after;
    for (const auto& w : wavs)
        after.add (wavOnDisk (w));
    put (root, "after_recovery", after);
    double worst = 0.0;
    for (auto x : errs)
        worst = std::max (worst, std::abs (x));
    const auto ok = placed > 0 && checked > 0 && worst <= 0.5;
    put (root, "result", ok ? "OK" : "FAIL");
    writeJson (out, root);
    for (const auto& w : wavs) // (WAVs are not kept)
        w.deleteFile();
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------------------------------------------------
// MIDI input timing
struct Sent
{
    double ms = 0.0;
    int key = 60, velocity = 100;
    bool on = true;
};

// round 190zm: a real port's input, logged (arrival time, JUCE's stamp, bytes) and passed on to the engine's MIDI device
// callback (AudioEngine::handleIncomingMidiMessage, the path AudioDeviceManager's MIDI callbacks take)
struct PortTap final : juce::MidiInputCallback
{
    struct Got
    {
        double arrivalMs = 0.0, stampMs = 0.0;
        std::uint8_t b[3] {};
    };
    AudioEngine* target = nullptr;
    std::vector<Got> got = std::vector<Got> (8192);
    std::atomic<int> count { 0 };
    void handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& m) override
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (const auto i = count.load (std::memory_order_relaxed); i < (int) got.size() && m.getRawDataSize() <= 3)
        {
            auto& g = got[(std::size_t) i];
            g.arrivalMs = now;
            g.stampMs = m.getTimeStamp() * 1000.0;
            std::memcpy (g.b, m.getRawData(), (std::size_t) m.getRawDataSize());
            count.store (i + 1, std::memory_order_release);
        }
        if (target != nullptr)
            target->midiFromDevice (source, m);
    }
};

juce::var runMidiCase (int block, bool compensate, int notes, int bpm, const juce::String& port = {})
{
    auto r = obj();
    put (r, "block", block);
    put (r, "rate", 48000);
    put (r, "bpm", bpm);
    put (r, "compensate_output", compensate);
    if (port.isNotEmpty())
        put (r, "port", port);
    cfg.rate = 48000.0;
    cfg.block = block;
    cfg.inputs = 0;
    cfg.speed = 1.0;
    cfg.repIn = 0;
    cfg.repOut = 0;
    shared.reset (notes * 0.06 + 20.0);
    AudioEngine e (false);
    shared.engine = &e;
    struct Detach
    {
        ~Detach() { shared.engine = nullptr; }
    } detach;
    if (const auto err = openOnLoop (e); err.isNotEmpty())
    {
        put (r, "error", err);
        return r;
    }
    auto song = Song::makeDefault();
    song.bpm = (double) bpm;
    song.mode = PlayMode::song;
    song.playlist.clear();
    for (auto& p : song.patterns)
        p.notes.clear();
    e.setSong (song);
    pump (e, 20);
    e.setSelectedChannel (0);
    auto o = e.getRecordOptions();
    o.recordAudio = false;
    o.recordNotes = true;
    o.countInBars = 0;
    o.waitForInput = false;
    o.punchLoopRegion = false;
    o.preRollBars = o.postRollBars = 0;
    o.quantise = 0;
    o.quantiseStarts = false;
    o.mode = RecordMode::overdub;
    o.compensateOutput = compensate;
    o.askWhatToRecord = false;
    o.placeSongClip = true;
    e.setRecordOptions (o);
    e.stop();
    e.rewind();
    pump (e, 3);
    e.setRecording (true);
    pump (e, 3);
    e.startPlayback();
    pump (e, 30); // (0.3 s of playback first)
    // the schedule: notes 20-80 ms apart, 30-300 ms long, every velocity, keys 36..83 (no key twice while held)
    std::vector<Sent> plan;
    {
        juce::Random rnd (190 + block);
        double t = 0.0;
        for (int i = 0; i < notes; ++i)
        {
            t += 20.0 + rnd.nextDouble() * 60.0;
            const auto dur = 30.0 + rnd.nextDouble() * 270.0;
            const auto key = 36 + (i % 48);
            const auto vel = 1 + (i * 37) % 127;
            plan.push_back ({ t, key, vel, true });
            plan.push_back ({ t + dur, key, 0, false });
        }
        std::stable_sort (plan.begin(), plan.end(), [] (const Sent& a, const Sent& b) { return a.ms < b.ms; });
    }
    // round 190zm: a real port pair (loopMIDI): out -> the port -> in -> the engine
    std::unique_ptr<juce::MidiOutput> portOut;
    std::unique_ptr<juce::MidiInput> portIn;
    PortTap tap;
    tap.target = &e;
    if (port.isNotEmpty())
    {
        for (const auto& d : juce::MidiOutput::getAvailableDevices())
            if (d.name == port && portOut == nullptr)
                portOut = juce::MidiOutput::openDevice (d.identifier);
        for (const auto& d : juce::MidiInput::getAvailableDevices())
            if (d.name == port && portIn == nullptr)
                portIn = juce::MidiInput::openDevice (d.identifier, &tap);
        if (portOut == nullptr || portIn == nullptr)
        {
            put (r, "error", "MIDI port not found: " + port + (portOut == nullptr ? " (output)" : " (input)"));
            e.stop();
            e.setRecording (false);
            e.closeStandInDevice();
            return r;
        }
        portIn->start();
    }
    // the CC 1 ramp after the notes (port runs only): 0..127..0, one value every 4 ms
    std::vector<double> ccSentMs;
    std::vector<int> ccSentValue;
    std::vector<Sent> sent (plan.size());
    std::atomic<bool> done { false };
    std::thread sender ([&] {
        const auto start = Clock::now() + std::chrono::milliseconds (50);
        for (std::size_t i = 0; i < plan.size(); ++i)
        {
            std::this_thread::sleep_until (start + std::chrono::duration_cast<Clock::duration> (std::chrono::duration<double, std::milli> (plan[i].ms)));
            const auto now = juce::Time::getMillisecondCounterHiRes();
            auto m = plan[i].on ? juce::MidiMessage::noteOn (1, plan[i].key, (juce::uint8) plan[i].velocity) : juce::MidiMessage::noteOff (1, plan[i].key);
            m.setTimeStamp (now * 0.001); // (as JUCE's MIDI inputs stamp: getMillisecondCounterHiRes / 1000)
            if (portOut != nullptr)
                portOut->sendMessageNow (m);
            else
                e.injectMidiInput (m);
            sent[i] = plan[i];
            sent[i].ms = now;
        }
        if (portOut != nullptr)
        {
            const auto rampStart = Clock::now() + std::chrono::milliseconds (100);
            for (int k = 0; k < 255; ++k)
            {
                std::this_thread::sleep_until (rampStart + std::chrono::duration_cast<Clock::duration> (std::chrono::duration<double, std::milli> (4.0 * k)));
                const auto value = k <= 127 ? k : 254 - k;
                const auto now = juce::Time::getMillisecondCounterHiRes();
                portOut->sendMessageNow (juce::MidiMessage::controllerEvent (1, 1, value));
                ccSentMs.push_back (now);
                ccSentValue.push_back (value);
            }
            juce::Thread::sleep (200);
        }
        done = true;
    });
    const auto since = juce::Time::getMillisecondCounter();
    while (! done.load() && juce::Time::getMillisecondCounter() - since < 120000)
        pump (e, 1, 10);
    sender.join();
    pump (e, 30);
    e.stop();
    pump (e, 30);
    e.setRecording (false);
    pump (e, 10);
    if (portIn != nullptr)
    {
        portIn->stop();
        // the port alone: every message in order (sent i-th = received i-th), latency send -> arrival and send -> stamp
        const auto got = tap.count.load (std::memory_order_acquire);
        std::vector<double> noteArrive, noteStamp, ccArrive, ccStamp;
        int noteGot = 0, ccGot = 0, ccValueErrors = 0, orderErrors = 0;
        std::size_t ni = 0, ci = 0;
        for (int k = 0; k < got; ++k)
        {
            const auto& g = tap.got[(std::size_t) k];
            const auto status = g.b[0] & 0xf0;
            if (status == 0x90 || status == 0x80)
            {
                if (ni < sent.size())
                {
                    const auto& x = sent[ni++];
                    const auto wantStatus = x.on ? 0x90 : 0x80;
                    if (status != wantStatus || g.b[1] != (std::uint8_t) x.key)
                        ++orderErrors;
                    noteArrive.push_back (g.arrivalMs - x.ms);
                    noteStamp.push_back (g.stampMs - x.ms);
                }
                ++noteGot;
            }
            else if (status == 0xb0 && g.b[1] == 1)
            {
                if (ci < ccSentMs.size())
                {
                    ccValueErrors += g.b[2] != (std::uint8_t) ccSentValue[ci] ? 1 : 0;
                    ccArrive.push_back (g.arrivalMs - ccSentMs[ci]);
                    ccStamp.push_back (g.stampMs - ccSentMs[ci]);
                    ++ci;
                }
                ++ccGot;
            }
        }
        auto p = obj();
        put (p, "messages_received", got);
        put (p, "note_messages_sent", (int) sent.size());
        put (p, "note_messages_received", noteGot);
        put (p, "note_order_errors", orderErrors);
        put (p, "note_send_to_arrival_ms", stats (noteArrive));
        put (p, "note_send_to_stamp_ms", stats (noteStamp));
        put (p, "cc1_sent", (int) ccSentMs.size());
        put (p, "cc1_received", ccGot);
        put (p, "cc1_value_errors", ccValueErrors);
        put (p, "cc1_send_to_arrival_ms", stats (ccArrive));
        put (p, "cc1_send_to_stamp_ms", stats (ccStamp));
        put (r, "port_measure", p);
    }
    put (r, "late_device_blocks", shared.lateBlocks.load());
    e.closeStandInDevice();
    // the truth: the render clock. Frame f is "now" at t0 + f / rate (the device's steady pace); its song tick comes
    // from the block log (position at each block start). With compensation on, the expected tick is the one heard:
    // the render clock one output buffer earlier (the device reports no extra output latency).
    const auto tps = (double) bpm * ppq / (60.0 * cfg.rate);
    const auto& L = shared.log;
    auto tickAtMs = [&] (double ms) {
        const auto f = (ms - shared.t0Ms) * 0.001 * cfg.rate;
        std::size_t k = 0;
        // (binary search the block)
        std::size_t lo = 0, hi = L.size();
        while (hi - lo > 1)
        {
            const auto mid = (lo + hi) / 2;
            if ((double) L[mid].frame <= f)
                lo = mid;
            else
                hi = mid;
        }
        k = lo;
        if (L.empty() || ! L[k].playing)
            return -1.0;
        return L[k].pos + (f - (double) L[k].frame) * tps;
    };
    const auto shiftMs = compensate ? 1000.0 * (double) cfg.block / cfg.rate : 0.0;
    // the recorded notes (channel 0), on the song timeline
    const auto& s = e.getSong();
    struct Rec
    {
        double tick;
        double length;
        int key;
        float vel;
    };
    std::vector<Rec> rec;
    for (int pi = 0; pi < (int) s.patterns.size(); ++pi)
    {
        std::int64_t origin = 0;
        for (const auto& c : s.playlist)
            if (c.kind == ClipKind::pattern && c.pattern == pi)
            {
                origin = c.start - c.offset;
                break;
            }
        for (const auto& n : s.patterns[(std::size_t) pi].notes)
            rec.push_back ({ (double) (origin + n.start), (double) n.length, n.key, n.velocity });
    }
    std::sort (rec.begin(), rec.end(), [] (const Rec& a, const Rec& b) { return a.tick < b.tick; });
    put (r, "notes_sent", notes);
    put (r, "notes_recorded", (int) rec.size());
    // match: the i-th note-on of key k with the i-th recorded note of key k
    std::vector<double> onErr, offErr, velErr;
    int matched = 0, unpaired = 0;
    std::map<int, std::vector<const Rec*>> byKey;
    for (const auto& x : rec)
        byKey[x.key].push_back (&x);
    std::map<int, int> used;
    std::map<int, double> openOn;
    const auto ticksPerMs = tps * cfg.rate * 0.001;
    for (const auto& x : sent)
    {
        if (x.on)
        {
            openOn[x.key] = x.ms;
            continue;
        }
        const auto onMs = openOn[x.key];
        auto& list = byKey[x.key];
        auto& u = used[x.key];
        if (u >= (int) list.size())
        {
            ++unpaired;
            continue;
        }
        const auto* got = list[(std::size_t) u++];
        const auto want = tickAtMs (onMs - shiftMs);
        const auto wantOff = tickAtMs (x.ms - shiftMs);
        if (want < 0.0)
            continue;
        ++matched;
        onErr.push_back ((got->tick - want) / ticksPerMs);
        offErr.push_back ((got->tick + got->length - wantOff) / ticksPerMs);
        // velocity: sent v/127, recorded 0..1
        int sentVel = 0;
        for (const auto& y : sent)
            if (y.on && y.key == x.key && std::abs (y.ms - onMs) < 1e-6)
                sentVel = y.velocity;
        velErr.push_back (std::round (got->vel * 127.0f) - sentVel);
    }
    put (r, "notes_matched", matched);
    put (r, "notes_unpaired", unpaired);
    put (r, "note_on_error_ms", stats (onErr));
    put (r, "note_off_error_ms", stats (offErr));
    put (r, "velocity_error_steps", stats (velErr));
    put (r, "tick_ms", 1.0 / ticksPerMs);
    put (r, "first_errors_ms", arr (onErr, 24));
    return r;
}

int runMidiInTiming (const juce::File& out, int notes, const juce::String& port = {})
{
    auto root = obj();
    put (root, "tool", "LYNX --midiintiming (src/engine/AuditW6F.cpp, round 190wy)");
    put (root, "method", "real-time loop device (48 kHz); a sender thread injects note on/off with JUCE-style time stamps through "
                         "AudioEngine::injectMidiInput (= handleMidiInput, the MIDI device callback's path) while Song-mode recording "
                         "plays; recorded note start vs the render clock (device frame at the stamp, mapped to ticks by the block log; "
                         "with output compensation on, one output buffer earlier = what was heard)");
    put (root, "date", juce::Time::getCurrentTime().toISO8601 (true));
    if (port.isNotEmpty())
        put (root, "port", port + " (round 190zm: sent on this MIDI output, received on the MIDI input of the same name)");
    juce::Array<juce::var> results;
    for (int block : { 64, 256, 1024 })
        for (bool comp : { false, true })
        {
            auto r = runMidiCase (block, comp, notes, 120, port);
            results.add (r);
            std::printf ("midi block %d comp %d: on p99 %.3f ms median %.3f matched %d/%d\n", block, comp ? 1 : 0,
                         (double) r.getProperty ("note_on_error_ms", {}).getProperty ("abs_p99", -1.0),
                         (double) r.getProperty ("note_on_error_ms", {}).getProperty ("median", -1.0), (int) r.getProperty ("notes_matched", 0), notes);
            std::fflush (stdout);
            put (root, "cases", results);
            writeJson (out, root);
        }
    // tick resolution check: the same at 240 bpm (one tick = 0.26 ms) for the 64 buffer
    auto r = runMidiCase (64, false, notes, 240, port);
    results.add (r);
    put (root, "cases", results);
    writeJson (out, root);
    return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// metronome timing and count-in
juce::var runMetroCase (double rate, int block, int countInBars)
{
    auto r = obj();
    put (r, "rate", rate);
    put (r, "block", block);
    put (r, "countin_bars", countInBars);
    cfg.rate = rate;
    cfg.block = block;
    cfg.inputs = 0;
    cfg.speed = 4.0;
    cfg.repIn = cfg.repOut = 0;
    shared.reset (30.0);
    AudioEngine e (false);
    shared.engine = &e;
    struct Detach
    {
        ~Detach() { shared.engine = nullptr; }
    } detach;
    if (const auto err = openOnLoop (e); err.isNotEmpty())
    {
        put (r, "error", err);
        return r;
    }
    auto song = Song::makeDefault();
    song.bpm = 120.0;
    song.mode = PlayMode::song;
    song.playlist.clear();
    for (auto& p : song.patterns)
        p.notes.clear();
    e.setSong (song);
    pump (e, 20);
    auto o = e.getRecordOptions();
    o.recordAudio = false;
    o.recordNotes = true;
    o.countInBars = countInBars;
    o.waitForInput = false;
    o.punchLoopRegion = false;
    o.askWhatToRecord = false;
    e.setRecordOptions (o);
    e.getTransport().metronome.store (true);
    e.stop();
    e.rewind();
    pump (e, 3);
    e.setRecording (countInBars > 0);
    pump (e, 3);
    const auto startFrame = shared.frames.load();
    e.startPlayback();
    const auto want = (juce::int64) ((6.0 + 2.0 * countInBars) * rate);
    const auto since = juce::Time::getMillisecondCounter();
    while (shared.frames.load() - startFrame < want && juce::Time::getMillisecondCounter() - since < 60000)
        pump (e, 1, 5);
    e.stop();
    pump (e, 10);
    e.setRecording (false);
    e.closeStandInDevice();
    // onsets: the first sample above -80 dBFS after >= 2000 quiet samples
    const auto& h = shared.hist;
    const auto& L = shared.log;
    const auto tps = 120.0 * ppq / (60.0 * rate);
    std::vector<juce::int64> onsets;
    juce::int64 quiet = 100000;
    for (juce::int64 f = 0; f < (juce::int64) h.size(); ++f)
    {
        if (std::abs (h[(std::size_t) f]) > 1.0e-4f)
        {
            if (quiet >= 2000)
                onsets.push_back (f);
            quiet = 0;
        }
        else
            ++quiet;
    }
    // each onset's song tick (count-in ticks negative), from the block log
    std::vector<double> gridErr, intervals;
    juce::Array<juce::var> ticks;
    std::size_t k = 0;
    for (std::size_t i = 0; i < onsets.size(); ++i)
    {
        const auto f = onsets[i];
        while (k + 1 < L.size() && L[k + 1].frame <= f)
            ++k;
        if (k >= L.size())
            break;
        const auto& b = L[k];
        double tick;
        if (b.playing)
            tick = b.pos + (double) (f - b.frame) * tps;
        else if (b.countIn > 0.0)
            tick = b.pos - b.countIn + (double) (f - b.frame) * tps;
        else
            continue;
        const auto beat = std::round (tick / ppq) * ppq;
        gridErr.push_back ((tick - beat) / tps);
        if (ticks.size() < 40)
            ticks.add (std::round (tick * 100.0) / 100.0);
        if (i > 0)
            intervals.push_back ((double) (onsets[i] - onsets[i - 1]));
    }
    put (r, "onsets", (int) onsets.size());
    put (r, "onset_ticks", ticks);
    put (r, "grid_error_samples", stats (gridErr));
    put (r, "interval_samples", stats (intervals));
    put (r, "beat_samples_expected", 60.0 / 120.0 * rate);
    // the count-in: clicks before song tick 0, and the frame distance from the first count-in click to the first song beat
    int before = 0;
    juce::int64 firstCount = -1, firstSong = -1;
    for (std::size_t i = 0; i < onsets.size() && i < (std::size_t) ticks.size(); ++i)
    {
        const auto t = (double) ticks[(int) i];
        if (t < -1.0)
        {
            ++before;
            if (firstCount < 0)
                firstCount = onsets[i];
        }
        else if (firstSong < 0)
            firstSong = onsets[i];
    }
    put (r, "countin_clicks", before);
    put (r, "countin_clicks_expected", 4 * countInBars);
    if (firstCount >= 0 && firstSong >= 0)
    {
        const auto expect = countInBars * 4 * 60.0 / 120.0 * rate;
        put (r, "countin_length_samples", (juce::int64) (firstSong - firstCount));
        put (r, "countin_length_expected", expect);
        put (r, "countin_length_error_samples", (double) (firstSong - firstCount) - expect);
    }
    return r;
}

int runMetroTiming (const juce::File& out)
{
    auto root = obj();
    put (root, "tool", "LYNX --metrotiming (src/engine/AuditW6F.cpp, round 190wy)");
    put (root, "method", "live AudioEngine on the in-process device (no inputs), empty song at 120 bpm, metronome on, Play (count-in "
                         "with recording on); click onsets (first sample > -80 dBFS after 2000 quiet samples) mapped to song ticks "
                         "through the device's block log; grid error = onset - nearest beat");
    put (root, "date", juce::Time::getCurrentTime().toISO8601 (true));
    // the sound's own lead (samples before its first sample above -80 dBFS), at its file rate
    const auto fl = juce::SystemStats::getEnvironmentVariable ("LYNX_FL_INSTALL", {});
    const auto sounds = Metronome::loadSounds (fl.isNotEmpty() ? juce::File (fl).getChildFile ("Data") : juce::File());
    juce::Array<juce::var> lead;
    for (int i = 0; i < metronome::soundCount; ++i)
    {
        const auto& sd = sounds[(std::size_t) i];
        int first = -1;
        for (int f = 0; f < sd.frames(); ++f)
            if (std::abs (sd.left[(std::size_t) f]) > 1.0e-4f)
            {
                first = f;
                break;
            }
        lead.add (juce::String (metronome::soundName (i)) + ": lead " + juce::String (first) + " of " + juce::String (sd.frames()) + " frames at "
                  + juce::String (sd.rate) + (sd.fromFl ? " (FL file)" : " (LYNX stand-in)"));
    }
    put (root, "sounds", lead);
    juce::Array<juce::var> results;
    struct C
    {
        double rate;
        int block;
        int bars;
    };
    for (const auto& c : { C { 44100.0, 64, 0 }, C { 48000.0, 256, 0 }, C { 48000.0, 1024, 0 }, C { 96000.0, 512, 0 }, C { 48000.0, 256, 1 },
                           C { 48000.0, 256, 2 }, C { 44100.0, 64, 1 }, C { 48000.0, 1024, 2 } })
    {
        auto r = runMetroCase (c.rate, c.block, c.bars);
        results.add (r);
        std::printf ("metro %g/%d countin %d: onsets %d grid err max %.3f, countin err %s\n", c.rate, c.block, c.bars, (int) r.getProperty ("onsets", 0),
                     (double) r.getProperty ("grid_error_samples", {}).getProperty ("abs_max", -1.0),
                     r.getProperty ("countin_length_error_samples", "-").toString().toRawUTF8());
        std::fflush (stdout);
        put (root, "cases", results);
        writeJson (out, root);
    }
    return 0;
}


// ---------------------------------------------------------------------------------------------------------------------
// Ableton Link against an external peer
int runLinkProbe (const juce::File& out, double seconds, double tempoAt)
{
    constexpr double rate = 48000.0;
    constexpr int frames = 64;
    seconds = juce::jlimit (4.0, 300.0, seconds);
    AbletonLink lynxLink;
    Transport t;
    t.sampleRate.store (rate);
    t.bpm.store (120.0);
    t.projectBpm.store (120.0);
    t.songTempoNow.store (120.0);
    t.linkQuantum.store (4.0);
    lynxLink.setStartStopSync (false);
    lynxLink.deviceStarted (rate);
    juce::String text ("steady_ns\tcall_late_us\tlynx_beat\tsession_tempo\tpeers\tplaying\tevent\n");
    const auto clockStart = Clock::now();
    const auto blocks = (std::int64_t) (seconds * rate / frames);
    bool pressed = false, ownTempo = false;
    for (std::int64_t b = 0; b < blocks; ++b)
    {
        const auto due = clockStart + std::chrono::duration_cast<Clock::duration> (std::chrono::duration<double> ((double) b * frames / rate));
        std::this_thread::sleep_until (due);
        const auto late = std::chrono::duration<double, std::micro> (Clock::now() - due).count();
        const auto now = (double) b * frames / rate;
        juce::String event;
        if (! lynxLink.isEnabled() && now >= 1.0)
        {
            lynxLink.setEnabled (true, 120.0);
            event = "enabled";
        }
        if (! pressed && now >= 3.0)
        {
            t.playing.store (true);
            pressed = true;
            event = "play";
        }
        if (! ownTempo && now >= tempoAt)
        {
            t.projectBpm.store (110.0);
            t.songTempoNow.store (110.0);
            t.bpm.store (110.0);
            lynxLink.proposeTempo (110.0);
            ownTempo = true;
            event = "lynx110";
        }
        const auto start = lynxLink.beginBlock (t, frames, 0.0);
        if (start >= 0)
        {
            t.playing.store (true);
            event = "start@" + juce::String (start);
        }
        if (t.playing.load() && ! t.linkWaiting.load())
        {
            const auto n = start >= 0 ? frames - start : frames;
            t.positionTicks.store (t.positionTicks.load() + n * t.ticksPerSample());
        }
        const auto endNs = std::chrono::duration_cast<std::chrono::nanoseconds> (
                               (due + std::chrono::duration_cast<Clock::duration> (std::chrono::duration<double> ((double) frames / rate))).time_since_epoch())
                               .count();
        text << (juce::int64) endNs << "\t" << juce::String (late, 1) << "\t" << juce::String (t.positionTicks.load() / (double) ppq, 6) << "\t"
             << juce::String (lynxLink.sessionTempo(), 4) << "\t" << lynxLink.peers() << "\t" << (t.playing.load() && ! t.linkWaiting.load() ? 1 : 0) << "\t" << event
             << "\n";
    }
    const auto st = lynxLink.stats();
    text << "# beginBlock mean_us " << juce::String (st.meanUs, 3) << " max_us " << juce::String (st.maxUs, 3) << " blocks " << (juce::int64) st.blocks << "\n";
    lynxLink.setEnabled (false, 110.0);
    return out.replaceWithText (text) ? 0 : 1;
}

juce::String argAfter (const juce::StringArray& args, const char* name, const juce::String& fallback = {})
{
    const auto i = args.indexOf (name);
    return i >= 0 && i + 1 < args.size() && ! args[i + 1].startsWith ("--") ? args[i + 1].unquoted() : fallback;
}
} // namespace

int runF (const juce::StringArray& args)
{
    if (args.contains ("--recaccuracy"))
        return runRecAccuracy (juce::File (argAfter (args, "--recaccuracy")), args.contains ("--quick"));
    if (args.contains ("--recchild"))
    {
        const auto i = args.indexOf ("--recchild");
        return runRecChild (juce::File (args[i + 1].unquoted()), args.size() > i + 2 ? juce::jmax (2.0, args[i + 2].getDoubleValue()) : 30.0);
    }
    if (args.contains ("--recrecover"))
    {
        const auto i = args.indexOf ("--recrecover");
        return runRecRecover (juce::File (args[i + 1].unquoted()), juce::File (args[i + 2].unquoted()));
    }
    if (args.contains ("--midiintiming"))
        return runMidiInTiming (juce::File (argAfter (args, "--midiintiming")), argAfter (args, "--notes", "150").getIntValue(), argAfter (args, "--port"));
    if (args.contains ("--linkprobe"))
    {
        const auto i = args.indexOf ("--linkprobe");
        return runLinkProbe (juce::File (args[i + 1].unquoted()), args.size() > i + 2 ? args[i + 2].getDoubleValue() : 20.0,
                             args.size() > i + 3 ? args[i + 3].getDoubleValue() : 14.0);
    }
    if (args.contains ("--metrotiming"))
        return runMetroTiming (juce::File (argAfter (args, "--metrotiming")));
    return -1;
}
} // namespace lynx::auditw6
