    // Round 190vl (yannikthegenius, LYNX 0.1.33, Linux AppImage): #401 and #403, a crash a moment after using the second time
    // readout's menus or showing / hiding the Playlist's Master row. Both crash reports (and ~30 more from other Linux users
    // of 0.1.33) are one stack overflow: QuickTipWindow::getDesktopScaleFactor <-> Component::getApproximateScaleFactorForComponent,
    // as soon as the pointer went onto a quick tip's bubble (X11 gives the bubble's window the pointer's moves; the bubble
    // sits under the control the pointer just left). #402: the About window shorter than its text drew the last lines under
    // the buttons. Through the real components; the readout and Master row paths of the two reports are run too (menus,
    // the row on / off with undo / redo, the layouts, a save and a reload). Included in the app class of Main.cpp;
    // --round190vltest <report> [--round190vlshot <prefix>] and --selftest "round190vl".
    juce::String round190vlCheck (juce::String& log, const juce::String& shotPrefix = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // ---- #402: the dialogs' rule (core/DialogRules.h), no window needed
        {
            const auto fits = dialogrules::scrollArea (45, 500, 500), shorter = dialogrules::scrollArea (45, 500, 163), none = dialogrules::scrollArea (45, 500, 50);
            check ("402 rule: parts that fit don't scroll; shorter, they scroll between the title row and the buttons",
                   ! fits.scrolls() && shorter.scrolls() && shorter.top == 45 && shorter.height == 118 && shorter.contentHeight == 455 && ! none.scrolls());
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (shotPrefix);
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
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (30);
        };
        const auto findId = [] (juce::Component& root, const juce::String& id) {
            std::function<juce::Component*(juce::Component&)> find = [&] (juce::Component& c) -> juce::Component* {
                if (c.getComponentID() == id)
                    return &c;
                for (auto* child : c.getChildren())
                    if (auto* f = find (*child))
                        return f;
                return nullptr;
            };
            return find (root);
        };
        const auto shoot = [&shotPrefix] (juce::Component& c, const juce::String& name) {
            if (shotPrefix.isEmpty())
                return;
            const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
            juce::File file (shotPrefix + "-" + name + ".png");
            file.deleteFile();
            if (auto out = file.createOutputStream())
                juce::PNGImageFormat().writeImageToStream (image, *out);
        };
        const auto paintsOk = [] (juce::Component& c) {
            const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
            return image.isValid();
        };

        // ---- #401 / #403: the pointer on a quick tip's bubble (the crash of both reports)
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr)
        {
            juce::DocumentWindow window ("round190vl tip", juce::Colours::black, juce::DocumentWindow::closeButton);
            window.setUsingNativeTitleBar (true);
            juce::Component control;
            control.setSize (180, 40);
            ui::setQuickTip (control, "Second time readout (LYNX)");
            window.setContentNonOwned (&control, true);
            window.setTopLeftPosition (60, 60);
            window.setVisible (true);
            settle (30);
            {
                ui::QuickTipWindow tip;
                const auto at = control.getScreenBounds();
                // (no message loop between: a tip shown by hand is hidden by the tooltip timer as soon as the real pointer is over
                // no LYNX component, e.g. on another monitor or another app, which a local Windows run hit)
                tip.displayTip ({ at.getCentreX(), at.getBottom() + 4 }, "Second time readout (LYNX)");
                check ("401 the bubble is a window of its own", tip.isOnDesktop() && tip.getPeer() != nullptr);
                const auto good = [] (float s) { return std::isfinite (s) && s > 0.0f && s < 16.0f; };
                const auto own = tip.scaleForPointerOn (&tip);
                check ("401 the bubble's scale with the pointer on the bubble itself: the last good one (was an endless loop)", good (own), juce::String (own, 3));
                if (window.getPeer() != nullptr) // (the loop shows the bubble again whenever the timer hid it)
                {
                    auto onBubble = false, scalesOk = true;
                    const auto move = [] (juce::ComponentPeer& peer, juce::Point<float> p) {
                        peer.handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, p, {}, juce::MouseInputSource::defaultPressure,
                                               juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
                    };
                    for (int i = 0; i < 40; ++i)
                    {
                        // (the pointer on the bubble hides it: shown again, and its window asked for each time)
                        if (! tip.isOnDesktop())
                            tip.displayTip ({ at.getCentreX(), at.getBottom() + 4 }, "Second time readout (LYNX)");
                        // X11's path: the bubble's window gets the pointer's move (windowIgnoresMouseClicks drops only the clicks)
                        if (auto* tipPeer = tip.getPeer())
                        {
                            move (*tipPeer, tip.getLocalBounds().getCentre().toFloat() * tip.getDesktopScaleFactor());
                            onBubble = onBubble || juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse() == &tip;
                            scalesOk = scalesOk && good (tip.getDesktopScaleFactor());
                        }
                        if (auto* windowPeer = window.getPeer())
                            move (*windowPeer, windowPeer->globalToLocal (control.getScreenBounds().getCentre().toFloat() * juce::Desktop::getInstance().getGlobalScaleFactor()));
                        scalesOk = scalesOk && good (tip.getDesktopScaleFactor());
                        if (i % 8 == 0)
                            settle (5);
                    }
#if JUCE_LINUX || JUCE_BSD
                    // (X11 gives the bubble's window the pointer: the component under the mouse is the bubble, the crash's path)
                    const auto reached = onBubble;
#else
                    // (Windows' and macOS' bubble windows let the pointer through: it never is the component under the mouse)
                    const auto reached = true;
#endif
                    check ("401/403 the pointer onto the bubble and back 40 times (the crash's path): no loop, the scale stays sane", reached && scalesOk,
                           reached ? juce::String (onBubble ? "the pointer reached the bubble" : "the pointer passes through the bubble on this system")
                                   : juce::String ("the pointer never reached the bubble"));
                    if (auto* windowPeer = window.getPeer())
                        move (*windowPeer, { -50.0f, -50.0f });
                }
                tip.hideTip();
                settle (20);
            }
            window.setVisible (false);
            window.clearContentComponent();
            settle (20);
        }
        else
            log << "skip the bubble part: no display\n";

        const auto layoutBefore = layoutstyle::current();
        const auto secondaryBefore = workflowextras::extraOn ("toolbar.secondaryTime").value_or (false);
        const auto unitBefore = toolbarextras::secondaryUnit;
        const auto rowsBefore = workflowextras::extraOn ("playlist.mixerRows").value_or (false);
        const auto masterBefore = mixerrows::masterShown, returnsBefore = mixerrows::returnsShown;
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        struct Ui
        {
            AudioEngine engine { false };
            std::unique_ptr<MainComponent> main;
        };
        const auto makeUi = [&] (Ui& u) {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            u.engine.setSong (Song::makeDefault());
            u.main = std::make_unique<MainComponent> (u.engine, false);
            u.main->setSize (1600, 900);
            closeModals();
        };
        const auto runMenu = [] (const juce::PopupMenu& menu, const std::function<void()>& after) {
            int n = 0;
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
            {
                const auto& item = it.getItem();
                if (item.action != nullptr && item.isEnabled)
                {
                    item.action();
                    ++n;
                    after();
                }
            }
            return n;
        };

        // ---- #401's steps: the second time readout on, left and right clicks, every unit and back to None, many times
        {
            Ui u;
            makeUi (u);
            workflowextras::setExtra ("toolbar.secondaryTime", true);
            if (workflowextras::onChanged)
                workflowextras::onChanged();
            settle (20);
            auto& main = u.main->getTimeDisplayForSnapshot();
            auto& second = u.main->getSecondaryTimeForSnapshot();
            check ("401 the second readout shows in the Pattern toolbar (or its overflow menu)", second.isVisible() || u.main->secondaryInOverflowForSnapshot());
            const auto click = [&] (juce::Component& c, bool right) {
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                const auto p = c.getLocalBounds().getCentre().toFloat();
                const juce::ModifierKeys mods (right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier);
                const juce::MouseEvent e (source, p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p, now, 1, false);
                c.mouseUp (e);
            };
            auto texts = true;
            int items = 0;
            for (int round = 0; round < 6; ++round)
            {
                for (int k = 0; k < 4; ++k)
                {
                    click (second, false); // (the next unit)
                    second.update();
                    texts = texts && second.textForSnapshot().isNotEmpty();
                }
                click (second, true); // (the right-click menu, shown and closed)
                settle (5);
                closeModals();
                items += runMenu (main.secondaryUnitMenu(), [&] {
                    if (! toolbarextras::secondaryTime) // ("None" turns the readout off: on again through a unit)
                        workflowextras::setExtra ("toolbar.secondaryTime", true);
                    if (workflowextras::onChanged)
                        workflowextras::onChanged();
                    second.update();
                    texts = texts && second.textForSnapshot().isNotEmpty();
                });
                items += runMenu (main.buildMenu(), [&] { // (the main display's menu: its modes, SMPTE rates, the submenu)
                    if (! toolbarextras::secondaryTime)
                        workflowextras::setExtra ("toolbar.secondaryTime", true);
                    main.update();
                    second.update();
                    texts = texts && second.textForSnapshot().isNotEmpty() && main.textForSnapshot().isNotEmpty();
                });
                u.main->setSize (round % 2 == 0 ? 1000 : 1600, 900); // (narrow: the readout goes into the » menu)
                if (round % 2 == 0)
                    juce::ignoreUnused (u.main->makeToolbarOverflowMenuForSnapshot()); // (the » menu builds its own readout)
                settle (5);
            }
            check ("401 left clicks, the right-click menu and every unit item 6 times, wide and narrow: the readouts keep their text",
                   texts && items >= 6 * 6, juce::String (items) + " items run");
            check ("401 the toolbar paints", paintsOk (*u.main));
            closeModals();
        }

        // ---- #403's steps: the Master row on and off many times, with undo / redo, the layouts, a save and a reload
        {
            Ui u;
            makeUi (u);
            auto& playlist = u.main->getPlaylistForSnapshot();
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-round190vl-" + juce::String (juce::Time::currentTimeMillis()));
            folder.createDirectory();
            auto sane = true;
            juce::String why;
            const auto rowsOk = [&] (const char* where) {
                const auto* rows = playlist.getMixerRowsForSnapshot();
                const auto& song = u.engine.getSong();
                auto ok = rows != nullptr;
                if (rows != nullptr)
                    for (const auto insert : rows->insertsShown())
                        ok = ok && insert >= 0 && insert < (int) song.mixer.size();
                if (! ok && why.isEmpty())
                    why = where;
                sane = sane && ok;
            };
            for (int i = 0; i < 48; ++i)
            {
                workflowextras::setExtra ("playlist.mixerRows", i % 2 == 0);
                if (i % 6 == 3)
                    mixerrows::masterShown = ! mixerrows::masterShown;
                if (i % 10 == 7)
                    mixerrows::returnsShown = ! mixerrows::returnsShown;
                if (workflowextras::onChanged)
                    workflowextras::onChanged();
                // an edit the rows show, undone and redone (a send makes insert 2 a return)
                u.engine.editSong ([i] (Song& s) {
                    if (s.mixer.size() > 3)
                    {
                        s.mixer[0].muted = (i % 4) == 1;
                        s.mixer[1].sends.push_back ({ 2, 0.5f });
                    }
                });
                playlist.refreshViewOptions();
                rowsOk ("after an edit");
                u.main->undoForSnapshot();
                playlist.refreshViewOptions();
                rowsOk ("after undo");
                if (auto* rows = playlist.getMixerRowsForSnapshot())
                {
                    rows->step (0.0);
                    juce::ignoreUnused (rows->hintAt ({ 10, MixerRowsView::dividerHeight + 4 }));
                }
                u.main->redoForSnapshot();
                playlist.refreshViewOptions();
                rowsOk ("after redo");
                u.main->undoForSnapshot();
                if (i % 12 == 5) // the layouts: Clip-launch, Simple, back to the Pattern one
                {
                    u.main->setLayoutStyle (i % 24 == 5 ? layoutstyle::Style::clipLaunch : layoutstyle::Style::simple);
                    settle (10);
                    rowsOk ("in another layout");
                    u.main->setLayoutStyle (layoutstyle::Style::pattern);
                    settle (10);
                }
                if (i % 8 == 0)
                {
                    sane = sane && paintsOk (playlist);
                    settle (5);
                }
            }
            check ("403 the Master and return rows on / off 48 times with undo / redo and the layouts: the rows stay valid, it paints", sane, why);

            // a save with the rows on and one with them off: the same file (an extra changes no saved file); a reload shows the rows
            mixerrows::masterShown = mixerrows::returnsShown = true;
            juce::String error;
            workflowextras::setExtra ("playlist.mixerRows", true);
            if (workflowextras::onChanged)
                workflowextras::onChanged();
            const auto onFile = folder.getChildFile ("rows-on.lynx"), offFile = folder.getChildFile ("rows-off.lynx");
            const auto savedOn = ProjectFile::save (u.engine.getSong(), onFile, error);
            workflowextras::setExtra ("playlist.mixerRows", false);
            if (workflowextras::onChanged)
                workflowextras::onChanged();
            const auto savedOff = ProjectFile::save (u.engine.getSong(), offFile, error);
            check ("403 the rows on or off save the same project", savedOn && savedOff && onFile.loadFileAsString() == offFile.loadFileAsString(), error);
            workflowextras::setExtra ("playlist.mixerRows", true);
            if (workflowextras::onChanged)
                workflowextras::onChanged();
            auto loaded = ProjectFile::load (onFile, error);
            if (loaded)
            {
                u.engine.setSong (std::move (*loaded));
                playlist.refreshViewOptions();
                settle (20);
            }
            const auto* rows = playlist.getMixerRowsForSnapshot();
            check ("403 the reloaded project shows its Master row", loaded && rows != nullptr && rows->isVisible() && ! rows->insertsShown().empty()
                                                                     && rows->insertsShown().back() == 0, error);
            if (rows != nullptr && rows->isVisible())
                shoot (playlist, "master-row");
            // the Master hidden in a song without returns (an empty section with its switch on, saved): switched on again,
            // the Master row is back
            u.engine.setSong (Song::makeDefault());
            mixerrows::masterShown = false;
            workflowextras::setExtra ("playlist.mixerRows", false);
            workflowextras::setExtra ("playlist.mixerRows", true);
            playlist.refreshViewOptions();
            settle (10);
            check ("403 the rows switched on with the Master hidden and no return: the Master row comes back",
                   mixerrows::masterShown && rows != nullptr && rows->isVisible() && rows->insertsShown() == std::vector<int> { 0 });
            workflowextras::setExtra ("playlist.mixerRows", false);
            folder.deleteRecursively();
            closeModals();
        }

        // ---- #402: About (and the other LYNX dialogs, and a JUCE message box on LYNX's frame) at small heights
        {
            const auto dialogOk = [&] (juce::AlertWindow& w, const juce::String& name, std::function<juce::Component*()> lastPart) {
                auto* d = dynamic_cast<ui::dialog::Dialog*> (&w);
                auto* a = dynamic_cast<ui::dialog::Alert*> (&w);
                const auto scrolls = [&] { return d != nullptr ? d->contentScrolls() : a != nullptr && a->contentScrolls(); };
                auto* scroller = d != nullptr ? &d->contentScroller() : a != nullptr ? &a->contentScroller() : nullptr;
                const auto full = w.getHeight();
                const auto before = lastPart != nullptr && lastPart() != nullptr ? lastPart()->getBounds() : juce::Rectangle<int>();
                check ("402 " + name + " at its full height: nothing scrolls", ! scrolls(), juce::String (full) + " px");
                for (const auto h : { full - 1, 420, 300, 219, 160, 128 })
                {
                    if (h >= full)
                        continue;
                    w.setSize (w.getWidth(), h);
                    const auto label = "402 " + name + " at " + juce::String (h) + " px";
                    // the buttons: their own row at the bottom, under the scrolling area
                    auto buttonsOk = true;
                    int buttonsTop = h;
                    for (auto* c : w.getChildren())
                        if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->isVisible())
                        {
                            buttonsTop = juce::jmin (buttonsTop, b->getY());
                            buttonsOk = buttonsOk && b->getBottom() <= h && b->getY() >= ui::dialog::titleRowHeight;
                        }
                    const auto area = scroller != nullptr ? scroller->getBounds() : juce::Rectangle<int>();
                    check (label + ": the parts scroll above the buttons, which stay whole", scrolls() && buttonsOk && ! area.isEmpty() && area.getBottom() <= buttonsTop
                                                                                               && area.getY() >= ui::dialog::titleRowHeight,
                           "area " + area.toString() + ", buttons from y " + juce::String (buttonsTop));
                    if (scroller != nullptr && scroller->getViewedComponent() != nullptr)
                    {
                        auto* content = scroller->getViewedComponent();
                        scroller->setViewPosition (0, content->getHeight());
                        const auto shownBottom = scroller->getViewPositionY() + scroller->getViewHeight();
                        auto* last = lastPart != nullptr ? lastPart() : nullptr;
                        check (label + ": scrolled to the end, the last line shows", shownBottom >= content->getHeight() - 2
                                                                                        && (last == nullptr || last->getParentComponent() == content
                                                                                            || content->isParentOf (last)),
                               juce::String (shownBottom) + " of " + juce::String (content->getHeight()));
                        scroller->setViewPosition (0, 0);
                    }
                    check (label + ": it paints", paintsOk (w));
                    if (h == 219)
                        shoot (w, name.toLowerCase().replace (" ", "-") + "-219");
                }
                w.setSize (w.getWidth(), full);
                const auto after = lastPart != nullptr && lastPart() != nullptr ? lastPart()->getBounds() : juce::Rectangle<int>();
                check ("402 " + name + " back at its full height: as before, nothing scrolls", ! scrolls() && after == before
                                                                                                    && (lastPart == nullptr || lastPart() == nullptr || lastPart()->getParentComponent() == &w),
                       before.toString() + " / " + after.toString());
            };
            {
                auto about = MainComponent::makeAboutWindow();
                shoot (*about, "about-full");
                dialogOk (*about, "About", [&] () -> juce::Component* {
                    auto* version = findId (*about, "about.version");
                    return version != nullptr ? version->getParentComponent() : nullptr; // (the body: logo and texts)
                });
                check ("402 About: Support and OK still answer", about->getNumChildComponents() > 0 && findId (*about, "about.support") != nullptr);
            }
            {
                auto support = support::makeSupportWindow();
                dialogOk (*support, "Support", nullptr);
            }
            {
                ui::dialog::Dialog confirm (juce::String ("Confirm"), 400, juce::MessageBoxIconType::QuestionIcon);
                confirm.setSentence (juce::String::repeatedString ("A long question for a small screen. ", 12));
                confirm.addDialogButton (juce::String ("Yes"), 1, true);
                confirm.addDialogButton (juce::String ("No"), 0, false, true);
                dialogOk (confirm, "Confirm", nullptr);
            }
            {
                ui::dialog::Alert alert (juce::String ("Plugin"), juce::String::repeatedString ("A message box with a long text. ", 16), juce::MessageBoxIconType::WarningIcon);
                alert.addTextEditor ("name", "x", juce::String ("Name"));
                alert.addButton (juce::String ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
                alert.addButton (juce::String ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
                dialogOk (alert, "Message box", [&] () -> juce::Component* { return alert.getTextEditor ("name"); });
                check ("402 message box: its field still answers", alert.getTextEditorContents ("name") == "x");
            }
        }

        // ---- #408: the "save changes?" question (toolbar Open project, File › New, a project dropped on the window): every answer, a second request while
        // it is open, the window closed while it is open (its answer then runs nothing)
        {
            const auto setEnv = [] (const char* name, const juce::String& value) {
 #if JUCE_WINDOWS
                _putenv_s (name, value.toRawUTF8());
 #else
                if (value.isEmpty())
                    unsetenv (name);
                else
                    setenv (name, value.toRawUTF8(), 1);
 #endif
            };
            const auto oldDialog = juce::SystemStats::getEnvironmentVariable ("LYNX_FILE_DIALOG", {});
            setEnv ("LYNX_FILE_DIALOG", "builtin"); // (JUCE's own chooser, answered below: no zenity / system dialog)
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-round190vl-q-" + juce::String (juce::Time::currentTimeMillis()));
            folder.createDirectory();
            const auto modals = [] { return juce::ModalComponentManager::getInstance()->getNumModalComponents(); };
            const auto edit = [] (Ui& u) { u.engine.editSong ([] (Song& s) { s.bpm = s.bpm == 130.0 ? 131.0 : 130.0; }); };
            auto allOk = true;
            juce::String why;
            const auto expect = [&] (bool ok, const juce::String& what) {
                if (! ok && why.isEmpty())
                    why = what;
                allOk = allOk && ok;
            };
            int k = 0;
            for (const auto* way : { "toolbar Open project", "File > New", "a dropped project" })
                for (const auto answer : { 0, 2, 1 }) // Cancel, Discard, Save
                {
                    Ui u;
                    makeUi (u);
                    const auto dropped = folder.getChildFile ("dropped" + juce::String (k) + ".lynx");
                    juce::String error;
                    ProjectFile::save (Song::makeDefault(), dropped, error);
                    edit (u);
                    const auto w = juce::String (way);
                    const auto ask = [&] {
                        if (w.startsWith ("toolbar"))
                            u.main->openButtonForCheck().triggerClick();
                        else if (w.startsWith ("File"))
                            u.main->newProjectForCheck();
                        else
                            u.main->openFileRequest (dropped);
                    };
                    ask();
                    settle (20);
                    auto* q = u.main->discardQuestionForCheck();
                    expect (q != nullptr && q->isCurrentlyModal(), w + ": the question opens");
                    const auto before = modals();
                    ask(); // (a second request while it is open: still one question)
                    settle (10);
                    expect (modals() == before && u.main->discardQuestionForCheck() == q, w + ": a second request stacks no second question");
                    if (answer == 1)
                        u.main->setSaveChoiceForCheck (folder.getChildFile ("saved" + juce::String (k) + ".lynx"));
                    if (q != nullptr)
                        q->exitModalState (answer);
                    settle (120);
                    u.main->finishPendingSave();
                    settle (30);
                    closeModals(); // (the Open chooser, a New project window: cancelled)
                    settle (30);
                    if (answer == 1)
                        expect (folder.getChildFile ("saved" + juce::String (k) + ".lynx").existsAsFile(), w + ": Save writes the project");
                    if (answer == 0)
                        expect (u.engine.isModified(), w + ": Cancel keeps the project as it is");
                    ++k;
                }
            check ("408 the question from the toolbar's Open project, File > New and a dropped project, answered Cancel / Discard / Save, asked twice", allOk, why);

            // round 191c (integration 6's item 5, monkey seed 3212): a second request while the question is open but not the
            // foremost modal (a window above it) still stacks no second question; the one question answers it
            {
                Ui u;
                makeUi (u);
                edit (u);
                u.main->newProjectForCheck();
                settle (20);
                juce::Component::SafePointer<juce::Component> q (u.main->discardQuestionForCheck());
                auto* above = new juce::AlertWindow ("191c", "above the question", juce::MessageBoxIconType::NoIcon);
                above->enterModalState (true, nullptr, true);
                settle (10);
                const auto notForemost = q != nullptr && ! q->isCurrentlyModal() && q->isCurrentlyModal (false);
                const auto before = modals();
                u.main->newProjectForCheck();
                u.main->chooseFileToOpenForCheck();
                settle (10);
                const auto one = modals() == before && u.main->discardQuestionForCheck() == q.getComponent();
                above->exitModalState (0);
                settle (20);
                if (q != nullptr)
                    q->exitModalState (0); // Cancel: nothing runs, the project stays as it is
                settle (60);
                const auto answered = q == nullptr && u.main->discardQuestionForCheck() == nullptr && u.engine.isModified();
                closeModals();
                check ("191c a popup above the discard question: a second and third request stack no second question; one answer ends it",
                       notForemost && one && answered,
                       juce::String (notForemost ? "" : "the question was not under the popup; ") + (one ? "" : "a second question window; ")
                           + (answered ? "" : "the question did not end with its answer"));
            }

            // the window closed while the question is open: the answer comes after it, and runs nothing
            {
                auto u = std::make_unique<Ui>();
                makeUi (*u);
                edit (*u);
                u->main->chooseFileToOpenForCheck();
                settle (20);
                juce::Component::SafePointer<juce::Component> q (u->main->discardQuestionForCheck());
                u->main.reset(); // (the window goes; the question stays up)
                settle (10);
                const auto open = q != nullptr && q->isCurrentlyModal();
                if (q != nullptr)
                    q->exitModalState (2); // Discard
                settle (60);
                const auto chooserOpened = modals() > 0;
                closeModals();
                check ("408 the window closed while the question is open: the answer afterwards runs nothing (no file chooser, no crash)", open && ! chooserOpened);
            }
            folder.deleteRecursively();
            setEnv ("LYNX_FILE_DIALOG", oldDialog);
            closeModals();
        }

        // the settings as they were
        workflowextras::setExtra ("toolbar.secondaryTime", secondaryBefore);
        toolbarextras::secondaryUnit = unitBefore;
        workflowextras::setExtra ("playlist.mixerRows", rowsBefore);
        mixerrows::masterShown = masterBefore;
        mixerrows::returnsShown = returnsBefore;
        layoutstyle::setCurrent (layoutBefore);
        closeModals();
        return result;
#endif
    }
