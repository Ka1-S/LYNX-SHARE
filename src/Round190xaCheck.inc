    // Round 190xa (0.1.35 "Get from a link", part C; the owner's 12-08 approval): Use in project, and in builds with it the
    // user's own downloader (ui/Downloader, core/Downloader; ui/AnalyseSample).
    //  1. Use in project puts the file on the Playlist (a stand-in for the main window's Playlist), not stretched; a LYNX Tune
    //     on the clip's mixer track is offered the sample's key, and "Set key" sets Key A, Scale Minor (one undo step);
    //  2. (builds with the downloader) against a local HTTP server, no network: the install takes the release file for this
    //     computer and checks it against SHA2-256SUMS; the update keeps a copy that is current; a checksum that doesn't match
    //     installs nothing and leaves the copy as it was;
    //  3. LYNX itself stands in for the downloader (LYNX_FAKE_DOWNLOADER): a pasted link reaches it as one argument after
    //     "--", whatever it holds; the file is saved and the panel analyses it (120 BPM, A minor); Cancel ends the process
    //     and leaves no partial folder; an error the site's change causes offers "Update the downloader and retry"; a
    //     flood of output is kept to its tail; a format LYNX opens only with ffmpeg is refused with what to do;
    //  4. no modal window and no process left; the user's folders untouched (the check's own).
    // Included in the app class of Main.cpp; --round190xatest <report> and --selftest "round190xa"; --round190xashot <prefix>.
    juce::String round190xaCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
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
            return state.fromFirstOccurrenceOf (";" + name + "=", false, false).upToFirstOccurrenceOf (";", false, false);
        };
        auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-check190xa", "", false);
        folder.createDirectory();
        SampleData loop;
        sampleanalysis::makeTestLoop (loop, 120.0, 8, 44100.0);
        const auto loopFile = folder.getChildFile ("check loop.wav");
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> out (new juce::FileOutputStream (loopFile));
            if (std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), 44100.0, 2, 16, {}, 0)); w != nullptr)
            {
                out.release();
                const float* chans[] = { loop.left.data(), loop.right.data() };
                w->writeFromFloatArrays (chans, 2, (int) loop.left.size());
            }
        }
        check ("the test loop is written", loopFile.getSize() > 1000);
        const auto oldSend = analysesample::sendToPlaylist;

        // 1. Use in project: the Playlist, then LYNX Tune's key
        {
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            offline.editSong ([] (Song& s) {
                s.bpm = 140.0;
                if (s.mixer.size() < 3)
                    s.mixer = Song::defaultMixer (4);
                s.mixer[2].effects.push_back (makeEffectSlot (EffectKind::lynxTune));
            }, false);
            // (the main window's Playlist, as far as the panel sees it: an audio clip channel on insert 2, a clip at bar 1)
            analysesample::sendToPlaylist = [&offline] (const juce::File& file) {
                int clip = -1;
                offline.editSong ([&] (Song& s) {
                    ChannelDef ch;
                    ch.name = file.getFileNameWithoutExtension().toStdString();
                    ch.instrument = InstrumentKind::audioClip;
                    ch.samplePath = file.getFullPathName().toStdString();
                    ch.mixerTrack = 2;
                    s.channels.push_back (ch);
                    Clip c;
                    c.kind = ClipKind::audio;
                    c.channel = (int) s.channels.size() - 1;
                    c.track = 0;
                    c.start = 0;
                    c.length = 16 * 4 * ppq;
                    s.playlist.push_back (c);
                    clip = (int) s.playlist.size() - 1;
                });
                return clip;
            };
            auto panel = analysesample::makePanel (offline, { loopFile, -1, {} });
            check ("the panel analyses the loop", waitFor ([&] { return analysesample::panelReady (*panel); }, 20000));
            const auto clipsBefore = offline.getSong().playlist.size();
            check ("Use in project", analysesample::pressForCheck (*panel, "useInProject"));
            const auto state = analysesample::panelState (*panel);
            log << "     " << state << "\n";
            check ("the sample is on the Playlist", offline.getSong().playlist.size() == clipsBefore + 1);
            check ("the project's tempo is the sample's (so the clip plays at the project's tempo unstretched)",
                   std::abs (offline.getSong().bpm - 120.0) <= 0.5 && offline.getSong().playlist.back().stretch == 1.0, juce::String (offline.getSong().bpm, 2));
            check ("LYNX Tune on the clip's mixer track is offered the key", field (state, "tuneOffer") == "LYNX Tune", field (state, "tuneOffer"));
            const auto before = offline.getHistoryPosition();
            check ("Set key", analysesample::pressForCheck (*panel, "tuneKey"));
            const auto& fx = offline.getSong().mixer[2].effects.back();
            check ("LYNX Tune: Key A", lynxtune::keyIndex (fx.params[(std::size_t) lynxtune::key]) == 9, juce::String (fx.params[(std::size_t) lynxtune::key], 3));
            check ("LYNX Tune: Scale Minor", (vocal::Scale) lynxtune::scaleIndex (fx.params[(std::size_t) lynxtune::scale]) == vocal::Scale::minor);
            check ("one undo step", offline.getHistoryPosition() == before + 1, juce::String (offline.getHistoryPosition() - before));
            check ("the offer is a notice (no window)", juce::Component::getCurrentlyModalComponent() == nullptr);
            panel.reset();
            ui::clearNotices();
            settle (50);
        }
        analysesample::sendToPlaylist = oldSend;

#if ! LYNX_DOWNLOADER
        log << "     (no more items in this build)\n";
#else
        // 2. install / update against a local server
        const auto base = folder.getChildFile ("profile");
        base.createDirectory();
        downloader::setFoldersForCheck (base);
        const auto linkFolder = folder.getChildFile ("Downloaded");
        analysesample::setLinkFolderForCheck (linkFolder);
        const auto setEnv = [] (const char* name, const juce::String& value) { downloader::setEnvForCheck (name, value); };
        {
            std::string why;
            check ("a link with a space is refused", ! downloader::validLink ("https://example.org/a b", &why), why);
            check ("a file: link is refused", ! downloader::validLink ("file:///etc/passwd"));
        }
        if (offline::enabled())
            log << "     server items: skipped (offline mode)\n";
        else
        {
            struct Server final : public juce::Thread
            {
                juce::StreamingSocket socket;
                juce::MemoryBlock asset;
                juce::String assetName, release, sums;
                std::atomic<int> assetHits { 0 }, served { 0 };
                std::mutex lock;
                Server() : juce::Thread ("check190xa http") {}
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
                        int status = 200;
                        {
                            const std::lock_guard<std::mutex> l (lock);
                            if (path == "/releases/latest")
                                body.append (release.toRawUTF8(), release.getNumBytesAsUTF8());
                            else if (path == "/dl/SHA2-256SUMS")
                                body.append (sums.toRawUTF8(), sums.getNumBytesAsUTF8());
                            else if (path == "/dl/" + assetName)
                            {
                                body = asset;
                                ++assetHits;
                            }
                            else
                                status = 404;
                        }
                        const auto head = "HTTP/1.1 " + juce::String (status) + (status == 200 ? " OK" : " Not Found")
                                          + "\r\nContent-Type: application/octet-stream\r\nContent-Length: " + juce::String ((int) body.getSize())
                                          + "\r\nConnection: close\r\n\r\n";
                        c->write (head.toRawUTF8(), (int) head.getNumBytesAsUTF8());
                        if (body.getSize() > 0)
                            c->write (body.getData(), (int) body.getSize());
                        ++served;
                        c->close();
                    }
                }
            } server;
           #if JUCE_WINDOWS
            const char* os = "windows";
           #else
            const char* os = "linux";
           #endif
           #if defined(__aarch64__) || defined(_M_ARM64)
            server.assetName = juce::String (downloader::assetFor (os, "arm64"));
           #else
            server.assetName = juce::String (downloader::assetFor (os, "x86_64"));
           #endif
            {
                juce::Random r (190);
                server.asset.setSize (300000);
                for (std::size_t i = 0; i < server.asset.getSize(); ++i)
                    static_cast<unsigned char*> (server.asset.getData())[i] = (unsigned char) r.nextInt (256);
            }
            const auto hash = juce::String (sha256Hex ((const std::uint8_t*) server.asset.getData(), server.asset.getSize()));
            const auto listening = server.socket.createListener (0, "127.0.0.1");
            const auto port = server.socket.getBoundPort();
            check ("the local HTTP server listens", listening && port > 0);
            if (listening && port > 0)
            {
                server.startThread();
                const auto url = "http://127.0.0.1:" + juce::String (port);
                const auto releaseJson = [&] (const juce::String& tag) {
                    return "{\"tag_name\":\"" + tag + "\",\"name\":\"yt-dlp " + tag + "\",\"html_url\":\"" + url + "/r\",\"draft\":false,\"prerelease\":false,"
                           + "\"assets\":[{\"name\":\"SHA2-256SUMS\",\"size\":200,\"browser_download_url\":\"" + url + "/dl/SHA2-256SUMS\"},"
                           + "{\"name\":\"" + server.assetName + "\",\"size\":300000,\"browser_download_url\":\"" + url + "/dl/" + server.assetName + "\"},"
                           + "{\"name\":\"other_file\",\"size\":1,\"browser_download_url\":\"" + url + "/dl/other_file\"}]}";
                };
                {
                    const std::lock_guard<std::mutex> l (server.lock);
                    server.release = releaseJson ("2026.12.06");
                    server.sums = "0000000000000000000000000000000000000000000000000000000000000000  other_file\n" + hash + "  " + server.assetName + "\n";
                }
                downloader::setReleaseUrlForCheck (url + "/releases/latest");
                auto error = downloader::installBlocking();
                const auto own = downloader::ownProgram();
                check ("install: the release file for this computer is saved", error.isEmpty() && own.existsAsFile() && own.getSize() == 300000,
                       error + " " + server.assetName);
                juce::MemoryBlock got;
                own.loadFileAsData (got);
                check ("install: its bytes are the release's", got == server.asset);
                check ("install: the release is recorded", downloader::loadSettings().installedTag == "2026.12.06" && downloader::loadSettings().lastCheckMs > 0);
                check ("install: the tools folder is the check's own", own.isAChildOf (base));
               #if ! JUCE_WINDOWS
                check ("install: it can run (mode 755)", ::access (own.getFullPathName().toRawUTF8(), X_OK) == 0);
               #endif
                const auto hits = server.assetHits.load();
                error = downloader::installBlocking ({}, {}, true);
                check ("update: a current copy is kept (nothing downloaded)", error.isEmpty() && server.assetHits.load() == hits, error);
                {
                    const std::lock_guard<std::mutex> l (server.lock);
                    server.release = releaseJson ("2026.12.07");
                    server.sums = "1111111111111111111111111111111111111111111111111111111111111111  " + server.assetName + "\n";
                }
                error = downloader::installBlocking ({}, {}, true);
                got.reset(); // (loadFileAsData appends)
                own.loadFileAsData (got);
                check ("update: a checksum that doesn't match installs nothing", error.isNotEmpty() && got == server.asset
                                                                                       && downloader::loadSettings().installedTag == "2026.12.06",
                       error);
                check ("update: no partial file is left", ! downloader::toolsFolder().getChildFile (own.getFileName() + ".part").exists());
                {
                    const std::lock_guard<std::mutex> l (server.lock);
                    server.sums = hash + "  " + server.assetName + "\n";
                }
                error = downloader::installBlocking ({}, {}, true);
                check ("update: a newer release with its checksum is installed", error.isEmpty() && downloader::loadSettings().installedTag == "2026.12.07", error);
                check ("the settings page opens", downloader::makeSettingsPage() != nullptr);
                check ("remove: LYNX's copy goes", downloader::removeOwnCopy() && ! own.exists() && downloader::loadSettings().installedTag.empty());
                server.signalThreadShouldExit();
                server.socket.close();
                server.stopThread (3000);
            }
            downloader::setReleaseUrlForCheck ({});
        }

        // 3. LYNX as the downloader
        const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        const auto record = folder.getChildFile ("fake-args.txt");
        setEnv ("LYNX_FAKE_DOWNLOADER_SOURCE", loopFile.getFullPathName());
        setEnv ("LYNX_FAKE_DOWNLOADER_ARGS", record.getFullPathName());
        {
            auto s = downloader::loadSettings();
            s.customPath = self.getFullPathName().toStdString();
            s.consent = false;
            downloader::saveSettings (s);
        }
        const auto tool = downloader::currentTool();
        check ("a custom path is the downloader in use", tool.ready() && tool.source == downloader::Source::custom);
        const juce::String trickyLink ("https://example.org/watch?v=a;b$(touch%20x)&c=|d&e=%22q%22#--exec");
        {
            setEnv ("LYNX_FAKE_DOWNLOADER", "ok");
            double lastFraction = -1.0;
            const auto r = downloader::download (tool, trickyLink, linkFolder, {}, [&] (double f, double) { lastFraction = juce::jmax (lastFraction, f); });
            check ("a download is saved", r.error.isEmpty() && r.saved.existsAsFile() && r.saved.getFileName() == "Fake title.wav" && r.saved.isAChildOf (linkFolder),
                   r.error + " " + r.saved.getFullPathName());
            check ("its progress reached 100 %", std::abs (lastFraction - 1.0) < 1e-9, juce::String (lastFraction, 3));
            juce::StringArray args;
            args.addLines (record.loadFileAsString());
            args.removeEmptyStrings();
            check ("the link is one argument, as pasted, after \"--\"", args.size() >= 3 && args[args.size() - 1].unquoted() == trickyLink && args[args.size() - 2] == "--",
                   args[args.size() - 1]);
            check ("no user configuration (--ignore-config), no playlist", args.contains ("--ignore-config") && args.contains ("--no-playlist"));
            check ("no partial folder is left", linkFolder.findChildFiles (juce::File::findDirectories, false, ".lynx-downloading-*").isEmpty());
            check ("the downloader's version is read", downloader::queryVersion (self) == "2026.12.06");
        }
        {
            setEnv ("LYNX_FAKE_DOWNLOADER", "flood");
            const auto r = downloader::download (tool, "https://example.org/flood", linkFolder, {}, {});
            check ("a flood of output: only its tail is kept, the error read", r.error.contains ("flood done") && r.saved == juce::File(), r.error.substring (0, 80));
        }
        {
            setEnv ("LYNX_FAKE_DOWNLOADER", "webm");
            hideFfmpegForTests (true);
            const auto r = downloader::download (tool, "https://example.org/webm", linkFolder, {}, {});
            hideFfmpegForTests (false);
            check ("a format LYNX opens only with ffmpeg is refused with what to do", r.kind == downloader::ErrorKind::noFormat && r.error.contains ("ffmpeg"), r.error);
        }
        {
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            auto panel = analysesample::makePanel (offline, {});
            // the panel: the first use's notice (a custom path: "Use the downloader?"), answered Use it
            setEnv ("LYNX_FAKE_DOWNLOADER", "ok");
            downloader::answerConsentForCheck (1);
            analysesample::setLinkForCheck (*panel, "https://example.org/beats/page");
            check ("Get", analysesample::pressForCheck (*panel, "get"));
            const auto done = waitFor ([&] { return analysesample::panelReady (*panel) && field (analysesample::panelState (*panel), "fetching") == "0"; }, 30000);
            auto state = analysesample::panelState (*panel);
            log << "     " << state << "\n";
            check ("the panel gets the page's audio and analyses it", done && state.contains ("file=Fake title") && std::abs (field (state, "bpm").getDoubleValue() - 120.0) <= 0.5
                                                                         && field (state, "key") == "A minor",
                   state.substring (0, 160));
            check ("the consent is kept", downloader::loadSettings().consent);
            // Cancel
            setEnv ("LYNX_FAKE_DOWNLOADER", "hang");
            analysesample::setLinkForCheck (*panel, "https://example.org/beats/slow");
            analysesample::pressForCheck (*panel, "get");
            check ("a download runs, Get is its Cancel", waitFor ([&] { return field (analysesample::panelState (*panel), "fetching") == "1"; }, 5000)
                                                          && field (analysesample::panelState (*panel), "getText") == tr ("Cancel"));
            settle (600);
            check ("the downloader's process runs", downloader::runningProcessesForCheck() == 1, juce::String (downloader::runningProcessesForCheck()));
            analysesample::pressForCheck (*panel, "get");
            check ("Cancel ends it at once", waitFor ([&] { return field (analysesample::panelState (*panel), "fetching") == "0"; }, 8000));
            check ("Cancel: no process left", downloader::runningProcessesForCheck() == 0);
            check ("Cancel: no partial folder left", linkFolder.findChildFiles (juce::File::findDirectories, false, ".lynx-downloading-*").isEmpty());
            // a site the downloader no longer reads: the offer (LYNX's own copy: a link to LYNX stands in for it)
            setEnv ("LYNX_FAKE_DOWNLOADER", "extractor");
            {
                auto s = downloader::loadSettings();
                s.customPath.clear();
                downloader::saveSettings (s);
            }
            downloader::toolsFolder().createDirectory();
            // (a link to LYNX, or a copy where links need rights: Windows)
            const auto linked = self.createSymbolicLink (downloader::ownProgram(), true) || self.copyFileTo (downloader::ownProgram());
            if (! linked || downloader::currentTool().source != downloader::Source::own)
                log << "     the update offer: skipped (no link to or copy of LYNX could stand in for LYNX's copy here)\n";
            else
            {
                analysesample::setLinkForCheck (*panel, "https://example.org/beats/changed");
                analysesample::pressForCheck (*panel, "get");
                const auto offered = waitFor ([&] {
                    auto* m = juce::Component::getCurrentlyModalComponent();
                    return m != nullptr && m->getComponentID() == "analyseSample.updateAndRetry";
                }, 30000);
                check ("a site's change offers \"Update the downloader and retry\"", offered,
                       analysesample::panelState (*panel).fromFirstOccurrenceOf ("status=", false, false));
                if (auto* m = juce::Component::getCurrentlyModalComponent())
                    m->exitModalState (0);
                settle (100);
                downloader::ownProgram().deleteFile();
            }
            panel.reset();
            settle (100);
        }
        setEnv ("LYNX_FAKE_DOWNLOADER", {});
        setEnv ("LYNX_FAKE_DOWNLOADER_SOURCE", {});
        setEnv ("LYNX_FAKE_DOWNLOADER_ARGS", {});
        downloader::answerConsentForCheck (-1);
        downloader::setFoldersForCheck ({});
        analysesample::setLinkFolderForCheck ({});
        check ("no downloader process left", downloader::runningProcessesForCheck() == 0);
#endif
        // 4. nothing left open
        juce::PopupMenu::dismissAllActiveMenus();
        settle (40);
        while (auto* m = juce::Component::getCurrentlyModalComponent())
        {
            check ("no modal window left", false, m->getComponentID() + " " + m->getName());
            m->exitModalState (0);
            settle (40);
        }
        folder.deleteRecursively();
        return result;
#endif
    }

#if LYNX_DOWNLOADER
    bool runRound190xaShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::String log;
        const auto result = round190xaCheck (log);
        juce::File (prefix + "-checks.txt").replaceWithText (log + "round190xa=" + result + "\n");
#if (JUCE_LINUX || JUCE_WINDOWS) && LYNX_DOWNLOADER
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto both = [&prefix] (juce::Component& c, const juce::String& name) {
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
        };
        const auto show = [&settle] (juce::Component& c) {
            c.addToDesktop (0);
            c.setVisible (true);
            settle (150);
        };
        auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-shot190xa", "", false);
        folder.createDirectory();
        downloader::setFoldersForCheck (folder.getChildFile ("profile"));
        {
            auto c = downloader::makeConsentForShot (false);
            show (*c);
            both (*c, "consent-install");
        }
        {
            auto c = downloader::makeConsentForShot (true, "/usr/local/bin/yt-dlp");
            show (*c);
            both (*c, "consent-found");
        }
        {
            auto c = downloader::makeProgressForShot (0.42);
            show (*c);
            both (*c, "install-progress");
        }
        // (the page on the Settings window's background, as it shows there)
        struct Backed final : public juce::Component
        {
            std::unique_ptr<juce::Component> page;
            explicit Backed (std::unique_ptr<juce::Component> p) : page (std::move (p)) { addAndMakeVisible (*page); }
            void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }
            void resized() override { page->setBounds (getLocalBounds()); }
        };
        {
            Backed page (downloader::makeSettingsPage());
            page.setSize (760, 420);
            show (page);
            settle (300);
            both (page, "settings-not-installed");
        }
        {
            // LYNX's copy, as after Install (a copy of LYNX answers --version)
            auto st = downloader::loadSettings();
            st.installedTag = "2026.12.06";
            st.consent = true;
            downloader::saveSettings (st);
            downloader::toolsFolder().createDirectory();
            if (const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile); ! self.createSymbolicLink (downloader::ownProgram(), true))
                self.copyFileTo (downloader::ownProgram());
            // (Windows without the right to make links: the page then shows "Not installed")
            downloader::setEnvForCheck ("LYNX_FAKE_DOWNLOADER", "ok"); // (the version query answers as the downloader)
            Backed page (downloader::makeSettingsPage());
            page.setSize (760, 420);
            show (page);
            settle (2500); // (the version query)
            both (page, "settings-installed");
            downloader::setEnvForCheck ("LYNX_FAKE_DOWNLOADER", {});
        }
        // the panel while a page downloads, and the tune offer's notice
        {
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            auto panel = analysesample::makePanel (offline, {});
            show (*panel);
            // (LYNX itself as the downloader, through a custom path: no link needed, no consent window)
            auto st2 = downloader::loadSettings();
            st2.customPath = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName().toStdString();
            st2.consent = true;
            downloader::saveSettings (st2);
            downloader::answerConsentForCheck (1);
            downloader::setEnvForCheck ("LYNX_FAKE_DOWNLOADER", "hang");
            analysesample::setLinkFolderForCheck (folder.getChildFile ("Downloaded"));
            analysesample::setLinkForCheck (*panel, "https://example.org/beats/page");
            analysesample::pressForCheck (*panel, "get");
            settle (1500);
            both (*panel, "panel-downloading");
            analysesample::pressForCheck (*panel, "get");
            settle (500);
            downloader::setEnvForCheck ("LYNX_FAKE_DOWNLOADER", {});
            downloader::answerConsentForCheck (-1);
            analysesample::setLinkFolderForCheck ({});
        }
        {
            ui::Notice n;
            n.text = tr ("{0} on the sample's mixer track can follow its key: Key {1}, Scale {2}", { "LYNX Tune", "A", tr ("Minor") });
            n.actionText = tr ("Set key");
            n.action = [] {};
            auto card = ui::makeNoticeCard (n);
            show (*card);
            both (*card, "tune-offer");
        }
        downloader::setFoldersForCheck ({});
        folder.deleteRecursively();
#endif
        return result == "OK";
    }

    // LYNX --round190xalive <link> <report> (round 190xa, by hand, needs the network): the whole way with the real
    // downloader in a folder of its own: Install from its official GitHub release (checksum checked), the panel's Get on
    // `link` (a public-domain / CC page), the analysis. Never in --selftest or CI.
    bool runRound190xaLive (const juce::String& link, const juce::File& report)
    {
        using namespace lynx;
        juce::String log;
        bool ok = false;
#if (JUCE_LINUX || JUCE_WINDOWS) && LYNX_DOWNLOADER
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        auto folder = report.getParentDirectory().getChildFile ("live190xa");
        folder.createDirectory();
        downloader::setFoldersForCheck (folder.getChildFile ("profile"));
        analysesample::setLinkFolderForCheck (folder.getChildFile ("Downloaded"));
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto error = downloader::installBlocking();
        const auto st = downloader::loadSettings();
        log << "install: " << (error.isEmpty() ? juce::String ("OK") : error) << " tag=" << juce::String (st.installedTag) << " in "
            << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1) << " s, " << downloader::ownProgram().getFullPathName()
            << " (" << juce::String (downloader::ownProgram().getSize() / 1048576.0, 1) << " MB)\n";
        log << "version: " << downloader::queryVersion (downloader::ownProgram()) << "\n";
        if (error.isEmpty())
        {
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            auto panel = analysesample::makePanel (offline, {});
            downloader::answerConsentForCheck (1);
            analysesample::setLinkForCheck (*panel, link);
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            analysesample::pressForCheck (*panel, "get");
            const auto field = [] (const juce::String& state, const juce::String& name) {
                return state.fromFirstOccurrenceOf (";" + name + "=", false, false).upToFirstOccurrenceOf (";", false, false);
            };
            for (int t = 0; t < 600000; t += 50)
            {
                settle (50);
                const auto s = analysesample::panelState (*panel);
                if (analysesample::panelReady (*panel))
                    break;
                // (an error: nothing runs, no file is analysed)
                if (t > 3000 && field (s, "fetching") == "0" && ! s.contains ("file=") && ! juce::ModalComponentManager::getInstance()->getNumModalComponents())
                    break;
            }
            const auto state = analysesample::panelState (*panel);
            log << "get: " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t1) / 1000.0, 1) << " s\n" << state << "\n";
            ok = analysesample::panelReady (*panel) && field (state, "bpm").getDoubleValue() > 0.0;
            for (const auto& f : folder.getChildFile ("Downloaded").findChildFiles (juce::File::findFiles, false))
                log << "saved: " << f.getFileName() << " (" << f.getSize() << " bytes)\n";
            downloader::answerConsentForCheck (-1);
            panel.reset();
        }
        downloader::setFoldersForCheck ({});
        analysesample::setLinkFolderForCheck ({});
#else
        juce::ignoreUnused (link);
        log << "not in this build\n";
#endif
        report.replaceWithText (log + "round190xalive=" + (ok ? "OK" : "FAILED") + "\n");
        return ok;
    }
#endif
