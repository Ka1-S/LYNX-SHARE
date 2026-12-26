    // Round 190zn-B (0.1.35 GitHub issues #515, #514, #516). Included in the app class of Main.cpp; --round190znBtest <report>
    // [<shot prefix>] and --selftest "round190znB". Leaves no menu or modal window behind.
    //  #515: a drag whose button release went to the window manager (Alt+drag on X11) ends at once (ui/StaleDrag.h), through
    //        the window's own mouse path: a plain component, then the Playlist's automation pen (the reporter's stroke: drawn
    //        up to the lost release, thinned, nothing drawn after it); a drag made up by a test is left alone.
    //  #514: a right-click on a Playlist track header's volume / pan knob opens the control menu for its insert.
    //  #516: the "Find an effect" / Quick-add list's row menu: Hide (every format of the row), Show hidden plugins, Unhide,
    //        Rename... (the original name still found), Original name; the project untouched.
    juce::String znbShots;

    juce::String round190znBCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        znbShots = shots;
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
            do
            {
               #if JUCE_LINUX || JUCE_WINDOWS // (juce::detail's pump is declared for these two only)
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #elif JUCE_MAC // (lead, 190zn: the macOS self-test was killed in this check; JUCE's messages come from a CFRunLoop
                // source there, as Stab190rpCheck.inc / Round190zcWCheck.inc turn it)
                for (int i = 0; i < 256 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
               #endif
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto texts = [] (const juce::PopupMenu& menu) {
            juce::StringArray out;
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (! it.getItem().isSeparator && it.getItem().text.isNotEmpty())
                    out.add (it.getItem().text);
            return out;
        };
        const auto findItem = [] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (it.getItem().text == text)
                    return &it.getItem();
            return nullptr;
        };
        const auto layoutBefore = layoutstyle::current();
        const auto modsBefore = juce::ModifierKeys::currentModifiers;
        const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier), alt (juce::ModifierKeys::altModifier);
        const auto strict =
           #if JUCE_LINUX || JUCE_BSD
            true; // (the X11 case the guard is for; elsewhere an injected event may lose to the desktop's own pointer)
           #else
            false;
           #endif

        // ---- #515 A: a plain component pressed through its window: the drag goes on while the button is held for real, and
        // ends with a release once the system shows no button (the release went to the window manager)
        {
            struct Pad final : juce::Component
            {
                int downs = 0, drags = 0, ups = 0;
                juce::Point<float> upAt;
                void mouseDown (const juce::MouseEvent&) override { ++downs; }
                void mouseDrag (const juce::MouseEvent&) override { ++drags; }
                void mouseUp (const juce::MouseEvent& e) override { ++ups; upAt = e.position; }
            } pad;
            pad.setBounds (20, 20, 300, 200);
            pad.setVisible (true);
            pad.addToDesktop (0);
            settle (40);
            auto* peer = pad.getPeer();
            bool held = true;
            {
                ui::staledrag::Guard guard (true);
                guard.probe = [&held, left] { return held ? left : juce::ModifierKeys(); };
                const auto send = [&] (juce::Point<float> at, juce::ModifierKeys mods) {
                    if (peer != nullptr)
                        peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at * pad.getDesktopScaleFactor(), mods, juce::MouseInputSource::defaultPressure,
                                                juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
                };
                send ({ 50.0f, 50.0f }, {});
                send ({ 50.0f, 50.0f }, left);
                settle (50);
                send ({ 60.0f, 55.0f }, left);
                settle (50);
                send ({ 70.0f, 60.0f }, left);
                settle (20);
                const auto reached = peer != nullptr && pad.downs == 1 && pad.drags >= 2;
                if (! reached && ! strict)
                    log << "515: the injected press did not reach the window on this desktop (guard not checked here)\n";
                else
                {
                    check ("515 a drag held for real goes on", reached && pad.ups == 0 && guard.released == 0,
                           juce::String (pad.downs) + "/" + juce::String (pad.drags) + "/" + juce::String (pad.ups));
                    held = false; // the window manager took the release
                    settle (50);
                    send ({ 90.0f, 70.0f }, left); // (JUCE's X11 code still believes the button held)
                    settle (60);
                    check ("515 the drag without its button ends with a release", pad.ups == 1 && guard.released == 1,
                           juce::String (pad.ups) + " up, " + juce::String (guard.released) + " released");
                    // (round 192b: with LYNX's own UI scale the release was sent to the scaled point, a drag ending elsewhere)
                    // (the release asks the system where the pointer is: the X server's own, not the place of the events made up here)
                    const auto pointer = pad.getLocalPoint (nullptr, juce::Desktop::getInstance().getMainMouseSource().getScreenPosition());
                    check ("515 the release comes where the pointer is", pad.upAt.getDistanceFrom (pointer) < 1.5f, pad.upAt.toString() + " for " + pointer.toString());
                    const auto drags = pad.drags;
                    send ({ 120.0f, 90.0f }, juce::ModifierKeys::currentModifiers.withOnlyMouseButtons());
                    settle (20);
                    check ("515 the moves after it are moves, not drags", pad.drags == drags && pad.ups == 1);
                }
            }
            // a press the system does not show held (made up, as the checks' own): the guard with the system's state leaves it
            {
                ui::staledrag::Guard guard (true);
                pad.downs = pad.drags = pad.ups = 0;
                juce::ModifierKeys::currentModifiers = {};
                const auto send = [&] (juce::Point<float> at, juce::ModifierKeys mods) {
                    if (peer != nullptr)
                        peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at * pad.getDesktopScaleFactor(), mods, juce::MouseInputSource::defaultPressure,
                                                juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
                };
                send ({ 50.0f, 50.0f }, left);
                settle (50);
                send ({ 80.0f, 60.0f }, left);
                settle (60);
                send ({ 100.0f, 70.0f }, left);
                settle (20);
                if (pad.downs == 1 || strict)
                    check ("515 a made-up drag is left alone", guard.released == 0 && pad.ups == 0, juce::String (guard.released));
                send ({ 100.0f, 70.0f }, {});
                settle (20);
            }
            pad.removeFromDesktop();
        }

        // ---- #515 B: the reporter's stroke. The automation pen (Alt+drag on an automation clip) through the main window: the
        // release goes to the window manager halfway; the stroke ends there (thinned), the rest of the moves draw nothing
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern, false);
            const auto bar = (std::int64_t) 4 * ppq;
            {
                auto song = Song::makeDefault();
                song.playlist.clear();
                song.playlistTracks.resize (8);
                song.playlistTracks[1].height = 140;
                Automation a;
                a.name = "Filter cutoff";
                a.target = { AutomationTargetKind::mixerVolume, 0, 0, 0 };
                a.points = { { 0, 0.5f, 0.0f }, { 4 * bar, 0.5f, 0.0f } };
                song.automations.push_back (a);
                Clip c;
                c.kind = ClipKind::automation;
                c.automation = 0;
                c.track = 1;
                c.start = 0;
                c.length = 4 * bar;
                song.playlist.push_back (c);
                engine.setSong (std::move (song));
            }
            engine.dispatchPendingMessages();
            ui.selectTabForSnapshot (2);
            ui.setVisible (true);
            ui.addToDesktop (0);
            settle (60);
            auto& pl = ui.getPlaylistForSnapshot();
            pl.setViewForSnapshot (200.0, 0, 0);
            pl.setToolForSnapshot (EditTool::pencil);
            engine.dispatchPendingMessages();
            pl.toFront (false); // (nothing floating over the clip: the presses go to the Playlist)
            settle (20);
            auto* peer = ui.getPeer();
            // the stroke: a wave over bars 1..3; the release is lost at its middle
            std::vector<juce::Point<int>> stroke;
            for (int k = 0; k <= 80; ++k)
                stroke.push_back (pl.curveSpotXYForTests (0, bar / 2 + (std::int64_t) k * 2 * bar / 80, 0.5f + 0.35f * std::sin ((float) k / 8.0f)));
            const auto lostAt = 40;
            if (peer != nullptr)
            {
                auto* hit = ui.getComponentAt (ui.getLocalPoint (&pl, stroke.front()));
                if (hit != &pl && ! pl.isParentOf (hit))
                    log << "515: the stroke's start is covered by " << (hit != nullptr ? juce::String (typeid (*hit).name()) : juce::String ("nothing")) << "\n";
            }
            juce::ModifierKeys::currentModifiers = alt;
            const auto hint = pl.hintAt (stroke.front());
           #if JUCE_LINUX || JUCE_BSD
            check ("515 the pen's hint names the window manager's Alt+drag (Linux)", hint.text.contains ("Super"), hint.text);
           #else
            check ("515 the pen's hint", hint.text == tr ("Pen: drag draws the curve freehand, thinned when you let go  [Select tool] drag selects points  [Del] deletes them  [Ctrl+C/V] copy, paste"), hint.text);
           #endif
            bool held = true;
            int down = 0;
            {
                ui::staledrag::Guard guard (true);
                guard.probe = [&held, left] { return held ? left : juce::ModifierKeys(); };
                struct Downs final : juce::MouseListener
                {
                    int& n;
                    explicit Downs (int& count) : n (count) {}
                    void mouseDown (const juce::MouseEvent&) override { ++n; }
                } downs { down };
                pl.addMouseListener (&downs, false);
                // as JUCE's X11 code does: the press puts the button into the modifiers, the moves keep it until a release
                const auto send = [&] (juce::Point<int> at) {
                    if (peer != nullptr)
                        peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, peer->globalToLocal (pl.localPointToGlobal (at.toFloat()) * pl.getDesktopScaleFactor()),
                                                juce::ModifierKeys::currentModifiers, juce::MouseInputSource::defaultPressure,
                                                juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
                };
                send (stroke.front());
                juce::ModifierKeys::currentModifiers = alt.withFlags (juce::ModifierKeys::leftButtonModifier);
                send (stroke.front());
                std::size_t drawn = 0;
                for (int k = 1; k < (int) stroke.size(); ++k)
                {
                    if (k == lostAt)
                    {
                        drawn = engine.getSong().automations[0].points.size();
                        held = false; // the window manager took the release
                        settle (50);
                    }
                    send (stroke[(std::size_t) k]);
                    settle (k >= lostAt ? 25 : 2);
                }
                pl.removeMouseListener (&downs);
                const auto& points = engine.getSong().automations[0].points;
                // (the move that met the lost release may still draw its own segment; nothing after it)
                const auto tickLost = bar / 2 + (std::int64_t) (lostAt + 1) * 2 * bar / 80;
                const auto drawnAfter = std::count_if (points.begin(), points.end(), [&] (const AutomationPoint& p) { return p.tick > tickLost && p.tick < 4 * bar; });
                if (down == 0 && ! strict)
                    log << "515: the injected press did not reach the main window on this desktop (pen not checked here)\n";
                else
                {
                    check ("515 the pen drew up to the lost release", down == 1 && drawn > 20, juce::String ((int) drawn) + " points, " + juce::String (down) + " press");
                    check ("515 the stroke ended there and was thinned", guard.released == 1 && points.size() < drawn,
                           juce::String ((int) drawn) + " -> " + juce::String ((int) points.size()) + ", released " + juce::String (guard.released));
                    check ("515 nothing drawn after the lost release", drawnAfter == 0, juce::String ((int) drawnAfter) + " points after it");
                }
            }
            // the pencil shows only where a press starts the pen: Alt on a point moves the point (FL: no snap), on a tension
            // handle bends the segment; the reporter's "does not draw / gets stuck" when a stroke started on a point
            {
                juce::ModifierKeys::currentModifiers = alt;
                const auto& pts = engine.getSong().automations[0].points;
                const auto onPoint = pts.size() > 2 ? pl.curvePointForTests (0, 1) : juce::Point<int>();
                const auto beside = pl.curveSpotXYForTests (0, 3 * bar + bar / 2, 0.9f);
                const auto penText = pl.hintAt (beside).text;
                check ("515 beside the points the hint is the pen's", penText.startsWith (tr ("Pen: drag draws the curve freehand, thinned when you let go  [Select tool] drag selects points  [Del] deletes them  [Ctrl+C/V] copy, paste").substring (0, 10)), penText);
                // (round 190zn lead: a desktop where the injected press does not reach the window — the Windows CI runner —
                // drew no stroke, so there is no point to test on)
                if (pts.size() <= 2)
                    log << "515: no points drawn on this desktop (the point's hint not checked here)\n";
                else
                    check ("515 on a point it is not (Alt moves the point there)", pl.hintAt (onPoint).text != penText, pl.hintAt (onPoint).text);
            }
            juce::ModifierKeys::currentModifiers = {};
            if (peer != nullptr)
                peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, { 5.0f, 5.0f }, {}, juce::MouseInputSource::defaultPressure,
                                        juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
            settle (20);
            ui.removeFromDesktop();
        }

        // ---- #514: a right-click on a linked track header's volume knob / pan knob: the control menu, for its insert
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            auto& header = trackheader::current();
            const auto headerWas = header;
            AudioEngine engine (false);
            MainComponent ui (engine, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern, false);
            {
                auto song = Song::makeDefault();
                song.linkTracksToMixer = true;
                song.playlistTracks.resize (6);
                while (song.mixer.size() < 6)
                    song.mixer.push_back ({});
                for (int t = 0; t < 4; ++t)
                {
                    song.playlistTracks[(std::size_t) t].mode = PlaylistTrackMode::audio;
                    song.playlistTracks[(std::size_t) t].mixerTrack = t + 1;
                    song.mixer[(std::size_t) t + 1].name = "Insert " + std::to_string (t + 1);
                }
                engine.setSong (std::move (song));
            }
            engine.dispatchPendingMessages();
            ui.selectTabForSnapshot (2);
            ui.setVisible (true);
            ui.addToDesktop (0); // (a menu shows for a component on screen)
            auto& pl = ui.getPlaylistForSnapshot();
            header.volumeKnob = true;
            pl.trackHeaderLayoutChanged();
            settle (40);
            const auto knob = pl.headerPartForSnapshot (1, 2).getCentre(), pan = pl.headerPartForSnapshot (1, 3).getCentre();
            check ("514 the header has its volume knob and pan knob", ! pl.headerPartForSnapshot (1, 2).isEmpty() && ! pl.headerPartForSnapshot (1, 3).isEmpty());
            check ("514 the knobs are found", pl.headerLevelAt (1, knob) == 1 && pl.headerLevelAt (1, pan) == 2,
                   juce::String (pl.headerLevelAt (1, knob)) + " " + juce::String (pl.headerLevelAt (1, pan)));
            const auto volumeSpec = pl.headerLevelSpec (1, false), panSpec = pl.headerLevelSpec (1, true);
            check ("514 the volume menu automates the insert's volume", volumeSpec.target.has_value() && volumeSpec.target->kind == AutomationTargetKind::mixerVolume
                                                                          && volumeSpec.target->index == 2);
            check ("514 the pan menu automates the insert's pan", panSpec.target.has_value() && panSpec.target->kind == AutomationTargetKind::mixerPan && panSpec.target->index == 2);
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const juce::ModifierKeys right (juce::ModifierKeys::rightButtonModifier);
            const auto rightClick = [&] (juce::Point<int> at) {
                pl.mouseDown (juce::MouseEvent (source, at.toFloat(), right, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, at.toFloat(), now, 1, false));
                pl.mouseUp (juce::MouseEvent (source, at.toFloat(), {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pl, &pl, now, at.toFloat(), now, 1, false));
                settle (10);
                return juce::PopupMenu::dismissAllActiveMenus();
            };
            const auto menusBefore = pl.headerLevelMenus;
            const auto openedVolume = rightClick (knob);
            check ("514 right-click on the volume knob: its control menu", pl.headerLevelMenus == menusBefore + 1, openedVolume ? "shown" : "not shown");
            const auto openedPan = rightClick (pan);
            check ("514 right-click on the pan knob: its control menu", pl.headerLevelMenus == menusBefore + 2, openedPan ? "shown" : "not shown");
            rightClick ({ 3, pl.trackRowForSnapshot (1).getCentreY() }); // (elsewhere on the header: its own menu)
            check ("514 elsewhere the header keeps its menu", pl.headerLevelMenus == menusBefore + 2);
            const auto hint = pl.hintAt (knob);
            check ("514 the knob's hint shows the menu and automation marks", hint.hasMenu && hint.automatable, hint.text);
            // the menu's "Create automation clip" makes the clip for the insert's volume (FL's knob menu item)
            const auto clipsBefore = engine.getSong().playlist.size();
            createAutomationClip (engine, *volumeSpec.target);
            engine.dispatchPendingMessages();
            const auto& automations = engine.getSong().automations;
            check ("514 Create automation clip on it automates the insert's volume", engine.getSong().playlist.size() == clipsBefore + 1 && ! automations.empty()
                                                                                       && automations.back().target == *volumeSpec.target);
            juce::PopupMenu::dismissAllActiveMenus();
            header = headerWas;
            pl.trackHeaderLayoutChanged();
            settle (20);
            ui.removeFromDesktop();
        }

        // ---- #516: the "Find an effect" list's row menu. The issue's case: "Zn Equalizer" installed as VST3 + CLAP (one row) and
        // as LV2 (a row of its own), the LV2 row hidden; "Zn Squasher" renamed
        {
            AudioEngine engine (false);
            auto& host = engine.getPluginHost();
            {
                auto& known = host.getKnownPlugins();
                int uid = 51600;
                const auto add = [&] (const char* name, const char* format) {
                    juce::PluginDescription d;
                    d.name = d.descriptiveName = name;
                    d.manufacturerName = "Zn Labs";
                    d.pluginFormatName = format;
                    d.category = "Fx|EQ";
                    d.fileOrIdentifier = juce::String ("/plugins/") + format + "/" + name;
                    d.uniqueId = d.deprecatedUid = ++uid;
                    d.numInputChannels = d.numOutputChannels = 2;
                    known.addType (d);
                };
                add ("Zn Equalizer", "VST3");
                add ("Zn Equalizer", "CLAP");
                add ("Zn Equalizer", "LV2");
                add ("Zn Squasher", "VST3");
            }
            const auto songBefore = ProjectFile::toJsonExact (engine.getSong());
            const auto showWas = quickadd::showHiddenPlugins();
            quickadd::showHiddenPlugins() = false;
            QuickAddTargets slot;
            slot.effectsOnly = slot.effectsFirst = true;
            slot.effectsTitle = tr ("Effects: into slot {0}", { juce::String (1) });
            slot.addInstrument = [] (ChannelDef) {};
            slot.addEffect = [] (EffectSlot) {};
            auto palette = makeQuickAddPalette (engine, std::move (slot));
            palette->setSize (420, 420);
            const auto rows = [&] (const juce::String& search) { return quickadd::rowsForTests (*palette, true, search); };
            const auto ids = [&host] (const juce::String& name, const juce::String& format) {
                std::vector<std::string> out;
                for (const auto& t : host.getKnownPlugins().getTypes())
                    if (t.name == name && (format.isEmpty() || t.pluginFormatName == format))
                        out.push_back (t.createIdentifierString().toStdString());
                return out;
            };
            const auto all = [&host] (const std::vector<std::string>& list, bool hidden) {
                return ! list.empty() && std::all_of (list.begin(), list.end(), [&] (const std::string& id) { return host.isHidden (id) == hidden; });
            };
            const auto rowOf = [] (const std::vector<quickadd::RowForTests>& list, const juce::String& format) {
                for (int i = 0; i < (int) list.size(); ++i)
                    if (list[(std::size_t) i].detail.contains (format))
                        return i;
                return -1;
            };
            auto r = rows ("zn equalizer");
            const auto lv2 = rowOf (r, "LV2");
            check ("516 VST3 + CLAP one row, LV2 a row of its own", r.size() == 2 && lv2 >= 0, juce::String ((int) r.size()));
            auto menu = quickadd::rowMenuForTests (*palette, true, juce::jmax (0, lv2));
            const auto items = texts (menu);
            check ("516 the row menu", items.contains (tr ("Hide from the plugin lists")) && items.contains (tr ("Rename...")) && items.contains (tr ("Original name"))
                                           && items.contains (tr ("Favorite")) && items.contains (tr ("Show hidden plugins")),
                   items.joinIntoString (" | "));
            if (znbShots.isNotEmpty())
                saveMenus (juce::StringArray { "Zn Equalizer" }, std::vector<juce::PopupMenu> { menu }, znbShots + "-516-row-menu.png");
            if (const auto* hide = findItem (menu, tr ("Hide from the plugin lists")); hide != nullptr && hide->action)
                hide->action();
            r = rows ("zn equalizer");
            check ("516 Hide: the LV2 row leaves the list, the other row stays", r.size() == 1 && rowOf (r, "LV2") < 0 && all (ids ("Zn Equalizer", "LV2"), true)
                                                                                      && all (ids ("Zn Equalizer", "VST3"), false));
            const auto merged = rowOf (r, "VST3");
            menu = quickadd::rowMenuForTests (*palette, true, juce::jmax (0, merged));
            if (const auto* hide = findItem (menu, tr ("Hide from the plugin lists")); hide != nullptr && hide->action)
                hide->action();
            check ("516 Hide on a merged row hides every format of it", rows ("zn equalizer").empty() && all (ids ("Zn Equalizer", {}), true));
            menu = quickadd::rowMenuForTests (*palette, true, -1);
            check ("516 below the rows: only the switch", texts (menu) == juce::StringArray { tr ("Show hidden plugins") }, texts (menu).joinIntoString (" | "));
            if (const auto* show = findItem (menu, tr ("Show hidden plugins")); show != nullptr && show->action)
                show->action();
            r = rows ("zn equalizer");
            check ("516 Show hidden plugins: the hidden rows are back, marked hidden", quickadd::showHiddenPlugins() && r.size() == 2 && r[0].hidden && r[1].hidden
                                                                                        && r[0].detail.startsWith (tr ("Hidden")),
                   r.empty() ? juce::String() : r[0].detail);
            if (znbShots.isNotEmpty())
            {
                rows ("zn");
                savePng (shot::snapshot (*palette), znbShots + "-516-show-hidden.png");
            }
            r = rows ("zn equalizer");
            menu = quickadd::rowMenuForTests (*palette, true, juce::jmax (0, rowOf (r, "VST3")));
            const auto* unhide = findItem (menu, tr ("Hide from the plugin lists"));
            check ("516 on a hidden row the item is ticked (a click shows it again)", unhide != nullptr && unhide->isTicked);
            if (znbShots.isNotEmpty())
                saveMenus (juce::StringArray { "Zn Equalizer" }, std::vector<juce::PopupMenu> { menu }, znbShots + "-516-unhide-menu.png");
            if (unhide != nullptr && unhide->action)
                unhide->action();
            r = rows ("zn equalizer");
            check ("516 Unhide: VST3 and CLAP shown again, the LV2 build stays hidden", r.size() == 2 && rowOf (r, "VST3") >= 0 && ! r[(std::size_t) juce::jmax (0, rowOf (r, "VST3"))].hidden
                                                                                         && all (ids ("Zn Equalizer", "VST3"), false) && all (ids ("Zn Equalizer", "CLAP"), false)
                                                                                         && all (ids ("Zn Equalizer", "LV2"), true));
            menu = quickadd::rowMenuForTests (*palette, true, -1); // (kept: the item's action lives in the menu)
            if (const auto* show = findItem (menu, tr ("Show hidden plugins")); show != nullptr && show->action)
                show->action();
            check ("516 the switch off again: the hidden LV2 row is gone", ! quickadd::showHiddenPlugins() && rows ("zn equalizer").size() == 1);

            // Rename...: FL's Plugin database name; the new name shows, the original is still found; Original name brings it back
            r = rows ("zn squasher");
            const auto key = r.size() == 1 ? r[0].key : std::string();
            menu = quickadd::rowMenuForTests (*palette, true, 0);
            if (const auto* rename = findItem (menu, tr ("Rename...")); rename != nullptr && rename->action)
                rename->action();
            settle (20);
            auto* box = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
            check ("516 Rename... asks for the name", r.size() == 1 && box != nullptr && box->getTextEditor ("name") != nullptr);
            if (box != nullptr)
            {
                if (znbShots.isNotEmpty())
                    savePng (shot::snapshot (*box), znbShots + "-516-rename.png");
                if (auto* field = box->getTextEditor ("name"))
                    field->setText ("2_Qzx");
                box->exitModalState (1);
                settle (40);
            }
            check ("516 no modal left", juce::Component::getCurrentlyModalComponent() == nullptr);
            const auto byNew = rows ("qzx"), byOld = rows ("zn squasher");
            check ("516 the new name shows", byNew.size() == 1 && byNew[0].name == "2_Qzx" && host.pluginNames().count (key) == 1,
                   byNew.empty() ? juce::String() : byNew[0].name);
            check ("516 the original name still finds it", byOld.size() == 1 && byOld[0].key == key && byOld[0].name == "2_Qzx",
                   byOld.empty() ? juce::String() : byOld[0].detail);
            if (znbShots.isNotEmpty())
            {
                rows ("zn");
                savePng (shot::snapshot (*palette), znbShots + "-516-renamed.png");
            }
            r = rows ("qzx");
            menu = quickadd::rowMenuForTests (*palette, true, 0);
            const auto* original = findItem (menu, tr ("Original name"));
            check ("516 Original name is offered on a renamed row", original != nullptr && original->isEnabled);
            if (original != nullptr && original->action)
                original->action();
            const auto back = rows ("zn squasher");
            check ("516 Original name: the plugin's own name again", rows ("qzx").empty() && back.size() == 1 && back[0].name == "Zn Squasher"
                                                                         && host.pluginNames().count (key) == 0);
            check ("516 the project is untouched (names and hidden plugins are the user's settings)", ProjectFile::toJsonExact (engine.getSong()) == songBefore);
            quickadd::showHiddenPlugins() = showWas;
            for (const auto& id : ids ("Zn Equalizer", {})) // (the host may keep its settings: none of the check's left behind)
                host.setHidden (id, false);
            host.setPluginName (key, {});
        }

        juce::PopupMenu::dismissAllActiveMenus();
        juce::ModifierKeys::currentModifiers = modsBefore;
        layoutstyle::setCurrent (layoutBefore);
        return result;
    }
