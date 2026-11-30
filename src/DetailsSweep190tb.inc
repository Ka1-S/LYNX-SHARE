    // --details190tbsweep <prefix> <project.flp> (round 190tb, details pass for 0.1.33): a grid sweep of the most-used surfaces
    // (Playlist, Piano roll, Channel rack, Mixer, Browser, toolbar) in the Pattern layout. At every 4th pixel it asks what
    // the hint bar would say (ui::hintFor on the deepest component) and which pointer the component shows after a mouse move.
    // <prefix>-sweep.tsv lists each distinct (surface, component, hint, pointer) with its count and bounding box, so the
    // round compares LYNX with FL 2026's captured hover texts and pointers, and finds controls with no hint at all.
    // Included in the app class of Main.cpp.
    bool runDetailsSweep190tb (const juce::String& prefix, const juce::String& project)
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (lynx::ui::showingForShots(), true);
        using namespace lynx;
        if (project.isEmpty())
            return false;
        flsettings::reset();
        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1920, 1080);
        ui.setVisible (true); // (getComponentAt finds nothing in an invisible component)
        ui.openFile (juce::File (project));
        offline.dispatchPendingMessages();

        const auto cursorName = [] (const juce::MouseCursor& c) -> juce::String {
            using M = juce::MouseCursor;
            const std::pair<M::StandardCursorType, const char*> standard[] = {
                { M::NormalCursor, "arrow" }, { M::IBeamCursor, "ibeam" }, { M::CrosshairCursor, "cross" },
                { M::CopyingCursor, "copy" }, { M::PointingHandCursor, "hand" }, { M::DraggingHandCursor, "grab" },
                { M::LeftRightResizeCursor, "size-we" }, { M::UpDownResizeCursor, "size-ns" },
                { M::UpDownLeftRightResizeCursor, "size-all" }, { M::WaitCursor, "wait" }, { M::NoCursor, "none" },
                { M::TopEdgeResizeCursor, "edge-top" }, { M::BottomEdgeResizeCursor, "edge-bottom" },
                { M::LeftEdgeResizeCursor, "edge-left" }, { M::RightEdgeResizeCursor, "edge-right" },
                { M::TopLeftCornerResizeCursor, "corner-tl" }, { M::TopRightCornerResizeCursor, "corner-tr" },
                { M::BottomLeftCornerResizeCursor, "corner-bl" }, { M::BottomRightCornerResizeCursor, "corner-br" },
            };
            for (const auto& [type, name] : standard)
                if (c == M (type))
                    return name;
            using G = gesture::Cursor;
            const std::pair<G, const char*> tools[] = { { G::draw, "pencil" }, { G::paint, "brush" }, { G::erase, "eraser" },
                                                        { G::mute, "mute" }, { G::slice, "knife" }, { G::zoom, "zoom" },
                                                        { G::listen, "listen" }, { G::slip, "slip" } };
            for (const auto& [tool, name] : tools)
                if (c == editorCursor (tool))
                    return name;
            return "custom";
        };

        struct Region
        {
            int count = 0;
            juce::Rectangle<int> box;
            juce::Point<int> first;
        };
        juce::String out;
        out << "surface\tcomponent\thint\tvalue?\tmenu\tpointer\tcount\tfirst\tbox\n";
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto sweep = [&] (const juce::String& surface, juce::Rectangle<int> area) {
            std::map<juce::String, Region> regions;
            std::map<juce::String, juce::String> lines;
            for (int y = area.getY() + 2; y < area.getBottom(); y += 4)
                for (int x = area.getX() + 2; x < area.getRight(); x += 4)
                {
                    const juce::Point<int> p (x, y);
                    auto* c = ui.getComponentAt (p);
                    if (c == nullptr)
                        continue;
                    const auto local = c->getLocalPoint (&ui, p);
                    const auto now = juce::Time::getCurrentTime();
                    c->mouseMove (juce::MouseEvent (source, local.toFloat(), {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, local.toFloat(), now, 0, false));
                    const auto h = ui::hintFor (c, local);
                    const auto pointer = cursorName (c->getLookAndFeel().getMouseCursorFor (*c));
                    auto type = juce::String (typeid (*c).name());
                    const auto key = surface + "\t" + type + "\t" + h.text.replace ("\t", " ").replace ("\n", " / ") + "\t"
                                     + (h.value.isNotEmpty() ? "v" : "-") + "\t" + (h.hasMenu ? "rmb" : "-") + "\t" + pointer;
                    auto& r = regions[key];
                    if (r.count++ == 0)
                    {
                        r.box = { x, y, 1, 1 };
                        r.first = p;
                    }
                    else
                        r.box = r.box.getUnion ({ x, y, 1, 1 });
                }
            for (const auto& [key, r] : regions)
                out << key << "\t" << r.count << "\t" << r.first.x << "," << r.first.y << "\t" << r.box.getX() << "," << r.box.getY()
                    << " " << r.box.getWidth() << "x" << r.box.getHeight() << "\n";
            savePng (ui.createComponentSnapshot (area, true, 1.0f), prefix + "-" + surface + ".png");
        };

        const char* names[] = { "rack", "pianoroll", "playlist", "mixer" };
        for (int tab = 0; tab < 4; ++tab)
        {
            ui.selectTabForSnapshot (tab);
            offline.dispatchPendingMessages();
            sweep (names[tab], ui.getLocalBounds().withTrimmedTop (ui.getToolbarBoundsForSnapshot().getHeight()));
        }
        sweep ("toolbar", ui.getToolbarBoundsForSnapshot());
        ui.showPanelsForSnapshot ({ workspace::Panel::browser });
        ui.waitForBrowserForSnapshot();
        offline.dispatchPendingMessages();
        auto& browser = ui.getBrowserForSnapshot();
        sweep ("browser", ui.getLocalArea (&browser, browser.getLocalBounds()).getIntersection (ui.getLocalBounds()));

        juce::File (prefix + "-sweep.tsv").replaceWithText (out);
        return true;
    }

    // --details190tbshot <prefix> <project.flp> (round 190tb): the hint bar as LYNX now writes it over the Playlist and the
    // Piano roll (FL's readouts, capture 190tb A1 / B1), 100 % and @150, and <prefix>-hints.txt with the texts.
    bool runDetailsShot190tb (const juce::String& prefix, const juce::String& project)
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (lynx::ui::showingForShots(), true);
        using namespace lynx;
        if (project.isEmpty())
            return false;
        flsettings::reset();
        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1920, 1080);
        ui.setVisible (true);
        ui.openFile (juce::File (project));
        offline.dispatchPendingMessages();
        juce::String texts;
        auto& bar = ui.getHintBarForSnapshot();
        const auto shoot = [&] (juce::Component& c, juce::Point<int> p, const juce::String& name) {
            const auto h = ui::hintFor (&c, p);
            texts << name << "\t" << h.text << "\t" << h.value << "\n";
            ui.setHintForSnapshot (h);
            const auto before = bar.getBounds();
            bar.setSize (juce::jmax (900, bar.getWidth()), juce::jmax (40, bar.getHeight()));
            savePng (bar.createComponentSnapshot (bar.getLocalBounds(), true, 1.0f), prefix + "-" + name + ".png");
            savePng (bar.createComponentSnapshot (bar.getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
            bar.setBounds (before);
        };

        ui.selectTabForSnapshot (2);
        offline.dispatchPendingMessages();
        auto& list = ui.getPlaylistForSnapshot();
        const auto clip = list.clipBoundsForSnapshot (0);
        shoot (list, clip.getCentre(), "pl-clip");
        shoot (list, { (int) list.xOfTickForSnapshot (1.0 * offline.getSong().barTicks() + 2.0 * ticksPerStep + 18.0 * ticksPerStep / 24.0), list.trackYForSnapshot (3) + 6 },
               "pl-grid");
        shoot (list, { (int) list.xOfTickForSnapshot (13.0 * offline.getSong().barTicks() + 15.0 * ticksPerStep), PlaylistComponent::rulerTop + 4 }, "pl-ruler");

        ui.selectTabForSnapshot (1);
        offline.dispatchPendingMessages();
        auto& roll = ui.getPianoRollForSnapshot();
        const auto note = roll.firstVisibleNoteForSnapshot();
        if (note.index >= 0)
            shoot (roll, note.bounds.getCentre(), "pr-note");
        shoot (roll, { roll.getWidth() / 2, roll.getHeight() / 3 }, "pr-grid");
        shoot (roll, { roll.getWidth() / 2, roll.rulerYForTests() }, "pr-ruler");
        shoot (roll, { roll.getWidth() / 2, roll.getHeight() - 60 }, "pr-velocity");
        juce::File (prefix + "-hints.txt").replaceWithText (texts);
        return true;
    }
