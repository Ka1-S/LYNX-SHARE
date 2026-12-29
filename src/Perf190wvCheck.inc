    // Round 190wv (0.1.35 perf batch 6, audit W4 P3): the layout / view-settings files are written off the message thread
    // (engine/SafeWrite.h LaterWriter): the request returns at once, a burst of requests is one write of the newest text,
    // and flushPendingWrites() (quit, tests) waits until it is on disk. Included in the app class of Main.cpp;
    // --perf190wvtest <report> and --selftest "perf190wv". No window, no modal, no message pump needed.
    juce::String perf190wvCheck (juce::String& log)
    {
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-perf190wv-" + juce::String (juce::Random().nextInt64()));
        dir.createDirectory();
        const auto file = dir.getChildFile ("layout.txt");
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 20; ++i)
            lynx::safewrite::replaceWithTextLater (file, "layout " + juce::String (i));
        const auto askMs = juce::Time::getMillisecondCounterHiRes() - t0;
        check ("20 save requests return at once", askMs < 50.0, juce::String (askMs, 2) + " ms");
        const auto flushed = lynx::safewrite::flushPendingWrites();
        check ("the flush waits for the write", flushed && file.existsAsFile());
        check ("the newest text is the one written", file.loadFileAsString() == "layout 19", file.loadFileAsString().substring (0, 40));
        check ("no temporary file is left", dir.getNumberOfChildFiles (juce::File::findFiles) == 1, juce::String (dir.getNumberOfChildFiles (juce::File::findFiles)));
        lynx::safewrite::replaceWithTextLater (file, "after");
        // (integration 190zi: the writer thread is polled for up to 5 s past the pause, no longer read once at pause +
        // 400 ms: on a loaded hosted Windows runner the thread's wake-up and the write took longer than that once
        // (int3035_190ze, f1d78105ec: failed, passed on re-run). Written without a flush is what this checks, not how fast.
        // The poll reads the size only ("after" is 5 bytes, "layout 19" 9): no open handle that could stand in the way of
        // the writer's replace on Windows)
        const auto askedAt = juce::Time::getMillisecondCounterHiRes();
        while (file.getSize() != 5 && juce::Time::getMillisecondCounterHiRes() - askedAt < lynx::safewrite::LaterWriter::debounceMs + 5000.0)
            juce::Thread::sleep (20);
        const auto written = file.loadFileAsString() == "after";
        check ("a lone request is written by itself after the pause", written,
               juce::String (juce::Time::getMillisecondCounterHiRes() - askedAt, 0) + " ms");
        // (round 191h: the writer is the whole app's: another check's settings save can still wait for its pause here, as
        // under --selftest-group, where fewer checks run before this one. Written first, then nothing is pending)
        lynx::safewrite::flushPendingWrites();
        check ("a flush with nothing pending returns at once", lynx::safewrite::flushPendingWrites (50));
        // Round 192b: a log or a place that 0.1.35.1 wrote without waiting for the disk is written without that again; the bytes are
        // the same, and nothing half-written stays beside the file. A setting saved the checked way still waits.
        {
            const auto light = dir.getChildFile ("light.txt"), checked = dir.getChildFile ("checked.txt");
            const auto text = juce::String::fromUTF8 ("first line\nsecond line \xe2\x82\xac\n");
            const auto syncs = lynx::safewrite::syncsForTest.load();
            lynx::safewrite::saveWithoutSync (light, "older and longer than what follows, by a good deal");
            lynx::safewrite::saveWithoutSync (light, text);
            lynx::safewrite::flushPendingWrites();
            check ("a file without a sync: written, and the disk is not waited for", light.existsAsFile() && lynx::safewrite::syncsForTest.load() == syncs,
                   juce::String (lynx::safewrite::syncsForTest.load() - syncs));
            lynx::safewrite::saveSetting (checked, text);
            lynx::safewrite::flushPendingWrites();
            juce::MemoryBlock a, b;
            check ("a setting still waits for the disk", lynx::safewrite::syncsForTest.load() == syncs + 1);
            check ("both ways write the same bytes", light.loadFileAsData (a) && checked.loadFileAsData (b) && a == b && a.getSize() > 0);
            check ("no temporary file is left beside them", dir.getNumberOfChildFiles (juce::File::findFiles) == 3);
        }
        dir.deleteRecursively();

        // the copy for 0.1.33 (File > Save a copy for an older LYNX): the two revisions this round adds are named, and the
        // copy is written at the revisions 0.1.33 plays (channels 6, slots 3)
        {
            using namespace lynx;
            auto song = Song::makeDefault();
            ChannelDef sy;
            sy.name = "Sytrus 190wv";
            sy.instrument = InstrumentKind::sytrus;
            song.channels.push_back (sy);
            song.mixer[1].effects = { makeEffectSlot (EffectKind::pitchShift) };
            const auto copy = olderlynx::forRelease (song, "0.1.33");
            juce::String text;
            for (const auto& l : copy.lost)
                text << juce::String::fromUTF8 (l.text).replace ("{0}", l.detail) << " | ";
            const auto has = [&copy] (const char* begin) {
                return std::count_if (copy.lost.begin(), copy.lost.end(), [begin] (const auto& l) { return juce::String (l.text).startsWith (begin); }) == 1;
            };
            check ("the copy for 0.1.33 names the render-mode channel", copy.ok && has ("Exports can play these channels in their playback mode"), text);
            check ("the copy for 0.1.33 names the Pitch shift", has ("Pitch shift's delay is not compensated"), text);
            const auto root = juce::JSON::parse (copy.json);
            int maxChannel = 0, maxSlot = 0;
            if (const auto* cs = root["channels"].getArray())
                for (const auto& c : *cs)
                    maxChannel = std::max (maxChannel, (int) c["engineRev"]);
            if (const auto* fx = root["mixer"][1]["effects"].getArray())
                for (const auto& e : *fx)
                    maxSlot = std::max (maxSlot, (int) e["engineRev"]);
            check ("the copy is written at revisions 0.1.33 plays", maxChannel == 6 && maxSlot == 3, juce::String (maxChannel) + " / " + juce::String (maxSlot));
            const auto plain = olderlynx::forRelease (Song::makeDefault(), "0.1.33");
            check ("no line for the default song", plain.ok && plain.lost.empty(), juce::String ((int) plain.lost.size()));
        }

        // Song::tempoRev (W4 E-tempoMap: a moving tempo held per FL tick): saved, an older file (no key) loads 0, the copy
        // for 0.1.33 drops it with a line when the tempo moves
        {
            using namespace lynx;
            auto song = Song::makeDefault();
            Automation a;
            a.name = "Tempo";
            a.target = { AutomationTargetKind::tempo, 0 };
            a.points = { { 0, valueFromTempo (90.0) }, { 32 * ppq, valueFromTempo (180.0) } };
            song.automations.push_back (a);
            Clip c;
            c.kind = ClipKind::automation;
            c.automation = (int) song.automations.size() - 1;
            c.track = 1;
            c.length = 32 * ppq;
            song.playlist.push_back (c);
            const auto json = ProjectFile::toJson (song);
            juce::String why;
            const auto back = ProjectFile::fromJson (json, why);
            const auto older = ProjectFile::fromJson (json.replace ("\"tempoRev\"", "\"tempoRevGone\""), why);
            check ("tempoRev saved and read back; an older file holds per block", Song::makeDefault().tempoRev == Song::newestTempoRev && json.contains ("\"tempoRev\"")
                                                                                     && back.has_value() && back->tempoRev == Song::newestTempoRev && older.has_value() && older->tempoRev == 0, why);
            const auto copy = olderlynx::forRelease (song, "0.1.33");
            const auto lines = std::count_if (copy.lost.begin(), copy.lost.end(), [] (const auto& l) { return juce::String (l.text).startsWith ("Tempo changes hold for each audio block"); });
            check ("the copy for 0.1.33 drops tempoRev with a line", copy.ok && lines == 1 && ! copy.json.contains ("tempoRev"), juce::String ((int) lines));
            // a song whose tempo never moves: no key (the copies for older releases keep every key as before), read back as the newest
            const auto still = ProjectFile::toJson (Song::makeDefault());
            const auto stillBack = ProjectFile::fromJson (still, why);
            // round 190xg: a file saved with revision 1 (FL's per-tick tempo without FL's tempo clip reading) keeps 1
            const auto rev1 = ProjectFile::fromJson (json.replace ("\"tempoRev\": " + juce::String (Song::newestTempoRev), "\"tempoRev\": 1"), why);
            check ("a file saved with tempoRev 1 keeps it", json.contains ("\"tempoRev\": " + juce::String (Song::newestTempoRev)) && rev1.has_value() && rev1->tempoRev == 1, why);
            check ("a still tempo writes no tempoRev and reads back FL's law", ! still.contains ("tempoRev") && stillBack.has_value() && stillBack->tempoRev == Song::newestTempoRev, why);
        }
        return result;
    }
