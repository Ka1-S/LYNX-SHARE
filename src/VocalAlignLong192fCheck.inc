    // Round 192f (issue #550): "Align to a lead vocal..." on a whole song: a lead of 4 minutes and 8 layers, in the real window
    // beside the main one. Included in the app class of Main.cpp; --round192flong <report> [<layers>] (not in --selftest: it
    // takes minutes; run it with LYNX_STRETCH_DISK=0, so nothing comes ready from an earlier run). Per step: how long it took,
    // the longest single message (what the message thread was blocked for) and the most memory in use. A step fails when a
    // message takes more than 50 ms, or Cancel leaves something behind.
    juce::String round192fLong (juce::String& log, int layerCount)
    {
        using namespace lynx;
#if ! JUCE_LINUX
        log << "skipped on this platform\n";
        juce::ignoreUnused (layerCount);
        return "OK";
#else
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok) {
            const auto text = (ok ? "ok   " : "FAIL ") + what;
            log << text << "\n";
            std::fprintf (stderr, "%s\n", text.toRawUTF8()); // (it takes minutes: seen as it goes)
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto now = [] { return juce::Time::getMillisecondCounterHiRes(); };
        const auto memory = [] (const char* which) { // MB
            for (const auto& line : juce::StringArray::fromLines (juce::File ("/proc/self/status").loadFileAsString()))
                if (line.startsWith (which))
                    return line.fromFirstOccurrenceOf (":", false, false).getIntValue() / 1024;
            return 0;
        };

        // the voices: phrases of syllables with pauses between, as in a song
        constexpr double rate = 44100.0, seconds = 240.0;
        struct Syllable { double at, length, f1, f2, level; };
        std::vector<Syllable> line;
        juce::Random r (550);
        for (double t = 1.0; t < seconds - 3.0; t += 0.6 + 2.0 * r.nextDouble())
            for (int k = 0, n = 6 + r.nextInt (6); k < n && t < seconds - 3.0; ++k)
            {
                line.push_back ({ t, 0.14 + 0.30 * r.nextDouble(), 300.0 + 500.0 * r.nextDouble(), 900.0 + 1500.0 * r.nextDouble(), 0.4 + 0.6 * r.nextDouble() });
                t += line.back().length + 0.03 + 0.10 * r.nextDouble();
            }
        std::vector<juce::File> files;
        for (int v = 0; v <= layerCount; ++v)
        {
            juce::AudioBuffer<float> buffer (1, (int) (rate * seconds));
            buffer.clear();
            const auto late = [v] (double t) { return v == 0 ? t : t + 0.05 * std::sin (1.3 * v) + 0.05 * std::sin ((0.6 + 0.1 * v) * t + v); };
            const auto hz = v == 0 ? 220.0 : 180.0 + 23.0 * v;
            for (const auto& s : line)
            {
                const auto from = late (s.at), to = late (s.at + s.length);
                double phase = 0.0, a1 = 0.0, a2 = 0.0, b1 = 0.0, b2 = 0.0;
                const auto c1 = 2.0 * 0.985 * std::cos (juce::MathConstants<double>::twoPi * s.f1 / rate), c2 = 2.0 * 0.975 * std::cos (juce::MathConstants<double>::twoPi * s.f2 / rate);
                for (int i = std::max (0, (int) (from * rate)); i < std::min (buffer.getNumSamples(), (int) (to * rate)); ++i)
                {
                    const auto t = i / rate - from;
                    phase += hz / rate;
                    const auto pulse = phase >= 1.0 ? 1.0 : 0.0;
                    phase -= std::floor (phase);
                    const auto y1 = pulse + c1 * a1 - 0.985 * 0.985 * a2, y2 = pulse + c2 * b1 - 0.975 * 0.975 * b2;
                    a2 = a1; a1 = y1; b2 = b1; b1 = y2;
                    buffer.addSample (0, i, (float) (std::max (0.0, std::min ({ 1.0, t / 0.012, (to - from - t) / 0.04 })) * s.level * 0.05 * (y1 + 0.6 * y2)));
                }
            }
            files.push_back (juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-192f-long", ".wav", false));
            juce::WavAudioFormat format;
            if (auto out = std::unique_ptr<juce::AudioFormatWriter> (format.createWriterFor (files.back().createOutputStream().release(), rate, 1, 24, {}, 0)))
                out->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        }

        {
            AudioEngine eng (false);
            std::vector<int> clips;
            {
                auto song = Song::makeDefault();
                song.playlistTracks.resize (std::max<std::size_t> (song.playlistTracks.size(), (std::size_t) layerCount + 2));
                for (int k = 0; k <= layerCount; ++k)
                {
                    song.channels.push_back ({});
                    auto& ch = song.channels.back();
                    ch.name = k == 0 ? "Lead vocal" : "Layer " + std::to_string (k);
                    ch.instrument = InstrumentKind::audioClip;
                    ch.samplePath = files[(std::size_t) k].getFullPathName().toStdString();
                    Clip c;
                    c.kind = ClipKind::audio;
                    c.channel = (int) song.channels.size() - 1;
                    c.track = k;
                    c.length = (std::int64_t) std::llround (seconds * song.bpm / 60.0 * ppq);
                    c.uid = (std::uint64_t) (0x192f0 + k);
                    song.playlist.push_back (c);
                    if (k > 0)
                        clips.push_back ((int) song.playlist.size() - 1);
                }
                eng.setSong (std::move (song));
            }
            eng.dispatchPendingMessages();
            MainComponent mainUi (eng, false);
            mainUi.setSize (1600, 900);
            mainUi.addToDesktop (juce::ComponentPeer::windowHasTitleBar);
            mainUi.setVisible (true);

            // the message loop, each message timed
            auto longest = 0.0;
            const auto timed = [&] (const auto& f) {
                const auto t = now();
                f();
                longest = std::max (longest, now() - t);
            };
            const auto until = [&] (int most, const std::function<bool()>& done) {
                const auto end = now() + most;
                while (! done() && now() < end)
                {
                    auto more = true;
                    for (int i = 0; i < 64 && more; ++i)
                        timed ([&] { more = juce::detail::dispatchNextMessageOnSystemQueue (true); });
                    juce::Thread::sleep (1);
                }
                return done();
            };
            const auto pump = [&] (int ms) { until (ms, [] { return false; }); };
            const auto stateOf = [&] {
                juce::String s;
                for (const auto& c : eng.getSong().playlist)
                    s << c.start << "," << c.length << "," << c.offset << "," << c.channel << ";";
                for (const auto& ch : eng.getSong().channels)
                    s << (int) ch.sampler.warp.size() << "," << ch.sampler.stretchBeats << ";";
                return s << (int) eng.getSong().channels.size();
            };
            auto began = 0.0;
            const auto begin = [&] {
                juce::File ("/proc/self/clear_refs").appendText ("5"); // (VmHWM from here on)
                longest = 0.0;
                began = now();
            };
            const auto report = [&] (const juce::String& step, bool ok) {
                check (step + ": " + juce::String ((now() - began) / 1000.0, 2) + " s, longest message " + juce::String (longest, 0) + " ms, most memory " + juce::String (memory ("VmHWM")) + " MB",
                       ok && longest <= 50.0);
            };
            juce::Component::SafePointer<juce::DialogWindow> window;
            const auto open = [&] {
                timed ([&] { ui::vocalaligndlg::open (eng, clips); });
                window = dynamic_cast<juce::DialogWindow*> (juce::Component::getCurrentlyModalComponent());
                return window != nullptr;
            };
            const auto press = [&] (int code) {
                timed ([&] {
                    if (window != nullptr)
                        window->getContentComponent()->keyPressed (juce::KeyPress (code));
                });
            };
            const auto closed = [&] { return window == nullptr; };
            const auto measured = [&] { return window != nullptr && ui::vocalaligndlg::waitForAnalysis (*window->getContentComponent(), 0); };

            pump (3000);
            const auto untouched = stateOf();
            log << "     " << layerCount << " layers and a lead of " << (int) seconds << " s; memory with the song open " << memory ("VmRSS") << " MB\n";

            begin();
            timed ([&] { eng.editSong ([&] (Song& s) { s.playlist[(std::size_t) clips.front()].start += ppq; }); });
            pump (1500);
            log << "     for comparison, moving one clip: longest message " << juce::String (longest, 0) << " ms\n";
            begin();
            timed ([&] { eng.undo(); });
            pump (1500);
            log << "     and its undo: longest message " << juce::String (longest, 0) << " ms\n";

            for (const auto wait : { 30, 400, 1500 })
            {
                begin();
                if (! open())
                    return "ERROR the window does not open";
                pump (wait);
                const auto was = measured();
                report ("the window open for " + juce::String (wait) + " ms" + (was ? " (measured already)" : ""), true);
                begin();
                press (juce::KeyPress::escapeKey);
                report ("Esc then: closed", until (20000, closed) && stateOf() == untouched);
            }

            begin();
            open();
            report ("the words matched", until (200000, measured));
            begin();
            for (const auto v : { 100.0, 60.0, 80.0 })
            {
                timed ([&] { ui::vocalaligndlg::setControl (*window->getContentComponent(), "tightness", v); });
                pump (200);
            }
            report ("Tightness moved three times", true);
            begin();
            auto& panel = *window->getContentComponent();
            timed ([&] { ui::vocalaligndlg::addSyncPoint (panel, 0, 122.0); });
            timed ([&] { panel.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)); });
            const auto matched = until (20000, measured);
            const auto set = ui::vocalaligndlg::syncPoints (panel, 0);
            report ("a sync point set and its layer matched", matched && set.size() == 1 && set[0].set && std::abs (set[0].plays - set[0].take) < 0.001);
            timed ([&] { panel.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)); });
            until (20000, measured);
            begin();
            timed ([&] { ui::vocalaligndlg::setControl (*window->getContentComponent(), "most", 600.0); });
            pump (700);
            timed ([&] { ui::vocalaligndlg::setControl (*window->getContentComponent(), "most", 300.0); });
            pump (100);
            report ("\"Most it may move\" moved, and again while it measures", until (200000, measured));

            begin();
            press (juce::KeyPress::returnKey);
            pump (1500);
            report ("Apply, the first 1.5 s", ! closed());
            begin();
            press (juce::KeyPress::escapeKey);
            report ("Cancel during Apply: closed", until (120000, closed) && stateOf() == untouched);

            begin();
            open();
            until (200000, measured);
            begin();
            press (juce::KeyPress::returnKey);
            report ("Apply to the end", until (300000, closed) && eng.getSong().channels[(std::size_t) eng.getSong().playlist[(std::size_t) clips.back()].channel].sampler.warp.size() >= 3);
            begin();
            pump (3000);
            report ("the 3 s after it", true);
            log << "     memory now " << memory ("VmRSS") << " MB\n";
            begin();
            timed ([&] { eng.undo(); });
            pump (2000);
            report ("undo", stateOf() == untouched);

            begin();
            open();
            until (200000, measured);
            timed ([&] { ui::vocalaligndlg::setControl (*window->getContentComponent(), "tightness", 95.0); });
            begin();
            timed ([&] { ui::vocalaligndlg::setControl (*window->getContentComponent(), "listen", 1.0); });
            report ("Listen: the song has the aligned layers", until (300000, [&] { return stateOf() != untouched; }));
            begin();
            pump (1000);
            timed ([&] { ui::vocalaligndlg::setControl (*window->getContentComponent(), "listen", 0.0); });
            pump (500);
            report ("Listen off", stateOf() == untouched);
            press (juce::KeyPress::escapeKey);
            check ("closed at the end", until (20000, closed) && stateOf() == untouched);
            pump (500);
        }
        for (const auto& f : files)
            f.deleteFile();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return result;
#endif
    }
