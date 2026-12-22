    // Round 191z (0.1.35, issue #540 "Fine Pitch translates incorrectly"), the parts that need the project file (JUCE; the
    // engine parts are in tests/Issues191zTests.inc): a note's fine pitch keeps FL's whole ±1200 cents in the .lynx (more
    // is clamped there), and a copy for an older LYNX (which reads ±120) writes the notes beyond at ±120 with one line.
    // --round191ztest <report> runs it alone; --selftest runs it too.
    juce::String round191zCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::String error;
        auto song = Song::makeDefault();
        if (song.patterns.empty())
            song.patterns.emplace_back();
        auto& notes = song.patterns[0].notes;
        notes.clear();
        const float cents[] { 0.0f, 12.0f, -120.0f, 300.0f, -1200.0f, 1200.0f, 1500.0f };
        for (int i = 0; i < (int) std::size (cents); ++i)
        {
            Note n;
            n.channel = 0, n.key = 60, n.start = (std::int64_t) i * ppq, n.length = ppq / 2;
            n.finePitch = cents[i];
            notes.push_back (n);
        }
        const auto json = ProjectFile::toJson (song, false);
        const auto back = ProjectFile::fromJson (json, error);
        check (".lynx: the pattern reads back", back.has_value() && ! back->patterns.empty() && back->patterns[0].notes.size() == std::size (cents));
        if (back && ! back->patterns.empty() && back->patterns[0].notes.size() == std::size (cents))
        {
            const auto& b = back->patterns[0].notes;
            juce::String got;
            for (const auto& n : b)
                got << n.finePitch << " ";
            log << "     fine pitch read back: " << got << "\n";
            check (".lynx: 0, +12, -120, +300, -1200, +1200 cents read back as written",
                   b[0].finePitch == 0.0f && b[1].finePitch == 12.0f && b[2].finePitch == -120.0f && b[3].finePitch == 300.0f
                       && b[4].finePitch == -1200.0f && b[5].finePitch == 1200.0f);
            check (".lynx: +1500 cents (beyond FL's range) reads as +1200", b[6].finePitch == 1200.0f);
        }
        for (const char* release : { "0.1.34", "0.1.33" })
        {
            const auto copy = olderlynx::forRelease (json, release);
            int line = 0;
            for (const auto& l : copy.lost)
                line += juce::String (l.text).contains ("fine pitch beyond") && l.sound ? 1 : 0;
            juce::String fines;
            const auto root = juce::JSON::parse (copy.json); // (kept: the arrays below point into it)
            if (auto* ps = root["patterns"].getArray(); ps != nullptr && ! ps->isEmpty())
                if (auto* ns = ps->getReference (0)["notes"].getArray())
                    for (const auto& n : *ns)
                        fines << (n.size() > 6 ? juce::String ((int) std::lround ((double) n[6])) : juce::String ("0")) << " "; // (as numbers: a copy may write 12.0)
            log << "     " << release << " copy fine pitch: " << fines << "\n";
            check (juce::String (release) + " copy: the 4 notes beyond ±120 cents at ±120, one sound line",
                   copy.ok && line == 1 && fines.trim() == "0 12 -120 120 -120 120 120");
            check (juce::String (release) + " copy reads in this build", ProjectFile::fromJson (copy.json, error).has_value());
        }
        return result;
    }
