    // Round 190xp (0.1.35, audit batch B11 "formats"): the sample loader reads a file's markers by its content (an AIFF's
    // MARK / INST loop, a WAV named .aif, an RF64 whose data size is in ds64). Included in the app class of Main.cpp;
    // --selftest "formats190xp". No window, no modal.
    juce::String formats190xpCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        using Bytes = std::vector<std::uint8_t>;
        const auto be = [] (Bytes& v, std::uint32_t x, int bytes) {
            for (int s = 8 * (bytes - 1); s >= 0; s -= 8)
                v.push_back ((std::uint8_t) (x >> s));
        };
        const auto le = [] (Bytes& v, std::uint32_t x, int bytes) {
            for (int s = 0; s < 8 * bytes; s += 8)
                v.push_back ((std::uint8_t) (x >> s));
        };
        const auto tag = [] (Bytes& v, const char* t) { v.insert (v.end(), t, t + 4); };
        // an AIFF of 1000 silent mono 16-bit frames: markers 1 "Intro" 100, 2 "Drop" 400, 3 at 700, 4 at 900; INST sustain loop 3-4
        Bytes comm, mark, inst, ssnd, body, aiff;
        be (comm, 1, 2);
        be (comm, 1000, 4);
        be (comm, 16, 2);
        for (const auto b : { 0x40, 0x0E, 0xAC, 0x44, 0, 0, 0, 0, 0, 0 })
            comm.push_back ((std::uint8_t) b);
        be (mark, 4, 2);
        for (const auto& [id, at, name] : std::vector<std::tuple<int, int, std::string>> { { 1, 100, "Intro" }, { 2, 400, "Drop" }, { 3, 700, "" }, { 4, 900, "end" } })
        {
            be (mark, (std::uint32_t) id, 2);
            be (mark, (std::uint32_t) at, 4);
            mark.push_back ((std::uint8_t) name.size());
            mark.insert (mark.end(), name.begin(), name.end());
            if ((1 + name.size()) % 2 != 0)
                mark.push_back (0);
        }
        inst = { 60, 0, 0, 127, 1, 127, 0, 0 };
        for (const auto x : { 1, 3, 4, 0, 0, 0 })
            be (inst, (std::uint32_t) x, 2);
        be (ssnd, 0, 4);
        be (ssnd, 0, 4);
        ssnd.resize (ssnd.size() + 2000, 0);
        tag (body, "AIFF");
        for (const auto& [id, c] : std::vector<std::pair<const char*, const Bytes*>> { { "COMM", &comm }, { "MARK", &mark }, { "INST", &inst }, { "SSND", &ssnd } })
        {
            tag (body, id);
            be (body, (std::uint32_t) c->size(), 4);
            body.insert (body.end(), c->begin(), c->end());
            if (c->size() % 2 != 0)
                body.push_back (0);
        }
        tag (aiff, "FORM");
        be (aiff, (std::uint32_t) body.size(), 4);
        aiff.insert (aiff.end(), body.begin(), body.end());
        // a WAV (and an RF64 of it) of 44100 frames with Export's three markers
        exportopts::WavExtras extras;
        extras.markers = { { 441, "Verse" }, { 22050, "" }, { 30000, "Outro" } };
        const auto chunks = exportopts::wavExtraChunks (extras, 44100.0, 44100);
        const auto wav = [&] (bool rf64) {
            Bytes b, file;
            tag (b, "WAVE");
            if (rf64)
            {
                tag (b, "ds64");
                le (b, 28, 4);
                le (b, 0, 4);
                le (b, 0, 4);
                le (b, 88200, 4);
                le (b, 0, 4);
                le (b, 44100, 4);
                le (b, 0, 4);
                le (b, 0, 4);
            }
            tag (b, "fmt ");
            le (b, 16, 4);
            le (b, 1, 2);
            le (b, 1, 2);
            le (b, 44100, 4);
            le (b, 88200, 4);
            le (b, 2, 2);
            le (b, 16, 2);
            tag (b, "data");
            le (b, rf64 ? 0xffffffffu : 88200u, 4);
            b.resize (b.size() + 88200, 0);
            b.insert (b.end(), chunks.begin(), chunks.end());
            if (rf64) // (ds64's RIFF size: readers bound the chunk walk with it)
                for (int k = 0; k < 4; ++k)
                    b[12 + (std::size_t) k] = (std::uint8_t) (b.size() >> (8 * k));
            tag (file, rf64 ? "RF64" : "RIFF");
            le (file, rf64 ? 0xffffffffu : (std::uint32_t) b.size(), 4);
            file.insert (file.end(), b.begin(), b.end());
            return file;
        };
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("lynx-formats190xp-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        folder.createDirectory();
        const auto write = [&folder] (const char* name, const Bytes& bytes) {
            const auto f = folder.getChildFile (name);
            f.replaceWithData (bytes.data(), bytes.size());
            return f.getFullPathName();
        };
        SampleLibrary library;
        const auto a = library.load (write ("markers.aif", aiff));
        check ("an AIFF's MARK markers and INST loop are read", a != nullptr && a->fileMarkers.size() == 3 && a->fileMarkers[0].start == 100
                                                                && a->fileMarkers[0].name == "Intro" && a->fileMarkers[2].start == 700 && a->fileMarkers[2].end == 900,
               a != nullptr ? juce::String ((int) a->fileMarkers.size()) + " markers" : juce::String ("not loaded"));
        const auto w = library.load (write ("wave-named.aif", wav (false)));
        check ("a WAV named .aif keeps its cue points", w != nullptr && w->fileMarkers.size() == 3 && w->fileMarkers[0].start == 441 && w->fileMarkers[2].name == "Outro",
               w != nullptr ? juce::String ((int) w->fileMarkers.size()) + " markers" : juce::String ("not loaded"));
        const auto r = library.load (write ("big.wav", wav (true)));
        check ("an RF64's cue points after its data chunk are read", r != nullptr && r->fileMarkers.size() == 3 && r->fileMarkers[2].start == 30000,
               r != nullptr ? juce::String ((int) r->fileMarkers.size()) + " markers" : juce::String ("not loaded"));
        folder.deleteRecursively();
        return result;
    }
