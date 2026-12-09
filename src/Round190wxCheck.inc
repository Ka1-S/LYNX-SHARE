    // Round 190wx (0.1.35 robustness batch 7, audit W5's CRASHES.md): a damaged file is refused with a reason, never a
    // crash. Checks, through the app's own readers: a .lynx nested 60,000 deep (G-1) and a JSON text of the same depth
    // (L-8's route: a .dawproject's LYNX device state, the clipboard, a session message) are refused as damaged; a MIDI file
    // without a time division is refused; a zip-bomb package is refused (G-8); the "Could not open" box says what to do and keeps the reader's detail, in every
    // language; the crash-prone plugins extra is on and names the crash service's top plugins. The core rules (XML depth,
    // SFZ budgets, size clamps, the scan's licence windows) are in tests/Robust190wxTests.inc; the repro files of
    // CRASHES.md in tools/robustfiles.py. Included in the app class of Main.cpp; --round190wxtest <report> and --selftest
    // "round190wx". No window, no network.
    juce::String round190wxCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto damaged = [] (const juce::String& error) { return saferead::isDamaged (error.toStdString()); };
        const juce::TemporaryFile tempDir;
        const auto dir = tempDir.getFile();
        dir.createDirectory();

        // 1. G-1: a .lynx of 60,000 nested arrays (the release crashed: stack overflow in the JSON parser)
        {
            const auto file = dir.getChildFile ("deep.lynx");
            file.replaceWithText (juce::String::repeatedString ("[", 60000) + juce::String::repeatedString ("]", 60000));
            juce::String error;
            const auto song = ProjectFile::load (file, error);
            check ("a .lynx nested 60,000 deep is refused as damaged", ! song && damaged (error), error.substring (0, 120));
        }
        // 2. L-8: the same depth as JSON text (a device state, a clipboard or a session message); a normal one still reads
        {
            juce::var out;
            const auto deep = safejson::parse (juce::String::repeatedString ("{\"a\":", 30000) + "1" + juce::String::repeatedString ("}", 30000), out);
            check ("JSON nested 30,000 deep is refused as damaged", deep.failed() && damaged (deep.getErrorMessage()), deep.getErrorMessage());
            const auto fine = safejson::parse ("{\"name\": \"[[[ not nesting ]]]\", \"list\": [1, [2, [3]]]}", out);
            check ("ordinary JSON still reads", fine.wasOk() && out["name"].toString() == "[[[ not nesting ]]]");
        }
        // 3. a MIDI file whose header gives 0 ticks per beat (every note at INT64_MIN before)
        {
            const auto file = dir.getChildFile ("nodivision.mid");
            const unsigned char bytes[] = { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 0, 'M', 'T', 'r', 'k', 0, 0, 0, 12,
                                            0, 0x90, 60, 100, 0x60, 0x80, 60, 0, 0, 0xFF, 0x2F, 0 };
            file.replaceWithData (bytes, sizeof (bytes));
            juce::String error;
            const auto song = MidiFileIo::loadSong (file, error);
            check ("a MIDI file without a time division is refused as damaged", ! song && damaged (error), error);
        }
        // 4. the box: what to do first, then the reader's own words; translated in every language
        {
            const auto text = ui::couldNotOpenText (juce::File ("/x/song.flp"), "damaged file: more than 4096 channels");
            check ("the damaged-file box says what to do next", text.contains ("Open a backup") && text.contains ("more than 4096 channels"), text);
            const auto plain = ui::couldNotOpenText (juce::File ("/x/song.flp"), "file not found");
            check ("other errors keep their own text", plain.contains ("file not found") && ! plain.contains ("backup"));
            const auto before = i18n::current();
            juce::StringArray untranslated;
            for (const auto& language : i18n::languages())
            {
                const juce::String lang (language.id);
                if (lang == "en")
                    continue;
                i18n::apply (lang);
                for (const char* key : { "This file is damaged or incomplete, so LYNX did not open it, and nothing was changed. Open a backup or an earlier copy of it, or ask for the file again.",
                                         "Crash-prone plugins run in a separate process (LYNX)",
                                         "Waiting for {0}: it shows a window (a licence or first-run box). Answer it, or Skip.",
                                         "Cancelling... Your current project stays open." })
                    if (tr (key) == juce::String (key))
                        untranslated.add (lang);
            }
            i18n::apply (before);
            check ("the new texts are translated in every language", untranslated.isEmpty(), untranslated.joinIntoString (", "));
        }
        // 5. G-8: a zipped package whose one file inflates to 80 MB of zeros (about 1,000 times the package) is refused as a
        // zip bomb, and the folder it was being unpacked to goes again (0.1.34 wrote whatever the stream inflated to)
        {
            const auto zipFile = dir.getChildFile ("bomb.zip");
            {
                juce::MemoryBlock zeros (80u << 20, true);
                juce::ZipFile::Builder builder;
                builder.addEntry (new juce::MemoryInputStream (zeros, false), 9, "bomb/Samples/big.wav", juce::Time::getCurrentTime());
                builder.addEntry (new juce::MemoryInputStream ("{}", 2, false), 9, "bomb/bomb.lynx", juce::Time::getCurrentTime());
                juce::FileOutputStream out (zipFile);
                builder.writeToStream (out, nullptr);
            }
            const auto root = dir.getChildFile ("unpacked");
            juce::String error;
            const auto project = ProjectPackage::extractZip (zipFile, root, error);
            check ("a zip bomb package is refused as damaged, nothing left unpacked",
                   project == juce::File() && damaged (error) && root.findChildFiles (juce::File::findFiles, true).isEmpty(),
                   juce::String (zipFile.getSize()) + " bytes: " + error);
        }
        // 6. C11: crash-prone plugins in a separate process, a LYNX extra on by default
        {
            check ("the crash-prone plugins extra is listed and on by default", workflowextras::extraOn ("plugins.crashProneSeparate").value_or (false)
                                                                                   && extras::defaultOn ("plugins.crashProneSeparate"));
            check ("the crash service's top plugins are crash-prone", pluginIsCrashProne ("Vital") && pluginIsCrashProne ("Serum 2") && pluginIsCrashProne ("DecentSampler"));
            check ("an ordinary plugin is not", ! pluginIsCrashProne ("LYNX Test Synth"));
        }
        // 7. W6-I-2: the hostile relay's control frame (a "welcome" named with 256 overlong 'A's, 0xC1 0x81). The session
        // read it with the length-less fromUTF8, which wrote past its buffer (ASan: heap-buffer-overflow); now the session
        // drops it, and any such text that is converted is repaired (U+FFFD) and bounded. Run this in a LYNX_SANITIZE build.
        {
            std::string name;
            for (int i = 0; i < 256; ++i)
                name += "\xC1\x81";
            const std::string frame = R"({"type":"welcome","peer":2,"peers":[1,2],"name":")" + name + R"("})";
            check ("the relay's non-UTF-8 control frame is dropped before JSON", ! remote_json::canonicalUtf8 (frame));
            juce::var ctl;
            const auto parsed = safejson::parse (utf8text::toJuce (frame), ctl);
            const auto got = ctl["name"].toString();
            check ("converted anyway, it reads as text with a replacement character per bad byte",
                   parsed.wasOk() && ctl["type"].toString() == "welcome" && got.length() == 512 && got.containsOnly (juce::String::charToString (0xFFFD)),
                   juce::String (got.length()));
            const std::string withNul ("ab\0cd", 5);
            check ("text stops at a NUL as before", utf8text::toJuce (withNul) == "ab" && utf8text::toJuce ((const char*) nullptr).isEmpty());
        }
        // 8. W6-I-1: a live-session frame of 20,000 '[' (any invite-code holder could send it: the host and every guest
        // overflowed the stack in JUCE's JSON parser), as text and gzipped, is dropped; an ordinary message still reads
        {
            const std::string deep (20000, '[');
            const auto* bytes = reinterpret_cast<const std::uint8_t*> (deep.data());
            juce::MemoryOutputStream zipped;
            {
                juce::GZIPCompressorOutputStream gz (zipped, 9, juce::GZIPCompressorOutputStream::windowBitsGZIP);
                gz.write (deep.data(), deep.size());
            }
            const std::string hello = R"({"type":"hello","name":"Ana"})";
            const auto ok = LiveSessionManager::frameMessage ('J', reinterpret_cast<const std::uint8_t*> (hello.data()), hello.size());
            check ("a session frame nested 20,000 deep is dropped (text and gzipped); an ordinary one reads",
                   LiveSessionManager::frameMessage ('J', bytes, deep.size()).isVoid()
                       && LiveSessionManager::frameMessage ('Z', static_cast<const std::uint8_t*> (zipped.getData()), zipped.getDataSize()).isVoid()
                       && ok["type"].toString() == "hello" && ok["name"].toString() == "Ana");
            const std::string overlong = "{\"type\":\"welcome\",\"name\":\"\xC1\x81\"}";
            check ("a session frame that is not UTF-8 is dropped",
                   LiveSessionManager::frameMessage ('J', reinterpret_cast<const std::uint8_t*> (overlong.data()), overlong.size()).isVoid());
        }
        // 9. the length bound a sample file gets (L-1, L-9): PCM by its bytes, everything else far above. "WavPack" is not
        // PCM (it contains "WAV": FL's .wv pack samples were cut short, and 7 FL demo songs rendered differently)
        {
            struct Named final : juce::AudioFormatReader
            {
                explicit Named (const juce::String& name) : juce::AudioFormatReader (nullptr, name)
                {
                    sampleRate = 44100.0;
                    numChannels = 2;
                    bitsPerSample = 16;
                    lengthInSamples = 1000000;
                }
                bool readSamples (int* const*, int, int, juce::int64, int) override { return false; }
            };
            const auto file = dir.getChildFile ("sample-40000.bin");
            file.replaceWithData (std::string (40000, '\0').data(), 40000);
            const auto pcm = SampleLibrary::framesFileCanHold (file, Named ("WAV file"));
            const auto wv = SampleLibrary::framesFileCanHold (file, Named ("WavPack"));
            const auto ogg = SampleLibrary::framesFileCanHold (file, Named ("Ogg Vorbis (FL)"));
            check ("a WAV's length is bounded by its bytes; WavPack and Ogg are not read as PCM",
                   pcm == 10000 && wv == 40000ll * 2048 && ogg == 40000ll * 2048,
                   juce::String (pcm) + " / " + juce::String (wv) + " / " + juce::String (ogg));
        }
        return result;
    }
