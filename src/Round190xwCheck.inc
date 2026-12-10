    // Round 190xw (0.1.35 batch B8, the layout model: FL surfaces kept out of the Simple and Clip-launch layouts, a first
    // step for a new song, the Clip-launch view kept with the project under Live's names; and round 190xt's UI leftovers:
    // FL's Captionize on channel windows, the Plugin manager's double-click, FPC's tension drag). Included in the app class
    // of Main.cpp; --round190xwtest <report> [<shot prefix>] and --selftest "round190xw". Opens no dialog or menu on
    // screen. Shots (with a prefix): <prefix>-<name>.png and @150.png.
    juce::String xwShots;
    void xwSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (xwShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (xwShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190xwCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        xwShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel); // (LYNX's look in the shots: the channel window's title)
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&").removeCharacters (juce::String::charToString (1)); };
        const auto has = [&plain] (const juce::PopupMenu& menu, const juce::String& text, bool deep) {
            for (juce::PopupMenu::MenuItemIterator it (menu, deep); it.next();)
                if (plain (it.getItem().text) == text)
                    return true;
            return false;
        };
        const auto itemCount = [] (const juce::PopupMenu& menu) {
            int n = 0;
            for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
                if (! it.getItem().isSeparator && ! it.getItem().isSectionHeader)
                    ++n;
            return n;
        };

        // ---- the Simple save status after an import (B8 "Nothing to save yet")
        check ("an imported song says where it came from", MainComponent::simpleSaveStatusText (false, false, 0, 1000, "beat.flp") == tr ("Opened from {0}", { "beat.flp" }));
        check ("a new song still says Nothing to save yet", MainComponent::simpleSaveStatusText (false, false, 0, 1000) == tr ("Nothing to save yet"),
               MainComponent::simpleSaveStatusText (false, false, 0, 1000));

        // ---- the Clip-launch view in the project file (Live keeps a set's Session / Arrangement view)
        {
            ProjectFile::WindowLayout layout;
            layout.style = 1;
            layout.clipLaunchView = 1;
            const auto json = ProjectFile::withWindowLayout ("{\n  \"format\": 1\n}", layout);
            check ("the project file keeps the Clip-launch view", json.contains ("\"clipLaunchView\": \"session\"") && ProjectFile::windowLayoutOf (juce::JSON::parse (json)).clipLaunchView == 1, json);
            layout.clipLaunchView = 2;
            check ("Arrangement too", ProjectFile::windowLayoutOf (juce::JSON::parse (ProjectFile::withWindowLayout ("{\n  \"format\": 1\n}", layout))).clipLaunchView == 2);
            check ("an older project has none", ProjectFile::windowLayoutOf (juce::JSON::parse ("{\n  \"format\": 1\n}")).clipLaunchView == -1);
        }
        // ---- a Live set's own view (SelectedDocumentViewInMainWindow: 1 Session, 0 Arrangement; Live 12 on screen)
        {
            const auto write = [] (const juce::String& value) {
                auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("xw-view", ".als");
                juce::MemoryOutputStream raw;
                {
                    juce::GZIPCompressorOutputStream gz (raw, 9, juce::GZIPCompressorOutputStream::windowBitsGZIP);
                    juce::String xml = "<?xml version=\"1.0\"?>\n<Ableton><LiveSet>";
                    for (int i = 0; i < 40000; ++i) // (past one read chunk: the element sits near the end)
                        xml << "<Pad Value=\"" << i << "\" />";
                    xml << "<SelectedDocumentViewInMainWindow Value=\"" << value << "\" /></LiveSet></Ableton>";
                    gz.writeText (xml, false, false, nullptr);
                }
                file.replaceWithData (raw.getData(), raw.getDataSize());
                return file;
            };
            const auto session = write ("1"), arrangement = write ("0");
            check ("a Live set saved in Session opens in Session", MainComponent::alsSavedViewForCheck (session) == 1);
            check ("one saved in Arrangement opens in Arrangement", MainComponent::alsSavedViewForCheck (arrangement) == 2);
            session.deleteFile();
            arrangement.deleteFile();
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the window part skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto layoutBefore = layoutstyle::current();
        const auto shortBefore = layoutstyle::shortToolSets;
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1400, 820);
            const auto pump = [&] {
                for (int k = 0; k < 4; ++k)
                    offline.dispatchPendingMessages();
                settle (40);
            };
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            offline.setSong (song);
            const auto to = [&] (layoutstyle::Style style) {
                layoutstyle::setCurrent (style);
                ui.setLayoutStyle (style);
                pump();
            };
            to (layoutstyle::Style::pattern);
            const auto patternNames = ui.getMenuNamesForSnapshot();
            check ("the Pattern layout keeps FL's Patterns menu", patternNames.contains (tr ("Patterns")), patternNames.joinIntoString ("|"));
            auto& tools = ui.getPlaylistForSnapshot().toolStripForCheck();
            check ("the Pattern layout shows FL's whole tool strip", ! tools.isCompact());
            check ("its snap box follows FL's Main", grid::mainText().startsWith (tr ("Main: {0}", { "" }).trim()), grid::mainText());
            ui.showDesktopForSnapshot (false);
            pump();
            xwSnap (ui, { 0, 0, 1400, 140 }, "pattern-top");

            to (layoutstyle::Style::simple);
            auto names = ui.getMenuNamesForSnapshot();
            check ("the Simple layout has no Patterns menu", ! names.contains (tr ("Patterns")) && names.contains (tr ("Edit")) && names.contains (tr ("View")), names.joinIntoString ("|"));
            {
                // the menu after Edit is View's (the bar's indexes skip the hidden menu)
                const auto view = names.indexOf (tr ("View"));
                const auto menu = ui.menuForCheck (view, names[view]);
                check ("the bar's View opens View's menu", view >= 0 && itemCount (menu) > 3 && ! has (menu, tr ("Split by channel"), true));
            }
            check ("the Simple layout shows a short tool set", tools.isCompact());
            check ("Snap, not FL's Main", grid::mainText().startsWith (tr ("Snap: {0}", { "" }).trim()), grid::mainText());
            {
                juce::String boxText;
                std::function<void (juce::Component&)> scan = [&] (juce::Component& c) {
                    if (auto* box = dynamic_cast<juce::ComboBox*> (&c); box != nullptr && (box->getText().startsWith ("Main") || box->getText().startsWith ("Snap")))
                        boxText << box->getText() << " [" << (box->isShowing() ? "shown " : "hidden ") << box->getItemText (0) << " / "
                                << box->getParentComponent()->getName() << "] ";
                    for (auto* child : c.getChildren())
                        scan (*child);
                };
                scan (ui.getPlaylistForSnapshot());
                check ("the Playlist's snap box says Snap", boxText.startsWith (tr ("Snap: {0}", { "" }).trim()), boxText);
            }
            {
                const auto more = tools.moreToolsMenu();
                check ("More tools lists every tool", itemCount (more) >= (int) tools.toolList().size() + 1, juce::String (itemCount (more)));
                check ("and the way back to the whole strip", has (more, tr ("Show every tool on the toolbar"), false));
            }
            {
                auto s = offline.getSong();
                simpletracks::Request request;
                request.kind = simpletracks::Kind::voice; // (no channel needed)
                const auto added = simpletracks::addTrack (s, request);
                offline.setSong (s);
                pump();
                const auto menu = ui.getPlaylistForSnapshot().trackMenuForCheck (juce::jmax (0, added.track));
                check ("a Simple track for the menu check", added.ok());
                check ("the Simple track menu is short", itemCount (menu) <= 14, juce::String (itemCount (menu)));
                check ("FL's whole menu under More", has (menu, tr ("More"), false));
            }
            xwSnap (ui, { 0, 0, 1400, 140 }, "simple-top");
            layoutstyle::shortToolSets = false;
            ui.getPlaylistForSnapshot().refreshViewOptions();
            pump();
            check ("the extra off: the whole strip in Simple too", ! tools.isCompact());
            layoutstyle::shortToolSets = true;
            ui.getPlaylistForSnapshot().refreshViewOptions();
            pump();

            to (layoutstyle::Style::clipLaunch);
            names = ui.getMenuNamesForSnapshot();
            check ("the Clip-launch layout has no Patterns menu", ! names.contains (tr ("Patterns")), names.joinIntoString ("|"));
            check ("the Clip-launch layout shows a short tool set", tools.isCompact());
            {
                const auto& t = offline.getSong().playlistTracks;
                const auto linked = std::count_if (t.begin(), t.end(), [] (const PlaylistTrack& p) { return p.mode != PlaylistTrackMode::unassigned; });
                check ("a new song switched to Clip-launch gets a mixer strip per column", linked >= 4, juce::String ((int) linked));
            }
            // (round 190y0, part A2: a new song opens in Session, as Live's new set; was LYNX's Both)
            check ("a new song opens in Live's Session view", ui.shownGridViewForCheck() == PlaylistArea::GridView::grid && ui.projectGridViewForCheck() == -1);
            check ("the panel says Session (Live's name)", ui.playlistTitleForCheck() == "Session", ui.playlistTitleForCheck());
            ui.setClipGridView (PlaylistArea::GridView::beside);
            pump();
            check ("Both picked: the panel says Arrangement", ui.playlistTitleForCheck() == "Arrangement", ui.playlistTitleForCheck());
            ui.setClipGridView (PlaylistArea::GridView::grid);
            pump();
            check ("Session picked: the panel says Session", ui.playlistTitleForCheck() == "Session", ui.playlistTitleForCheck());
            check ("the project keeps it", ui.currentWindowLayout().clipLaunchView == 1);
            xwSnap (ui, {}, "cliplaunch-session");
            to (layoutstyle::Style::pattern);
            check ("the Pattern layout's panel is FL's Playlist", ui.playlistTitleForCheck() == "Playlist", ui.playlistTitleForCheck());
            to (layoutstyle::Style::clipLaunch);
            check ("back in Clip-launch: Session again (not forced to Both)", ui.shownGridViewForCheck() == PlaylistArea::GridView::grid);
            {
                ProjectFile::WindowLayout layout = ui.currentWindowLayout();
                layout.clipLaunchView = 2;
                ui.applyProjectWindowLayout (layout);
                pump();
                check ("a project saved in Arrangement opens in Arrangement", ui.shownGridViewForCheck() == PlaylistArea::GridView::song && ui.projectGridViewForCheck() == 2);
            }
            ui.startNewProjectForSnapshot (Song::makeDefault());
            pump();
            check ("File > New: no view of its own yet (Session, round 190y0)", ui.projectGridViewForCheck() == -1 && ui.shownGridViewForCheck() == PlaylistArea::GridView::grid);
            to (layoutstyle::Style::pattern);
        }

        // ---- FL's Captionize on a channel window (FL 2026 on screen: "-" hint "Captionize", right edge kept)
        {
            AudioEngine engine (false);
            engine.setSong (Song::makeDefault());
            if (auto window = makeChannelWindowForShot (engine, 0, 0))
            {
                window->setBounds (100, 100, juce::jmax (300, window->getWidth()), juce::jmax (200, window->getHeight()));
                const auto before = window->getBounds();
                xwSnap (*window, { 0, 0, window->getWidth(), 40 }, "channel-whole-title");
                const auto on = pressChannelCaptionize (*window);
                const auto small = window->getBounds();
                check ("Captionize leaves the caption alone", on == std::optional<bool> (true) && small.getHeight() < 60 && small.getWidth() < before.getWidth(),
                       small.toString() + " from " + before.toString());
                check ("its right edge stays", small.getRight() == before.getRight() && small.getY() == before.getY());
                xwSnap (*window, {}, "channel-captionized");
                const auto off = pressChannelCaptionize (*window);
                check ("the same button gives the whole window back", off == std::optional<bool> (false) && window->getBounds() == before, window->getBounds().toString());
            }
            else
                check ("a channel window for the Captionize check", false);
        }
        layoutstyle::shortToolSets = shortBefore;
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
