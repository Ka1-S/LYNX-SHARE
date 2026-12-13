    // Round 190xm, part "eng" (see Round190xmCheck.inc). Included in the app class of Main.cpp.
    // #493: the Simple layout's stems through the real window and engine: Split at silence on every clip, Undo, the
    // Delete of track 6, then what the song plays (an offline render of the engine's graph, as a restart and reopen
    // would play it) and the song's output path (Master, main volume, mutes, routes).
    void round190xmEng (Xm190Kit& kit)
    {
        using namespace lynx;
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-xm190eng-stems");
        dir.createDirectory();
        // stem t: 6 s at 44.1 kHz, a tone in the first half of each second
        std::vector<juce::File> files;
        for (int t = 0; t < 7; ++t)
        {
            const auto file = dir.getChildFile ("stem" + juce::String (t) + ".wav");
            file.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> out (file.createOutputStream().release());
            if (out == nullptr)
                continue;
            std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (out.get(), 44100.0, 2, 16, {}, 0));
            if (writer == nullptr)
                continue;
            out.release();
            juce::AudioBuffer<float> buffer (2, 44100 * 6);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (0, i, (i % 44100) < 22050 ? 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 110.0 * (t + 2) * i / 44100.0) : 0.0f),
                    buffer.setSample (1, i, buffer.getSample (0, i));
            writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
            files.push_back (file);
        }
        kit.check ("#493 the stems were written", files.size() == 7);
        if (files.size() != 7)
            return;

        AudioEngine engine (false);
        auto song = Song::makeDefault();
        song.playlist.clear();
        for (auto& p : song.patterns)
            p.notes.clear();
        for (int t = 0; t < 7; ++t)
        {
            simpletracks::Request q;
            q.kind = simpletracks::Kind::audio;
            q.name = "Stem " + std::to_string (t + 1);
            q.audioFile = files[(std::size_t) t].getFullPathName().toStdString();
            q.audioLength = 12 * ppq; // (6 s at 120 BPM)
            q.input = -1;
            simpletracks::addTrack (song, q);
        }
        song.bpm = 120.0;
        song.mode = PlayMode::song;
        engine.setSong (song);
        engine.dispatchPendingMessages();
        MainComponent ui (engine, false);
        ui.setSize (1600, 1000);
        ui.setVisible (true);
        engine.dispatchPendingMessages();
        ui.startNewProjectForSnapshot (song);
        engine.dispatchPendingMessages();
        ui.setLayoutStyle (layoutstyle::Style::simple);
        engine.dispatchPendingMessages();
        Xm190Kit::settle (50);
        auto& pl = ui.getPlaylistForSnapshot();

        // the loudness of the song's first 4 s through the engine's graph (an export / a reopened project plays this)
        const auto level = [&engine] {
            double sum = 0.0;
            std::int64_t frames = 0;
            AudioEngine::RenderOptions o;
            o.seconds = 4.0;
            o.sampleRate = 44100.0;
            o.capture = [&] (const float* l, const float* r, int n) {
                for (int i = 0; i < n; ++i)
                    sum += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
                frames += n;
            };
            engine.renderOffline (o);
            return frames > 0 ? std::sqrt (sum / (double) frames) : 0.0;
        };
        const auto path = [&engine] {
            const auto& s = engine.getSong();
            juce::String d;
            d << "master out " << s.mixer[0].outputChannel << ", vol " << s.mixer[0].volume << ", muted " << (int) s.mixer[0].muted
              << ", main volume " << s.mainVolume << "; inserts:";
            for (int t = 1; t <= 8 && t < (int) s.mixer.size(); ++t)
                d << " " << t << (s.mixer[(std::size_t) t].muted ? "M" : "") << (s.mixer[(std::size_t) t].toMaster ? ">0" : ">x")
                  << "@" << juce::String (s.mixer[(std::size_t) t].volume, 2);
            d << "; channels:";
            for (const auto& c : s.channels)
                if (c.instrument == InstrumentKind::audioClip)
                    d << " " << c.mixerTrack << (c.muted ? "M" : "");
            d << "; tracks:";
            for (int t = 0; t < 8 && t < (int) s.playlistTracks.size(); ++t)
                d << " " << s.playlistTracks[(std::size_t) t].mixerTrack << (s.playlistTracks[(std::size_t) t].muted ? "M" : "");
            return d;
        };
        const auto before = level();
        kit.check ("#493 the stems play", before > 0.02, juce::String (before, 4) + "; " + path());

        // Split at silence on every clip, Ctrl+Z, Delete of track 6 (index 5)
        std::vector<int> all;
        for (int i = 0; i < (int) engine.getSong().playlist.size(); ++i)
            all.push_back (i);
        stripsilence::Options options;
        juce::String why;
        const auto made = pl.splitClipsAtSilence (all, options, &why);
        engine.dispatchPendingMessages();
        kit.check ("#493 Split at silence cut the stems", made > 7 && (int) engine.getSong().playlist.size() > 7,
                   juce::String (made) + " clips, " + why);
        const auto split = level();
        engine.undo();
        engine.dispatchPendingMessages();
        kit.check ("#493 Undo brings the 7 clips back", engine.getSong().playlist.size() == 7, juce::String ((int) engine.getSong().playlist.size()));
        const auto undone = level();
        const auto pathBefore = path();
        engine.editSong ([] (Song& s) { noteedit::removeTrack (s, 5); }); // (PlaylistComponent::deleteTracksAsked, one track)
        engine.dispatchPendingMessages();
        Xm190Kit::settle (30);
        const auto after = level();
        kit.check ("#493 after the split " + juce::String (split, 4) + ", the undo " + juce::String (undone, 4) + ", the delete " + juce::String (after, 4),
                   std::abs (undone - before) < 0.01 * before && after > 0.5 * before, pathBefore + " -> " + path());
        kit.check ("#493 the Master, main volume and routes still reach the output",
                   engine.getSong().mixer[0].outputChannel == outputDefault && ! engine.getSong().mixer[0].muted && engine.getSong().mainVolume > 0.1f);
        dir.deleteRecursively();
    }
