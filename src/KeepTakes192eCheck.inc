// Round 192e: a recording that ends with nothing on the Playlist. `--keeptakes192etest <report> [pictures]` records a click track in
// every way that ended so (a loop region ahead that playback never reached, Stop in the pre-roll, a jump out of the pre-roll,
// recording markers, ...) and looks at the disk: up to 0.1.35.1 the file was deleted, sound and all. It has to be there, offered
// (AudioEngine::takeKeptTakes) and placed where it was recorded in one undo step; only Cancel recording deletes it. Then the message
// itself: it stays until it is answered or closed, and there is one for all of them.
// The engine's part uses only what 0.1.35.1 has, or asks for it. Part of the app's class in Main.cpp, after LoopTakes192eCheck.inc.
template <class Engine>
static bool offeredTakes192e (Engine& e, std::vector<lynx::takes::Journal>& out)
{
    if constexpr (requires { e.takeKeptTakes(); })
    {
        for (auto& j : e.takeKeptTakes())
            out.push_back (j);
        return true;
    }
    else
        return false;
}

// Why it is not on the Playlist (takes::Unplaced), -1: not in this version
template <class Journal>
static int whyKept192e (const Journal& j)
{
    if constexpr (requires { j.unplaced; })
        return (int) j.unplaced;
    else
        return -1;
}
template <class Journal>
static void setWhy192e (Journal& j, int why)
{
    if constexpr (requires { j.unplaced; })
        j.unplaced = static_cast<decltype (j.unplaced)> (why);
}

// The message, as the window shows it. `window`: a template, as 0.1.35.1 has none
template <class Window, class Engine>
static bool keptMessage192e (Window& ui, Engine& engine, juce::String& text, const juce::File& folder, const juce::String& shots)
{
    using namespace lynx;
    if constexpr (! requires (std::vector<takes::Journal> j) { ui.offerKeptTakes (j); })
    {
        juce::ignoreUnused (ui, engine, folder, shots);
        text << "the message: not in this version\n";
        return true;
    }
    else
    {
        Xm190Kit kit { text, shots };
        const auto language = i18n::current();
        const auto wasStyle = layoutstyle::current();
        const auto takeOf = [&] (const juce::String& name, double tick) {
            const auto file = folder.getChildFile (name);
            folder.createDirectory();
            juce::WavAudioFormat format;
            if (auto out = file.createOutputStream())
                if (std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (out.get(), 44100.0, 1, 24, {}, 0)); writer != nullptr)
                {
                    out.release();
                    juce::AudioBuffer<float> audio (1, 44100);
                    for (int i = 0; i < 44100; ++i)
                        audio.setSample (0, i, 0.3f * std::sin ((float) i * 0.06f));
                    writer->writeFromAudioSampleBuffer (audio, 0, 44100);
                }
            engine.addSessionRecordingForTests (file);
            takes::Journal j;
            j.wav = file.getFullPathName().toStdString();
            j.firstTick = tick;
            j.ticksPerSample = 2.0 * (double) ppq / 44100.0;
            j.sampleRate = 44100.0;
            setWhy192e (j, 1); // (stopped before the part set for recording)
            return j;
        };
        const auto card = [] (int i = 0) { return ui::shownNotice (i); };
        const auto button = [&] (const char* id) -> juce::Button* {
            if (auto* c = card())
                for (auto* child : c->getChildren())
                    if (child->getComponentID() == id && child->isVisible())
                        return dynamic_cast<juce::Button*> (child);
            return nullptr;
        };
        const auto clips = [&engine] {
            auto n = 0;
            for (const auto& c : engine.getSong().playlist)
                n += c.kind == ClipKind::audio ? 1 : 0;
            return n;
        };
        const auto press = [&] (const char* id) {
            if (auto* b = button (id))
                b->triggerClick();
            Xm190Kit::settle (80);
        };
        // (every word of every button whole, inside the card)
        const auto fits = [&] {
            auto good = card() != nullptr;
            juce::Array<juce::Rectangle<int>> areas;
            for (const auto* id : { "notice.action", "notice.second", "notice.help" })
                if (auto* b = dynamic_cast<juce::TextButton*> (button (id)))
                {
                    good = good && card()->getLocalBounds().contains (b->getBounds())
                           && juce::GlyphArrangement::getStringWidth (b->getLookAndFeel().getTextButtonFont (*b, b->getHeight()), b->getButtonText()) + 8.0f <= (float) b->getWidth();
                    for (const auto& a : areas)
                        good = good && ! a.intersects (b->getBounds());
                    areas.add (b->getBounds());
                }
            return good;
        };
        ui.setSize (1400, 850);
        ui.setVisible (true);
        ui::addNoticeHost (&ui);
        ui::clearNotices();
        const auto one = takeOf ("Vocals_Take1.wav", 0.0), two = takeOf ("Vocals_Take2.wav", 8.0 * (double) ppq), three = takeOf ("Guitar_Take1.wav", 16.0 * (double) ppq),
                   four = takeOf ("Guitar_Take2.wav", 24.0 * (double) ppq);

        ui.offerKeptTakes ({ one });
        Xm190Kit::settle (60);
        kit.check ("message: one recording, one card", ui::shownNoticeCount() == 1 && fits());
        kit.snap (ui, {}, "kept-one");
        // it stays when the others go: three more, and as many again
        for (int i = 0; i < 6; ++i)
            ui::notify ({ ui::Notice::Kind::info, "Notice " + juce::String (i), {}, {}, {}, 1, {} });
        Xm190Kit::settle (300);
        kit.check ("message: it is still there when others came and went", ui::shownNoticeCount() == 1 && button ("notice.second") != nullptr, juce::String (ui::shownNoticeCount()));
        ui.offerKeptTakes ({ two });
        ui.offerKeptTakes ({ three, four });
        Xm190Kit::settle (60);
        kit.check ("message: four recordings, still one card", ui::shownNoticeCount() == 1 && fits(), juce::String (ui::shownNoticeCount()));
        kit.snap (ui, {}, "kept-four");
        const auto before = clips();
        press ("notice.action");
        kit.check ("message: Put them on the Playlist places all four", clips() == before + 4 && ui::shownNoticeCount() == 0, juce::String (clips() - before));
        engine.undo();
        Xm190Kit::settle (40);
        auto there = true;
        for (const auto& j : { one, two, three, four })
            there = there && juce::File (utf8text::toJuce (j.wav)).existsAsFile();
        kit.check ("message: one Undo takes them off, the files stay", clips() == before && there, juce::String (clips() - before));

        ui.offerKeptTakes ({ one });
        Xm190Kit::settle (40);
        press ("notice.close");
        kit.check ("message: closed", ui::shownNoticeCount() == 0 && clips() == before);
        ui.offerKeptTakes ({ two });
        Xm190Kit::settle (40);
        press ("notice.action");
        kit.check ("message: one that was closed is not offered again with the next", clips() == before + 1, juce::String (clips() - before));

        ui.offerKeptTakes ({ one });
        Xm190Kit::settle (40);
        engine.setSong (Song::makeDefault());
        engine.sendChangeMessage();
        Xm190Kit::settle (80);
        kit.check ("message: another project is opened, it goes", ui::shownNoticeCount() == 0, juce::String (ui::shownNoticeCount()));

        juce::StringArray cut, wrapped, high;
        const auto linesOf = [] (const juce::String& what, const juce::Font& font) {
            juce::GlyphArrangement glyphs;
            glyphs.addJustifiedText (font, what, 0.0f, 0.0f, 320.0f, juce::Justification::topLeft); // (the card's text width)
            auto lines = 0;
            auto last = -1000.0f; // (the first line's baseline is 0)
            for (int i = 0; i < glyphs.getNumGlyphs(); ++i)
                if (const auto y = glyphs.getGlyph (i).getBaselineY(); y > last + 1.0f)
                    ++lines, last = y;
            return lines;
        };
        for (const auto* id : { "de", "en", "es", "fr", "id", "it", "ja", "ko", "nl", "pl", "pt-BR", "ru", "tr", "zh-Hans", "zh-Hant" })
        {
            i18n::apply (id);
            for (const auto many : { false, true })
            {
                ui.offerKeptTakes (many ? std::vector<takes::Journal> { one, two, three, four } : std::vector<takes::Journal> { one });
                Xm190Kit::settle (40);
                if (! fits())
                    cut.add (juce::String (id) + (many ? " several" : " one"));
                if (! many)
                {
                    for (const auto n : { 2, 4, 12 }) // (the count never on a line of its own)
                        if (linesOf (tr ("Recordings kept, but not on the Playlist: {0}", { juce::String (n) }), theme::font (theme::type::body, true)) != 1)
                            wrapped.add (juce::String (id) + " " + juce::String (n));
                    for (const auto* why : { "Recording stopped before playback reached the part set for it: {0}", "Recording started after the part set for it: {0}",
                                             "Playback didn't pass through the part set for recording: {0}", "Too short to line up with the song: {0}" })
                        if (linesOf (tr (why, { "Vocals_Take1.wav" }), theme::font (theme::type::small)) > 3)
                            high.add (juce::String (id) + ": " + why);
                }
                if (juce::String (id) == "fr" || juce::String (id) == "ru")
                    kit.snap (ui, {}, juce::String ("kept-") + id + (many ? "-four" : "-one"));
                press ("notice.close");
            }
        }
        i18n::apply (language);
        kit.check ("message: whole in every language", cut.isEmpty(), cut.joinIntoString (", "));
        kit.check ("message: the count stands on the title's one line, 2, 4 and 12, in every language", wrapped.isEmpty(), wrapped.joinIntoString (", "));
        kit.check ("message: the reason has room in every language", high.isEmpty(), high.joinIntoString (", "));
        ui::clearNotices();
        ui::postNotice ({}, 0);
        ui::removeNoticeHost (&ui);
        layoutstyle::setCurrent (wasStyle);
        return kit.result == "OK";
    }
}

bool keepTakes192e (const juce::File& report, const juce::String& shots)
{
    using namespace lynx;
    constexpr std::int64_t bar = 4 * ppq, barSamples = 88200, beatSamples = barSamples / 4; // (120 BPM)
    enum class Want { clip, offer, gone }; // a clip where it was played; the file and the offer; nothing (Cancel recording)
    struct Plan
    {
        const char* name;
        Want want;
        double from, bars;                 // where the recording starts and how long it is
        int loopStart = 0, loopEnd = 0;    // bars
        bool punch = false, punchIn = true;
        int preRoll = 0;                   // bars
        double jumpAfter = 0.0, jumpTo = 0.0;
        int markersFrom = 0, markersTo = 0;
        bool markersLate = false;          // put there in the middle of the recording
        bool pattern = false;              // recorded in Pattern mode, Song mode before Stop
        bool cancel = false, deviceStops = false, silent = false, lateInput = false;
        int why = 0;                       // (takes::Unplaced)
    };
    std::vector<Plan> plans;
    const auto add = [&] (const char* name, Want want, double from, double bars) -> Plan& { plans.push_back ({ name, want, from, bars }); return plans.back(); };
    {
        auto& p = add ("a loop region ahead, stopped before it", Want::clip, 0, 3);
        p.loopStart = 4, p.loopEnd = 6;
    }
    {
        auto& p = add ("a loop region ahead, the device stops before it", Want::clip, 0, 2);
        p.loopStart = 4, p.loopEnd = 6, p.deviceStops = true;
    }
    {
        auto& p = add ("a loop region ahead, only silence came in", Want::clip, 0, 2);
        p.loopStart = 4, p.loopEnd = 6, p.silent = true;
    }
    {
        auto& p = add ("a loop region ahead, recorded in Pattern mode, stopped in Song mode", Want::clip, 0, 2);
        p.loopStart = 4, p.loopEnd = 6, p.pattern = true;
    }
    {
        auto& p = add ("punch in and out with a pre-roll, stopped in the pre-roll", Want::offer, 0, 1.5);
        p.loopStart = 4, p.loopEnd = 6, p.punch = true, p.preRoll = 2, p.why = 1;
    }
    {
        auto& p = add ("a pre-roll without punch, stopped in the pre-roll", Want::offer, 4, 1);
        p.preRoll = 2, p.why = 1;
    }
    {
        auto& p = add ("a pre-roll without punch, the device stops in the pre-roll", Want::offer, 4, 1);
        p.preRoll = 2, p.why = 1, p.deviceStops = true;
    }
    {
        auto& p = add ("punch in and out, a jump from the pre-roll to the punch-in", Want::clip, 0, 2.5);
        p.loopStart = 4, p.loopEnd = 6, p.punch = true, p.preRoll = 4, p.jumpAfter = 0.5, p.jumpTo = 4;
    }
    {
        auto& p = add ("a pre-roll without punch, a jump to where it ends", Want::clip, 4, 2.5);
        p.preRoll = 4, p.jumpAfter = 0.5, p.jumpTo = 4;
    }
    {
        auto& p = add ("punch in and out, a jump back to the punch-in: both passes", Want::clip, 0, 5);
        p.loopStart = 4, p.loopEnd = 6, p.punch = true, p.preRoll = 1, p.jumpAfter = 2.0, p.jumpTo = 4;
    }
    {
        auto& p = add ("punch out alone, started behind it", Want::offer, 7, 1);
        p.loopStart = 4, p.loopEnd = 6, p.punch = true, p.punchIn = false, p.why = 2;
    }
    {
        auto& p = add ("recording markers put behind it while it records", Want::offer, 0, 3);
        p.markersFrom = 8, p.markersTo = 12, p.markersLate = true, p.why = 1;
    }
    {
        auto& p = add ("recording markers that lie elsewhere", Want::offer, 0, 2);
        p.markersFrom = 8, p.markersTo = 12, p.why = 1;
    }
    {
        auto& p = add ("recording markers left behind", Want::offer, 5, 2);
        p.markersFrom = 1, p.markersTo = 3, p.why = 2;
    }
    {
        auto& p = add ("at the song's start, shorter than the latency", Want::offer, 0, 0.02);
        p.lateInput = true, p.why = 4;
    }
    add ("Cancel recording", Want::gone, 0, 2).cancel = true;

    juce::String text;
    auto allGood = true;
    const auto was = layoutstyle::current();
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-192e-keep", {});
    for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple, layoutstyle::Style::clipLaunch })
        for (const auto loopRecord : { true, false })
            for (const auto& plan : plans)
            {
                if (! loopRecord && (plan.loopEnd == 0 || plan.punch))
                    continue; // (the switch means something with a loop region alone)
                layoutstyle::setCurrent (style);
                const auto name = juce::String (style == layoutstyle::Style::pattern ? "Pattern" : style == layoutstyle::Style::simple ? "Simple" : "Clip-launch") + (loopRecord ? "" : ", Loop record off") + ": " + plan.name;
                AudioEngine engine (true, 0, false, true);
                auto song = Song::makeDefault();
                song.bpm = 120.0;
                song.mode = plan.pattern ? PlayMode::pattern : PlayMode::song;
                song.playlist.clear();
                song.patterns.resize (1);
                song.patterns[0].notes.clear();
                song.patterns[0].lengthTicks = 4 * bar;
                if (song.mixer.size() < 2)
                    song.mixer.resize (2);
                song.mixer[1].monitor = InputMonitor::off;
                song.mixer[1].recordSource = RecordSource::externalInput;
                Clip far;
                far.start = 15 * bar;
                far.length = bar;
                far.track = 20;
                song.playlist.push_back (far);
                song.loopStart = plan.loopStart * bar;
                song.loopEnd = plan.loopEnd * bar;
                const auto markersOf = [&plan] (Song& s) {
                    Marker in, out;
                    in.tick = plan.markersFrom * bar, in.action = Marker::punchIn;
                    out.tick = plan.markersTo * bar, out.action = Marker::punchOut;
                    s.markers().push_back (in);
                    s.markers().push_back (out);
                };
                if (plan.markersTo > 0 && ! plan.markersLate)
                    markersOf (song);
                engine.setSong (song);
                const auto takesFolder = folder.getNonexistentChildFile ("case", {});
                engine.setRecordingTarget (takesFolder, "take");
                auto o = engine.getRecordOptions();
                o.loopRecord = loopRecord;
                o.recordNotes = o.recordAudio = true;
                o.askWhatToRecord = false;
                o.mode = RecordMode::overdub;
                o.quantise = 0;
                o.countInBars = o.postRollBars = 0;
                o.preRollBars = plan.preRoll;
                o.punchLoopRegion = plan.punch;
                o.punchIn = plan.punchIn, o.punchOut = true;
                o.recordingMarkers = plan.markersTo > 0;
                o.waitForInput = o.lastLoopPassPlays = o.compensateOutput = false;
                engine.setRecordOptions (o);
                const auto recordingWas = engine.getRecordingSettings();
                auto recording = recordingWas;
                recording.manualOffset = plan.lateInput ? 4000 : 0;
                engine.setRecordingSettings (recording);
                auto& devices = engine.getDeviceManager();
                devices.addAudioDeviceType (std::make_unique<LoopInputType192e>());
                devices.setCurrentAudioDeviceType ("192e loop", false);
                auto setup = devices.getAudioDeviceSetup();
                setup.outputDeviceName = setup.inputDeviceName = "192e loop";
                setup.useDefaultInputChannels = setup.useDefaultOutputChannels = false;
                setup.inputChannels.setRange (0, 2, true);
                setup.outputChannels.setRange (0, 2, true);
                devices.setAudioDeviceSetup (setup, false);
                auto* device = devices.getCurrentAudioDevice();
                if (device == nullptr)
                {
                    text << "FAIL " << name << ": no device\n";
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
                const auto at = [&] { return engine.getTransport().positionTicks.load(); };
                std::vector<float> in (512), silence (512), l (512), r (512);
                std::int64_t fed = 0;
                auto takes = false;
                int notes = 0;
                std::vector<double> heard, played; // where the song was at each click, and at each note
                const auto run = [&] (std::int64_t until) {
                    juce::AudioIODeviceCallbackContext context;
                    const float* ins[] = { in.data(), silence.data() };
                    float* outs[] = { l.data(), r.data() };
                    for (int k = 1; fed < until; ++k)
                    {
                        std::fill (in.begin(), in.end(), 0.0f);
                        for (std::int64_t i = 0; i < 512 && ! plan.silent; ++i)
                            if ((fed + i) % beatSamples == beatSamples / 2)
                                in[(std::size_t) i] = 0.5f;
                        engine.deviceCallback().audioDeviceIOCallbackWithContext (ins, 2, outs, 2, 512, context);
                        const auto before = fed;
                        fed += 512;
                        const auto on = takes && engine.getTransport().playing.load();
                        for (std::int64_t i = 0; i < 512 && on; ++i)
                            if (in[(std::size_t) i] > 0.0f)
                                heard.push_back (at() - (double) (512 - i) * (double) bar / (double) barSamples);
                        const auto midi = [&] (juce::MidiMessage m) {
                            const auto clock = engine.liveClock();
                            m.setTimeStamp ((clock.timeMs + (at() - clock.tick) / std::max (1.0e-6, clock.ticksPerMs)) / 1000.0);
                            engine.injectMidiInput (m);
                        };
                        if (on && before % beatSamples < beatSamples / 2 && fed % beatSamples >= beatSamples / 2)
                        {
                            midi (juce::MidiMessage::noteOn (1, 40 + notes++, (juce::uint8) 100));
                            played.push_back (at());
                        }
                        else if (on && notes > 0 && before % beatSamples < beatSamples * 3 / 4 && fed % beatSamples >= beatSamples * 3 / 4)
                            midi (juce::MidiMessage::noteOff (1, 39 + notes));
                        if (k % 8 == 0)
                        {
                            engine.timerCallbackForTests();
                            engine.dispatchPendingMessages();
                        }
                    }
                };
                engine.seek (plan.from * (double) bar);
                run (512);
                engine.setRecording (true);
                settle(); // (the file is ready before Play)
                // (a click came in later than it was played by the delay the device reports: the take is placed that much earlier)
                const auto delay = (double) engine.currentLatency().total() * (double) bar / (double) barSamples;
                fed = 0; // (the clicks are counted from here)
                takes = true;
                engine.startPlayback();
                if (plan.jumpAfter > 0.0)
                {
                    run ((std::int64_t) (plan.jumpAfter * (double) barSamples));
                    engine.seek (plan.jumpTo * (double) bar);
                }
                else if (plan.markersLate)
                {
                    run (barSamples);
                    engine.editSong (markersOf);
                }
                run ((std::int64_t) (plan.bars * (double) barSamples));
                takes = false;
                if (plan.pattern)
                    engine.editSong ([] (Song& s) { s.mode = PlayMode::song; }, false);
                if (plan.deviceStops)
                    engine.deviceCallback().audioDeviceStopped();
                if (plan.cancel)
                    engine.cancelRecording();
                engine.stop();
                if (! plan.deviceStops)
                    run (fed + 512);
                settle();
                engine.setRecording (false);
                settle();

                // what is left: files with sound, clips that play one, what is offered
                const auto wavs = [&takesFolder] {
                    juce::Array<juce::File> out;
                    for (const auto& f : takesFolder.findChildFiles (juce::File::findFiles, false, "*.wav"))
                        if (std::vector<std::vector<float>> audio; takes::readWav (f.getFullPathName().toStdString(), audio) && ! audio.empty() && ! audio[0].empty())
                            out.add (f);
                    return out;
                };
                const auto framesOf = [] (const juce::File& f) {
                    std::vector<std::vector<float>> audio;
                    return takes::readWav (f.getFullPathName().toStdString(), audio) && ! audio.empty() ? (std::int64_t) audio[0].size() : (std::int64_t) 0;
                };
                const auto clips = [&engine] {
                    auto n = 0;
                    for (const auto& c : engine.getSong().playlist)
                        n += c.kind == ClipKind::audio ? 1 : 0;
                    return n;
                };
                // (each click of the file once on the Playlist, where the song was when it came in)
                const auto clicksPlaced = [&] (const juce::File& f) {
                    std::vector<std::vector<float>> audio;
                    takes::readWav (f.getFullPathName().toStdString(), audio);
                    auto good = 0;
                    std::size_t click = 0;
                    const auto& s = engine.getSong();
                    for (std::size_t i = 0; ! audio.empty() && i < audio[0].size(); ++i)
                        if (std::abs (audio[0][i]) > 0.1f && click < heard.size())
                        {
                            auto times = 0;
                            auto place = -1.0;
                            for (const auto& c : s.playlist)
                                if (c.kind == ClipKind::audio && c.channel < (int) s.channels.size() && s.channels[(std::size_t) c.channel].samplePath == f.getFullPathName().toStdString())
                                    if (const auto tick = (double) i * (double) bar / (double) barSamples - (double) c.offset - (double) c.offsetFraction; tick >= 0.0 && tick < (double) c.length)
                                        ++times, place = (double) c.start + tick;
                            good += times == 1 && std::abs (place - (heard[click] - delay)) < 0.05 ? 1 : 0;
                            ++click;
                        }
                    return good;
                };
                std::vector<takes::Journal> offered;
                const auto asks = offeredTakes192e (engine, offered);
                const auto files = wavs();
                const auto placedAlready = clips();
                const auto sound = files.isEmpty() ? (std::int64_t) 0 : framesOf (files[0]);
                juce::String told = juce::String (files.size()) + " files, " + juce::String ((double) sound / (double) barSamples, 3) + " bars, " + juce::String (placedAlready) + " clips, " + juce::String ((int) offered.size()) + " offered";
                auto good = true;
                if (plan.want == Want::gone)
                    good = files.isEmpty() && placedAlready == 0 && offered.empty();
                else
                {
                    good = files.size() == 1 && sound > 0 && (plan.want == Want::clip ? placedAlready > 0 && offered.empty() : placedAlready == 0 && offered.size() == 1);
                    const auto unusedAsked = std::find (engine.getSessionRecordings().begin(), engine.getSessionRecordings().end(), files.isEmpty() ? juce::File() : files[0]) != engine.getSessionRecordings().end();
                    good = good && unusedAsked; // (closing the project offers to delete it, as every file it doesn't use)
                    if (good && plan.want == Want::offer)
                    {
                        const auto why = whyKept192e (offered[0]);
                        told << "; reason " << why << " (" << plan.why << ")";
                        const auto whyRight = why == plan.why;
                        const auto placed = engine.placeRecoveredTakes (offered);
                        settle();
                        const auto count = clips(), clicks = clicksPlaced (files[0]);
                        const auto jumped = plan.jumpAfter > 0.0;
                        told << "; placed " << placed << ", " << count << " clips, " << clicks << " of " << (int) heard.size() << " clicks where they were heard";
                        good = placed == 1 && count == 1 && (jumped || plan.lateInput || clicks == (int) heard.size());
                        engine.undo();
                        settle();
                        told << "; after one Undo " << clips() << " clips, the file " << (framesOf (files[0]) == sound ? "is there" : "is GONE");
                        good = good && clips() == 0 && framesOf (files[0]) == sound && whyRight;
                    }
                    else if (good)
                    {
                        const auto clicks = clicksPlaced (files[0]);
                        const auto due = (int) std::count_if (heard.begin(), heard.end(), [&plan] (double t) { return plan.jumpAfter <= 0.0 || t >= plan.jumpTo * (double) bar; });
                        told << "; " << clicks << " of " << due << " clicks where they were heard";
                        good = clicks == due;
                    }
                }
                if (! asks)
                    told << "; nothing is offered in this version";
                // the notes of the same recording: once each, where they were played
                auto notesPlaced = 0;
                {
                    const auto& s = engine.getSong();
                    for (int k = 0; k < notes; ++k)
                    {
                        auto times = 0;
                        auto where = -1.0;
                        for (const auto& c : s.playlist)
                            if (c.kind == ClipKind::pattern && c.pattern >= 0 && c.pattern < (int) s.patterns.size())
                                for (const auto& n : s.patterns[(std::size_t) c.pattern].notes)
                                    if (n.key == 40 + k && n.start >= c.offset && n.start < c.offset + c.length)
                                        ++times, where = (double) (c.start + n.start - c.offset);
                        notesPlaced += times == 1 && std::abs (where - played[(std::size_t) k]) <= 2.5 ? 1 : 0;
                    }
                }
                told << "; notes: " << notesPlaced << " of " << notes << " where they were played";
                allGood = allGood && good;
                text << (good ? "ok   " : "FAIL ") << name << " (" << told << ")\n";
                engine.setRecordingSettings (recordingWas);
                engine.setInsertArmed (1, false);
                devices.closeAudioDevice();
            }
    layoutstyle::setCurrent (was);
    {
        AudioEngine offline (false);
        offline.setSong (Song::makeDefault());
        MainComponent window (offline, false);
        if (! keptMessage192e (window, offline, text, folder.getChildFile ("message"), shots))
            allGood = false;
    }
    folder.deleteRecursively();
    text << "result=" << (allGood ? "OK" : "FAILED") << "\n";
    report.replaceWithText (text);
    return allGood;
}
