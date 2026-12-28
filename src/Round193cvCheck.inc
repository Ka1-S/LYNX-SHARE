    // Round 193c, issue #579: the project's video with the mix as its sound (core/VideoExport.h, engine/VideoWriter).
    // Included in the app class of Main.cpp; --round193cvtest <report> [<folder for the made files>] and --selftest "round193cv".
    //  A. The Export window's line for it: every reason beside the tick, the kept choice (exportVideoWindowCheck).
    //  B. The file's name never is one of the project's own videos.
    //  C. With ffmpeg: flashes and clicks at known seconds, exported and measured in the finished file: silence at the start, a
    //     Start marker, a Marker skip and "Play" twice at once; clips of other sizes and rates; a video longer than the
    //     music; at most one frame apart. The picture that is copied: the same bytes as ffmpeg gives by itself.
    //  E. The question before an export replaces files the save dialog did not ask about (exportReplaceCheck).
    //  D. (--round193cvtest alone: it needs the event loop) the window's own Export with the line ticked, the mix named like the
    //     project's video, up to the finished file (round193cvWindowExport).
    //  F. Discussion #404: which sections become files (exportSectionsCheck).
    //  G. (as D) three ticked sections, two of the same name, exported by the window with "$section" and their videos: each
    //     file measured; the section without a tick and the video of the one without a picture are not there.
    //  I. The View menu's line for the video window: always there, greyed with the reason without a video, ticked while it is open.
    //  H. (as D) the video window's strip: a frame back and on by its buttons and by the keys, each time with the right picture.
    //  K. (as D) a film that was missing, half copied or on a drive that is gone (src/Round193cFilmCheck.inc).
    // Without ffmpeg C, D, G, H and K are left out, and the report says so; with LYNX_NEEDS_FFMPEG=1 (the machines of GitHub that have
    // it: tests.yml, windows-selftest.yml, on every push) that is an error, so a missing ffmpeg can't pass for a check that ran.
    static bool round193cvNeedsFfmpeg() { return juce::SystemStats::getEnvironmentVariable ("LYNX_NEEDS_FFMPEG", {}) == "1"; }

    // What a finished file holds: where the picture turns white and where a click starts, in seconds
    struct Round193cvSeen
    {
        std::vector<double> flashes, clicks;
        double picture = 0.0, sound = 0.0;
        juce::String error;
    };
    static constexpr double round193cvRate = 25.0;
    static juce::String round193cvFfmpeg (const juce::String& args)
    {
        juce::ChildProcess p;
        juce::StringArray all;
        all.addTokens (args, " ", "\"");
        for (auto& a : all)
            a = a.unquoted();
        all.insert (0, lynx::findFfmpeg().getFullPathName());
        if (! p.start (all, juce::ChildProcess::wantStdErr))
            return juce::String ("ffmpeg did not start");
        const auto text = p.readAllProcessOutput();
        p.waitForProcessToFinish (120000);
        return p.getExitCode() == 0 ? juce::String() : text.getLastCharacters (300);
    }
    static Round193cvSeen round193cvLook (const juce::File& video)
    {
        Round193cvSeen seen;
        const auto grey = video.withFileExtension (".grey"), pcm = video.withFileExtension (".pcm");
        seen.error = round193cvFfmpeg ("-v error -nostdin -y -i \"" + video.getFullPathName() + "\" -map 0:v:0 -vf crop=iw/10:ih/10,scale=8:8,format=gray -f rawvideo \"" + grey.getFullPathName()
                          + "\" -map 0:a:0 -ac 1 -ar 48000 -f s16le \"" + pcm.getFullPathName() + "\"");
        juce::MemoryBlock g, a;
        grey.loadFileAsData (g);
        pcm.loadFileAsData (a);
        const auto* px = static_cast<const juce::uint8*> (g.getData());
        const auto frames = (int) (g.getSize() / 64);
        for (int i = 0; i < frames; ++i)
            if (px[i * 64 + 36] > 180 && (i == 0 || px[(i - 1) * 64 + 36] <= 180))
                seen.flashes.push_back (i / round193cvRate);
        const auto* v = static_cast<const juce::int16*> (a.getData());
        const auto samples = (int) (a.getSize() / 2);
        for (int i = 0, last = -48000; i < samples; ++i)
            if (std::abs ((int) v[i]) > 3000)
            {
                if (i - last > 4800)
                    seen.clicks.push_back (i / 48000.0);
                last = i;
            }
        seen.picture = frames / round193cvRate;
        seen.sound = samples / 48000.0;
        grey.deleteFile();
        pcm.deleteFile();
        return seen;
    }
    static juce::String round193cvText (const std::vector<double>& v)
    {
        juce::StringArray all;
        for (const auto t : v)
            all.add (juce::String (t, 3));
        return all.joinIntoString (" ");
    }
    // a song of `music` seconds at 120 BPM: the clicks' file, and a video track
    static lynx::Song round193cvSong (const juce::File& clicks, double music)
    {
        using namespace lynx;
        Song s;
        s.mixer = Song::defaultMixer (2);
        for (auto& t : s.mixer)
            t.effects.clear();
        s.patterns.emplace_back();
        s.mode = PlayMode::song;
        s.bpm = 120.0;
        s.video.rate = { 25, 1, false };
        ChannelDef c;
        c.instrument = InstrumentKind::audioClip;
        c.samplePath = clicks.getFullPathName().toStdString();
        c.name = "Clicks";
        c.mixerTrack = 1;
        s.channels.push_back (c);
        Clip clip;
        clip.kind = ClipKind::audio;
        clip.channel = 0;
        clip.length = (std::int64_t) (music * 2.0 * ppq);
        s.playlist.push_back (clip);
        s.videoTracks.resize (1);
        return s;
    }
    juce::String round193cvCheck (juce::String& log, const juce::String& keepIn = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        // Q57 (JUCE fix 724): a program that ends by a signal (FFmpeg's crash) has 128 + the signal as its exit code, also
        // when isRunning() is asked again after its end (192d); a program's own code is kept the same way
       #if JUCE_LINUX || JUCE_MAC || JUCE_BSD
        {
            juce::ChildProcess crash, plain;
            const auto crashed = crash.start (juce::StringArray { "/bin/sh", "-c", "kill -SEGV $$" }, 0) && crash.waitForProcessToFinish (10000);
            const auto ended = plain.start (juce::StringArray { "/bin/sh", "-c", "exit 3" }, 0) && plain.waitForProcessToFinish (10000);
            const auto twice = ! crash.isRunning() && ! crash.isRunning() && ! plain.isRunning() && ! plain.isRunning();
            check ("Q57: a program ended by a signal says 128 + the signal, asked twice", crashed && ended && twice && crash.getExitCode() == 128 + 11 && plain.getExitCode() == 3,
                   juce::String ((int) crash.getExitCode()) + " / " + juce::String ((int) plain.getExitCode()));
        }
       #endif
        const auto folder = keepIn.isNotEmpty() ? juce::File (keepIn) : juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx193cv", {});
        folder.createDirectory();
        const juce::ScopeGuard cleanUp { [&] {
            if (keepIn.isEmpty())
                folder.deleteRecursively();
        } };
        for (const auto percent : { 100, 150 })
        {
            const auto was = theme::textSize();
            theme::setTextSize (percent);
            {
                AudioEngine engine (false);
                const auto r = exportVideoWindowCheck (engine, keepIn.isNotEmpty() ? folder.getChildFile ("window" + juce::String (percent)).getFullPathName() : juce::String());
                check ("A the Export window's line for the video at " + juce::String (percent) + " %", r == "OK", r == "OK" ? juce::String() : r);
            }
            theme::setTextSize (was);
        }
        {
            AudioEngine engine (false);
            const auto r = exportReplaceCheck (engine, folder, keepIn.isNotEmpty() ? folder.getChildFile ("question").getFullPathName() : juce::String());
            check ("E one question before files are replaced, Enter is Cancel", r == "OK", r == "OK" ? juce::String() : r);
        }

        for (const auto percent : { 100, 150 })
        {
            const auto was = theme::textSize();
            theme::setTextSize (percent);
            {
                AudioEngine engine (false);
                const auto r = exportSectionsCheck (engine, folder, keepIn.isNotEmpty() ? folder.getChildFile ("sections" + juce::String (percent)).getFullPathName() : juce::String());
                check ("F the sections that become files at " + juce::String (percent) + " %", r == "OK", r == "OK" ? juce::String() : r);
            }
            theme::setTextSize (was);
        }

        round193cvViewMenu (check, folder);

        const auto addClip = [&folder] (VideoTrack& t, const char* name, double start, double length) {
            VideoClip c;
            c.path = folder.getChildFile (name).getFullPathName().toStdString();
            c.start = c.offset = start; // (second x of a file is second x of the song)
            c.length = length;
            c.duration = 16.0;
            t.clips.push_back (c);
        };
        {
            Song s;
            s.videoTracks.resize (1);
            addClip (s.videoTracks[0], "clip.mp4", 0.0, 16.0);
            addClip (s.videoTracks[0], "clip (video).mp4", 16.0, 1.0);
            const auto beside = videotracks::videoFileFor (s, folder.getChildFile ("song.wav")).getFileName();
            const auto named = videotracks::videoFileFor (s, folder.getChildFile ("clip.wav")).getFileName();
            check ("B the video is written beside the mix", beside == "song.mp4", beside);
            check ("B a video of the project is never written over", named == "clip (video 2).mp4", named);
        }

        const auto ffmpeg = findFfmpeg();
        if (! ffmpeg.existsAsFile())
        {
            log << "note C was left out: this system has no ffmpeg\n";
            check ("C ffmpeg is on this machine (LYNX_NEEDS_FFMPEG)", ! round193cvNeedsFfmpeg(), "not found on the PATH or in its usual folders");
            return result;
        }
        const auto run = [] (const juce::String& args) { return round193cvFfmpeg (args); };
        const auto quoted = [&folder] (const char* name) { return "\"" + folder.getChildFile (name).getFullPathName() + "\""; };

        // the sources: grey, white for 0.12 s from each of these seconds on; a click at the same seconds
        const double at[] = { 1, 2, 4, 7, 8, 11, 13, 14 };
        juce::String white;
        for (const auto t : at)
            white << (white.isEmpty() ? "" : "+") << "between(t," << (t - 0.001) << "," << (t + 0.119) << ")";
        const auto source = [&] (const char* name, const char* size, const char* rate) {
            const auto error = run ("-v error -nostdin -y -f lavfi -i color=c=0x5a5a5a:s=" + juce::String (size) + ":r=" + rate + ":d=16 -vf \"drawbox=x=0:y=0:w=iw:h=ih:color=white:t=fill:enable='"
                                    + white + "',format=yuv420p\" " + quoted (name));
            check ("C a source was made: " + juce::String (name), error.isEmpty(), error);
        };
        source ("main.mp4", "320x180", "25");
        source ("other.mp4", "200x240", "30000/1001");
        source ("fast.mkv", "640x360", "50");
        source ("short.mp4", "320x180", "24000/1001");
        {
            // as a phone writes it: frames 28 to 90 ms long, one of 0.6 s, and one exactly where the picture changes
            juce::String changes;
            for (const auto t : at)
                changes << "+eq(n," << juce::roundToInt (t * 1000.0) << ")+eq(n," << juce::roundToInt (t * 1000.0) + 120 << ")";
            const auto error = run ("-v error -nostdin -y -f lavfi -i color=c=0x5a5a5a:s=320x180:r=1000:d=16 -vf \"drawbox=x=0:y=0:w=iw:h=ih:color=white:t=fill:enable='" + white
                                    + "',select='isnan(prev_selected_t)+gte(t-prev_selected_t,0.028+0.062*pow(abs(sin(n)),6))*not(between(t,1.4,1.9995))" + changes
                                    + "',format=yuv420p\" -fps_mode vfr " + quoted ("phone.mp4"));
            check ("C a source was made: phone.mp4", error.isEmpty(), error);
        }
        {
            const auto error = run ("-v error -nostdin -y -f lavfi -i color=c=0x5a5a5a:s=320x180:r=25:d=3 -vf \"drawbox=x=0:y=0:w=iw:h=ih:color=white:t=fill:enable='gte(t,2.955)',format=yuv420p\" " + quoted ("last.mp4"));
            check ("C a source was made: last.mp4", error.isEmpty(), error);
        }
        const auto clicks = folder.getChildFile ("clicks.wav");
        {
            juce::AudioBuffer<float> b (1, 48000 * 16);
            b.clear();
            for (const auto t : at)
                for (int i = 0; i < 240; ++i)
                    b.setSample (0, (int) (t * 48000.0) + i, (i / 6) % 2 == 0 ? 0.8f : -0.8f);
            clicks.deleteFile();
            juce::WavAudioFormat format;
            if (std::unique_ptr<juce::OutputStream> os (clicks.createOutputStream().release()); os != nullptr)
                if (std::unique_ptr<juce::AudioFormatWriter> w (format.createWriterFor (os.get(), 48000.0, 1, 16, {}, 0)); w != nullptr)
                {
                    os.release();
                    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                }
        }
        const auto song = [&clicks] (double music) { return round193cvSong (clicks, music); };
        const auto marker = [] (Song& s, double second, int action, const char* name) {
            Marker m;
            m.tick = (std::int64_t) (second * 2.0 * ppq);
            m.action = action;
            m.name = name;
            s.addMarker (m);
        };

        // Exports `s` with its video and reads the finished file
        constexpr double rate = round193cvRate;
        using Seen = Round193cvSeen;
        const auto make = [&] (const juce::String& name, const Song& s, exportopts::Options o) {
            Seen seen;
            o.tail = exportopts::TailMode::cut;
            const auto audio = folder.getChildFile (name + ".wav"), video = folder.getChildFile (name + "-made.mp4");
            video.deleteFile();
            {
                ExportJob job (s, o, audio);
                if (! job.run ([] (double) { return true; }, seen.error))
                    return seen;
            }
            seen.error = videowriter::write (s, o, { audio, 0.0, o.leadSeconds }, video);
            if (seen.error.isNotEmpty())
                return seen;
            return round193cvLook (video);
        };
        const auto text = [] (const std::vector<double>& v) { return round193cvText (v); };
        const auto together = [&] (const juce::String& what, const Seen& s, const std::vector<double>& wanted, double length) {
            auto ok = s.error.isEmpty() && s.flashes.size() == wanted.size() && s.clicks.size() == wanted.size() && std::abs (s.picture - length) < 0.081;
            for (std::size_t i = 0; ok && i < wanted.size(); ++i)
                ok = std::abs (s.flashes[i] - s.clicks[i]) <= 1.0 / rate + 0.002 && std::abs (s.clicks[i] - wanted[i]) < 0.03;
            check (what, ok, s.error + " flashes " + text (s.flashes) + " | clicks " + text (s.clicks) + " | " + juce::String (s.picture, 2) + " s");
        };

        {
            auto s = song (16.0);
            addClip (s.videoTracks[0], "main.mp4", 0.0, 16.0);
            s.exportMarkers = true;
            marker (s, 3.0, Marker::start, "Start");
            marker (s, 6.0, Marker::markerSkip, "Skip");
            marker (s, 10.0, Marker::none, "Here");
            exportopts::Options o;
            o.leadSeconds = 2.0;
            o.loops = 2;
            // played: 3..6 and 10..16, after 2 s, twice (9 s each)
            together ("C silence at the start, a Start marker, a skip and Play twice", make ("sections", s, o), { 3, 6, 8, 9, 12, 15, 17, 18 }, 20.0);
        }
        {
            auto s = song (16.0);
            s.videoTracks.resize (3);
            addClip (s.videoTracks[0], "fast.mkv", 3.5, 2.0);
            s.videoTracks[1].muted = true;
            addClip (s.videoTracks[1], "main.mp4", 0.0, 16.0);
            addClip (s.videoTracks[2], "main.mp4", 0.0, 6.0);
            addClip (s.videoTracks[2], "other.mp4", 6.0, 3.5);
            addClip (s.videoTracks[2], "short.mp4", 9.5, 6.5);
            together ("C clips of other sizes and rates, an upper track, a muted one", make ("mixed", s, {}), { 1, 2, 4, 7, 8, 11, 13, 14 }, 16.0);
        }
        {
            auto s = song (6.0); // (the clip in the middle claims a part its file does not have)
            addClip (s.videoTracks[0], "main.mp4", 0.0, 1.5);
            addClip (s.videoTracks[0], "main.mp4", 1.5, 2.0);
            s.videoTracks[0].clips.back().offset = 40.0;
            addClip (s.videoTracks[0], "main.mp4", 3.5, 2.5);
            const auto seen = make ("past-the-end", s, {});
            check ("C a clip past its file's end is black, the rest stays in place",
                   seen.error.isEmpty() && seen.flashes.size() == 2 && seen.clicks.size() == 3 && std::abs (seen.flashes[1] - seen.clicks[2]) < 0.042 && std::abs (seen.picture - 6.0) < 0.081,
                   seen.error + " flashes " + text (seen.flashes) + " | clicks " + text (seen.clicks) + " | " + juce::String (seen.picture, 2) + " s");
        }
        {
            auto s = song (16.0);
            addClip (s.videoTracks[0], "phone.mp4", 0.0, 9.5);
            exportopts::Options o;
            o.leadSeconds = 1.0; // (so the picture is made again)
            const auto seen = make ("phone", s, o);
            auto ok = seen.error.isEmpty() && seen.flashes.size() == 5 && seen.clicks.size() == 8;
            for (std::size_t i = 0; ok && i < 5; ++i)
                ok = std::abs (seen.flashes[i] - seen.clicks[i]) <= 1.0 / round193cvRate + 0.002;
            check ("C a phone's film, whose frames are not all the same length", ok, seen.error + " flashes " + text (seen.flashes) + " | clicks " + text (seen.clicks));
        }
        {
            auto s = song (6.0);
            addClip (s.videoTracks[0], "main.mp4", 0.0, 16.0);
            const auto seen = make ("longer", s, {});
            check ("C the video goes on after the music, in silence",
                   seen.error.isEmpty() && seen.flashes.size() == 8 && seen.clicks.size() == 3 && std::abs (seen.picture - 16.0) < 0.081 && std::abs (seen.sound - 16.0) < 0.1,
                   seen.error + " " + juce::String (seen.picture, 2) + " s of picture, " + juce::String (seen.sound, 2) + " s of sound, " + juce::String ((int) seen.flashes.size()) + " flashes, "
                       + juce::String ((int) seen.clicks.size()) + " clicks");
        }
        {
            auto s = song (12.0);
            addClip (s.videoTracks[0], "main.mp4", 0.0, 16.0);
            s.loopEnd = 20 * ppq; // 0..10 s
            exportopts::Options o;
            o.range = exportopts::Range::selection;
            const auto seen = make ("copied", s, o);
            const auto error = run ("-hide_banner -nostdin -y -i " + quoted ("main.mp4") + " -i " + quoted ("copied.wav") + " -map 0:v:0 -map 1:a:0 -c:v copy -c:a aac -b:a 320k -t 10.000000 "
                                    + quoted ("copied-by-ffmpeg.mp4"));
            juce::MemoryBlock mine, plain;
            folder.getChildFile ("copied-made.mp4").loadFileAsData (mine);
            folder.getChildFile ("copied-by-ffmpeg.mp4").loadFileAsData (plain);
            check ("C a picture that starts with the mix is copied, byte for byte as before", seen.error.isEmpty() && error.isEmpty() && mine.getSize() > 0 && mine == plain,
                   seen.error + error + " " + juce::String (mine.getSize()) + " and " + juce::String (plain.getSize()) + " bytes");
        }
        {
            auto s = song (6.0); // (round 192f, #577: a mix at 384 kHz; ffmpeg gives the video's AAC sound the highest rate that has)
            addClip (s.videoTracks[0], "main.mp4", 0.0, 6.0);
            exportopts::Options o;
            o.sampleRate = 384000.0;
            together ("C a mix at 384 kHz", make ("rate-384", s, o), { 1, 2, 4 }, 6.0);
            // (the sound's rate as ffmpeg reports it: "Audio: aac (LC) (mp4a / 0x6134706D), 96000 Hz, ...")
            const auto rateOf = [&] (const char* name) {
                juce::ChildProcess p;
                if (! p.start (juce::StringArray { ffmpeg.getFullPathName(), "-hide_banner", "-nostdin", "-i", folder.getChildFile (name).getFullPathName() }, juce::ChildProcess::wantStdErr))
                    return 0;
                return p.readAllProcessOutput().fromFirstOccurrenceOf ("Audio: ", false, false).upToFirstOccurrenceOf (" Hz", false, false).fromLastOccurrenceOf (" ", false, false).getIntValue();
            };
            const auto mixed = rateOf ("rate-384.wav"), made = rateOf ("rate-384-made.mp4");
            check ("C the mix has 384 kHz, the video's sound 96", mixed == 384000 && made == 96000, juce::String (mixed) + " and " + juce::String (made) + " Hz");
        }
        check ("C nothing unfinished is left", folder.findChildFiles (juce::File::findFilesAndDirectories, true, "*unfinished*").isEmpty());
        {
            auto s = song (6.0);
            addClip (s.videoTracks[0], "gone.mp4", 0.0, 16.0);
            const auto older = folder.getChildFile ("older-made.mp4");
            const auto audio = folder.getChildFile ("copied.wav");
            older.replaceWithText ("kept");
            const auto error = videowriter::write (s, {}, { audio, 0.0, 0.0 }, older);
            check ("C a video that can't be made leaves the older file", error.contains ("gone.mp4") && older.loadFileAsString() == "kept", error);
        }
        return result;
    }

    template <typename Check>
    static void round193cvViewMenu (const Check& check, const juce::File& folder)
    {
        using namespace lynx;
        AudioEngine engine (false);
        MainComponent ui (engine, false);
        ui.setSize (1400, 800);
        const auto names = ui.getMenuNamesForSnapshot();
        const auto view = names.indexOf (tr ("View"));
        const auto line = [&] (bool click = false) {
            const auto menu = ui.menuForCheck (view, names[view]);
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (const auto& item = it.getItem(); item.text.startsWith (tr ("Video window")))
                {
                    if (click && item.isEnabled && item.action)
                        item.action();
                    return juce::String (item.isTicked ? "x " : "- ") + (item.isEnabled ? "" : "off ") + item.text;
                }
            return juce::String ("not there");
        };
        check ("I without a video: greyed, and why", line() == "- off " + tr ("Video window") + " (" + tr ("The project has no video clip") + ")", line());
        auto song = engine.getSong();
        song.videoTracks.resize (1);
        VideoClip clip;
        clip.path = folder.getChildFile ("main.mp4").getFullPathName().toStdString();
        clip.length = clip.duration = 16.0;
        song.videoTracks[0].clips.push_back (clip);
        engine.setSong (song);
        check ("I with a video", line (true) == "- " + tr ("Video window"), line());
        check ("I it opened the window, and is ticked", videotracks::isWindowOpen() && line (true) == "x " + tr ("Video window"), line());
        check ("I again: closed", ! videotracks::isWindowOpen(), line());
    }

    // D. One export as a user makes it: the Export window's own Export (only the system's file dialog is left out), the video's
    // line ticked, the mix saved as "holiday.wav" beside the project's "holiday.mp4". `folder`: C's files. `done` (message
    // thread) gets the report's lines and whether all is well.
    static void round193cvWindowExport (const juce::File& folder, std::function<void (juce::String, bool)> done)
    {
        using namespace lynx;
        const auto source = folder.getChildFile ("holiday.mp4"), mix = folder.getChildFile ("holiday.wav"), made = folder.getChildFile ("holiday (video).mp4");
        mix.deleteFile();
        made.replaceWithText ("older"); // (so the question comes: Enter first, which cancels, then Replace)
        const auto copied = folder.getChildFile ("main.mp4").copyFileTo (source);
        auto song = round193cvSong (folder.getChildFile ("clicks.wav"), 16.0);
        VideoClip clip;
        clip.path = source.getFullPathName().toStdString();
        clip.length = 14.5;
        clip.start = clip.offset = 1.5; // (not from the start: the picture is made again)
        clip.duration = 16.0;
        song.videoTracks[0].clips.push_back (clip);
        struct Running // (the window goes before the engine)
        {
            AudioEngine engine { false };
            std::shared_ptr<juce::Component> window;
        };
        auto running = std::make_shared<Running>();
        running->engine.setSong (song);
        const auto started = juce::Time::getMillisecondCounter();
        running->window = exportWithVideoForCheck (running->engine, mix);
        auto poll = std::make_shared<std::function<void()>>();
        auto stage = std::make_shared<int> (0); // 0 the first question, 1 cancelled, 2 the second question, 3 exporting, -1 wrong
        *poll = [=] {
            const auto ms = juce::Time::getMillisecondCounter() - started;
            if (*stage >= 0 && *stage < 3 && ms < 30000)
            {
                auto* alert = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
                if (*stage == 1 && alert == nullptr)
                {
                    *stage = made.loadFileAsString() == "older" && ! mix.exists() ? 2 : -1;
                    running->window = exportWithVideoForCheck (running->engine, mix);
                }
                else if (*stage != 1 && alert != nullptr)
                {
                    if (*stage == 0)
                    {
                        if (auto* first = alert->createKeyboardFocusTraverser()->getDefaultComponent (alert))
                            first->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
                    }
                    else
                        alert->getButton (0)->triggerClick();
                    ++*stage;
                }
                juce::Timer::callAfterDelay (300, *poll);
                return;
            }
            if (copied && *stage == 3 && made.getSize() < 100 && ms < 180000)
            {
                juce::Timer::callAfterDelay (100, *poll);
                return;
            }
            // (a moment more: the export's thread and its plugins go before the engine)
            juce::Timer::callAfterDelay (1000, [=] {
                running->window.reset();
                *poll = {}; // (it holds itself)
                const auto seen = made.existsAsFile() ? round193cvLook (made) : Round193cvSeen { {}, {}, 0.0, 0.0, "no " + made.getFileName() };
                const std::vector<double> flashes { 2, 4, 7, 8, 11, 13, 14 }, clicks { 1, 2, 4, 7, 8, 11, 13, 14 };
                auto ok = seen.error.isEmpty() && seen.flashes.size() == flashes.size() && seen.clicks.size() == clicks.size();
                for (std::size_t i = 0; ok && i < clicks.size(); ++i)
                    ok = std::abs (seen.clicks[i] - clicks[i]) < 0.03 && (i == 0 || std::abs (seen.flashes[i - 1] - seen.clicks[i]) <= 1.0 / round193cvRate + 0.002);
                const auto same = source.hasIdenticalContentTo (folder.getChildFile ("main.mp4"));
                const auto mixed = mix.getSize() > 100000;
                juce::String log;
                log << (ok ? "ok   " : "FAIL ") << "D the Export window's own export wrote the video  [" << seen.error << " " << made.getFileName() << ", " << made.getSize() << " bytes, "
                    << juce::String (ms / 1000.0, 1) << " s; flashes " << round193cvText (seen.flashes) << " | clicks " << round193cvText (seen.clicks) << " | "
                    << juce::String (seen.picture, 2) << " s]\n"
                    << (*stage == 3 ? "ok   " : "FAIL ") << "D the older file was asked about: Enter kept it, Replace replaced it  [" << *stage << "]\n"
                    << (mixed ? "ok   " : "FAIL ") << "D the mix is there too  [" << mix.getSize() << " bytes]\n"
                    << (same ? "ok   " : "FAIL ") << "D the project's video with the mix's name is as it was\n"
                    << "note D ffmpeg: " << findFfmpeg().getFullPathName() << "\n";
                done (log, ok && same && mixed && *stage == 3);
            });
        };
        juce::Timer::callAfterDelay (100, *poll);
    }

    // G. Markers at 0, 3, 6 and 10 s: Rain, one without a name (its tick is off), Rain and "Door/slam"; the film ends at 9.5 s
    static void round193cvSectionsExport (const juce::File& folder, std::function<void (juce::String, bool)> done)
    {
        using namespace lynx;
        const auto dir = folder.getChildFile ("by section");
        dir.deleteRecursively();
        dir.createDirectory();
        auto song = round193cvSong (folder.getChildFile ("clicks.wav"), 16.0);
        VideoClip clip;
        clip.path = folder.getChildFile ("main.mp4").getFullPathName().toStdString();
        clip.length = 9.5;
        clip.duration = 16.0;
        song.videoTracks[0].clips.push_back (clip);
        for (const auto& [at, name] : { std::pair (0, "Rain"), std::pair (3, ""), std::pair (6, "Rain"), std::pair (10, "Door/slam") })
        {
            Marker m;
            m.tick = at * 2 * ppq;
            m.name = name;
            m.notExported = at == 3;
            song.addMarker (m);
        }
        struct Running // (the window goes before the engine)
        {
            AudioEngine engine { false };
            std::shared_ptr<juce::Component> window;
        };
        auto running = std::make_shared<Running>();
        running->engine.setSong (song);
        const auto started = juce::Time::getMillisecondCounter();
        running->window = exportSectionsForCheck (running->engine, dir.getChildFile ("$section.wav"));
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            const auto ms = juce::Time::getMillisecondCounter() - started;
            const auto unfinished = ! dir.findChildFiles (juce::File::findFilesAndDirectories, false, "*unfinished*").isEmpty();
            if ((dir.getChildFile ("Rain 2.mp4").getSize() < 100 || unfinished) && ms < 180000)
            {
                juce::Timer::callAfterDelay (100, *poll);
                return;
            }
            // (a moment more: a video that should not come would come now; and the thread and its plugins go before the engine)
            juce::Timer::callAfterDelay (1500, [=] {
                running->window.reset();
                *poll = {}; // (it holds itself)
                juce::String log;
                auto good = true;
                const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail) {
                    log << (ok ? "ok   " : "FAIL ") << "G " << what << "  [" << detail << "]\n";
                    good = good && ok;
                };
                juce::StringArray names;
                for (const auto& f : dir.findChildFiles (juce::File::findFilesAndDirectories, false))
                    names.add (f.getFileName());
                names.sort (false);
                check ("one file per ticked section, a video beside each that shows the film", names.joinIntoString (", ") == "Door_slam.wav, Rain 2.mp4, Rain 2.wav, Rain.mp4, Rain.wav",
                       names.joinIntoString (", ") + ", " + juce::String (ms / 1000.0, 1) + " s");
                struct Wanted
                {
                    const char* file;
                    std::vector<double> at;
                    double length;
                };
                for (const auto& w : { Wanted { "Rain.mp4", { 1, 2 }, 3.0 }, Wanted { "Rain 2.mp4", { 1, 2 }, 4.0 } }) // (the song's 1, 2 and 7, 8)
                {
                    const auto seen = dir.getChildFile (w.file).existsAsFile() ? round193cvLook (dir.getChildFile (w.file)) : Round193cvSeen { {}, {}, 0.0, 0.0, "not there" };
                    auto ok = seen.error.isEmpty() && seen.flashes.size() == w.at.size() && seen.clicks.size() == w.at.size() && std::abs (seen.picture - w.length) < 0.5 / round193cvRate; // (to the frame: more would be the next section's)
                    for (std::size_t i = 0; ok && i < w.at.size(); ++i)
                        ok = std::abs (seen.clicks[i] - w.at[i]) < 0.03 && std::abs (seen.flashes[i] - seen.clicks[i]) <= 1.0 / round193cvRate + 0.002;
                    check (juce::String (w.file) + " holds its own part, picture and sound together", ok,
                           seen.error + " flashes " + round193cvText (seen.flashes) + " | clicks " + round193cvText (seen.clicks) + " | " + juce::String (seen.picture, 2) + " s");
                }
                check ("the finished message names the section without a video", videoMessageForCheck() == tr ("No video there: {0}", { "Door_slam" }), videoMessageForCheck());
                done (log, good);
            });
        };
        juce::Timer::callAfterDelay (100, *poll);
    }

    // H. The video window: the strip's steps with the picture that belongs to them. No sound device: the play position is put
    // where a step asks for it, as the audio thread does
    static void round193cvWindowSteps (const juce::File& folder, const juce::String& film, std::function<void (juce::String, bool)> done)
    {
        using namespace lynx;
        struct Step
        {
            const char* what;
            double at;  // >= 0: the place first put there (seconds)
            int by;     // -1 / 1 the buttons, -2 / 2 the keys Left / Right
            int frame;  // the frame then
            bool white; // and its picture (white for three frames from 2.00 s on)
        };
        static constexpr Step allSteps[] = {
            { "in the middle of the frame before the flash", 1.975, 0, 49, false }, { "a step on: the flash", -1.0, 1, 50, true }, { "a step back", -1.0, -1, 49, false },
            { "Right", -1.0, 2, 50, true },     { "Right again", -1.0, 2, 51, true }, { "and again", -1.0, 2, 52, true }, { "past the flash", -1.0, 2, 53, false },
            { "Left", -1.0, -2, 52, true },     { "inside a frame of 0.6 s", 1.7, 0, 42, false }, { "the last moment of the flash", 2.115, 0, 52, true }, { "the first after it", 2.121, 0, 53, false },
            // (a step inside that long frame; from a frame's own start; from the middle, back; the last frame has a film of its own, below)
            { "0.6 s: again inside", 1.7, 0, 42, false }, { "0.6 s: one on", -1.0, 1, 43, false }, { "0.6 s: two on", -1.0, 1, 44, false }, { "0.6 s: three on", -1.0, 2, 45, false }, { "0.6 s: one back", -1.0, -1, 44, false },
            { "a frame's own start", 1.96, 0, 49, false }, { "a step on from there", -1.0, 1, 50, true },
            { "the flash's own start", 2.0, 0, 50, true }, { "a step back from there", -1.0, -1, 49, false },
            { "the middle of the flash's first frame", 2.02, 0, 50, true }, { "a step back from the middle", -1.0, -2, 49, false },
            { "the middle of the frame after the flash", 2.14, 0, 53, false }, { "a step back into the flash", -1.0, -1, 52, true },
        };
        // last.mp4: 3 s, only its last frame is white
        static constexpr Step lastSteps[] = {
            { "in the middle of the last frame but one", 2.94, 0, 73, false }, { "a step on: the last frame", -1.0, 1, 74, true }, { "a step back from it", -1.0, -1, 73, false },
            { "in the middle of the last frame", 2.98, 0, 74, true }, { "back from its middle", -1.0, -2, 73, false }, { "and on again", -1.0, 2, 74, true },
        };
        const auto isLast = film == "last.mp4";
        const auto* const steps = isLast ? lastSteps : allSteps;
        const auto count = isLast ? std::size (lastSteps) : std::size (allSteps);
        struct Running
        {
            AudioEngine engine { false };
            juce::String log;
            bool good = true, set = false;
            int step = 0;
            double since = 0.0;
        };
        auto running = std::make_shared<Running>();
        auto song = round193cvSong (folder.getChildFile ("clicks.wav"), 16.0);
        VideoClip clip;
        clip.path = folder.getChildFile (film).getFullPathName().toStdString();
        clip.length = clip.duration = isLast ? 3.0 : 16.0;
        song.videoTracks[0].clips.push_back (clip);
        song.video.startTimecode = 3600.0;
        running->engine.setSong (song);
        videotracks::toggleWindow (running->engine);
        auto poll = std::make_shared<std::function<void()>>();
        *poll = [=] {
            auto& r = *running;
            auto& transport = r.engine.getTransport();
            juce::Component* content = nullptr; // (the video window's: the one with the strip)
            for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows() && content == nullptr; ++i)
                if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::TopLevelWindow::getTopLevelWindow (i)); w != nullptr && w->getContentComponent() != nullptr)
                    if (auto* strip = w->getContentComponent()->getChildComponent (1); strip != nullptr && strip->findChildWithID ("video.frameBack") != nullptr)
                        content = w->getContentComponent();
            const auto finished = r.step >= (int) count;
            if (content == nullptr || finished)
            {
                if (videotracks::isWindowOpen())
                    videotracks::toggleWindow (r.engine);
                const auto log = r.log + (content == nullptr ? "FAIL H no video window\n" : "");
                const auto good = r.good && content != nullptr;
                juce::Timer::callAfterDelay (500, [running, poll, done, log, good] {
                    *poll = {}; // (it holds itself)
                    done (log, good);
                });
                return;
            }
            const auto& step = steps[r.step];
            const auto now = juce::Time::getMillisecondCounterHiRes();
            if (! r.set)
            {
                if (step.at >= 0.0)
                    transport.positionTicks.store (std::ceil (step.at * 2.0 * ppq - 1.0e-6)); // (the first tick that is not before it: 1.96 s lies between two, and the one before belongs to frame 48)
                else if (std::abs (step.by) == 1)
                    dynamic_cast<juce::Button*> (content->getChildComponent (1)->findChildWithID (step.by < 0 ? "video.frameBack" : "video.frameForward"))->onClick();
                else
                    content->keyPressed (juce::KeyPress (step.by < 0 ? juce::KeyPress::leftKey : juce::KeyPress::rightKey));
                if (const auto to = transport.seekRequest.exchange (-1.0); to >= 0.0)
                    transport.positionTicks.store (to);
                r.set = true;
                r.since = now;
                juce::Timer::callAfterDelay (300, *poll);
                return;
            }
            const auto& s = r.engine.getSong();
            const auto frame = (int) videotrack::frameNumber (s.video, s.secondsForTicks ((std::int64_t) std::llround (r.engine.songPlayheadTicks())));
            auto* picture = content->getChildComponent (0);
            const auto image = picture->createComponentSnapshot ({ picture->getWidth() / 2, picture->getHeight() / 2, 4, 4 });
            const auto light = image.isValid() ? image.getPixelAt (1, 1).getBrightness() : 0.0f;
            // (grey is 0.35, white 1, and black while nothing is decoded yet)
            const auto right = step.white ? light > 0.8f : light > 0.2f && light < 0.6f;
            if (! right && now - r.since < 15000.0) // (a slow machine's first frames)
            {
                juce::Timer::callAfterDelay (50, *poll);
                return;
            }
            const auto ok = right && frame == step.frame;
            r.log << (ok ? "ok   " : "FAIL ") << "H " << film << ": " << step.what << "  [frame " << frame << ", " << juce::String (light, 2) << " after " << juce::String (now - r.since, 0) << " ms]\n";
            r.good = r.good && ok;
            r.set = false;
            ++r.step;
            juce::Timer::callAfterDelay (1, *poll);
        };
        juce::Timer::callAfterDelay (300, *poll);
    }

    // What the system's decoder says the frames' times are after a jump (H's films; a note, read by no check)
    static juce::String round193cvReaderTimes (const juce::File& folder)
    {
        juce::String log;
        for (const auto* film : { "main.mp4", "phone.mp4", "last.mp4" })
            if (const auto reader = lynx::media::openNative (folder.getChildFile (film)))
                for (const auto at : { 1.96, 1.975, 2.0, 2.02, 1.7, 2.94, 2.98 })
                {
                    log << "note H " << film << ": a jump to " << juce::String (at, 3) << " gives";
                    reader->seek (at);
                    std::vector<std::uint8_t> bgra;
                    int w = 0, h = 0;
                    for (auto i = 0; i < 3; ++i)
                        if (double time = 0.0; reader->next (bgra, w, h, time))
                            log << " " << juce::String (time, 6) << (bgra.size() > 5000 && bgra[5000] > 200 ? " white" : " grey");
                        else
                            log << " none";
                    log << "\n";
                }
        return log;
    }

    // D, G, H and K one after another. LYNX_VIDEO_PARTS=<letters>: only these, e.g. "DK"; "-": none
    void round193cvWithWindows (const juce::File& folder, std::function<void (juce::String, bool)> done)
    {
        using Next = std::function<void (juce::String, bool)>;
        struct Parts
        {
            std::vector<std::pair<char, std::function<void (Next)>>> list;
            juce::String log;
            bool ok = true;
            std::size_t at = 0;
        };
        const auto wanted = juce::SystemStats::getEnvironmentVariable ("LYNX_VIDEO_PARTS", "DGHK");
        auto parts = std::make_shared<Parts>();
        parts->list = {
            { 'D', [folder] (Next n) { round193cvWindowExport (folder, n); } },
            { 'G', [folder] (Next n) { round193cvSectionsExport (folder, n); } },
            { 'H', [folder] (Next n) { round193cvWindowSteps (folder, "main.mp4", n); } },
            { 'H', [folder] (Next n) { round193cvWindowSteps (folder, "phone.mp4", n); } },
            { 'H', [folder] (Next n) { round193cvWindowSteps (folder, "last.mp4", [folder, n] (const juce::String& l, bool ok) { n (l + round193cvReaderTimes (folder), ok); }); } },
            { 'K', [this, folder] (Next n) { round193cFilmCheck (folder, n); } },
        };
        auto run = std::make_shared<std::function<void()>>();
        *run = [parts, run, wanted, done] {
            while (parts->at < parts->list.size() && ! wanted.containsChar ((juce::juce_wchar) parts->list[parts->at].first))
                ++parts->at;
            if (parts->at >= parts->list.size())
            {
                juce::MessageManager::callAsync ([run, parts, done] {
                    *run = {}; // (it holds itself)
                    done (parts->log, parts->ok);
                });
                return;
            }
            parts->list[parts->at++].second ([parts, run] (const juce::String& log, bool ok) {
                parts->log << log;
                parts->ok = parts->ok && ok;
                (*run)();
            });
        };
        (*run)();
    }
