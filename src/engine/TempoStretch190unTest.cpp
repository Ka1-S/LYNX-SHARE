// Round 190un (issue #381, chlantutztetr: "software freezes when adjusting the bpm of a project when a sample is warped"):
// a 3:53 song at 48 kHz on the Playlist, Audio editor › Auto-warp (119 markers at 122.46 BPM), then a drag of the tempo
// display: LYNX stopped responding. Each tempo step built the clip's channel again on the message thread, and that build
// rendered the whole stretch there (core/TimeStretch's mapped stretch of the whole file: seconds per step, one step per
// pixel of the drag). Now the live engine keeps the channel's instrument while the stretch renders on a worker thread
// (core/StretchDefer.h): debounced, the older render cancelled by a newer one, and the channel built again when it is
// ready; meanwhile the kept instrument reads its old stretch at the speed of the new tempo (FL plays its precomputed
// stretch the same way until it restretches, REA_rodada3 §5.1).
//
// The check, through the real paths (AudioEngine::editSong + clipops::followTempo, what the tempo display's drag, wheel,
// typed value and the tap tempo all call; the engine's timer; a stand-in audio device on its own thread):
//  A0. Auto-warp on the long song (keep pitch turned on): the edit returns at once, the first stretch renders off it;
//  A. before (stretchdefer off, the build of 0.1.32): one tempo step blocks the message thread for the whole render;
//  B. 20 tempo changes in 1 s while stopped: no call on the message thread takes 50 ms or more; at most two renders
//     start (the debounce), the final stretch is ready, the channel is built from it, and it is bit for bit a fresh render
//     at the final tempo;
//  C. the same while playing: no call takes 50 ms, the clip never goes silent (before, during and after the new stretch
//     is swapped in), and the final render is right; C2: without the resume (0.1.32) the clip went silent at the swap;
//  D. tempo automation while playing: nothing is built again (the tempo follows in real time, issue #187's hook);
//  E. the other cases on the same path: the file at 44.1 kHz, the Beats mode, Stretch without markers (Time set), a
//     Resample clip (nothing renders) and a Clip-launch clip, each with a tempo burst.

#include "engine/AudioEngine.h"
#include "engine/SafeText.h"

#include "core/AutoWarp.h"
#include "core/ClipLauncher.h"
#include "core/ClipFollow.h"
#include "core/ClipOps.h"
#include "core/RackOps.h"
#include "core/StretchDefer.h"
#include "core/TimeStretch.h"
#include "core/WarpEdit.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#else
 #include <time.h>
#endif

namespace lynx
{
namespace
{
constexpr int block190un = 512;
constexpr double deviceRate190un = 48000.0;

// The calling thread's own CPU time in ms (rollup 0.1.33: a busy PC's preemption is not a block of the message thread)
double threadCpuMs190un()
{
#if JUCE_WINDOWS
    FILETIME created, exited, kernel, user;
    if (! GetThreadTimes (GetCurrentThread(), &created, &exited, &kernel, &user))
        return 0.0;
    const auto ticks = [] (const FILETIME& t) { return ((unsigned long long) t.dwHighDateTime << 32) | t.dwLowDateTime; };
    return (double) (ticks (kernel) + ticks (user)) / 10000.0;
#else
    timespec t {};
    clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t);
    return (double) t.tv_sec * 1000.0 + (double) t.tv_nsec / 1.0e6;
#endif
}

// the stand-in device: plays the engine from its own thread, in real time, and keeps what the engine wrote (left channel)
struct TempoDevice final : juce::AudioIODevice, private juce::Thread
{
    TempoDevice() : juce::AudioIODevice ("Tempo test device", "Tempo stretch test"), juce::Thread ("tempo test device") {}
    ~TempoDevice() override { close(); }

    static inline std::vector<float>* capture = nullptr; // (sized by the test before Play; the device thread fills it)
    static inline std::atomic<int> captured { 0 };
    static inline std::atomic<bool> recording { false };

    juce::StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return { deviceRate190un }; }
    juce::Array<int> getAvailableBufferSizes() override { return { block190un }; }
    int getDefaultBufferSize() override { return block190un; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger& outs, double, int) override
    {
        close();
        outsNow = outs;
        outsNow.setRange (2, juce::jmax (0, outsNow.getHighestBit() - 1), false);
        data.setSize (2, block190un);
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
    int getCurrentBufferSizeSamples() override { return block190un; }
    double getCurrentSampleRate() override { return deviceRate190un; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return outsNow; }
    juce::BigInteger getActiveInputChannels() const override { return {}; }
    int getOutputLatencyInSamples() override { return block190un; }
    int getInputLatencyInSamples() override { return 0; }

private:
    void run() override
    {
        const auto blockMs = 1000.0 * block190un / deviceRate190un;
        auto next = juce::Time::getMillisecondCounterHiRes();
        while (! threadShouldExit())
        {
            {
                const juce::ScopedLock sl (callbackLock);
                if (callback != nullptr)
                {
                    callback->audioDeviceIOCallbackWithContext (nullptr, 0, data.getArrayOfWritePointers(), data.getNumChannels(), block190un, {});
                    if (recording.load() && capture != nullptr)
                    {
                        const auto at = captured.load();
                        const auto n = juce::jmin (block190un, (int) capture->size() - at);
                        if (n > 0)
                        {
                            std::copy (data.getReadPointer (0), data.getReadPointer (0) + n, capture->begin() + at);
                            captured.store (at + n);
                        }
                    }
                }
            }
            // (real time: one block per block's duration, as a sound card asks)
            next += blockMs;
            const auto wait = next - juce::Time::getMillisecondCounterHiRes();
            if (wait > 0.5)
                juce::Thread::sleep ((int) wait);
            else if (wait < -100.0)
                next = juce::Time::getMillisecondCounterHiRes();
        }
    }

    juce::BigInteger outsNow;
    juce::AudioBuffer<float> data;
    juce::CriticalSection callbackLock;
    juce::AudioIODeviceCallback* callback = nullptr;
    bool opened = false;
};

struct TempoType final : juce::AudioIODeviceType
{
    TempoType() : juce::AudioIODeviceType ("Tempo stretch test") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool input) const override { return input ? juce::StringArray() : juce::StringArray ("Tempo test device"); }
    int getDefaultDeviceIndex (bool input) const override { return input ? -1 : 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool input) const override { return d != nullptr && ! input ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
    {
        return out == "Tempo test device" ? new TempoDevice() : nullptr;
    }
};

// A song-like file: a kick on every beat at 122.46 BPM, a hat between them and a held two-note pad under them (never
// silent), stereo 24-bit WAV; the same every time (a fixed noise sequence).
bool writeSong (const juce::File& file, double seconds, double rate)
{
    const auto frames = (int) std::llround (seconds * rate);
    juce::AudioBuffer<float> b (2, frames);
    const auto beat = 60.0 / 122.46;
    std::uint32_t noise = 190381u;
    for (int i = 0; i < frames; ++i)
    {
        const auto t = (double) i / rate;
        const auto inBeat = std::fmod (t, beat);
        const auto inHalf = std::fmod (t + beat * 0.5, beat);
        auto x = 0.12 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t) + 0.08 * std::sin (2.0 * juce::MathConstants<double>::pi * 329.63 * t);
        x += 0.6 * std::exp (-inBeat * 30.0) * std::sin (2.0 * juce::MathConstants<double>::pi * (55.0 + 90.0 * std::exp (-inBeat * 40.0)) * inBeat);
        noise = noise * 1664525u + 1013904223u;
        x += 0.25 * std::exp (-inHalf * 120.0) * ((double) (noise >> 8) / 8388608.0 - 1.0);
        b.setSample (0, i, (float) x);
        b.setSample (1, i, (float) (x * 0.9));
    }
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (file.createOutputStream().release(), rate, 2, 24, {}, 0));
    return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, frames);
}

bool sameSamples (const SampleData* a, const SampleData* b)
{
    if (a == nullptr || b == nullptr || a->frames() != b->frames() || a->left.size() != b->left.size() || a->right.size() != b->right.size())
        return false;
    return std::memcmp (a->left.data(), b->left.data(), a->left.size() * sizeof (float)) == 0
           && (a->right.empty() || std::memcmp (a->right.data(), b->right.data(), a->right.size() * sizeof (float)) == 0);
}

// the longest run of 10 ms windows whose level stays under −50 dBFS, in ms (`where`: the frame it starts at)
double longestSilenceMs (const std::vector<float>& x, int from, int to, int* where = nullptr)
{
    const int window = (int) (deviceRate190un * 0.010);
    double longest = 0.0, run = 0.0;
    int runStart = 0;
    for (int i = juce::jmax (0, from); i + window <= juce::jmin ((int) x.size(), to); i += window)
    {
        double sum = 0.0;
        for (int k = 0; k < window; ++k)
            sum += (double) x[(std::size_t) (i + k)] * x[(std::size_t) (i + k)];
        const auto rms = std::sqrt (sum / window);
        if (rms < 0.00316)
        {
            if (run == 0.0)
                runStart = i;
            run += 10.0;
        }
        else
            run = 0.0;
        if (run > longest)
        {
            longest = run;
            if (where != nullptr)
                *where = runStart;
        }
    }
    return longest;
}
} // namespace

juce::String AudioEngine::tempoStretch190unSelfTest (const std::function<void (const juce::String&)>& log, double seconds)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("lynx-tempo190un-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    folder.createDirectory();
    struct Cleanup
    {
        juce::File f;
        ~Cleanup()
        {
            f.deleteRecursively();
            TempoDevice::capture = nullptr;
            TempoDevice::recording = false;
            stretchdefer::setEnabled (true);
            stretchdefer::setResumeEnabled (true);
        }
    } cleanup { folder };

    juce::StringArray errors;
    int checks = 0;
    auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        ++checks;
        say ((ok ? "ok   " : "FAIL ") + what + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
        if (! ok)
            errors.add (what + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
    };
    auto ms = [] (double v) { return juce::String (v, 1) + " ms"; };
    auto now = [] { return juce::Time::getMillisecondCounterHiRes(); };
    // (rollup 0.1.33, coordinator: the Windows --selftest measured 469.5 ms for one call while the gates loaded the PC) a call
    // blocks the message thread when the thread itself works 50 ms or more (its CPU time), or when it is away 500 ms or more by
    // the wall clock (a real lock wait still fails); both are logged
    auto cpuNow = [] { return threadCpuMs190un(); };
    auto blocked = [] (double cpuMs, double wallMs) { return cpuMs >= 50.0 || wallMs >= 500.0; };
    auto both = [ms] (double cpuMs, double wallMs) { return "thread " + ms (cpuMs) + ", wall " + ms (wallMs); };

    const auto long48 = folder.getChildFile ("song48k.wav"), long44 = folder.getChildFile ("song44k.wav");
    const auto shortSeconds = juce::jmin (seconds, 75.0); // (over a minute: Auto-warp follows its bars, as on a song)
    const auto short48 = folder.getChildFile ("loop48k.wav");
    if (! writeSong (long48, seconds, 48000.0) || ! writeSong (long44, shortSeconds, 44100.0) || ! writeSong (short48, shortSeconds, 48000.0))
        return "ERROR can't write the test songs in " + folder.getFullPathName();

    // Auto-warp as the Audio editor runs it (AudioEditor::autoWarp: autowarp::analyse on the decoded file, then editWarp:
    // ensureMarkers, the markers, keep pitch, syncLength)
    SampleLibrary library;
    auto warped = [&] (const juce::File& file, double fileSeconds, StretchMethod method, int markersMode, double& autoMs, int& markerCount) {
        // markersMode: 0 auto-warp, 1 Time set without markers (FL's Stretch), 2 Resample with Time set (no keep pitch)
        ChannelDef c;
        c.instrument = InstrumentKind::audioClip;
        c.samplePath = file.getFullPathName().toStdString();
        c.name = file.getFileNameWithoutExtension().toStdString();
        c.mixerTrack = 0;
        c.sampler.stretchMethod = method;
        autoMs = 0.0;
        markerCount = 0;
        if (markersMode == 0)
        {
            const auto data = library.load (file.getFullPathName());
            if (data == nullptr)
                return c;
            autowarp::Options o;
            o.songBpm = 122.0;
            o.beatsPerBar = 4.0;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto result = autowarp::analyse (*data, o);
            autoMs = juce::Time::getMillisecondCounterHiRes() - t0;
            markerCount = (int) result.markers.size();
            warpedit::ensureMarkers (c.sampler, fileSeconds, 122.0);
            if (result.markers.size() >= 2)
                c.sampler.warp = result.markers;
            c.sampler.keepPitch = true;
            warpedit::syncLength (c.sampler, fileSeconds);
        }
        else
        {
            c.sampler.stretchBeats = (float) (fileSeconds * 122.0 / 60.0);
            c.sampler.keepPitch = markersMode == 1;
        }
        return c;
    };
    auto songOf = [] (const ChannelDef& channel, bool grid) {
        Song s;
        s.bpm = 122.0;
        s.mixer = Song::defaultMixer (2);
        s.mixer[0].effects.clear();
        s.channels.push_back (channel);
        Clip ac;
        ac.kind = ClipKind::audio;
        ac.channel = 0;
        ac.track = 0;
        ac.length = (std::int64_t) std::ceil ((double) channel.sampler.stretchBeats * ppq);
        if (grid)
        {
            launcher::setClip (s, 0, 0, ac);
            s.clipGrid->globalQuant = LaunchQuant::none;
            // (a long, empty Playlist under it: with none the song loops every bar, and that jump ends every voice)
            auto& p = s.patterns.emplace_back();
            p.lengthTicks = s.barTicks();
            Clip pc;
            pc.kind = ClipKind::pattern;
            pc.pattern = 0;
            pc.track = 5;
            pc.length = 400 * s.barTicks();
            s.playlist.push_back (pc);
        }
        else
            s.playlist.push_back (ac);
        s.mode = PlayMode::song;
        return s;
    };

    // an engine on the stand-in device, the song published and its first stretch made (setSong builds the rack)
    struct Live
    {
        std::unique_ptr<AudioEngine> engine;
        double firstBuildMs = 0.0;
    };
    auto start = [&] (const Song& song, bool defer) {
        Live live;
        live.engine = std::make_unique<AudioEngine> (false);
        auto& engine = *live.engine;
        engine.deferStretches = defer;
        engine.player.setProcessor (&engine.graph);
        engine.deviceManager.addAudioDeviceType (std::make_unique<TempoType>());
        if (const auto e = engine.deviceManager.initialise (0, 2, nullptr, true); e.isNotEmpty())
        {
            errors.add ("open the stand-in device: " + e);
            live.engine = nullptr;
            return live;
        }
        engine.deviceManager.addAudioCallback (&engine);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        engine.setSong (song);
        live.firstBuildMs = juce::Time::getMillisecondCounterHiRes() - t0;
        for (int i = 0; i < 5; ++i)
        {
            engine.timerCallback();
            juce::Thread::sleep (5);
        }
        return live;
    };
    auto finish = [] (Live& live) {
        if (live.engine == nullptr)
            return;
        auto& engine = *live.engine;
        engine.stop();
        engine.timerCallback();
        engine.deviceManager.removeAudioCallback (&engine);
        engine.deviceManager.closeAudioDevice();
        live.engine = nullptr;
    };

    // 20 tempo changes in 1 s, as a drag of the tempo display makes them (TempoDisplay::setBpm: editSong + followTempo),
    // the engine's timer running between them; then the message thread goes on (timer only) until the stretches settle.
    // Returns the longest call on the message thread; `settleMs`: from the last change until the rack plays the new stretch.
    struct Burst
    {
        double longestMs = 0.0, longestCpuMs = 0.0, longestEditMs = 0.0, settleMs = -1.0, finalBpm = 0.0;
        int publishes = 0;
        int decodes = 0; // (round 192b: files opened and read by the message thread meanwhile)
    };
    auto burst = [&] (AudioEngine& engine, double from, double step, bool waitSettle, double settleLimitMs = 120000.0) {
        Burst b;
        const auto publishesBefore = engine.getPublishCount();
        const auto decodesBefore = SampleLibrary::messageThreadDecodesForTest.load();
        const auto t0 = now();
        for (int k = 1; k <= 20; ++k)
        {
            const auto bpm = from + step * k;
            const auto a = now();
            const auto ca = cpuNow();
            engine.editSong ([bpm] (Song& s) { clipops::followTempo (s, bpm); });
            const auto took = now() - a;
            b.longestEditMs = juce::jmax (b.longestEditMs, took);
            b.longestMs = juce::jmax (b.longestMs, took);
            b.longestCpuMs = juce::jmax (b.longestCpuMs, cpuNow() - ca);
            b.finalBpm = bpm;
            // the rest of this step's 50 ms: the timer, as the message loop runs it (30 Hz)
            while (now() - t0 < 50.0 * k)
            {
                const auto c = now();
                const auto cc = cpuNow();
                engine.timerCallback();
                b.longestMs = juce::jmax (b.longestMs, now() - c);
                b.longestCpuMs = juce::jmax (b.longestCpuMs, cpuNow() - cc);
                juce::Thread::sleep (2);
            }
        }
        const auto last = now();
        if (waitSettle)
            while (now() - last < settleLimitMs)
            {
                const auto c = now();
                const auto cc = cpuNow();
                engine.timerCallback();
                b.longestMs = juce::jmax (b.longestMs, now() - c);
                b.longestCpuMs = juce::jmax (b.longestCpuMs, cpuNow() - cc);
                if (engine.stretchesSettled())
                {
                    b.settleMs = now() - last;
                    break;
                }
                juce::Thread::sleep (10);
            }
        b.publishes = (int) (engine.getPublishCount() - publishesBefore);
        b.decodes = SampleLibrary::messageThreadDecodesForTest.load() - decodesBefore;
        return b;
    };
    // the channel's stretch at the engine's tempo now: what the rack built (through the engine's cache: its time shows
    // it was already made) against a fresh render with no cache
    auto finalRender = [&] (AudioEngine& engine, const juce::String& what) {
        const auto& channel = engine.getSong().channels[0];
        const auto bpm = engine.getSong().bpm;
        const auto t0 = now();
        const auto c0 = cpuNow();
        const auto cached = playedSample (channel, bpm, engine.rackFactories());
        const auto cachedMs = now() - t0;
        const auto cachedCpuMs = cpuNow() - c0;
        RackState::Factories fresh;
        fresh.samples = [&library] (const std::string& path) { return library.load (lynx::utf8text::toJuce (path)); };
        fresh.stretchedSamples = [] (const std::string& path, double ratio, StretchMethod method, double semitones, const StretchMap& map,
                                     const StretchOptions& options) -> std::shared_ptr<const SampleData> {
            SampleLibrary own;
            const auto original = own.load (lynx::utf8text::toJuce (path));
            if (original == nullptr)
                return nullptr;
            if (! stretchBakesPitch (method, options.modes))
                semitones = 0.0;
            return map.empty() ? timeStretch (*original, ratio, method, semitones, options) : timeStretchMapped (*original, map, method, semitones, options);
        };
        fresh.stretchedSpans = [] (const std::string&, const std::string&, const std::shared_ptr<const SampleData>& span, double ratio, StretchMethod method,
                                   double semitones, const StretchOptions& options) -> std::shared_ptr<const SampleData> {
            return span != nullptr ? timeStretchSpan (*span, ratio, method, semitones, options) : nullptr;
        };
        const auto reference = playedSample (channel, bpm, fresh);
        check (what + ": the rack's stretch was already made (no render on the message thread)", ! blocked (cachedCpuMs, cachedMs), both (cachedCpuMs, cachedMs));
        check (what + ": it is bit for bit a fresh render at the final tempo (" + juce::String (bpm, 2) + " BPM)", sameSamples (cached.get(), reference.get()),
               cached != nullptr && reference != nullptr ? juce::String (cached->frames()) + " / " + juce::String (reference->frames()) + " frames" : "missing");
        check (what + ": the rack plays it (no channel waits for its stretch)",
               engine.lastPublishedShape.staleStretch.empty()
                   || std::none_of (engine.lastPublishedShape.staleStretch.begin(), engine.lastPublishedShape.staleStretch.end(), [] (std::uint8_t s) { return s != 0; }));
    };
    auto counts = [] (AudioEngine& engine) { return engine.stretchRenderCounts(); };

    // --- the reporter's song: 3:53 at 48 kHz, auto-warped -----------------------------------------------------------------
    double autoMs = 0.0;
    int markerCount = 0;
    const auto main = warped (long48, seconds, StretchMethod::general, 0, autoMs, markerCount);
    say ("info: " + juce::String (seconds, 0) + " s at 48 kHz, auto-warp " + juce::String (markerCount) + " markers in " + ms (autoMs) + ", Time "
         + juce::String (main.sampler.stretchBeats, 2) + " beats");
    check ("auto-warp locks the long song bar by bar", markerCount >= 20, juce::String (markerCount) + " markers");

    // A0. Auto-warp itself (the reporter's step 2; first, so nothing of this file is cached yet): the clip did not keep its
    // pitch; the edit that sets its markers (the Audio editor's editWarp) returns at once, the first stretch renders off
    // the message thread
    {
        auto plain = main;
        plain.sampler.keepPitch = false;
        plain.sampler.stretchBeats = 0.0f;
        plain.sampler.warp.clear();
        auto song = songOf (plain, false);
        song.playlist[0].length = (std::int64_t) std::ceil (seconds * 122.0 / 60.0 * ppq);
        auto live = start (song, true);
        if (live.engine != nullptr)
        {
            auto& engine = *live.engine;
            const auto t0 = now();
            const auto c0 = cpuNow();
            engine.editSong ([&main] (Song& s) { s.channels[0].sampler = main.sampler; });
            const auto took = now() - t0;
            auto longest = took, longestCpu = cpuNow() - c0;
            const auto last = now();
            auto settled = -1.0;
            while (now() - last < 120000.0)
            {
                const auto c = now();
                const auto cc = cpuNow();
                engine.timerCallback();
                longest = juce::jmax (longest, now() - c);
                longestCpu = juce::jmax (longestCpu, cpuNow() - cc);
                if (engine.stretchesSettled())
                {
                    settled = now() - last;
                    break;
                }
                juce::Thread::sleep (10);
            }
            check ("Auto-warp on the long song: the edit returns at once, no call on the message thread takes 50 ms", ! blocked (longestCpu, longest),
                   "the edit " + ms (took) + ", longest " + both (longestCpu, longest) + "; its stretch played " + ms (settled) + " later");
            if (settled >= 0.0)
                finalRender (engine, "Auto-warp");
        }
        finish (live);
    }

    // A. before: one tempo step with the render in place (stretchdefer off = 0.1.32's build)
    {
        stretchdefer::setEnabled (false);
        auto live = start (songOf (main, false), true);
        if (live.engine != nullptr)
        {
            say ("info: the first build (the stretch at 122 BPM, made in place) took " + ms (live.firstBuildMs));
            const auto t0 = now();
            live.engine->editSong ([] (Song& s) { clipops::followTempo (s, 123.0); });
            const auto took = now() - t0;
            say ("info: before the fix one tempo step blocked the message thread " + ms (took) + " (a drag makes one per pixel)");
            check ("before the fix (renders in place): a tempo step blocks the message thread (the freeze this round removes)", took >= 50.0, ms (took));
        }
        finish (live);
        stretchdefer::setEnabled (true);
    }

    // A2 (round 192b): the thread that reads long samples ahead is in the middle of a slow read; a published edit
    // (StreamPrefetcher::update, on the message thread) does not wait for it
    {
        const auto held = library.load (long48.getFullPathName());
        if (held == nullptr || ! held->isMapped())
            say ("info: the read-ahead not checked: this song is too short to be read from the disk cache");
        else
        {
            Transport transport;
            const auto song = songOf (main, false);
            const auto before = StreamPrefetcher::readsForTest.load();
            StreamPrefetcher::readDelayMsForTest = 1000;
            {
                StreamPrefetcher prefetcher (transport);
                prefetcher.update (song, library);
                for (int i = 0; i < 200 && StreamPrefetcher::readsForTest.load() == before; ++i)
                    juce::Thread::sleep (10);
                const auto reading = StreamPrefetcher::readsForTest.load() > before;
                const auto t0 = now();
                prefetcher.update (song, library);
                const auto took = now() - t0;
                check ("an edit does not wait for the thread that reads ahead (round 192b)", reading && took < 300.0,
                       (reading ? "a 1 s read running, " : "no read running, ") + ms (took));
                StreamPrefetcher::readDelayMsForTest = 0;
            }
        }
    }

    // B. stopped: 20 tempo changes in 1 s
    {
        auto live = start (songOf (main, false), true);
        if (live.engine != nullptr)
        {
            auto& engine = *live.engine;
            const auto b = burst (engine, 122.0, 0.4, true);
            const auto n = counts (engine);
            say ("info: stopped: " + juce::String (b.publishes) + " publishes, renders started " + juce::String (n.started) + ", cancelled "
                 + juce::String (n.cancelled) + ", kept " + juce::String (n.kept) + "; the new stretch played " + ms (b.settleMs) + " after the last change");
            check ("stopped, 20 tempo changes in 1 s: no call on the message thread takes 50 ms", ! blocked (b.longestCpuMs, b.longestMs),
                   "longest " + both (b.longestCpuMs, b.longestMs) + ", longest tempo edit " + ms (b.longestEditMs));
            check ("stopped: the debounce renders once for the whole drag (at most 2 started)", n.started >= 1 && n.started <= 2,
                   juce::String (n.started) + " started");
            check ("stopped: the stretch for the final tempo is built into the rack", b.settleMs >= 0.0, ms (b.settleMs));
            check ("stopped: the message thread reads no sample file for it (round 192b)", b.decodes == 0, juce::String (b.decodes) + " read");
            finalRender (engine, "stopped");
        }
        finish (live);
    }

    // C. playing: the same, the clip sounding all along
    {
        auto live = start (songOf (main, false), true);
        if (live.engine != nullptr)
        {
            auto& engine = *live.engine;
            std::vector<float> out ((std::size_t) (deviceRate190un * 90.0), 0.0f);
            TempoDevice::capture = &out;
            TempoDevice::captured = 0;
            engine.stop();
            engine.rewind();
            engine.timerCallback();
            TempoDevice::recording = true;
            engine.startPlayback();
            double longestCpu = 0.0;
            auto pump = [&] (double forMs, double* longest) {
                const auto t0 = now();
                while (now() - t0 < forMs)
                {
                    const auto c = now();
                    const auto cc = cpuNow();
                    engine.timerCallback();
                    if (longest != nullptr)
                    {
                        *longest = juce::jmax (*longest, now() - c);
                        longestCpu = juce::jmax (longestCpu, cpuNow() - cc);
                    }
                    juce::Thread::sleep (5);
                }
            };
            double longest = 0.0;
            pump (1000.0, &longest);
            const auto burstAt = TempoDevice::captured.load();
            const auto b = burst (engine, 122.0, -0.35, true);
            const auto settledAt = TempoDevice::captured.load();
            pump (1500.0, &longest);
            TempoDevice::recording = false;
            const auto end = TempoDevice::captured.load();
            const auto n = counts (engine);
            const auto beforeGap = longestSilenceMs (out, 4800, burstAt);
            const auto duringGap = longestSilenceMs (out, burstAt, settledAt);
            const auto afterGap = longestSilenceMs (out, settledAt, end);
            say ("info: playing: renders started " + juce::String (n.started) + ", cancelled " + juce::String (n.cancelled) + "; settled "
                 + ms (b.settleMs) + " after the last change; captured " + juce::String ((double) end / deviceRate190un, 2) + " s");
            check ("playing, 20 tempo changes in 1 s: no call on the message thread takes 50 ms",
                   ! blocked (juce::jmax (b.longestCpuMs, longestCpu), juce::jmax (b.longestMs, longest)),
                   "longest " + both (juce::jmax (b.longestCpuMs, longestCpu), juce::jmax (b.longestMs, longest)) + ", longest tempo edit " + ms (b.longestEditMs));
            check ("playing: the new stretch is swapped in", b.settleMs >= 0.0, ms (b.settleMs));
            check ("playing: the message thread reads no sample file for it (round 192b)", b.decodes == 0, juce::String (b.decodes) + " read");
            check ("playing: the clip sounds before the changes", end > burstAt && beforeGap < 30.0, "longest silence " + ms (beforeGap));
            check ("playing: the clip keeps sounding during the changes (the kept stretch at the new tempo)", duringGap < 30.0, "longest silence " + ms (duringGap));
            check ("playing: the clip keeps sounding after the new stretch is swapped in", afterGap < 30.0 && end - settledAt > (int) deviceRate190un,
                   "longest silence " + ms (afterGap));
            engine.stop();
            engine.timerCallback();
            finalRender (engine, "playing");
        }
        TempoDevice::capture = nullptr;
        finish (live);
    }

    // C2. before the fix's resume (stretchdefer::setResumeEnabled (false)): the clip went silent once its channel was built
    // from the new stretch while it played (the old instrument's voice went with it) — measured on a shorter file
    {
        double oAuto = 0.0;
        int oMarkers = 0;
        stretchdefer::setResumeEnabled (false);
        // (round 190xm, #493: the clip follow restarts any playing clip whose voice went, which covers this case too; the
        //  "before" path is the one without both)
        const auto followWas = clipfollow::enabled().exchange (false);
        auto live = start (songOf (warped (short48, shortSeconds, StretchMethod::general, 0, oAuto, oMarkers), false), true);
        if (live.engine != nullptr)
        {
            auto& engine = *live.engine;
            std::vector<float> out ((std::size_t) (deviceRate190un * 40.0), 0.0f);
            TempoDevice::capture = &out;
            TempoDevice::captured = 0;
            engine.rewind();
            TempoDevice::recording = true;
            engine.startPlayback();
            for (int i = 0; i < 100; ++i)
            {
                engine.timerCallback();
                juce::Thread::sleep (5);
            }
            const auto b = burst (engine, 122.0, 0.3, true);
            const auto settledAt = TempoDevice::captured.load();
            const auto t0 = now();
            while (now() - t0 < 1000.0)
            {
                engine.timerCallback();
                juce::Thread::sleep (5);
            }
            TempoDevice::recording = false;
            const auto gap = longestSilenceMs (out, settledAt, TempoDevice::captured.load());
            say ("info: without the resume the clip was silent " + ms (gap) + " after its new stretch came in (" + ms (b.settleMs) + " after the changes)");
            check ("before the fix's resume: the playing clip went silent when its channel was built from the new stretch", gap >= 500.0, ms (gap));
            engine.stop();
        }
        TempoDevice::capture = nullptr;
        finish (live);
        stretchdefer::setResumeEnabled (true);
        clipfollow::enabled() = followWas;
    }

    // D. tempo automation while playing: no rebuild at all (the tempo hook follows it in real time)
    {
        auto song = songOf (main, false);
        Automation a;
        a.name = "Tempo";
        a.target = { AutomationTargetKind::tempo, 0 };
        const auto bar = song.barTicks();
        a.points = { { 0, valueFromTempo (122.0), 0.0f }, { 2 * bar, valueFromTempo (140.0), 0.0f }, { 4 * bar, valueFromTempo (110.0), 0.0f } };
        song.automations.push_back (a);
        Clip ac;
        ac.kind = ClipKind::automation;
        ac.automation = 0;
        ac.track = 2;
        ac.length = 4 * bar;
        song.playlist.push_back (ac);
        auto live = start (song, true);
        if (live.engine != nullptr)
        {
            auto& engine = *live.engine;
            engine.rewind();
            engine.startPlayback();
            const auto publishes = engine.getPublishCount();
            double longest = 0.0, longestCpu = 0.0;
            const auto t0 = now();
            while (now() - t0 < 2000.0)
            {
                const auto c = now();
                const auto cc = cpuNow();
                engine.timerCallback();
                longest = juce::jmax (longest, now() - c);
                longestCpu = juce::jmax (longestCpu, cpuNow() - cc);
                juce::Thread::sleep (5);
            }
            check ("tempo automation while playing: nothing is built again, the message thread never waits",
                   engine.getPublishCount() == publishes && ! blocked (longestCpu, longest),
                   juce::String ((int) (engine.getPublishCount() - publishes)) + " publishes, longest " + both (longestCpu, longest));
            engine.stop();
        }
        finish (live);
    }

    // E. the other stretched clips on the same path (a shorter file: the path is the same, the render shorter)
    struct Other
    {
        const char* name;
        juce::File file;
        StretchMethod method;
        int markersMode;
        bool grid;
        bool renders;
    };
    for (const auto& o : { Other { "44.1 kHz file, auto-warped", long44, StretchMethod::general, 0, false, true },
                           Other { "Beats mode, auto-warped", short48, StretchMethod::beats, 0, false, true },
                           Other { "Stretch with Time set, no markers", short48, StretchMethod::general, 1, false, true },
                           Other { "Resample with Time set (nothing renders)", short48, StretchMethod::general, 2, false, false },
                           Other { "Clip-launch clip, auto-warped", short48, StretchMethod::general, 0, true, true } })
    {
        double oAuto = 0.0;
        int oMarkers = 0;
        const auto channel = warped (o.file, shortSeconds, o.method, o.markersMode, oAuto, oMarkers);
        auto live = start (songOf (channel, o.grid), true);
        if (live.engine == nullptr)
            continue;
        auto& engine = *live.engine;
        std::vector<float> out;
        int launchedAt = 0;
        if (o.grid) // (launched and sounding through the whole burst, and after its new stretch is swapped in)
        {
            out.assign ((std::size_t) (deviceRate190un * 60.0), 0.0f);
            TempoDevice::capture = &out;
            TempoDevice::captured = 0;
            engine.rewind();
            TempoDevice::recording = true;
            engine.startPlayback();
            launcher::Command launch;
            launch.type = launcher::Command::Type::launch;
            engine.launcherCommand (launch);
            for (int i = 0; i < 50; ++i)
            {
                engine.timerCallback();
                juce::Thread::sleep (10);
            }
            launchedAt = TempoDevice::captured.load();
        }
        const auto b = burst (engine, 122.0, 0.5, true);
        check (juce::String (o.name) + ": 20 tempo changes in 1 s, no call on the message thread takes 50 ms", ! blocked (b.longestCpuMs, b.longestMs),
               "longest " + both (b.longestCpuMs, b.longestMs) + ", settled " + ms (b.settleMs));
        if (o.grid)
        {
            const auto settledAt = TempoDevice::captured.load();
            const auto t0 = now();
            while (now() - t0 < 1500.0)
            {
                engine.timerCallback();
                juce::Thread::sleep (5);
            }
            TempoDevice::recording = false;
            const auto end = TempoDevice::captured.load();
            int at = -1;
            const auto during = longestSilenceMs (out, launchedAt, settledAt, &at), after = longestSilenceMs (out, settledAt, end);
            check (juce::String (o.name) + ": the launched clip keeps sounding during the changes and after its new stretch is swapped in",
                   launchedAt > 0 && during < 30.0 && after < 30.0 && end - settledAt > (int) deviceRate190un,
                   "longest silence " + ms (during) + " / " + ms (after) + "; launched by frame " + juce::String (launchedAt) + ", silence from "
                       + juce::String (at) + ", burst to " + juce::String (settledAt));
            TempoDevice::capture = nullptr;
        }
        if (o.renders)
            finalRender (engine, o.name);
        else
            check (juce::String (o.name) + ": no stretch render was asked for", counts (engine).requested == 0, juce::String (counts (engine).requested) + " requests");
        engine.stop();
        finish (live);
    }

    // E. (round 192e: issue #493, PR #585) a Playlist edited while it plays, through the engine's own publishes: a sounding clip
    // follows its edit. The core tests hand each build the whole snapshot before it; the engine handed on no Playlist, so in the
    // program a clip deleted or moved under the song position played on to its end.
    {
        const auto file = folder.getChildFile ("sweep192e.wav"); // (its pitch tells where it is read: 150 Hz + 40 Hz a second)
        const auto other = folder.getChildFile ("sweep192e-other.wav"); // (another recording: 600 Hz + 40 Hz a second)
        const auto brief = folder.getChildFile ("sweep192e-short.wav"); // (the first one's first second)
        for (const auto first : { 150.0, 600.0, 0.0 })
        {
            const auto frames = (int) (deviceRate190un * (first > 0.0 ? 12.0 : 1.0));
            juce::AudioBuffer<float> b (2, frames);
            double phase = 0.0;
            for (int i = 0; i < frames; ++i)
            {
                phase += 2.0 * juce::MathConstants<double>::pi * ((first > 0.0 ? first : 150.0) + 40.0 * i / deviceRate190un) / deviceRate190un;
                b.setSample (0, i, (float) (0.25 * std::sin (phase)));
                b.setSample (1, i, b.getSample (0, i));
            }
            const auto& to = first <= 0.0 ? brief : first < 200.0 ? file : other;
            to.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (to.createOutputStream().release(), deviceRate190un, 2, 24, {}, 0));
            check ("E: the test file was written", w != nullptr && w->writeFromAudioSampleBuffer (b, 0, frames));
        }
        Song base;
        base.bpm = 120.0;
        base.mixer = Song::defaultMixer (2);
        base.mixer[0].effects.clear();
        for (int c = 0; c < 2; ++c)
        {
            ChannelDef ch;
            ch.name = c == 0 ? "Other" : "Sweep";
            ch.instrument = InstrumentKind::audioClip;
            ch.samplePath = file.getFullPathName().toStdString();
            ch.volume = c == 0 ? 0.0f : 0.78f;
            base.channels.push_back (ch);
            Clip k;
            k.kind = ClipKind::audio;
            k.channel = c;
            k.track = c * 2; // (the clip under test: index 1, track 2)
            k.length = 20 * ppq;
            base.playlist.push_back (k);
        }
        base.playlistTracks.resize (4);
        base.playlistTracks[3].muted = true;
        {
            auto& p = base.patterns.emplace_back();
            p.lengthTicks = base.barTicks();
            Clip pc; // (the song stays long when the clips go)
            pc.kind = ClipKind::pattern;
            pc.pattern = 0;
            pc.track = 1;
            pc.length = 400 * base.barTicks();
            base.playlist.push_back (pc);
        }
        base.mode = PlayMode::song;

        const auto saved = juce::ModifierKeys::currentModifiers;
        const auto sweepAt = [] (const std::vector<float>& x, int from, int n, double first0 = 150.0, double ratio = 1.0) { // (seconds into the file; < 0 = silent)
            double first = -1.0, last = -1.0, sum = 0.0;
            int crossings = 0;
            for (int i = from + 1; i < from + n; ++i)
            {
                sum += (double) x[(std::size_t) i] * x[(std::size_t) i];
                const auto a = (double) x[(std::size_t) i - 1], b = (double) x[(std::size_t) i];
                if (a < 0.0 && b >= 0.0)
                {
                    last = i - 1 + a / (a - b);
                    if (crossings++ == 0)
                        first = last;
                }
            }
            if (std::sqrt (sum / n) < 1.0e-3 || crossings < 3)
                return -1.0;
            return ((crossings - 1) * deviceRate190un / (last - first) / ratio - first0) / 40.0;
        };
        struct Edit
        {
            const char* name;
            bool silent;          // silent after it; else the sweep is read `shift` seconds later than before
            double shift;
            bool drag, noRelease; // in 15 moves with the button held; its mouseUp never comes
            std::function<void (Song&, double)> move;
            // (a clip whose channel is built again, or that was not heard before the edit: it is heard at its place from there)
            double first = 150.0, ratio = 1.0;          // what the sweep's place is read with after the edit
            std::function<void (Song&)> prepare = {};   // the song before it plays
            bool unheard = false;                       // nothing sounds before the edit
            std::function<void (AudioEngine&)> call = {}; // instead of an edit of the song
            double ratioBefore = 1.0;
            bool smooth = false; // the old voice fades out under the new one, it is not cut off dead
            bool oneVoice = false; // never louder than one voice after it either (no second voice of the same place)
            double fadeEnd = 0.0;  // > 0: the clip's end (seconds into the song) and a fade-out of half a second before it
        };
        const auto pl = [] (Song& s) -> Clip& { return s.playlist.edit()[1]; };
        const auto split = [pl] (Song& s) { // (pieces [0, 1) and [2, 20) beats; the song position is at about 3.6 beats)
            auto b = pl (s);
            b.start = b.offset = 2 * ppq;
            b.length = 18 * ppq;
            pl (s).length = ppq;
            s.playlist.edit().push_back (b);
        };
        // (round 192e, 192d's reading: the engine's own Undo and Redo, a quarter of a second after the edit and each other)
        const auto undoRedo = [] (const std::function<void (Song&)>& edit, bool redo, double afterwards) {
            return [edit, redo, afterwards] (AudioEngine& e) {
                const auto wait = [&e] (double msec) {
                    for (const auto t0 = juce::Time::getMillisecondCounterHiRes(); juce::Time::getMillisecondCounterHiRes() - t0 < msec;)
                    {
                        e.timerCallback();
                        juce::Thread::sleep (5);
                    }
                };
                e.editSong (edit);
                wait (250.0);
                e.undo();
                wait (250.0);
                if (redo)
                    e.redo();
                wait (afterwards);
            };
        };
        // Split at silence into 40 pieces: 29 short ones before the song position, the 30th holds it, 10 after it
        const auto split40 = [pl] (Song& s) {
            const auto whole = pl (s);
            const auto piece = [&s, &whole] (double from, double to) {
                auto b = whole;
                b.start = b.offset = (std::int64_t) (from * ppq);
                b.length = (std::int64_t) ((to - from) * ppq);
                s.playlist.edit().push_back (b);
            };
            pl (s).length = ppq / 20;
            for (int k = 1; k < 29; ++k)
                piece (k * 0.1, k * 0.1 + 0.05);
            piece (3.0, 12.0);
            for (int k = 0; k < 10; ++k)
                piece (12.5 + k * 0.2, 12.6 + k * 0.2);
        };
        // a clip of 6 beats (3 s) with a fade-out over its last beat, in three pieces: [0, 1), [2, 4.6), [4.6, 6); the song
        // position is in the middle one when Undo brings the whole clip back
        const auto fadeClip = [pl] (Song& s) { pl (s).length = 6 * ppq; pl (s).fadeOut = ppq; };
        const auto longFade = [pl] (Song& s) { pl (s).length = 6 * ppq; pl (s).fadeOut = 3 * ppq; }; // (from beat 3 on: 1.5 s)
        // (the Undo and, at once after it, another edit: two snapshots with a step each before the renderer's next block, 192d)
        const auto undoAndMore = [] (const std::function<void (Song&)>& edit, double afterwards) {
            return [edit, afterwards] (AudioEngine& e) {
                const auto wait = [&e] (double msec) {
                    for (const auto t0 = juce::Time::getMillisecondCounterHiRes(); juce::Time::getMillisecondCounterHiRes() - t0 < msec;)
                    {
                        e.timerCallback();
                        juce::Thread::sleep (5);
                    }
                };
                e.editSong (edit);
                wait (250.0);
                e.undo();
                e.editSong ([] (Song& s) { s.channels.edit()[0].colour ^= 0x00010101u; });
                wait (afterwards);
            };
        };
        const auto split3 = [pl] (Song& s) {
            auto b = pl (s), c = pl (s);
            b.start = b.offset = 2 * ppq;
            b.length = (std::int64_t) (2.6 * ppq);
            b.fadeOut = 0;
            c.start = c.offset = (std::int64_t) (4.6 * ppq);
            c.length = (std::int64_t) (1.4 * ppq);
            pl (s).length = ppq;
            pl (s).fadeOut = 0;
            s.playlist.edit().push_back (b);
            s.playlist.edit().push_back (c);
        };
        // two clips the same stacked on one spot (twice as loud, on purpose), both Split at silence as `split` does (192d's case)
        const auto stack = [pl] (Song& s) {
            pl (s).uid = 0x1000000000000002ull;
            auto c = pl (s);
            c.uid = 0x1000000000000003ull;
            s.playlist.edit().insert (s.playlist.edit().begin() + 2, c);
        };
        const auto splitBoth = [] (Song& s) {
            auto& p = s.playlist.edit();
            auto b = p[1], c = p[2];
            for (auto* x : { &b, &c })
            {
                x->start = x->offset = 2 * ppq;
                x->length = 18 * ppq;
            }
            p[1].length = p[2].length = ppq;
            p.push_back (b);
            p.push_back (c);
        };
        const Edit edits[] = {
            { "a sounding clip is deleted", true, 0.0, false, false, [] (Song& s, double) { s.playlist.edit().erase (s.playlist.edit().begin() + 1); } },
            { "the clip before it is deleted: it plays on", false, 0.0, false, false, [] (Song& s, double) { s.playlist.edit().erase (s.playlist.edit().begin()); } },
            { "a sounding clip goes onto a muted track", true, 0.0, false, false, [pl] (Song& s, double) { pl (s).track = 3; } },
            { "a sounding clip is dragged half a second to the right", false, -0.5, true, false, [pl] (Song& s, double x) { pl (s).start = (std::int64_t) (x * ppq); } },
            { "the same, and the button's release never comes", false, -0.5, true, true, [pl] (Song& s, double x) { pl (s).start = (std::int64_t) (x * ppq); } },
            { "a sounding clip is dragged past the song position", true, 0.0, true, false, [pl] (Song& s, double x) { pl (s).start = (std::int64_t) (x * 16.0 * ppq); } },
            // the channel's instrument is made anew, and the voice went with the old one
            { "a sounding clip is pitched", false, 0.0, false, false, [pl] (Song& s, double) { pl (s).pitch = 5.0f; }, 150.0, std::pow (2.0, 5.0 / 12.0),
              {}, false, {}, 1.0, true },
            { "a sounding pitched clip is pitched again", false, 0.0, false, false, [pl] (Song& s, double) { pl (s).pitch = 7.0f; }, 150.0, std::pow (2.0, 7.0 / 12.0),
              [pl] (Song& s) { pl (s).pitch = 5.0f; }, false, {}, std::pow (2.0, 5.0 / 12.0), true },
            { "a sounding clip's pitch is taken back", false, 0.0, false, false, [pl] (Song& s, double) { pl (s).pitch = 0.0f; }, 150.0, 1.0,
              [pl] (Song& s) { pl (s).pitch = 5.0f; }, false, {}, std::pow (2.0, 5.0 / 12.0), true },
            // (Split at silence: the clip's first piece stays in its place in the list, the others are appended; each piece
            // plays the same file at the same time. Round 192e: in a project without clip ids the piece under the song position
            // started again while the old voice's end still sounded, 1.16 times one voice in the mouse check)
            { "Split at silence, the song position in a later piece", false, 0.0, false, false, [split] (Song& s, double) { split (s); }, 150.0, 1.0,
              {}, false, {}, 1.0, true, true },
            { "Split at silence, the pieces keep the clip's id", false, 0.0, false, false, [split] (Song& s, double) { split (s); }, 150.0, 1.0,
              [pl] (Song& s) { pl (s).uid = 0x1000000000000002ull; }, false, {}, 1.0, true, true },
            { "Split at silence into 40 pieces, the song position in the 30th, then Undo and Redo while it sounds", false, 0.0, false, false, {},
              150.0, 1.0, {}, false, undoRedo (split40, true, 0.0), 1.0, true, true },
            { "two clips the same stacked, both Split at silence, then Undo and Redo while they sound: never louder", false, 0.0, false, false, {},
              150.0, 1.0, stack, false, undoRedo (splitBoth, true, 0.0), 1.0, true, true },
            // (the coordinator: channels numbered anew while clips play; the other channel's clip on the same track, at the same
            // place, the same file: only its channel tells them apart)
            { "a channel above is deleted while two clips play, then Undo and Redo", false, 0.0, false, false, {}, 150.0, 1.0,
              [] (Song& s) { s.playlist.edit()[0].track = 2; }, false, undoRedo ([] (Song& s) { removeChannels (s, { 0 }); }, true, 0.0), 1.0, true, true },
            { "a clip with a fade-out Split at silence, Undo while a middle piece sounds: the fade-out at its end", true, 0.0, false, false, {},
              150.0, 1.0, fadeClip, false, undoRedo (split3, false, 1300.0), 1.0, false, true, 3.0 },
            { "a clip with a fade-out Split at silence, Undo and another edit at once while a middle piece sounds: the fade-out at its end",
              true, 0.0, false, false, {}, 150.0, 1.0, fadeClip, false, undoAndMore (split3, 1300.0), 1.0, false, true, 3.0 },
            { "a clip with a long fade-out Split at silence, Undo inside that fade while a middle piece sounds: no step in its level",
              true, 0.0, false, false, {}, 150.0, 1.0, longFade, false, undoRedo (split3, false, 1300.0), 1.0, true, true },
            // (round 192e, 192d's reading: the voice goes on as the later piece's; the engine's own Undo brings the whole clip
            // back while that voice sounds, Redo cuts it again: one voice all the time)
            { "Split at silence, then Undo and Redo while it sounds", false, 0.0, false, false, {}, 150.0, 1.0, {}, false,
              [split] (AudioEngine& e) {
                  const auto wait = [&e] (double msec) {
                      for (const auto t0 = juce::Time::getMillisecondCounterHiRes(); juce::Time::getMillisecondCounterHiRes() - t0 < msec;)
                      {
                          e.timerCallback();
                          juce::Thread::sleep (5);
                      }
                  };
                  e.editSong ([&split] (Song& s) { split (s); });
                  wait (250.0);
                  e.undo();
                  wait (250.0);
                  e.redo();
              },
              1.0, true, true },
            { "a sounding clip gets another sample", false, 0.0, false, false, [&other] (Song& s, double) { s.channels[1].samplePath = other.getFullPathName().toStdString(); }, 600.0 },
            { "keep pitch is switched off for a sounding clip", false, 0.0, false, false, [] (Song& s, double) { s.channels[1].sampler.keepPitch = false; }, 150.0, 1.0,
              [] (Song& s) { s.channels[1].sampler.keepPitch = true; s.channels[1].sampler.stretchBeats = 24.0f; } },
            { "a precomputed effect of a sounding clip is switched on", false, 0.0, false, false, [] (Song& s, double) { s.channels[1].sampler.precompute.reversePolarity = true; } },
            { "a sounding clip's file is read again", false, 0.0, false, false, {}, 150.0, 1.0, {}, false,
              [&file] (AudioEngine& e) { bool ara = false; e.reloadSampleEverywhere (file.getFullPathName(), ara); } },
            { "a muted channel is switched on in the middle of its clip", false, 0.0, false, false, [] (Song& s, double) { s.channels[1].muted = false; }, 150.0, 1.0,
              [] (Song& s) { s.channels[1].muted = true; }, true },
            { "Pattern is switched to Song in the middle of a clip", false, 0.0, false, false, [] (Song& s, double) { s.mode = PlayMode::song; }, 150.0, 1.0,
              [] (Song& s) { s.mode = PlayMode::pattern; }, true },
        };
        for (const auto& edit : edits)
        {
            auto song = base;
            if (edit.prepare)
                edit.prepare (song);
            auto live = start (song, true);
            if (live.engine == nullptr)
                continue;
            auto& engine = *live.engine;
            std::vector<float> out ((std::size_t) (deviceRate190un * 12.0), 0.0f);
            TempoDevice::capture = &out;
            TempoDevice::captured = 0;
            const auto run = [&engine, &now] (double msec) {
                const auto t0 = now();
                while (now() - t0 < msec)
                {
                    engine.timerCallback();
                    juce::Thread::sleep (5);
                }
            };
            engine.rewind();
            TempoDevice::recording = true;
            engine.startPlayback();
            run (1800.0);
            const auto window = (int) (deviceRate190un * 0.2);
            const auto beforeAt = TempoDevice::captured.load() - window;
            // (nothing heard before: the place the transport is at, half a window back)
            const auto before = edit.unheard ? engine.transport.positionTicks.load() / ppq * 60.0 / base.bpm - window * 0.5 / deviceRate190un : sweepAt (out, beforeAt, window, 150.0, edit.ratioBefore);
            const auto heard = edit.unheard && sweepAt (out, beforeAt, window) > 0.0;
            if (edit.call)
                edit.call (engine);
            else if (edit.drag)
            {
                juce::ModifierKeys::currentModifiers = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                engine.beginUndoGesture();
                for (int k = 1; k <= 15; ++k)
                {
                    engine.editSong ([&edit, k] (Song& s) { edit.move (s, k / 15.0); });
                    run (12.0);
                }
                juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
                if (! edit.noRelease)
                    engine.endUndoGesture();
            }
            else
                engine.editSong ([&edit] (Song& s) { edit.move (s, 1.0); });
            const auto done = TempoDevice::captured.load();
            run (900.0);
            TempoDevice::recording = false;
            const auto afterAt = TempoDevice::captured.load() - window;
            const auto after = sweepAt (out, afterAt, window, edit.first, edit.ratio);
            float loudest = 0.0f, level = 0.0f;
            for (int i = beforeAt; i < beforeAt + window; ++i)
                level = juce::jmax (level, std::abs (out[(std::size_t) i]));
            for (int i = beforeAt + window; i < done; ++i)
                loudest = juce::jmax (loudest, std::abs (out[(std::size_t) i]));
            const auto moved = after - before - (afterAt - beforeAt) / deviceRate190un;
            const auto what = "E: " + juce::String (edit.name);
            check (what + (edit.silent ? ": it is silent after that" : ": it is heard at its place after that"),
                   before > 0.0 && ! heard && (edit.silent ? after < 0.0 : after > 0.0 && std::abs (moved - edit.shift) < 0.06),
                   "read at " + juce::String (before, 2) + " s before, " + (after < 0.0 ? juce::String ("silent") : juce::String (after, 2) + " s, shifted by " + juce::String (moved, 2) + " s") + " after");
            if (! edit.silent)
            {
                const auto gap = longestSilenceMs (out, done, afterAt + window);
                check (what + ": it is heard without a break", gap < 60.0, "longest silence " + ms (gap));
            }
            if (edit.smooth)
            {
                const auto steepest = [&out] (int from, int to) {
                    auto step = 0.0f;
                    for (int i = juce::jmax (1, from); i < to; ++i)
                        step = juce::jmax (step, std::abs (out[(std::size_t) i] - out[(std::size_t) i - 1]));
                    return step;
                };
                const auto was = steepest (beforeAt, beforeAt + window), is = steepest (beforeAt + window, afterAt + window);
                check (what + ": no click", was > 0.0f && is < was * 4.0f, "the steepest step " + juce::String (is / juce::jmax (1.0e-6f, was), 1) + " times the tone's own");
            }
            if (edit.oneVoice)
            {
                auto most = 0.0f;
                for (int i = beforeAt + window; i < afterAt + window; ++i)
                    most = juce::jmax (most, std::abs (out[(std::size_t) i]));
                check (what + ": never louder than one voice", most < level * 1.03f, juce::String (most / juce::jmax (1.0e-6f, level), 2) + "x");
            }
            if (edit.fadeEnd > 0.0)
            {
                const auto peak = [&out] (double from, double to) {
                    auto most = 0.0f;
                    for (auto i = (std::size_t) (from * deviceRate190un); i < (std::size_t) (to * deviceRate190un) && i < out.size(); ++i)
                        most = juce::jmax (most, std::abs (out[i]));
                    return most;
                };
                // (early: after the middle piece's end, 0.7 s before the clip's, and before its fade, so a voice that ended with
                // its piece is red; late: inside the fade, neither as loud as before nor silent, 192d)
                const auto early = peak (edit.fadeEnd - 0.65, edit.fadeEnd - 0.55), late = peak (edit.fadeEnd - 0.2, edit.fadeEnd - 0.1);
                check (what + ": heard until its fade-out, faded out in it", early > level * 0.9f && late > level * 0.1f && late < level * 0.6f,
                       juce::String (early / juce::jmax (1.0e-6f, level), 2) + "x 0.6 s before its end, " + juce::String (late / juce::jmax (1.0e-6f, level), 2) + "x 0.15 s before it");
            }
            if (edit.drag)
                check (what + ": never louder than one voice meanwhile", loudest < level * 1.05f, juce::String (loudest / juce::jmax (1.0e-6f, level), 2) + "x");
            engine.stop();
            finish (live);
            TempoDevice::capture = nullptr;
        }
        juce::ModifierKeys::currentModifiers = saved;

        // The other direction: a clip in progress with no voice for a reason stays as it is at an edit that has nothing to do
        // with it, and the same clip twice on one spot is neither doubled nor lost. Each row: how loud (against one voice) and
        // where the file is read before the edit and half a second after it.
        const auto colour = [] (Song& s) { s.channels.edit()[0].colour = 0xff336699u; };
        struct Row
        {
            const char* name;
            std::function<void (Song&)> prepare, edit;
            double before, after; // the level that is right; < 0 = only told (0.1.35.1 decides what is right); after −2 = as before
            double scale = 1.0;
        };
        const auto twin = [pl] (Song& s) { auto c = pl (s); c.uid = 0; s.playlist.edit().insert (s.playlist.edit().begin() + 2, c); };
        const Row rows[] = {
            { "one clip", {}, colour, 1.0, 1.0 },
            { "a clip its cut group silenced", [] (Song& s) { s.channels[0].cutGroup = 1; s.channels[1].cutBy = 1; s.playlist.edit()[0].start = 2 * ppq; }, colour, 0.0, -1.0 },
            // (a channel's "cut itself" cuts its notes, not its Playlist clips: both clips sound, in 0.1.35.1 as well (1.41x))
            { "a clip overlapped by the next one of its channel, set to cut itself",
              [twin] (Song& s) { twin (s); s.channels[1].sampler.cut = true; s.playlist.edit()[2].start = 2 * ppq; s.playlist.edit()[2].track = 5; }, colour, -1.0, -2.0 },
            { "a clip longer than its file, played out", [&brief] (Song& s) { s.channels[1].samplePath = brief.getFullPathName().toStdString(); }, colour, 0.0, 0.0 },
            { "a clip on a muted track", [pl] (Song& s) { pl (s).track = 3; }, colour, 0.0, 0.0 },
            { "20 clips of one channel, 16 voices", [pl] (Song& s) {
                 for (int k = 0; k < 19; ++k) { auto c = pl (s); c.uid = 0; c.track = 6 + k; s.playlist.edit().push_back (c); }
                 s.channels[1].volume /= 16.0f; }, colour, -1.0, -1.0, 16.0 },
            { "a clip made half as loud (heard at its next start)", {}, [pl] (Song& s) { pl (s).gain = 0.5f; }, 1.0, -1.0 },
            { "a pitched clip made half as loud", [pl] (Song& s) { pl (s).pitch = 5.0f; }, [pl] (Song& s) { pl (s).gain = 0.5f; }, 1.0, 0.5 },
            // (faded out over its last 4 beats, from beat 16 on; made 14 beats shorter it is in the middle of that fade)
            { "a pitched clip made shorter, its fade at the end comes sooner",
              [pl] (Song& s) { pl (s).pitch = 5.0f; pl (s).fadeOut = 4 * ppq; }, [pl] (Song& s) { pl (s).length = 6 * ppq; }, 1.0, -1.0 },
            { "the same clip twice on one spot", twin, colour, 2.0, 2.0 },
            { "the same clip twice on one spot, a clip before them deleted", twin, [] (Song& s) { s.playlist.edit().erase (s.playlist.edit().begin()); }, 2.0, 2.0 },
            { "the same clip twice on one spot, one of them deleted", twin, [] (Song& s) { s.playlist.edit().erase (s.playlist.edit().begin() + 1); }, 2.0, 1.0 },
            { "the same clip twice on one spot, one of them to another track", twin, [pl] (Song& s) { pl (s).track = 5; }, 2.0, 2.0 },
            // (round 192e, 192d's reading of the Undo of Split at silence: one voice goes on as the new clip's, not both)
            { "the same clip twice on one spot, both replaced by one like them", twin, [pl] (Song& s) {
                 auto c = pl (s);
                 c.uid = 0x1000000000000099ull;
                 s.playlist.edit().erase (s.playlist.edit().begin() + 1, s.playlist.edit().begin() + 3);
                 s.playlist.edit().push_back (c); }, 2.0, 1.0 },
        };
        auto one = 0.0;
        for (const auto& row : rows)
        {
            auto song = base;
            if (row.prepare)
                row.prepare (song);
            auto live = start (song, true);
            if (live.engine == nullptr)
                continue;
            auto& engine = *live.engine;
            std::vector<float> out ((std::size_t) (deviceRate190un * 12.0), 0.0f);
            TempoDevice::capture = &out;
            TempoDevice::captured = 0;
            const auto run = [&engine, &now] (double msec) {
                const auto t0 = now();
                while (now() - t0 < msec)
                {
                    engine.timerCallback();
                    juce::Thread::sleep (5);
                }
            };
            engine.rewind();
            TempoDevice::recording = true;
            engine.startPlayback();
            run (1800.0);
            const auto window = (int) (deviceRate190un * 0.2);
            const auto measure = [&out, &sweepAt, window] (double& level) {
                const auto from = TempoDevice::captured.load() - window;
                auto sum = 0.0;
                for (int i = from; i < from + window; ++i)
                    sum += (double) out[(std::size_t) i] * out[(std::size_t) i];
                level = std::sqrt (sum / window);
                return sweepAt (out, from, window);
            };
            double levelBefore = 0.0, levelAfter = 0.0;
            const auto placeBefore = measure (levelBefore);
            const auto told = engine.transport.positionTicks.load() / ppq * 60.0 / base.bpm - window * 0.5 / deviceRate190un;
            engine.editSong ([&row] (Song& s) { row.edit (s); });
            run (500.0);
            TempoDevice::recording = false;
            const auto placeAfter = measure (levelAfter);
            if (one <= 0.0)
                one = levelBefore;
            const auto times = [&one, &row] (double level) { return one > 0.0 ? level * row.scale / one : -1.0; };
            const auto place = [] (double at) { return at < 0.0 ? juce::String() : " at " + juce::String (at, 2) + " s"; };
            const auto right = [] (double is, double wanted) { return wanted < 0.0 || std::abs (is - wanted) < 0.06; };
            const auto after = row.after == -2.0 ? times (levelBefore) : row.after;
            check ("R: " + juce::String (row.name) + ": as loud as it should be", right (times (levelBefore), row.before) && right (times (levelAfter), after),
                   juce::String (times (levelBefore), 2) + "x" + place (placeBefore) + " before (the song at " + juce::String (told, 2) + " s), "
                       + juce::String (times (levelAfter), 2) + "x" + place (placeAfter) + " half a second after");
            engine.stop();
            finish (live);
            TempoDevice::capture = nullptr;
        }
    }

    say ("checks: " + juce::String (checks) + ", failed: " + juce::String (errors.size()));
    return errors.isEmpty() ? "OK " + juce::String (checks) + " checks" : "FAIL: " + errors.joinIntoString ("; ");
}
} // namespace lynx
