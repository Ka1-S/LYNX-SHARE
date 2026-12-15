    // Round 190zc (audit 0.1.35 batches B13 views, B5 texts, B6 translations): the Playlist's and the Device View's view kept
    // per user and per project (C-playlist ebbd49, C-detailView e8f28f; never in the .lynx), the Session mixer's empty strip
    // (menu, drop light, bb677d) and its pressed buttons (8461b7), the control menu's Remote control section in FL's order
    // with LYNX's quick links named apart (K-lang-en 0b300c), the Setup wizard's driver row named as Settings names it
    // (C-settings abdf26). Included in the app class of Main.cpp; --round190zctest <report> [<shot prefix>] and --selftest
    // "round190zc". Opens no menu on screen and leaves no modal behind. Shots (with a prefix): <prefix>-<name>.png and @150.
    juce::String zcShots;
    void zcSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (zcShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (zcShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190zcCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zcShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
               #if JUCE_LINUX || JUCE_WINDOWS // (juce::detail's pump is declared for these two only)
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #endif
                juce::Thread::sleep (2);
            }
        };
        const auto texts = [] (const juce::PopupMenu& menu) {
            juce::StringArray out;
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (! it.getItem().isSeparator && it.getItem().text.isNotEmpty())
                    out.add (it.getItem().text);
            return out;
        };
        const auto before = layoutstyle::current();

        // ---- ebbd49: the Playlist's zoom, scroll and track height read back exactly; a view that makes no sense is refused
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 900);
            settle (60);
            auto& playlist = main->getPlaylistForSnapshot();
            auto* o = new juce::DynamicObject();
            o->setProperty ("pixelsPerTick", 0.0625);
            o->setProperty ("scrollTicks", 0.0);
            o->setProperty ("scrollY", 0);
            o->setProperty ("trackZoom", 1.5);
            const juce::var wanted (o);
            check ("view_restore_takes", playlist.restoreViewState (wanted));
            const auto got = playlist.viewState();
            check ("view_zoom_back", std::abs ((double) got["pixelsPerTick"] - 0.0625) < 1.0e-9, juce::String ((double) got["pixelsPerTick"]));
            check ("view_track_zoom_back", std::abs ((double) got["trackZoom"] - 1.5) < 1.0e-9, juce::String ((double) got["trackZoom"]));
            auto* bad = new juce::DynamicObject();
            bad->setProperty ("pixelsPerTick", 0.0);
            bad->setProperty ("trackZoom", 1.0);
            check ("view_refuses_zero_zoom", ! playlist.restoreViewState (juce::var (bad)));
            check ("view_refuses_nothing", ! playlist.restoreViewState (juce::var()));
            check ("view_unchanged_after_refusal", std::abs ((double) playlist.viewState()["pixelsPerTick"] - 0.0625) < 1.0e-9);
            // the per-user store sits beside ui-options.txt, never in the project
            const auto saved = ProjectFile::toJsonExact (engine.getSong());
            check ("view_not_in_lynx", ! saved.contains ("pixelsPerTick") && ! saved.contains ("trackZoom"));
        }

        // ---- e8f28f: the Device View's page and scroll; bb677d: the empty strip's menu and drop light; 8461b7: pressed parts
        {
            layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
            AudioEngine engine { false };
            auto startSong = Song::makeDefault();
            while (startSong.playlistTracks.size() < 4) // (a default song may list no tracks yet: four, the last with no mixer track)
                startSong.playlistTracks.emplace_back();
            startSong.playlistTracks.back().mode = PlaylistTrackMode::unassigned;
            Clip patternClip; // (a pattern clip on track 1, for the Clip page's shot)
            patternClip.kind = ClipKind::pattern;
            patternClip.pattern = 0;
            patternClip.track = 0;
            patternClip.length = 4 * 4 * lynx::ppq;
            startSong.playlist.push_back (patternClip);
            engine.setSong (startSong);
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 900);
            main->setLayoutStyle (layoutstyle::Style::clipLaunch);
            settle (120);
            if (auto* detail = main->getDetailViewForSnapshot())
            {
                auto* d = new juce::DynamicObject();
                d->setProperty ("page", "devices");
                d->setProperty ("chainScroll", 0);
                detail->restoreChainScrollState (juce::var (d));
                settle (30);
                check ("device_page_restored", detail->chainScrollState()["page"].toString() == "devices", detail->chainScrollState()["page"].toString());
                auto* c = new juce::DynamicObject();
                c->setProperty ("page", "clip");
                detail->restoreChainScrollState (juce::var (c));
                settle (30);
                check ("clip_page_restored", detail->chainScrollState()["page"].toString() == "clip");
                detail->showArrangementClip (0); // (C-detailView eb7033: the Clip page's scale root box and scale name)
                settle (60);
                zcSnap (*detail, {}, "detail-clip-page");
                detail->restoreChainScrollState (juce::var ("nonsense")); // (no object: nothing changes)
                check ("page_kept_on_bad_state", detail->chainScrollState()["page"].toString() == "clip");
            }
            else
                check ("detail_view_exists", false);

            auto* grid = main->getClipGridForSnapshot();
            auto* mixer = grid != nullptr ? clipGridMixer (*grid) : nullptr;
            check ("session_mixer_exists", mixer != nullptr);
            if (mixer != nullptr)
            {
                int track = -1;
                const auto& song = engine.getSong();
                for (int t = (int) song.playlistTracks.size() - 1; t >= 0 && track < 0; --t)
                    if (song.playlistTracks[(std::size_t) t].mode == PlaylistTrackMode::unassigned)
                        track = t;
                check ("an_unassigned_track", track >= 0);
                if (track >= 0)
                {
                    const auto menu = mixer->emptyStripMenuForSnapshot (track);
                    const auto items = texts (menu);
                    check ("empty_strip_menu_new_track", items.contains (tr ("New mixer track(s)")), items.joinIntoString (" | "));
                    check ("empty_strip_menu_lists_inserts", items.size() >= 3);
                    const juce::PopupMenu::Item* add = nullptr;
                    for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                        if (it.getItem().text == tr ("New mixer track(s)"))
                            add = &it.getItem();
                    const auto insertsBefore = (int) engine.getSong().mixer.size();
                    if (add != nullptr && add->action)
                        add->action();
                    settle (20);
                    const auto& after = engine.getSong();
                    check ("empty_strip_new_track_links", track < (int) after.playlistTracks.size() && after.playlistTracks[(std::size_t) track].mode == PlaylistTrackMode::audio);
                    check ("empty_strip_one_undo_step", engine.canUndo());
                    log << "   inserts " << insertsBefore << " -> " << (int) after.mixer.size() << "\n";
                    engine.undo();
                    settle (20);
                    check ("empty_strip_undo", engine.getSong().playlistTracks[(std::size_t) track].mode == PlaylistTrackMode::unassigned);
                    mixer->setDropTrack (track);
                    check ("drop_light_on", mixer->dropTrackForSnapshot() == track);
                    zcSnap (*grid, {}, "session-drop-light");
                    mixer->setDropTrack (-1);
                    check ("drop_light_off", mixer->dropTrackForSnapshot() == -1);
                }
                using Part = SessionMixerComponent::Part;
                check ("pressed_buttons", SessionMixerComponent::isButtonPart (Part::solo) && SessionMixerComponent::isButtonPart (Part::arm)
                                              && SessionMixerComponent::isButtonPart (Part::activator) && SessionMixerComponent::isButtonPart (Part::monAuto));
                check ("pressed_not_knobs", ! SessionMixerComponent::isButtonPart (Part::volume) && ! SessionMixerComponent::isButtonPart (Part::pan)
                                                && ! SessionMixerComponent::isButtonPart (Part::fader) && ! SessionMixerComponent::isButtonPart (Part::output));
            }
        }

        // ---- 0b300c: the control menu's Remote control section in FL's order (DFM Param_LinkMenu, Param_GenLinkMenu), then
        //      LYNX's quick links, named apart; the old near-twins are gone
        {
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            juce::PopupMenu menu;
            AutomationTarget target;
            target.kind = AutomationTargetKind::mixerVolume;
            target.index = 0;
            addAutomationItem (menu, engine, target, true);
            const auto items = texts (menu);
            const auto link = items.indexOf (tr ("Link to controller...")), global = items.indexOf (tr ("Override global link..."));
            const auto quick = items.indexOf (tr ("Quick link: move a knob on the controller (LYNX)"));
            const auto quickGlobal = items.indexOf (tr ("Quick global link, for all projects: move a knob on the controller (LYNX)"));
            check ("remote_fl_order", link >= 0 && global == link + 1, items.joinIntoString (" | "));
            check ("remote_quick_after_fl", quick == global + 1 && quickGlobal == quick + 1);
            check ("remote_no_twins", ! items.contains ("Link to MIDI controller (move a knob on the controller)")
                                          && ! items.contains ("Override global link... (for all projects: move a knob on the controller)"));
            check ("automation_items_present", items.contains (tr ("Init song with this position")) && items.contains (tr ("Delete initial value"))
                                                   && items.contains (tr ("Edit automation clip...")) && items.contains (tr ("Edit events in the pattern")));
        }

        // ---- abdf26: the Setup wizard's device selector (JUCE's "Audio device type:") says "Driver:" as Settings › Audio does
        if (i18n::current() == "en")
            check ("wizard_driver_label", TRANS ("Audio device type:") == "Driver:", TRANS ("Audio device type:"));

        layoutstyle::setCurrent (before);
        return result;
    }
