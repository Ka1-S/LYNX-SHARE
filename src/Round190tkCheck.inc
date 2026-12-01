    // Round 190tk (QUEUE 0.1.33 item 92): FL's automation timing for imported FL projects (docs/analise/REA_rodada190tk.md).
    // (1) The rack against FL 2026's own /R renders of round 190tk's probes (LYNX Test Param, a VST3 that outputs its
    // parameter as DC): the samples where the value changed and the value held (the clip one FL tick on). (2) The PPQ an
    // .flp import keeps, through the LYNX project file and back; a LYNX project without the key keeps LYNX's timing.
    // No window, no message loop. Included in the app class of Main.cpp; --round190tktest <report> and --selftest
    // "round190tk".
    juce::String round190tkCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        // a Master fader automated by a ramp 0 → 1 over four bars from `clipBeat` (FL's probes: the plugin's parameter)
        const auto probe = [] (int flPpq, double bpm, double clipBeat) {
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            song.bpm = bpm;
            song.flAutomationPpq = flPpq;
            song.channels.clear();
            song.channels.emplace_back().name = "Probe";
            song.playlist.clear();
            song.patterns.clear();
            song.automations.clear();
            song.mixer = Song::defaultMixer (2);
            Automation a;
            a.name = "Ramp";
            a.target = { AutomationTargetKind::mixerVolume, 0 };
            a.points = { { 0, 0.0f, 0.0f }, { 16 * ppq, 1.0f, 0.0f } };
            song.automations.push_back (a);
            Clip c;
            c.kind = ClipKind::automation;
            c.automation = 0;
            c.track = 1;
            c.start = (std::int64_t) std::llround (clipBeat * ppq);
            c.length = 16 * ppq;
            song.playlist.push_back (c);
            song.patterns.emplace_back().lengthTicks = 4 * ppq;
            Clip pad;
            pad.kind = ClipKind::pattern;
            pad.pattern = 0;
            pad.track = 3;
            pad.length = 256 * ppq;
            song.playlist.push_back (pad);
            return song;
        };
        // the value at each sample from the song's start (blocks of one sample), as the export plays it
        const auto play = [] (const Song& song, int samples) {
            auto state = RackState::build (song, nullptr, 44100.0);
            RackRenderer renderer;
            renderer.prepare (44100.0, 64);
            float l = 0.0f, r = 0.0f;
            std::vector<float> out;
            out.reserve ((std::size_t) samples);
            auto tick = 0.0;
            for (int s = 0; s < samples; ++s)
            {
                renderer.process (state.get(), true, tick, 1, &l, &r);
                out.push_back (renderer.automationValueForCheck (0));
                tick += ticksPerSample (song.bpm, 44100.0);
            }
            return out;
        };
        const auto changesOf = [] (const std::vector<float>& v) {
            std::vector<int> c;
            for (std::size_t i = 1; i < v.size(); ++i)
                if (! (v[i] == v[i - 1]) && ! (std::isnan (v[i]) && std::isnan (v[i - 1])))
                    c.push_back ((int) i);
            return c;
        };
        const auto list = [] (const std::vector<int>& c, std::size_t n) {
            juce::String s;
            for (std::size_t i = 0; i < std::min (n, c.size()); ++i)
                s << (i > 0 ? " " : "") << c[i];
            return s;
        };
        // FL's renders (round 190tk, ana/ramps.txt): the first eight changes, a tie FL's running sum decides, and the value
        // held after the first change (the clip at the end of FL's second tick)
        struct Case
        {
            const char* name;
            int ppq;
            double bpm, clipBeat;
            int samples;
            std::vector<int> firstChanges;
            int tieSample; // a change FL made on this sample (0: none checked)
        };
        const std::vector<Case> cases {
            { "120 BPM, 96 PPQ", 96, 120.0, 0.0, 2000, { 230, 459, 689, 919, 1148, 1378, 1608, 1838 }, 1838 },
            { "97 BPM, 96 PPQ", 96, 97.0, 0.0, 28000, { 284, 568, 852, 1137, 1421, 1705, 1989, 2273 }, 27563 },
            { "173 BPM, 96 PPQ", 96, 173.0, 0.0, 2000, { 159, 319, 478, 637, 797, 956, 1115, 1275 }, 0 },
            { "120 BPM, 960 PPQ", 960, 120.0, 0.0, 400, { 23, 46, 69, 92, 115, 138, 161, 184 }, 0 },
            { "60 BPM, 960 PPQ", 960, 60.0, 0.0, 800, { 46, 92, 138, 184, 230, 276, 322, 368 }, 0 },
            { "clip at bar 2, 120 BPM, 96 PPQ", 96, 120.0, 4.0, 89000, { 88200, 88430, 88659, 88889 }, 0 },
        };
        for (const auto& c : cases)
        {
            const auto v = play (probe (c.ppq, c.bpm, c.clipBeat), c.samples);
            const auto ch = changesOf (v);
            const auto first = ch.size() >= c.firstChanges.size() && std::equal (c.firstChanges.begin(), c.firstChanges.end(), ch.begin());
            check (juce::String ("FL's change samples, ") + c.name, first, list (ch, c.firstChanges.size()));
            if (c.tieSample > 0)
                check (juce::String ("FL's tie, ") + c.name, std::find (ch.begin(), ch.end(), c.tieSample) != ch.end()
                                                                && std::find (ch.begin(), ch.end(), c.tieSample - 1) == ch.end(), juce::String (c.tieSample));
            // the value held from the first change: the clip at the end of the clip's second FL tick (2 ticks of 16 beats)
            const auto T = (double) ppq / c.ppq;
            const auto held = ch.empty() ? -1.0f : v[(std::size_t) ch[0]];
            const auto want = (float) ((c.clipBeat > 0.0 ? 1.0 : 2.0) * T / (16.0 * ppq));
            check (juce::String ("FL's held value, ") + c.name, std::abs (held - want) < 1.0e-6f, juce::String (held, 7) + " / " + juce::String (want, 7));
        }
        // a LYNX project (no key): LYNX's own timing, a value per 128-sample piece
        {
            const auto v = play (probe (0, 120.0, 0.0), 1000);
            const auto ch = changesOf (v);
            check ("a LYNX project keeps LYNX's timing", ! ch.empty() && ch.front() == 128 && ch.size() > 1 && ch[1] == 256, list (ch, 4));
        }

        // (2) the PPQ through an .flp import and the LYNX project file
        {
            flpexport::Options o;
            o.ppq = 960;
            flpexport::Report report;
            const auto bytes = flpexport::exportFlp (probe (0, 120.0, 0.0), o, report);
            FlpImportOptions io;
            io.fileExists = [] (const std::string&) { return false; };
            const auto imported = importFlp (flp::parseProject (bytes), io);
            check ("an .flp import keeps its PPQ", imported.flAutomationPpq == 960, juce::String (imported.flAutomationPpq));
            juce::String error;
            const auto json = ProjectFile::toJson (imported);
            const auto back = ProjectFile::fromJson (json, error);
            check ("the LYNX project file keeps it", back.has_value() && back->flAutomationPpq == 960 && json.contains ("\"flAutomationPpq\""), error);
            const auto own = ProjectFile::toJson (Song::makeDefault());
            const auto ownBack = ProjectFile::fromJson (own, error);
            check ("a LYNX project writes no key and loads LYNX's timing", ! own.contains ("flAutomationPpq") && ownBack.has_value()
                                                                              && ownBack->flAutomationPpq == 0);
            auto seventyTwo = imported;
            seventyTwo.flAutomationPpq = 72;
            const auto back72 = ProjectFile::fromJson (ProjectFile::toJson (seventyTwo), error);
            check ("a 72-PPQ project keeps 72", back72.has_value() && back72->flAutomationPpq == 72);
        }
        return result;
    }
