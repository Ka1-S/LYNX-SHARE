    // Round 190vh (issue #375 follow-up, HalanoSiblee: the Sampler loads .m4a files but the Browser did not list them): every
    // list of "audio files LYNX can load" is core/SampleFiles.h's sampleFileExtensions. Real .m4a / .aac files (made with the
    // ffmpeg on this machine, skipped when there is none) are listed by the Browser (the "Audio" filter, the File types
    // menu, the real BrowserComponent's listing), accepted as samples by every drop target (SampleLibrary::isSampleFile), and
    // loaded by the sample library (the preview and the drop read them there). Included in the app class of Main.cpp;
    // --round190vhtest <report> and --selftest "round190vh".
    juce::String round190vhCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        std::set<std::string> source (sampleFileExtensions.begin(), sampleFileExtensions.end());
        check ("the single list has m4a and aac", source.count ("m4a") == 1 && source.count ("aac") == 1);

        // the Browser's core lists
        const auto groups = browserview::typeGroups();
        const auto audioGroup = std::find_if (groups.begin(), groups.end(), [] (const browserview::TypeGroup& g) { return std::string (g.name) == "Audio"; });
        check ("the File types menu's Audio group equals sampleFileExtensions",
               audioGroup != groups.end() && std::set<std::string> (audioGroup->extensions.begin(), audioGroup->extensions.end()) == source
                   && audioGroup->extensions.size() == source.size());
        bool allListed = true;
        for (const auto& e : source)
            allListed = allListed && browserview::listed ("x." + e, browserview::ContentFilter::audio) && browserview::listed ("X." + juce::String (e).toUpperCase().toStdString(), browserview::ContentFilter::audio)
                        && browserview::listed ("x." + e, browserview::ContentFilter::samples) && browserview::listed ("x." + e, browserview::ContentFilter::all)
                        && browserview::typeChosen ("x." + e, { e });
        check ("the Audio / Samples / All filters list every sampleFileExtensions entry", allListed);
        check ("the Projects / Presets filters do not list m4a or aac",
               ! browserview::listed ("x.m4a", browserview::ContentFilter::projects) && ! browserview::listed ("x.aac", browserview::ContentFilter::presets));

        // the chooser patterns and the drop lists
        {
            juce::StringArray wild, plain;
            wild.addTokens (juce::String (sampleFileWildcard()), ";", {});
            plain.addTokens (juce::String (sampleFileExtensionList()), ";", {});
            std::set<std::string> fromWild, fromPlain;
            for (const auto& w : wild)
                fromWild.insert (w.fromFirstOccurrenceOf ("*.", false, false).toStdString());
            for (const auto& p : plain)
                fromPlain.insert (p.toStdString());
            check ("the chooser wildcard and the extension list equal sampleFileExtensions",
                   fromWild == source && fromPlain == source && wild.size() == (int) source.size() && plain.size() == (int) source.size());
        }

        // real files
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-round190vh-" + juce::String (juce::Time::currentTimeMillis()));
        folder.createDirectory();
        juce::File wavFile = folder.getChildFile ("tone.wav");
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> out (wavFile.createOutputStream());
            if (out != nullptr)
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (out.get(), 44100.0, 1, 16, {}, 0)))
                {
                    out.release();
                    juce::AudioBuffer<float> b (1, 22050);
                    for (int i = 0; i < b.getNumSamples(); ++i)
                        b.setSample (0, i, 0.4f * std::sin (6.2831853f * 440.0f * (float) i / 44100.0f));
                    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                }
        }
        const auto m4a = folder.getChildFile ("tone.m4a"), aac = folder.getChildFile ("tone.AAC");
        const auto ffmpeg = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".local/bin/ffmpeg");
        const auto convert = [&] (const juce::File& to, const juce::String& codec) {
            juce::ChildProcess p;
            const auto ff = ffmpeg.existsAsFile() ? ffmpeg.getFullPathName() : juce::String ("ffmpeg");
            return p.start ({ ff, "-y", "-loglevel", "error", "-i", wavFile.getFullPathName(), "-c:a", codec, to.getFullPathName() })
                   && p.waitForProcessToFinish (20000) && p.getExitCode() == 0 && to.getSize() > 0;
        };
        // LYNX_ROUND190VH_FILES=<folder with tone.m4a and tone.AAC>: ready-made files (Windows has no ffmpeg; there the system decoder reads them)
        bool made = false;
        if (const juce::File given (juce::SystemStats::getEnvironmentVariable ("LYNX_ROUND190VH_FILES", {}));
            given.isDirectory() && given.getChildFile ("tone.m4a").existsAsFile() && given.getChildFile ("tone.AAC").existsAsFile())
            made = given.getChildFile ("tone.m4a").copyFileTo (m4a) && given.getChildFile ("tone.AAC").copyFileTo (aac);
        if (! made)
            made = convert (m4a, "aac") && convert (aac, "aac");
        if (! made)
        {
            log << "no ffmpeg here: the real-file part is skipped (the list parts above still ran)\n";
            for (const auto& n : { "tone.m4a", "tone.AAC" })
                folder.getChildFile (n).replaceWithText ("x"); // (names only: the Browser and the drop targets look at extensions)
        }
        for (const auto& f : { m4a, aac })
        {
            check (f.getFileName() + ": the real Browser lists it", BrowserComponent::listsFile (f));
            check (f.getFileName() + ": a drop target takes it (SampleLibrary::isSampleFile)", SampleLibrary::isSampleFile (f));
            check (f.getFileName() + ": the Browser's own row treats it as audio", browserview::listed (f.getFileName().toStdString(), browserview::ContentFilter::audio));
        }
        check ("the Browser still lists a wav, and not a text file", BrowserComponent::listsFile (wavFile) && ! BrowserComponent::listsFile (folder.getChildFile ("notes.txt")));

        // the Simple view's folder plan classes m4a / aac as audio and leaves .speech out
        {
            const auto plan = simpletracks::folderPlan ({ "/p/a.m4a", "/p/b.aac", "/p/c.wav", "/p/d.speech", "/p/e.txt" });
            std::set<std::string> names;
            for (const auto& item : plan)
                names.insert (item.name);
            check ("the Simple view's folder plan keeps m4a and aac, drops .speech and text", plan.size() == 3, juce::String ((int) plan.size()));
        }

        if (made)
        {
            SampleLibrary::setSoundFileDecoder ([] (const juce::File& file) { return lynx::videotracks::soundFileWav (file); });
            SampleLibrary library;
            for (const auto& f : { m4a, aac })
            {
                const auto data = library.load (f.getFullPathName());
                check (f.getFileName() + ": the sample library loads it (preview, drag and double-click read it there)",
                       data != nullptr && data->frames() > 20000 && data->frames() < 26000, data != nullptr ? juce::String ((int) data->frames()) : juce::String ("null"));
            }
        }

        folder.deleteRecursively();
        return result;
    }
