    // Round 193c, issue #579: the project's video with the mix as its sound (core/VideoExport.h, engine/VideoWriter).
    // Included in the app class of Main.cpp; --round193cvtest <report> [<folder for the made files>] and --selftest "round193cv".
    //  A. The Export window's line for it: every reason beside the tick, the kept choice (exportVideoWindowCheck).
    //  B. The file's name never is one of the project's own videos.
    //  C. With ffmpeg: flashes and clicks at known seconds, exported and measured in the finished file: silence at the start, a
    //     Start marker, a Marker skip and "Play" twice at once; clips of other sizes and rates; a video longer than the
    //     music; at most one frame apart. The picture that is copied: the same bytes as ffmpeg gives by itself.
    // Without ffmpeg C is left out, and the report says so.
    juce::String round193cvCheck (juce::String& log, const juce::String& keepIn = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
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
            return result;
        }
        const auto run = [&ffmpeg] (const juce::String& args) {
            juce::ChildProcess p;
            juce::StringArray all;
            all.addTokens (args, " ", "\"");
            for (auto& a : all)
                a = a.unquoted();
            all.insert (0, ffmpeg.getFullPathName());
            if (! p.start (all, juce::ChildProcess::wantStdErr))
                return juce::String ("ffmpeg did not start");
            const auto text = p.readAllProcessOutput();
            p.waitForProcessToFinish (120000);
            return p.getExitCode() == 0 ? juce::String() : text.getLastCharacters (300);
        };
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
        const auto song = [&clicks] (double music) {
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
        };
        const auto marker = [] (Song& s, double second, int action, const char* name) {
            Marker m;
            m.tick = (std::int64_t) (second * 2.0 * ppq);
            m.action = action;
            m.name = name;
            s.addMarker (m);
        };

        // Exports `s` with its video and reads the finished file: where the picture turns white and where a click starts
        struct Seen
        {
            std::vector<double> flashes, clicks;
            double picture = 0.0, sound = 0.0;
            juce::String error;
        };
        constexpr double rate = 25.0;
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
            const auto grey = folder.getChildFile (name + ".grey"), pcm = folder.getChildFile (name + ".pcm");
            seen.error = run ("-v error -nostdin -y -i \"" + video.getFullPathName() + "\" -map 0:v:0 -vf crop=iw/10:ih/10,scale=8:8,format=gray -f rawvideo \"" + grey.getFullPathName()
                              + "\" -map 0:a:0 -ac 1 -ar 48000 -f s16le \"" + pcm.getFullPathName() + "\"");
            juce::MemoryBlock g, a;
            grey.loadFileAsData (g);
            pcm.loadFileAsData (a);
            const auto* px = static_cast<const juce::uint8*> (g.getData());
            const auto frames = (int) (g.getSize() / 64);
            for (int i = 0; i < frames; ++i)
                if (px[i * 64 + 36] > 180 && (i == 0 || px[(i - 1) * 64 + 36] <= 180))
                    seen.flashes.push_back (i / rate);
            const auto* v = static_cast<const juce::int16*> (a.getData());
            const auto samples = (int) (a.getSize() / 2);
            for (int i = 0, last = -48000; i < samples; ++i)
                if (std::abs ((int) v[i]) > 3000)
                {
                    if (i - last > 4800)
                        seen.clicks.push_back (i / 48000.0);
                    last = i;
                }
            seen.picture = frames / rate;
            seen.sound = samples / 48000.0;
            grey.deleteFile();
            pcm.deleteFile();
            return seen;
        };
        const auto text = [] (const std::vector<double>& v) {
            juce::StringArray all;
            for (const auto t : v)
                all.add (juce::String (t, 3));
            return all.joinIntoString (" ");
        };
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
