// Round 192e: recording in a loop with the time selection made BEFORE the recording (coordinator, 26 Dec 2026): it loops in
// every layout and the takes are those of 0.1.35.1. `--looptakes192etest <report>` records the same inputs in every case and
// writes down where the song was, and every clip, take file and note it left; tests/round/looptakes192e.sh compares the report
// with the base app's, line by line. The function uses only what 0.1.35.1 has, so the same file builds there.
// The table: when the selection is made, moved or taken away (before Record, between Record and Play, during the count-in, while
// recording) x Song / Pattern mode x Loop record x count-in x layout, and the Piano roll's selection alone (not in 0.1.35.1).
// The cases "moved" change the selection in the middle of the recording: the song's jumps, the files and the notes are those of
// 0.1.35.1 too; where the parts of an audio take lie is not (0.1.35.1 put every pass where the selection was last), so each click
// is looked for where the song was heard when it came in.
// Part of the app's class in Main.cpp.
struct LoopInput192e final : juce::AudioIODevice
{
    LoopInput192e() : juce::AudioIODevice ("192e loop", "192e loop") {}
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
struct LoopInputType192e final : juce::AudioIODeviceType
{
    LoopInputType192e() : juce::AudioIODeviceType ("192e loop") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool) const override { return juce::StringArray ("192e loop"); }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool) const override { return d != nullptr ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice (const juce::String&, const juce::String&) override { return new LoopInput192e; }
};

bool loopTakes192e (const juce::File& report)
{
    using namespace lynx;
    enum class Set { stopped, armed, playing, counting, recording }; // when the time selection is made: before Record, before Play, while it plays (Record comes after it)
    const char* setNames[] { "made before Record", "made with Record on, before Play", "made while it plays, before Record", "made during the count-in", "" };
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
        double moved = 0.0;                // bars into the recording (0: it stays, or changes before it: changeAt)
        int to = 0, toEnd = 0;             // the new one
        Set changeAt = Set::recording;     // armed, counting: the selection it starts with changes there
        bool changes = false;
        bool countIn = false, pattern = false; // a bar of count-in; Pattern mode (the loop region does nothing there)
        bool roll = false;                 // Pattern mode, the Piano roll's time selection (not in 0.1.35.1)
    };
    // how often a recording of so many bars jumps back with Loop record on (Song mode). (It runs on to the end of its last block: a
    // jump due exactly after 7 bars is made.)
    const auto jumpsOf = [] (const Plan& plan, double bars) {
        auto x = (double) plan.from, time = 0.0;
        auto a = plan.first, b = plan.last, count = 0;
        const auto change = plan.moved > 0.0 ? plan.moved : 100.0;
        if (plan.changes && plan.moved <= 0.0)
            a = plan.to, b = plan.toEnd;
        while (time < bars)
        {
            const auto loops = b > a, changed = time >= change;
            if (loops && x >= (double) b)
            {
                x = (double) a;
                ++count;
                continue;
            }
            auto step = bars - time;
            if (! changed)
                step = std::min (step, change - time);
            if (loops)
                step = std::min (step, (double) b - x);
            time += step, x += step;
            if (! changed && time >= change)
                a = plan.to, b = plan.toEnd;
        }
        return count;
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
            const auto add = [&, style = style, name = juce::String (styleName)] (const char* what, int first, int last, double moved, int to, int toEnd) {
                Plan plan { style, name + ", selection moved while recording: " + what, Set::stopped, 4, loopRecord, true, first, last, moved, to, toEnd };
                plan.changes = true;
                plans.push_back (plan);
                plan.name = name + ", after a count-in, selection moved while recording: " + what;
                plan.countIn = true;
                plans.push_back (plan);
            };
            add ("none, then behind the position", 0, 0, 1.25, 2, 4);
            add ("none, then ahead of it", 0, 0, 1.25, 6, 8);
            add ("on to the next two bars in the first pass", 4, 6, 1.25, 6, 8);
            add ("back two bars in the second pass", 4, 6, 2.75, 2, 4);
            add ("away in the second pass", 4, 6, 2.75, 0, 0);
        }
    // when the selection is made, moved or taken away before the first recorded sample, with and without a count-in, in both modes
    const auto place = [] (Set at) { return juce::String (at == Set::armed ? "between Record and Play" : "during the count-in"); };
    for (const auto& [style, styleName] : layouts)
        for (const auto pattern : { false, true })
            for (const auto countIn : { false, true })
                for (const auto loopRecord : { true, false })
                {
                    const auto add = [&, style = style] (const juce::String& what, Set when, int from, int first, int last, Set changeAt, int to, int toEnd) {
                        Plan plan { style, juce::String (styleName) + (pattern ? ", Pattern mode" : ", Song mode") + (countIn ? ", a bar of count-in" : "") + ", from bar " + juce::String (from + 1) + ": " + what,
                                    when, from, loopRecord, true, first, last, 0.0, to, toEnd };
                        plan.changeAt = changeAt;
                        plan.changes = changeAt != Set::recording;
                        plan.countIn = countIn;
                        plan.pattern = pattern;
                        plans.push_back (plan);
                    };
                    add ("no selection", Set::stopped, 4, 0, 0, Set::recording, 0, 0);
                    for (const auto when : { Set::stopped, Set::armed, Set::counting })
                        for (const auto from : { 4, 5, 3 })
                            if (countIn || when == Set::armed) // (the rest without a count-in: above)
                                if (when != Set::counting || countIn)
                                    add (juce::String ("selection of bars 5 to 6 ") + setNames[(int) when], when, from, 4, 6, Set::recording, 0, 0);
                    for (const auto at : { Set::armed, Set::counting })
                        if (at == Set::armed || countIn)
                        {
                            add ("selection of bars 5 to 6 moved on to bars 7 to 8 " + place (at), Set::stopped, 4, 4, 6, at, 6, 8);
                            add ("selection of bars 5 to 6 moved back to bars 3 to 4 " + place (at), Set::stopped, 4, 4, 6, at, 2, 4);
                            add ("selection of bars 5 to 6 taken away " + place (at), Set::stopped, 4, 4, 6, at, 0, 0);
                        }
                }
    // the same with the Piano roll's time selection, which plays in Pattern mode: every note lies where the pattern was heard
    for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple })
        for (const auto countIn : { false, true })
            for (const auto loopRecord : { true, false })
            {
                const auto add = [&] (const juce::String& what, Set when, int first, int last, Set changeAt, double moved, int to, int toEnd) {
                    Plan plan { style, juce::String (style == layoutstyle::Style::simple ? "Simple" : "Pattern") + ", the Piano roll's selection" + (countIn ? ", a bar of count-in" : "") + ": " + what,
                                when, 1, loopRecord, true, first, last, moved, to, toEnd };
                    plan.changeAt = changeAt;
                    plan.changes = changeAt != Set::recording || moved > 0.0;
                    plan.countIn = countIn;
                    plan.pattern = plan.roll = true;
                    plans.push_back (plan);
                };
                add ("none", Set::stopped, 0, 0, Set::recording, 0.0, 0, 0);
                for (const auto when : { Set::stopped, Set::armed, Set::counting })
                    if (when != Set::counting || countIn)
                        add (juce::String ("bars 2 to 3 ") + setNames[(int) when], when, 1, 3, Set::recording, 0.0, 0, 0);
                add ("bars 2 to 3 made while recording", Set::stopped, 0, 0, Set::recording, 1.25, 1, 3);
                for (const auto at : { Set::armed, Set::counting, Set::recording })
                    if (at != Set::counting || countIn)
                    {
                        const auto where = at == Set::recording ? juce::String ("while recording") : place (at);
                        const auto moved = at == Set::recording ? 2.75 : 0.0;
                        add ("bars 2 to 3 moved on to bars 3 to 4 " + where, Set::stopped, 1, 3, at, moved, 2, 4);
                        add ("bars 2 to 3 taken away " + where, Set::stopped, 1, 3, at, moved, 0, 0);
                    }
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
        song.mode = plan.pattern ? PlayMode::pattern : PlayMode::song;
        song.playlist.clear();
        song.patterns.resize (1);
        song.patterns[0].notes.clear();
        song.patterns[0].lengthTicks = plan.roll ? 4 * bar : 0;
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
        o.countInBars = plan.countIn ? 1 : 0;
        o.preRollBars = o.postRollBars = 0;
        o.punchLoopRegion = o.waitForInput = o.recordingMarkers = o.lastLoopPassPlays = o.compensateOutput = false;
        engine.setRecordOptions (o);
        auto& devices = engine.getDeviceManager();
        devices.addAudioDeviceType (std::make_unique<LoopInputType192e>());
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
        const auto rolls = [] (auto& e, std::int64_t a, std::int64_t b) { // the Piano roll's selection (not in 0.1.35.1)
            if constexpr (requires { e.patternRange(); })
            {
                e.setPatternRange (b > a ? decltype (e.patternRange()) { a, b } : decltype (e.patternRange()) {});
                return true;
            }
            else
                return false;
        };
        // where a note played now is heard in the pattern: with Loop record off the pattern plays once, on past its end, and a
        // selection made under way changes nothing (LiveInput::playedRange); else inside the selection's pass, or pass after pass
        const auto inPattern = [&] (auto& e) {
            const auto now = e.getTransport().positionTicks.load();
            if constexpr (requires { e.patternRange(); })
                return e.patternLinearOrigin() >= 0.0 ? now - e.patternLinearOrigin() : std::fmod (now, (double) e.patternPassTicks());
            else
                return now;
        };
        if (plan.roll && ! rolls (engine, 0, 0))
        {
            text << "not in this version\n";
            devices.closeAudioDevice();
            continue;
        }
        const auto selection = [&] (std::int64_t a, std::int64_t b) {
            if (plan.roll)
                rolls (engine, a, b);
            else
                engine.editSong ([&] (Song& s) { s.loopStart = a, s.loopEnd = b, s.loopOff = false; }, false);
        };
        const auto select = [&] { selection (plan.first * bar, plan.last * bar); };
        const auto change = [&] { selection (plan.to * bar, plan.toEnd * bar); };
        const auto at = [&] { return engine.getTransport().positionTicks.load(); };
        std::vector<float> in (512), silence (512), l (512), r (512);
        std::int64_t fed = 0;
        int notes = 0;
        auto takes = false;
        juce::StringArray jumps; // the position after every jump back, and the samples before it
        auto last = -1.0;
        std::vector<double> heard; // where the song was when each click came in
        std::vector<double> played; // ... and the pattern when each note was played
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
                const auto recording = takes && engine.getTransport().playing.load(); // (not the count-in)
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
                {
                    midi (juce::MidiMessage::noteOn (1, 40 + notes++, (juce::uint8) 100));
                    played.push_back (inPattern (engine));
                }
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
        if (plan.changes && plan.changeAt == Set::armed)
            change();
        settle(); // (the file is ready before Play)
        takes = true;
        if (plan.countIn)
        {
            engine.startPlayback();
            run (fed + barSamples / 2);
            const auto counts = engine.isCountingIn() && ! engine.getTransport().playing.load();
            if (when == Set::counting)
                select();
            if (plan.changes && plan.changeAt == Set::counting)
                change();
            for (int k = 0; k < 400 && ! engine.getTransport().playing.load(); ++k)
                run (fed + 512);
            if (! counts || ! engine.getTransport().playing.load())
            {
                text << "FAIL the count-in\n";
                allGood = false;
            }
        }
        else if (when != Set::playing)
            engine.play();
        const auto began = fed;
        // (after a count-in it began within the last block, on a bar: where the recording starts, or where the selection begins when it lies before that)
        const auto sinceStart = plan.countIn ? std::fmod (at(), (double) bar) * (double) barSamples / (double) bar : 0.0;
        // (an edit in the middle that has nothing to do with the selection: the song is published again)
        if (plan.moved > 0.0)
        {
            run (began + (std::int64_t) (plan.moved * (double) barSamples));
            change();
        }
        run (began + 3 * barSamples + 5000);
        engine.editSong ([] (Song& s) { s.channels[0].volume *= 0.5f; });
        run (began + 4 * barSamples + 7000);
        engine.editSong ([] (Song& s) { s.mixer[1].name = "Take"; });
        run (began + 7 * barSamples);
        const auto barsPlayed = ((double) (fed - began) + sinceStart) / (double) barSamples;
        takes = false;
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
        // what a user needs of it, in this version alone: it jumps as often as the selection asks for (off: never), the take is there
        const auto songMode = ! plan.pattern;
        if (plan.moved > 0.0 && songMode)
            text << "placed: " << placed << " of " << (int) heard.size() << " clicks once, where they were heard, in " << files << " files\n";
        const auto expected = loopRecord ? jumpsOf (plan, barsPlayed) : 0;
        auto good = audioClips >= 1 && files == 1 && (! songMode || wraps == expected);
        auto notesPlaced = 0;
        if (plan.roll && s.mode == PlayMode::pattern)
        {
            juce::StringArray wrong;
            for (int k = 0; k < notes; ++k)
            {
                auto times = 0;
                auto start = -1.0;
                for (const auto& n : s.patterns[0].notes)
                    if (n.key == 40 + k)
                        ++times, start = (double) n.start;
                if (times == 1 && std::abs (start - played[(std::size_t) k]) <= 2.5)
                    ++notesPlaced;
                else
                    wrong.add ("note " + juce::String (k + 1) + " x" + juce::String (times) + " at " + juce::String (start, 1) + ", heard at " + juce::String (played[(std::size_t) k], 1));
            }
            text << "notes: " << notesPlaced << " of " << notes << " once, where they were heard" << (wrong.isEmpty() ? juce::String() : " | " + wrong.joinIntoString ("; ").substring (0, 600)) << "\n";
            good = good && notes >= 27 && notesPlaced == notes;
        }
        else if (plan.roll)
            text << "the layout records in Song mode\n";
        allGood = allGood && good;
        text << (good ? "ok   " : "FAIL ") << wraps << " jumps" << (songMode ? " of " + juce::String (expected) : juce::String()) << ", " << audioClips << " audio clips\n";
        engine.setInsertArmed (1, false);
        devices.closeAudioDevice();
    }
    layoutstyle::setCurrent (was);
    folder.deleteRecursively();
    text << "result=" << (allGood ? "OK" : "FAILED") << "\n";
    report.replaceWithText (text);
    return allGood;
}

// What one device block says when the loop region (Song mode) or the Piano roll's time selection (Pattern mode) changes while it
// plays: `--told192etest <report>` writes down, block by block, the tick and the tempo a plugin is told, and compares them with
// the pattern's events (a Tempo lane, and an insert's volume heard on a steady input) and its note. All four are at one place.
// 0.1.35.1 has the loop region only. Pattern: one bar, 120 BPM and full level, from its last beat on 122 BPM and the insert's fader at a quarter of its 0 dB place.
bool told192e (const juce::File& report)
{
    using namespace lynx;
    constexpr std::int64_t bar = 4 * ppq, last = 3 * ppq, hit = ppq / 2;
    constexpr int block = 512;
    struct Case
    {
        const char* name;
        bool song;
        int from, to;       // the region or selection playback starts with, in bars (0 0: none)
        int newFrom, newTo; // ... and the new one
        double at;          // changed in the block that reaches this place (bars; every pass of a pattern counted)
    };
    const Case cases[] {
        { "Song mode, loop region of bars 2 to 5, then of bar 2 alone", true, 1, 5, 1, 2, 3.9 },
        { "Song mode, loop region of bars 2 to 5, then none", true, 1, 5, 0, 0, 3.9 },
        { "Song mode, no loop region, then bars 1 to 3", true, 0, 0, 0, 3, 3.9 },
        { "Pattern mode, time selection of four bars, then none", false, 0, 4, 0, 0, 3.9 },
        { "Pattern mode, time selection of four bars, then of three", false, 0, 4, 0, 3, 3.9 },
        { "Pattern mode, no time selection, then one of four bars", false, 0, 0, 0, 4, 2.9 },
        { "Pattern mode, time selection of four bars that stays", false, 0, 4, 0, 4, 3.9 },
    };
    juce::String text;
    auto allGood = true;
    const auto selects = [] (auto& engine, std::int64_t from, std::int64_t to) {
        if constexpr (requires { engine.patternRange(); })
        {
            engine.setPatternRange (to > from ? decltype (engine.patternRange()) { from, to } : decltype (engine.patternRange()) {});
            return true;
        }
        else
            return false;
    };
    for (const auto& c : cases)
        for (const auto ahead : { false, true })
        {
            AudioEngine engine (true, 0, false, true);
            engine.setRenderAheadAlways (ahead);
            auto song = Song::makeDefault();
            song.bpm = 120.0;
            song.mode = c.song ? PlayMode::song : PlayMode::pattern;
            song.channels.resize (1);
            song.channels[0].instrument = InstrumentKind::kick;
            song.channels[0].mixerTrack = 2;
            song.patterns.resize (1);
            auto& p = song.patterns[0];
            p.lengthTicks = bar;
            p.notes.clear();
            Note n;
            n.start = hit;
            n.length = 120;
            n.key = 60;
            p.notes.push_back (n);
            PatternEvents tempo, level;
            tempo.target.kind = AutomationTargetKind::tempo;
            tempo.events = { { 0, valueFromTempo (120.0) }, { last, valueFromTempo (122.0) } };
            level.target.kind = AutomationTargetKind::mixerVolume;
            level.target.index = 1;
            level.events = { { 0, unityFader }, { last, unityFader * 0.25f } };
            p.events.clear();
            p.events.push_back (tempo);
            p.events.push_back (level);
            song.playlist.clear();
            Clip clip; // (the pattern over and over)
            clip.length = 12 * bar;
            song.playlist.push_back (clip);
            if (song.mixer.size() < 3)
                song.mixer.resize (3);
            song.mixer[1].monitor = InputMonitor::on;
            song.mixer[1].recordSource = RecordSource::externalInput;
            song.mixer[1].pan = -1.0f; // the input left, the note right
            song.mixer[2].pan = 1.0f;
            song.loopStart = c.song ? c.from * bar : 0;
            song.loopEnd = c.song ? c.to * bar : 0;
            engine.setSong (song);
            text << "== " << c.name << (ahead ? ", rendered ahead" : "") << "\n";
            if (! c.song && ! selects (engine, c.from * bar, c.to * bar))
            {
                text << "not in this version\n";
                continue;
            }
            auto& devices = engine.getDeviceManager();
            devices.addAudioDeviceType (std::make_unique<LoopInputType192e>());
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
                text << "FAIL no device: " << error << "\n";
                allGood = false;
                continue;
            }
            engine.deviceCallback().audioDeviceAboutToStart (device);
            engine.setInsertInput (1, 0, false);
            Xm190Kit::settle (30);

            struct Row
            {
                double before, tick, bpm;
                float level;
                int onset;           // the first sample of the note in this block (-1: none)
                std::int64_t period; // the ticks after which the pattern starts over
            };
            std::vector<Row> rows;
            std::vector<float> in ((std::size_t) block), silence ((std::size_t) block), l ((std::size_t) block), r ((std::size_t) block);
            std::int64_t fed = 0;
            auto quiet = 1 << 20;
            auto period = c.song || c.to == 0 ? bar : c.to * bar;
            const auto position = [&] { return engine.getTransport().positionTicks.load(); };
            const auto one = [&] {
                for (int i = 0; i < block; ++i)
                    in[(std::size_t) i] = ((fed + i) / 32) % 2 == 0 ? 0.25f : -0.25f;
                fed += block;
                const auto before = position();
                juce::AudioIODeviceCallbackContext context;
                const float* ins[] = { in.data(), silence.data() };
                float* outs[] = { l.data(), r.data() };
                engine.deviceCallback().audioDeviceIOCallbackWithContext (ins, 2, outs, 2, block, context);
                Row row { before, hostTimeline().tick.load(), hostTimeline().bpm.load(), 0.0f, -1, period };
                for (int i = block - 128; i < block; ++i)
                    row.level = juce::jmax (row.level, std::abs (l[(std::size_t) i]));
                for (int i = 0; i < block; ++i)
                    if (std::abs (r[(std::size_t) i]) < 1.0e-3f)
                        ++quiet;
                    else
                    {
                        if (quiet > 11025 && row.onset < 0)
                            row.onset = i;
                        quiet = 0;
                    }
                rows.push_back (row);
                if (rows.size() % 8 == 0)
                {
                    engine.timerCallbackForTests();
                    engine.dispatchPendingMessages();
                }
                if (ahead)
                    juce::Thread::sleep (1); // (the part rendered ahead has time to run)
            };
            for (int k = 0; k < 20; ++k)
                one();
            rows.clear();
            engine.play();
            const auto perBlock = (double) block * 122.0 * ppq / (60.0 * 44100.0);
            for (int k = 0; k < 4000 && ! (position() <= c.at * bar && position() + perBlock > c.at * bar); ++k)
                one();
            const auto changed = rows.size();
            const auto moves = c.song ? c.from != c.newFrom || c.to != c.newTo : c.to != c.newTo;
            if (c.song && moves)
                engine.editSong ([&] (Song& s) { s.loopStart = c.newFrom * bar, s.loopEnd = c.newTo * bar; }, false);
            else if (moves)
                selects (engine, c.newFrom * bar, c.newTo * bar);
            if (! c.song)
                period = c.newTo == 0 ? bar : c.newTo * bar;
            for (int k = 0; k < 900; ++k)
                one();
            engine.stop();

            // the tempo and the level belong to the tick that was told, the note sounds at its own
            constexpr auto soft = 0.082f; // FL's fader curve, (11^v - 1) / 10 with v = 1 at 0 dB, at v = 0.25 (a number on purpose: no fault of faderGain passes)
            auto full = 0.0f;
            for (const auto& row : rows)
                full = juce::jmax (full, row.level);
            const auto local = [] (const Row& row) { return std::fmod (row.tick, (double) row.period); };
            const auto late = [&] (const Row& row) { return local (row) >= (double) last; };
            int tempoWrong = 0, levelWrong = 0, noteWrong = 0, notes = 0, due = 0;
            juce::StringArray firsts;
            for (std::size_t k = 1; k < rows.size(); ++k)
            {
                const auto& row = rows[k];
                const auto at = local (row);
                // (the block that crosses the last beat holds both)
                const auto crosses = std::abs (at - (double) last) < 1.1 * perBlock || (double) row.period - at < 1.1 * perBlock;
                if (! crosses && std::abs (row.bpm - (late (row) ? 122.0 : 120.0)) > 0.05)
                {
                    if (tempoWrong++ < 3)
                        firsts.add ("block " + juce::String ((int) (k - changed)) + ": told tick " + juce::String (row.tick, 1) + " and " + juce::String (row.bpm, 2) + " BPM");
                }
                auto steady = k >= 12;
                for (std::size_t j = 0; steady && j < 12; ++j) // (the volume glides, and so does a jump)
                    steady = late (rows[k - j]) == late (row);
                if (steady && ! crosses && std::abs (row.level / juce::jmax (1.0e-6f, full) - (late (row) ? soft : 1.0f)) > 0.01f)
                    ++levelWrong;
                if (at <= (double) hit && at + perBlock * 0.9 > (double) hit)
                    ++due;
                if (row.onset >= 0)
                {
                    ++notes;
                    const auto tick = at + (double) row.onset * row.bpm * ppq / (60.0 * 44100.0);
                    if (std::abs (tick - (double) hit) > 0.25 * (double) ppq) // (the kick's first milliseconds, and the device's latency)
                    {
                        ++noteWrong;
                        firsts.add ("block " + juce::String ((int) (k - changed)) + ": a note at tick " + juce::String (tick, 1));
                    }
                }
            }
            for (std::size_t k = changed - 2; k < juce::jmin (rows.size(), changed + 4); ++k)
                text << "block " << ((int) k - (int) changed) << ": position before it " << juce::String (rows[k].before, 1) << ", told tick " << juce::String (rows[k].tick, 1) << ", " << juce::String (rows[k].bpm, 2)
                     << " BPM (the pattern's there: " << (late (rows[k]) ? "122" : "120") << "), level " << juce::String (rows[k].level / juce::jmax (1.0e-6f, full), 2) << "\n";
            const auto good = tempoWrong == 0 && levelWrong == 0 && noteWrong == 0 && notes >= 2 && notes >= due - 1 && full > 0.01f;
            allGood = allGood && good;
            text << (good ? "ok   " : "FAIL ") << "of " << (int) rows.size() << " blocks: tempo wrong in " << tempoWrong << ", level in " << levelWrong << ", notes " << notes << " of " << due << ", " << noteWrong
                 << " at another place" << (firsts.isEmpty() ? juce::String() : " | " + firsts.joinIntoString ("; ")) << "\n";
            devices.closeAudioDevice();
        }
    text << "result=" << (allGood ? "OK" : "FAILED") << "\n";
    report.replaceWithText (text);
    return allGood;
}
