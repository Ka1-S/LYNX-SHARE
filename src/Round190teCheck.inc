    // Round 190te (0.1.33): #356 effects told the song position of their own audio (LYNX extra, core/LatencyTransport.h),
    // queue item 58 (a file dropped into LYNX on Linux finishes the XDND drag as accepted: JUCE fix 190te), queue item 82
    // (the Playlist's Time markers › Delete, as FL's). Included in the app class of Main.cpp; --round190tetest <report>
    // and --selftest "round190te".
    juce::String round190teCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // ---- #356: the extra's two switches, their defaults and its engine path ---------------------------------------
        {
            check ("356 off by default in the Pattern layout, on in Clip-launch and Simple",
                   ! extras::defaultOn ("plugins.latencyTransport") && extras::defaultOn ("plugins.latencyTransportOther"));
            SettingsHooks hooks;
            hooks.getGeneral = [] { return GeneralOptions {}; };
            AudioEngine offline (false);
            const auto patternBefore = latencytransport::patternOn.load(), otherBefore = latencytransport::otherOn.load();
            workflowextras::setExtra ("plugins.latencyTransport", true);
            workflowextras::setExtra ("plugins.latencyTransportOther", false);
            check ("356 the page's switches reach the engine's flags",
                   latencytransport::patternOn.load() && ! latencytransport::otherOn.load() && lynxExtraOn (offline, hooks, "plugins.latencyTransport")
                       && ! lynxExtraOn (offline, hooks, "plugins.latencyTransportOther"));
            latencytransport::patternOn = patternBefore;
            latencytransport::otherOn = otherBefore;
            juce::String engineLog;
            const auto engine = latencyTransportSelfTest (engineLog);
            log << engineLog;
            check ("356 LYNX's play head and the JSFX host (in LYNX's process and in a process of its own)", engine == "OK", engine);
        }

        // ---- item 82: the Playlist's Time markers › Delete -----------------------------------------------------------
        {
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            PlaylistComponent playlist (offline);
            playlist.setSize (1200, 600);
            const auto timeMarkersItem = [&] (const juce::String& text) { // (Time markers' own item, not a marker's)
                const auto menu = playlist.rulerMenu (300, 4);
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    if (it.getItem().text == tr ("Time markers") && it.getItem().subMenu != nullptr)
                        for (juce::PopupMenu::MenuItemIterator sub (*it.getItem().subMenu); sub.next();)
                            if (sub.getItem().text == text && sub.getItem().action != nullptr)
                                return std::optional<bool> (sub.getItem().isEnabled);
                return std::optional<bool>();
            };
            const auto state = [] (std::optional<bool> v) { return v.has_value() ? juce::String (*v ? "enabled" : "greyed") : juce::String ("missing"); };
            const auto none = timeMarkersItem (tr ("Delete")), noLoop = timeMarkersItem (tr ("Change to marker loop"));
            check ("82 with no marker and no time selection, Time markers > Delete and Change to marker loop are enabled, as in FL 2026's Playlist",
                   none.has_value() && *none && noLoop.has_value() && *noLoop, state (none) + ", " + state (noLoop));
            const auto markersBefore = offline.getSong().markers().size();
            juce::PopupMenu menu = playlist.rulerMenu (300, 4);
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if ((it.getItem().text == tr ("Delete") || it.getItem().text == tr ("Change to marker loop")) && it.getItem().action != nullptr)
                    it.getItem().action();
            offline.dispatchPendingMessages();
            check ("82 ... and then they change nothing", offline.getSong().markers().size() == markersBefore && ! offline.getSong().hasLoop());
            offline.editSong ([] (Song& s) { s.addMarker ({ 4 * (std::int64_t) ppq, "Verse" }); });
            offline.dispatchPendingMessages();
            const auto one = timeMarkersItem (tr ("Delete"));
            check ("82 ... Delete with a marker", one.has_value() && *one);
        }

#if JUCE_LINUX
        // ---- item 58: a file dropped into LYNX finishes the drag as accepted, action copy (JUCE fix 190te) --------------
        //      GTK-, Qt- and XWayland-style sources (ui/XdndTestSourceX11, round 190sk / 190sq) drag a file onto a JUCE
        //      component that takes files, then onto one that refuses them
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr && std::getenv ("LYNX_SKIP_XDND190TE") == nullptr)
        {
            const auto settle = [] (int ms) {
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                while (juce::Time::getMillisecondCounter() < end)
                {
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    juce::Thread::sleep (2);
                }
            };
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190te-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
            const auto wav = root.getChildFile ("drop/loop 58.wav");
            wav.getParentDirectory().createDirectory();
            wav.replaceWithText ("RIFF");
            const auto uri = juce::URL (wav).toString (false).toStdString();

            struct Target final : juce::Component, juce::FileDragAndDropTarget
            {
                explicit Target (bool t) : takes (t) {}
                const bool takes;
                int drops = 0;
                juce::StringArray files;
                bool isInterestedInFileDrag (const juce::StringArray&) override { return takes; }
                void filesDropped (const juce::StringArray& f, int, int) override
                {
                    ++drops;
                    files = f;
                }
                void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (takes ? 0xff303038 : 0xff383030)); }
            };
            struct Host final : juce::Component
            {
                Target taking { true }, refusing { false };
                Host()
                {
                    addAndMakeVisible (taking);
                    addAndMakeVisible (refusing);
                }
                void resized() override
                {
                    taking.setBounds (0, 0, getWidth() / 2, getHeight());
                    refusing.setBounds (getWidth() / 2, 0, getWidth() / 2, getHeight());
                }
            } host;
            host.setSize (800, 300);
            juce::DocumentWindow window ("round190te item 58", juce::Colours::black, 0);
            window.setUsingNativeTitleBar (true);
            window.setContentNonOwned (&host, true);
            window.setTopLeftPosition (80, 80);
            window.setVisible (true);
            settle (400);
            auto* peer = window.getPeer();
            const auto handle = peer != nullptr ? (unsigned long) (juce::pointer_sized_uint) peer->getNativeHandle() : 0ul;
            const auto physical = [] (juce::Point<int> g) { return juce::Desktop::getInstance().getDisplays().logicalToPhysical (g); };
            // the XdndActionCopy atom (atoms are the server's: any connection gives the same number)
            unsigned long copyAtom = 0;
            if (auto* x11 = dlopen ("libX11.so.6", RTLD_NOW))
            {
                auto open = (void* (*) (const char*)) dlsym (x11, "XOpenDisplay");
                auto close = (int (*) (void*)) dlsym (x11, "XCloseDisplay");
                auto intern = (unsigned long (*) (void*, const char*, int)) dlsym (x11, "XInternAtom");
                if (auto* d = open != nullptr && close != nullptr && intern != nullptr ? open (nullptr) : nullptr)
                {
                    copyAtom = intern (d, "XdndActionCopy", 0);
                    close (d);
                }
            }
            check ("58 the test window and the XdndActionCopy atom", handle != 0 && copyAtom != 0);

            const auto path = [&] (juce::Component& over) {
                std::vector<xdndtest::Step> steps;
                const auto a = physical (over.localPointToGlobal (juce::Point<int> (20, 20)));
                const auto b = physical (over.localPointToGlobal (over.getLocalBounds().getCentre()));
                for (int i = 0; i <= 12; ++i)
                    steps.push_back ({ a.x + (b.x - a.x) * i / 12, a.y + (b.y - a.y) * i / 12, i == 0 || i == 12 ? 300 : 16 });
                return steps;
            };
            const auto runDrag = [&] (const std::vector<xdndtest::Step>& steps, xdndtest::Style style) {
                std::atomic<bool> done { false };
                xdndtest::PathResult r;
                std::thread source ([&] {
                    r = xdndtest::runPath (handle, steps, uri, style, style == xdndtest::Style::gtk || style == xdndtest::Style::qt ? 0 : 20, true);
                    done = true;
                });
                const auto end = juce::Time::getMillisecondCounter() + 20000u;
                while (! done.load() && juce::Time::getMillisecondCounter() < end)
                    settle (4);
                source.join();
                settle (200);
                return r;
            };
            const auto describe = [] (const xdndtest::PathResult& r) {
                return "statuses " + juce::String (r.statusesFromTarget) + " (accepted " + juce::String (r.acceptedFromTarget) + "), finished "
                       + juce::String (r.finishedFromTarget) + ": flags " + juce::String (r.finishedFlags) + ", action " + juce::String ((juce::int64) r.finishedAction)
                       + (r.error.empty() ? juce::String() : ", " + juce::String (r.error));
            };
            if (handle != 0 && copyAtom != 0)
                for (const auto& [name, style] : { std::pair { "GTK file manager", xdndtest::Style::gtk }, std::pair { "Qt file manager", xdndtest::Style::qt },
                                                   std::pair { "Wayland file manager (XWayland)", xdndtest::Style::xwayland } })
                {
                    host.taking.drops = host.refusing.drops = 0;
                    auto r = runDrag (path (host.taking), style);
                    check (juce::String ("58 ") + name + ": a drop LYNX takes finishes as accepted, action copy",
                           r.ran && host.taking.drops == 1 && host.taking.files.size() == 1 && host.taking.files[0].endsWith ("loop 58.wav")
                               && r.finishedFromTarget == 1 && (r.finishedFlags & 1) == 1 && (unsigned long) r.finishedAction == copyAtom,
                           describe (r));
                    r = runDrag (path (host.refusing), style);
                    check (juce::String ("58 ") + name + ": a drop nobody takes finishes as not accepted, no action",
                           r.ran && host.refusing.drops == 0 && host.taking.drops == 1 && r.finishedFromTarget == 1 && (r.finishedFlags & 1) == 0
                               && r.finishedAction == 0,
                           describe (r));
                }
            window.setVisible (false);
            window.clearContentComponent();
            settle (100);
            root.deleteRecursively();
        }
        else
            log << "info 58 skipped: no display\n";
#endif
        return result;
    }
