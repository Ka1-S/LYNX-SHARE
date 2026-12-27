    // Round 192c: a window whose page has a fixed proportion, made smaller to fit the screen or by its edge, has the page's
    // proportion: no strip of it empty beside the page. Each case is run twice, with the law before the repair
    // (setKeepsProportionForTest (false)): red, and with it: green. --round192cfittest <report> [<folder>: pictures of the
    // windows, before and after, and every instrument's tabs]; --selftest runs it without the folder.
    juce::String round192cFitCheck (juce::String& log, const juce::File& folder = {})
    {
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (folder);
        log << "skipped on this platform (the check pumps the message queue)\n";
        return "OK";
#else
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        const auto text = [] (juce::Rectangle<int> r) { return juce::String (r.getWidth()) + " x " + juce::String (r.getHeight()) + " at " + juce::String (r.getX()) + ", " + juce::String (r.getY()); };
        // a taskbar at the lower edge, as Windows and macOS report one (LYNX_FIT_TASKBAR=<height>). JUCE on Linux says that the whole
        // screen is free whatever panel is on it, so there it's cut from the screen by hand; the last check says that it was there
        auto& screens = const_cast<juce::Displays&> (juce::Desktop::getInstance().getDisplays()).displays;
        const auto screensBefore = screens;
        const auto taskbar = juce::SystemStats::getEnvironmentVariable ("LYNX_FIT_TASKBAR", "0").getIntValue();
        for (auto& d : screens)
            d.userArea = d.userArea.withBottom (juce::jmin (d.userArea.getBottom(), d.totalArea.getBottom() - taskbar));
        const auto barsSeen = [&screens] {
            juce::StringArray list;
            for (const auto& d : screens)
                list.add (d.totalArea.toString() + ", free " + d.userArea.toString());
            return list.joinIntoString (" | ");
        };
        log << "     screens: " << barsSeen() << "\n";
        const auto motionBefore = std::exchange (ui::motion::enabled(), false);
        auto* const dockBefore = dynamic_cast<Workspace*> (editorDockArea());
        const auto detachedBefore = editorsDetachedNow();
        const auto placesBefore = windowplaces::all();
        setEditorDock (nullptr);
        closeChannelSettings();

        // the window on the desktop with a page of LYNX's own
        const auto shown = []() -> juce::DocumentWindow* {
            for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
                if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::Desktop::getInstance().getComponent (i)); w != nullptr && w->isVisible() && dynamic_cast<KeepsProportion*> (w) != nullptr)
                    return w;
            return nullptr;
        };
        const auto frameOf = [] (juce::Component& w) {
            if (auto* peer = w.isOnDesktop() ? w.getPeer() : nullptr)
                if (const auto size = peer->getFrameSizeIfPresent())
                    return static_cast<const juce::BorderSize<int>&> (*size);
            return juce::BorderSize<int>();
        };
        const auto roomOf = [&frameOf] (juce::Component& w) -> juce::Point<int> {
            const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (w.getBounds());
            const auto frame = frameOf (w);
            return display == nullptr ? juce::Point<int>() : juce::Point<int> (display->userArea.getWidth() - frame.getLeftAndRight(), display->userArea.getHeight() - frame.getTopAndBottom());
        };
        // what is empty beside the page: to its right, below it
        const auto strip = [] (juce::DocumentWindow& w) -> juce::Point<int> {
            auto* content = w.getContentComponent();
            auto* page = content != nullptr ? content->getChildComponent (0) : nullptr;
            if (page == nullptr)
                return { 9999, 9999 };
            const auto r = content->getLocalArea (page, page->getLocalBounds());
            return { content->getWidth() - r.getRight(), content->getHeight() - r.getBottom() };
        };
        const auto fault = [&] (juce::DocumentWindow* w) -> juce::String {
            if (w == nullptr)
                return "no window";
            const auto room = roomOf (*w);
            const auto empty = strip (*w);
            if (w->getWidth() > room.x || w->getHeight() > room.y)
                return text (w->getBounds()) + ", larger than " + room.toString();
            if (taskbar > 0)
                if (const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (w->getBounds()); d != nullptr && frameOf (*w).addedTo (w->getBounds()).getBottom() > d->userArea.getBottom())
                    return text (w->getBounds()) + ", under the taskbar, free " + d->userArea.toString();
            if (empty.x > 2 || empty.y > 2 || empty.x < -2 || empty.y < -2)
                return text (w->getBounds()) + ", empty " + empty.toString();
            return {};
        };
        const auto snap = [&folder] (juce::DocumentWindow* w, const juce::String& name) {
            if (folder == juce::File() || w == nullptr)
                return;
            folder.createDirectory();
            const auto file = folder.getChildFile (name + ".png");
            file.deleteFile();
            juce::FileOutputStream out (file);
            if (out.openedOk())
                juce::PNGImageFormat().writeImageToStream (w->createComponentSnapshot (w->getLocalBounds(), true, 1.0f), out);
        };
        std::uint64_t fresh = 0x192c100000ull;
        const auto songOf = [] (const ChannelDef& channel, int scale, std::uint64_t uid) {
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels.push_back (channel);
            song.channels[0].uid = uid;
            song.channels[0].editorScale = scale;
            song.patterns.emplace_back();
            return song;
        };
        const auto channelOf = [this] (InstrumentKind kind) {
            if (const auto made = natives::makeChannel (kind, flStudioAccess()))
                return *made;
            ChannelDef c;
            c.instrument = kind;
            return c;
        };

        const std::pair<InstrumentKind, const char*> kinds[] { { InstrumentKind::sytrus, "Sytrus" }, { InstrumentKind::sampler, "Sampler" }, { InstrumentKind::sawer, "Sawer" },
                                                             { InstrumentKind::toxic, "Toxic Biohazard" } };
        // 1. larger than the screen: at 400 % a wide page and tall ones everywhere, at the default size on a small screen
        {
            juce::StringArray before, after, missing;
            for (const auto& [kind, name] : kinds)
                for (const auto scale : { 0, 400 })
                    for (const auto on : { false, true })
                    {
                        setKeepsProportionForTest (on);
                        AudioEngine engine (false);
                        engine.setSong (songOf (channelOf (kind), scale, ++fresh));
                        engine.dispatchPendingMessages();
                        openChannelSettings (engine, 0);
                        Xm190Kit::settle (60);
                        auto* w = shown();
                        const juce::String which (juce::String (name) + (scale == 0 ? "" : " at 400 %"));
                        const auto f = fault (w);
                        log << "     " << which << (on ? ", now: " : ", before: ") << (w != nullptr ? text (w->getBounds()) + ", room " + roomOf (*w).toString() + ", empty " + strip (*w).toString() : juce::String ("no window")) << "\n";
                        if (f.isNotEmpty())
                            (on ? after : before).add (which + ": " + f);
                        else if (! on && scale == 400)
                            missing.add (which);
                        snap (w, "size-" + juce::String (name).replace (" ", "-") + "-" + juce::String (scale == 0 ? "default" : "400") + (on ? "-after" : "-before"));
                        closeChannelSettings();
                    }
            check ("larger than the screen: red without the repair", before.size() >= 3, before.joinIntoString ("; ") + (missing.isEmpty() ? juce::String() : "; right as it was: " + missing.joinIntoString (", ")));
            check ("larger than the screen: it fits, nothing empty beside the page", after.isEmpty(), after.joinIntoString ("; "));
        }

        // 2. made smaller by its edge, with the system's title bar; what was drawn is there again
        {
            juce::StringArray before, after, moved;
            auto bar = 0;
            for (const auto& [kind, name] : kinds)
                for (const auto on : { false, true })
                {
                    setKeepsProportionForTest (on);
                    AudioEngine engine (false);
                    engine.setSong (songOf (channelOf (kind), 80, ++fresh));
                    engine.dispatchPendingMessages();
                    openChannelSettings (engine, 0);
                    Xm190Kit::settle (120);
                    auto* w = shown();
                    if (w == nullptr || w->getConstrainer() == nullptr)
                    {
                        after.add (juce::String (name) + ": no window");
                        continue;
                    }
                    bar = juce::jmax (bar, frameOf (*w).getTop());
                    for (const auto right : { true, false })
                    {
                        const auto now = w->getBounds();
                        const auto wanted = right ? now.withWidth (now.getWidth() - 60) : now.withHeight (now.getHeight() - 40);
                        w->getConstrainer()->resizeStart();
                        w->getConstrainer()->setBoundsForComponent (w, wanted, false, false, ! right, right);
                        w->getConstrainer()->resizeEnd();
                        Xm190Kit::settle (30);
                        log << "     " << name << (right ? ", right edge" : ", bottom edge") << (on ? ", now: " : ", before: ") << text (now) << " -> " << text (w->getBounds()) << ", empty " << strip (*w).toString()
                            << ", title bar " << frameOf (*w).getTop() << "\n";
                        if (const auto f = fault (w); f.isNotEmpty())
                            (on ? after : before).add (juce::String (name) + (right ? ", right edge: " : ", bottom edge: ") + f);
                        if (on && std::abs (right ? w->getWidth() - wanted.getWidth() : w->getHeight() - wanted.getHeight()) > 2)
                            after.add (juce::String (name) + ": the edge is not where it was drawn, " + text (w->getBounds()) + " for " + text (wanted));
                    }
                    snap (w, "edge-" + juce::String (name).replace (" ", "-") + (on ? "-after" : "-before"));
                    // closed and opened again six times: neither its size nor its place creeps
                    std::vector<juce::Rectangle<int>> seen;
                    const auto drawn = w->getBounds();
                    for (int k = 0; on && k < 6; ++k)
                    {
                        closeChannelSettings();
                        Xm190Kit::settle (20);
                        openChannelSettings (engine, 0);
                        Xm190Kit::settle (120);
                        if (auto* again = shown())
                            seen.push_back (again->getBounds());
                    }
                    if (on)
                    {
                        juce::String places;
                        for (const auto& r : seen)
                            places << text (r) << " | ";
                        log << "     " << name << ", drawn " << text (drawn) << ", opened again: " << places << "\n";
                        if (seen.size() != 6 || std::abs (seen.front().getWidth() - drawn.getWidth()) > juce::jmax (3, drawn.getWidth() / 100) || std::abs (seen.front().getHeight() - drawn.getHeight()) > juce::jmax (3, drawn.getHeight() / 100)
                            || std::any_of (seen.begin(), seen.end(), [&seen] (const auto& r) { return r != seen.front(); }))
                            moved.add (juce::String (name) + ": drawn " + text (drawn) + ", then " + places);
                    }
                    closeChannelSettings();
                }
            if (bar >= 10) // (a screen without a window manager has no title bars to count)
                check ("made smaller by its edge: red without the repair", ! before.isEmpty(), before.joinIntoString ("; "));
            else
                log << "     no title bar of the system's on this screen: nothing to count in an edge's drag\n";
            check ("made smaller by its edge: the page's proportion, the system's title bar counted", after.isEmpty(), after.joinIntoString ("; "));
            check ("opened again six times: the size and the place stay", moved.isEmpty(), moved.joinIntoString ("; "));
        }

        // 3. docked and a window of its own in turn: each kind keeps its size and place, none grows or creeps by a title bar
        setKeepsProportionForTest (true);
        if (nativechild::dockingEnabled())
        {
            juce::DocumentWindow standIn ("LYNX (window fit check)", juce::Colours::black, 0, true);
            juce::Component room;
            auto desk = std::make_unique<Workspace>();
            room.addAndMakeVisible (*desk);
            standIn.setUsingNativeTitleBar (true);
            standIn.setContentNonOwned (&room, false);
            standIn.setBounds (20, 40, 960, 660);
            standIn.setVisible (true);
            desk->setBounds (0, 0, 960, 660);
            setEditorDock (desk.get());
            Xm190Kit::settle (250); // (the window manager has framed it: the workspace's place on the screen is the last one)
            AudioEngine engine (false);
            engine.setSong (songOf (channelOf (InstrumentKind::sawer), 80, ++fresh));
            engine.dispatchPendingMessages();
            std::vector<juce::Rectangle<int>> docked, own;
            for (int k = 0; k < 6; ++k)
                for (const auto detached : { false, true })
                {
                    setEditorsDetached (detached);
                    openChannelSettings (engine, 0);
                    Xm190Kit::settle (120);
                    juce::DocumentWindow* w = nullptr;
                    if (! detached)
                    {
                        const auto all = dockedEditorWindows();
                        w = all.empty() ? nullptr : all.back();
                    }
                    else
                        w = shown();
                    if (w != nullptr)
                        (detached ? own : docked).push_back (detached ? w->getBounds() : nativechild::boundsIn (*w, *desk));
                    closeChannelSettings();
                    Xm190Kit::settle (20);
                }
            juce::String places;
            places << "workspace at " << text (desk->getScreenBounds()) << "; ";
            for (const auto* list : { &docked, &own })
            {
                places << (list == &docked ? "docked: " : "; its own window: ");
                for (const auto& r : *list)
                    places << text (r) << " | ";
            }
            const auto same = [] (const std::vector<juce::Rectangle<int>>& list) { return list.size() == 6 && std::all_of (list.begin(), list.end(), [&list] (const auto& r) { return r == list.front(); }); };
            check ("docked and undocked six times: the size and the place stay", same (docked) && same (own), places);
            check ("... and docking wrote no other size into the project", engine.getSong().channels[0].editorScale == 80, juce::String (engine.getSong().channels[0].editorScale));
            setEditorDock (nullptr);
            standIn.setVisible (false);
            standIn.clearContentComponent();
            desk = nullptr;
            Xm190Kit::settle (40);
        }
        else
            log << "     NOT RUN: docked and undocked in turn (docking is off here; LYNX_DOCKED_PLUGINS=1 turns it on)\n";

        // 4. a small screen in between
        const auto withArea = [&screens] (juce::Rectangle<int> area, const std::function<void()>& run) {
            const auto before = screens;
            for (auto& d : screens)
                d.userArea = area.getIntersection (d.totalArea);
            run();
            screens = before;
        };
        {
            AudioEngine engine (false);
            engine.setSong (songOf (channelOf (InstrumentKind::sawer), 0, ++fresh));
            engine.dispatchPendingMessages();
            const auto size = [&]() -> juce::Point<int> {
                openChannelSettings (engine, 0);
                Xm190Kit::settle (60);
                auto* w = shown();
                const auto r = w != nullptr ? juce::Point<int> (w->getWidth(), w->getHeight()) : juce::Point<int>();
                closeChannelSettings();
                Xm190Kit::settle (10);
                return r;
            };
            juce::Point<int> small;
            const auto first = size();
            withArea ({ 0, 0, 640, 400 }, [&] { small = size(); });
            const auto back = size();
            check ("a small screen in between, an instrument: the old size again", small.x > 0 && small.x < first.x && small.y < first.y && back == first && engine.getSong().channels[0].editorScale == 0,
                   first.toString() + "; " + small.toString() + "; " + back.toString());
        }

        // 4a. a window that was fitted to a small screen, made larger by hand: that size stays, also closed and opened again. Drawn past
        // the screen's edge it stays while it is open; opened again it fits the screen, and a larger screen gives the drawn size.
        // What resizeEnd keeps is the channel's Scaling, a whole percent of FL's size: the page's size at the percent nearest to the
        // drawn edge comes back, to the pixel, and the same one each of five times (Sawer's page is 1072 wide, a percent of it 8.6
        // pixels: drawn 416 wide = 48.5 %, kept as 49 %, 420 wide). Expected on Windows and macOS just the same: there JUCE calls
        // resizeEnd itself, here the check does
        {
            juce::StringArray bad, seen;
            for (const auto& [kind, name] : kinds)
            {
                AudioEngine engine (false);
                engine.setSong (songOf (channelOf (kind), 0, ++fresh));
                engine.dispatchPendingMessages();
                const auto open = [&]() -> juce::DocumentWindow* {
                    openChannelSettings (engine, 0);
                    Xm190Kit::settle (120);
                    return shown();
                };
                const auto draw = [] (juce::DocumentWindow& w, int width) {
                    // (as a hand draws it: two pixels at a time)
                    w.getConstrainer()->resizeStart();
                    for (auto now = w.getWidth(); now != width;)
                    {
                        now += juce::jlimit (-2, 2, width - now);
                        w.getConstrainer()->setBoundsForComponent (&w, w.getBounds().withWidth (now), false, false, false, true);
                    }
                    w.getConstrainer()->resizeEnd();
                    Xm190Kit::settle (30);
                };
                const auto alike = [] (juce::Rectangle<int> a, juce::Rectangle<int> b) { return std::abs (a.getWidth() - b.getWidth()) <= 1 && std::abs (a.getHeight() - b.getHeight()) <= 1; };
                juce::Point<int> page, room;
                const auto scaling = [&] { return editorscale::percentOf (engine.getSong().channels[0].editorScale); };
                const auto contentOf = [] (juce::DocumentWindow& w) { return juce::Point<int> (w.getContentComponent()->getWidth(), w.getContentComponent()->getHeight()); };
                // (the nearest percent; the drawn width itself is rounded to a pixel)
                const auto nearest = [&] (juce::Point<int> drawnTo, int percent) { return std::abs (drawnTo.x * (double) editorscale::defaultPercent / page.x - percent) <= 0.5 + (double) editorscale::defaultPercent / page.x; };
                const auto atPercent = [&] (juce::Point<int> now, int percent, juce::Point<int> limit) {
                    auto factor = editorscale::factorOf (percent);
                    if (limit.x > 0)
                        factor = juce::jmin (factor, limit.x / (double) page.x, limit.y / (double) page.y);
                    return std::abs (now.x - page.x * factor) <= 1.5 && std::abs (now.y - page.y * factor) <= 1.5;
                };
                juce::Rectangle<int> fitted, smaller, larger, past, pastAgain, big;
                juce::Point<int> largerPage, pastPage, bigPage;
                int percent = 0, pastPercent = 0;
                auto kept = true, slowly = true;
                juce::String five, ends;
                withArea ({ 0, 0, 640, 400 }, [&] {
                    if (auto* w = open())
                    {
                        fitted = w->getBounds();
                        if (auto* inside = w->getContentComponent()->getChildComponent (0))
                            page = { juce::jmax (1, inside->getWidth()), juce::jmax (1, inside->getHeight()) };
                        draw (*w, fitted.getWidth() * 6 / 10);
                        smaller = w->getBounds();
                        // two edges a percent apart, each drawn up from there: the Scaling is the percent the edge was let go at
                        const auto first = juce::roundToInt (fitted.getWidth() * 0.75 * editorscale::defaultPercent / page.x);
                        for (const auto at : { first, first + 1 })
                        {
                            draw (*w, smaller.getWidth());
                            draw (*w, juce::roundToInt (page.x * editorscale::factorOf (at)) + w->getContentComponentBorder().getLeftAndRight());
                            const auto off = std::abs (contentOf (*w).x - page.x * editorscale::factorOf (scaling()));
                            ends << (ends.isEmpty() ? "" : ", ") << contentOf (*w).x << " = " << at << " %, kept " << scaling() << " %, " << juce::String (off, 1) << " px off";
                            slowly = slowly && scaling() == at && off <= 1.5;
                        }
                        draw (*w, fitted.getWidth() * 8 / 10);
                        larger = w->getBounds();
                        largerPage = contentOf (*w);
                        percent = scaling();
                        kept = page.x > 0 && nearest (largerPage, percent);
                    }
                    closeChannelSettings();
                    Xm190Kit::settle (20);
                    juce::Point<int> firstTime;
                    for (int k = 0; k < 5; ++k)
                    {
                        auto* w = open();
                        const auto now = w != nullptr ? contentOf (*w) : juce::Point<int>();
                        if (k == 0)
                            firstTime = now;
                        five << (k > 0 ? ", " : "") << now.x << " x " << now.y;
                        kept = kept && w != nullptr && page.x > 0 && now == firstTime && scaling() == percent && atPercent (now, percent, {});
                        if (k == 4 && w != nullptr)
                        {
                            draw (*w, fitted.getWidth() * 11 / 10);
                            past = w->getBounds();
                            pastPage = contentOf (*w);
                            pastPercent = scaling();
                            kept = kept && page.x > 0 && nearest (pastPage, pastPercent);
                        }
                        closeChannelSettings();
                        Xm190Kit::settle (20);
                    }
                    if (auto* w = open())
                        pastAgain = w->getBounds();
                    closeChannelSettings();
                    Xm190Kit::settle (20);
                });
                if (auto* w = open())
                {
                    big = w->getBounds();
                    bigPage = contentOf (*w);
                    const auto border = w->getContentComponentBorder();
                    room = roomOf (*w) - juce::Point<int> (border.getLeftAndRight(), border.getTopAndBottom()); // (the real screen may be small too)
                }
                closeChannelSettings();
                const auto row = juce::String (name) + ": fitted " + text (fitted) + ", drawn smaller " + text (smaller) + ", drawn slowly to " + ends + ", then larger " + text (larger) + ", Scaling " + juce::String (percent) + " %, opened five times " + five + ", drawn past the edge " + text (past)
                                 + ", Scaling " + juce::String (pastPercent) + " %, opened again " + text (pastAgain) + ", on the whole screen " + text (big) + ", the page " + juce::String (page.x) + " x " + juce::String (page.y);
                seen.add (row);
                if (fitted.isEmpty() || larger.getWidth() <= smaller.getWidth() || ends.isEmpty() || ! slowly || ! kept || std::abs (past.getWidth() - fitted.getWidth() * 11 / 10) > 3 || ! alike (pastAgain, fitted) || big.isEmpty() || ! atPercent (bigPage, pastPercent, room))
                    bad.add (row);
            }
            log << "     " << seen.joinIntoString ("\n     ") << "\n";
            check ("made larger by hand on a small screen: the size stays, also closed and opened again", bad.isEmpty() && seen.size() == 4, bad.joinIntoString ("; "));
        }

        // 4a2. a project in which the edge was drawn on Linux: the drawn size there, the Scaling's elsewhere; drawn again where the
        // system says so (resizeEnd), that one counts from then on, on Linux too. And a project of 0.1.35.1, which kept the window's
        // size alone: on Linux its size where it has the page's proportion, the page's own where it has not (another instrument's,
        // or a tiling window manager's)
        {
            juce::StringArray bad;
            AudioEngine engine (false);
            const auto uid = ++fresh;
            engine.setSong (songOf (channelOf (InstrumentKind::kick), 0, uid));
            engine.dispatchPendingMessages();
            const auto key = windowplaces::channelKey (uid, 0);
            const auto widthNow = [&] (const std::function<void (juce::DocumentWindow&)>& then) {
                openChannelSettings (engine, 0);
                Xm190Kit::settle (120);
                auto* w = shown();
                const auto width = w != nullptr ? w->getWidth() : 0;
                if (w != nullptr && then != nullptr)
                    then (*w);
                closeChannelSettings();
                Xm190Kit::settle (20);
                return width;
            };
           #if JUCE_LINUX
            constexpr auto onLinux = true;
           #else
            constexpr auto onLinux = false;
           #endif
            const juce::String owner (genpresets::engineName (InstrumentKind::kick));
            juce::Point<int> page;
            const auto own = widthNow ([&] (juce::DocumentWindow& w) {
                page = { w.getWidth(), w.getHeight() };
            });
            const auto place = [&] (int width, int height) { return "[\"" + key + "\", 60, 60, " + juce::String (width) + ", " + juce::String (height) + ", false]"; };
            const auto load = [] (const juce::String& entries) { windowplaces::fromVar (juce::JSON::parse ("[" + entries + "]")); };
            const auto expect = [&] (const juce::String& what, int got, int wanted) {
                log << "     " << what << ": " << got << " wide for " << wanted << "\n";
                if (got <= 0 || std::abs (got - wanted) > juce::jmax (3, wanted / 100))
                    bad.add (what + ": " + juce::String (got) + " wide for " + juce::String (wanted));
            };
            const auto larger = own * 13 / 10, tall = page.y * 13 / 10;
            load (place (larger, tall) + ", [\"" + key + "\", \"drawn\", " + juce::JSON::toString (juce::var (owner)) + ", " + juce::String (larger / (double) juce::jmax (1, own), 6) + "]");
            const auto first = widthNow ([&] (juce::DocumentWindow& w) {
                w.getConstrainer()->resizeStart();
                w.getConstrainer()->setBoundsForComponent (&w, w.getBounds().withWidth (own * 23 / 20), false, false, false, true);
                w.getConstrainer()->resizeEnd();
                Xm190Kit::settle (30);
            });
            expect ("a scale drawn on Linux", first, onLinux ? larger : own);
            expect ("then drawn with resizeEnd, opened again", widthNow (nullptr), own * 23 / 20);
            const auto saved = juce::JSON::toString (windowplaces::toVar());
            load ({});
            windowplaces::fromVar (juce::JSON::parse (saved));
            expect ("the same, saved and loaded", widthNow (nullptr), own * 23 / 20);
            engine.setSong (songOf (channelOf (InstrumentKind::kick), 0, uid));
            engine.dispatchPendingMessages();
            load (place (larger, tall));
            expect ("a place of 0.1.35.1 in the page's proportion", widthNow (nullptr), onLinux ? larger : own);
            // (0.1.35.1 wrote every window's size, also those nobody drew: at the size its Scaling gives it is no drawn one, and
            // another Scaling still reaches the window)
            load (place (own, page.y));
            auto chosen = false;
            expect ("a place of 0.1.35.1 at the Scaling's own size", widthNow ([&] (juce::DocumentWindow& w) {
                chosen = windowplaces::all()[key].scale == 0.0 && setChannelWindowScaling (w, 130);
                Xm190Kit::settle (30);
            }), own);
            expect ("then Scaling 130 %, opened again", widthNow (nullptr), own * 13 / 10);
            if (! chosen)
                bad.add ("a place of 0.1.35.1 at the Scaling's own size counts as drawn, or the Scaling was not set");
            engine.setSong (songOf (channelOf (InstrumentKind::kick), 0, uid));
            engine.dispatchPendingMessages();
            load (place (larger, tall + 60));
            expect ("a place of 0.1.35.1 in another proportion", widthNow (nullptr), own);
            load (place (larger, tall) + ", [\"" + key + "\", \"drawn\", " + juce::JSON::toString (juce::var (owner)) + ", 0]");
            expect ("a place of this version that nobody drew", widthNow (nullptr), own);
            check ("a size drawn on Linux stays there, one drawn later with resizeEnd replaces it, and of 0.1.35.1's sizes only a drawn one stays", bad.isEmpty() && owner.isNotEmpty(), bad.joinIntoString ("; "));
        }

       #if JUCE_LINUX
        // 4b. Linux: an edge drawn there comes as a size from the window manager alone, nobody calls resizeEnd (JUCE does it on Windows
        // and macOS only; the rows above call it by hand and could not show that a drawn size was lost when the window was closed)
        {
            juce::StringArray bad;
            const auto row = [&] (const juce::String& what, bool ok, const juce::String& detail) {
                log << "     " << (ok ? "" : "WRONG ") << what << ": " << detail << "\n";
                if (! ok)
                    bad.add (what + ": " + detail);
            };
            const auto scaleOf = [] (juce::DocumentWindow* w) { // (what the page is drawn at)
                auto* content = w != nullptr ? w->getContentComponent() : nullptr;
                auto* page = content != nullptr ? content->getChildComponent (0) : nullptr;
                return page == nullptr || page->getWidth() <= 0 ? 0.0 : page->getTransform().getScaleFactor() + 0.0;
            };
            const auto same = [] (double a, double b) { return a > 0.0 && std::abs (a - b) <= 0.006; };
            const auto num = [] (double v) { return juce::String (v, 3); };
            for (const auto& [kind, name] : kinds)
            {
                const auto uid = ++fresh;
                AudioEngine engine (false);
                engine.setSong (songOf (channelOf (kind), 80, uid));
                engine.dispatchPendingMessages();
                const auto open = [&] (int ms) {
                    openChannelSettings (engine, 0);
                    Xm190Kit::settle (ms);
                    return shown();
                };
                const auto shut = [] {
                    closeChannelSettings();
                    Xm190Kit::settle (20);
                };
                auto* w = open (1400);
                if (w == nullptr)
                {
                    bad.add (juce::String (name) + ": no window");
                    continue;
                }
                const auto first = scaleOf (w);
                // a title bar's height more (devilspie2 in Cinnamon, issue #582) is no drawn edge, however often it is opened
                const auto height = w->getHeight();
                juce::String heights;
                auto grows = false;
                for (int k = 0; k < 3 && w != nullptr; ++k)
                {
                    w->setSize (w->getWidth(), w->getHeight() + 37);
                    Xm190Kit::settle (40);
                    shut();
                    w = open (k < 2 ? 1400 : 300);
                    heights << (w != nullptr ? w->getHeight() : 0) << " ";
                    grows = grows || w == nullptr || std::abs (w->getHeight() - height) > 2;
                }
                row (juce::String (name) + ", a title bar taller three times", ! grows, "height " + juce::String (height) + ", then " + heights);
                // a size that comes with the opening is the window manager's
                if (w != nullptr)
                    w->setSize (w->getWidth() * 7 / 10, w->getHeight() * 7 / 10);
                Xm190Kit::settle (1500);
                if (w != nullptr)
                    w->setTopLeftPosition (w->getX() + 5, w->getY() + 5);
                Xm190Kit::settle (30);
                shut();
                w = open (1400);
                row (juce::String (name) + ", smaller while it opened", same (scaleOf (w), first), num (scaleOf (w)) + " for " + num (first));
                if (w == nullptr)
                    continue;
                // drawn: closed and opened, on every tab, saved and loaded; the project's Scaling stays
                const auto space = roomOf (*w);
                const auto larger = w->getWidth() * 13 / 10 <= space.x && w->getHeight() * 13 / 10 <= space.y; // (else smaller: it has to fit when it opens again)
                w->setSize (w->getWidth() * (larger ? 13 : 7) / 10, w->getHeight() * (larger ? 13 : 7) / 10);
                Xm190Kit::settle (40);
                const auto drawn = scaleOf (w);
                juce::String tabs;
                auto tabsStay = larger ? drawn > first * 1.2 : drawn < first * 0.8;
                for (int tab = 0, n = channelWindowTabs (*w); tab <= n && n > 0; ++tab)
                {
                    (void) showChannelWindowTab (*w, tab % n);
                    Xm190Kit::settle (20);
                    tabs << num (scaleOf (w)) << " ";
                    const auto room = roomOf (*w); // (a tab too large for the screen at that scale is fitted)
                    tabsStay = tabsStay && (same (scaleOf (w), drawn) || w->getWidth() >= room.x - 3 || w->getHeight() >= room.y - 3);
                }
                row (juce::String (name) + ", drawn, each tab", tabsStay, num (drawn) + "; " + tabs);
                shut();
                w = open (300);
                row (juce::String (name) + ", drawn, opened again", same (scaleOf (w), drawn) && ! same (drawn, first), num (scaleOf (w)) + " for " + num (drawn) + ", before it " + num (first));
                shut();
                const auto saved = juce::JSON::toString (windowplaces::toVar());
                windowplaces::fromVar (juce::var());
                w = open (300);
                const auto without = scaleOf (w);
                shut();
                windowplaces::fromVar (juce::JSON::parse (saved));
                w = open (300);
                row (juce::String (name) + ", drawn, saved and loaded", same (scaleOf (w), drawn) && same (without, first), num (scaleOf (w)) + " for " + num (drawn) + "; without its place " + num (without));
                shut();
                row (juce::String (name) + ", the project's Scaling", engine.getSong().channels[0].editorScale == 80, juce::String (engine.getSong().channels[0].editorScale));
                // another instrument on that channel: its own size
                {
                    const auto other = kind == InstrumentKind::boobass ? InstrumentKind::kick : InstrumentKind::boobass;
                    AudioEngine second (false);
                    second.setSong (songOf (channelOf (other), 80, uid));
                    second.dispatchPendingMessages();
                    openChannelSettings (second, 0);
                    Xm190Kit::settle (200);
                    const auto its = scaleOf (shown());
                    shut();
                    row (juce::String (name) + ", then another instrument on the channel", same (its, first), num (its) + " for " + num (first));
                }
            }
            // fitted to a small screen, moved about, never drawn: the fit isn't kept as drawn
            {
                AudioEngine engine (false);
                const auto uid = ++fresh;
                engine.setSong (songOf (channelOf (InstrumentKind::sytrus), 0, uid));
                engine.dispatchPendingMessages();
                withArea ({ 0, 0, 640, 400 }, [&] {
                    openChannelSettings (engine, 0);
                    Xm190Kit::settle (1400);
                    if (auto* w = shown())
                        w->setBounds (w->getX() + 3, w->getY() + 3, w->getWidth(), w->getHeight() + 37); // (and a title bar taller)
                    Xm190Kit::settle (40);
                    closeChannelSettings();
                });
                const auto& place = windowplaces::all()[windowplaces::channelKey (uid, 0)];
                row ("Sytrus fitted to 640 x 400, moved, a title bar taller", place.scale <= 0.0 && ! place.bounds.isEmpty(), "kept scale " + num (place.scale));
            }
            // LYNX's own zoom changed while a window is open: the same pixels are another size, which nobody drew
            {
                AudioEngine engine (false);
                const auto uid = ++fresh;
                engine.setSong (songOf (channelOf (InstrumentKind::kick), 0, uid));
                engine.dispatchPendingMessages();
                auto& desktop = juce::Desktop::getInstance();
                const auto zoomBefore = desktop.getGlobalScaleFactor();
                openChannelSettings (engine, 0);
                Xm190Kit::settle (1400);
                juce::String sizes;
                const auto note = [&] {
                    if (auto* w = shown())
                        sizes << w->getWidth() << " x " << w->getHeight() << " ";
                };
                note();
                desktop.setGlobalScaleFactor (zoomBefore * 1.5f);
                Xm190Kit::settle (100);
                note();
                Xm190Kit::settle (2500);
                if (auto* w = shown())
                    w->setTopLeftPosition (w->getX() + 5, w->getY() + 5);
                Xm190Kit::settle (40);
                note();
                closeChannelSettings();
                const auto keptScale = windowplaces::all()[windowplaces::channelKey (uid, 0)].scale;
                // and an edge drawn slowly long after it, a pixel or two at a time, is the user's all the same
                openChannelSettings (engine, 0);
                Xm190Kit::settle (1400);
                desktop.setGlobalScaleFactor (zoomBefore);
                Xm190Kit::settle (2500);
                auto before = 0.0, slow = 0.0, reopened = 0.0;
                if (auto* w = shown())
                {
                    before = scaleOf (w);
                    const auto start = w->getBounds();
                    for (int k = 1; k <= 45; ++k)
                    {
                        w->setSize (start.getWidth() + 2 * k, juce::roundToInt (start.getHeight() * (start.getWidth() + 2 * k) / (double) start.getWidth()));
                        Xm190Kit::settle (30);
                    }
                    slow = scaleOf (w);
                }
                closeChannelSettings();
                Xm190Kit::settle (20);
                openChannelSettings (engine, 0);
                Xm190Kit::settle (300);
                reopened = scaleOf (shown());
                closeChannelSettings();
                Xm190Kit::settle (100);
                row ("Kick, drawn slowly after the zoom changed", slow > before * 1.1 && same (reopened, slow), "from " + num (before) + " to " + num (slow) + ", opened again " + num (reopened));
                row ("Kick, LYNX's zoom half as large again", keptScale == 0.0, "kept scale " + num (keptScale) + "; " + sizes);
            }
            check ("Linux: an edge drawn without resizeEnd stays, closed and opened, on each tab, saved and loaded; what nobody drew isn't kept", bad.isEmpty(), bad.joinIntoString ("; "));
        }
       #endif

        // 4c. two screens: a window that was fitted to the small one stays there, also where its full size would lie mostly on the other
        if (screensBefore.isEmpty() || screensBefore[0].totalArea.getWidth() < 1920 || screensBefore[0].totalArea.getHeight() < 720)
            log << "     NOT RUN: two screens (the real one is too small to be split into two)\n";
        else
        {
            const auto before = screens;
            auto left = screens[0], right = screens[0];
            left.totalArea = left.userArea = { 0, 0, 640, 480 };
            right.totalArea = right.userArea = { 640, 0, 1280, 720 };
            right.topLeftPhysical = { juce::roundToInt (640.0 * left.scale), 0 };
            right.isMain = false;
            screens.clear();
            screens.add (left);
            screens.add (right);
            AudioEngine engine (false);
            const auto uid = ++fresh;
            engine.setSong (songOf (channelOf (InstrumentKind::sytrus), 0, uid));
            engine.dispatchPendingMessages();
            const auto key = windowplaces::channelKey (uid, 0);
            juce::StringArray seen;
            const auto openedAt = [&] (juce::Point<int> corner) {
                windowplaces::fromVar (juce::JSON::parse ("[[\"" + key + "\", " + juce::String (corner.x) + ", " + juce::String (corner.y) + ", 600, 270, false]]"));
                openChannelSettings (engine, 0);
                Xm190Kit::settle (60);
                auto* w = shown();
                const auto r = w != nullptr ? w->getBounds() : juce::Rectangle<int>();
                closeChannelSettings();
                Xm190Kit::settle (10);
                seen.add ("kept at " + corner.toString() + ": " + text (r));
                return r;
            };
            const auto full = openedAt ({ 700, 60 });      // on the large screen: its full size
            const auto byFullSize = juce::Desktop::getInstance().getDisplays().getDisplayForRect (full.withPosition (120, 60));
            const auto onRight = byFullSize != nullptr && byFullSize->totalArea.getX() == 640;
            const auto small = openedAt ({ 120, 60 });     // on the small one
            check ("two screens: a window fitted to the small one stays there", onRight && full.getX() >= 640 && small.getRight() <= 640 && small.getWidth() < full.getWidth(), seen.joinIntoString ("; ") + (onRight ? "" : "; the full size did not lie on the other screen: nothing proven"));
            screens = before;
        }

        // 5. (with a folder) every instrument's tabs in a window of its own: a page that grows past the screen on a tab change
        if (folder != juce::File())
        {
            AudioEngine lister (false);
            juce::StringArray before, after;
            int seen = 0, pictures = 0;
            for (const auto& e : generators::entries (lister))
            {
                if (e.kind == InstrumentKind::plugin || e.kind == InstrumentKind::patcher)
                    continue;
                const auto channel = e.make();
                if (! channel || ! hasChannelSettings (channel->instrument))
                    continue;
                ++seen;
                std::vector<int> grown; // (tab changes that made the window too large before; `tabs`: back to the first)
                for (const auto on : { false, true })
                {
                    setKeepsProportionForTest (on);
                    AudioEngine engine (false);
                    engine.setSong (songOf (*channel, 0, ++fresh));
                    engine.dispatchPendingMessages();
                    openChannelSettings (engine, 0);
                    Xm190Kit::settle (30);
                    auto* w = shown();
                    const auto tabs = w != nullptr ? juce::jmax (1, channelWindowTabs (*w)) : 0;
                    if (tabs == 0 && on)
                        after.add (juce::String (e.label) + ": no window");
                    for (int tab = 0; tab <= tabs && w != nullptr; ++tab) // (and the first one again)
                    {
                        (void) showChannelWindowTab (*w, tab % tabs);
                        Xm190Kit::settle (10);
                        auto f = fault (w);
                        // as large as its page, or as the screen allows: never smaller than it has to be
                        const auto page = dynamic_cast<KeepsProportion&> (*w).proportionPage();
                        const auto room = roomOf (*w);
                        const auto factor = juce::jmin (1.0, room.x / (double) juce::jmax (1, page.width), room.y / (double) juce::jmax (1, page.height));
                        if (on && f.isEmpty() && (w->getWidth() < page.width * factor - 3.0 || w->getHeight() < page.height * factor - 3.0))
                            f = text (w->getBounds()) + ", smaller than it has to be: page " + juce::String (page.width) + " x " + juce::String (page.height) + ", room " + room.toString();
                        const auto picture = "tab-" + juce::String (e.label).replaceCharacters (" /", "--") + "-" + juce::String (tab % tabs);
                        if (on && std::find (grown.begin(), grown.end(), tab) != grown.end())
                        {
                            snap (w, picture + "-after");
                            ++pictures;
                        }
                        if (f.isEmpty())
                            continue;
                        (on ? after : before).add (juce::String (e.label) + " tab " + juce::String (tab % tabs) + ": " + f);
                        if (! on && tab > 0 && pictures < 6)
                        {
                            grown.push_back (tab);
                            snap (w, picture + "-before");
                        }
                    }
                    closeChannelSettings();
                }
            }
            log << "     tabs before: " << (before.isEmpty() ? juce::String ("all right on this screen") : before.joinIntoString ("; ")) << "\n";
            check (juce::String (seen) + " instruments, every tab: inside the screen, nothing empty beside the page, no smaller than it has to be", after.isEmpty() && seen > 40, after.joinIntoString ("; "));
        }

        if (taskbar > 0)
            check ("the taskbar was there until the end", ! screens.isEmpty() && std::all_of (screens.begin(), screens.end(), [taskbar] (const auto& d) { return d.userArea.getBottom() <= d.totalArea.getBottom() - taskbar; }), barsSeen());
        screens = screensBefore;
        setKeepsProportionForTest (true);
        closeChannelSettings();
        windowplaces::all() = placesBefore;
        setEditorDock (dockBefore);
        setEditorsDetached (detachedBefore);
        ui::motion::enabled() = motionBefore;
        return result;
#endif
    }
