    // Round 190vm (0.1.34 UI round, part 1): the app's side of #405 (menu keys in the key column) and #412 (Ctrl+B / C / V / Z
    // on the Playlist's clips, Live's Ctrl+D in the Clip-launch layout). Included in the app class of Main.cpp;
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
            ~Keep() { layoutstyle::setCurrent (was); }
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
                    if (auto out = juce::File (shotPrefix + (scale > 1.2f ? "-menu-file@150.png" : "-menu-file.png")).createOutputStream())
                        png.writeImageToStream (im, *out);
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
                settle (400);
                const auto before = juce::lynxX11WindowBackground;
                juce::PopupMenu menu;
                for (int i = 0; i < 6; ++i)
                    menu.addItem ("Row " + juce::String (i + 1), [] {});
                std::set<juce::ComponentPeer*> peers;
                for (int i = 0; i < juce::ComponentPeer::getNumPeers(); ++i)
                    peers.insert (juce::ComponentPeer::getPeer (i));
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ 140, 140, 1, 1 }));
                long pixel = -2;
                for (int i = 0; i < juce::ComponentPeer::getNumPeers(); ++i)
                    if (auto* p = juce::ComponentPeer::getPeer (i); peers.count (p) == 0 && p->getComponent().isVisible())
                        pixel = xdndtest::probePixel (display, (unsigned long) (juce::pointer_sized_uint) p->getNativeHandle(), 10, 10);
                const auto during = juce::lynxX11WindowBackground;
                juce::PopupMenu::dismissAllActiveMenus();
                settle (300);
                const auto bg = (long) (theme::colour::bg1.getARGB() & 0xffffff);
                check ("#415 a new menu window shows no dark background before its first paint (what is under it: red)", pixel == 0xff0000 && pixel != bg,
                       "#" + juce::String::toHexString ((int) pixel));
                check ("#415 new windows get LYNX's background again once the menu is up (fix 58 for the others)",
                       during == 0 && juce::lynxX11WindowBackground == before && before != 0);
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
