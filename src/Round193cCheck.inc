    // Round 193c (issue #548): Tools › Convert audio files...
    // LYNX --round193cshot <prefix> [--shot-scale 1.5 --shot-suffix @150]: the window empty, filled, at work and finished,
    // offscreen; writes <prefix>-<empty|list|running|done>.png. Included in the app class of Main.cpp (savePng).
    void runRound193cShot (const juce::String& prefix)
    {
        using namespace lynx;
        using convert::State;
        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Drum recordings");
        auto row = [&root] (const char* file, const char* format, double seconds, State state, float progress, const char* target, const juce::String& note = {}) {
            convert::Row r;
            r.source = root.getChildFile (juce::CharPointer_UTF8 (file));
            r.root = root;
            r.format = juce::CharPointer_UTF8 (format);
            r.seconds = seconds;
            r.state = state;
            r.progress = progress;
            r.target = juce::CharPointer_UTF8 (target);
            r.note = note;
            return r;
        };
        std::vector<convert::Row> work {
            row ("Kick 01.wav", "WAV, 24 bit, 48 kHz, stereo", 0.8, State::done, 1.0f, "Kick 01.flac"),
            row ("Snare tight.wav", "WAV, 24 bit, 48 kHz, stereo", 0.6, State::done, 1.0f, "Snare tight (2).flac"),
            row ("Room mics long take.aif", "AIFF, 24 bit, 96 kHz, stereo", 5421.0, State::running, 0.42f, "Room mics long take.flac"),
            row ("\xe3\x82\xb7\xe3\x83\xb3\xe3\x83\x90\xe3\x83\xab.wav", "WAV, 32 bit float, 44.1 kHz, stereo", 3.2, State::running, 0.81f, "\xe3\x82\xb7\xe3\x83\xb3\xe3\x83\x90\xe3\x83\xab.flac"),
            row ("Hat (broken download).wav", "WAV", 0.0, State::failed, 0.0f, "", tr ("The file is damaged or cut short")),
            row ("Tom low.ogg", "Ogg Vorbis, 44.1 kHz, mono", 1.4, State::waiting, 0.0f, "Tom low.flac"),
            row ("Overheads take with a very long descriptive file name, second microphone pair.mp3", "MP3, 320 kbps, 44.1 kHz, stereo", 212.0, State::waiting, 0.0f,
                 "Overheads take with a very long descriptive file name, second microphone pair.flac"),
            row ("Shaker.opus", "Opus, 48 kHz, stereo", 12.0, State::waiting, 0.0f, "Shaker.flac"),
        };
        auto listed = work, over = work;
        for (auto& r : listed)
        {
            r.target = r.target.replace (".flac", ".mp3");
            if (r.state != State::failed)
                r.state = State::waiting;
        }
        for (auto& r : over)
            if (r.state != State::failed)
                r.state = State::done;
        convert::Settings s;
        s.out.format = exportopts::Format::flac;
        auto mp3 = s;
        mp3.out.format = exportopts::Format::mp3;
        mp3.besideSource = false;
        mp3.folder = "/home/me/Music/Converted";
        const auto shoot = [&prefix] (const char* name, const std::vector<convert::Row>& rows, const convert::Settings& settings, bool running) {
            const auto panel = convertui::makeForShot (rows, settings, running);
            savePng (shot::snapshot (*panel), shot::fileName (prefix + "-" + name + ".png"));
        };
        shoot ("empty", {}, s, false);
        shoot ("list", listed, mp3, false);
        shoot ("running", work, s, true);
        shoot ("done", over, s, false);
        quit();
    }
