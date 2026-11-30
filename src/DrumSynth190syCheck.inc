    // Round 190sy (queue 0.1.33 items 2 and 38, Discord 10.net "Some things, some thoughts"): LYNX's Kick, Snare, Clap and
    // Hat have an editor (the channel window's plugin page, core/LynxDrums.h + PluginLayoutDrums.inc), and a Drum Rack /
    // Instrument Rack / Patcher window docks in the workspace like every plugin window instead of floating above LYNX.
    // Included in the app class of Main.cpp; --drumsynth190sytest <report>, --selftest "drumsynth190sy" and
    // --drumsynth190syshot <prefix> (the four pages at 100 % and 150 %).
    //  1. every parameter of the four drums survives a save and a load of the project (and a project without them, as
    //     every project before this round, loads with none: the old sound);
    //  2. each drum opens its editor: the channel window has the page with one knob per parameter, named as the parameter
    //     (the right-click menu's automation and link target), and the hit pad; the page paints;
    //  3. (desktop: Linux, Windows on CI or with LYNX_MENUSWEEP=1) a Drum Rack channel's window opened the Channel rack's
    //     way (PatcherWindows::openChannel) is docked in the main window's workspace when docking is on.
    static juce::Component* drum190syFind (juce::Component& c, const juce::String& name)
    {
        if (c.getName() == name)
            return &c;
        for (auto* child : c.getChildren())
            if (auto* found = drum190syFind (*child, name))
                return found;
        return nullptr;
    }

    juce::String drumSynth190syCheck (juce::String& log, const juce::String& shotPrefix = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const InstrumentKind kinds[] = { InstrumentKind::kick, InstrumentKind::snare, InstrumentKind::clap, InstrumentKind::hat };

        // 1. save / load
        {
            auto song = Song::makeDefault();
            song.channels.clear();
            for (const auto kind : kinds)
            {
                ChannelDef c;
                c.instrument = kind;
                c.name = lynxdrums::drumName (kind);
                for (const auto& p : lynxdrums::params (kind)) // (a value of its own for each: 37 % of the range, whole for counts)
                    modelparams::setRawValue (c, p.index, p.low + 0.37f * (p.high - p.low));
                song.channels.push_back (c);
            }
            ChannelDef old; // a Kick as every project before this round has it
            old.instrument = InstrumentKind::kick;
            old.name = "Old kick";
            song.channels.push_back (old);
            const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-drum190sy-" + juce::String (juce::Random::getSystemRandom().nextInt64()) + ".lynx");
            juce::String error;
            const auto saved = ProjectFile::save (song, file, error);
            check ("the project with the four drums saves", saved, error);
            const auto back = saved ? ProjectFile::load (file, error) : std::nullopt;
            file.deleteFile();
            check ("and loads", back.has_value() && back->channels.size() == song.channels.size(), error);
            if (back && back->channels.size() == song.channels.size())
            {
                int same = 0, total = 0;
                for (std::size_t i = 0; i < 4; ++i)
                    for (const auto& p : lynxdrums::params (kinds[i]))
                    {
                        ++total;
                        const auto a = modelparams::rawValue (song.channels[i], p.index), b = modelparams::rawValue (back->channels[i], p.index);
                        if (a && b && std::abs (*a - *b) <= 1e-4f * std::max (1.0f, std::abs (*a)) && back->channels[i].instrument == kinds[i])
                            ++same;
                        else
                            log << "     " << lynxdrums::drumName (kinds[i]) << " " << p.name << ": " << (a ? *a : -1.0f) << " -> " << (b ? *b : -1.0f) << "\n";
                    }
                check ("every drum parameter round-trips (" + juce::String (same) + " / " + juce::String (total) + ")", same == total && total == 21);
                check ("a Kick saved without values loads without values (the old sound)", back->channels[4].modelParams.empty());
            }
        }

        // 2. the editors
        {
            AudioEngine engine (false);
            for (const auto kind : kinds)
            {
                const juce::String name (lynxdrums::drumName (kind));
                ChannelDef c;
                c.instrument = kind;
                c.name = name.toStdString();
                Song song; // (as the plugin pictures open a generator's page: one channel, its window)
                song.mixer = Song::defaultMixer (2);
                song.channels.push_back (c);
                song.patterns.emplace_back();
                engine.setSong (std::move (song));
                engine.dispatchPendingMessages();
                auto frame = makeChannelFrame (engine, 0, 0);
                check (name + ": the channel window has a plugin page", frame != nullptr && frame->getWidth() > 200 && frame->getHeight() > 100);
                if (frame == nullptr)
                    continue;
                int knobs = 0;
                for (const auto& p : lynxdrums::params (kind))
                {
                    auto* k = dynamic_cast<juce::Slider*> (drum190syFind (*frame, juce::String::fromUTF8 (p.name.c_str())));
                    const auto ok = k != nullptr && k->isVisible() && k->getWidth() > 10
                                    && std::abs (k->getValue() - lynxdrums::defaultValue (kind, p.index)) < 1e-3;
                    knobs += ok ? 1 : 0;
                    if (! ok)
                        log << "     " << name << ": knob " << p.name << (k == nullptr ? " missing" : " hidden or not at its default") << "\n";
                }
                check (name + ": one knob per parameter, at the engine's default (" + juce::String (knobs) + ")", knobs == (int) lynxdrums::params (kind).size());
                const auto* layout = plugui::instrumentLayout (kind);
                const auto pad = layout != nullptr && std::any_of (layout->items.begin(), layout->items.end(), [] (const plugui::LayoutItem& i) {
                    return i.type == plugui::Item::display && i.display != nullptr && juce::String (i.display) == "drumhit";
                });
                check (name + ": the page has the hit pad", pad);
                const auto picture = frame->createComponentSnapshot (frame->getLocalBounds(), true, 1.0f);
                check (name + ": the page paints", picture.isValid());
                if (shotPrefix.isNotEmpty())
                    for (const auto scale : { 1.0f, 1.5f })
                    {
                        const auto image = frame->createComponentSnapshot (frame->getLocalBounds(), true, scale);
                        const auto out = juce::File (shotPrefix + "-" + name.toLowerCase() + (scale > 1.0f ? "@150" : "") + ".png");
                        out.deleteFile();
                        juce::FileOutputStream stream (out);
                        juce::PNGImageFormat png;
                        check (name + ": picture " + out.getFileName(), stream.openedOk() && png.writeImageToStream (image, stream));
                    }
                // the automation target of every knob is one the engine plays (core/RackRenderer.cpp: modelparams)
                bool targets = true;
                for (const auto& p : lynxdrums::params (kind))
                    targets = targets && modelparams::find (kind, p.index) != nullptr;
                check (name + ": every knob is an automation / link target", targets);
            }
            engine.setSong (Song {});
        }

        // the existing LYNX native drum / synth pages next to them (shots only)
        if (shotPrefix.isNotEmpty())
        {
            AudioEngine engine (false);
            for (const auto& [kind, name] : { std::pair (InstrumentKind::fruitkick, "fruitkick"), std::pair (InstrumentKind::bassdrum, "bassdrum"),
                                              std::pair (InstrumentKind::threeosc, "threeosc"), std::pair (InstrumentKind::plucked, "plucked") })
            {
                auto c = banks::defaultChannel (kind, name);
                if (! c)
                    continue;
                Song song;
                song.mixer = Song::defaultMixer (2);
                song.channels.push_back (*c);
                song.patterns.emplace_back();
                engine.setSong (std::move (song));
                engine.dispatchPendingMessages();
                auto frame = makeChannelFrame (engine, 0, 0);
                for (const auto scale : { 1.0f, 1.5f })
                {
                    const auto image = frame->createComponentSnapshot (frame->getLocalBounds(), true, scale);
                    const auto out = juce::File (shotPrefix + "-ref-" + juce::String (name) + (scale > 1.0f ? "@150" : "") + ".png");
                    out.deleteFile();
                    juce::FileOutputStream stream (out);
                    juce::PNGImageFormat png;
                    png.writeImageToStream (image, stream);
                }
            }
            engine.setSong (Song {});
        }

        // 3. a Drum Rack's window docks
#if JUCE_MAC
        log << "     (docking: skipped on macOS)\n";
#else
 #if JUCE_WINDOWS
        if (juce::SystemStats::getEnvironmentVariable ("CI", {}).isEmpty() && juce::SystemStats::getEnvironmentVariable ("GITHUB_ACTIONS", {}).isEmpty()
            && juce::SystemStats::getEnvironmentVariable ("LYNX_MENUSWEEP", {}) != "1")
        {
            log << "     (docking: skipped on this Windows desktop, LYNX_MENUSWEEP=1 runs it)\n";
            return result;
        }
 #endif
        {
            AudioEngine engine (false);
            auto window = std::make_unique<juce::DocumentWindow> ("LYNX drum190sy", juce::Colours::darkgrey, 0);
            auto* ui = new MainComponent (engine, false);
            window->setUsingNativeTitleBar (true);
            window->setContentOwned (ui, false);
            window->setBounds (20, 20, 1500, 900);
            window->setVisible (true);
            setMainWindowForOwnership (window.get());
            int rackChannel = -1;
            engine.editSong ([&rackChannel] (Song& s) {
                ChannelDef c;
                c.name = "Drum Rack 190sy";
                c.instrument = InstrumentKind::patcher;
                c.patcher = rack::makeDrumRack();
                s.channels.push_back (c);
                rackChannel = (int) s.channels.size() - 1;
            });
            engine.dispatchPendingMessages();
            PatcherWindows::openChannel (engine, rackChannel);
            auto* rackWindow = findToolWindow ("rack-ch-" + juce::String (rackChannel));
            check ("the Drum Rack's window opens", rackWindow != nullptr && rackWindow->isVisible());
            if (rackWindow != nullptr)
            {
                const auto docked = ! rackWindow->isOnDesktop() || nativechild::isAttached (*rackWindow);
                const auto dockingOn = nativechild::dockingEnabled() && editorDockArea() != nullptr && editorDockArea()->isShowing()
                                       && juce::SystemStats::getEnvironmentVariable ("LYNX_RACKS_DOCK", "1") != "0";
                log << "     docking=" << (int) nativechild::dockingEnabled() << " dock showing=" << (int) (editorDockArea() != nullptr && editorDockArea()->isShowing())
                    << " rack window on the desktop=" << (int) rackWindow->isOnDesktop() << " attached to the main window=" << (int) nativechild::isAttached (*rackWindow) << "\n";
                if (dockingOn)
                    check ("it is docked in the workspace (FL's plugin window), not a window of its own", docked);
                else
                    log << "     (docking off here: the window floats, as FL's \"Detach\" does)\n";
                PatcherWindows::closeChannel (rackChannel);
            }
            check ("and closes", findToolWindow ("rack-ch-" + juce::String (rackChannel)) == nullptr);
            setMainWindowForOwnership (nullptr);
            window = nullptr;
            engine.setSong (Song {});
        }
#endif
        return result;
    }

    // --drumsynth190sypaint <report> <mode> [n] (round 190sy, the pages' paint gate): paints a channel window's plugin page
    // n times (default 50) through drum190syPaintOnce, so callgrind --toggle-collect=*drum190syPaintOnce* counts only the
    // painting. Modes: kick snare clap hat (the drum pages as built), kick-neon ... (the same pages in the Neon style the
    // first version had, forced through the plugin style setting) and fruitkick (LYNX's existing Fruit Kick page).
    static juce::Image drum190syPaintOnce (juce::Component& c) { return c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f); }

    juce::String drumSynth190syPaint (const juce::String& mode, int n)
    {
        using namespace lynx;
        const auto base = mode.upToFirstOccurrenceOf ("-", false, false);
        const auto kind = base == "kick" ? InstrumentKind::kick : base == "snare" ? InstrumentKind::snare : base == "clap" ? InstrumentKind::clap
                        : base == "hat" ? InstrumentKind::hat : InstrumentKind::fruitkick;
        std::optional<ChannelDef> c;
        if (kind == InstrumentKind::fruitkick)
            c = banks::defaultChannel (kind, "Fruit Kick");
        else
        {
            c = ChannelDef {};
            c->instrument = kind;
            c->name = lynxdrums::drumName (kind);
        }
        if (! c)
            return "ERROR no channel";
        const auto before = skin::forcedStyle();
        if (mode.endsWith ("-neon"))
            skin::setForcedStyle ((int) skin::Style::neon);
        AudioEngine engine (false);
        Song song;
        song.mixer = Song::defaultMixer (2);
        song.channels.push_back (*c);
        song.patterns.emplace_back();
        engine.setSong (std::move (song));
        engine.dispatchPendingMessages();
        auto frame = makeChannelFrame (engine, 0, 0);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        juce::int64 sum = 0;
        for (int i = 0; i < n; ++i)
            sum += drum190syPaintOnce (*frame).getWidth();
        const auto ms = (juce::Time::getMillisecondCounterHiRes() - start) / juce::jmax (1, n);
        const auto size = frame->getWidth() * 1000 + frame->getHeight();
        frame = nullptr;
        engine.setSong (Song {});
        skin::setForcedStyle (before);
        return "OK " + mode + " " + juce::String (n) + " paints, " + juce::String (ms, 3) + " ms each, frame " + juce::String (size / 1000) + "x"
               + juce::String (size % 1000) + " (" + juce::String (sum) + ")";
    }
