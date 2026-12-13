    // Round 190xm, part "pins" (see Round190xmCheck.inc). Included in the app class of Main.cpp.
    // #424 clip gain as key-map actions, #449 Start page and #453 Manage shortcuts as actions, #425 a pin shows its
    // shortcut, #430 a pin's colour, #438 a pin flashes when it runs (and Manage shortcuts' pin is lit while its window is
    // open), #458 pin pages. Shots: the pins' row with shortcuts, colours, the flash mid-way, pages, the pin's menu and
    // the Set color menu, at 100 % and 150 %. Every menu and box it opens is closed again.
    void round190xmPins (Xm190Kit& kit)
    {
        using namespace lynx;
#if JUCE_LINUX || JUCE_WINDOWS
        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1600, 900);
        Xm190Kit::settle (80);
        auto& bar = ui.pinnedBarForSnapshot();
        const auto layoutWas = ui.getToolbarLayoutForSnapshot();
        const auto keysWas = ui.keyMapForCheck();
        const auto langWas = i18n::current();
        const auto setLayout = [&ui] (std::function<void (toolbarlayout::Layout&)> change) {
            auto l = ui.getToolbarLayoutForSnapshot();
            change (l);
            ui.setToolbarLayoutForSnapshot (l);
            Xm190Kit::settle (40);
            ui.refreshPinStatesForSnapshot();
            Xm190Kit::settle (20);
        };
        const auto barArea = [&ui, &bar] { return bar.getBounds().expanded (4, 2).getIntersection (ui.getLocalBounds()); };

        // ===== #424: Set clip gain... / Reset clip gain on the selected audio clips =========================================
        {
            offline.editSong ([] (Song& s) {
                for (int i = 0; i < 3; ++i)
                {
                    Clip c;
                    c.kind = i < 2 ? ClipKind::audio : ClipKind::pattern;
                    c.track = i;
                    c.start = 0;
                    c.length = 384;
                    c.gain = i == 0 ? 0.25f : 2.0f;
                    s.playlist.push_back (c);
                }
            });
            Xm190Kit::settle (30);
            auto& pl = ui.getPlaylistForSnapshot();
            const auto first = (int) offline.getSong().playlist.size() - 3;
            kit.check ("#424 both actions are in the key map (bindable, pinnable)",
                       keys::findAction ("playlist.clipGainSet") != nullptr && keys::findAction ("playlist.clipGainReset") != nullptr
                           && ui.resolvePaletteEntry ("playlist.clipGainSet").run != nullptr);
            pl.selectClipsForSnapshot ({});
            ui.runActionForSnapshot ("playlist.clipGainReset");
            Xm190Kit::settle (20);
            kit.check ("#424 nothing selected: nothing changes", std::abs (offline.getSong().playlist[(std::size_t) first].gain - 0.25f) < 1.0e-6f);
            pl.selectClipsForSnapshot ({ first, first + 1, first + 2 });
            ui.runActionForSnapshot ("playlist.clipGainReset");
            Xm190Kit::settle (20);
            const auto& list = offline.getSong().playlist;
            kit.check ("#424 Reset clip gain: the selected audio clips back to 0 dB",
                       std::abs (list[(std::size_t) first].gain - 1.0f) < 1.0e-5f && std::abs (list[(std::size_t) first + 1].gain - 1.0f) < 1.0e-5f);
            offline.editSong ([first] (Song& s) { s.playlist[(std::size_t) first].gain = 0.5f; });
            Xm190Kit::settle (20);
            ui.runActionForSnapshot ("playlist.clipGainSet");
            Xm190Kit::settle (40);
            auto* box = dynamic_cast<juce::AlertWindow*> (pl.clipGainBoxForCheck());
            kit.check ("#424 Set clip gain... opens the gain handle's Type in value box", box != nullptr && box->isCurrentlyModal());
            if (box != nullptr)
            {
                kit.check ("#424 ... starting at 0 dB when the clips' gains differ", box->getTextEditorContents ("value") == "0.00", box->getTextEditorContents ("value"));
                if (kit.shots.isNotEmpty())
                    kit.snap (*box, {}, "clipgain-box");
                if (auto* editor = box->getTextEditor ("value"))
                    editor->setText ("-6");
                box->exitModalState (1);
                Xm190Kit::settle (40);
            }
            const auto want = clipops::clipGainFromDb (-6.0);
            kit.check ("#424 the typed -6 dB lands on every selected audio clip",
                       std::abs (list[(std::size_t) first].gain - want) < 1.0e-4f && std::abs (list[(std::size_t) first + 1].gain - want) < 1.0e-4f,
                       juce::String (list[(std::size_t) first].gain, 4));
            kit.check ("#424 a pattern clip keeps its gain", std::abs (list[(std::size_t) first + 2].gain - 2.0f) < 1.0e-6f);
            const auto menu = pl.gainMenu (first);
            bool typeIn = false;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                typeIn = typeIn || it.getItem().text.startsWith (tr ("Type in value..."));
            kit.check ("#424 the gain handle's menu still has Type in value...", typeIn);
            pl.selectClipsForSnapshot ({});
            Xm190Kit::closeModals();
        }

        // ===== #449 / #453: Start page and Manage shortcuts as actions (again: closes them) ================================
        {
            kit.check ("#449 #453 both are key-map actions", keys::findAction ("view.startPage") != nullptr && keys::findAction ("view.shortcutManager") != nullptr);
            ui.runActionForSnapshot ("view.startPage");
            Xm190Kit::settle (60);
            kit.check ("#449 the action shows the Start page", ui.isStartPageShowing());
            kit.check ("#449 ... its pin would be lit", ui.resolvePaletteEntry ("view.startPage").entry.state == tr ("on").toStdString());
            ui.runActionForSnapshot ("view.startPage");
            Xm190Kit::settle (60);
            kit.check ("#449 pressed again it closes it", ! ui.isStartPageShowing() && ui.setupOverlayForTest() == nullptr);

            ui.pinActionForSnapshot ("view.shortcutManager", tr ("Manage shortcuts (press again to close)"));
            Xm190Kit::settle (40);
            const auto stateOf = [&ui] (const std::string& id) { return ui.resolvePaletteEntry (id).entry.state; };
            kit.check ("#453 closed: the pin is not lit", stateOf ("view.shortcutManager") != tr ("on").toStdString());
            ui.runActionForSnapshot ("view.shortcutManager");
            Xm190Kit::settle (80);
            auto* window = findToolWindow ("shortcuts");
            kit.check ("#453 the action opens Manage shortcuts", window != nullptr);
            kit.check ("#438 while it is open its pin is lit", stateOf ("view.shortcutManager") == tr ("on").toStdString());
            const auto menuPin = std::string ("menu:Options > Manage shortcuts...");
            const auto viaMenu = ui.resolvePaletteEntry (menuPin);
            kit.check ("#438 a pin of the menu item Options › Manage shortcuts... is lit too",
                       viaMenu.run != nullptr && viaMenu.entry.state == tr ("on").toStdString(), juce::String::fromUTF8 (viaMenu.entry.state.c_str()));
            // the menu item again: the same window comes to the front (it was closed and opened again: the flicker)
            if (viaMenu.run != nullptr)
                viaMenu.run();
            Xm190Kit::settle (80);
            kit.check ("#438 run again from its menu item: the same window, not a new one", findToolWindow ("shortcuts") == window && window != nullptr);
            ui.runActionForSnapshot ("view.shortcutManager");
            Xm190Kit::settle (80);
            kit.check ("#453 the action pressed again closes it", findToolWindow ("shortcuts") == nullptr);
            kit.check ("#438 and the pin is no longer lit", stateOf ("view.shortcutManager") != tr ("on").toStdString());
            closeAllToolWindows();
            Xm190Kit::settle (40);
        }

        // ===== #425 / #430 / #438: shortcuts, colours, the flash ===========================================================
        {
            setLayout ([] (toolbarlayout::Layout& l) { l.pins.clear(); l.pinPages = 1; l.pinPage = 0; l.pinPageNames.clear(); l.pinKeys = true; });
            ui.keyMapForCheck().setChords ("playlist.splitAtPlayhead", { keys::Chord { 'C', keys::alt } });
            ui.keyMapForCheck().setChords ("playlist.loopHalve", { keys::Chord { 'H', (std::uint8_t) (keys::ctrl | keys::alt | keys::shift) } });
            ui.pinActionForSnapshot ("playlist.splitAtPlayhead", "Cut at playhead.");
            ui.pinActionForSnapshot ("playlist.loopHalve", "Halve the loop");
            ui.pinActionForSnapshot ("view.mixer", tr ("Mixer"));
            ui.pinActionForSnapshot ("view.shortcutManager", "Manage shortcuts...");
            ui.pinActionForSnapshot ("extra:playlist.wheelZones", "Wheel zones");
            Xm190Kit::settle (40);
            ui.refreshPinStatesForSnapshot();
            Xm190Kit::settle (20);
            kit.check ("#425 the pins show in their row", bar.isVisible() && bar.hasPins() && bar.firstHidden() < 0,
                       juce::String (bar.isVisible() ? "visible" : "hidden") + ", first hidden " + juce::String (bar.firstHidden()));
            kit.check ("#425 a pin with a shortcut shows it (Alt+C)", bar.keyShownForCheck (0) && bar.keyShownForCheck (1));
            kit.check ("#425 ... a pin without one shows none", ! bar.keyShownForCheck (4));
            // the text fits: the shortcut's room is its whole text, the chips stay apart and inside the row
            bool fits = true;
            for (int c = 0; c + 1 < 5; ++c)
                fits = fits && bar.chipBounds (c).getRight() < bar.chipBounds (c + 1).getX() && bar.chipBounds (c + 1).getRight() <= bar.getWidth();
            kit.check ("#425 the chips with their shortcuts stay apart, inside the row", fits);
            kit.check ("#425 a caption's whole key fits (Alt+C, Ctrl+Shift+Alt+H: no letter cut)", bar.keyRoomForCheck (0) && bar.keyRoomForCheck (1));
            kit.snap (ui, barArea(), "pins-keys");
            setLayout ([] (toolbarlayout::Layout& l) { l.pinKeys = false; });
            kit.check ("#425 the bar's menu › Show their shortcuts off: none shows", ! bar.keyShownForCheck (0));
            setLayout ([] (toolbarlayout::Layout& l) { l.pinKeys = true; });

            // #430: colours (and back to none)
            setLayout ([] (toolbarlayout::Layout& l) {
                if (l.pins.size() >= 5)
                {
                    l.pins[0].colour = 0xff3a7bd5u;
                    l.pins[2].colour = 0xff4caf50u;
                    l.pins[3].colour = 0xffe5b33au;
                }
            });
            kit.check ("#430 the colours are kept with the pins", ui.getToolbarLayoutForSnapshot().pins[0].colour == 0xff3a7bd5u
                                                                    && toolbarlayout::pinsFromString (toolbarlayout::pinsToString (ui.getToolbarLayoutForSnapshot().pins))[3].colour == 0xffe5b33au);
            kit.snap (ui, barArea(), "pins-colours");
            ui.showPinMenuForCheck (0);
            Xm190Kit::settle (80);
            if (auto* shown = juce::Component::getCurrentlyModalComponent())
                kit.snap (*shown, {}, "pin-menu");
            Xm190Kit::closeModals();
            {
                auto colours = ui::colourMenu (0xff3a7bd5u, [] (std::uint32_t) {}, {});
                bool none = false;
                for (juce::PopupMenu::MenuItemIterator it (colours); it.next();)
                    none = none || it.getItem().text == tr ("Default");
                kit.check ("#430 Set color offers Default (no colour) and the palette", none);
                colours.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ 200, 200, 1, 1 }));
                Xm190Kit::settle (80);
                if (auto* shown = juce::Component::getCurrentlyModalComponent())
                    kit.snap (*shown, {}, "pin-set-color");
                Xm190Kit::closeModals();
            }

            // #438: a one-shot action flashes the accent and fades in about a second
            kit.check ("#438 nothing flashes before a run", bar.flashLevelForCheck (1) == 0.0f);
            ui.runPinForCheck (1); // (Halve the loop: no loop, nothing changes)
            kit.check ("#438 a run lights the chip", bar.flashLevelForCheck (1) > 0.8f);
            Xm190Kit::settle (350);
            const auto mid = bar.flashLevelForCheck (1);
            kit.check ("#438 ... it fades", mid > 0.2f && mid < 0.8f, juce::String (mid, 2));
            kit.snap (ui, barArea(), "pins-flash");
            Xm190Kit::settle (900);
            kit.check ("#438 ... and is gone after about a second", bar.flashLevelForCheck (1) == 0.0f);

            // the long labels of German and Russian: the shortcuts and names still fit (nothing clipped)
            for (const auto* lang : { "de", "ru" })
            {
                i18n::apply (lang);
                setLayout ([] (toolbarlayout::Layout& l) {
                    for (auto& p : l.pins)
                        if (const auto* a = keys::findAction (p.id))
                            p.name = tr (a->description).toStdString();
                });
                ui.refreshPinStatesForSnapshot();
                Xm190Kit::settle (30);
                bool ok = true;
                for (int c = 0; c < 5; ++c)
                    if (const auto r = bar.chipBounds (c); ! r.isEmpty())
                        ok = ok && r.getRight() <= bar.getWidth() && (c == 0 || bar.chipBounds (c - 1).getRight() < r.getX());
                kit.check (juce::String ("#425 ") + lang + ": the chips fit the row or go to the » (none overlaps)", ok);
                kit.snap (ui, barArea(), juce::String ("pins-keys-") + lang);
            }
            i18n::apply (langWas);
        }

        // ===== #458: pin pages ==============================================================================================
        {
            setLayout ([] (toolbarlayout::Layout& l) {
                l.pins.clear();
                const char* ids[] = { "view.mixer", "view.channelRack", "view.playlist", "view.pianoRoll", "view.browser", "playlist.splitAtPlayhead", "playlist.loopHalve",
                                      "playlist.loopDouble", "edit.undo", "edit.redo" };
                for (int i = 0; i < 10; ++i)
                {
                    toolbarlayout::Pin p { ids[i], "Pin " + std::to_string (i + 1) + (i % 3 == 0 ? " with a longer name" : ""), true };
                    p.page = i < 4 ? 0 : i < 7 ? 1 : 2;
                    p.colour = i == 5 ? 0xff9c27b0u : 0u;
                    l.pins.push_back (p);
                }
                l.pinPages = 3;
                l.pinPage = 0;
                l.setPinPageName (1, "Mixing");
            });
            kit.check ("#458 three pages: the page control shows", bar.pageControlWidth() > 0 && ! bar.pagePartBounds (-11).isEmpty() && ! bar.pagePartBounds (-102).isEmpty());
            kit.check ("#458 the bar shows the first page's pins only", bar.pinIndexOf (3) == 3 && bar.chipBounds (4).isEmpty());
            kit.check ("#458 the chips end before the page control", bar.chipBounds (3).getRight() < bar.pagePartBounds (-10).getX());
            kit.snap (ui, barArea(), "pins-pages-1");
            const auto click = [&bar] (juce::Rectangle<int> r, bool right = false) {
                const auto mods = juce::ModifierKeys (right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier);
                bar.mouseDown (Xm190Kit::event (bar, r.getCentre(), mods));
                bar.mouseUp (Xm190Kit::event (bar, r.getCentre(), mods));
                Xm190Kit::settle (40);
            };
            click (bar.pagePartBounds (-11));
            kit.check ("#458 the right arrow: page 2", ui.getToolbarLayoutForSnapshot().shownPinPage() == 1 && bar.pinIndexOf (0) == 4);
            kit.snap (ui, barArea(), "pins-pages-2");
            click (bar.pagePartBounds (-102));
            kit.check ("#458 a page's number: that page", ui.getToolbarLayoutForSnapshot().shownPinPage() == 2 && bar.pinIndexOf (0) == 7);
            click (bar.pagePartBounds (-11));
            kit.check ("#458 past the last page: round to the first", ui.getToolbarLayoutForSnapshot().shownPinPage() == 0);
            ui.runActionForSnapshot ("view.pinPagePrevious");
            Xm190Kit::settle (30);
            kit.check ("#458 the key-map action Previous page: the last page", ui.getToolbarLayoutForSnapshot().shownPinPage() == 2);
            ui.runActionForSnapshot ("view.pinPageNext");
            Xm190Kit::settle (30);
            kit.check ("#458 ... Next page: the first again", ui.getToolbarLayoutForSnapshot().shownPinPage() == 0);
            // a pin dropped on another page's number goes to that page
            {
                const auto from = bar.chipBounds (0).getCentre(), to = bar.pagePartBounds (-101).getCentre();
                const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                const auto drag = [&bar, from, left] (juce::Point<int> p) { // (an event that remembers where the press was)
                    const auto now = juce::Time::getCurrentTime();
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &bar, &bar, now,
                                             from.toFloat(), now, 1, false);
                };
                bar.mouseDown (Xm190Kit::event (bar, from, left));
                bar.mouseDrag (drag (from.translated (12, 0)));
                bar.mouseDrag (drag (to));
                bar.mouseUp (drag (to));
                Xm190Kit::settle (40);
                const auto& l = ui.getToolbarLayoutForSnapshot();
                kit.check ("#458 a pin dragged onto page 2's number moves to page 2", l.pins[0].page == 1 && l.pinsOnPage (0).size() == 3);
            }
            // the pages' menu: New page, Rename, Delete; the pin's menu: Move to page
            {
                const auto menu = ui.pinPagesMenuForCheck();
                juce::StringArray texts;
                for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                    texts.add (it.getItem().text);
                kit.check ("#458 the pages menu: the pages, New page, Rename this page..., Delete, Show their shortcuts",
                           texts.contains (tr ("New page")) && texts.contains (tr ("Rename this page...")) && texts.contains (tr ("Show their shortcuts"))
                               && texts.joinIntoString ("|").contains ("Mixing"),
                           texts.joinIntoString (" | "));
            }
            kit.check ("#458 the pages and names are saved with the toolbar (the layout's text)",
                       toolbarlayout::fromString (toolbarlayout::toString (ui.getToolbarLayoutForSnapshot())).pinPageCount() == 3
                           && toolbarlayout::fromString (toolbarlayout::toString (ui.getToolbarLayoutForSnapshot())).pinPageName (1) == "Mixing");
            // the bar's right-click on the page control opens the pages' menu
            click (bar.pagePartBounds (-10), true);
            if (auto* shown = juce::Component::getCurrentlyModalComponent())
                kit.snap (*shown, {}, "pin-pages-menu");
            kit.check ("#458 a right-click on the page control opens the pages' menu", juce::Component::getCurrentlyModalComponent() != nullptr);
            Xm190Kit::closeModals();
            // narrow: a page that does not fit keeps the » for its last pins
            // (the bar itself made narrow: on Windows the main window keeps a minimum width, so a 400 px window still fit page 1;
            //  the bar's own width is what the rule reads, on every platform)
            ui.setSize (400, 900);
            Xm190Kit::settle (60);
            if (bar.firstHidden() < 0)
                bar.setSize (juce::jmin (bar.getWidth(), 300), bar.getHeight());
            kit.check ("#458 narrow window: the page control stays, the page's last pins go to the »", bar.pageControlWidth() > 0 && bar.firstHidden() >= 0,
                       "first hidden " + juce::String (bar.firstHidden()) + ", bar " + juce::String (bar.getWidth()) + " px");
            kit.snap (ui, barArea(), "pins-pages-narrow");
            ui.setSize (1600, 900);
            Xm190Kit::settle (40);
            // the Pinned actions panel (two rows) with pages
            setLayout ([] (toolbarlayout::Layout& l) { l.setShown (toolbarlayout::Group::pinned, true); });
            kit.check ("#458 the Pinned actions panel shows the page control too", ! bar.isShowing() || bar.pageControlWidth() == 40);
            if (bar.isShowing())
                kit.snap (ui, ui.getToolbarBoundsForSnapshot(), "pins-panel-pages");
        }

        Xm190Kit::closeModals();
        closeAllToolWindows();
        ui.keyMapForCheck() = keysWas;
        ui.setToolbarLayoutForSnapshot (layoutWas);
        Xm190Kit::settle (40);
#else
        juce::ignoreUnused (kit);
#endif
    }
