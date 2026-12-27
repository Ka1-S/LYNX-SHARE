    // Round 192d (PR #427): while something is dragged the audio gets at most one snapshot every 30 ms, and the last one at the
    // release. Included in the app class of Main.cpp; --selftest "dragpublish192d" and --dragpublish192dtest <report>.
    //  A. the engine: many edits of a drag make few snapshots, the song has every one at once, the release hands over the last,
    //     a second release and a drag without an edit make none; an edit outside a drag goes to the audio at once, as before.
    //  B. a clip dragged in the Playlist, C. a note dragged in the Piano roll: few snapshots, the last place, one undo step; the
    //     mouse resting in the middle hands the place over without ending the drag.
    //  D. Undo, Play and a new channel in the middle of a drag.
    //  E. a drag that ends without a release (Esc, the focus gone, the view hidden, the window closed): the last place is heard.
    juce::String dragPublish192dCheck (juce::String& log)
    {
        using namespace lynx;
        Xm190Kit kit { log, {} };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        return kit.result;
#else
        auto* lookBefore = &juce::LookAndFeel::getDefaultLookAndFeel();
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopeGuard lookBack { [lookBefore] { juce::LookAndFeel::setDefaultLookAndFeel (lookBefore); } };
        const juce::ModifierKeys held (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier); // (Alt: no snap)
        const auto bar = (std::int64_t) Song::makeDefault().barTicks();
        const auto base = [bar] {
            auto s = Song::makeDefault();
            s.mode = PlayMode::song;
            s.patterns.resize (1);
            s.patterns[0].notes.clear();
            Note note;
            note.start = bar / 4;
            note.length = bar / 8;
            note.key = 60;
            s.patterns[0].notes.push_back (note);
            s.patterns[0].lengthTicks = bar;
            s.playlist.clear();
            Clip clip;
            clip.start = bar;
            clip.length = bar;
            s.playlist.push_back (clip);
            return s;
        };
        const auto waitOut = [] { juce::Thread::sleep (40); }; // (longer than a drag's 30 ms)
        const auto count = [] (std::uint64_t n) { return juce::String ((juce::int64) n) + " snapshots"; };

        // ---- A
        {
            AudioEngine engine (false);
            engine.setSong (base());
            waitOut();
            // moves until one waits: the second at the latest, unless this machine stood still for 30 ms in between
            const auto moveThatWaits = [&engine] (std::int64_t to) {
                for (int i = 0; i < 20 && ! engine.dragEditWaits(); ++i)
                    engine.editSong ([&] (Song& s) { s.playlist[0].start = to + i; });
                return engine.dragEditWaits();
            };
            const auto before = engine.getRackPublishCount();
            const auto from = juce::Time::getMillisecondCounterHiRes();
            int moves = 0;
            for (; juce::Time::getMillisecondCounterHiRes() - from < 300.0; ++moves)
            {
                const AudioEngine::DragEdits drag (engine);
                engine.editSong ([moves] (Song& s) { s.playlist[0].start = moves; });
                if (engine.getSong().playlist[0].start != moves)
                    kit.check ("A the song has each move at once", false);
                juce::Thread::sleep (1);
            }
            const auto during = engine.getRackPublishCount() - before;
            const auto most = (std::uint64_t) ((juce::Time::getMillisecondCounterHiRes() - from) / AudioEngine::dragPublishMs) + 1;
            kit.check ("A a drag's moves make at most one snapshot every 30 ms, and more than one", moves > 40 && during >= 2 && during <= most,
                       juce::String (moves) + " moves, " + count (during) + ", at most " + juce::String ((juce::int64) most));
            {
                const AudioEngine::DragEdits drag (engine);
                kit.check ("A the last move waits", moveThatWaits (7000));
            }
            auto now = engine.getRackPublishCount();
            const auto stamp = engine.getSongStamp(), edits = engine.getPublishCount();
            engine.endDragEdits();
            kit.check ("A the release hands it over, once", engine.getRackPublishCount() == now + 1 && ! engine.dragEditWaits());
            kit.check ("A ... and is no edit of its own", engine.getSongStamp() == stamp && engine.getPublishCount() == edits);
            engine.endDragEdits();
            {
                const AudioEngine::DragEdits drag (engine);
            }
            engine.endDragEdits();
            kit.check ("A nothing changed since: no snapshot", engine.getRackPublishCount() == now + 1);
            now = engine.getRackPublishCount();
            for (int i = 0; i < 5; ++i)
                engine.editSong ([i] (Song& s) { s.playlist[0].start = 100 + i; });
            kit.check ("A edits outside a drag go to the audio at once, each", engine.getRackPublishCount() == now + 5 && ! engine.dragEditWaits());

            // ---- D
            {
                const AudioEngine::DragEdits drag (engine);
                moveThatWaits (300);
                now = engine.getRackPublishCount();
                engine.editSong ([] (Song& s) { s.channels.push_back (s.channels.front()); });
                kit.check ("D a new channel does not wait", engine.getRackPublishCount() == now + 1 && ! engine.dragEditWaits());
                kit.check ("D (a move waits again)", moveThatWaits (400));
                engine.undo();
                kit.check ("D Undo is heard at once", ! engine.dragEditWaits() && engine.getSong().playlist[0].start < 400);
                const auto waited = moveThatWaits (500);
                engine.startPlayback();
                kit.check ("D Play starts with what the window shows", waited && ! engine.dragEditWaits());
                engine.stop();
            }
        }

        // a drag through the editor's own mouse handlers: `at` = the place after n of the moves
        const auto dragged = [&] (const juce::String& name, AudioEngine& engine, juce::Component& view, juce::Point<int> from, const std::function<std::int64_t()>& place) {
            const auto event = [&view, from, held] (juce::Point<int> p, bool moved) {
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), held, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &view, &view, now, from.toFloat(), now, 1, moved);
            };
            const auto moves = [&] (int first, int last, int pause) {
                for (int i = first; i != last; i += first < last ? 1 : -1)
                {
                    view.mouseDrag (event (from.translated (i, 0), true));
                    if (pause > 0)
                        juce::Thread::sleep (pause);
                }
            };
            const auto start = place();
            // slowly: every move is heard, as without the limit
            view.mouseDown (event (from, false));
            moves (1, 61, 34);
            view.mouseUp (event (from.translated (60, 0), true));
            const auto slow = place();
            engine.undo();
            const auto back = place();
            waitOut();
            // fast, with a rest in the middle
            const auto before = engine.getRackPublishCount();
            const auto began = juce::Time::getMillisecondCounterHiRes();
            view.mouseDown (event (from, false));
            moves (1, 31, 0);
            int at = 31;
            for (; at < 45 && ! engine.dragEditWaits(); ++at) // (this one was the 30 ms' snapshot: the next one waits)
                moves (at, at + 1, 0);
            const auto waits = engine.dragEditWaits();
            {
                SlowHost191p::HeldButton button;
                for (const auto rest = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - rest < 200;)
                {
                    engine.dispatchPendingMessages();
                    for (int i = 0; i < 256; ++i)
                    {
                        button.hold();
                        if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
                            break;
                    }
                    juce::Thread::sleep (3);
                }
            }
            juce::ModifierKeys::currentModifiers = {};
            const auto heard = ! engine.dragEditWaits();
            moves (at, 61, 0);
            const auto beforeRelease = engine.getRackPublishCount();
            const auto lastWaits = engine.dragEditWaits();
            view.mouseUp (event (from.translated (60, 0), true));
            const auto made = engine.getRackPublishCount() - before;
            const auto most = (std::uint64_t) ((juce::Time::getMillisecondCounterHiRes() - began) / AudioEngine::dragPublishMs) + 3;
            kit.check (name + ": the drag moves it, and Undo takes it back in one step", slow != start && back == start, juce::String (start) + " -> " + juce::String (slow) + " -> " + juce::String (back));
            kit.check (name + ": the mouse rests: the audio gets the place without the release", waits && heard, juce::String (waits ? "waited" : "did not wait") + (heard ? ", heard" : ", not heard"));
            kit.check (name + ": the drag goes on after the rest and ends where the slow one did", place() == slow, juce::String (place()) + " / " + juce::String (slow));
            kit.check (name + ": at the release nothing waits", ! engine.dragEditWaits() && engine.getRackPublishCount() >= beforeRelease + (lastWaits ? 1u : 0u));
            kit.check (name + ": few snapshots for 60 moves", made <= most && made < 30, count (made) + ", at most " + juce::String ((juce::int64) most));
            engine.undo();
            kit.check (name + ": one undo step", place() == start, juce::String (place()));
        };
        // ---- B
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            engine.setSong (base());
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 500);
            playlist.setVisible (true);
            playlist.setToolForSnapshot (EditTool::pencil);
            playlist.setViewForSnapshot (160.0, 0, 0);
            const auto body = playlist.clipBoundsForSnapshot (0);
            dragged ("B a clip in the Playlist", engine, playlist, body.getCentre(), [&engine] { return engine.getSong().playlist[0].start; });
        }
        // ---- C
        {
            AudioEngine engine (false);
            engine.setSong (base());
            PianoRollComponent roll (engine);
            roll.setBounds (0, 0, 1200, 600);
            roll.setVisible (true);
            roll.setToolForSnapshot (EditTool::pencil);
            roll.setViewForTests (0.0, 16, 60);
            const auto note = roll.noteBoundsForTests (0);
            kit.check ("C (the note is in view)", note.getWidth() > 12 && roll.getLocalBounds().contains (note), note.toString());
            dragged ("C a note in the Piano roll", engine, roll, note.getCentre().translated (-note.getWidth() / 6, 0), [&engine] { return engine.getSong().patterns[0].notes[0].start; });
        }
        // ---- E
        for (const bool notes : { false, true })
            for (const juce::String end : { "Esc", "the keyboard focus gone", "the view hidden", "the window closed" })
            {
                AudioEngine engine (false);
                engine.setSong (base());
                std::unique_ptr<juce::Component> view;
                juce::Point<int> from;
                if (notes)
                {
                    auto roll = std::make_unique<PianoRollComponent> (engine);
                    roll->setBounds (0, 0, 1200, 600);
                    roll->setVisible (true);
                    roll->setToolForSnapshot (EditTool::pencil);
                    roll->setViewForTests (0.0, 16, 60);
                    const auto note = roll->noteBoundsForTests (0);
                    from = note.getCentre().translated (-note.getWidth() / 6, 0);
                    view = std::move (roll);
                }
                else
                {
                    auto playlist = std::make_unique<PlaylistComponent> (engine);
                    playlist->setBounds (0, 0, 1400, 500);
                    playlist->setVisible (true);
                    playlist->setToolForSnapshot (EditTool::pencil);
                    playlist->setViewForSnapshot (160.0, 0, 0);
                    from = playlist->clipBoundsForSnapshot (0).getCentre();
                    view = std::move (playlist);
                }
                const auto place = [&] { return notes ? engine.getSong().patterns[0].notes[0].start : engine.getSong().playlist[0].start; };
                const auto event = [&] (juce::Point<int> p, bool moved) {
                    const auto now = juce::Time::getCurrentTime();
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), held, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, view.get(), view.get(), now, from.toFloat(), now, 1, moved);
                };
                const auto start = place();
                view->mouseDown (event (from, false));
                for (int i = 1; i < 40 && (i < 12 || ! engine.dragEditWaits()); ++i)
                    view->mouseDrag (event (from.translated (i, 0), true));
                const auto waits = engine.dragEditWaits();
                const auto last = place(), snapshots = (std::int64_t) engine.getRackPublishCount();
                if (end == "Esc")
                    (void) view->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                else if (end == "the keyboard focus gone")
                    view->focusLost (juce::Component::focusChangedDirectly);
                else if (end == "the view hidden")
                    view->setVisible (false);
                else
                    view.reset();
                {
                    SlowHost191p::HeldButton button; // (nobody saw the button come up)
                    for (const auto t = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - t < 150;)
                    {
                        engine.dispatchPendingMessages();
                        for (int i = 0; i < 256; ++i)
                        {
                            button.hold();
                            if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
                                break;
                        }
                        juce::Thread::sleep (3);
                    }
                }
                juce::ModifierKeys::currentModifiers = {};
                kit.check ("E " + juce::String (notes ? "a note" : "a clip") + ", " + end + ": the last place is heard, and stays",
                           waits && last != start && ! engine.dragEditWaits() && (std::int64_t) engine.getRackPublishCount() == snapshots + 1 && place() == last,
                           juce::String (start) + " -> " + juce::String (last) + " -> " + juce::String (place()) + ", " + count (engine.getRackPublishCount() - (std::uint64_t) snapshots));
            }
        juce::ModifierKeys::currentModifiers = {};
        return kit.result;
#endif
    }
