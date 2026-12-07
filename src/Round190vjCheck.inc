    // Round 190vj (0.1.34 block C, QUEUE-0.1.34 items 20 and 21): the "Analyse sample" panel, Recent downloads and Get from a
    // link (ui/AnalyseSample, ui/RecentDownloads, core/SampleAnalysis).
    //  1. a 120 BPM loop in A minor (LYNX's own test signal: kick, backbeat snare, hats, bass and Am-Dm-Em-Am chords; written
    //     as a WAV with no tempo or key in its name) in the panel: 120 BPM within ±0.5, A minor, Camelot 8A, relative C major,
    //     8 bars at 120, a loudness; ÷2 / ×2; "Use in project" sets the project's tempo and key (two undo steps);
    //  2. the same music as a 3-minute "beat" (the excerpt path): 120 ±0.5 and A minor;
    //  3. Recent downloads over a folder of its own: a file written the way a browser does (".part", then renamed) is listed
    //     once it is finished, the ".part" never; a file in a subfolder is not; the watcher uses the system's notifications;
    //  4. Get from a link against a local HTTP server: a direct .wav link is saved and analysed (120 BPM, A minor), an
    //     Internet Archive item (its metadata and file from the same server) brings its original file, a link
    //     answering with a web page keeps nothing, a page link is refused with the text that says why;
    //  5. no window or modal is left.
    // Included in the app class of Main.cpp; --round190vjtest <report> and --selftest "round190vj"; --round190vjshot <prefix>.
    juce::String round190vjCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        // (pure analysis first: it needs no message loop)
        {
            SampleData beat;
            sampleanalysis::makeTestLoop (beat, 120.0, 90, 44100.0); // 3 minutes
            const auto r = sampleanalysis::analyse (beat, "untitled beat.wav");
            check ("a 3-minute beat: 120 BPM within 0.5 from its middle", r.excerpt && std::abs (r.loop.bpm - 120.0) <= 0.5, juce::String (r.loop.bpm, 2));
            check ("a 3-minute beat: A minor (8A)", r.loop.key && *r.loop.key == (keyfollow::LoopKey { 9, true }),
                   r.loop.key ? juce::String (keyfollow::keyName (*r.loop.key)) : juce::String ("none"));
        }
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the panel, the watcher and the links: skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto waitFor = [&settle] (const std::function<bool()>& done, int ms) {
            for (int t = 0; t < ms; t += 20)
            {
                if (done())
                    return true;
                settle (20);
            }
            return done();
        };
        const auto field = [] (const juce::String& state, const juce::String& name) {
            return state.fromFirstOccurrenceOf (name + "=", false, false).upToFirstOccurrenceOf (";", false, false);
        };
        auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-check190vj", "", false);
        folder.createDirectory();
        const auto writeWav = [] (const SampleData& s, const juce::File& f) {
            f.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> out (new juce::FileOutputStream (f));
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), s.sampleRate, 2, 16, {}, 0));
            if (w == nullptr)
                return false;
            out.release(); // (the writer owns it)
            const float* chans[] = { s.left.data(), s.right.data() };
            return w->writeFromFloatArrays (chans, 2, (int) s.left.size());
        };
        SampleData loop;
        sampleanalysis::makeTestLoop (loop, 120.0, 8, 44100.0);
        const auto loopFile = folder.getChildFile ("check loop.wav");
        check ("the test loop is written", writeWav (loop, loopFile));

        // 1. the panel
        {
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            offline.editSong ([] (Song& s) { s.bpm = 140.0; }, false);
            auto panel = analysesample::makePanel (offline, { loopFile, -1, {} });
            const auto ready = waitFor ([&] { return analysesample::panelReady (*panel); }, 20000);
            const auto state = analysesample::panelState (*panel);
            log << "     " << state << "\n";
            check ("the panel analyses the loop", ready);
            check ("120 BPM within 0.5", std::abs (field (state, "bpm").getDoubleValue() - 120.0) <= 0.5, field (state, "bpm"));
            check ("a confidence value", field (state, "conf").getDoubleValue() > 0.0 && field (state, "conf").getDoubleValue() <= 1.0, field (state, "conf"));
            check ("A minor", field (state, "key") == "A minor", field (state, "key"));
            check ("Camelot 8A", field (state, "camelot") == "8A", field (state, "camelot"));
            check ("relative C major", field (state, "relative") == "C major", field (state, "relative"));
            check ("9.33 bars at the project's 140 BPM", std::abs (field (state, "bars").getDoubleValue() - 16.0 * 140.0 / 60.0 / 4.0) < 0.01, field (state, "bars"));
            check ("a loudness in LUFS", field (state, "lufs").getDoubleValue() < -3.0 && field (state, "lufs").getDoubleValue() > -40.0, field (state, "lufs"));
            analysesample::pressForCheck (*panel, "half");
            check ("half the tempo (/2)", std::abs (field (analysesample::panelState (*panel), "bpm").getDoubleValue() - 60.0) <= 0.25);
            analysesample::pressForCheck (*panel, "double");
            analysesample::pressForCheck (*panel, "double");
            check ("double the tempo (x2)", std::abs (field (analysesample::panelState (*panel), "bpm").getDoubleValue() - 240.0) <= 1.0);
            analysesample::pressForCheck (*panel, "half");
            const auto undoBefore = offline.getHistoryPosition();
            check ("Use in project", analysesample::pressForCheck (*panel, "useInProject"));
            const auto key = projectkey::get (offline.getSong());
            check ("the project's tempo is the sample's", std::abs (offline.getSong().bpm - field (state, "bpm").getDoubleValue()) < 1e-6,
                   juce::String (offline.getSong().bpm, 3));
            check ("the project's key is A minor", key && key->root == 9 && projectkey::isMinor (*key));
            check ("one undo step each", offline.getHistoryPosition() == undoBefore + 2, juce::String (offline.getHistoryPosition() - undoBefore));
            panel.reset();
            settle (50);
        }

        // 3. Recent downloads
        {
            auto downloads = folder.getChildFile ("Downloads");
            downloads.getChildFile ("sub").createDirectory();
            auto service = recentdownloads::Service::forFolders ({ downloads });
            settle (100);
            check ("Recent downloads: empty at first", service->files().empty());
            check ("Recent downloads: the system's change notifications", service->method() == "inotify" || service->method() == "windows", service->method());
            const auto listingsBefore = service->listings();
            const auto part = downloads.getChildFile ("new beat.wav.part");
            loopFile.copyFileTo (part);
            loopFile.copyFileTo (downloads.getChildFile ("sub").getChildFile ("deep.wav"));
            settle (900);
            check ("a .part file is not listed", service->files().empty());
            part.moveFileTo (downloads.getChildFile ("new beat.wav"));
            const auto seen = waitFor ([&] { return service->files().size() == 1; }, 5000);
            check ("the finished download is listed", seen && ! service->files().empty() && service->files().front().name == "new beat.wav");
            check ("the listing ran on the watcher's report", service->listings() > listingsBefore);
            const auto listed = service->files(); // (a copy: files() returns one each call)
            check ("a file in a subfolder is not listed", std::none_of (listed.begin(), listed.end(),
                                                                       [] (const sampleanalysis::FileInfo& f) { return f.name == "deep.wav"; }));
            service.reset();
        }

        // 4. Get from a link (a local HTTP server)
        if (offline::enabled())
            log << "     links: skipped (offline mode)\n";
        else
        {
            juce::MemoryBlock wavBytes;
            loopFile.loadFileAsData (wavBytes);
            struct Server final : public juce::Thread
            {
                juce::StreamingSocket socket;
                juce::MemoryBlock wav;
                juce::String metadata;
                std::atomic<int> served { 0 };
                Server() : juce::Thread ("check190vj http") {}
                void run() override
                {
                    while (! threadShouldExit())
                    {
                        if (socket.waitUntilReady (true, 100) <= 0)
                            continue;
                        std::unique_ptr<juce::StreamingSocket> c (socket.waitForNextConnection());
                        if (c == nullptr)
                            continue;
                        juce::String request;
                        char buf[2048];
                        while (! request.contains ("\r\n\r\n") && c->waitUntilReady (true, 2000) > 0)
                        {
                            const auto n = c->read (buf, (int) sizeof (buf), false);
                            if (n <= 0)
                                break;
                            request += juce::String::fromUTF8 (buf, n);
                        }
                        const auto path = request.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
                        juce::MemoryBlock body;
                        juce::String type = "audio/wav";
                        int status = 200;
                        if (path.endsWith (".wav"))
                            body = wav;
                        else if (path.startsWith ("/metadata/"))
                        {
                            body.append (metadata.toRawUTF8(), metadata.getNumBytesAsUTF8());
                            type = "application/json";
                        }
                        else if (path.startsWith ("/page"))
                        {
                            const juce::String html ("<!DOCTYPE html><html><body>not audio</body></html>");
                            body.append (html.toRawUTF8(), html.getNumBytesAsUTF8());
                            type = "text/html";
                        }
                        else
                            status = 404;
                        const auto head = "HTTP/1.1 " + juce::String (status) + (status == 200 ? " OK" : " Not Found") + "\r\nContent-Type: " + type
                                          + "\r\nContent-Length: " + juce::String ((int) body.getSize()) + "\r\nConnection: close\r\n\r\n";
                        c->write (head.toRawUTF8(), (int) head.getNumBytesAsUTF8());
                        if (body.getSize() > 0)
                            c->write (body.getData(), (int) body.getSize());
                        ++served;
                        c->close();
                    }
                }
            } server;
            server.wav = wavBytes;
            server.metadata = R"({"files":[{"name":"cover.jpg","format":"JPEG","source":"original"},{"name":"take one.mp3","format":"VBR MP3","source":"derivative"},{"name":"take one.wav","format":"WAVE","source":"original","size":"1"}]})";
            const auto listening = server.socket.createListener (0, "127.0.0.1");
            const auto port = server.socket.getBoundPort();
            check ("the local HTTP server listens", listening && port > 0, juce::String (port));
            if (listening && port > 0)
            {
                server.startThread();
                const auto base = "http://127.0.0.1:" + juce::String (port);
                const auto saveTo = folder.getChildFile ("Downloaded");
                juce::File saved;
                auto error = analysesample::fetchLink (base + "/beats/linked%20loop.wav", saveTo, saved);
                check ("a direct .wav link is saved", error.isEmpty() && saved.existsAsFile() && saved.getFileName() == "linked loop.wav",
                       error + " " + saved.getFileName());
                {
                    AudioEngine offline (false);
                    offline.setSong (makeNewProject());
                    auto panel = analysesample::makePanel (offline, { saved, -1, base + "/beats/linked%20loop.wav" });
                    waitFor ([&] { return analysesample::panelReady (*panel); }, 20000);
                    const auto state = analysesample::panelState (*panel);
                    log << "     link: " << state << "\n";
                    check ("the linked file is analysed: 120 BPM, A minor",
                           std::abs (field (state, "bpm").getDoubleValue() - 120.0) <= 0.5 && field (state, "key") == "A minor");
                    panel.reset();
                    settle (50);
                }
                analysesample::setArchiveBaseForCheck (base);
                error = analysesample::fetchLink ("https://archive.org/details/check-item_190vj", saveTo, saved);
                check ("an Internet Archive item brings its original audio file", error.isEmpty() && saved.getFileName() == "take one.wav",
                       error + " " + saved.getFileName());
                analysesample::setArchiveBaseForCheck ({});
                const auto filesBefore = saveTo.getNumberOfChildFiles (juce::File::findFiles);
                error = analysesample::fetchLink (base + "/page/song.mp3", saveTo, saved);
                check ("a web page answering an audio link keeps nothing", error.isNotEmpty() && saved == juce::File()
                                                                               && saveTo.getNumberOfChildFiles (juce::File::findFiles) == filesBefore,
                       error);
                error = analysesample::fetchLink ("https://example.com/watch?v=x", saveTo, saved);
                check ("a page link is refused with the reason, nothing fetched", error.isNotEmpty() && saved == juce::File(), error);
                server.signalThreadShouldExit();
                server.socket.close();
                server.stopThread (3000);
            }
        }

        // 5. nothing left open
        juce::PopupMenu::dismissAllActiveMenus();
        settle (40);
        check ("no modal window left", juce::Component::getCurrentlyModalComponent() == nullptr);
        folder.deleteRecursively();
        return result;
#endif
    }

    bool runRound190vjShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::String log;
        const auto result = round190vjCheck (log);
        juce::File (prefix + "-checks.txt").replaceWithText (log + "round190vj=" + result + "\n");
#if JUCE_LINUX || JUCE_WINDOWS
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto both = [&prefix] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            area = area.getIntersection (c.getLocalBounds());
            if (area.isEmpty())
                return;
            savePng (c.createComponentSnapshot (area, true, 1.0f), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (area, true, 1.5f), prefix + "-" + name + "@150.png");
        };
        auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-shot190vj", "", false);
        auto downloads = folder.getChildFile ("Downloads");
        downloads.createDirectory();
        SampleData loop;
        sampleanalysis::makeTestLoop (loop, 120.0, 8, 44100.0);
        {
            juce::WavAudioFormat wav;
            for (const auto* name : { "trap beat 01.wav", "lofi keys loop.wav", "vocal chop.wav" })
            {
                std::unique_ptr<juce::OutputStream> out (new juce::FileOutputStream (downloads.getChildFile (name)));
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), 44100.0, 2, 16, {}, 0));
                if (w == nullptr)
                    continue;
                out.release();
                const float* chans[] = { loop.left.data(), loop.right.data() };
                w->writeFromFloatArrays (chans, 2, (int) loop.left.size());
            }
        }
        recentdownloads::testFolders() = { downloads };
        AudioEngine offline (false);
        offline.setSong (makeNewProject());
        MainComponent ui (offline, false);
        ui.setSize (1600, 960);
        ui.addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
        ui.setTopLeftPosition (0, 0);
        ui.setVisible (true);
        settle (300);
        // the Browser with Recent downloads open
        ui.showRecentDownloadsForCheck();
        settle (400);
        both (ui, ui.getLocalBounds(), "browser-recent-downloads");
        // the panel on a file
        auto panel = analysesample::makePanel (offline, { downloads.getChildFile ("trap beat 01.wav"), -1, "https://example.org/beats/trap%20beat%2001.wav" });
        panel->addToDesktop (0);
        panel->setVisible (true);
        for (int t = 0; t < 20000 && ! analysesample::panelReady (*panel); t += 50)
            settle (50);
        settle (100);
        both (*panel, panel->getLocalBounds(), "panel");
        panel.reset();
        ui.removeFromDesktop();
        recentdownloads::testFolders().clear();
        settle (50);
        folder.deleteRecursively();
#endif
        return result == "OK";
    }
