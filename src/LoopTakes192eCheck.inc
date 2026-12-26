// Round 192e: recording in a loop with the time selection made BEFORE the recording (coordinator, 26 Dec 2026): it loops in
// every layout and the takes are those of 0.1.35.1. `--looptakes192etest <report>` records the same inputs in every case and
// writes down where the song was, and every clip, take file and note it left; tests/round/looptakes192e.sh compares the report
// with the base app's, line by line. The function uses only what 0.1.35.1 has, so the same file builds there.
// The cases "moved" change the selection in the middle of the recording: the song's jumps, the files and the notes are those of
// 0.1.35.1 too; where the parts of an audio take lie is not (0.1.35.1 put every pass where the selection was last), so each click
// is looked for where the song was heard when it came in.
// Part of the app's class in Main.cpp.
bool loopTakes192e (const juce::File& report)
{
    using namespace lynx;
    struct Microphone final : juce::AudioIODevice
    {
        Microphone() : juce::AudioIODevice ("192e loop", "192e loop") {}
        juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
        juce::StringArray getInputChannelNames() override { return { "In 1", "In 2" }; }
        juce::Array<double> getAvailableSampleRates() override { return { 44100.0 }; }
        juce::Array<int> getAvailableBufferSizes() override { return { 512 }; }
        int getDefaultBufferSize() override { return 512; }
        juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
        void close() override {}
        bool isOpen() override { return true; }
        void start (juce::AudioIODeviceCallback*) override {} // (the check calls the engine's callback itself)
        void stop() override {}
        bool isPlaying() override { return true; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return 512; }
        double getCurrentSampleRate() override { return 44100.0; }
        int getCurrentBitDepth() override { return 32; }
        juce::BigInteger getActiveOutputChannels() const override
        {
            juce::BigInteger b;
            b.setRange (0, 2, true);
            return b;
        }
        juce::BigInteger getActiveInputChannels() const override { return getActiveOutputChannels(); }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }
    };
    struct MicrophoneType final : juce::AudioIODeviceType
    {
        MicrophoneType() : juce::AudioIODeviceType ("192e loop") {}
        void scanForDevices() override {}
        juce::StringArray getDeviceNames (bool) const override { return juce::StringArray ("192e loop"); }
        int getDefaultDeviceIndex (bool) const override { return 0; }
        int getIndexOfDevice (juce::AudioIODevice* d, bool) const override { return d != nullptr ? 0 : -1; }
        bool hasSeparateInputsAndOutputs() const override { return false; }
        juce::AudioIODevice* createDevice (const juce::String&, const juce::String&) override { return new Microphone; }
    };
    enum class Set { stopped, armed, playing }; // when the time selection is made: before Record, before Play, while it plays (Record comes after it)
    const char* setNames[] { "made before Record", "made with Record on, before Play", "made while it plays, before Record" };
    const std::pair<layoutstyle::Style, const char*> layouts[] { { layoutstyle::Style::pattern, "Pattern" }, { layoutstyle::Style::simple, "Simple" }, { layoutstyle::Style::clipLaunch, "Clip-launch" } };
    constexpr std::int64_t bar = 4 * ppq, barSamples = 88200, beatSamples = barSamples / 4; // (120 BPM)
    juce::String text;
    auto allGood = true;
    const auto was = layoutstyle::current();
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-192e-loop", {});
    struct Plan
    {
        layoutstyle::Style style;
        juce::String name;
        Set when;
        int from;
        bool loopRecord, overdub;
        int first = 4, last = 6;           // the selection the recording starts with, in bars (0 0: none)
        double moved = 0.0;                // bars into the recording (0: it stays)
        int to = 0, toEnd = 0, jumps = 0;  // the new one, and how often the song jumps then with Loop record on
    };
    std::vector<Plan> plans;
    for (const auto& [style, styleName] : layouts)
        for (const auto when : { Set::stopped, Set::armed, Set::playing })
            for (const auto from : { 4, 5, 3 }) // recording starts at its start, inside it, one bar before it
                for (const auto loopRecord : { true, false })
                    for (const auto overdub : { true, false })
                        if (overdub || (from == 4 && when == Set::stopped)) // (Replace: once a layout)
                            plans.push_back ({ style, juce::String (styleName) + ", selection of bars 5 to 6 " + setNames[(int) when] + ", from bar " + juce::String (from + 1), when, from, loopRecord, overdub });
    for (const auto& [style, styleName] : layouts)
        for (const auto loopRecord : { true, false })
        {
            const auto add = [&, style = style, name = juce::String (styleName)] (const char* what, int first, int last, double moved, int to, int toEnd, int jumps) {
                plans.push_back ({ style, name + ", selection moved while recording: " + what, Set::stopped, 4, loopRecord, true, first, last, moved, to, toEnd, jumps });
            };
            add ("none, then behind the position", 0, 0, 1.25, 2, 4, 3);
            add ("none, then ahead of it", 0, 0, 1.25, 6, 8, 2);
            add ("on to the next two bars in the first pass", 4, 6, 1.25, 6, 8, 2);
            add ("back two bars in the second pass", 4, 6, 2.75, 2, 4, 4);
            add ("away in the second pass", 4, 6, 2.75, 0, 0, 1);
        }
    for (const auto& plan : plans)
    {
        const auto when = plan.when;
        const auto from = plan.from;
        const auto loopRecord = plan.loopRecord, overdub = plan.overdub;
        layoutstyle::setCurrent (plan.style);
        text << "== " << plan.name << ", Loop record " << (loopRecord ? "on" : "off") << (overdub ? "" : ", Replace") << "\n";
        AudioEngine engine (true, 0, false, true);
        auto song = Song::makeDefault();
        song.bpm = 120.0;
        song.mode = PlayMode::song;
        song.playlist.clear();
        song.patterns.resize (1);
        song.patterns[0].notes.clear();
        song.patterns[0].lengthTicks = 0;
        if (song.mixer.size() < 2)
            song.mixer.resize (2);
        song.mixer[1].monitor = InputMonitor::off;
        song.mixer[1].recordSource = RecordSource::externalInput;
        Clip far; // (the song is longer than the selection)
        far.start = 15 * bar;
        far.length = bar;
        far.track = 20;
        song.playlist.push_back (far);
        engine.setSong (song);
        engine.setRecordingTarget (folder.getNonexistentChildFile ("case", {}), "take");
        auto o = engine.getRecordOptions();
        o.loopRecord = loopRecord;
        o.recordNotes = o.recordAudio = true;
        o.askWhatToRecord = false;
        o.mode = overdub ? RecordMode::overdub : RecordMode::replace;
        o.quantise = 0;
        o.countInBars = o.preRollBars = o.postRollBars = 0;
        o.punchLoopRegion = o.waitForInput = o.recordingMarkers = o.lastLoopPassPlays = o.compensateOutput = false;
        engine.setRecordOptions (o);
        auto& devices = engine.getDeviceManager();
        devices.addAudioDeviceType (std::make_unique<MicrophoneType>());
        devices.setCurrentAudioDeviceType ("192e loop", false);
        auto setup = devices.getAudioDeviceSetup();
        setup.outputDeviceName = setup.inputDeviceName = "192e loop";
        setup.useDefaultInputChannels = setup.useDefaultOutputChannels = false;
        setup.inputChannels.setRange (0, 2, true);
        setup.outputChannels.setRange (0, 2, true);
        const auto error = devices.setAudioDeviceSetup (setup, false);
        auto* device = devices.getCurrentAudioDevice();
        if (device == nullptr)
        {
            text << "no device: " << error << "\n";
            allGood = false;
            continue;
        }
        const auto settle = [&] {
            for (int k = 0; k < 3; ++k)
            {
                engine.timerCallbackForTests();
                engine.dispatchPendingMessages();
                Xm190Kit::settle (10);
            }
        };
        engine.deviceCallback().audioDeviceAboutToStart (device);
        settle();
        engine.setInsertInput (1, 0, false);
        engine.setInsertArmed (1, true);
        const auto select = [&] { engine.editSong ([&] (Song& s) { s.loopStart = plan.first * bar, s.loopEnd = plan.last * bar, s.loopOff = false; }, false); };
        const auto at = [&] { return engine.getTransport().positionTicks.load(); };
        std::vector<float> in (512), silence (512), l (512), r (512);
        std::int64_t fed = 0;
        int notes = 0;
        auto recording = false;
        juce::StringArray jumps; // the position after every jump back, and the samples before it
        auto last = -1.0;
        std::vector<double> heard; // where the song was when each click came in
        const auto run = [&] (std::int64_t until) {
            juce::AudioIODeviceCallbackContext context;
            const float* ins[] = { in.data(), silence.data() };
            float* outs[] = { l.data(), r.data() };
            for (int k = 1; fed < until; ++k)
            {
                std::fill (in.begin(), in.end(), 0.0f);
                for (std::int64_t i = 0; i < 512; ++i)
                    if ((fed + i) % beatSamples == beatSamples / 2)
                        in[(std::size_t) i] = 0.2f + 0.01f * (float) ((fed + i) / beatSamples);
                engine.deviceCallback().audioDeviceIOCallbackWithContext (ins, 2, outs, 2, 512, context);
                const auto before = fed;
                fed += 512;
                if (at() < last)
                    jumps.add ("after " + juce::String (fed) + " samples to " + juce::String (at(), 3));
                last = at();
                for (std::int64_t i = 0; i < 512 && recording; ++i)
                    if (in[(std::size_t) i] > 0.0f) // (no jump lies between a click and the end of its block)
                        heard.push_back (at() - (double) (512 - i) * (double) bar / (double) barSamples);
                const auto into = [&] (std::int64_t n) { return n % beatSamples; };
                const auto midi = [&] (juce::MidiMessage m) { // (played at the position the last callback left)
                    const auto clock = engine.liveClock();
                    m.setTimeStamp ((clock.timeMs + (at() - clock.tick) / std::max (1.0e-6, clock.ticksPerMs)) / 1000.0);
                    engine.injectMidiInput (m);
                };
                if (recording && into (before) < beatSamples / 2 && into (fed) >= beatSamples / 2)
                    midi (juce::MidiMessage::noteOn (1, 40 + notes++, (juce::uint8) 100));
                else if (recording && notes > 0 && into (before) < beatSamples * 3 / 4 && into (fed) >= beatSamples * 3 / 4)
                    midi (juce::MidiMessage::noteOff (1, 39 + notes));
                if (k % 8 == 0)
                {
                    engine.timerCallbackForTests();
                    engine.dispatchPendingMessages();
                }
            }
        };
        if (when == Set::stopped)
            select();
        engine.seek ((double) (from * bar));
        run (512);
        if (when == Set::playing)
        {
            engine.play();
            run (512 * 10);
            select();
            run (512 * 20);
        }
        engine.setRecording (true);
        if (when == Set::armed)
            select();
        settle(); // (the file is ready before Play)
        recording = true;
        const auto began = fed;
        if (when != Set::playing)
            engine.play();
        // (an edit in the middle that has nothing to do with the selection: the song is published again)
        if (plan.moved > 0.0)
        {
            run (began + (std::int64_t) (plan.moved * (double) barSamples));
            engine.editSong ([&] (Song& s) { s.loopStart = plan.to * bar, s.loopEnd = plan.toEnd * bar; }, false);
        }
        run (began + 3 * barSamples + 5000);
        engine.editSong ([] (Song& s) { s.channels[0].volume *= 0.5f; });
        run (began + 4 * barSamples + 7000);
        engine.editSong ([] (Song& s) { s.mixer[1].name = "Take"; });
        run (began + 7 * barSamples);
        recording = false;
        const auto wraps = jumps.size(); // (Stop goes back too)
        engine.stop();
        run (fed + 512);
        settle();
        settle();
        engine.setRecording (false);
        settle();

        const auto& s = engine.getSong();
        text << "jumps: " << (jumps.isEmpty() ? juce::String ("none") : jumps.joinIntoString ("; ")) << "\n";
        const auto error2 = engine.getLastRecordingError();
        text << "error: " << (error2.isEmpty() ? juce::String ("none") : error2) << "\n";
        auto audioClips = 0, files = 0, placed = 0;
        const auto latency = (double) engine.currentLatency().total();
        for (const auto& c : s.playlist)
        {
            audioClips += c.kind == ClipKind::audio ? 1 : 0;
            text << (c.kind == ClipKind::audio ? "audio" : "pattern") << " clip: track " << c.track << ", start " << (juce::int64) c.start << ", length " << (juce::int64) c.length << ", offset "
                 << (juce::int64) c.offset << " + " << juce::String (c.offsetFraction, 4) << (c.muted ? ", muted" : "") << ", "
                 << (c.kind == ClipKind::audio ? "channel " + juce::String (c.channel) : "pattern " + juce::String (c.pattern)) << ", fades " << (juce::int64) c.fadeIn << " " << (juce::int64) c.fadeOut << "\n";
        }
        for (std::size_t k = 0; k < s.channels.size(); ++k)
            if (s.channels[k].instrument == InstrumentKind::audioClip)
            {
                std::vector<std::vector<float>> file;
                double rate = 0.0;
                takes::readWav (s.channels[k].samplePath, file, &rate);
                text << "take file of channel " << (int) k << ", insert " << s.channels[k].mixerTrack << ": " << (file.empty() ? 0 : (int) file[0].size()) << " frames, clicks at";
                ++files;
                std::size_t click = 0;
                if (! file.empty())
                    for (std::size_t i = 0; i < file[0].size(); ++i)
                        if (std::abs (file[0][i]) > 0.01f)
                        {
                            text << " " << (int) i << ":" << juce::String (file[0][i], 2);
                            if (click < heard.size())
                            {
                                auto times = 0;
                                auto place = -1.0;
                                for (const auto& c : s.playlist)
                                    if (c.kind == ClipKind::audio && c.channel == (int) k)
                                    {
                                        const auto tick = (double) i * (double) bar / (double) barSamples - (double) c.offset - (double) c.offsetFraction;
                                        if (tick >= 0.0 && tick < (double) c.length)
                                            ++times, place = (double) c.start + tick;
                                    }
                                const auto want = heard[click++] - latency * (double) bar / (double) barSamples;
                                placed += times == 1 && std::abs (place - want) < 0.05 ? 1 : 0; // (a tick is 23 samples)
                            }
                        }
                text << "\n";
            }
        for (std::size_t p = 0; p < s.patterns.size(); ++p)
        {
            text << "pattern " << (int) p << ", length " << (juce::int64) s.patterns[p].lengthTicks << ":";
            for (const auto& n : s.patterns[p].notes)
                text << " " << n.key << "@" << (juce::int64) n.start << "+" << (juce::int64) n.length << (n.muted ? "m" : "");
            text << "\n";
        }
        // what a user needs of it, in this version alone: 7 bars in a loop of 2, taken in passes; off, straight on
        if (plan.moved > 0.0)
            text << "placed: " << placed << " of " << (int) heard.size() << " clicks once, where they were heard, in " << files << " files\n";
        const auto good = plan.moved > 0.0 ? wraps == (loopRecord ? plan.jumps : 0) && audioClips >= 1 && files == 1
                          : loopRecord ? wraps >= 2 && audioClips >= wraps : wraps == 0 && audioClips >= 1;
        allGood = allGood && good;
        text << (good ? "ok   " : "FAIL ") << (plan.moved > 0.0 ? "it jumps as often as the selection asks for" : loopRecord ? "it loops, each pass a take" : "it goes straight on") << ": " << wraps << " jumps, " << audioClips << " audio clips\n";
        engine.setInsertArmed (1, false);
        devices.closeAudioDevice();
    }
    layoutstyle::setCurrent (was);
    folder.deleteRecursively();
    text << "result=" << (allGood ? "OK" : "FAILED") << "\n";
    report.replaceWithText (text);
    return allGood;
}
