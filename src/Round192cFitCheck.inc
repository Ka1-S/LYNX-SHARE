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

        // 4. an effect with a kept size that was cut on one side; a freely sizable one keeps the size it had
        {
            AudioEngine engine (false);
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels.emplace_back();
            song.patterns.emplace_back();
            song.mixer[1].effects.assign (2, makeEffectSlot (EffectKind::apexLimiter));
            song.mixer[1].effects[1] = makeEffectSlot (EffectKind::reverb);
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            juce::String said[2];
            for (const auto on : { false, true })
            {
                setKeepsProportionForTest (on);
                windowplaces::fromVar (juce::JSON::parse ("[[\"fx:1:0\", 40, 60, 760, 380, false], [\"fx:1:1\", 40, 60, 700, 520, false]]"));
                ProEditorWindows::open (engine, 1, 0);
                Xm190Kit::settle (60);
                auto* w = shown();
                said[on ? 1 : 0] = fault (w);
                log << "     Apex Limiter kept at 760 x 380" << (on ? ", now: " : ", before: ") << (w != nullptr ? text (w->getBounds()) + ", empty " + strip (*w).toString() : juce::String ("no window")) << "\n";
                snap (w, juce::String ("kept-Apex-Limiter") + (on ? "-after" : "-before"));
                ProEditorWindows::close (1, 0);
                Xm190Kit::settle (20);
            }
           #if JUCE_WINDOWS
            check ("an effect's kept size cut on one side: on Windows the height always followed the page", said[0].isEmpty(), said[0]);
           #else
            check ("an effect's kept size cut on one side: red without the repair", said[0].contains ("empty"), said[0]);
           #endif
            check ("an effect's kept size cut on one side: the page's proportion again", said[1].isEmpty(), said[1]);
            windowplaces::fromVar (juce::JSON::parse ("[[\"fx:1:1\", 40, 60, 700, 520, false]]"));
            NativeEffectWindows::open (engine, 1, 1);
            Xm190Kit::settle (60);
            auto* w = shown();
            check ("a freely sizable effect opens at the size it was left", w != nullptr && w->getWidth() == 700 && w->getHeight() == 520, w != nullptr ? text (w->getBounds()) : juce::String ("no window"));
            NativeEffectWindows::closeAll();
            Xm190Kit::settle (20);
        }

        // 4a. each built-in effect in a slot where a flat window was open before: its page drawn at the kept width, never smaller than without
        // the repair (fitted into the flat window's height, Aether went from 844 x 631 to 537 x 401)
        {
            juce::StringArray bad, sizes;
            int seen = 0;
            for (const auto* kinds : { &plugui::flLayoutKinds(), &plugui::ownLayoutKinds() })
                for (const auto kind : *kinds)
                {
                    const auto own = ProEditorWindows::handles (kind);
                    AudioEngine engine (false);
                    Song song;
                    song.mixer = Song::defaultMixer (2);
                    song.channels.emplace_back();
                    song.patterns.emplace_back();
                    song.mixer[1].effects.assign (1, makeEffectSlot (kind));
                    engine.setSong (std::move (song));
                    engine.dispatchPendingMessages();
                    double drawn[2] {};
                    juce::Point<int> size[2], room;
                    for (const auto on : { false, true })
                    {
                        setKeepsProportionForTest (on);
                        windowplaces::fromVar (juce::JSON::parse ("[[\"fx:1:0\", 40, 60, 844, 401, false]]"));
                        if (own)
                            ProEditorWindows::open (engine, 1, 0);
                        else
                            NativeEffectWindows::open (engine, 1, 0);
                        Xm190Kit::settle (20);
                        if (auto* w = shown(); w != nullptr && dynamic_cast<KeepsProportion*> (w) != nullptr)
                        {
                            const auto page = dynamic_cast<KeepsProportion&> (*w).proportionPage();
                            const auto border = w->getContentComponentBorder();
                            size[on ? 1 : 0] = { w->getWidth(), w->getHeight() };
                            drawn[on ? 1 : 0] = juce::jmin ((w->getWidth() - border.getLeftAndRight()) / (double) page.width, (w->getHeight() - border.getTopAndBottom() - page.fixedHeight) / (double) page.height);
                            room = roomOf (*w);
                        }
                        ProEditorWindows::closeAll();
                        NativeEffectWindows::closeAll();
                        Xm190Kit::settle (5);
                    }
                    ++seen;
                    const juce::String name (effectInfo (kind).name);
                    const auto fitted = size[0].x <= room.x && size[0].y <= room.y;
                    sizes.add (name + " " + size[0].toString() + " -> " + size[1].toString() + (fitted ? "" : " (was larger than " + room.toString() + ")"));
                    if (drawn[1] <= 0.0 || (fitted && drawn[1] < drawn[0] - 0.005) || size[1].x > room.x || size[1].y > room.y)
                        bad.add (sizes[sizes.size() - 1] + ", its page at " + juce::String (100.0 * drawn[0], 1) + " % -> " + juce::String (100.0 * drawn[1], 1) + " %");
                }
            setKeepsProportionForTest (true);
            windowplaces::fromVar (juce::var());
            log << "     after a window of 844 x 401: " << sizes.joinIntoString ("; ") << "\n";
            check (juce::String (seen) + " effects after a flat window: no page drawn smaller than before", bad.isEmpty() && seen > 30, bad.joinIntoString ("; "));
        }

        // 4b. the effect of one slot changed again and again, windows of fixed and of free proportion in turn: the size that was
        // asked for is kept, never the one a window was fitted to (fitted sizes that were fitted again went down to 8 x 4)
        const auto withArea = [&screens] (juce::Rectangle<int> area, const std::function<void()>& run) {
            const auto before = screens;
            for (auto& d : screens)
                d.userArea = area.getIntersection (d.totalArea);
            run();
            screens = before;
        };
        for (const auto drawn : { false, true })
        {
            const EffectKind chain[] { EffectKind::apexLimiter, EffectKind::compressor, EffectKind::ember, EffectKind::pocketTremolo, EffectKind::reverb, EffectKind::aether,
                                       EffectKind::fruityDelay3, EffectKind::pocketEq, EffectKind::hushDeEsser, EffectKind::delay };
            windowplaces::all().erase (windowplaces::slotKey (1, 0));
            // opens the slot's effect, runs `then` on its window, closes it
            const auto with = [&] (EffectKind kind, const std::function<void (juce::DocumentWindow&)>& then) {
                AudioEngine engine (false);
                Song song;
                song.mixer = Song::defaultMixer (2);
                song.channels.emplace_back();
                song.patterns.emplace_back();
                song.mixer[1].effects.assign (1, makeEffectSlot (kind));
                engine.setSong (std::move (song));
                engine.dispatchPendingMessages();
                if (ProEditorWindows::handles (kind))
                    ProEditorWindows::open (engine, 1, 0);
                else
                    NativeEffectWindows::open (engine, 1, 0);
                Xm190Kit::settle (40);
                if (auto* w = shown())
                    then (*w);
                ProEditorWindows::closeAll();
                NativeEffectWindows::closeAll();
                Xm190Kit::settle (10);
            };
            const juce::String which (drawn ? "a size drawn by the user" : "the page's size");
            juce::Rectangle<int> first;
            with (chain[0], [&] (juce::DocumentWindow& w) {
                if (drawn)
                {
                    w.getConstrainer()->resizeStart();
                    w.getConstrainer()->setBoundsForComponent (&w, w.getBounds().withWidth (w.getWidth() * 5 / 6), false, false, false, true);
                    w.getConstrainer()->resizeEnd();
                    Xm190Kit::settle (30);
                }
                first = w.getBounds();
            });
            std::map<EffectKind, juce::Point<int>> sizes;
            juce::StringArray bad, seen;
            int changes = 0;
            for (int k = 1; k <= 20; ++k)
                with (chain[k % (int) std::size (chain)], [&] (juce::DocumentWindow& w) {
                    ++changes;
                    const auto kind = chain[k % (int) std::size (chain)];
                    const juce::Point<int> size (w.getWidth(), w.getHeight());
                    const juce::String name (effectInfo (kind).name);
                    seen.add (name + " " + juce::String (size.x) + " x " + juce::String (size.y));
                    const auto room = roomOf (w);
                    const auto page = dynamic_cast<KeepsProportion&> (w).proportionPage();
                    const auto small = page.least > 0.0 ? juce::Point<int> ((int) (page.width * page.least), (int) (page.height * page.least))
                                                        : juce::Point<int> (w.getConstrainer()->getMinimumWidth(), w.getConstrainer()->getMinimumHeight());
                    if (size.x < juce::jmin (small.x, room.x) - 2 && size.y < juce::jmin (small.y, room.y) - 2)
                        bad.add (name + " " + size.toString() + " is below its smallest, " + small.toString());
                    if (page.always)
                        if (const auto f = fault (&w); f.isNotEmpty())
                            bad.add (name + ": " + f);
                    if (const auto known = sizes.find (kind); known != sizes.end() && known->second != size)
                        bad.add (name + ": " + known->second.toString() + " the first time, now " + size.toString());
                    sizes[kind] = size;
                    if (k % (int) std::size (chain) == 0 && (size.x != first.getWidth() || size.y != first.getHeight()))
                        bad.add (name + " had " + text (first) + ", now " + text (w.getBounds()));
                });
            log << "     " << which << ", first " << text (first) << ": " << seen.joinIntoString (", ") << "\n";
            check ("the effect of a slot changed 20 times (" + which + "): the first one has its size again, none is below its smallest", bad.isEmpty() && changes == 20, bad.joinIntoString ("; "));

            // a size the window has for a moment while it is open (Linux reports sizes late) is nobody's wish: two effects later the slot has
            // the size it had
            with (EffectKind::aether, [&] (juce::DocumentWindow& w) {
                const auto given = w.getBounds();
                w.setBounds (given.withHeight (given.getHeight() - 40));
                w.setBounds (given);
                Xm190Kit::settle (30);
            });
            juce::Point<int> after;
            with (chain[0], [] (juce::DocumentWindow&) {});
            with (chain[1], [&] (juce::DocumentWindow& w) { after = { w.getWidth(), w.getHeight() }; });
            check ("a size for a moment only (" + which + "): the slot keeps the one it had", after == sizes[chain[1]], sizes[chain[1]].toString() + ", now " + after.toString());

            // a small screen in between
            juce::Rectangle<int> small, back;
            withArea ({ 0, 0, 640, 400 }, [&] { with (chain[0], [&] (juce::DocumentWindow& w) { small = w.getBounds(); }); });
            with (chain[0], [&] (juce::DocumentWindow& w) { back = w.getBounds(); });
            check ("a small screen in between (" + which + "): the old size again", small.getWidth() < first.getWidth() && small.getHeight() < first.getHeight() && back.getWidth() == first.getWidth() && back.getHeight() == first.getHeight(),
                   text (first) + ", " + text (small) + ", " + text (back));
            // ... with the window open all the time
            with (chain[0], [&] (juce::DocumentWindow& w) {
                withArea ({ 0, 0, 640, 400 }, [&] { fitWindowOnScreen (w); Xm190Kit::settle (30); small = w.getBounds(); });
                fitWindowOnScreen (w);
                Xm190Kit::settle (30);
                back = w.getBounds();
            });
            check ("... open all the time", small.getWidth() < first.getWidth() && small.getHeight() < first.getHeight() && back.getWidth() == first.getWidth() && back.getHeight() == first.getHeight(),
                   text (first) + ", " + text (small) + ", " + text (back));
        }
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

        // 4c. (with a folder) every built-in effect with a page of its own: in a slot that never had one, and in one that kept the size
        // of the effect before it there (525 x 341, the EQ's in the window gate)
        if (folder != juce::File())
        {
            juce::StringArray bad, sizes;
            int seen = 0;
            juce::Point<int> largest;
            for (const auto* kinds : { &plugui::flLayoutKinds(), &plugui::ownLayoutKinds() })
                for (const auto kind : *kinds)
                {
                    AudioEngine engine (false);
                    Song song;
                    song.mixer = Song::defaultMixer (2);
                    song.channels.emplace_back();
                    song.patterns.emplace_back();
                    song.mixer[1].effects.assign (1, makeEffectSlot (kind));
                    engine.setSong (std::move (song));
                    engine.dispatchPendingMessages();
                    const juce::String name (effectInfo (kind).name);
                    const auto own = ProEditorWindows::handles (kind);
                    juce::String row = name;
                    for (const auto kept : { false, true })
                    {
                        windowplaces::fromVar (kept ? juce::JSON::parse ("[[\"fx:1:0\", 40, 60, 525, 341, false]]") : juce::var());
                        if (own)
                            ProEditorWindows::open (engine, 1, 0);
                        else
                            NativeEffectWindows::open (engine, 1, 0);
                        Xm190Kit::settle (20);
                        if (auto* w = shown())
                        {
                            ++seen;
                            largest = { juce::jmax (largest.x, w->getWidth()), juce::jmax (largest.y, w->getHeight()) };
                            row << (kept ? ", kept 525 x 341: " : ": ") << w->getWidth() << " x " << w->getHeight();
                            const auto room = roomOf (*w);
                            const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (w->getBounds());
                            const auto outer = frameOf (*w).addedTo (w->getBounds());
                            if (w->getWidth() > room.x || w->getHeight() > room.y || display == nullptr || outer.getBottom() > display->userArea.getBottom() || outer.getRight() > display->userArea.getRight())
                                bad.add (name + (kept ? " (kept size) " : " ") + text (w->getBounds()) + ", room " + room.toString());
                            else if (own)
                                if (const auto f = fault (w); f.isNotEmpty())
                                    bad.add (name + (kept ? " (kept size) " : " ") + f);
                        }
                        else
                            row << ": no window";
                        ProEditorWindows::closeAll();
                        NativeEffectWindows::closeAll();
                        Xm190Kit::settle (5);
                    }
                    if (own)
                        sizes.add (row);
                }
            windowplaces::fromVar (juce::var());
            for (const auto& row : sizes)
                log << "     " << row << "\n";
            check (juce::String (seen) + " openings of the built-in effects: inside the screen, nothing empty beside a page of fixed proportion", bad.isEmpty() && seen > 100,
                   "largest " + largest.toString() + (bad.isEmpty() ? juce::String() : "; " + bad.joinIntoString ("; ")));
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
                        const auto f = fault (w);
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
            check (juce::String (seen) + " instruments, every tab: inside the screen, nothing empty beside the page", after.isEmpty() && seen > 40, after.joinIntoString ("; "));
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
