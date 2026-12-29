    // Round 193c (issue #548): Tools › Convert audio files...
    // LYNX --round193cshot <prefix> [--shot-scale 1.5 --shot-suffix @150]: the window empty, filled, at work and finished,
    // offscreen; writes <prefix>-<empty|list|running|done>.png. Included in the app class of Main.cpp (savePng).
    void runRound193cShot (const juce::String& prefix)
    {
        using namespace lynx;
        using convert::State;
        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Drum recordings");
        using F = convert::Facts;
        auto row = [&root] (const char* file, F facts, State state, float progress, const char* target, const juce::String& note = {}) {
            convert::Row r;
            r.source = root.getChildFile (juce::CharPointer_UTF8 (file));
            r.root = root;
            r.facts = facts;
            r.state = state;
            r.progress = progress;
            r.target = juce::CharPointer_UTF8 (target);
            r.note = note;
            return r;
        };
        const F wav24 { 48000, 2, 24, false, 0.8 };
        std::vector<convert::Row> work {
            row ("Kick 01.wav", wav24, State::done, 1.0f, "Kick 01.flac"),
            row ("Snare tight.wav", wav24, State::done, 1.0f, "Snare tight (2).flac"),
            row ("Room mics long take.aif", { 96000, 2, 24, false, 5421.0 }, State::running, 0.42f, ""),
            row ("\xe3\x82\xb7\xe3\x83\xb3\xe3\x83\x90\xe3\x83\xab.wav", { 44100, 2, 32, true, 3.2 }, State::running, 0.81f, "\xe3\x82\xb7\xe3\x83\xb3\xe3\x83\x90\xe3\x83\xab.flac"),
            row ("Hat (broken download).wav", {}, State::failed, 0.0f, "", "not an audio format LYNX SHARE reads"),
            row ("Tom low.ogg", { 44100, 1, 0, false, 1.4 }, State::waiting, 0.0f, ""),
            row ("Overheads take with a very long descriptive file name, second microphone pair.mp3", { 44100, 2, 0, false, 212.0 }, State::waiting, 0.0f, ""),
            row ("Film mix.wav", { 48000, 6, 24, false, 64.0 }, State::waiting, 0.0f, "Film mix.flac"),
        };
        auto listed = work, over = work;
        for (auto& r : listed)
            r.state = State::waiting;
        for (auto& r : over)
            if (r.state != State::failed)
            {
                r.state = State::done;
                if (r.target.isEmpty())
                    r.target = r.source.getFileNameWithoutExtension() + ".flac";
            }
        convert::Settings s;
        s.out.format = exportopts::Format::flac;
        auto mp3 = s;
        mp3.out.format = exportopts::Format::mp3;
        mp3.besideSource = false;
        mp3.folder = "/home/me/Music/Converted";
        const auto fitted = getCommandLineParameterArray().contains ("--fit-screen");
        const auto shoot = [&prefix, fitted] (const char* name, const std::vector<convert::Row>& rows, const convert::Settings& settings, bool running) {
            const auto panel = convertui::makeForShot (rows, settings, running);
            if (fitted) // (--fit-screen: as high as the window's content gets on this screen)
                panel->setSize (panel->getWidth(), convertui::contentHeight (contentHeightOnScreen()));
            savePng (shot::snapshot (*panel), prefix + "-" + name + ".png");
        };
        shoot ("empty", {}, s, false);
        shoot ("list", listed, mp3, false);
        shoot ("listflac", listed, s, false);
        shoot ("running", work, s, true);
        shoot ("done", over, s, false);
        quit();
    }

    // --round193ctest <report> runs this alone, --selftest too: the converter with real files in a folder of its own, driven
    // through the window's own controls. Proofs with other programs' files and with full disks: HANDOFF 193c.
    juce::String round193cCheck (juce::String& log)
    {
        juce::String result = "OK";
        const std::function<void (const juce::String&, bool, const juce::String&)> check = [&] (const juce::String& what, bool ok, const juce::String& detail) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-round193c-" + juce::String (juce::Time::currentTimeMillis()));
        // (the user's own choices and presets come back afterwards)
        const auto choices = lynx::platform::settingsFile ("convert-settings.txt"), presets = lynx::platform::settingsFile ("convert-presets.txt");
        const auto oldChoices = choices.loadFileAsString(), oldPresets = presets.loadFileAsString();
        const auto hadChoices = choices.existsAsFile(), hadPresets = presets.existsAsFile();
        lynx::convertui::shutdown();
        choices.deleteFile();
        presets.deleteFile();
        round193cEngine (check, dir.getChildFile ("engine"));
        round193cWindow (check, dir.getChildFile ("window"));
        round193cLow (check);
        round192fHighRates (check, dir.getChildFile ("rates"));
        round193cPlaces (check, dir.getChildFile ("places"));
        round193cNumpadPlaces (check); // (Q91)
        lynx::convertui::shutdown();
        log << "note " << round193cTimes (dir.getChildFile ("times")) << "\n";
        hadChoices ? (void) choices.replaceWithText (oldChoices) : (void) choices.deleteFile();
        hadPresets ? (void) presets.replaceWithText (oldPresets) : (void) presets.deleteFile();
        dir.deleteRecursively();
        return result;
    }

    using Check193c = std::function<void (const juce::String&, bool, const juce::String&)>;

    // a sound file with noise in it: `bits` 16 / 24 / 32 (float), its title "Title", its samples back in `samples`
    static bool sound193c (const juce::File& file, int bits, int channels, int frames, juce::AudioBuffer<float>& samples, double rate = 48000.0)
    {
        samples.setSize (channels, frames);
        juce::Random random (frames + bits);
        const auto steps = bits == 32 ? 8388608 : 1 << (bits - 1);
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < frames; ++i)
                samples.setSample (c, i, (float) (random.nextInt (steps) - steps / 2) / (float) steps);
        file.getParentDirectory().createDirectory();
        file.deleteFile();
        std::unique_ptr<juce::FileOutputStream> out (file.createOutputStream());
        if (out == nullptr)
            return false;
        std::unique_ptr<juce::AudioFormatWriter> writer (juce::WavAudioFormat().createWriterFor (out.get(), rate, (unsigned) channels, bits, {}, 0));
        if (writer == nullptr)
            return false;
        out.release();
        return writer->writeFromAudioSampleBuffer (samples, 0, frames);
    }
    static bool same193c (const juce::File& file, const juce::AudioBuffer<float>& samples, float within)
    {
        lynx::SampleLibrary library;
        const auto reader = library.openEveryChannel (file);
        if (reader == nullptr || (int) reader->numChannels != samples.getNumChannels() || std::abs (reader->lengthInSamples - samples.getNumSamples()) > (within > 0.0f ? 2400 : 0))
            return false;
        juce::AudioBuffer<float> back (samples.getNumChannels(), samples.getNumSamples());
        back.clear();
        if (! reader->read (&back, 0, samples.getNumSamples(), 0, true, true))
            return false;
        if (within > 0.0f) // (a lossy format: about as loud)
            return std::abs (back.getRMSLevel (0, 0, back.getNumSamples()) - samples.getRMSLevel (0, 0, samples.getNumSamples())) < within;
        for (int c = 0; c < samples.getNumChannels(); ++c)
            for (int i = 0; i < samples.getNumSamples(); ++i)
                if (back.getSample (c, i) != samples.getSample (c, i))
                    return false;
        return true;
    }
    static juce::MemoryBlock contents193c (const juce::File& f)
    {
        juce::MemoryBlock b;
        f.loadFileAsData (b);
        return b;
    }
    static int leftovers193c (const juce::File& dir) { return dir.getNumberOfChildFiles (juce::File::findFiles, "*.part") + dir.getNumberOfChildFiles (juce::File::findFiles, ".lynx-convert-*"); }

    static void round193cEngine (const Check193c& check, const juce::File& dir)
    {
        using namespace lynx;
        using namespace lynx::convert;
        using F = exportopts::Format;
        juce::AudioBuffer<float> samples, surround;
        const auto wav = dir.getChildFile ("Kick.wav"), wide = dir.getChildFile ("Wide.wav");
        check ("the inputs", sound193c (wav, 24, 2, 40000, samples) && sound193c (wide, 16, 6, 9000, surround), {});
        const auto before = contents193c (wav);
        std::atomic<bool> stop { false };
        Control control;
        control.cancel = &stop;
        const auto out = dir.getChildFile ("out");
        Settings s;
        for (int f = 0; f < exportopts::formatCount; ++f)
        {
            s.out.format = (F) f;
            if (s.out.format == F::aac && ! aac::available())
                continue;
            const auto name = juce::String (exportopts::formatName (s.out.format));
            const auto lossless = s.out.format == F::wav || s.out.format == F::flac || s.out.format == F::aiff;
            const auto file = out.getChildFile ("Kick" + juce::String (extensionOf (s)));
            const auto r = convertFile (wav, [file] { return file; }, s, control);
            check ("WAV to " + name + (lossless ? ": every sample" : ": as loud and as long"), r.state == State::done && r.written == file && same193c (file, samples, lossless ? 0.0f : 0.05f), r.note);
            if (lossless) // (and back again)
            {
                auto w = s;
                w.out.format = F::wav;
                const auto again = out.getChildFile ("again " + name + ".wav");
                const auto b = convertFile (file, [again] { return again; }, w, control);
                check (name + " to WAV: every sample", b.state == State::done && same193c (again, samples, 0.0f), b.note);
                const auto six = out.getChildFile ("Wide" + juce::String (extensionOf (s)));
                const auto a = convertFile (wide, [six] { return six; }, s, control);
                check ("5.1 to " + name + ": every sample", a.state == State::done && same193c (six, surround, 0.0f), a.note);
            }
        }
        {
            // Ogg Vorbis has an order of the speakers of its own: six channels, each with its own loudness, come back in place
            for (int c = 0; c < 6; ++c)
                surround.applyGain (c, 0, surround.getNumSamples(), 1.0f / (float) (c + 1));
            const auto steps = dir.getChildFile ("Steps.wav"), ogg = out.getChildFile ("Steps.ogg");
            std::unique_ptr<juce::AudioFormatWriter> writer (juce::WavAudioFormat().createWriterFor (steps.createOutputStream().release(), 48000.0, 6, 24, {}, 0));
            const auto wrote = writer != nullptr && writer->writeFromAudioSampleBuffer (surround, 0, surround.getNumSamples());
            writer.reset();
            auto o = s;
            o.out.format = F::ogg;
            convertFile (steps, [ogg] { return ogg; }, o, control);
            juce::String levels;
            auto right = wrote;
            if (const auto reader = SampleLibrary().openEveryChannel (ogg); reader != nullptr && reader->numChannels == 6)
            {
                auto back = o; // (read by the converter, whose streams are the ones that sort them)
                back.out.format = F::wav;
                const auto wavAgain = out.getChildFile ("Steps again.wav");
                convertFile (ogg, [wavAgain] { return wavAgain; }, back, control);
                juce::AudioBuffer<float> b (6, surround.getNumSamples());
                b.clear();
                if (const auto r = SampleLibrary().openEveryChannel (wavAgain))
                    r->read (&b, 0, b.getNumSamples(), 0, true, true);
                for (int c = 0; c < 6; ++c)
                {
                    const auto ratio = b.getRMSLevel (c, 0, b.getNumSamples()) / surround.getRMSLevel (c, 0, surround.getNumSamples());
                    levels << juce::String (ratio, 2) << " ";
                    right = right && (c == 3 || std::abs (ratio - 1.0f) < 0.2f); // (the fourth is the bass channel: the encoder keeps only its lows)
                }
                // and in the file itself Vorbis' order: left, centre, right
                juce::AudioBuffer<float> raw (6, surround.getNumSamples());
                raw.clear();
                reader->read (raw.getArrayOfWritePointers(), 6, 0, raw.getNumSamples());
                right = right && std::abs (raw.getRMSLevel (1, 0, raw.getNumSamples()) / surround.getRMSLevel (2, 0, raw.getNumSamples()) - 1.0f) < 0.2f;
            }
            else
                right = false;
            check ("5.1 to OGG and back: every speaker in its place", right, levels);
        }
        check ("the source file is untouched", contents193c (wav) == before, {});

        {
            // text, markers and the loop: WAV at 48 kHz to AIFF at 24 kHz and back to WAV, the places at half the frames
            audiotags::Tags t;
            t.title = "Title";
            t.artist = "J\xc3\xb6rg";
            t.marks = { { 4000, 0, "Verse" }, { 20000, 0, "Chorus" } };
            t.loopStart = 8000;
            t.loopEnd = 32000;
            t.rootKey = 57;
            const auto tagged = dir.getChildFile ("Tagged.wav"), aiff = out.getChildFile ("Tagged.aif"), back = out.getChildFile ("Tagged.wav");
            wav.copyFileTo (tagged);
            {
                const auto chunks = audiotags::wavChunks (t, 48000);
                juce::FileOutputStream more (tagged);
                more.write (chunks.data(), chunks.size());
                const auto size = (int) more.getPosition() - 8;
                more.setPosition (4);
                more.writeInt (size);
            }
            const auto tagsOf = [] (const juce::File& f) {
                juce::MemoryBlock b;
                f.loadFileAsData (b);
                return audiotags::read ({ (std::uint64_t) b.getSize(), [&b] (std::int64_t pos, void* into, std::size_t n) -> std::size_t {
                    const auto left = pos < 0 || pos >= (std::int64_t) b.getSize() ? std::size_t() : std::min (n, b.getSize() - (std::size_t) pos);
                    std::memcpy (into, static_cast<const char*> (b.getData()) + (left > 0 ? pos : 0), left);
                    return left;
                } });
            };
            auto half = s, plain = s;
            half.out.format = F::aiff;
            half.rate = 24000;
            plain.out.format = F::wav;
            convertFile (tagged, [aiff] { return aiff; }, half, control);
            convertFile (aiff, [back] { return back; }, plain, control);
            const auto r = tagsOf (back);
            check ("title, artist, markers, loop and root key go along, through a new sample rate",
                   r.title == t.title && r.artist == t.artist && r.marks.size() == 2 && r.marks[0].start == 2000 && r.marks[0].name == "Verse" && r.marks[1].start == 10000 && r.loopStart == 4000 && r.loopEnd == 16000
                       && r.rootKey == 57, juce::String (r.title) + " " + juce::String ((int) r.marks.size()) + " " + juce::String (r.loopStart) + "-" + juce::String (r.loopEnd) + " " + juce::String (r.rootKey));
            plain.details = false;
            const auto bare = out.getChildFile ("Bare.wav");
            convertFile (tagged, [bare] { return bare; }, plain, control);
            check ("switched off: none of it", bare.existsAsFile() && ! tagsOf (bare).any(), {});
        }

        // a name that is taken while the work runs: another one, and the file there stays
        s.out.format = F::flac;
        const auto mine = dir.getChildFile ("mine.flac"), next = dir.getChildFile ("next.flac");
        mine.replaceWithText ("mine");
        int asked = 0;
        const auto taken = convertFile (wav, [&] { return ++asked == 1 ? mine : next; }, s, control);
        check ("a taken name is never replaced", taken.state == State::done && taken.written == next && mine.loadFileAsString() == "mine" && asked == 2, juce::String (asked));

        // cancelled in the middle: nothing stays
        int asks = 0;
        Control middle = control;
        middle.progress = [&] (float) { stop = ++asks > 1; };
        juce::AudioBuffer<float> longer;
        const auto big = dir.getChildFile ("Long.wav"), never = dir.getChildFile ("Never.flac");
        sound193c (big, 16, 2, 480000, longer);
        const auto cancelled = convertFile (big, [never] { return never; }, s, middle);
        check ("cancelled in the middle: no file, nothing left over", cancelled.state == State::cancelled && ! never.exists() && leftovers193c (dir) == 0, juce::String (asks));
        stop = false;

        // damaged and empty files say why; what can be read of a cut one is kept and marked
        const auto empty = dir.getChildFile ("Empty.wav"), text = dir.getChildFile ("Text.mp3"), cut = dir.getChildFile ("Cut.wav");
        empty.create();
        text.replaceWithText ("this is no sound at all, only words");
        juce::MemoryBlock bytes;
        wav.loadFileAsData (bytes);
        cut.replaceWithData (bytes.getData(), bytes.getSize() / 2);
        const auto e = convertFile (empty, [never] { return never; }, s, control), t = convertFile (text, [never] { return never; }, s, control);
        check ("an empty file and one without sound fail with a reason", e.state == State::failed && t.state == State::failed && e.note.isNotEmpty() && t.note.isNotEmpty() && ! never.exists(), e.note + " | " + t.note);
        const auto half = dir.getChildFile ("Half.flac");
        const auto c = convertFile (cut, [half] { return half; }, s, control);
        check ("a cut file: what is there, and a note", c.state == State::done && half.existsAsFile() && c.note.isNotEmpty(), c.note);

        // the choices for the sound
        auto shaped = s;
        shaped.level = Level::peak;
        shaped.levelDb = -6.0;
        shaped.channels = 1;
        shaped.rate = 44100;
        const auto quiet = dir.getChildFile ("Quiet.flac");
        convertFile (wav, [quiet] { return quiet; }, shaped, control);
        SampleLibrary library;
        if (const auto reader = library.openEveryChannel (quiet))
        {
            juce::AudioBuffer<float> b (1, (int) reader->lengthInSamples);
            reader->read (&b, 0, b.getNumSamples(), 0, true, false);
            const auto peak = juce::Decibels::gainToDecibels (b.getMagnitude (0, b.getNumSamples()));
            check ("mono, 44.1 kHz, peak at -6 dB", reader->numChannels == 1 && reader->sampleRate == 44100.0 && std::abs (peak + 6.0f) < 0.05f && std::abs (b.getNumSamples() - 36750) <= 1, juce::String (peak, 3));
        }
        else
            check ("mono, 44.1 kHz, peak at -6 dB", false, "no file");
    }

    static void round193cWindow (const Check193c& check, const juce::File& dir)
    {
        using namespace lynx;
        using namespace lynx::convert;
        juce::AudioBuffer<float> samples;
        const auto wait = [] {
            for (int i = 0; i < 24000 && convertui::updateForCheck(); ++i)
                juce::Thread::sleep (10);
            convertui::updateForCheck();
        };
        const auto count = [] (State state) {
            const auto rows = convertui::rowsForCheck();
            return (int) std::count_if (rows.begin(), rows.end(), [state] (const Row& r) { return r.state == state; });
        };
        const auto folder = dir.getChildFile ("Drums");
        for (const auto* n : { "Kick.wav", "Snare 2.wav", "Snare 10.wav", "deep/Tom.wav", "deep/._Tom.wav" })
            sound193c (folder.getChildFile (n), 24, 2, 3000, samples);
        folder.getChildFile ("Float.wav").deleteFile();
        sound193c (folder.getChildFile ("Float.wav"), 32, 2, 3000, samples);
        folder.getChildFile ("notes.txt").replaceWithText ("no sound");
        folder.getChildFile ("Broken.wav").replaceWithText ("no sound either");

        auto panel = convertui::makePanel (nullptr);
        const auto box = [&panel] (const char* id) { return dynamic_cast<juce::ComboBox*> (panel->findChildWithID (juce::String ("convert.") + id)); };
        const auto button = [&panel] (const char* id) { return dynamic_cast<juce::Button*> (panel->findChildWithID (juce::String ("convert.") + id)); };
        const auto text = [&panel] (const char* id) { return dynamic_cast<juce::TextEditor*> (panel->findChildWithID (juce::String ("convert.") + id)); };
        auto* list = dynamic_cast<juce::ListBox*> (panel->findChildWithID ("convert.list"));
        auto* drops = dynamic_cast<juce::FileDragAndDropTarget*> (panel.get());
        const auto rowText = [list] (int i) { return list->getListBoxModel()->getNameForRow (i); };
        const auto choose = [] (juce::ComboBox* b, int id) { b->setSelectedId (id, juce::sendNotificationSync); };
        if (list == nullptr || drops == nullptr || box ("format") == nullptr || button ("go") == nullptr || text ("name") == nullptr)
            return check ("the window's controls", false, {});

        check ("an empty list: nothing to convert", ! button ("go")->isEnabled(), {});
        drops->filesDropped ({ folder.getFullPathName(), folder.getChildFile ("notes.txt").getFullPathName(), folder.getChildFile ("Kick.wav").getFullPathName() }, 10, 10);
        wait();
        juce::StringArray names;
        for (const auto& r : convertui::rowsForCheck())
            names.add (r.source.getFileName());
        check ("a dropped folder: its audio files once each, subfolders too, in order", names.joinIntoString (",") == "Broken.wav,deep/Tom.wav,Float.wav,Kick.wav,Snare 2.wav,Snare 10.wav" || names.joinIntoString (",") == "Broken.wav,Tom.wav,Float.wav,Kick.wav,Snare 2.wav,Snare 10.wav",
               names.joinIntoString (","));

        choose (box ("format"), (int) exportopts::Format::flac + 1);
        const auto at = names.indexOf ("Float.wav"), kick = names.indexOf ("Kick.wav");
        check ("32 bit float to FLAC: the list says 24 bit", rowText (at).endsWith ("Float.flac, " + tr ("24-bit")), rowText (at));
        check ("a 24 bit file to FLAC: only its name", rowText (kick).endsWith ("Kick.flac"), rowText (kick));

        // Browser's own drag
        const auto extra = dir.getChildFile ("From the Browser.wav");
        sound193c (extra, 16, 1, 2000, samples);
        auto* own = dynamic_cast<juce::DragAndDropTarget*> (panel.get());
        const juce::DragAndDropTarget::SourceDetails drag (juce::String (BrowserComponent::dragDescription) + "|" + extra.getFullPathName(), panel.get(), { 5, 5 });
        const auto takes = own != nullptr && own->isInterestedInDragSource (drag);
        if (takes)
            own->itemDropped (drag);
        wait();
        check ("a file dragged from LYNX's Browser goes into the list", takes && convertui::rowsForCheck().size() == 7, juce::String ((int) convertui::rowsForCheck().size()));

        // one folder for all, the subfolders kept; the choices are locked meanwhile
        const auto target = dir.getChildFile ("Converted");
        button ("inFolder")->setToggleState (true, juce::sendNotificationSync);
        button ("inFolder")->onClick();
        text ("folder")->setText (target.getFullPathName(), juce::sendNotificationSync);
        text ("folder")->onTextChange();
        text ("name")->setText ("$name $number", juce::sendNotificationSync);
        text ("name")->onTextChange();
        check ("next to each source or into one folder: one of the two", ! button ("beside")->getToggleState() && button ("inFolder")->getToggleState(), {});
        button ("go")->onClick();
        check ("while it runs: the choices and the name are locked, Cancel is there", ! text ("name")->isEnabled() && ! box ("format")->isEnabled() && ! button ("wildcards")->isEnabled() && button ("cancel")->isVisible(), {});
        wait();
        check ("six converted, the broken one says why", count (State::done) == 6 && count (State::failed) == 1 && rowText (0).contains (tr ("not an audio format LYNX SHARE reads")), rowText (0));
        check ("the names and the subfolder", target.getChildFile ("Kick 4.flac").existsAsFile() && target.getChildFile ("deep").getNumberOfChildFiles (juce::File::findFiles) == 1, rowText (kick));
        check ("nothing left over", leftovers193c (target) == 0 && leftovers193c (target.getChildFile ("deep")) == 0, {});

        // repaired: Convert again does that one only
        sound193c (folder.getChildFile ("Broken.wav"), 16, 2, 3000, samples);
        const auto wrote = target.getChildFile ("Kick 4.flac").getLastModificationTime();
        check ("Convert can run again for the failed one", button ("go")->isEnabled(), {});
        button ("go")->onClick();
        wait();
        check ("the second run: only the failed one", count (State::done) == 7 && target.getNumberOfChildFiles (juce::File::findFiles) == 6 && target.getChildFile ("Kick 4.flac").getLastModificationTime() == wrote
                   && target.getChildFile ("Broken 1.flac").existsAsFile(), juce::String (target.getNumberOfChildFiles (juce::File::findFiles)));
        check ("all done: Convert has nothing to do", ! button ("go")->isEnabled(), {});

        // presets: every choice and back
        choose (box ("level"), 3);
        const auto kept = convertui::settingsForCheck();
        const auto text2 = toText (kept);
        check ("the choices as text and back", settingsFromText (text2) == kept, juce::String (text2).replace ("\n", " "));
        platform::settingsFile ("convert-presets.txt").replaceWithText (juce::String (presetsToText (withPreset (withPreset ({}, { "Zwei", kept }), { "eins", Settings {} }))));

        // the window closes while files are converted: the work goes on, and a new window shows it
        check ("another sound: every file is to do again", count (State::waiting) == 7, juce::String (count (State::waiting)));
        button ("go")->onClick();
        panel = nullptr;
        wait();
        check ("the window closed meanwhile: the files are done all the same", count (State::done) == 7, juce::String (count (State::done)));
        panel = convertui::makePanel (nullptr);
        list = dynamic_cast<juce::ListBox*> (panel->findChildWithID ("convert.list"));
        check ("opened again: the list with its results", list != nullptr && list->getListBoxModel()->getNumRows() == 7, {});

        // Cancel at once
        choose (box ("level"), 1);
        button ("go")->onClick();
        button ("cancel")->onClick();
        const auto t = juce::Time::getMillisecondCounter();
        wait();
        check ("Cancel: soon over, nothing half-written", count (State::waiting) == 0 && count (State::running) == 0 && count (State::done) + count (State::cancelled) == 7 && leftovers193c (target) == 0
                   && juce::Time::getMillisecondCounter() - t < 5000, juce::String ((int) (juce::Time::getMillisecondCounter() - t)) + " ms");
        panel = nullptr;
        convertui::shutdown();

        // the app quits while files are converted: nothing half-written stays
        juce::AudioBuffer<float> longer;
        const auto quit = dir.getChildFile ("quit"), quitTo = dir.getChildFile ("quit new");
        for (int i = 0; i < 4; ++i)
            sound193c (quit.getChildFile ("Long " + juce::String (i) + ".wav"), 16, 2, 400000 + i, longer);
        panel = convertui::makePanel (nullptr);
        text ("folder")->setText (quitTo.getFullPathName(), juce::sendNotificationSync);
        text ("folder")->onTextChange();
        dynamic_cast<juce::FileDragAndDropTarget*> (panel.get())->filesDropped ({ quit.getFullPathName() }, 10, 10);
        wait();
        button ("go")->onClick();
        for (int i = 0; i < 20000 && leftovers193c (quitTo) == 0 && quitTo.getNumberOfChildFiles (juce::File::findFiles) == 0; ++i)
            juce::Thread::sleep (1);
        const auto begun = quitTo.isDirectory();
        convertui::shutdown(); // (with the window still open, as LYNX quits: the windows go later)
        check ("quitting in the middle: nothing half-written stays", begun && leftovers193c (quitTo) == 0, juce::String (quitTo.getNumberOfChildFiles (juce::File::findFiles)) + " finished");
        const auto choicesFile = platform::settingsFile ("convert-settings.txt");
        const auto stored = choicesFile.loadFileAsString();
        choicesFile.replaceWithText ("written since");
        button ("go")->onClick();
        panel = nullptr;
        check ("the window that goes after that uses nothing of the list any more", stored.contains (quitTo.getFileName()) && choicesFile.loadFileAsString() == "written since", {});
        choicesFile.replaceWithText (stored);

        panel = convertui::makePanel (nullptr);
        auto* p = box ("preset");
        check ("the presets are kept, sorted by name", p != nullptr && p->getNumItems() == 2 && p->getItemText (0) == "eins", p != nullptr ? p->getItemText (0) : juce::String());
        if (p != nullptr && p->getNumItems() == 2)
        {
            choose (p, 2);
            check ("a preset sets the choices", convertui::settingsForCheck() == kept && text ("name")->getText() == "$name $number" && box ("level")->getSelectedId() == 3, text ("name")->getText());
        }
        panel = nullptr;
        convertui::shutdown();
    }

    // Round 192f (#577, #548): 352.8 and 384 kHz sources to every format with "Same as the source", and those rates chosen for
    // a 48 kHz source. Each new file is read back: its rate is the one the list says, its length and its tone are the source's.
    static void round192fHighRates (const Check193c& check, const juce::File& dir)
    {
        using namespace lynx;
        using namespace lynx::convert;
        using F = exportopts::Format;
        const auto tone = [&dir] (int rate) {
            const auto file = dir.getChildFile ("Tone " + juce::String (rate) + ".wav");
            juce::AudioBuffer<float> b (2, rate);
            for (int i = 0; i < rate; ++i)
                for (int c = 0; c < 2; ++c)
                    b.setSample (c, i, (float) (0.5 * std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / rate)));
            file.getParentDirectory().createDirectory();
            std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (file.createOutputStream().release(), rate, 2, 24, {}, 0));
            return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, rate) ? file : juce::File();
        };
        const auto low = tone (48000);
        for (const int rate : { 352800, 384000 })
            for (const bool chosen : { false, true })
            {
                const auto source = chosen ? low : tone (rate);
                for (int f = 0; f < exportopts::formatCount; ++f)
                {
                    Settings s;
                    s.out.format = (F) f;
                    s.rate = chosen ? rate : 0;
                    const auto what = juce::String (rate) + " Hz " + (chosen ? "chosen for " : "as the source to ") + exportopts::formatName (s.out.format);
                    if (s.out.format == F::aac && ! aac::available()) // (Linux has no encoder for it; a test that left it out elsewhere must not look green)
                    {
#if JUCE_LINUX
                        const auto expected = true;
#else
                        const auto expected = false;
#endif
                        check (what + ": left out, no encoder", expected, juce::String (aac::unavailableReason()));
                        continue;
                    }
                    const auto wanted = s.out.format == F::mp3 || s.out.format == F::aac ? (s.out.format == F::aac && rate == 352800 ? 44100 : (int) exportopts::mp3SampleRate (rate))
                                        : s.out.format == F::ogg                         ? rate / 2
                                                                                         : rate;
                    Row row;
                    row.source = source;
                    const auto known = factsOf (source, row.facts);
                    const auto shown = shapeOf (row.facts, s).rate;
                    const auto to = dir.getChildFile (juce::String (rate) + (chosen ? " chosen" : " same") + juce::String (extensionOf (s)));
                    const auto r = convertFile (source, [to] { return to; }, s, {});
                    auto got = 0, crossings = 0;
                    auto seconds = 0.0, level = 0.0;
                    if (const auto reader = SampleLibrary().openEveryChannel (to); r.state == State::done && reader != nullptr)
                    {
                        got = juce::roundToInt (reader->sampleRate);
                        seconds = (double) reader->lengthInSamples / reader->sampleRate;
                        juce::AudioBuffer<float> b ((int) reader->numChannels, got / 2); // (its middle)
                        reader->read (&b, 0, b.getNumSamples(), got / 4, true, true);
                        level = b.getRMSLevel (0, 0, b.getNumSamples());
                        for (int i = 1; i < b.getNumSamples(); ++i)
                            crossings += b.getSample (0, i - 1) < 0.0f && b.getSample (0, i) >= 0.0f;
                    }
                    const auto packed = s.out.format == F::mp3 || s.out.format == F::aac; // (padding of the encoder)
                    check (what, known && got == wanted && shown == wanted && std::abs (seconds - 1.0) < (packed ? 0.1 : 0.0001) && std::abs (level - 0.35355) < 0.01 && std::abs (crossings - 500) <= 1,
                           (r.note.isNotEmpty() ? r.note + "; " : juce::String()) + "the list says " + juce::String (shown) + ", the file " + juce::String (got) + " Hz, " + juce::String (seconds, 3) + " s, level "
                               + juce::String (level, 3) + ", " + juce::String (crossings * 2) + " Hz");
                    if (s.out.format == F::ogg && ! chosen)
                    {
                        const auto panel = convertui::makeForShot ({ row }, s, false);
                        const auto* list = dynamic_cast<juce::ListBox*> (panel->findChildWithID ("convert.list"));
                        const auto text = list != nullptr ? list->getListBoxModel()->getNameForRow (0) : juce::String();
                        check (what + ": its row in the list", text.contains (rate == 352800 ? "176.4 kHz" : "192 kHz"), text);
                    }
                    if (s.out.format != F::wav && ! packed) // (a file the converter made is a source again)
                    {
                        Facts facts;
                        check (what + ": read again", factsOf (to, facts) && facts.rate == wanted, juce::String (facts.rate));
                    }
                }
            }
    }

    // The window on a low screen: the list gives way, the bar at the foot stays whole
    static void round193cLow (const Check193c& check)
    {
        using namespace lynx;
        const auto low = convertui::contentHeight (0), full = convertui::contentHeight (100000);
        check ("the height follows the room there is", low < full && convertui::contentHeight (full - 28) == full - 28 && convertui::contentHeight (low - 1) == low, juce::String (low) + ".." + juce::String (full));
        std::vector<convert::Row> rows (8);
        for (auto& r : rows)
            r.source = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Kick.wav");
        rows[0].state = convert::State::running;
        for (const auto running : { false, true })
            for (const auto height : { low, full - 28, full })
            {
                const auto panel = convertui::makeForShot (rows, {}, running);
                panel->setSize (panel->getWidth(), height);
                auto* list = dynamic_cast<juce::ListBox*> (panel->findChildWithID ("convert.list"));
                auto whole = list != nullptr && list->getHeight() >= 3 * list->getRowHeight();
                for (const auto* id : { "convert.go", "convert.cancel", "convert.format", "convert.taken" })
                    if (auto* c = panel->findChildWithID (id); c == nullptr || (c->isVisible() && (c->getBounds().isEmpty() || ! panel->getLocalBounds().contains (c->getBounds()) || c->getBounds().intersects (list != nullptr ? list->getBounds() : juce::Rectangle<int>()))))
                        whole = false;
                check ("a low window: three rows and the whole bar at the foot", whole, juce::String (height) + " px" + (running ? ", running" : "") + ", list " + juce::String (list != nullptr ? list->getHeight() : 0));
            }
    }

    // How long one file takes here (10 s of stereo WAV to FLAC with its peak measured, about 1.5 MB): by itself on this thread, and
    // by the list's own threads, which give way to everything else; each the sound's part, then until it is on the disk under its
    // name. And a plain file of that size written to the disk. Said, not judged: a machine can be busy.
    static juce::String round193cTimes (const juce::File& dir)
    {
        using namespace lynx::convert;
        const auto ms = [] { return juce::Time::getMillisecondCounterHiRes(); };
        const auto text = [] (double v) { return juce::String (juce::roundToInt (v)); };
        juce::AudioBuffer<float> samples;
        const auto source = dir.getChildFile ("Ten seconds.wav");
        sound193c (source, 16, 2, 480000, samples);
        Settings s;
        s.out.format = lynx::exportopts::Format::flac;
        s.level = Level::peak;
        s.levelDb = -1.0;
        s.folder = dir.getChildFile ("new").getFullPathName().toStdString();
        juce::String all = "one file in ms (sound + disk): directly";
        juce::int64 size = 0;
        for (int i = 0; i < 3; ++i)
        {
            const auto start = ms();
            auto sound = start;
            auto asked = false;
            Control control;
            control.progress = [&] (float p) { if (p < 1.0f || sound == start) sound = ms(); };
            const auto to = dir.getChildFile ("direct " + juce::String (i) + ".flac");
            const auto r = convertFile (source, [&asked, to] { return std::exchange (asked, true) ? juce::File() : to; }, s, control);
            all << " " << text (sound - start) << "+" << text (ms() - sound) << (r.state == State::done ? "" : "!");
            size = to.getSize();
        }
        all << ", in the list";
        for (int i = 0; i < 3; ++i)
        {
            Row row;
            row.source = source;
            Batch batch ({ row }, s);
            const auto start = ms();
            auto sound = start;
            batch.start();
            while (batch.running() && ms() - start < 240000.0)
            {
                if (batch.rows()[0].progress < 0.98f)
                    sound = ms();
                juce::Thread::sleep (1);
            }
            all << " " << text (sound - start) << "+" << text (ms() - sound) << (batch.rows()[0].state == State::done ? "" : "!");
        }
        all << ", " << juce::String (size) << " bytes to the disk";
        juce::MemoryBlock bytes ((size_t) size);
        juce::Random().fillBitsRandomly (bytes.getData(), bytes.getSize());
        for (int i = 0; i < 3; ++i)
        {
            const auto start = ms();
            {
                juce::FileOutputStream out (dir.getChildFile ("plain " + juce::String (i)));
                out.write (bytes.getData(), bytes.getSize());
                out.flush();
            }
            all << " " << text (ms() - start);
        }
        return all + ", " + juce::String (juce::SystemStats::getNumCpus()) + " processors";
    }

    // Q91 (192d): a key that reaches a child view of a panel (the Playlist's clip area) goes up to the panel and then to
    // MainComponent, which weighs the numpad fallback by the panel's place. With an old '+' of the user's on the Piano
    // roll's Zoom in (recorded with Numpad + on Windows or Linux before 0.1.36), Numpad + in the Playlist must still be the next
    // pattern. The key goes from the deepest component under the clip area up its parents, as JUCE hands a key on
    // (the fallback runs on Windows and Linux: there this shows the place too; on macOS the route only).
    static void round193cNumpadPlaces (const Check193c& check)
    {
        using namespace lynx;
        AudioEngine engine (false);
        MainComponent ui (engine, false);
        ui.setSize (1600, 900);
        ui.setVisible (true);
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        engine.editSong ([] (Song& s) {
            s = Song::makeDefault();
            s.patterns.resize (3);
            s.currentPattern = 0;
        });
        engine.dispatchPendingMessages();
        ui.keyMapForCheck().setChords ("pianoRoll.zoomIn", { keys::Chord { '+', keys::none } });
        ui.showPanelForCheck (workspace::Panel::playlist);
        auto& playlist = ui.getPlaylistForSnapshot();
        const auto centre = playlist.getLocalBounds().getCentre();
        auto* target = playlist.getComponentAt (centre);
        const auto chain = [&] (juce::Component* from, const juce::KeyPress& key) {
            for (auto* c = from; c != nullptr; c = c->getParentComponent())
                if (c->keyPressed (key))
                    return true;
            return false;
        };
        const auto taken = chain (target != nullptr ? target : &playlist, juce::KeyPress (juce::KeyPress::numberPadAdd));
        engine.dispatchPendingMessages();
        check ("Q91 Numpad + from the Playlist's clip area is the next pattern, with an old '+' on the Piano roll's Zoom in",
               taken && engine.getSong().currentPattern == 1,
               juce::String (taken ? "taken" : "not taken") + ", pattern " + juce::String (engine.getSong().currentPattern)
                   + ", from " + (target != nullptr ? target->getComponentID() + "/" + target->getName() : juce::String ("the Playlist")));
    }

    // Tools menu, search action, Browser menus
    static void round193cPlaces (const Check193c& check, const juce::File& dir)
    {
        using namespace lynx;
        juce::AudioBuffer<float> samples;
        const auto wav = dir.getChildFile ("Clap.wav");
        sound193c (wav, 16, 1, 2000, samples);
        AudioEngine engine;
        MainComponent ui (engine, false);
        ui.setSize (1400, 800);
        const auto runs = ui.runActionForSnapshot ("tools.convertAudio");
        check ("the action opens the window", runs && findToolWindow ("convertaudio") != nullptr, {});
        // files sent while others are converted: they wait at the end of the list
        const auto big = dir.getChildFile ("Big.wav");
        sound193c (big, 16, 2, 480000, samples);
        // (long enough for a busy machine: the work gives way to everything else, on macOS its disk access too)
        const auto wait = [] {
            for (int i = 0; i < 24000 && convertui::updateForCheck(); ++i)
                juce::Thread::sleep (10);
            convertui::updateForCheck();
        };
        convertui::open (engine, { big });
        wait();
        // (at any depth: on a screen lower than the window its content sits in a scrolling wrapper)
        const std::function<juce::Component* (juce::Component&)> goIn = [&goIn] (juce::Component& in) -> juce::Component* {
            if (in.getComponentID() == "convert.go")
                return &in;
            for (auto* c : in.getChildren())
                if (auto* found = goIn (*c))
                    return found;
            return nullptr;
        };
        // all of it inside every component around it: not below a scrolling content's edge
        const auto inView = [] (const juce::Component& c) {
            if (! c.isShowing())
                return false;
            for (auto* around = c.getParentComponent(); around != nullptr; around = around->getParentComponent())
                if (! around->getLocalBounds().contains (around->getLocalArea (&c, c.getLocalBounds())))
                    return false;
            return true;
        };
        auto* window = findToolWindow ("convertaudio");
        auto* convertNow = window != nullptr ? dynamic_cast<juce::Button*> (goIn (*window)) : nullptr;
        auto* scrolls = convertNow != nullptr ? convertNow->findParentComponentOfClass<juce::Viewport>() : nullptr;
        const auto room = contentHeightOnScreen();
        const auto atOnce = convertNow != nullptr && inView (*convertNow);
        check ("the Convert button is in view without scrolling where three rows of the list have room", room < convertui::contentHeight (0) || (atOnce && scrolls == nullptr),
               "room " + juce::String (room) + ", " + (window != nullptr ? "window " + window->getBounds().toString() : juce::String ("no window")) + (scrolls != nullptr ? ", scrolls" : ""));
        if (! atOnce && scrolls != nullptr && scrolls->getViewedComponent() != nullptr)
            scrolls->setViewPosition (0, scrolls->getViewedComponent()->getHeight());
        const auto reached = convertNow != nullptr && inView (*convertNow);
        check ("the Convert button can be reached", reached, atOnce ? "at once" : "after scrolling");
        if (reached)
            convertNow->onClick();
        const auto t = juce::Time::getMillisecondCounter();
        convertui::open (engine, { wav });
        wait();
        const auto both = convertui::rowsForCheck();
        juce::String states;
        for (const auto& r : both)
            states << r.source.getFileName() << " " << (int) r.state << " " << r.note << ", ";
        check ("files sent while others are converted wait at the end of the list",
               both.size() == 2 && both[0].state == convert::State::done && both[1].source == wav && both[1].state == convert::State::waiting,
               states + juce::String ((int) (juce::Time::getMillisecondCounter() - t)) + " ms");
        closeToolWindow ("convertaudio");
        convertui::shutdown();

        // a finished row plays its new file, as a sample in the Browser does; a waiting one doesn't
        {
            auto panel = convertui::makePanel (&engine);
            auto* list = dynamic_cast<juce::ListBox*> (panel->findChildWithID ("convert.list"));
            auto* go = dynamic_cast<juce::Button*> (panel->findChildWithID ("convert.go"));
            dynamic_cast<juce::FileDragAndDropTarget*> (panel.get())->filesDropped ({ wav.getFullPathName() }, 5, 5);
            wait();
            list->getListBoxModel()->returnKeyPressed (0);
            const auto quiet = engine.getPreviewTiming().path.isEmpty();
            go->onClick();
            wait();
            list->getListBoxModel()->returnKeyPressed (0);
            const auto rows = convertui::rowsForCheck();
            const auto written = rows.empty() ? juce::String() : rows[0].written.getFullPathName();
            check ("a finished row plays its new file, a waiting one nothing", quiet && written.isNotEmpty() && engine.getPreviewTiming().path == written, engine.getPreviewTiming().path);
            panel = nullptr;
            check ("the window closed: the sound stops", engine.getPreviewTiming().path.isEmpty(), engine.getPreviewTiming().path);
            convertui::shutdown();
        }

        BrowserComponent browser (engine);
        juce::Array<juce::File> asked;
        browser.onConvert = [&asked] (const juce::Array<juce::File>& files) { asked = files; };
        const auto menu = browser.fileMenuForSnapshot (wav);
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            if (it.getItem().text == tr ("Convert...") && it.getItem().action)
                it.getItem().action();
        check ("the Browser's menu on a file: Convert...", asked.size() == 1 && asked[0] == wav, juce::String (asked.size()));
    }
