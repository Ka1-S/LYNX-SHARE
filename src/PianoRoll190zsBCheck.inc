    // Round 190zs-B (issue #523, typechai): FL's Piano roll Porta toggle beside Slide, new notes carrying the clicked note's
    // properties, the toggles following the clicked note, and the toolbar row's empty strip left to the window frame.
    // FL 2026 (FLEngine_x64.dll, REA in /mnt/e/lynx-work/issues035_190zs/B/NOTES.md): TEventEditForm.SlideBtn (+0x870,
    // hint "Slide", key S) and PortaBtn (+0x878, hint "Portamento", key O) say what new notes are (0xe92d7d: flag 8 =
    // slide, the colour byte's bit 0x10 = porta, its low nibble = the editor's note colour); PianoPanelMouseUp (0xe67110)
    // sets both buttons and the note colour from the clicked note.
    // LYNX --pianoroll190zsbtest <report> [shot prefix] and --selftest "pianoRoll190zsB".
    juce::String pianoRoll190zsBCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };

        auto song = Song::makeDefault();
        song.currentPattern = 0;
        auto& pattern = song.patterns.front();
        pattern.notes.clear();
        const auto add = [&pattern] (std::int64_t start, int key, bool slide, bool porta, int colour, float velocity, float pan) {
            Note n;
            n.channel = 0;
            n.start = start;
            n.length = 2 * ticksPerStep;
            n.key = key;
            n.slide = slide;
            n.porta = porta;
            n.colour = colour;
            n.velocity = velocity;
            n.pan = pan;
            n.release = 0.25f;
            n.modX = 0.3f;
            n.modY = 0.7f;
            n.finePitch = 0.6f;
            pattern.notes.push_back (n);
        };
        add (0, 62, true, false, 3, 0.31f, 0.2f);                // a slide note, colour 4 in FL's numbering
        add (8 * ticksPerStep, 66, false, true, 5, 0.66f, 0.8f); // a porta note
        AudioEngine engine (false);
        engine.setSong (song);
        engine.setSelectedChannel (0);
        PianoRollComponent roll (engine);
        roll.setVisible (true); // (getComponentAt answers for a shown component only)
        roll.setBounds (0, 0, 1500, 720);
        roll.setTitleBarInsets (180, 110);
        engine.dispatchPendingMessages();
        roll.scrollToNotes();
        roll.setToolForSnapshot (EditTool::pencil);
        const auto patternNotes = [&engine] { return engine.getSong().patterns.front().notes; };
        const auto click = [&roll, &engine] (juce::Point<int> at) {
            roll.pressForSnapshot (at);
            roll.releaseForSnapshot (at);
            engine.dispatchPendingMessages();
        };

        // --- (a) the Porta toggle beside Slide ---
        auto& slide = roll.slideButtonForTests();
        auto& porta = roll.portaButtonForTests();
        check ("the Porta toggle is shown", porta.isVisible() && ! porta.getBounds().isEmpty());
        check ("... right after Slide, on its row", porta.getY() == slide.getY() && porta.getX() > slide.getRight() && porta.getX() - slide.getRight() <= 8,
               slide.getBounds().toString() + " / " + porta.getBounds().toString());
        check ("both start off", ! roll.slideToggleForTests() && ! roll.portaToggleForTests());
        roll.runKeyAction ("pianoRoll.porta");
        check ("pianoRoll.porta (FL's O) turns Porta on", roll.portaToggleForTests());
        roll.runKeyAction ("pianoRoll.porta");
        check ("... and off", ! roll.portaToggleForTests());

        // --- (c) a click on a note sets the toggles and the note colour from it (FL's PianoPanelMouseUp) ---
        // (the two notes where they are drawn: pattern order = start order)
        juce::Point<int> slideNoteAt, portaNoteAt;
        auto portaRight = 0;
        for (int i = 0; i < (int) patternNotes().size(); ++i)
        {
            const auto r = roll.noteBoundsForTests (i);
            (patternNotes()[(std::size_t) i].slide ? slideNoteAt : portaNoteAt) = r.getCentre();
            if (patternNotes()[(std::size_t) i].porta)
                portaRight = r.getRight();
        }
        const auto lastEnd = 10 * ticksPerStep; // (the porta note's end: new notes start after it)
        check ("both notes are on screen", roll.getLocalBounds().withTrimmedTop (60).contains (slideNoteAt) && roll.getLocalBounds().withTrimmedTop (60).contains (portaNoteAt),
               slideNoteAt.toString() + " / " + portaNoteAt.toString());
        if (! roll.getLocalBounds().contains (slideNoteAt) || ! roll.getLocalBounds().contains (portaNoteAt))
            return result;

        click (slideNoteAt);
        check ("click on the slide note: Slide lights", roll.slideToggleForTests());
        check ("... Porta stays off", ! roll.portaToggleForTests());
        check ("... the note colour becomes the note's (FL)", roll.noteColourForTests() == 3, juce::String (roll.noteColourForTests()));

        // --- (b) a new note carries the clicked note's properties ---
        const auto countBefore = patternNotes().size();
        const juce::Point<int> emptyAt (juce::jmin (roll.getWidth() - 80, portaRight + 160), slideNoteAt.y);
        click (emptyAt);
        {
            const auto all = patternNotes();
            check ("a click on the empty grid adds a note", all.size() == countBefore + 1, juce::String ((int) all.size()));
            const Note* made = nullptr;
            for (const auto& n : all)
                if (n.start >= lastEnd)
                    made = &n;
            check ("... found", made != nullptr);
            if (made != nullptr)
            {
                check ("... it is a slide note, not porta", made->slide && ! made->porta);
                check ("... colour, velocity, pan from the clicked note", made->colour == 3 && std::abs (made->velocity - 0.31f) < 1.0e-4f && std::abs (made->pan - 0.2f) < 1.0e-4f,
                       juce::String (made->colour) + " " + juce::String (made->velocity) + " " + juce::String (made->pan));
                check ("... release, fine pitch, mod X / Y from it", std::abs (made->release - 0.25f) < 1.0e-4f && std::abs (made->finePitch - 0.6f) < 1.0e-4f
                                                                         && std::abs (made->modX - 0.3f) < 1.0e-4f && std::abs (made->modY - 0.7f) < 1.0e-4f);
                check ("... its length is the clicked note's", made->length == 2 * ticksPerStep, juce::String (made->length));
            }
        }

        click (portaNoteAt);
        check ("click on the porta note: Porta lights, Slide goes off", roll.portaToggleForTests() && ! roll.slideToggleForTests());
        check ("... colour 5", roll.noteColourForTests() == 5, juce::String (roll.noteColourForTests()));
        const auto countBefore2 = patternNotes().size();
        click (emptyAt.translated (0, 60));
        {
            const auto all = patternNotes();
            bool found = false;
            for (const auto& n : all)
                if (n.start >= lastEnd && n.porta && ! n.slide && n.colour == 5
                    && std::abs (n.velocity - 0.66f) < 1.0e-4f)
                    found = true;
            check ("the next new note is a porta note with its colour and velocity", all.size() == countBefore2 + 1 && found);
        }

        // the Select tool (FL's PianoPanelMouseUp only takes the note with the Draw / Paint tools)
        roll.setToolForSnapshot (EditTool::lasso);
        click (slideNoteAt);
        check ("Select tool: a click selects, the toggles stay (FL)", roll.portaToggleForTests() && ! roll.slideToggleForTests());
        roll.setToolForSnapshot (EditTool::pencil);

        // --- (d) the toolbar row's empty strip belongs to the window frame: nothing of the editor takes a press there ---
        for (const auto width : { 1500, 1180, 960 })
        {
            roll.setBounds (0, 0, width, 720);
            engine.dispatchPendingMessages();
            const auto strip = roll.emptyTitleStripForTests();
            int bad = 0, probes = 0;
            juce::String firstBad;
            for (int x = strip.getX(); x < strip.getRight(); x += 3)
                for (int y = 2; y < strip.getBottom() - 1; y += 3)
                {
                    ++probes;
                    if (auto* c = roll.getComponentAt (x, y); c != &roll)
                    {
                        if (bad++ == 0)
                            firstBad = juce::String (x) + "," + juce::String (y) + " " + (c != nullptr ? c->getName() + " " + c->getBounds().toString() : juce::String ("none"));
                    }
                }
            check ("width " + juce::String (width) + ": the empty strip (" + strip.toString() + ") is the editor's own background", strip.getWidth() >= 0 && bad == 0,
                   juce::String (bad) + " of " + juce::String (probes) + " " + firstBad);
        }

        // --- (d) through the main window: a press on the strip and a drag move the Piano roll's frame ---
        {
            MainComponent ui (engine, false);
            ui.setSize (1800, 1000);
            ui.showPanelsForSnapshot ({ workspace::Panel::pianoRoll });
            engine.dispatchPendingMessages();
            auto& pr = ui.getPianoRollForSnapshot();
            auto* frame = pr.getParentComponent();
            check ("the main window's Piano roll sits in a frame", frame != nullptr && pr.isVisible());
            if (frame != nullptr)
            {
                // a wide window: room right of the toolbar (the strip)
                frame->setBounds (40, juce::jmax (40, frame->getY()), 1500, 640);
                engine.dispatchPendingMessages();
                pr.scrollToNotes();
                pr.setToolForSnapshot (EditTool::pencil);
                const auto strip = pr.emptyTitleStripForTests();
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                int moved = 0, tried = 0;
                juce::String stuck;
                for (int x = strip.getX() + 2; x < strip.getRight() - 2; x += juce::jmax (4, strip.getWidth() / 9))
                {
                    const juce::Point<int> at (x, strip.getCentreY());
                    auto* hit = pr.getComponentAt (at);
                    if (hit == nullptr)
                        continue;
                    ++tried;
                    const auto before = frame->getBounds();
                    // as JUCE delivers it: to the component under the mouse, then to the frame's mouse listener
                    const auto inHit = hit->getLocalPoint (&pr, at).toFloat();
                    const juce::MouseEvent down (source, inHit, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, hit, hit,
                                                 now, inHit, now, 1, false);
                    const juce::MouseEvent dragged (source, inHit + juce::Point<float> (30.0f, 20.0f), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier) /* no Alt */,
                                                    1.0f, 0.0f, 0.0f, 0.0f, 0.0f, hit, hit, now, inHit, now, 1, true);
                    frame->mouseDown (down);
                    frame->mouseDrag (dragged);
                    frame->mouseUp (dragged);
                    engine.dispatchPendingMessages();
                    if (frame->getBounds() != before)
                        ++moved;
                    else if (stuck.isEmpty())
                        stuck = juce::String (x) + " (" + hit->getName() + ")";
                }
                check ("a drag from every probe of the strip moves the window", tried > 0 && moved == tried,
                       juce::String (moved) + " of " + juce::String (tried) + " " + stuck + " strip " + strip.toString());
                // a click on the porta note lights Porta in this window's toolbar too (and the shot shows it)
                for (int i = 0; i < (int) engine.getSong().patterns.front().notes.size(); ++i)
                    if (const auto& n = engine.getSong().patterns.front().notes[(std::size_t) i]; n.porta && ! n.slide && n.start < 10 * ticksPerStep)
                    {
                        const auto r = pr.noteBoundsForTests (i);
                        if (pr.getLocalBounds().withTrimmedTop (60).contains (r.getCentre()))
                        {
                            pr.pressForSnapshot (r.getCentre());
                            pr.releaseForSnapshot (r.getCentre());
                            engine.dispatchPendingMessages();
                            check ("main window: a click on the porta note lights Porta", pr.portaToggleForTests() && ! pr.slideToggleForTests());
                        }
                        else
                            log << "note  main window: the porta note is scrolled out of view (" << r.toString() << "): Porta lit by its key for the shot\n";
                        break;
                    }
                if (! pr.portaToggleForTests())
                    pr.runKeyAction ("pianoRoll.porta");
                if (shots.isNotEmpty())
                {
                    const auto whole = ui.getLocalArea (frame, frame->getLocalBounds());
                    const auto area = whole.withHeight (Workspace::titleHeight + 40);
                    for (const auto scale : { 1.0f, 1.5f })
                    {
                        const auto suffix = scale > 1.0f ? juce::String ("@150") : juce::String();
                        // the toolbar: Slide and Porta side by side, Porta lit by a click on a porta note
                        savePng (ui.createComponentSnapshot (area, true, scale), shots + "-toolbar" + suffix + ".png");
                        // the whole window: the clicked porta note and the lit toggle
                        savePng (ui.createComponentSnapshot (whole, true, scale), shots + "-porta-note" + suffix + ".png");
                        // the empty strip outlined (the window's drag strip)
                        auto image = ui.createComponentSnapshot (area, true, scale);
                        {
                            juce::Graphics g (image);
                            g.addTransform (juce::AffineTransform::scale (scale));
                            const auto r = ui.getLocalArea (&pr, pr.emptyTitleStripForTests()).translated (-area.getX(), -area.getY());
                            g.setColour (juce::Colours::yellow.withAlpha (0.9f));
                            g.drawRect (r, 2);
                        }
                        savePng (image, shots + "-dragstrip" + suffix + ".png");
                    }
                }
            }
        }

        // --- follow-up 5c: a settings file written on safewrite's writer thread is read back as it will be, and lands with
        // the same bytes as the message thread's write did (the start-up writes moved there: views, defaults-seen,
        // windows-tip, scan-retry)
        {
            const auto folder = juce::File::createTempFile ("lynx-190zsB-later");
            folder.createDirectory();
            const auto later = folder.getChildFile ("browser-view.txt"), now = folder.getChildFile ("browser-view-now.txt");
            const juce::String first ("a=1\nb=2\n"), second (juce::String::fromUTF8 ("a=1\nb=3\nc=\xc3\xa9\n"));
            lynx::safewrite::replaceWithTextLater (later, first);
            lynx::safewrite::replaceWithTextLater (later, second);
            check ("5c: the newest text waiting is what a reader gets", lynx::safewrite::loadTextLatest (later) == second);
            check ("5c: everything lands on a flush", lynx::safewrite::flushPendingWrites (10000));
            juce::String waiting;
            check ("5c: nothing waits after it", ! lynx::safewrite::LaterWriter::get().waitingText (later, waiting));
            lynx::safewrite::replaceWithText (now, second);
            juce::MemoryBlock a, b;
            later.loadFileAsData (a);
            now.loadFileAsData (b);
            check ("5c: the same bytes as the message thread's write", a.getSize() > 0 && a == b, juce::String ((int) a.getSize()) + " / " + juce::String ((int) b.getSize()));
            check ("5c: read back from the disk", lynx::safewrite::loadTextLatest (later) == later.loadFileAsString());
            folder.deleteRecursively();
        }
        return result;
    }
