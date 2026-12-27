    // Round 190xm, part "win" (see Round190xmCheck.inc): secondary windows on Linux / X11 and closing a plugin's editor.
    // #495: a plugin window closes in two steps (the editor while its window and its plugin are alive, then the empty
    // window, then the plugin's keep-alive). #487: a built-in effect's window (Delay) opened and closed again is mapped
    // once, where it ends up (no map at the top-left, no move after it), and comes back where it was, every time. #499:
    // those windows, a plugin window and a dialog say WM_TRANSIENT_FOR the main window, the dialog window type and their
    // size limits (a fixed size for the ones that can't be resized); a scrolled tool window made wider than its content
    // gives the room to the content (the Chord progression tool's empty bar). The X server is asked directly (a second
    // connection sees the maps). A stand-in main window owns the windows; everything opened is closed again.
    // Included in the app class of Main.cpp.
    struct Xm190WinProbe final : juce::AudioPluginInstance
    {
        Xm190WinProbe() : AudioPluginInstance (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}
        std::function<void()> onEditorGone;
        const juce::String getName() const override { return "LYNX window check"; }
        void fillInPluginDescription (juce::PluginDescription& d) const override
        {
            d.name = getName();
            d.pluginFormatName = "LYNX check";
            d.fileOrIdentifier = "lynx-window-check";
        }
        void prepareToPlay (double, int) override {}
        void releaseResources() override {}
        void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { b.clear(); }
        double getTailLengthSeconds() const override { return 0.0; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        juce::AudioProcessorEditor* createEditor() override { return new Editor (*this); }
        bool hasEditor() const override { return true; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock&) override {}
        void setStateInformation (const void*, int) override {}

        struct Editor final : juce::AudioProcessorEditor
        {
            explicit Editor (Xm190WinProbe& p) : juce::AudioProcessorEditor (p), probe (p) { setSize (360, 220); }
            ~Editor() override
            {
                if (probe.onEditorGone)
                    probe.onEditorGone();
            }
            void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::darkslategrey); }
            Xm190WinProbe& probe;
        };
    };

    void round190xmWin (Xm190Kit& kit)
    {
        using namespace lynx;
#if JUCE_LINUX || JUCE_BSD
        const auto physical = [] (juce::Rectangle<int> r) { return juce::Desktop::getInstance().getDisplays().logicalToPhysical (r); };
        const auto rect = [] (juce::Rectangle<int> r) { return r.toString(); };
        const auto onDesktop = [] {
            std::vector<juce::Component*> list;
            for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
                list.push_back (juce::Desktop::getInstance().getComponent (i));
            return list;
        };
        const auto newWindow = [] (const std::vector<juce::Component*>& before) -> juce::DocumentWindow* {
            for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
                if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::Desktop::getInstance().getComponent (i)))
                    if (std::find (before.begin(), before.end(), w) == before.end())
                        return w;
            return nullptr;
        };
        // the maps of `window`'s native window among the spy's
        const auto mapsOf = [] (const std::vector<windowhints::MapSeen>& maps, juce::Component& window) {
            std::vector<windowhints::MapSeen> out;
            if (auto* peer = window.getPeer())
                for (const auto& m : maps)
                    if (m.window == peer->getNativeHandle())
                        out.push_back (m);
            return out;
        };
        // the drawn frame's corner is where the window was mapped (Muffin's own window is larger than what it draws: an invisible
        // border to drag at, so the frame's own bounds say nothing there)
        // The first window of all may be put right once, by just what the frame drawn differs from the one announced (less than
        // that title bar), within 800 ms; every later one has to be mapped where it stays
        const auto cornerStays = [&physical] (const windowhints::MapSeen& m, juce::Component& window, bool first) {
            const auto corner = windowhints::frameCornerForTest();
            const auto* peer = window.getPeer();
            if (m.bounds == m.last || ! windowhints::frameAnnouncedForTest())
                return true;
            if (! corner || peer == nullptr)
                return false;
            const auto moved = physical (peer->getBounds()).getPosition() - *corner - m.bounds.getPosition();
            const auto right = windowhints::putRightForTest();
            return moved.isOrigin() || (first && right && moved == right->by && std::abs (moved.y) < corner->y && right->ms <= 800);
        };
        // (`offered`: the window manager is told that the user may resize it. Not so for a window that keeps its page's
        // proportions: a window manager doesn't know them)
        const auto hints = [&kit] (const juce::String& what, juce::Component& window, bool fixed, bool offered) {
            const auto seen = windowhints::seenForTest (window);
            kit.check (what + ": WM_TRANSIENT_FOR the main window (#499)", seen.transientForMain);
            kit.check (what + ": _NET_WM_WINDOW_TYPE_DIALOG (#499)", seen.dialogType);
            kit.check (what + ": WM_NORMAL_HINTS carry its size limits (#499)", seen.sizeHintsMatch, seen.detail);
            // (with the frame the window manager adds; near the largest int that sum was negative, and Muffin and Mutter held
            // the window at a height of 1 px at 200 %)
            kit.check (what + ": no size it tells is above X11's largest, 32767 (#581)", seen.largest > 0 && seen.largest <= 32767, seen.detail + ", with the frame " + juce::String (seen.largest));
            kit.check (what + (fixed ? ": a fixed size (min = max, #499)" : ": not a fixed size (it can be resized)"), seen.fixedSize == fixed, seen.detail);
            kit.check (what + (offered ? ": the window manager may resize it (Xfce, openbox)" : ": the window manager isn't told to resize it"), (seen.mayResize == 1) == offered,
                       "told " + juce::String (seen.mayResize));
        };

        // the stand-in main window (the windows are transient for it)
        auto* mainBefore = mainWindowComponent();
        juce::DocumentWindow standIn ("LYNX (window check)", juce::Colours::black, 0, true);
        standIn.setBounds (40, 40, 1000, 700);
        standIn.setVisible (true);
        setMainWindowForOwnership (&standIn);
        Xm190Kit::settle (150);
        const auto placesBefore = windowplaces::all();

        // #487: a window moved by the user comes back there, however often it is closed and opened; one that 0.1.35.1 let sink
        // off the screen comes back on it, and stays
        // (a window manager may keep a window above its panel: a sunk one has to be on the screen, not at the pixel asked for)
        // #582: a window at rest for more than 3 s, without and with its title bar. JUCE has thrown its picture away by then: the
        // next paint leaves it where it is, and a size LYNX gives it (another page, a zoom, a plugin's own wish) arrives
        const auto rests = [&] (const juce::String& what, juce::Component& window) {
            Xm190Kit::settle (700);
            const auto sized = [&] (int more) {
                window.setSize (more != 0 ? window.getWidth() + more : window.getWidth(), window.getHeight() + more);
                Xm190Kit::settle (900);
                return window.getBounds();
            };
            const auto usual = window.getBounds();
            const auto large = sized (30); // (what comes of the wish while nothing rests: the measure for the ones below)
            kit.check (what + ": a new size arrives (#582)", large.getWidth() > usual.getWidth() || large.getHeight() > usual.getHeight(), rect (large) + ", was " + rect (usual));
            for (const auto shown : { false, true })
            {
                const auto tag = what + ", title bar " + (shown ? "given back" : "taken away") + ", ";
                windowhints::setTitleBarForTest (window, shown);
                Xm190Kit::settle (600);
                window.setSize (usual.getWidth(), usual.getHeight());
                Xm190Kit::settle (900);
                const auto at = window.getScreenPosition();
                auto made = windowhints::picturesMadeForTest (window);
                Xm190Kit::settle (3700);
                window.repaint();
                Xm190Kit::settle (700);
                kit.check (tag + "painted after a rest: it stays (#582)", window.getScreenPosition() == at && window.getWidth() == usual.getWidth() && window.getHeight() == usual.getHeight(),
                           rect (window.getScreenBounds()) + ", was at " + at.toString() + " with " + rect (usual));
                Xm190Kit::settle (3700);
                window.setSize (usual.getWidth() + 30, usual.getHeight() + 30);
                Xm190Kit::settle (900);
                kit.check (tag + "a new size after a rest: it arrives, the corner stays (#582)",
                           window.getScreenPosition() == at && window.getWidth() == large.getWidth() && window.getHeight() == large.getHeight(),
                           rect (window.getScreenBounds()) + ", was at " + at.toString() + ", wanted " + rect (large));
                made = windowhints::picturesMadeForTest (window) - made;
                kit.check (tag + "it did rest: its picture was made anew (#582)", made >= 1, juce::String (made) + " times");
                window.setSize (usual.getWidth(), usual.getHeight());
                Xm190Kit::settle (400);
            }
        };
        const auto comesBack = [&] (const juce::String& what, const juce::String& key, const std::function<void()>& openIt) {
            juce::DocumentWindow* window = nullptr;
            juce::Rectangle<int> size; // (as it is opened: at 200 % Dragonfly asks for half of it for a moment, once its editor is there)
            const auto show = [&] (bool exact = true) {
                const auto before = onDesktop();
                openIt();
                window = newWindow (before);
                const auto put = window != nullptr ? window->getPosition() : juce::Point<int>();
                if (window != nullptr && size.isEmpty())
                    size = window->getBounds();
                Xm190Kit::settle (700);
                if (window != nullptr && exact)
                    kit.check (what + ": stays where LYNX put it (#487)", window->getPosition() == put,
                               window->getPosition().toString() + ", put at " + put.toString() + "; " + windowhints::frameNoteForTest());
                return window != nullptr;
            };
            const auto close = [&] {
                window->closeButtonPressed();
                Xm190Kit::settle (200);
            };
            if (! show())
                return kit.check (what + ": it opened", false);
            window->setTopLeftPosition (330, 260);
            Xm190Kit::settle (200);
            const auto kept = window->getPosition();
            for (int i = 1; i <= 4; ++i)
            {
                close();
                if (! show())
                    return kit.check (what + ": it opened again", false);
                kit.check (what + ", reopened " + juce::String (i) + ": back where it was (#487)", window->getPosition() == kept,
                           window->getPosition().toString() + " vs " + kept.toString());
            }
            const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
            // a closed window is handed back without its frame, a title bar higher; that is no place anybody chose
            if (windowhints::frameNoteForTest() != "no frame seen") // (without a window manager nobody does that)
            {
                // (LYNX's own last request: no longer open, and less than a second old)
                for (const auto wait : { 1100, 0 })
                {
                    window->setVisible (true);
                    Xm190Kit::settle (700);
                    window->setTopLeftPosition (kept.translated (20, 0));
                    window->setTopLeftPosition (kept);
                    if (wait > 0)
                        Xm190Kit::settle (wait);
                    window->setVisible (false);
                    Xm190Kit::settle (wait);
                    windowhints::moveNativeForTest (*window, -37);
                    Xm190Kit::settle (200);
                    const auto now = windowplaces::all()[key].bounds.getPosition();
                    kit.check (what + ", hidden " + (wait > 0 ? "" : "at once ") + "and moved by the window manager: the place kept stays (#487)", now == kept, now.toString() + " vs " + kept.toString());
                }
            }
            close();
            windowplaces::all()[key].bounds = size.withPosition (area.getRight() - 40, area.getBottom() - 12);
            juce::Point<int> first;
            for (int i = 1; i <= 2; ++i)
            {
                if (! show (false))
                    return kit.check (what + ": it opened from a sunk place", false);
                const auto at = window->getPosition();
                if (i == 1)
                    first = at;
                kit.check (what + ", a sunk place, opening " + juce::String (i) + ": its title bar can be reached (#487)",
                           at.y > area.getY() && at.y < area.getBottom() - 60 && at.x < area.getRight() - 100 && at.x >= area.getX() && at == first,
                           at.toString() + " in " + rect (area));
                close();
            }
            windowplaces::all().erase (key);
        };

        // --- #487 / #499: the Delay's window, opened and closed again
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.mixer.resize (2);
            song.mixer[0].name = "Master";
            song.mixer[1].name = "Insert 1";
            song.mixer[1].effects.assign (1, makeEffectSlot (EffectKind::delay));
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            windowplaces::all().erase (windowplaces::slotKey (1, 0));
            const juce::Point<int> movedTo (310, 230);
            juce::Rectangle<int> kept;
            for (int round = 0; round < 4; ++round)
            {
                const auto before = onDesktop();
                const auto spying = windowhints::startMapSpyForTest();
                NativeEffectWindows::open (engine, 1, 0);
                const auto* opened = round == 0 ? newWindow (before) : nullptr;
                const auto firstPut = opened != nullptr ? opened->getScreenPosition() : juce::Point<int>(); // (before any event of the X server's)
                Xm190Kit::settle (250);
                auto* window = newWindow (before);
                const auto maps = spying ? windowhints::stopMapSpyForTest() : std::vector<windowhints::MapSeen>();
                const auto tag = "Delay window, opening " + juce::String (round + 1);
                if (round == 0 && window != nullptr)
                {
                    // (the stand-in main window has no title bar of the window manager's: where that one announces no frame, this
                    // window is put right once it is on the screen, and that place is the one kept)
                    Xm190Kit::settle (1500);
                    const auto saved = windowplaces::all()[windowplaces::slotKey (1, 0)].bounds.getPosition();
                    kit.check (tag + ": ends where LYNX put it (#487)", window->getScreenPosition() == firstPut,
                               window->getScreenPosition().toString() + ", put at " + firstPut.toString() + "; " + windowhints::frameNoteForTest());
                    kit.check (tag + ": the place kept is that one (#487)", saved == firstPut, saved.toString() + ", put at " + firstPut.toString());
                }
                kit.check (tag + ": it opened", window != nullptr && window->isShowing());
                if (window == nullptr)
                    break;
                auto* peer = window->getPeer();
                const auto final = peer != nullptr ? physical (peer->getBounds()) : juce::Rectangle<int>();
                const auto seen = mapsOf (maps, *window);
                kit.check (tag + ": the map spy ran", spying);
                kit.check (tag + ": mapped once (#487: no early map at the top-left)", seen.size() == 1, juce::String ((int) seen.size()) + " maps");
                if (! seen.empty())
                    // (a window manager that doesn't say its frame shows that frame at the corner before it has the window's size:
                    // nothing of LYNX's; tests/round/193b-i487.sh looks at the screen for it)
                    kit.check (tag + ": mapped where it stays (#487)", cornerStays (seen.front(), *window, round == 0),
                               "mapped " + rect (seen.front().bounds) + ", then " + rect (seen.front().last) + "; the client now " + rect (final) + "; " + windowhints::frameNoteForTest());
                if (round == 0)
                {
                    hints ("Delay window", *window, false, true);
                    window->setResizable (false, false); // (shown: the hint follows, both ways)
                    const auto off = windowhints::seenForTest (*window).mayResize;
                    window->setResizable (true, false);
                    const auto on = windowhints::seenForTest (*window).mayResize;
                    kit.check ("Delay window: what the window manager is told follows setResizable", off == 0 && on == 1, juce::String (off) + ", " + juce::String (on));
                    window->setTopLeftPosition (movedTo); // (the user moves it: the place is kept)
                    Xm190Kit::settle (120);
                    kept = window->getScreenBounds();
                }
                else
                    kit.check (tag + ": back where it was (#487: no drift)", window->getScreenBounds() == kept,
                               rect (window->getScreenBounds()) + " vs " + rect (kept));
                window->closeButtonPressed();
                Xm190Kit::settle (150);
                kit.check (tag + ": closed", newWindow (before) == nullptr);
            }
            NativeEffectWindows::closeAll();
            Xm190Kit::settle (60);

            // an effect window that is scaled as a whole
            {
                const auto shown = onDesktop();
                engine.editSong ([] (Song& s) { s.mixer[1].effects.push_back (makeEffectSlot (EffectKind::apexLimiter)); });
                engine.dispatchPendingMessages();
                ProEditorWindows::open (engine, 1, 1);
                Xm190Kit::settle (250);
                auto* limiter = newWindow (shown);
                kit.check ("Apex Limiter window: it opened", limiter != nullptr && limiter->isShowing());
                if (limiter != nullptr)
                    hints ("Apex Limiter window", *limiter, false, false);
                ProEditorWindows::closeAll();
                Xm190Kit::settle (60);
            }

            // #581: a channel's window has no maximum of its own; at 200 % Muffin and Mutter held it at a height of 1 px
            const auto before = onDesktop();
            openChannelSettings (engine, 0);
            const auto* own = newWindow (before);
            const auto asked = own != nullptr ? own->getBounds() : juce::Rectangle<int>();
            Xm190Kit::settle (600);
            auto* channel = newWindow (before);
            kit.check ("channel window: it opened", channel != nullptr && channel->isShowing());
            if (channel != nullptr)
            {
                hints ("channel window", *channel, false, false);
                kit.check ("channel window: the size it asked for (#581)", channel->getWidth() == asked.getWidth() && channel->getHeight() == asked.getHeight() && asked.getHeight() > 100,
                           rect (channel->getBounds()) + ", asked " + rect (asked));
                // #582: its title bar taken away from outside (a Cinnamon extension), then given back: a new size of LYNX's own
                // (what a click on Plugin, Envelope or Misc makes) leaves its top left corner where it is
                channel->setTopLeftPosition (300, 320);
                Xm190Kit::settle (1300);
                for (const auto shown : { false, true })
                {
                    windowhints::setTitleBarForTest (*channel, shown);
                    Xm190Kit::settle (500);
                    const auto at = channel->getScreenPosition();
                    const auto size = channel->getBounds();
                    for (int i = 0; i < 10; ++i)
                    {
                        channel->setSize (size.getWidth() + (i % 2 == 0 ? 30 : 0), size.getHeight() + (i % 2 == 0 ? 20 : 0));
                        Xm190Kit::settle (80);
                    }
                    kit.check (juce::String ("channel window, title bar ") + (shown ? "given back" : "taken away") + ": ten new sizes leave it where it is (#582)",
                               channel->getScreenPosition() == at && channel->getBounds() == size,
                               rect (channel->getScreenBounds()) + ", was at " + at.toString() + " with " + rect (size));
                }
                rests ("channel window", *channel);
                channel->closeButtonPressed();
                Xm190Kit::settle (150);
            }
            comesBack ("Delay window", windowplaces::slotKey (1, 0), [&] { NativeEffectWindows::open (engine, 1, 0); });
            comesBack ("channel window", windowplaces::channelKey (engine.getSong().channels[0].uid, 0), [&] { openChannelSettings (engine, 0); });
            auto standInPlugin = std::make_shared<Xm190WinProbe>();
            const auto inSlot = [&engine] (int slot) {
                PluginWindows::WrapperContext c;
                c.engine = &engine;
                c.track = 1;
                c.slot = slot;
                return c;
            };
            comesBack ("plugin window", windowplaces::slotKey (1, 3), [&] { PluginWindows::open (standInPlugin, *standInPlugin, "LYNX window check", inSlot (3)); });
            // LYNX_CHECK_PLUGIN=<a VST3>: a real one's window too (tests/round/193b-i487.sh)
            if (const auto path = juce::SystemStats::getEnvironmentVariable ("LYNX_CHECK_PLUGIN", {}); path.isNotEmpty())
            {
                auto& host = engine.getPluginHost();
                host.addPluginFile (juce::File (path));
                juce::String error ("not found in " + path), separateError, name;
                std::shared_ptr<juce::AudioPluginInstance> real, apart; // (in LYNX's process, in one of its own)
                for (const auto& type : host.getKnownPlugins().getTypes())
                    if (real == nullptr && juce::File (type.fileOrIdentifier).getFileName() == juce::File (path).getFileName())
                    {
                        real = std::shared_ptr<juce::AudioPluginInstance> (createRightInstance (host.getFormats(), type, 48000.0, 512, error).release());
                        apart = std::shared_ptr<juce::AudioPluginInstance> (createSandboxedPlugin (type, 48000.0, 512, {}, separateError).release());
                        name = type.name;
                    }
                kit.check ("hosted plugin: it loaded", real != nullptr, error);
                if (real != nullptr)
                    comesBack ("hosted plugin's window", windowplaces::slotKey (1, 4), [&] { PluginWindows::open (real, *real, name, inSlot (4)); });
                kit.check ("hosted plugin: it loaded in a process of its own", apart != nullptr, separateError);
                for (const auto& [plugin, slot] : { std::pair (real, 5), std::pair (apart, 6) })
                    if (plugin != nullptr)
                    {
                        PluginWindows::closeAll();
                        Xm190Kit::settle (300);
                        const auto before = onDesktop();
                        PluginWindows::open (plugin, *plugin, name, inSlot (slot));
                        Xm190Kit::settle (3000); // (its editor comes from the other process)
                        const auto what = juce::String ("hosted plugin's window, ") + (slot == 6 ? "a process of its own" : "LYNX's process");
                        if (auto* window = newWindow (before))
                            rests (what, *window);
                        else
                            kit.check (what + ": it opened", false);
                    }
                PluginWindows::closeAll();
                Xm190Kit::settle (200);
            }
            PluginWindows::closeAll();
        }

        // --- #495 / #499: a plugin window (a stand-in plugin, a fixed-size editor)
        {
            auto probe = std::make_shared<Xm190WinProbe>();
            juce::Component::SafePointer<juce::Component> host;
            struct Gone
            {
                bool seen = false, hostAlive = false, hostVisible = false;
                long keepers = 0;
            } gone;
            probe->onEditorGone = [&] {
                gone.seen = true;
                gone.hostAlive = host != nullptr;
                gone.hostVisible = host != nullptr && host->isVisible();
                gone.keepers = probe.use_count();
            };
            for (int round = 0; round < 2; ++round)
            {
                const auto tag = juce::String (round == 0 ? "plugin window, closed by its close button" : "plugin window, closed by LYNX");
                const auto before = onDesktop();
                const auto spying = windowhints::startMapSpyForTest();
                PluginWindows::open (probe, *probe, "LYNX window check");
                Xm190Kit::settle (250);
                auto* window = newWindow (before);
                const auto maps = spying ? windowhints::stopMapSpyForTest() : std::vector<windowhints::MapSeen>();
                kit.check (tag + ": it opened", window != nullptr && PluginWindows::isOpen (*probe));
                if (window == nullptr)
                    break;
                host = window;
                if (round == 0)
                {
                    hints ("plugin window", *window, true, false);
                    const auto* content = window->getContentComponent();
                    kit.check ("plugin window: the editor's own size (#499)", content != nullptr && content->getWidth() >= 360 && content->getHeight() >= 220,
                               content != nullptr ? rect (content->getBounds()) : juce::String ("no content"));
                    const auto seen = mapsOf (maps, *window);
                    kit.check ("plugin window: mapped once, where it stays (#487)",
                               seen.size() == 1 && cornerStays (seen.front(), *window, false),
                               juce::String ((int) seen.size()) + " maps" + (seen.empty() ? juce::String() : ", " + rect (seen.front().bounds) + " then " + rect (seen.front().last)
                                                                                                   + "; the client now " + (window->getPeer() != nullptr ? rect (physical (window->getPeer()->getBounds())) : juce::String ("-"))
                                                                                                   + "; " + windowhints::frameNoteForTest()));
                }
                gone = {};
                const auto keepersOpen = probe.use_count();
                if (round == 0)
                    window->closeButtonPressed(); // (closes after this callback: the window on a later turn)
                else
                    PluginWindows::close (*probe);
                Xm190Kit::settle (200);
                kit.check (tag + ": the editor went (#495)", gone.seen);
                kit.check (tag + ": while its window was still there, hidden (#495)", gone.hostAlive && ! gone.hostVisible);
                kit.check (tag + ": while the window kept the plugin alive (#495)", gone.keepers >= keepersOpen, juce::String (gone.keepers) + " vs " + juce::String (keepersOpen));
                kit.check (tag + ": then the window went", host == nullptr && ! PluginWindows::isOpen (*probe));
                kit.check (tag + ": and let the plugin go", probe.use_count() == 1, juce::String ((long) probe.use_count()));
            }
            probe->onEditorGone = nullptr;
            PluginWindows::closeAll();
        }

        // --- #499: a dialog (fixed size), shown once at its place
        {
            const auto spying = windowhints::startMapSpyForTest();
            ui::dialog::Dialog dialog ("Window check", 380);
            dialog.setSentence (juce::String ("A dialog of the window check."));
            dialog.addDialogButton ("OK", 1, true);
            dialog.layout();
            dialog.centreAroundComponent (&standIn, dialog.getWidth(), dialog.getHeight());
            dialog.enterModalState (true, nullptr, false);
            Xm190Kit::settle (200);
            const auto maps = spying ? windowhints::stopMapSpyForTest() : std::vector<windowhints::MapSeen>();
            kit.check ("dialog: shown", dialog.isShowing());
            hints ("dialog", dialog, true, false);
            const auto seen = mapsOf (maps, dialog);
            kit.check ("dialog: mapped once, where it stays (#487)",
                       seen.size() == 1 && seen.front().bounds == seen.front().last,
                       juce::String ((int) seen.size()) + " maps" + (seen.empty() ? juce::String() : ", " + rect (seen.front().bounds) + " then " + rect (seen.front().last)));
            dialog.exitModalState (0);
            dialog.setVisible (false);
            Xm190Kit::settle (60);
        }

        // --- #499: a scrolled tool window made wider and taller than its content gives the room to the content
        {
            struct Tall final : juce::Component
            {
                void paint (juce::Graphics& g) override
                {
                    g.fillAll (juce::Colours::darkslategrey);
                    g.setColour (juce::Colours::orange);
                    g.drawRect (getLocalBounds(), 3);
                }
            };
            auto tall = std::make_unique<Tall>();
            tall->setSize (600, 4000); // (taller than any screen: it scrolls)
            juce::Component::SafePointer<juce::Component> content (tall.get());
            auto* window = openToolWindow (std::move (tall), "Window check", "xm190win", true);
            Xm190Kit::settle (200);
            kit.check ("tool window: opened, its content scrolls", window != nullptr && content != nullptr && content->getParentComponent() != window->getContentComponent());
            if (window != nullptr && content != nullptr)
            {
                hints ("tool window", *window, false, true);
                const auto start = window->getBounds();
                window->setSize (start.getWidth() + 400, start.getHeight());
                Xm190Kit::settle (120);
                auto* viewport = content->findParentComponentOfClass<juce::Viewport>();
                const auto room = viewport != nullptr ? viewport->getMaximumVisibleWidth() : -1;
                kit.check ("tool window wider: the content takes the width (#499, no empty bar)", content->getWidth() == room && room > 600,
                           juce::String (content->getWidth()) + " of " + juce::String (room));
                kit.snap (*window, {}, "tool-wider");
                window->setSize (start.getWidth(), start.getHeight());
                Xm190Kit::settle (120);
                kit.check ("tool window back: the content at its own size again", content->getWidth() == 600 && content->getHeight() == 4000,
                           rect (content->getBounds()));
                closeToolWindowOf (*content);
                Xm190Kit::settle (120);
            }
        }

        windowplaces::all() = placesBefore;
        setMainWindowForOwnership (mainBefore);
        standIn.setVisible (false);
        Xm190Kit::settle (60);
#else
        juce::ignoreUnused (kit);
#endif
    }
