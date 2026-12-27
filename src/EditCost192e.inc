    // Round 192e, a measurement only (never merged): the instructions of one edit through editSong and publishSong.
    //   LYNX --editcost192e project.(flp|lynx) report.txt
    static long long instructions192e (bool reset)
    {
       #if JUCE_LINUX
        static const int fd = [] {
            perf_event_attr a {};
            a.type = PERF_TYPE_HARDWARE;
            a.size = sizeof (a);
            a.config = PERF_COUNT_HW_INSTRUCTIONS;
            a.exclude_kernel = 1;
            a.exclude_hv = 1;
            return (int) syscall (SYS_perf_event_open, &a, 0, -1, -1, 0);
        }();
        if (reset && fd >= 0)
            ioctl (fd, PERF_EVENT_IOC_RESET, 0);
        long long v = -1;
        return fd >= 0 && ::read (fd, &v, sizeof (v)) == (ssize_t) sizeof (v) ? v : -1;
       #else
        juce::ignoreUnused (reset);
        return -1;
       #endif
    }
    void runEditCost192e (const juce::File& project, const juce::File& report)
    {
        engine = std::make_unique<lynx::AudioEngine> (true, 0);
        engine->getDeviceManager().closeAudioDevice();
        juce::String error, text;
        if (project.hasFileExtension ("flp"))
            engine->importFlpFile (project, error);
        else if (auto song = lynx::ProjectFile::load (project, error))
            engine->setSong (std::move (*song));
        const auto& s0 = engine->getSong();
        int audio = -1, pattern = -1, audios = 0;
        for (int i = 0; i < (int) s0.playlist.size(); ++i)
        {
            const auto kind = std::as_const (s0).playlist[(std::size_t) i].kind;
            audios += kind == lynx::ClipKind::audio;
            if (kind == lynx::ClipKind::audio && audio < 0) audio = i;
            if (kind == lynx::ClipKind::pattern && pattern < 0) pattern = i;
        }
        text << project.getFileName() << ": " << (int) s0.channels.size() << " channels, " << (int) s0.playlist.size() << " clips, " << audios << " of them audio " << error << "\n";
        const auto measure = [&] (const char* what, const std::function<void (lynx::Song&, int)>& edit) {
            std::vector<long long> n;
            for (int k = 0; k < 45; ++k)
            {
                engine->dispatchPendingMessages();
                instructions192e (true);
                engine->editSong ([&] (lynx::Song& s) { edit (s, k); });
                if (const auto v = instructions192e (false); k >= 5)
                    n.push_back (v);
            }
            std::sort (n.begin(), n.end());
            text << what << ": median " << juce::String (n[n.size() / 2]) << ", least " << juce::String (n.front()) << ", most " << juce::String (n.back()) << "\n";
        };
        measure ("a pattern's colour (the Playlist untouched)", [] (lynx::Song& s, int k) { s.patterns[0].colour = 0xff000000u + (unsigned) k; });
        measure ("a channel's name (the Playlist untouched)", [] (lynx::Song& s, int k) { s.channels.edit()[0].name = "n" + std::to_string (k % 10); });
        if (audio >= 0)
            measure ("an audio clip moved", [audio] (lynx::Song& s, int k) { s.playlist.edit()[(std::size_t) audio].start += k % 2 == 0 ? 240 : -240; });
        if (pattern >= 0)
            measure ("a pattern clip moved", [pattern] (lynx::Song& s, int k) { s.playlist.edit()[(std::size_t) pattern].start += k % 2 == 0 ? 240 : -240; });
        report.replaceWithText (text + "result=OK\n");
        engine.reset();
        quit();
    }
