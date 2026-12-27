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
        const auto hints = [&kit] (const juce::String& what, juce::Component& window, bool fixed) {
            const auto seen = windowhints::seenForTest (window);
            kit.check (what + ": WM_TRANSIENT_FOR the main window (#499)", seen.transientForMain);
            kit.check (what + ": _NET_WM_WINDOW_TYPE_DIALOG (#499)", seen.dialogType);
            kit.check (what + ": WM_NORMAL_HINTS carry its size limits (#499)", seen.sizeHintsMatch, seen.detail);
            // (with the frame the window manager adds; near the largest int that sum was negative, and Muffin and Mutter held
            // the window at a height of 1 px at 200 %)
            kit.check (what + ": no size it tells is above X11's largest, 32767 (#581)", seen.largest > 0 && seen.largest <= 32767, seen.detail + ", with the frame " + juce::String (seen.largest));
            kit.check (what + (fixed ? ": a fixed size (min = max, #499)" : ": not a fixed size (it can be resized)"), seen.fixedSize == fixed, seen.detail);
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
        const auto comesBack = [&] (const juce::String& what, const juce::String& key, const std::function<void()>& openIt) {
            juce::DocumentWindow* window = nullptr;
            const auto show = [&] {
                const auto before = onDesktop();
                openIt();
                window = newWindow (before);
                const auto put = window != nullptr ? window->getPosition() : juce::Point<int>();
                Xm190Kit::settle (700);
                if (window != nullptr)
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
            close();
            windowplaces::all()[key].bounds = { area.getRight() - 40, area.getBottom() - 12, 300, 200 };
            juce::Point<int> first;
            for (int i = 1; i <= 2; ++i)
            {
                if (! show())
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
                    kit.check (tag + ": mapped where it stays (#487)", seen.front().bounds == seen.front().last || ! windowhints::frameAnnouncedForTest(),
                               "mapped " + rect (seen.front().bounds) + ", then " + rect (seen.front().last) + "; the client now " + rect (final));
                if (round == 0)
                {
                    hints ("Delay window", *window, false);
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
                hints ("channel window", *channel, false);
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
                juce::String error ("not found in " + path), name;
                std::shared_ptr<juce::AudioPluginInstance> real;
                for (const auto& type : host.getKnownPlugins().getTypes())
                    if (real == nullptr && juce::File (type.fileOrIdentifier).getFileName() == juce::File (path).getFileName())
                    {
                        real = std::shared_ptr<juce::AudioPluginInstance> (createRightInstance (host.getFormats(), type, 48000.0, 512, error).release());
                        name = type.name;
                    }
                kit.check ("hosted plugin: it loaded", real != nullptr, error);
                if (real != nullptr)
                    comesBack ("hosted plugin's window", windowplaces::slotKey (1, 4), [&] { PluginWindows::open (real, *real, name, inSlot (4)); });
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
                    hints ("plugin window", *window, true);
                    const auto* content = window->getContentComponent();
                    kit.check ("plugin window: the editor's own size (#499)", content != nullptr && content->getWidth() >= 360 && content->getHeight() >= 220,
                               content != nullptr ? rect (content->getBounds()) : juce::String ("no content"));
                    const auto seen = mapsOf (maps, *window);
                    kit.check ("plugin window: mapped once, where it stays (#487)",
                               seen.size() == 1 && (seen.front().bounds == seen.front().last || ! windowhints::frameAnnouncedForTest()),
                               juce::String ((int) seen.size()) + " maps" + (seen.empty() ? juce::String() : ", " + rect (seen.front().bounds) + " then " + rect (seen.front().last)));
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
            hints ("dialog", dialog, true);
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
                hints ("tool window", *window, false);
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
