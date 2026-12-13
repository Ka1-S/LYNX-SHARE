    // Round 190yh (0.1.35 audit batches B11 formats leftovers + B9 release process). Included in the app class of
    // Main.cpp; --formatsci190yhtest <report> and --selftest "formatsci190yh".
    //   - a 64-bit float WAV is read (JUCE's reader refuses more than 32 bits), plain and WAVE_FORMAT_EXTENSIBLE;
    //   - a 5.1 WAV plays as its stereo downmix (centre and surrounds at -3 dB, no LFE) instead of its first two channels;
    //   - a sample that exists but cannot be decoded is named in the import report with a reason (undecodable_samples=),
    //     and the reason helper tells an empty file, a non-audio file and a damaged WAV apart;
    //   - the headless open (--export / --convert190rm) takes a .dawproject and a zipped project package;
    //   - Move pattern up on the first pattern (and down on the last) adds no undo step and leaves the project unchanged.
    juce::String formatsci190yhCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const juce::TemporaryFile folderName ("formatsci190yh");
        const auto dir = folderName.getFile();
        dir.createDirectory();
        const struct Cleanup
        {
            juce::File d;
            ~Cleanup() { d.deleteRecursively(); }
        } cleanup { dir };

        // ---- 64-bit float WAV -----------------------------------------------------------------------------------------
        const auto writeFloat64 = [] (const juce::File& f, bool extensible) {
            juce::MemoryOutputStream o;
            const int channels = 2, rate = 48000, frames = 100;
            const auto fmtSize = extensible ? 40 : 16;
            const auto dataSize = frames * channels * 8;
            o.write ("RIFF", 4);
            o.writeInt (4 + (8 + fmtSize) + (8 + dataSize));
            o.write ("WAVEfmt ", 8);
            o.writeInt (fmtSize);
            o.writeShort ((short) (extensible ? 0xFFFE : 3));
            o.writeShort ((short) channels);
            o.writeInt (rate);
            o.writeInt (rate * channels * 8);
            o.writeShort ((short) (channels * 8));
            o.writeShort (64);
            if (extensible)
            {
                o.writeShort (22);
                o.writeShort (64);
                o.writeInt (3); // (front left, front right)
                const unsigned char floatGuid[16] = { 3, 0, 0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 };
                o.write (floatGuid, 16);
            }
            o.write ("data", 4);
            o.writeInt (dataSize);
            for (int i = 0; i < frames; ++i)
            {
                o.writeDouble (i / 100.0);
                o.writeDouble (-i / 100.0);
            }
            return f.replaceWithData (o.getData(), o.getDataSize());
        };
        for (const auto extensible : { false, true })
        {
            const auto f = dir.getChildFile (extensible ? "f64ext.wav" : "f64.wav");
            writeFloat64 (f, extensible);
            SampleLibrary library;
            const auto s = library.load (f.getFullPathName());
            const auto ok = s != nullptr && s->frames() == 100 && std::abs (s->sampleRate - 48000.0) < 0.5 && s->left.size() == 100
                            && s->right.size() == 100 && std::abs (s->left[50] - 0.5f) < 1.0e-6f && std::abs (s->right[50] + 0.5f) < 1.0e-6f;
            check (juce::String ("a 64-bit float WAV is read") + (extensible ? " (WAVE_FORMAT_EXTENSIBLE)" : ""), ok,
                   s == nullptr ? juce::String ("not read") : juce::String ((int) s->frames()) + " frames at " + juce::String (s->sampleRate));
        }

        // ---- 5.1 WAV: the stereo downmix -------------------------------------------------------------------------------
        {
            const auto f = dir.getChildFile ("surround.wav");
            {
                juce::WavAudioFormat wav;
                auto stream = f.createOutputStream();
                if (std::unique_ptr<juce::AudioFormatWriter> writer (stream != nullptr ? wav.createWriterFor (stream.get(), 44100.0, juce::AudioChannelSet::create5point1(), 32, {}, 0) : nullptr);
                    writer != nullptr)
                {
                    stream.release(); // (the writer owns it)
                    juce::AudioBuffer<float> b (6, 256);
                    const auto layout = juce::AudioChannelSet::create5point1();
                    for (int ch = 0; ch < 6; ++ch)
                    {
                        const auto type = layout.getTypeOfChannel (ch);
                        const auto v = type == juce::AudioChannelSet::left ? 0.5f : type == juce::AudioChannelSet::centre ? 0.4f
                                     : type == juce::AudioChannelSet::LFE ? 0.9f : type == juce::AudioChannelSet::leftSurround ? 0.2f : 0.0f;
                        juce::FloatVectorOperations::fill (b.getWritePointer (ch), v, 256);
                    }
                    writer->writeFromAudioSampleBuffer (b, 0, 256);
                }
            }
            SampleLibrary library;
            const auto s = library.load (f.getFullPathName());
            const auto l = s != nullptr && ! s->left.empty() ? s->left[100] : -1.0f, r = s != nullptr && ! s->right.empty() ? s->right[100] : -1.0f;
            const auto wantL = 0.5f + 0.70710678f * (0.4f + 0.2f), wantR = 0.70710678f * 0.4f;
            check ("a 5.1 WAV plays as its stereo downmix (centre and surrounds at -3 dB, LFE left out), not its first two channels",
                   std::abs (l - wantL) < 1.0e-3f && std::abs (r - wantR) < 1.0e-3f,
                   "L " + juce::String (l, 4) + " (want " + juce::String (wantL, 4) + "), R " + juce::String (r, 4) + " (want " + juce::String (wantR, 4) + ")");
        }

        // ---- an undecodable sample: the reason and the import report line ----------------------------------------------
        const auto empty = dir.getChildFile ("empty.wav"), text = dir.getChildFile ("notes.wav"), broken = dir.getChildFile ("broken.wav");
        empty.create();
        text.replaceWithText ("hello, this is not audio");
        {
            juce::MemoryOutputStream o;
            o.write ("RIFF", 4);
            o.writeInt (100);
            o.write ("WAVEjunkjunkjunkjunkjunkjunk", 28);
            broken.replaceWithData (o.getData(), o.getDataSize());
        }
        check ("the reason: an empty file", undecodableReason (empty) == "the file is empty", undecodableReason (empty));
        check ("the reason: not an audio file", undecodableReason (text) == "not an audio format LYNX reads", undecodableReason (text));
        check ("the reason: a damaged WAV", juce::String (undecodableReason (broken)).contains ("WAV file"), undecodableReason (broken));
        {
            // (FL keeps zero-length WAVs inside some templates: silent in FL too, not reported as a decoding failure)
            const auto none = dir.getChildFile ("noframes.wav");
            {
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::OutputStream> stream (none.createOutputStream());
                std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), 44100.0, 2, 32, {}, 0));
                if (writer != nullptr)
                    stream.release();
            }
            check ("the reason: a WAV without frames is no failure (\"\")", none.getSize() > 0 && undecodableReason (none).empty(),
                   juce::String (undecodableReason (none)) + " (" + juce::String (none.getSize()) + " bytes)");
        }
        {
            Song song;
            song.channels.clear();
            song.patterns.clear();
            song.playlist.clear();
            song.playlistTracks.resize (1);
            song.mixer = Song::defaultMixer (1);
            song.mode = PlayMode::song;
            ChannelDef c;
            c.name = "Broken";
            c.instrument = InstrumentKind::audioClip;
            c.samplePath = broken.getFullPathName().toStdString();
            song.channels.push_back (c);
            Clip clip;
            clip.kind = ClipKind::audio;
            clip.channel = 0;
            clip.track = 0;
            clip.start = 0;
            clip.length = 4 * ppq;
            song.playlist.push_back (clip);
            DawProjectExportOptions eo;
            eo.sampleFormat = [] (const std::string&, double& seconds, int& rate, int& channels) {
                seconds = 2.0;
                rate = 44100;
                channels = 2;
                return true;
            };
            const auto out = exportDawProject (song, eo);
            const auto file = dir.getChildFile ("broken.dawproject");
            file.replaceWithData (out.bytes.data(), out.bytes.size());
            AudioEngine loader (false);
            juce::String error;
            const HeadlessUnpacked unpacked;
            const auto opened = openHeadless (loader, file, unpacked.dir, error);
            check ("the headless open takes a .dawproject (LYNX --export used the .lynx reader on it)", opened, error);
            const auto& r = loader.getImportReport();
            auto named = false;
            for (const auto& [line, count] : r.notReproduced)
                named = named || (line.find ("Could not decode broken.wav") != std::string::npos && line.find ("WAV file") != std::string::npos);
            check ("an undecodable sample is counted and named with its reason in the import report", r.undecodableSamples == 1 && named,
                   "undecodable " + juce::String (r.undecodableSamples) + ", missing " + juce::String (r.missingSamples));
        }

        // ---- a zipped project package through the headless open --------------------------------------------------------
        {
            auto song = Song::makeDefault();
            song.channels.resize (std::min<std::size_t> (song.channels.size(), 3));
            song.channels[0].name = "Packed";
            const auto lynxFile = dir.getChildFile ("Packed.lynx");
            juce::String error;
            const auto saved = ProjectFile::save (song, lynxFile, error);
            const auto zip = dir.getChildFile ("Packed.zip");
            {
                juce::ZipFile::Builder builder;
                builder.addFile (lynxFile, 9, "Packed/Packed.lynx");
                juce::FileOutputStream os (zip);
                os.setPosition (0);
                os.truncate();
                builder.writeToStream (os, nullptr);
            }
            AudioEngine loader (false);
            const HeadlessUnpacked unpacked;
            const auto opened = saved && openHeadless (loader, zip, unpacked.dir, error);
            check ("the headless open takes a zipped project package (audit G-packages)",
                   opened && ! loader.getSong().channels.empty() && loader.getSong().channels[0].name == "Packed", error);
        }

        // ---- H-pluginState: a plugin state of more than 10 MB survives the .lynx save and load (Kontakt / sampler states) --
        {
            auto song = Song::makeDefault();
            song.channels.resize (1);
            auto& c = song.channels[0];
            c.instrument = InstrumentKind::plugin;
            c.plugin.id = "VST3-Big State-1234";
            c.plugin.name = "Big State";
            juce::MemoryBlock raw (12u << 20);
            juce::Random random (190);
            for (std::size_t i = 0; i < raw.getSize(); i += 4)
                *reinterpret_cast<juce::uint32*> (static_cast<char*> (raw.getData()) + i) = (juce::uint32) random.nextInt();
            const auto state = raw.toBase64Encoding();
            c.plugin.state = state.toStdString();
            c.pluginState = std::vector<std::uint8_t> (8u << 20, (std::uint8_t) 0x5A);
            const auto file = dir.getChildFile ("BigState.lynx");
            juce::String error;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto saved = ProjectFile::save (song, file, error);
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            const auto back = saved ? ProjectFile::load (file, error) : std::nullopt;
            const auto t2 = juce::Time::getMillisecondCounterHiRes();
            const auto same = back && ! back->channels.empty() && back->channels[0].plugin.state.str() == c.plugin.state.str()
                              && back->channels[0].pluginState.size() == c.pluginState.size()
                              && back->channels[0].pluginState.vec() == c.pluginState.vec();
            check ("a 12 MB plugin state and an 8 MB FL state come back from the .lynx byte for byte", same,
                   error + " file " + juce::String (file.getSize() / (1 << 20)) + " MB, save " + juce::String (juce::roundToInt (t1 - t0)) + " ms, load "
                       + juce::String (juce::roundToInt (t2 - t1)) + " ms");
            log << "info H-pluginState: save " << juce::roundToInt (t1 - t0) << " ms, load " << juce::roundToInt (t2 - t1) << " ms, "
                << file.getSize() / (1 << 20) << " MB\n";
        }

        // ---- J-undo: moving the first pattern up adds no undo step -----------------------------------------------------
        {
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.patterns.resize (3);
            for (std::size_t i = 0; i < song.patterns.size(); ++i)
                song.patterns[i].name = "P" + std::to_string (i + 1);
            song.currentPattern = 0;
            offline.setSong (song);
            MainComponent ui (offline, false);
            ui.setSize (1200, 800);
            offline.markSaved();
            const auto position = offline.getHistoryPosition();
            ui.runActionForSnapshot ("pattern.moveUp");
            check ("Move pattern up on the first pattern: no undo step, the project unchanged (FL)",
                   offline.getHistoryPosition() == position && ! offline.isModified() && offline.getSong().patterns[0].name == "P1",
                   "history " + juce::String (position) + " -> " + juce::String (offline.getHistoryPosition()) + (offline.isModified() ? ", modified" : ""));
            offline.editSong ([] (Song& s) { s.currentPattern = 2; }, false);
            offline.markSaved();
            const auto atLast = offline.getHistoryPosition();
            ui.runActionForSnapshot ("pattern.moveDown");
            check ("... and Move pattern down on the last one", offline.getHistoryPosition() == atLast && ! offline.isModified());
            offline.editSong ([] (Song& s) { s.currentPattern = 0; }, false);
            ui.runActionForSnapshot ("pattern.moveDown");
            check ("... while a move with room still moves it, as one undo step",
                   offline.getSong().patterns[1].name == "P1" && offline.getHistoryPosition() == atLast + 1 && offline.isModified());
        }
        return result;
    }
