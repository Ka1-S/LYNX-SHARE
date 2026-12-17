    // Round 190zu (ledger M-memory:6.0:a7498f, "no long-session memory growth test"): LYNX --memsoak <project> <report>
    // [minutes] [block]. The real main window with the project open, the live engine playing it on the stand-in device
    // (callbacks of `block` samples at 48 kHz from the device's own thread, paced near real time), for `minutes` (default
    // 30) of wall time. A session's routine runs through it: every 60 s an undoable edit (a channel's volume nudged) and
    // its undo, a stop and a new Play from a seek, the views repainting as they do while playing; every 180 s a save of
    // the project to the report's folder. Every 15 s one line: the process's resident memory, its private heap in use
    // (glibc's mallinfo2; Linux only: elsewhere the lines read 0), the sample cache, the undo steps. After a warm-up of a
    // fifth of the run (at least 2 min) the growth is a least-squares slope per minute; result=OK when the heap grows less
    // than 0.25 MB / min and the resident memory less than 1 MB / min (a leak of one block-sized buffer per callback
    // would be ~170 MB / min; one per repaint ~10 MB / min).
    struct MemSoak190zuSample
    {
        double minute = 0.0, residentMb = 0.0, heapMb = 0.0, cacheMb = 0.0;
        int undoSteps = 0;
    };
    static MemSoak190zuSample memSoak190zuNow (double minute, const lynx::AudioEngine& e)
    {
        MemSoak190zuSample s;
        s.minute = minute;
#if JUCE_LINUX
        for (const auto& line : juce::StringArray::fromLines (juce::File ("/proc/self/status").loadFileAsString()))
            if (line.startsWith ("VmRSS:"))
                s.residentMb = line.fromFirstOccurrenceOf (":", false, false).trim().getDoubleValue() / 1024.0;
 #if defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 33))
        const auto m = mallinfo2();
        s.heapMb = (double) m.uordblks / 1048576.0;
 #endif
#endif
        s.cacheMb = (double) lynx::SampleLibrary::memoryUse().sampleBytes / 1048576.0;
        s.undoSteps = e.getHistoryPosition();
        return s;
    }
    // least-squares slope (MB per minute) of `value` over the samples from `fromMinute`
    static double memSoak190zuSlope (const std::vector<MemSoak190zuSample>& v, double fromMinute, double MemSoak190zuSample::*value)
    {
        double n = 0.0, sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
        for (const auto& s : v)
            if (s.minute >= fromMinute)
            {
                n += 1.0;
                sx += s.minute;
                sy += s.*value;
                sxx += s.minute * s.minute;
                sxy += s.minute * s.*value;
            }
        const auto d = n * sxx - sx * sx;
        return n >= 3.0 && d > 0.0 ? (n * sxy - sx * sy) / d : 0.0;
    }
    struct MemSoak190zu final : juce::Timer
    {
        LynxApplication& app;
        juce::File report;
        double minutes = 30.0, started = 0.0, lastSample = -1.0e9, lastEdit = 0.0, lastSave = 0.0;
        std::vector<MemSoak190zuSample> samples;
        int edits = 0, saves = 0, restarts = 0, saveErrors = 0;
        double saveMsMax = 0.0;
        juce::String log;
        MemSoak190zu (LynxApplication& a, juce::File r, double m) : app (a), report (std::move (r)), minutes (m) {}
        void timerCallback() override
        {
            auto& e = *app.engine;
            const auto now = juce::Time::getMillisecondCounterHiRes();
            if (started == 0.0)
            {
                started = lastEdit = lastSave = now;
                e.play();
            }
            const auto minute = (now - started) / 60000.0;
            if (! e.getTransport().playing.load())
            {
                ++restarts; // (the song's end: Play again from the top)
                e.seek (0.0);
                e.play();
            }
            if (now - lastSample >= 15000.0)
            {
                lastSample = now;
                samples.push_back (memSoak190zuNow (minute, e));
                const auto& s = samples.back();
                log << juce::String (s.minute, 2) << " min: resident " << juce::String (s.residentMb, 1) << " MB, heap "
                    << juce::String (s.heapMb, 1) << " MB, sample cache " << juce::String (s.cacheMb, 1) << " MB, undo steps "
                    << s.undoSteps << "\n";
            }
            if (now - lastEdit >= 60000.0 && ! e.getSong().channels.empty())
            {
                lastEdit = now;
                ++edits;
                const auto which = (std::size_t) edits % e.getSong().channels.size();
                e.editSong ([which] (lynx::Song& s) { s.channels[which].volume = std::min (1.25f, s.channels[which].volume * 0.999f); });
                e.undo();
                e.stop();
                e.seek ((double) ((edits * 7) % 16) * (double) lynx::ppq * 4.0); // (past the song's end: it stops, then Play again from the top)
                e.play();
            }
            if (now - lastSave >= 180000.0)
            {
                lastSave = now;
                ++saves;
                juce::String error;
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                if (! lynx::ProjectFile::save (e.getSong(), report.getSiblingFile ("memsoak190zu-save.lynx"), error))
                    ++saveErrors;
                saveMsMax = std::max (saveMsMax, juce::Time::getMillisecondCounterHiRes() - t0);
            }
            if (minute >= minutes)
            {
                stopTimer();
                e.stop();
                finish();
            }
        }
        void finish()
        {
            const auto warm = std::max (2.0, minutes / 5.0);
            const auto heap = memSoak190zuSlope (samples, warm, &MemSoak190zuSample::heapMb);
            const auto rss = memSoak190zuSlope (samples, warm, &MemSoak190zuSample::residentMb);
            const auto cache = memSoak190zuSlope (samples, warm, &MemSoak190zuSample::cacheMb);
            const auto ok = samples.size() >= 6 && heap < 0.25 && rss < 1.0;
            juce::String text;
            text << "memsoak190zu: " << juce::String (minutes, 1) << " min, " << (int) samples.size() << " samples, " << edits
                 << " edit + undo + stop / seek / play, " << saves << " saves (max " << juce::String (saveMsMax, 1) << " ms, "
                 << saveErrors << " errors), " << restarts << " restarts at the song's end\n";
            text << "growth after " << juce::String (warm, 1) << " min (MB / min): heap " << juce::String (heap, 4) << ", resident "
                 << juce::String (rss, 4) << ", sample cache " << juce::String (cache, 4) << "\n";
            if (! samples.empty())
                text << "first / last: resident " << juce::String (samples.front().residentMb, 1) << " -> " << juce::String (samples.back().residentMb, 1)
                     << " MB, heap " << juce::String (samples.front().heapMb, 1) << " -> " << juce::String (samples.back().heapMb, 1) << " MB\n";
            text << log;
            text << "result=" << (ok ? "OK" : "GROWS") << "\n";
            report.replaceWithText (text);
            report.getSiblingFile ("memsoak190zu-save.lynx").deleteFile();
            app.engine->closeStandInDevice();
            app.setApplicationReturnValue (ok ? 0 : 1);
            app.quit();
        }
    };
    std::unique_ptr<MemSoak190zu> memSoak190zu;
    void runMemSoak190zu (const juce::File& project, const juce::File& report, double minutes, int block)
    {
        startupOptions = lynx::StartupOptions::load();
        engine = std::make_unique<lynx::AudioEngine>();
        lynx::videoview::install (*engine);
        crashEngine = engine.get();
        createMainWindow();
        mainWindow->reveal();
        juce::String error;
        auto ok = false;
        if (project.hasFileExtension ("flp;als;flm;band;blx;mmp;mmpz"))
            ok = engine->importFlpFile (project, error);
        else if (auto song = lynx::ProjectFile::load (project, error))
        {
            engine->setSong (std::move (*song));
            ok = true;
        }
        if (ok && engine->getDeviceManager().getCurrentAudioDevice() == nullptr)
        {
            // (paced: the device sleeps ~the block's duration between callbacks, so the session runs near real time)
            const auto pauseMs = std::max (1, (int) std::floor (block * 1000.0 / 48000.0));
            if (const auto e = engine->openStandInDevice (48000.0, block, {}, pauseMs); e.isNotEmpty())
            {
                ok = false;
                error = "stand-in device: " + e;
            }
        }
        if (! ok)
        {
            report.replaceWithText ("project: " + project.getFullPathName() + "\nresult=ERROR " + error + "\n");
            setApplicationReturnValue (1);
            quit();
            return;
        }
        memSoak190zu = std::make_unique<MemSoak190zu> (*this, report, minutes);
        memSoak190zu->startTimer (250);
    }

    // Round 190zu (ledger E-streaming:4.0:63a8b0, "underruns from disk never measured"): LYNX --coldstream <project>
    // <report> [block] [seconds]. Linux. The sample cache's decoded copies (cache/LYNX-cache/*.pcm, memory-mapped by the
    // sample library; their pages are read when they play) are dropped from the system's page cache
    // (posix_fadvise DONTNEED, no root needed) before the project opens; then the live engine plays the project on the
    // stand-in device, paced at real time, at once (`cold`), and once more from the top (`warm`: the pages are in
    // memory now), `seconds` (20) each. Per pass: callbacks, callbacks over their deadline / near it (core/RtStats.h),
    // the highest load, late device calls, and the process's major page faults (pages read from the disk). A run with
    // no cache files yet makes them (run it twice). LYNX_COLD=0: no page-cache drop (both passes warm).
    static juce::String coldStream190zu (const juce::File& project, int block, double seconds)
    {
        juce::String text;
        const auto folder = lynx::SampleLibrary::cacheFolder();
        int dropped = 0;
        juce::int64 droppedBytes = 0;
#if JUCE_LINUX
        if (juce::SystemStats::getEnvironmentVariable ("LYNX_COLD", "1") != "0")
            for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, "*.pcm"))
                if (const auto fd = ::open (f.getFullPathName().toRawUTF8(), O_RDONLY); fd >= 0)
                {
                    ::fdatasync (fd);
                    if (::posix_fadvise (fd, 0, 0, POSIX_FADV_DONTNEED) == 0)
                    {
                        ++dropped;
                        droppedBytes += f.getSize();
                    }
                    ::close (fd);
                }
#endif
        text << "cache folder " << folder.getFullPathName() << ": " << dropped << " decoded copies dropped from the page cache ("
             << juce::String ((double) droppedBytes / 1048576.0, 1) << " MB)\n";
        lynx::AudioEngine live (false);
        const auto pauseMs = std::max (1, (int) std::floor (block * 1000.0 / 48000.0));
        if (const auto e = live.openStandInDevice (48000.0, block, {}, pauseMs); e.isNotEmpty())
            return "result=ERROR stand-in device: " + e + "\n";
        juce::String error;
        auto ok = false;
        if (project.hasFileExtension ("flp;als;flm;band;blx;mmp;mmpz"))
            ok = live.importFlpFile (project, error);
        else if (auto song = lynx::ProjectFile::load (project, error))
        {
            live.setSong (std::move (*song));
            ok = true;
        }
        if (! ok)
        {
            live.closeStandInDevice();
            return "result=ERROR " + error + "\n";
        }
        const auto pump = [&live] (double ms) {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            while (juce::Time::getMillisecondCounterHiRes() - start < ms)
            {
                live.timerCallbackForTests();
                juce::Thread::sleep (10);
            }
        };
        pump (300.0); // (the rack built; no more: the cache's own check thread would read the copies)
        const auto majorFaults = [] {
#if JUCE_LINUX
            rusage u {};
            ::getrusage (RUSAGE_SELF, &u);
            return (long) u.ru_majflt;
#else
            return 0L;
#endif
        };
        for (const auto* pass : { "cold", "warm" })
        {
            const auto before = live.getRtStats().snapshot();
            const auto faults = majorFaults();
            live.seek (0.0);
            live.play();
            pump (seconds * 1000.0);
            live.stop();
            pump (200.0);
            const auto after = live.getRtStats().snapshot();
            text << pass << " (" << block << " samples): " << (int) (after.callbacks - before.callbacks) << " callbacks, "
                 << (int) (after.overBudget - before.overBudget) << " over the deadline, " << (int) (after.nearBudget - before.nearBudget)
                 << " near it, " << (int) (after.lateCalls - before.lateCalls) << " late device calls, max load "
                 << juce::String (after.maxLoad, 3) << " (since the start), major page faults " << (majorFaults() - faults) << "\n";
        }
        live.closeStandInDevice();
        return text + "result=OK\n";
    }
