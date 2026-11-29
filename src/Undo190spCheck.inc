    // Round 190sp (0.1.33 perf block E, QUEUE item 13): the undo history shares the song's big containers (core/CowVector.h).
    // Included in the app class of Main.cpp.
    //  - undo190spCheck: --selftest "undo190sp" / --undo190sptest <report>: random edits through a real engine, then undo
    //    all of them (each state the project's exact text, ProjectFile::toJsonExact, byte for byte), then redo all;
    //  - runUndoMemory190sp: --undomem190sp <project> <report> [--steps N]: the project opened, N edits of the usual
    //    kinds, the history's bytes and the process' heap / private memory before and after (QUEUE item 13's numbers).
    static juce::String undoState190sp (const lynx::Song& song)
    {
        auto copy = song;
        copy.info.workSeconds = 0; // (the project's clock is not part of the history, round 190re)
        copy.info.created = 0;
        return lynx::ProjectFile::toJsonExact (copy);
    }

    // one edit of the usual kinds, through the engine (one undo step each); `kindOut`: which one it was
    static void undoEdit190sp (lynx::AudioEngine& engine, std::mt19937& rng, int* kindOut = nullptr)
    {
        using namespace lynx;
        const auto& s = engine.getSong();
        const auto pick = [&rng] (std::size_t n) { return n == 0 ? (std::size_t) 0 : (std::size_t) (rng() % n); };
        const auto kind = rng() % 7;
        if (kindOut != nullptr)
            *kindOut = (int) kind;
        const auto p = pick (s.patterns.size());
        const auto c = pick (s.channels.size());
        const auto k = pick (s.playlist.size());
        const auto value = (float) (rng() % 1000) / 1000.0f;
        engine.editSong ([&] (Song& song) {
            switch (kind)
            {
                case 0: // a note moved up a semitone
                    if (p < song.patterns.size() && ! song.patterns[p].notes.empty())
                    {
                        auto& n = song.patterns[p].notes[pick (song.patterns[p].notes.size())];
                        n.key = juce::jlimit (0, 127, n.key + 1);
                    }
                    break;
                case 1: // a note added at the start
                    if (p < song.patterns.size())
                    {
                        Note n;
                        n.channel = (int) c;
                        n.key = 60 + (int) (rng() % 12);
                        song.patterns[p].notes.insert (song.patterns[p].notes.cbegin(), n);
                    }
                    break;
                case 2: // a clip moved
                    if (k < song.playlist.size())
                        song.playlist[k].start += ppq;
                    break;
                case 3: // a channel level
                    if (c < song.channels.size())
                        song.channels[c].volume = value;
                    break;
                case 4: // a mixer track level
                    if (! song.mixer.empty())
                        song.mixer[pick (song.mixer.size())].volume = value;
                    break;
                case 5: // a Patcher node moved (a Live rack's device)
                {
                    for (auto& ch : song.channels)
                        if (! ch.patcher.nodes.empty())
                        {
                            ch.patcher.nodes[pick (ch.patcher.nodes.size())].x += 5.0f;
                            return;
                        }
                    break;
                }
                default: // a note deleted
                    if (p < song.patterns.size() && ! song.patterns[p].notes.empty())
                        song.patterns[p].notes.erase (song.patterns[p].notes.cbegin() + (std::ptrdiff_t) pick (song.patterns[p].notes.size()));
                    break;
            }
        });
    }

    juce::String undo190spCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        for (unsigned seed = 1; seed <= 3; ++seed)
        {
            AudioEngine engine (false);
            auto song = makeShowcaseSong (0);
            if (! song.channels.empty()) // (a Patcher graph whose nodes the history shares)
                song.channels[0].patcher.nodes.resize (3);
            engine.setSong (std::move (song));
            engine.setUndoLevels (200);
            std::mt19937 rng (seed);
            std::vector<juce::String> states;
            constexpr int edits = 80;
            for (int i = 0; i < edits; ++i)
            {
                states.push_back (undoState190sp (engine.getSong()));
                undoEdit190sp (engine, rng);
            }
            const auto end = undoState190sp (engine.getSong());
            check ("seed " + juce::String (seed) + ": " + juce::String (edits) + " edits, " + juce::String (engine.getHistoryPosition()) + " undo steps",
                   engine.getHistoryPosition() == edits);
            auto exact = true;
            int firstBad = -1;
            for (int i = edits; i-- > 0;)
            {
                engine.undo();
                if (undoState190sp (engine.getSong()) != states[(std::size_t) i] && firstBad < 0)
                    firstBad = i;
                exact = exact && firstBad < 0;
            }
            check ("seed " + juce::String (seed) + ": undo all, every state byte for byte" + (firstBad >= 0 ? " (first difference at step " + juce::String (firstBad) + ")" : juce::String()),
                   exact && ! engine.canUndo());
            auto forward = true;
            for (int i = 1; i <= edits; ++i)
            {
                engine.redo();
                forward = forward && undoState190sp (engine.getSong()) == (i == edits ? end : states[(std::size_t) i]);
            }
            check ("seed " + juce::String (seed) + ": redo all, every state byte for byte, the end as it was", forward && ! engine.canRedo());
            // jumps across the history (History panel), then an edit: the history before it stays as it was
            engine.jumpToHistory (edits / 2);
            const auto middle = undoState190sp (engine.getSong());
            check ("seed " + juce::String (seed) + ": a jump to the middle", middle == states[(std::size_t) edits / 2]);
            undoEdit190sp (engine, rng);
            engine.undo();
            check ("seed " + juce::String (seed) + ": an edit there, undone: the middle state again", undoState190sp (engine.getSong()) == middle);
            engine.jumpToHistory (0);
            check ("seed " + juce::String (seed) + ": the first state at the start of the history", undoState190sp (engine.getSong()) == states.front());
        }
        return result;
    }

    // the process' memory in MB: Linux the heap in use (mallinfo2), Windows the private bytes
    static double processMemoryMb190sp()
    {
       #if JUCE_LINUX
        const auto m = mallinfo2();
        return (double) (m.uordblks + m.hblkhd) / 1048576.0;
       #elif JUCE_WINDOWS
        return (double) lynx::toolbar::PerformanceMeter::processPrivateBytes() / 1048576.0;
       #else
        return -1.0;
       #endif
    }

    void runUndoMemory190sp (const juce::File& project, const juce::File& report, int steps)
    {
        using namespace lynx;
        juce::String text;
        const auto line = [&] (const juce::String& s) { text << s << "\n"; report.replaceWithText (text); };
        engine = std::make_unique<AudioEngine> (false);
        engine->setUndoLevels (juce::jmax (steps, 100));
        juce::String error;
        if (! engine->importFlpFile (project, error))
        {
            line ("FAIL open " + project.getFullPathName() + ": " + error);
            setApplicationReturnValue (1);
            engine.reset();
            quit();
            return;
        }
        line ("project " + project.getFileName() + ": a copy of its song " + juce::String ((double) songbytes::song (engine->getSong()) / 1048576.0, 2) + " MB (estimate)");
        const auto before = processMemoryMb190sp();
       #if __has_include("core/CowVector.h") // (the same check also builds on 0.1.32, for the numbers before)
        const auto copiesBefore = cowdetail::sharedCopies().load();
       #endif
        std::mt19937 rng (190);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        std::array<std::uint64_t, 7> kindCopies {}, kindCount {};
        for (int i = 0; i < steps; ++i)
        {
            int kind = 0;
           #if __has_include("core/CowVector.h")
            const auto c0 = cowdetail::sharedCopies().load();
           #endif
            undoEdit190sp (*engine, rng, &kind);
            ++kindCount[(std::size_t) kind];
           #if __has_include("core/CowVector.h")
            kindCopies[(std::size_t) kind] += cowdetail::sharedCopies().load() - c0;
           #endif
        }
        const auto editMs = juce::Time::getMillisecondCounterHiRes() - t0;
        {
            juce::String perKind;
            const char* names[] = { "note up", "note added", "clip moved", "channel level", "mixer level", "Patcher node", "note deleted" };
            for (std::size_t k = 0; k < kindCount.size(); ++k)
                perKind << names[k] << " " << (juce::int64) kindCount[k] << "x/" << (juce::int64) kindCopies[k] << " copies; ";
            line ("edits by kind (count / shared containers copied): " + perKind);
        }
        const auto after = processMemoryMb190sp();
        line ("steps " + juce::String (engine->getHistoryPosition()) + " of " + juce::String (steps) + " edits, in " + juce::String (editMs, 0) + " ms ("
              + juce::String (editMs / juce::jmax (1, steps), 2) + " ms an edit)");
       #if __has_include("core/CowVector.h")
        line ("shared containers copied by the edits: " + juce::String ((juce::int64) (cowdetail::sharedCopies().load() - copiesBefore)) + " ("
              + juce::String ((double) (cowdetail::sharedCopies().load() - copiesBefore) / juce::jmax (1, steps), 1) + " an edit)");
       #endif
        line ("history bytes (the cap's count): " + juce::String ((double) engine->getUndoBytes() / 1048576.0, 2) + " MB");
        line ("process memory: " + juce::String (before, 1) + " MB before, " + juce::String (after, 1) + " MB after: +" + juce::String (after - before, 1) + " MB");
        const auto u0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 10; ++i)
            engine->undo();
        const auto undoMs = (juce::Time::getMillisecondCounterHiRes() - u0) / 10.0;
        const auto r0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 10; ++i)
            engine->redo();
        const auto redoMs = (juce::Time::getMillisecondCounterHiRes() - r0) / 10.0;
        line ("undo " + juce::String (undoMs, 2) + " ms, redo " + juce::String (redoMs, 2) + " ms a step (10 each)");
        // what the history itself holds: the memory it gives back when it is cut to one step (the published states the
        // edits left behind stay: no audio device takes them in this run, so the process' growth above counts them too)
        const auto full = processMemoryMb190sp();
        engine->setUndoBytesForTest (1);
        const auto trimmed = processMemoryMb190sp();
        line ("history memory: " + juce::String (full - trimmed, 1) + " MB (" + juce::String (full, 1) + " MB with it, " + juce::String (trimmed, 1)
              + " MB with one step left; " + juce::String ((full - trimmed) / juce::jmax (1, steps - 1), 2) + " MB a step)");
        line ("result=OK");
        setApplicationReturnValue (0);
        engine.reset();
        quit();
    }
