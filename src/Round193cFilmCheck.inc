    // Round 193c (found with #404): a film that was missing, still being copied or on a drive that is gone. Before, what was read
    // of it the first time was kept until LYNX was restarted, and the video window asked the disk 60 times a second.
    // Included in the app class of Main.cpp; --round193cfilmtest <report> [<folder for the made files>] (needs the event loop and
    // ffmpeg; without ffmpeg it says so, and with LYNX_NEEDS_FFMPEG=1 that is an error).
    //  K1. The video window is open and its film is missing: it says so. The film is copied there slowly (its first half can't be
    //      read by anything): its picture shows. The same for the Video player.
    //  K2. A film that can be read half copied (.ts), growing: its sound is whole in the end, for playing and for an export.
    //  K3. An export first finds no film, then half of it, then all of it.
    //  K4. A film on a drive that is gone, in the window and the player: the event loop goes on. (Its folder is called "gone
    //      drive": tests/round/film193c.sh makes every look into it take 2 s, and counts who looks.)
    //  K5. An export of a film nobody has read yet has its sound.
    //  With LYNX_DEAD_DRIVE=1 (2: these alone; film193c.sh: no look into "dead drive" ever ends, nor into "dying drive" once its switch is there):
    //  K6. The window, the player and the project on such a drive are closed without waiting; also when it dies while its film
    //      is shown.
    //  K7. An export that waits for such a drive ends with Cancel.
    //  K8. LYNX ends with that window still open (film193c.sh measures it).
    struct Round193cFilm final : private juce::Timer
    {
        struct Step
        {
            juce::String what;
            double limit = 0.0; // seconds
            std::function<void()> begin;
            std::function<bool()> right; // asked every 100 ms; nullptr: just wait `limit`
            std::function<juce::String()> detail;
        };
        Round193cFilm (juce::File f, std::function<void (juce::String, bool)> d) : folder (std::move (f)), done (std::move (d))
        {
            using namespace lynx;
            engine.setSong (Song::makeDefault());
            videoview::install (engine);
            whole = folder.getChildFile ("whole.mp4");
            grows = folder.getChildFile ("whole.ts");
            const juce::String made = "-v error -nostdin -y -f lavfi -i color=c=0x5a5a5a:s=320x180:r=25:d=16 -f lavfi -i sine=frequency=440:sample_rate=48000:duration=16 -pix_fmt yuv420p -g 25 -shortest ";
            for (const auto& f2 : { whole, grows })
                say (ffmpeg (made + "\"" + f2.getFullPathName() + "\"") && f2.getSize() > 1000, "K a film was made: " + f2.getFileName(), juce::String (f2.getSize()) + " bytes");
            plan();
            last = juce::Time::getMillisecondCounterHiRes();
            startTimer (10);
        }

    private:
        static bool ffmpeg (const juce::String& args)
        {
            juce::ChildProcess p;
            juce::StringArray all;
            all.addTokens (args, " ", "\"");
            for (auto& a : all)
                a = a.unquoted();
            all.insert (0, lynx::findFfmpeg().getFullPathName());
            if (! p.start (all, juce::ChildProcess::wantStdErr))
                return false;
            p.readAllProcessOutput();
            p.waitForProcessToFinish (120000);
            return p.getExitCode() == 0;
        }
        void say (bool ok, const juce::String& what, const juce::String& detail = {})
        {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            good = good && ok;
        }
        void sayCpu()
        {
           #if ! JUCE_WINDOWS // (std::clock is the wall's time there)
            log << "note K1 processor time of LYNX with a missing film: " << juce::String ((double) (std::clock() - cpu) / CLOCKS_PER_SEC * 100.0, 1) << " ms per second\n";
           #endif
        }
        // the first `part` of a film, as far as a copy of it has come
        static void copied (const juce::File& from, const juce::File& to, double part)
        {
            juce::MemoryBlock all;
            from.loadFileAsData (all);
            to.getParentDirectory().createDirectory();
            juce::FileOutputStream out (to); // (it grows in its place, as a copy does)
            const auto there = (size_t) std::max<juce::int64> (0, out.getPosition());
            const auto want = (size_t) ((double) all.getSize() * part);
            if (want > there)
                out.write (static_cast<const char*> (all.getData()) + there, want - there);
        }
        static float light (juce::Component& c)
        {
            const auto image = c.createComponentSnapshot ({ c.getWidth() / 2, c.getHeight() / 5, 4, 4 }); // (a message is in the middle)
            return image.isValid() ? image.getPixelAt (1, 1).getBrightness() : -1.0f;
        }
        juce::DocumentWindow* window() const
        {
            for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
                if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::TopLevelWindow::getTopLevelWindow (i)); w != nullptr && w->getName().startsWith ("K film"))
                    return w;
            return nullptr;
        }
        float windowLight() const { auto* w = window(); return w != nullptr && w->getContentComponent() != nullptr ? light (*w->getContentComponent()) : -1.0f; }
        static bool grey (float l) { return l > 0.25f && l < 0.45f; }
        void open (const juce::File& film)
        {
            using namespace lynx;
            Song s = Song::makeDefault();
            s.mode = PlayMode::song;
            s.videoTracks.resize (1);
            s.videoTracks[0].name = "K film";
            VideoClip clip;
            clip.path = film.getFullPathName().toStdString();
            clip.length = clip.duration = 16.0;
            s.videoTracks[0].clips.push_back (clip);
            video::Settings v;
            v.path = clip.path;
            ChannelDef c;
            c.instrument = InstrumentKind::videoplayer;
            c.pluginState = video::write (v);
            s.channels.push_back (c);
            const auto channel = (int) s.channels.size() - 1;
            engine.setSong (s);
            engine.getTransport().positionTicks.store (4.0 * ppq);
            videotracks::showWindow (engine, 0);
            player = makeVideoPlayerEditor (engine, [channel] (Song& song) { return channel < (int) song.channels.size() ? &song.channels[(size_t) channel] : nullptr; }, channel);
            player->setVisible (true);
        }
        void close()
        {
            player = nullptr;
            if (auto* w = window())
                w->closeButtonPressed();
        }
        juce::String lights() const { return "window " + juce::String (windowLight(), 2) + ", player " + juce::String (player != nullptr ? light (*player) : -1.0f, 2); }
        static double sound (const juce::File& film, bool wait)
        {
            const auto t = lynx::media::provideTrack (film.getFullPathName().toStdString(), wait);
            return t != nullptr ? (double) t->frames() / t->rate : 0.0;
        }
        // an export of a song with nothing but this film's sound, on a thread as the Export window's; Cancel after `cancelMs` (0: none)
        void startExport (const juce::File& film, double cancelMs)
        {
            using namespace lynx;
            Song s = Song::makeDefault();
            s.playlist.clear();
            s.mode = PlayMode::song;
            video::Settings v;
            v.path = film.getFullPathName().toStdString();
            ChannelDef c;
            c.instrument = InstrumentKind::videoplayer;
            c.pluginState = video::write (v);
            s.channels = { c };
            Clip bar; // (so that the song is 4 s long)
            bar.length = 8 * ppq;
            s.playlist.push_back (bar);
            s.bpm = 120.0;
            exportopts::Options o;
            job = std::make_unique<ExportJob> (s, o, folder.getChildFile ("sound.wav"));
            result = std::make_shared<Export>();
            std::thread ([r = result, j = job.get(), cancelMs] {
                const auto start = juce::Time::getMillisecondCounterHiRes();
                juce::String error;
                const auto ok = j->run ([&] (double) {
                    const auto now = juce::Time::getMillisecondCounterHiRes();
                    if (cancelMs <= 0.0 || now - start < cancelMs)
                        return true;
                    if (r->cancelledAt == 0.0)
                        r->cancelledAt = now;
                    return false;
                }, error);
                r->endedAt = juce::Time::getMillisecondCounterHiRes();
                r->written = ok;
                r->done = true;
            }).detach();
        }
        static juce::String seconds (double s) { return juce::String (s, 1) + " s of sound"; }

        void plan()
        {
            const auto back = folder.getChildFile ("put back.mp4"), growing = folder.getChildFile ("growing.ts"), exported = folder.getChildFile ("exported.ts"),
                       gone = folder.getChildFile ("gone drive").getChildFile ("film.mp4");
            for (const auto& f : { back, growing, exported })
                f.deleteFile();
            const auto both = [this] { return grey (windowLight()) && player != nullptr && grey (light (*player)); };
            const auto dark = [this] { return window() != nullptr && ! grey (windowLight()) && ! grey (light (*player)); };
            // K1
            steps.push_back ({ "", 1.0, [this, back] { open (back); }, {}, {} });
            steps.push_back ({ "", 10.0, [this] { cpu = std::clock(); }, {}, {} });
            steps.push_back ({ "K1 the film is missing: no picture", 1.0, [this] { sayCpu(); }, dark, [this] { return lights(); } });
            steps.push_back ({ "", 2.5, [this, back] { copied (whole, back, 0.5); }, {}, {} });
            steps.push_back ({ "K1 half of it is there: no picture", 1.0, {}, dark, [this] { return lights(); } });
            steps.push_back ({ "K1 all of it is there: its picture shows in both, without a restart", 20.0, [this, back] { copied (whole, back, 1.0); }, both, [this] { return lights(); } });
            steps.push_back ({ "", 1.0, [this] { close(); }, {}, {} });
            // K2 (the window of the project's film asks once a second; here the provider is asked as the instrument does)
            steps.push_back ({ "K2 the first part of a growing film has sound", 20.0, [this, growing] { copied (grows, growing, 0.4); }, [growing] { return sound (growing, false) > 1.0; }, [growing] { return seconds (sound (growing, false)); } });
            for (const auto part : { 0.5, 0.6, 0.7, 0.8, 0.9 })
                steps.push_back ({ "", 0.6, [this, growing, part] { copied (grows, growing, part); }, {}, {} });
            steps.push_back ({ "K2 copied to the end: its sound is whole", 25.0, [this, growing] { copied (grows, growing, 1.0); }, [growing] { return sound (growing, false) > 15.5; }, [growing] { return seconds (sound (growing, false)); } });
            // K3
            steps.push_back ({ "K3 an export without the film: no sound", 1.0, {}, [exported] { return sound (exported, true) == 0.0; }, {} });
            steps.push_back ({ "K3 an export with half the film", 1.0, [this, exported] { copied (grows, exported, 0.4); }, [exported] { return sound (exported, true) > 1.0; }, [exported] { return seconds (sound (exported, true)); } });
            steps.push_back ({ "K3 an export with the film: its sound is whole", 1.0, [this, exported] { copied (grows, exported, 1.0); }, [exported] { return sound (exported, true) > 15.5; }, [exported] { return seconds (sound (exported, true)); } });
            // K4
            steps.push_back ({ "", 0.5, [this] { longest = 0.0; }, {}, {} });
            steps.push_back ({ "", 8.0, [this, gone] { open (gone); }, {}, {} });
            steps.push_back ({ "K4 a drive that is gone: the event loop never waits a second for it", 0.0, {}, [this] { return window() != nullptr && longest < 1000.0; }, [this] { return "longest wait " + juce::String (longest, 0) + " ms"; } });
            steps.push_back ({ "", 1.0, [this] { close(); }, {}, {} });
            // K5
            const auto unread = folder.getChildFile ("unread.ts");
            unread.deleteFile();
            steps.push_back ({ "K5 an export of a film nobody has read yet has its sound", 60.0, [this, unread] { copied (grows, unread, 1.0); startExport (unread, 0.0); },
                               [this] { return result->done && result->written && job->getPeak() > 0.02f; }, [this] { return juce::String (result->written ? "written" : "not written") + ", peak " + juce::String (job->getPeak(), 3); } });
            const auto deadDrive = juce::SystemStats::getEnvironmentVariable ("LYNX_DEAD_DRIVE", {});
            if (deadDrive != "1" && deadDrive != "2")
                return;
            if (deadDrive == "2") // (K6 to K8 alone)
                steps.clear();
            // K6
            const auto dead = folder.getChildFile ("dead drive").getChildFile ("film.mp4"), dying = folder.getChildFile ("dying drive").getChildFile ("film.mp4"), dies = folder.getChildFile ("it died");
            dies.deleteFile();
            const auto quick = [this] { return longest < 1000.0; };
            const auto wait = [this] { return "longest wait " + juce::String (longest, 0) + " ms"; };
            steps.push_back ({ "", 2.0, [this, dead] { longest = 0.0; open (dead); }, {}, {} });
            steps.push_back ({ "", 1.0, [this] { close(); }, {}, {} });
            steps.push_back ({ "", 1.0, [this] { engine.setSong (lynx::Song::makeDefault()); }, {}, {} });
            steps.push_back ({ "K6 a drive that never answers: opening and closing the window, the player and the project", 0.0, {}, [this, quick] { return window() == nullptr && quick(); }, wait });
            steps.push_back ({ "K6 a film on a drive that will die shows", 20.0, [this, dying] { copied (whole, dying, 1.0); open (dying); }, both, [this] { return lights(); } });
            steps.push_back ({ "", 3.0, [this, dies] { longest = 0.0; dies.create(); engine.getTransport().positionTicks.store (12.0 * lynx::ppq); }, {}, {} });
            steps.push_back ({ "", 1.0, [this] { close(); }, {}, {} });
            steps.push_back ({ "K6 the drive died while its film was shown: the window and the player still close at once", 0.0, {}, [this, quick] { return window() == nullptr && quick(); }, wait });
            // K7
            steps.push_back ({ "K7 an export that waits for a drive that never answers ends with Cancel", 10.0, [this, dead] { longest = 0.0; startExport (dead, 1500.0); },
                               [this, quick] { return result->done && ! result->written && result->cancelledAt > 0.0 && result->endedAt - result->cancelledAt < 1000.0 && quick(); },
                               [this, wait] { return result->done ? "it ended " + juce::String (result->endedAt - result->cancelledAt, 0) + " ms after Cancel, " + wait() : juce::String ("it still runs"); } });
            // K8
            steps.push_back ({ "", 1.5, [this, dead] { open (dead); staysOpen = true; }, {}, {} });
        }

        void timerCallback() override
        {
            const auto now = juce::Time::getMillisecondCounterHiRes();
            longest = std::max (longest, now - last);
            last = now;
            if (at >= steps.size())
            {
                stopTimer();
                juce::MessageManager::callAsync ([d = done, l = log, g = good] { d (l, g); }); // (it may delete this)
                return;
            }
            const auto& s = steps[at];
            if (! begun)
            {
                begun = true;
                since = asked = now;
                if (s.begin)
                    s.begin();
                return;
            }
            if (s.right == nullptr)
            {
                if (now - since >= s.limit * 1000.0)
                    next();
                return;
            }
            if (now - asked < 100.0)
                return;
            asked = now;
            const auto right = s.right();
            if (! right && now - since < s.limit * 1000.0)
                return;
            say (right, s.what, (s.detail ? s.detail() + ", " : juce::String()) + "after " + juce::String (now - since, 0) + " ms");
            next();
        }
        void next()
        {
            begun = false;
            ++at;
        }

        juce::File folder, whole, grows;
        std::function<void (juce::String, bool)> done;
        juce::String log;
        bool good = true, begun = false;
        std::vector<Step> steps;
        size_t at = 0;
        double last = 0.0, longest = 0.0, since = 0.0, asked = 0.0;
        std::clock_t cpu = 0;
        struct Export
        {
            std::atomic<bool> done { false }, written { false };
            std::atomic<double> cancelledAt { 0.0 }, endedAt { 0.0 };
        };
        std::shared_ptr<Export> result;
        std::unique_ptr<lynx::ExportJob> job;
        lynx::AudioEngine engine { false };
        std::unique_ptr<juce::Component> player;

    public:
        bool staysOpen = false; // (K8: the app ends with the window open, and this with it)
    };
    std::unique_ptr<Round193cFilm> round193cFilm; // (while it runs)

    // `folder` keeps the made films
    void round193cFilmCheck (const juce::File& folder, std::function<void (juce::String, bool)> done)
    {
        if (! lynx::findFfmpeg().existsAsFile())
        {
            const auto needed = juce::SystemStats::getEnvironmentVariable ("LYNX_NEEDS_FFMPEG", {}) == "1";
            done (needed ? "FAIL K this system has no ffmpeg (LYNX_NEEDS_FFMPEG)\n" : "note K was left out: this system has no ffmpeg\n", ! needed);
            return;
        }
        folder.createDirectory();
        round193cFilm = std::make_unique<Round193cFilm> (folder, [this, done] (const juce::String& log, bool ok) {
            if (! round193cFilm->staysOpen)
            {
                round193cFilm = nullptr;
                lynx::video::setAudioProvider (nullptr);
            }
            done (log, ok);
        });
    }
