// Round 190ub (issue #371, esiowry: "record armed inserts without requiring an active input device"): FL 2026 records an
// armed insert at its "Record" position (Post EQ by default) with no input device: the audio routed into it — samples,
// generators, other inserts. FL live check and REA: docs/analise/REA_rodada190ub.md.
//
// The check records through the live engine on a stand-in audio device (callbacks of 512 samples from its own thread, about
// four times faster than real time), as the record button and Play do, and compares each take with the export of its
// insert over the same range (ExportJob, 32-bit float, the stem's render: makeBounceSong):
//  1. no input device at all (the device has no inputs): inserts 1 (Post level and panning), 3 (Post effects) and 4, a bus
//     fed by inserts 1 and 2 (External and mixer input, i.e. before its effects), armed at once and recorded in one pass.
//     Insert 2 has the Limiter (72 samples of look-ahead), so the bus's input is 72 samples late (PdcPlan::inAlign): each
//     take must equal its export bit for bit from the sample its clip's offset points at, and that offset must be the
//     insert's input alignment exactly (no round trip, no manual offset: those are the device input's). Arming raises no
//     "no input" notice; one undo step takes every take away again.
//  2. a device with two inputs (a steady 0.125 on both): insert 5 with that input and a sampler routed into it, armed at
//     Post EQ, records both (FL: the insert's sum), insert 6 with the same input at "External input only" records the
//     input alone; the input's take keeps the recording latency compensation (round trip + PDC), the routed one does not.
//  3. the Mixer's input box warning (takes::armedRecordsNothing): an insert other inserts route into records them, an
//     empty one or "External input only" without an input records nothing.

#include "engine/AudioEngine.h"
#include "engine/SafeText.h"

#include "engine/Exporter.h"
#include "core/TakeRecording.h"

namespace lynx
{
namespace
{
struct RecDevice final : juce::AudioIODevice, private juce::Thread
{
    RecDevice() : juce::AudioIODevice ("Record test device", "Insert record test"), juce::Thread ("record test device") {}
    ~RecDevice() override { close(); }

    static constexpr double rate = 48000.0;
    static constexpr int block = 512;
    static inline int inputs = 0;      // (the test sets it before opening: 0 = no input device at all)
    static inline float level = 0.125f; // what every input channel delivers

    juce::StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }
    juce::StringArray getInputChannelNames() override { return inputs > 0 ? juce::StringArray ("In 1", "In 2") : juce::StringArray(); }
    juce::Array<double> getAvailableSampleRates() override { return { rate }; }
    juce::Array<int> getAvailableBufferSizes() override { return { block }; }
    int getDefaultBufferSize() override { return block; }
    juce::String open (const juce::BigInteger& ins, const juce::BigInteger& outs, double, int) override
    {
        close();
        outsNow = outs;
        outsNow.setRange (2, juce::jmax (0, outsNow.getHighestBit() - 1), false);
        insNow = ins;
        insNow.setRange (inputs, juce::jmax (0, insNow.getHighestBit() + 1 - inputs), false);
        data.setSize (2, block);
        input.setSize (2, block);
        for (int c = 0; c < 2; ++c)
            juce::FloatVectorOperations::fill (input.getWritePointer (c), level, block);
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
    juce::BigInteger getActiveInputChannels() const override { return insNow; }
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
                    const float* in[2] = { input.getReadPointer (0), input.getReadPointer (1) };
                    callback->audioDeviceIOCallbackWithContext (in, insNow.countNumberOfSetBits(), data.getArrayOfWritePointers(), data.getNumChannels(),
                                                                block, {});
                }
            }
            juce::Thread::sleep (2);
        }
    }

    juce::BigInteger outsNow, insNow;
    juce::AudioBuffer<float> data, input;
    juce::CriticalSection callbackLock;
    juce::AudioIODeviceCallback* callback = nullptr;
    bool opened = false;
};

struct RecType final : juce::AudioIODeviceType
{
    RecType() : juce::AudioIODeviceType ("Insert record test") {}
    void scanForDevices() override {}
    // (one device does both, as ASIO; with no inputs, an output-only interface: no input device at all)
    juce::StringArray getDeviceNames (bool input) const override
    {
        return input ? (RecDevice::inputs > 0 ? juce::StringArray ("Record test device") : juce::StringArray()) : juce::StringArray ("Record test device");
    }
    int getDefaultDeviceIndex (bool input) const override { return input && RecDevice::inputs == 0 ? -1 : 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool input) const override { return d != nullptr && (! input || RecDevice::inputs > 0) ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
    {
        return out == "Record test device" ? new RecDevice() : nullptr;
    }
};

bool writeTestSample (const juce::File& file, int kind)
{
    juce::AudioBuffer<float> b (1, 24000);
    const double f = kind == 0 ? 220.0 : kind == 1 ? 331.0 : 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / 48000.0;
        b.setSample (0, i, f > 0.0 ? (float) (0.3 * std::sin (2.0 * juce::MathConstants<double>::pi * f * t) * std::exp (-3.0 * t))
                                   : (i % 2400 < 24 ? 0.25f : 0.0f));
    }
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (file.createOutputStream().release(), 48000.0, 1, 32, {}, 0));
    return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

struct Audio
{
    std::vector<float> l, r;
};

Audio readTestWav (const juce::File& file)
{
    Audio a;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
    if (reader == nullptr)
        return a;
    juce::AudioBuffer<float> b ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&b, 0, b.getNumSamples(), 0, true, true);
    a.l.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    const auto rc = b.getNumChannels() > 1 ? 1 : 0;
    a.r.assign (b.getReadPointer (rc), b.getReadPointer (rc) + b.getNumSamples());
    return a;
}

// inserts: 1 "Lead" (sampler 220 Hz, a Utility cut, fader and pan off centre, to the Master and the bus), 2 "Clicks" (the
// Limiter: 72 samples of latency, to the bus only), 3 "Pad" (sampler 331 Hz, a Delay, fader off unity), 4 "Bus" (a Delay),
// 5 "Mic" (input 1-2, a click sampler routed in), 6 "Mic only" (input 1-2, External input only, the same sampler)
Song recordSong (const juce::File& folder)
{
    Song s;
    s.bpm = 120.0;
    s.mixer = Song::defaultMixer (8);
    s.mixer[0].effects.clear();
    auto channel = [&] (const char* name, int sample, int insert) {
        ChannelDef ch;
        ch.instrument = InstrumentKind::sampler;
        ch.samplePath = folder.getChildFile ("rec190ub-" + juce::String (sample) + ".wav").getFullPathName().toStdString();
        ch.name = name;
        ch.volume = 0.8f;
        ch.mixerTrack = insert;
        s.channels.push_back (ch);
    };
    channel ("Low", 0, 1);
    channel ("Clicks", 2, 2);
    channel ("High", 1, 3);
    channel ("Mic clicks", 2, 5);
    channel ("Mic only clicks", 2, 6);
    const char* names[] = { "Master", "Lead", "Clicks", "Pad", "Bus", "Mic", "Mic only", "Empty" };
    for (int t = 1; t < 8; ++t)
    {
        auto& m = s.mixer[(std::size_t) t];
        m.name = names[t];
        m.monitor = InputMonitor::whenArmed; // (FL's default)
        m.recordSource = RecordSource::postEq;
    }
    auto cut = makeEffectSlot (EffectKind::utility);
    cut.params[0] = 0.35f;
    s.mixer[1].effects.push_back (cut);
    s.mixer[1].volume = 0.6f;
    s.mixer[1].pan = 0.25f;
    s.mixer[1].sends.push_back ({ 4, 1.0f });
    s.mixer[2].toMaster = false;
    s.mixer[2].sends.push_back ({ 4, 1.0f });
    s.mixer[2].effects.push_back (makeEffectSlot (EffectKind::limiter));
    s.mixer[3].effects.push_back (makeEffectSlot (EffectKind::delay));
    s.mixer[3].volume = 0.5f;
    s.mixer[4].effects.push_back (makeEffectSlot (EffectKind::delay));
    for (int t : { 5, 6 })
    {
        s.mixer[(std::size_t) t].inputChannel = 0;
        s.mixer[(std::size_t) t].inputStereo = true;
    }
    s.mixer[6].recordSource = RecordSource::externalInput;
    auto& p = s.patterns.emplace_back();
    for (int k = 0; k < 8; ++k)
        for (int c = 0; c < (int) s.channels.size(); ++c)
            p.notes.push_back ({ (std::int64_t) k * ppq / 2 + c * 37, ppq / 3, c, 60 + (k % 3) * 2, 0.7f + 0.03f * (float) k });
    p.sortNotes();
    Clip clip;
    clip.length = 8 * ppq;
    s.playlist.push_back (clip);
    s.mode = PlayMode::song;
    return s;
}

exportopts::Options recordExportOptions()
{
    exportopts::Options o;
    o.format = exportopts::Format::wav;
    o.wavBits = 32;
    o.sampleRate = RecDevice::rate;
    o.tail = exportopts::TailMode::leave;
    o.hqAllPlugins = false;
    o.disableMaxPolyphony = false;
    o.pluginWarmUp = false;
    return o;
}

juce::String dbOf (float v) { return juce::String (juce::Decibels::gainToDecibels (v, -200.0f), 1) + " dBFS"; }
} // namespace

juce::String AudioEngine::insertRecord190ubSelfTest (const std::function<void (const juce::String&)>& log)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("lynx-insrec190ub-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    folder.createDirectory();
    struct Cleanup
    {
        juce::File f;
        ~Cleanup()
        {
            f.deleteRecursively();
            RecDevice::inputs = 0;
        }
    } cleanup { folder };
    for (int k = 0; k < 3; ++k)
        if (! writeTestSample (folder.getChildFile ("rec190ub-" + juce::String (k) + ".wav"), k))
            return "ERROR can't write the test samples in " + folder.getFullPathName();
    auto song = recordSong (folder); // (record() plays it: each part sets its recording positions here)
    const auto options = recordExportOptions();
    const std::int64_t frames = (std::int64_t) std::llround (song.secondsForTicks (8 * ppq) * RecDevice::rate); // the song: 2 bars
    juce::StringArray errors;
    int checks = 0;
    auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        ++checks;
        say ((ok ? "ok   " : "FAIL ") + what + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
        if (! ok)
            errors.add (what + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
    };

    auto exportStem = [&] (const Song& s, int insert, const juce::String& name) {
        const auto file = folder.getChildFile (name + ".wav");
        ExportJob job (makeBounceSong (s, insert), options, file);
        job.setExactFrames (frames);
        juce::String error;
        if (! job.run ({}, error))
        {
            errors.add (name + ": " + error);
            return Audio {};
        }
        return readTestWav (file);
    };

    // one recording through the live engine: `armed` inserts, `inputs` device inputs; the song after the takes landed
    struct Take
    {
        int insert = -1;
        juce::File file;
        Clip clip;
        int playThrough = -1;
    };
    struct Recording
    {
        std::vector<Take> takes;
        Song before, after, undone;
        RecordingNotice armNotice;
        bool deviceOpen = false; // (after arming)
        int compensation = 0; // the device input's (round trip + manual + PDC)
        PdcPlan pdc;
        juce::String error;
    };
    auto record = [&] (const std::vector<int>& armed, int inputs) {
        Recording rec;
        RecDevice::inputs = inputs;
        AudioEngine live (false);
        live.player.setProcessor (&live.graph);
        live.deviceManager.addAudioDeviceType (std::make_unique<RecType>());
        if (const auto e = live.deviceManager.initialise (inputs, 2, nullptr, true); e.isNotEmpty())
        {
            rec.error = "open the stand-in device: " + e;
            return rec;
        }
        live.deviceManager.addAudioCallback (&live);
        live.setSong (song);
        for (int i = 0; i < 20; ++i) // (the rack is built and published by the engine's timer)
        {
            live.timerCallback();
            juce::Thread::sleep (10);
        }
        live.recordingSettings.format = takes::SampleFormat::float32; // (bit for bit: no rounding to 24 bits)
        live.recordingSettings.trackTakeNames = false;                // (FL's names)
        live.setRecordingTarget (folder.getChildFile ("Recorded"), "rec190ub");
        live.recordingNotice = {};
        for (const auto t : armed)
            live.setInsertArmed (t, true);
        rec.armNotice = live.recordingNotice;
        rec.deviceOpen = live.deviceManager.getCurrentAudioDevice() != nullptr && live.deviceManager.getCurrentAudioDevice()->isOpen();
        auto o = live.getRecordOptions();
        o.recordAudio = true;
        o.countInBars = 0;
        o.waitForInput = false;
        o.punchLoopRegion = false;
        o.preRollBars = o.postRollBars = 0;
        live.setRecordOptions (o);
        live.stop();
        live.rewind();
        live.timerCallback();
        rec.before = live.getSong();
        live.setRecording (true);
        live.timerCallback(); // (the files open before Play: the first block is recorded)
        live.startPlayback();
        const auto since = juce::Time::getMillisecondCounter();
        while (live.takeFrames.load() < frames + 4 * RecDevice::block && juce::Time::getMillisecondCounter() - since < 60000)
        {
            live.timerCallback();
            juce::Thread::sleep (10);
        }
        rec.compensation = live.takeLatency;
        rec.pdc = live.getPdcPlan();
        if (live.takeCount == 0)
            rec.error = "no take was recording (" + live.recordingError + ")";
        live.stop();
        for (int i = 0; i < 20; ++i)
        {
            live.timerCallback();
            juce::Thread::sleep (10);
        }
        live.setRecording (false);
        live.timerCallback();
        rec.after = live.getSong();
        for (std::size_t c = rec.before.channels.size(); c < rec.after.channels.size(); ++c)
        {
            const auto& ch = rec.after.channels[c];
            Take t;
            t.file = juce::File (lynx::utf8text::toJuce (ch.samplePath));
            t.playThrough = ch.mixerTrack;
            for (const auto a : armed)
                if (t.file.getFileNameWithoutExtension().endsWith ("_" + lynx::utf8text::toJuce (song.mixer[(std::size_t) a].name)))
                    t.insert = a;
            for (const auto& clip : rec.after.playlist)
                if (clip.kind == ClipKind::audio && clip.channel == (int) c)
                    t.clip = clip;
            rec.takes.push_back (t);
        }
        live.undo(); // (one step: the takes of one recording)
        rec.undone = live.getSong();
        live.deviceManager.removeAudioCallback (&live);
        live.deviceManager.closeAudioDevice();
        return rec;
    };
    const auto tps = song.bpm * ppq / (60.0 * RecDevice::rate); // ticks per sample
    // where the clip starts playing its file, in samples of the file (song tick 0 = the take's start here)
    auto fileSampleAtZero = [&] (const Clip& c) { return ((double) c.offset + (double) c.offsetFraction) / tps - (double) c.start / tps; };
    auto compare = [&] (const Audio& take, const Audio& stem, int from) {
        float d = 0.0f;
        std::size_t n = 0;
        for (std::size_t i = 0; i < stem.l.size() && i + (std::size_t) from < take.l.size(); ++i, ++n)
            d = juce::jmax (d, std::abs (take.l[i + (std::size_t) from] - stem.l[i]), std::abs (take.r[i + (std::size_t) from] - stem.r[i]));
        return std::make_pair (d, n);
    };
    auto takeOf = [] (const Recording& r, int insert) {
        for (const auto& t : r.takes)
            if (t.insert == insert)
                return t;
        return Take {};
    };

    // --- 1. no input device: routed audio at three positions, three inserts at once ----------------------------------
    {
        auto plan = song;
        plan.mixer[1].recordSource = RecordSource::postLevel;
        plan.mixer[3].recordSource = RecordSource::postEffects;
        plan.mixer[4].recordSource = RecordSource::externalAndMixer;
        song = plan;
        const auto rec = record ({ 1, 3, 4 }, 0);
        check ("no input device: the device still plays after arming", rec.deviceOpen);
        check ("no input device: arming raised no notice", rec.armNotice.issue == InputIssue::none, juce::String ((int) rec.armNotice.issue));
        check ("no input device: the recording made takes", rec.error.isEmpty() && rec.takes.size() == 3,
               rec.error.isNotEmpty() ? rec.error : juce::String ((int) rec.takes.size()) + " takes");
        check ("the bus's input is late by the Limiter's look-ahead (the test's premise)", rec.pdc.inAlign.size() > 4 && rec.pdc.inAlign[4] > 0,
               rec.pdc.inAlign.size() > 4 ? juce::String (rec.pdc.inAlign[4]) : juce::String ("no plan"));
        check ("the device input's compensation differs from every insert's alignment (the test's premise)",
               rec.compensation > 0 && rec.pdc.inAlign.size() > 4 && rec.compensation != rec.pdc.inAlign[1] && rec.compensation != rec.pdc.inAlign[4],
               juce::String (rec.compensation));
        // the stems the takes must equal: Post level = the insert's output (its stem); Post effects = the stem with the
        // fader and pan at their neutral places; External and mixer input = the stem with the effects switched off as well
        auto postFx = plan;
        postFx.mixer[3].volume = unityFader;
        postFx.mixer[3].pan = 0.0f;
        auto preFx = plan;
        preFx.mixer[4].volume = unityFader;
        preFx.mixer[4].pan = 0.0f;
        preFx.mixer[4].effectsOn = false;
        // (the bus's stem: insert 1 also goes to the Master, and a stem plays its feeders as the mix does, so their own
        // routes to the Master would be in it; the tap holds only what reaches the bus)
        auto preFxAsMix = preFx;
        preFx.mixer[1].toMaster = false;
        const std::pair<int, Audio> wanted[] = { { 1, exportStem (plan, 1, "stem-1") }, { 3, exportStem (postFx, 3, "stem-3-postfx") },
                                                 { 4, exportStem (preFx, 4, "stem-4-prefx") } };
        {
            // (information: the bus's stem with insert 1's own route to the Master left in)
            const auto asMix = exportStem (preFxAsMix, 4, "stem-4-prefx-asmix");
            const auto take = takeOf (rec, 4);
            if (take.file.existsAsFile() && rec.pdc.inAlign.size() > 4)
                say ("info: the bus's take against its stem with insert 1's route to the Master kept: "
                     + dbOf (compare (readTestWav (take.file), asMix, rec.pdc.inAlign[4]).first));
        }
        const char* what[] = { "", "Post level and panning", "", "Post effects", "External and mixer input (before the effects)" };
        for (const auto& [insert, stem] : wanted)
        {
            const auto take = takeOf (rec, insert);
            const auto label = "insert " + juce::String (insert) + " at " + what[insert];
            if (! take.file.existsAsFile())
            {
                check (label + ": a take", false, "no file");
                continue;
            }
            const auto at = fileSampleAtZero (take.clip);
            const auto align = rec.pdc.inAlign.size() > (std::size_t) insert ? rec.pdc.inAlign[(std::size_t) insert] : -1;
            check (label + ": the clip starts at the recording's start", take.clip.start == 0, juce::String (take.clip.start));
            check (label + ": the clip plays its file from the insert's input alignment, to the sample", std::abs (at - (double) align) < 1.0e-3,
                   juce::String (at, 4) + " samples, alignment " + juce::String (align) + ", device compensation " + juce::String (rec.compensation));
            const auto audio = readTestWav (take.file);
            const auto [d, n] = compare (audio, stem, juce::jmax (0, align));
            check (label + ": the take = the export of the insert, bit for bit", d == 0.0f && n + 8 >= stem.l.size() && stem.l.size() >= (std::size_t) frames - 1,
                   "max difference " + dbOf (d) + " over " + juce::String ((int) n) + " samples, the export has " + juce::String ((int) stem.l.size()));
            float peak = 0.0f;
            for (const auto v : stem.l)
                peak = juce::jmax (peak, std::abs (v));
            check (label + ": the export has sound", peak > 0.01f, dbOf (peak));
            check (label + ": FL's file name (<project>_<date>_<insert>)", take.file.getFileName().startsWith ("rec190ub_") && take.file.getParentDirectory().getFileName() == "Recorded",
                   take.file.getFullPathName());
        }
        check ("one undo step takes the three takes away", rec.after.channels.size() == rec.before.channels.size() + 3
                                                                && rec.undone.channels.size() == rec.before.channels.size() && rec.undone.playlist.size() == rec.before.playlist.size(),
               juce::String ((int) rec.after.channels.size()) + " -> " + juce::String ((int) rec.undone.channels.size()) + " channels");
        song = recordSong (folder);
    }

    // --- 2. a device input and routed audio on the same insert --------------------------------------------------------
    {
        const auto rec = record ({ 5, 6 }, 2);
        check ("with a device input: the recording made both takes", rec.error.isEmpty() && rec.takes.size() == 2,
               rec.error.isNotEmpty() ? rec.error : juce::String ((int) rec.takes.size()) + " takes");
        const auto routed = exportStem (song, 5, "stem-5");
        const auto mixed = takeOf (rec, 5), alone = takeOf (rec, 6);
        if (mixed.file.existsAsFile())
        {
            const auto audio = readTestWav (mixed.file);
            const auto align = rec.pdc.inAlign.size() > 5 ? rec.pdc.inAlign[5] : 0;
            check ("Post EQ with an input: the clip plays its file from the insert's alignment (no round trip)",
                   std::abs (fileSampleAtZero (mixed.clip) - (double) align) < 1.0e-3, juce::String (fileSampleAtZero (mixed.clip), 4) + " samples");
            float d = 0.0f;
            std::size_t n = 0;
            for (std::size_t i = 0; i < routed.l.size() && i + (std::size_t) align < audio.l.size(); ++i, ++n)
                d = juce::jmax (d, std::abs (audio.l[i + (std::size_t) align] - (routed.l[i] + RecDevice::level)),
                                std::abs (audio.r[i + (std::size_t) align] - (routed.r[i] + RecDevice::level)));
            check ("Post EQ with an input: the take = the routed audio + the input (FL: the insert's sum)", d < 1.0e-6f && n + 8 >= routed.l.size(),
                   "max difference " + dbOf (d));
        }
        else
            check ("Post EQ with an input: a take", false, "no file");
        if (alone.file.existsAsFile())
        {
            const auto audio = readTestWav (alone.file);
            auto onlyInput = ! audio.l.empty();
            for (std::size_t i = 0; i < audio.l.size() && onlyInput; ++i)
                onlyInput = audio.l[i] == RecDevice::level && audio.r[i] == RecDevice::level;
            check ("External input only: the take is the input alone", onlyInput, juce::String ((int) audio.l.size()) + " samples");
            check ("External input only: the clip keeps the recording latency compensation (round trip + PDC)",
                   std::abs (fileSampleAtZero (alone.clip) - (double) rec.compensation) < 1.0e-3,
                   juce::String (fileSampleAtZero (alone.clip), 4) + " samples, compensation " + juce::String (rec.compensation));
        }
        else
            check ("External input only: a take", false, "no file");
    }

    // --- 3. the Mixer's input box: what an armed insert without an input records -------------------------------------
    {
        check ("input box: a bus other inserts route into records them", ! takes::armedRecordsNothing (song, 4));
        check ("input box: an insert a channel plays into records it", ! takes::armedRecordsNothing (song, 1));
        check ("input box: an insert nothing feeds records nothing", takes::armedRecordsNothing (song, 7));
        auto ext = song;
        ext.mixer[4].recordSource = RecordSource::externalInput;
        check ("input box: External input only without an input records nothing", takes::armedRecordsNothing (ext, 4));
        check ("input box: an insert with an input records it", ! takes::armedRecordsNothing (song, 6));
        check ("the device is needed only for an input or External input only",
               takes::takeNeedsInput (RecordSource::externalInput, false) && ! takes::takeNeedsInput (RecordSource::postEq, false)
                   && takes::takeNeedsInput (RecordSource::postEq, true));
    }

    if (! errors.isEmpty())
        return "ERROR " + juce::String (errors.size()) + " of " + juce::String (checks) + " checks: " + errors.joinIntoString ("; ");
    return "OK " + juce::String (checks) + " checks";
}
} // namespace lynx
