    // Round 190vm (0.1.34 UI round): the app's side of #405 (menu keys in the key column), #412 (Ctrl+B / C / V / Z on the
    // Playlist's clips, Live's Ctrl+D in the Clip-launch layout), #413, #415; part 2: #406 (the templates folder), #409 (the
    // ruler's time selection drag), #410 (the Master / return rows' place). Included in the app class of Main.cpp;
    // --round190vmtest <report> [--round190vmshot <prefix>] and --selftest "round190vm". #399's preset change is
    // tests/Ui034_190vmTests.inc.
    juce::String round190vmCheck (juce::String& log, const juce::String& shotPrefix = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        struct Keep
        {
            layoutstyle::Style was = layoutstyle::current();
            bool drag = ruler::timeSelectionDrag(), rows = mixerrows::shown, top = mixerrows::atTop, pinned = mixerrows::pinned;
            int rowHeight = mixerrows::rowHeight;
            juce::String templates = chosenTemplatesFolder();
            ~Keep()
            {
                layoutstyle::setCurrent (was);
                ruler::timeSelectionDrag() = drag;
                mixerrows::shown = rows;
                mixerrows::atTop = top;
                mixerrows::pinned = pinned;
                mixerrows::rowHeight = rowHeight;
                setTemplatesFolder (templates);
            }
        } keep;

        // ===== #405: "Label\tKeys" rows draw their keys in the key column ===================================================
        {
            using theme::menus::splitKeyColumn;
            auto k = splitKeyColumn ("Open...\tCtrl+O", {});
            check ("#405 \"Open...\\tCtrl+O\" splits into the label and the key column", k.label == "Open..." && k.keys == "Ctrl+O");
            k = splitKeyColumn ("Move up\tAlt+Up", {});
            check ("#405 \"Move up\\tAlt+Up\" too", k.label == "Move up" && k.keys == "Alt+Up");
            k = splitKeyColumn ("Save", "Ctrl+S");
            check ("#405 JUCE's own key column is kept", k.label == "Save" && k.keys == "Ctrl+S");
            // the row drawn from the tab text is the row drawn with the key in JUCE's column, pixel for pixel; and differs
            // from the label alone (the key is drawn)
            auto& lf = juce::LookAndFeel::getDefaultLookAndFeel();
            const auto draw = [&lf] (const juce::String& text, const juce::String& keys) {
                juce::Image im (juce::Image::ARGB, 360, 24, true);
                juce::Graphics g (im);
                lf.drawPopupMenuItem (g, { 0, 0, 360, 24 }, false, true, false, false, false, text, keys, nullptr, nullptr);
                return im;
            };
            const auto same = [] (const juce::Image& a, const juce::Image& b) {
                for (int y = 0; y < a.getHeight(); ++y)
                    for (int x = 0; x < a.getWidth(); ++x)
                        if (a.getPixelAt (x, y) != b.getPixelAt (x, y))
                            return false;
                return true;
            };
            const auto tab = draw ("Open...\tCtrl+O", {}), column = draw ("Open...", "Ctrl+O"), label = draw ("Open...", {});
            check ("#405 the tab row is drawn as the key column row", same (tab, column));
            check ("#405 and its key is drawn (not dropped)", ! same (tab, label));
            // the label's own pixels: nothing right of the label but the key column at the right edge
            int rightmostInk = 0, labelEnd = 0;
            for (int x = 0; x < 360; ++x)
                for (int y = 0; y < 24; ++y)
                {
                    if (tab.getPixelAt (x, y).getAlpha() > 60)
                        rightmostInk = x;
                    if (label.getPixelAt (x, y).getAlpha() > 60)
                        labelEnd = x;
                }
            check ("#405 the key sits at the row's right edge, apart from the label", rightmostInk > 300 && labelEnd < 160,
                   juce::String (labelEnd) + " / " + juce::String (rightmostInk));
            int w = 0, h = 0, wLabel = 0;
            lf.getIdealPopupMenuItemSize ("Save new version\tCtrl+Alt+S", false, 0, w, h);
            lf.getIdealPopupMenuItemSize ("Save new version", false, 0, wLabel, h);
            check ("#405 a row's ideal width makes room for its key column", w > wLabel + 30, juce::String (w) + " vs " + juce::String (wLabel));
            if (shotPrefix.isNotEmpty())
            {
                // the File menu as it is drawn: every row, its keys right-aligned
                AudioEngine offline (false);
                MainComponent ui (offline, false);
                ui.setSize (1600, 900);
                const auto menu = ui.getMenuForSnapshot (0);
                const auto rows = menu.getNumItems();
                for (const auto scale : { 1.0f, 1.5f })
                {
                    const int width = 360, rowH = 24;
                    juce::Image im (juce::Image::ARGB, juce::roundToInt (width * scale), juce::roundToInt (rows * rowH * scale), true);
                    juce::Graphics g (im);
                    g.addTransform (juce::AffineTransform::scale (scale));
                    g.fillAll (juce::Colour (theme::menus::colours().background));
                    int y = 0;
                    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    {
                        const auto& item = it.getItem();
                        if (item.isSectionHeader)
                            lf.drawPopupMenuSectionHeader (g, { 0, y, width, rowH }, item.text);
                        else
                            lf.drawPopupMenuItem (g, { 0, y, width, rowH }, item.isSeparator, item.isEnabled, false, item.isTicked, item.subMenu != nullptr,
                                                  item.text, item.shortcutKeyDescription, nullptr, nullptr);
                        y += rowH;
                    }
                    juce::PNGImageFormat png;
                    const juce::File file (shotPrefix + (scale > 1.2f ? "-menu-file@150.png" : "-menu-file.png"));
                    file.deleteFile(); // (an output stream appends to a file that is there)
                    if (auto out = file.createOutputStream())
                        png.writeImageToStream (im, *out);
                }
            }
        }

        // ===== #417: switching layouts leaves no toolbar part over another ===================================================
        {
            const auto keepSecondary = toolbarextras::secondaryTime;
            toolbarextras::secondaryTime = true; // (the reporter's: the second time readout on)
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1920, 1000);
            const auto settle = [&] {
                for (int k = 0; k < 3; ++k)
                    offline.dispatchPendingMessages();
            };
            auto& second = ui.getSecondaryTimeForSnapshot();
            // every visible toolbar control that overlaps the readout (the menu bar and the toolbar's own background left out)
            const auto overlaps = [&] {
                juce::StringArray hits;
                if (! second.isVisible())
                    return hits;
                for (auto* c : ui.getChildren())
                    if (c != &second && c->isVisible() && c->getY() < 120 && c->getBounds().intersects (second.getBounds()) && c->getWidth() < 600)
                        hits.add (c->getComponentID().isNotEmpty() ? c->getComponentID() : c->getName());
                return hits;
            };
            juce::StringArray log417;
            bool clean = true;
            for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple, layoutstyle::Style::pattern, layoutstyle::Style::clipLaunch,
                                      layoutstyle::Style::pattern })
            {
                ui.setLayoutStyle (style);
                ui.resized();
                settle();
                const auto hits = overlaps();
                const auto name = juce::String (style == layoutstyle::Style::pattern ? "Pattern" : style == layoutstyle::Style::simple ? "Simple" : "Clip-launch");
                log417.add (name + ": readout " + (second.isVisible() ? "shown" : "hidden") + (hits.isEmpty() ? juce::String() : " over " + hits.joinIntoString (", ")));
                if (! hits.isEmpty() || (style != layoutstyle::Style::pattern && second.isVisible()))
                    clean = false;
            }
            check ("#417 Pattern -> Simple -> Pattern -> Clip-launch -> Pattern: the Pattern toolbar's second time readout only in the Pattern "
                   "layout, over no other control",
                   clean, log417.joinIntoString ("; "));
            toolbarextras::secondaryTime = keepSecondary;
            layoutstyle::setCurrent (keep.was);
        }

        // ===== #419: the output monitor's scope is steady while nothing plays =================================================
        {
            std::array<float, 1024> a {}, b {};
            a[100] = std::numeric_limits<float>::quiet_NaN();
            a[200] = std::numeric_limits<float>::infinity();
            a[300] = 3.0e-5f;   // (a noise floor under -80 dB)
            a[301] = 1.0e-39f;  // (a denormal)
            b[10] = -std::numeric_limits<float>::infinity();
            const auto level = toolbar::OutputMonitor::steadyScope (a, b);
            check ("#419 silence with a NaN, an infinity, a noise floor and denormals: the flat line (every sample 0)",
                   level <= toolbar::OutputMonitor::scopeVisible && std::all_of (a.begin(), a.end(), [] (float v) { return v == 0.0f; })
                       && std::all_of (b.begin(), b.end(), [] (float v) { return v == 0.0f; }));
            std::array<float, 1024> c {}, d {};
            c[5] = 0.5f;
            c[6] = std::numeric_limits<float>::quiet_NaN();
            const auto loud = toolbar::OutputMonitor::steadyScope (c, d);
            check ("#419 a real signal is kept, a NaN in it drawn as 0", loud == 0.5f && c[5] == 0.5f && c[6] == 0.0f);
        }

        // ===== #416: a toolbar button's word is never cut by rounding ========================================================
        {
            bool ok = true;
            juce::String worst;
            for (int i = 0; i < 400 && ok; ++i)
            {
                const auto x = 10.0f + (float) i * 0.137f, w = 20.0f + (float) (i % 37) * 0.29f;
                const auto box = IconButton::textBox ({ x, 4.0f, w, 20.0f });
                ok = (float) box.getRight() >= x + w && std::abs ((float) box.getX() - x) <= 0.5f;
                if (! ok)
                    worst = box.toString() + " for " + juce::String (x) + " + " + juce::String (w);
            }
            check ("#416 the text box reaches the text's right end and starts where it starts (400 fractional places)", ok, worst);
        }

        // ===== #418: the start page's templates in the user's order =========================================================
        {
            using namespace startpage;
            const std::vector<std::string> names { "LYNX demo song", "Default", "Empty", "Basic beat", "My template" };
            auto order = orderedEntries (names, {});
            check ("#418 no saved order: the list's own", order == std::vector<int> { 0, 1, 2, 3, 4 });
            auto saved = movedEntry (names, order, 4, 0);
            order = orderedEntries (names, saved);
            check ("#418 the user's template moved to the top", order == std::vector<int> { 4, 0, 1, 2, 3 } && saved.front() == "My template");
            // a new template (not in the saved order) goes after the user's order; a gone one is skipped
            auto more = names;
            more.insert (more.begin() + 2, "House");
            const auto withNew = orderedEntries (more, saved);
            check ("#418 a template added later comes after the saved ones", withNew.size() == 6 && more[(std::size_t) withNew[0]] == "My template"
                                                                              && more[(std::size_t) withNew.back()] == "House");
            // the card: a move as a drag or the row's menu makes it; the click opens the template the row shows
            startpageui::Host host;
            for (const auto& n : names)
                host.templates.push_back (juce::String (n));
            std::vector<std::string> stored;
            int opened = -1;
            host.saveOrder = [&stored] (const std::vector<std::string>& o) { stored = o; };
            host.newFromTemplate = [&opened] (int i) { opened = i; };
            auto card = startpageui::makeCard (host);
            startpageui::moveTemplateForSnapshot (*card, 4, 0);
            const auto rows = startpageui::templateRowsForSnapshot (*card);
            check ("#418 the card shows the moved template first and keeps the order", rows.size() == 5 && rows[0] == "My template" && rows[1] == "LYNX demo song"
                                                                                         && stored.size() == 5 && stored.front() == "My template",
                   rows.joinIntoString (", "));
        }

        // ===== #429: an on / off menu item keeps its name and shows the tick ===============================================
        {
            const auto keepPins = pinned::enabled;
            pinned::enabled = true;
            AudioEngine engine (false);
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 900);
            const auto pinItem = [&] (int track) {
                juce::String text = "(none)";
                bool ticked = false;
                bool twoNames = false;
                auto menu = playlist.trackMenuForSnapshot (track);
                for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                {
                    const auto& item = it.getItem();
                    if (item.text.startsWith (tr ("Pin to top")))
                    {
                        text = item.text;
                        ticked = item.isTicked;
                    }
                    if (item.text.containsIgnoreCase ("Unpin"))
                        twoNames = true;
                }
                return std::tuple<juce::String, bool, bool> { text, ticked, twoNames };
            };
            const auto [offText, offTick, offTwo] = pinItem (0);
            engine.editSong ([] (Song& s) {
                if (s.playlistTracks.empty())
                    s.playlistTracks.resize (1);
                s.playlistTracks[0].pinned = true;
            });
            engine.dispatchPendingMessages();
            const auto [onText, onTick, onTwo] = pinItem (0);
            check ("#429 the track menu: \"Pin to top\" keeps its name, ticked while the track is pinned (no \"Unpin...\" item)",
                   offText == tr ("Pin to top") && ! offTick && onText == tr ("Pin to top") && onTick && ! offTwo && ! onTwo,
                   "unpinned: \"" + offText + "\" tick " + juce::String ((int) offTick) + "; pinned: \"" + onText + "\" tick " + juce::String ((int) onTick));
            pinned::enabled = keepPins;
        }

        // ===== #428: every track header keeps its resize band ================================================================
        {
            const auto keepRoom = toolbarextras::headerRoom;
            toolbarextras::headerRoom = true; // (the I/O column under a linked header's first row: on by default)
            AudioEngine engine (false);
            engine.editSong ([] (Song& s) {
                s.linkTracksToMixer = true;
                trackmodes::addAudioTrack (s);
            });
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 1400, 900);
            playlist.setVisible (true);
            playlist.refreshViewOptions();
            juce::StringArray log428;
            bool everyRow = true;
            for (const auto height : { 30, 40, 53, 70, 100 })
            {
                playlist.setTrackHeightsForCheck ({ 0, 1 }, height);
                engine.dispatchPendingMessages();
                playlist.refreshViewOptions();
                for (const auto t : { 0, 1 })
                {
                    const auto h = playlist.heightOfForCheck (t);
                    const auto y = playlist.trackYForSnapshot (t) + h - 2; // (the bottom of the row: in its band)
                    int hits = 0, probes = 0;
                    for (int x = 8; x < playlist.headerWidthForSnapshot() - 40; x += 6, ++probes)
                        hits += playlist.dividerAtForCheck ({ x, y }) == t ? 1 : 0;
                    log428.add ("track " + juce::String (t) + " at " + juce::String (h) + " px: " + juce::String (hits) + " / " + juce::String (probes));
                    everyRow = everyRow && hits * 10 >= probes * 9; // (the whole bottom edge: a linked header's M is on its first row)
                }
            }
            check ("#428 a linked audio track's header (I/O column on) and the next track: the resize band along the whole bottom edge at every height", everyRow,
                   log428.joinIntoString ("; "));
            // the other states the reporter's header can be in: pinned to the top, an instrument track, the last row over the
            // Master / return rows
            const auto probe = [&] (int t) {
                const auto y = playlist.trackYForSnapshot (t) + playlist.heightOfForCheck (t) - 2;
                int hits = 0, probes = 0;
                for (int x = 8; x < playlist.headerWidthForSnapshot() - 40; x += 6, ++probes)
                    hits += playlist.dividerAtForCheck ({ x, y }) == t ? 1 : 0;
                return std::pair<int, int> { hits, probes };
            };
            const auto keepRows = mixerrows::shown;
            engine.editSong ([] (Song& s) {
                ChannelDef c;
                c.name = "bass";
                c.instrument = InstrumentKind::synth;
                trackmodes::addInstrumentTrack (s, c);
                if (s.playlistTracks.size() < 1)
                    s.playlistTracks.resize (1);
                s.playlistTracks[0].pinned = true; // (the audio track pinned to the top)
            });
            engine.dispatchPendingMessages();
            mixerrows::shown = true;
            playlist.setTrackHeightsForCheck ({ 0, 1, 2 }, 53);
            engine.dispatchPendingMessages();
            playlist.refreshViewOptions();
            juce::StringArray states;
            bool allStates = true;
            for (int t = 0; t < 3; ++t)
            {
                const auto [hits, probes] = probe (t);
                states.add ("track " + juce::String (t) + ": " + juce::String (hits) + " / " + juce::String (probes));
                allStates = allStates && hits * 10 >= probes * 9;
            }
            check ("#428 pinned, instrument track and the next rows with the Master / return rows shown: each keeps its band", allStates,
                   states.joinIntoString ("; "));
            mixerrows::shown = keepRows;

            // the reporter's header (#428 shot: "bass (3)", 53 px, the insert effects column "+ Add" at its right): a left
            // press on the band below the list starts the resize (it went to the list, under a resize cursor); a press on
            // a row of the list still goes to the list
            {
                playlist.setTrackHeightsForCheck ({ 0, 1, 2 }, 53);
                engine.dispatchPendingMessages();
                playlist.refreshViewOptions();
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
                int bandInList = 0, pressesResize = 0, pressesTried = 0, rowsKept = 0, rowsTried = 0, cursorLies = 0;
                for (int t = 0; t < 3; ++t)
                {
                    const auto h = playlist.heightOfForCheck (t);
                    const auto top = playlist.trackYForSnapshot (t);
                    for (int y = top + 2; y < top + h; ++y)
                        for (int x = 8; x < playlist.headerWidthForSnapshot(); x += 3)
                        {
                            const juce::Point<int> p { x, y };
                            const auto inList = playlist.inInsertsForCheck (t, p);
                            if (! inList)
                                continue;
                            const auto inBand = y >= top + h - trackhdr::resizeBand (h);
                            const auto onRow = playlist.onInsertRowForCheck (t, p);
                            const auto divider = playlist.dividerAtForCheck (p);
                            if (! inBand && ! onRow)
                                continue; // (above the band, below the rows: the list's own empty room)
                            if (inBand)
                            {
                                ++bandInList;
                                if ((onRow && divider >= 0) || (! onRow && divider != t))
                                    ++cursorLies;
                            }
                            if (x % 9 != 2 || y % 3 != 0)
                                continue;
                            const auto now = juce::Time::getCurrentTime();
                            const juce::MouseEvent down (source, p.toFloat(), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &playlist, &playlist, now, p.toFloat(), now, 1, false);
                            playlist.mouseDown (down);
                            if (onRow)
                            {
                                ++rowsTried;
                                rowsKept += playlist.resizingForCheck (t) ? 0 : 1;
                            }
                            else
                            {
                                ++pressesTried;
                                pressesResize += playlist.resizingForCheck (t) ? 1 : 0;
                            }
                            playlist.endResizeForCheck();
                        }
                }
                check ("#428 the insert effects column: a press on the band below its list resizes, a press on its rows stays theirs",
                       bandInList > 0 && pressesTried > 0 && pressesResize == pressesTried && rowsKept == rowsTried && cursorLies == 0,
                       juce::String (bandInList) + " band points in the column; presses below the list that resize " + juce::String (pressesResize)
                           + " / " + juce::String (pressesTried) + "; presses on its rows kept " + juce::String (rowsKept) + " / "
                           + juce::String (rowsTried) + "; points where the cursor and the press disagree " + juce::String (cursorLies));
            }
            toolbarextras::headerRoom = keepRoom;
        }

        // ===== #406: the templates folder =====================================================================================
        {
            const auto def = defaultTemplatesFolder();
            setTemplatesFolder ({});
            check ("#406 the default: Documents/LYNX/Templates", userTemplatesFolder() == def && def.getFullPathName().endsWith ("Templates")
                                                                     && def.getParentDirectory().getFileName() == "LYNX");
            const auto other = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190vm-tpl-" + juce::String (juce::Time::currentTimeMillis()));
            other.createDirectory();
            setTemplatesFolder (other.getFullPathName());
            check ("#406 a chosen folder is used", userTemplatesFolder() == other);
            setTemplatesFolder ("relative/path");
            check ("#406 a relative text falls back to the default", userTemplatesFolder() == def);
            setTemplatesFolder ({});
            check ("#406 Default goes back", userTemplatesFolder() == def && chosenTemplatesFolder().isEmpty());
            other.deleteRecursively();
        }

        // ===== #409: the ruler's time selection drag ==========================================================================
        {
            check ("#409 the extra is listed and off by default (FL's plain press sets the song position)",
                   ! extras::defaultOn ("playlist.timeSelectionDrag") && ! workflowextras::extraOn ("playlist.timeSelectionDrag").value_or (true));
            const auto run = [&] (bool extra, layoutstyle::Style style, int fromX, int toX, bool inside) {
                ruler::timeSelectionDrag() = extra;
                layoutstyle::setCurrent (style);
                AudioEngine engine (false);
                engine.editSong ([] (Song& s) {
                    s.loopStart = 4 * s.barTicks();
                    s.loopEnd = 8 * s.barTicks();
                });
                PlaylistComponent playlist (engine);
                playlist.setBounds (0, 0, 1400, 500);
                playlist.setVisible (true);
                playlist.setViewForSnapshot (60.0, 0, 0);
                const auto y = playlist.markerTagYForSnapshot() - 8;
                const auto bar = (double) engine.getSong().barTicks();
                const auto x0 = (int) std::lround (playlist.xOfTickForSnapshot (4 * bar)), x1 = (int) std::lround (playlist.xOfTickForSnapshot (8 * bar));
                const auto from = inside ? (x0 + x1) / 2 : fromX < 0 ? x1 - 1 : fromX;
                const auto to = from + (toX > 0 ? toX : 120);
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto mouse = [&] (int x, bool dragged) {
                    const auto t = juce::Time::getCurrentTime();
                    return juce::MouseEvent (source, juce::Point<float> ((float) x, (float) y), juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                             &playlist, &playlist, t, juce::Point<float> ((float) from, (float) y), t, 1, dragged);
                };
                playlist.mouseDown (mouse (from, false));
                playlist.mouseDrag (mouse ((from + to) / 2, true));
                playlist.mouseDrag (mouse (to, true));
                playlist.mouseUp (mouse (to, true));
                return std::pair<double, double> { engine.getSong().loopStart / bar, engine.getSong().loopEnd / bar };
            };
            const auto fmt = [] (std::pair<double, double> r) { return juce::String (r.first, 2) + " - " + juce::String (r.second, 2); };
            auto r = run (false, layoutstyle::Style::pattern, 0, 120, true);
            check ("#409 off, Pattern layout: a plain drag inside the selection leaves it (FL: song position)", r.first == 4.0 && r.second == 8.0, fmt (r));
            r = run (true, layoutstyle::Style::pattern, 0, 120, true);
            check ("#409 on: a plain drag inside moves it, its length kept (2 bars at 60 px a bar)", r.first == 6.0 && r.second == 10.0, fmt (r));
            r = run (true, layoutstyle::Style::pattern, -1, 120, false);
            check ("#409 on: its end edge makes it longer", r.first == 4.0 && r.second == 10.0, fmt (r));
            r = run (false, layoutstyle::Style::clipLaunch, 0, 120, true);
            check ("#409 the Clip-launch layout: always on", r.first == 6.0 && r.second == 10.0, fmt (r));
            ruler::timeSelectionDrag() = false;
            layoutstyle::setCurrent (keep.was);
        }

        // ===== #410: the Master / return rows: top or bottom, pinned or scrolling, row height =================================
        {
            mixerrows::shown = true;
            const auto place = [&] (bool top, bool pinnedRows, int scroll) {
                mixerrows::atTop = top;
                mixerrows::pinned = pinnedRows;
                AudioEngine engine (false);
                PlaylistComponent playlist (engine);
                playlist.setBounds (0, 0, 1400, 700);
                playlist.setVisible (true);
                playlist.refreshViewOptions();
                if (scroll > 0)
                    playlist.scrollTracksForCheck (scroll);
                auto* rows = playlist.getMixerRowsForSnapshot();
                struct Got { juce::Rectangle<int> bounds; int tracksTop, firstTrackY, gridBottom, offset; bool visible; };
                return Got { rows->getBounds(), playlist.tracksTopForSnapshot(), playlist.trackYForSnapshot (0), playlist.gridAreaForSnapshot().getBottom(),
                             rows->contentOffset(), rows->isVisible() };
            };
            auto g = place (false, true, 0);
            check ("#410 default (bottom, pinned): the section sits under the tracks, the grid ends above it",
                   g.visible && g.bounds.getBottom() == 700 && g.gridBottom == g.bounds.getY(), g.bounds.toString());
            g = place (true, true, 0);
            check ("#410 top, pinned: the section under the lanes, the tracks start under it, the grid reaches the bottom",
                   g.visible && g.bounds.getBottom() == g.tracksTop && g.firstTrackY == g.tracksTop && g.gridBottom == 700, g.bounds.toString());
            g = place (true, false, 0);
            check ("#410 top, unpinned: the section first in the scrolled content, the first track under it",
                   g.visible && g.bounds.getY() == g.tracksTop && g.firstTrackY == g.bounds.getBottom() && g.offset == 0, g.bounds.toString());
            g = place (true, false, 30);
            check ("#410 top, unpinned, scrolled 30 px: the section scrolls away with the tracks", g.visible && g.offset == 30 && g.bounds.getY() == g.tracksTop
                                                                                                  && g.firstTrackY == g.tracksTop + g.bounds.getHeight(),
                   g.bounds.toString() + " offset " + juce::String (g.offset));
            g = place (false, false, 0);
            check ("#410 bottom, unpinned: after the last track (out of view at the top of a long song), the grid reaches the bottom",
                   g.gridBottom == 700 && (! g.visible || g.bounds.getY() >= g.tracksTop), g.bounds.toString());
            mixerrows::rowHeight = 72;
            mixerrows::atTop = false;
            mixerrows::pinned = true;
            {
                AudioEngine engine (false);
                PlaylistComponent playlist (engine);
                playlist.setBounds (0, 0, 1400, 700);
                playlist.refreshViewOptions();
                auto* rows = playlist.getMixerRowsForSnapshot();
                check ("#410 the rows' height: 72 px rows", rows->rowArea (0).getHeight() == 72 && rows->contentHeight() == MixerRowsView::dividerHeight + 72 * (int) rows->insertsShown().size(),
                       juce::String (rows->rowArea (0).getHeight()));
                if (shotPrefix.isNotEmpty())
                    for (const auto top : { false, true })
                    {
                        mixerrows::atTop = top;
                        mixerrows::rowHeight = 48;
                        playlist.refreshViewOptions();
                        for (const auto scale : { 1.0f, 1.5f })
                        {
                            const auto area = juce::Rectangle<int> (0, 0, 1400, 700);
                            const auto im = playlist.createComponentSnapshot (area, true, scale);
                            juce::PNGImageFormat png;
                            const juce::File file (shotPrefix + (top ? "-mixerrows-top" : "-mixerrows-bottom") + (scale > 1.2f ? "@150.png" : ".png"));
                            file.deleteFile();
                            if (auto out = file.createOutputStream())
                                png.writeImageToStream (im, *out);
                        }
                    }
            }
        }

        // ===== #415: the Playlist's "+" menu opens at once ====================================================================
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            for (int k = 0; k < 3; ++k)
                offline.dispatchPendingMessages();
            auto& playlist = ui.getPlaylistForSnapshot();
            double buildMs = 0.0, paintMs = 0.0, worstBuild = 0.0;
            int items = 0;
            for (int round = 0; round < 6; ++round)
            {
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                auto menu = playlist.addTrackMenuForCheck();
                const auto t1 = juce::Time::getMillisecondCounterHiRes();
                items = menu.getNumItems();
                // the rows as the menu window paints them (every row of the top level)
                juce::Image im (juce::Image::ARGB, 300, juce::jmax (24, items * 24), true);
                {
                    juce::Graphics g (im);
                    auto& lf = juce::LookAndFeel::getDefaultLookAndFeel();
                    int y = 0;
                    for (juce::PopupMenu::MenuItemIterator it (menu); it.next(); y += 24)
                    {
                        const auto& item = it.getItem();
                        int w = 0, h = 0;
                        lf.getIdealPopupMenuItemSize (item.text, item.isSeparator, 0, w, h);
                        if (item.isSectionHeader)
                            lf.drawPopupMenuSectionHeader (g, { 0, y, 300, 24 }, item.text);
                        else
                            lf.drawPopupMenuItem (g, { 0, y, 300, 24 }, item.isSeparator, item.isEnabled, false, item.isTicked, item.subMenu != nullptr, item.text,
                                                  item.shortcutKeyDescription, item.image.get(), nullptr);
                    }
                }
                const auto t2 = juce::Time::getMillisecondCounterHiRes();
                if (round > 0) // (the first: caches)
                {
                    buildMs += (t1 - t0) / 5.0;
                    paintMs += (t2 - t1) / 5.0;
                    worstBuild = juce::jmax (worstBuild, t1 - t0);
                }
            }
            log << "     #415 the + menu: " << items << " rows, built in " << juce::String (buildMs, 2) << " ms (worst " << juce::String (worstBuild, 2)
                << " ms), its rows measured and drawn in " << juce::String (paintMs, 2) << " ms\n";
            {
                // where the time goes (each part 3 times, the mean)
                const auto timed = [] (std::function<void()> f) {
                    const auto t0 = juce::Time::getMillisecondCounterHiRes();
                    for (int k = 0; k < 3; ++k)
                        f();
                    return (juce::Time::getMillisecondCounterHiRes() - t0) / 3.0;
                };
                const auto entriesMs = timed ([&] { (void) quickpick::generatorEntries (offline, true); });
                const auto generatorMenuMs = timed ([&] {
                    juce::PopupMenu m;
                    quickpick::addGeneratorMenu (m, offline, [] (ChannelDef) {}, nullptr, nullptr, nullptr);
                });
                const auto viewItemsMs = timed ([&] {
                    juce::PopupMenu m;
                    quickpick::addFolderViewItems (m, offline);
                });
                log << "     #415 parts: generatorEntries " << juce::String (entriesMs, 2) << " ms, addGeneratorMenu " << juce::String (generatorMenuMs, 2)
                    << " ms, addFolderViewItems " << juce::String (viewItemsMs, 2) << " ms, " << offline.getPluginHost().getKnownPlugins().getNumTypes()
                    << " known plugins\n";
            }
            check ("#415 the Playlist's + menu builds in under 30 ms after the first time", worstBuild < 30.0, juce::String (worstBuild, 1) + " ms");
#if JUCE_LINUX
            // the cause: JUCE fix 58 (#337) gave every new opaque X window LYNX's dark background, which the X server showed
            // as soon as a menu window was mapped, until its first paint. A menu window is made without one again (what is
            // under it shows until it paints, as before 0.1.33); other new windows keep it
            if (auto* display = juce::lynxX11Display(); display != nullptr && juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr)
            {
                const auto settle = [] (int ms) {
                    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                    while (juce::Time::getMillisecondCounter() < end)
                    {
                        for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                        juce::Thread::sleep (5);
                    }
                };
                struct Fill final : juce::Component
                {
                    juce::Colour colour;
                    void paint (juce::Graphics& g) override { g.fillAll (colour); }
                };
                const auto area = juce::Rectangle<int> (120, 120, 400, 400);
                Fill under;
                under.colour = juce::Colours::red;
                under.setOpaque (true);
                under.setBounds (area);
                under.addToDesktop (0);
                under.setVisible (true);
                const auto before = juce::lynxX11WindowBackground;
                const auto bg = (long) (theme::colour::bg1.getARGB() & 0xffffff);
                // (round 193b2) the screen itself, read all the time in a square the menu covers: the menu came without a dark
                // frame, but at its closing the X server filled what it had covered with the dark background of the window
                // under it (6 to 23 ms, no compositor); one pixel read once at the opening could not see that
                const auto square = juce::Desktop::getInstance().getDisplays().logicalToPhysical (juce::Rectangle<int> (156, 156, 48, 80));
                xdndtest::ScreenWatch watch (square.getX(), square.getY(), square.getWidth(), square.getHeight());
                for (int k = 0; k < 60 && watch.now() != 0xff0000; ++k)
                    settle (50);
                const auto redUnder = watch.now() == 0xff0000;
                juce::PopupMenu menu;
                for (int i = 0; i < 6; ++i)
                    menu.addItem ("Row " + juce::String (i + 1), [] {});
                juce::uint32 during = 1;
                auto sawMenu = true;
                // (LYNX in front, simulated: run alone, no window of LYNX's is active here and the pointer is beside the red one,
                // so JUCE closes the menu by itself within 100 ms, as after a change to another program)
                const auto frontBefore = std::exchange (juce::lynxMenuForegroundOverride, 1);
                for (int round = 0; round < 5; ++round)
                {
                    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ 140, 140, 1, 1 }));
                    if (round == 0)
                        during = (juce::uint32) juce::lynxX11WindowBackground;
                    for (int k = 0; k < 100 && watch.now() == 0xff0000; ++k) // (its first paint may take longer on a busy machine)
                        settle (20);
                    settle (100);
                    sawMenu = sawMenu && watch.now() != 0xff0000;
                    juce::PopupMenu::dismissAllActiveMenus();
                    for (int k = 0; k < 100 && watch.now() != 0xff0000; ++k)
                        settle (20);
                    settle (100);
                }
                juce::lynxMenuForegroundOverride = frontBefore;
                // the window under it grows: its picture stays until the new one is there
                const auto growAt = (int) watch.stop().size();
                const auto dark = [bg] (const std::vector<xdndtest::ScreenWatch::Look>& looks, double& longest) {
                    int n = 0;
                    for (std::size_t k = 0; k < looks.size(); ++k)
                        if (looks[k].colour == bg)
                        {
                            ++n;
                            if (k + 1 < looks.size())
                                longest = juce::jmax (longest, looks[k + 1].atMs - looks[k].atMs);
                        }
                    return n;
                };
                // (the first look is before the red window is there: its own first showing has the dark background, #337)
                auto looks = watch.stop();
                while (! looks.empty() && looks.front().colour != 0xff0000)
                    looks.erase (looks.begin());
                double longest = 0;
                const auto flashes = dark (looks, longest);
                check ("#415 a menu opens and closes without a dark flash, every frame looked at (5 times, over red)", redUnder && sawMenu && looks.size() >= 10 && flashes == 0,
                       juce::String (watch.looks()) + " looks, " + juce::String (growAt) + " changes, dark " + juce::String (flashes) + " times, " + juce::String (longest, 1) + " ms at most"
                           + (redUnder ? "" : ", no red under it") + (sawMenu ? "" : ", no menu seen"));
                check ("#415 new windows get LYNX's background again once the menu is up (fix 58 for the others)",
                       during == 0 && juce::lynxX11WindowBackground == before && before != 0);
                {
                    xdndtest::ScreenWatch grow (square.getX(), square.getY(), square.getWidth(), square.getHeight());
                    for (int k = 1; k <= 6; ++k)
                    {
                        under.setSize (area.getWidth() + 20 * k, area.getHeight() + 12 * k);
                        settle (60);
                    }
                    const auto grown = grow.stop();
                    double ms = 0;
                    const auto times = dark (grown, ms);
                    check ("#415 a window that grows doesn't turn dark at each step", grow.looks() > 50 && times == 0,
                           juce::String (grow.looks()) + " looks, dark " + juce::String (times) + " times, " + juce::String (ms, 1) + " ms at most");
                }
                {
                    // #337 stays: a window shown for the first time, and one hidden and shown again, is LYNX's background
                    // until its paint, not the screen under it (no message is dispatched before the probe, so no paint)
                    Fill top;
                    top.colour = juce::Colours::blue;
                    top.setOpaque (true);
                    top.setBounds (area);
                    top.addToDesktop (0);
                    const auto shown = [&] {
                        top.setVisible (true);
                        auto window = (unsigned long) (juce::pointer_sized_uint) top.getPeer()->getNativeHandle();
                        xdndtest::waitViewable (display, window, 3000);
                        const auto pixel = xdndtest::probePixel (display, window, 20, 20);
                        settle (200); // (painted)
                        return pixel;
                    };
                    const auto first = shown();
                    top.setVisible (false);
                    settle (100);
                    const auto again = shown();
                    check ("#337 a window hidden and shown again has LYNX's background until its paint, as at its first showing", first == bg && again == bg,
                           "first #" + juce::String::toHexString ((int) first) + ", again #" + juce::String::toHexString ((int) again));
                    top.removeFromDesktop();
                }
                under.removeFromDesktop();
                settle (100);
            }
#endif
        }

        // ===== #413: Customize is not modal; Pinned actions › Add... pins the row picked ===================================
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            for (int k = 0; k < 3; ++k)
                offline.dispatchPendingMessages();
            const auto modalBefore = juce::Component::getNumCurrentlyModalComponents();
            ui.showCustomizeForSnapshot (1);
            for (int k = 0; k < 3; ++k)
                offline.dispatchPendingMessages();
            auto* panel = ui.customizeForSnapshot();
            auto* window = panel != nullptr ? panel->findParentComponentOfClass<juce::DocumentWindow>() : nullptr;
            check ("#413 Customize opens in its own window, not modal (the main window keeps its keys and mouse)",
                   window != nullptr && window->isOnDesktop() && juce::Component::getNumCurrentlyModalComponents() == modalBefore && ! window->isCurrentlyModal(),
                   juce::String (juce::Component::getNumCurrentlyModalComponents()) + " modal");
            // Add...'s palette: picking a row pins it, without running it
            ui.showActionSearchForCheck (true);
            auto* palette = dynamic_cast<ActionSearchOverlay*> (ui.actionSearchForCheck());
            juce::String picked;
            bool pinnedNow = false;
            if (palette != nullptr)
            {
                palette->setQueryAndSelectForCheck ("Metronome", 0);
                picked = juce::String (palette->selectedId());
                const auto ran = palette->runSelected();
                pinnedNow = ran && ui.isPinnedForCheck (palette->selectedId().empty() ? picked.toStdString() : palette->selectedId());
                pinnedNow = pinnedNow || (ran && ui.isPinnedForCheck (picked.toStdString()));
            }
            check ("#413 the palette from Add... pins the action picked (Enter)", palette != nullptr && pinnedNow, picked);
            if (window != nullptr)
                closeToolWindowOf (*panel);
            for (int k = 0; k < 3; ++k)
                offline.dispatchPendingMessages();
        }

        // ===== #412: Ctrl+B / C / V / Z on the Playlist's clips; Live's Ctrl+D =================================================
        {
            for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::clipLaunch })
            {
                AudioEngine offline (false);
                MainComponent ui (offline, false);
                ui.setSize (1600, 900);
                ui.setLayoutStyle (style);
                const auto settle = [&] {
                    for (int k = 0; k < 3; ++k)
                        offline.dispatchPendingMessages();
                };
                offline.editSong ([] (Song& s) {
                    s.playlist.clear();
                    Clip c;
                    c.pattern = 0;
                    c.track = 0;
                    c.start = 0;
                    c.length = s.barTicks();
                    s.playlist.push_back (c);
                });
                settle();
                ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
                settle();
                ui.workspaceForTest().activate (workspace::Panel::playlist);
                settle();
                auto& playlist = ui.getPlaylistForSnapshot();
                playlist.selectClipsForSnapshot ({ 0 });
                const auto clips = [&] { return (int) offline.getSong().playlist.size(); };
                const auto ctrl = juce::ModifierKeys::commandModifier;
                const auto name = juce::String (style == layoutstyle::Style::pattern ? "Pattern layout" : "Clip-launch layout");
                if (style == layoutstyle::Style::pattern)
                {
                    ui.keyPressed (juce::KeyPress ('B', ctrl, 0));
                    settle();
                    check ("#412 " + name + ": Ctrl+B duplicates the selected clip to the right", clips() == 2
                               && offline.getSong().playlist[1].start == offline.getSong().barTicks(), juce::String (clips()));
                    ui.keyPressed (juce::KeyPress ('Z', ctrl, 0));
                    settle();
                    check ("#412 " + name + ": Ctrl+Z undoes it", clips() == 1, juce::String (clips()));
                    playlist.selectClipsForSnapshot ({ 0 });
                    ui.keyPressed (juce::KeyPress ('C', ctrl, 0));
                    settle();
                    ui.keyPressed (juce::KeyPress ('V', ctrl, 0));
                    settle();
                    check ("#412 " + name + ": Ctrl+C, Ctrl+V pastes a copy", clips() == 2, juce::String (clips()));
                    playlist.selectClipsForSnapshot ({ 0 });
                    ui.keyPressed (juce::KeyPress ('D', ctrl, 0));
                    settle();
                    check ("#412 " + name + ": Ctrl+D deselects (FL)", playlist.clipSelectionForTests().empty() && clips() == 2);
                }
                else
                {
                    ui.keyPressed (juce::KeyPress ('D', ctrl, 0));
                    settle();
                    check ("#412 " + name + ": Ctrl+D duplicates the selected clip (Live)", clips() == 2, juce::String (clips()));
                    ui.keyPressed (juce::KeyPress ('Z', ctrl, 0));
                    settle();
                    check ("#412 " + name + ": Ctrl+Z undoes it", clips() == 1, juce::String (clips()));
                }
            }
            layoutstyle::setCurrent (keep.was);
        }
        return result;
    }
