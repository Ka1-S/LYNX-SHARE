    // Round 191ab (0.1.35, issue #541: a context menu stayed open above the other app after Cmd+Tab / Alt+Tab). Included in
    // the app class of Main.cpp; --round191abtest <report> and --selftest "round191ab". Leaves no window or menu behind.
    // LYNX leaving the front is simulated through JUCE fix 610's juce::lynxMenuForegroundOverride (1 in front, 0 out of front),
    // so the check runs the same on a CI runner, where LYNX is never the foreground app.
    //  A. The reporter's case: a right-click menu around the pointer with a submenu open stays open while LYNX is in front;
    //     once LYNX leaves the front the whole menu closes, returning nothing (JUCE fix 610), and nothing comes back when
    //     LYNX is in front again.
    //  B. A ComboBox's list closes the same way; the box keeps its value.
    //  C. LYNX's own popups close when it leaves the front (MainComponent::closeTransientPopupsForAppChange): the Search
    //     palette, the Plugin picker, a call-out box (one at a time); nothing comes back.
    //  D. Quick tips: none once LYNX has left the front, again when it is back.
    //  E. Windows stay: a detached window and an always-on-top window (a pinned plugin window's stand-in).
    //  F. A menu opened while LYNX is out of front (from another process's window) is left to JUCE's own rule (fix 610
    //     only closes menus that saw LYNX in front): with the pointer on it, it stays.
    juce::String round191abCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        // RC-5 191x: macOS runs it too (the reporter's platform). Its self-test has no message loop of its own; JUCE's
        // messages (the menus' and LYNX's timers, async calls) come from a CFRunLoop source there, which the check turns for
        // a bounded time, without blocking (as Round190znBCheck.inc / Stab190rpCheck.inc); Linux and Windows pump JUCE's queue
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
               #if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #elif JUCE_MAC
                for (int i = 0; i < 256 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
               #endif
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
       #if JUCE_LINUX
        log << "platform Linux\n";
       #elif JUCE_WINDOWS
        log << "platform Windows\n";
       #elif JUCE_MAC
        log << "platform macOS\n";
       #endif
        struct Restore
        {
            ~Restore() { juce::lynxMenuForegroundOverride = -1; }
        } restore;
        const auto inFront = [&settle] (bool front, int ms) {
            juce::lynxMenuForegroundOverride = front ? 1 : 0;
            settle (ms);
        };
        const auto outMs = 450; // (Linux waits 250 ms out of front; the menu's timer ticks at 20 Hz, the main timer at 30 Hz)
        // the menu windows on the desktop (JUCE names them "menu"; a submenu is a window of its own)
        const auto menusOpen = [] {
            int n = 0;
            auto& desktop = juce::Desktop::getInstance();
            for (int i = 0; i < desktop.getNumComponents(); ++i)
                if (auto* c = desktop.getComponent (i); c != nullptr && c->getName() == "menu" && c->isVisible())
                    ++n;
            return n;
        };
        const auto firstMenu = []() -> juce::Component* {
            auto& desktop = juce::Desktop::getInstance();
            for (int i = 0; i < desktop.getNumComponents(); ++i)
                if (auto* c = desktop.getComponent (i); c != nullptr && c->getName() == "menu" && c->isVisible())
                    return c;
            return nullptr;
        };
        const auto callOutsOpen = [] {
            int n = 0;
            auto& modals = *juce::ModalComponentManager::getInstance();
            for (int i = 0; i < modals.getNumModalComponents(); ++i)
                n += dynamic_cast<juce::CallOutBox*> (modals.getModalComponent (i)) != nullptr ? 1 : 0;
            return n;
        };
        const auto closeAll = [&settle] {
            juce::PopupMenu::dismissAllActiveMenus();
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (60);
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        log << "LYNX_FIX610 " << (juce::SystemStats::getEnvironmentVariable ("LYNX_FIX610", {}) == "0" ? "0 (off: the old behaviour)" : "on") << "\n";

        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1100, 700);
        ui.setOpaque (true);
        ui.addToDesktop (juce::ComponentPeer::windowIsTemporary);
        ui.setTopLeftPosition (40, 40);
        ui.setVisible (true);
        inFront (true, 120);

        // a right-click menu with its corner just above-left of the pointer, so the pointer is on it (the reporter's case)
        const auto showAroundPointer = [&] (juce::PopupMenu& menu, std::shared_ptr<int> picked) {
            const auto p = juce::Desktop::getMousePosition();
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ p.x - 30, p.y - 12, 1, 1 }), [picked] (int r) { *picked = r; });
        };
        const auto makeMenu = [] {
            juce::PopupMenu sub;
            sub.addItem (11, "Red");
            sub.addItem (12, "Green");
            juce::PopupMenu menu;
            menu.addSubMenu ("Change color", sub);
            menu.addItem (1, "Properties...");
            menu.addItem (2, "Split here");
            menu.addItem (3, "Delete");
            return menu;
        };

        // ---- A. a menu and its submenu
        {
            auto menu = makeMenu();
            const auto picked = std::make_shared<int> (-1); // (shared with the menu's callback, which may outlive this block)
            showAroundPointer (menu, picked);
            settle (80);
            const auto* root = firstMenu();
            const auto pointerOn = root != nullptr && root->getScreenBounds().contains (juce::Desktop::getMousePosition());
            // the pointer rests on "Change color" (the first row): its submenu opens as under a still mouse; with the pointer
            // elsewhere (the menu moved off a screen edge) the keys open it
            if (! pointerOn)
                if (auto* m = juce::Component::getCurrentlyModalComponent())
                {
                    m->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
                    m->keyPressed (juce::KeyPress (juce::KeyPress::rightKey)); // (opens "Change color")
                }
            // (the submenu opens on the menu's timer, 20 Hz: the row is found, then 100 ms later its submenu opens; when the first
            // look misses the row, the next comes 350 ms later, juce_PopupMenu.cpp highlightItemUnderMouse. Waited for, up to 5 s,
            // then both must stay for 250 ms. A fixed 330 ms failed on the macOS runner twice, 12-22 and 12-23: round 191o)
            const auto asked = juce::Time::getMillisecondCounter();
            while (menusOpen() < 2 && *picked == -1 && juce::Time::getMillisecondCounter() - asked < 5000)
                settle (20);
            log << "     A: the submenu came after " << juce::String ((int) (juce::Time::getMillisecondCounter() - asked)) << " ms\n";
            settle (250);
            const auto open = menusOpen();
            log << "     A: pointer " << (pointerOn ? "on the menu (the reporter's case)" : "off the menu (placed off-screen-edge)") << "\n";
            check ("A.0 in front: the menu and its submenu stay open", open >= 2 && *picked == -1,
                   juce::String (open) + " menu windows, picked " + juce::String (*picked));
            inFront (false, outMs);
            check ("A.1 LYNX left the front: the menu and its submenu close, returning nothing",
                   menusOpen() == 0 && *picked == 0 && juce::Component::getCurrentlyModalComponent() == nullptr,
                   juce::String (menusOpen()) + " menu windows, picked " + juce::String (*picked));
            inFront (true, 250);
            check ("A.2 LYNX in front again: the menu does not come back", menusOpen() == 0 && *picked == 0 && ! juce::PopupMenu::dismissAllActiveMenus(),
                   juce::String (menusOpen()) + " menu windows");
            closeAll();
        }

        // ---- B. a ComboBox's list
        {
            juce::ComboBox box;
            box.addItem ("One", 1);
            box.addItem ("Two", 2);
            box.addItem ("Three", 3);
            box.setSelectedId (2, juce::dontSendNotification);
            ui.addAndMakeVisible (box);
            box.setBounds (200, 200, 160, 24);
            inFront (true, 60);
            box.showPopup();
            settle (150);
            const auto open = menusOpen();
            check ("B.0 in front: the ComboBox list stays open", open >= 1 && box.isPopupActive(), juce::String (open) + " menu windows");
            inFront (false, outMs);
            check ("B.1 LYNX left the front: the list closes, the box keeps its value",
                   menusOpen() == 0 && ! box.isPopupActive() && box.getSelectedId() == 2,
                   juce::String (menusOpen()) + " menu windows, value " + juce::String (box.getSelectedId()));
            inFront (true, 150);
            check ("B.2 in front again: the list does not come back", menusOpen() == 0 && ! box.isPopupActive());
            closeAll();
            ui.removeChildComponent (&box);
        }

        // ---- C. LYNX's own popups, one at a time (opening one may close another, as before this round):
        // the Search palette, the Plugin picker, a call-out box
        {
            struct Popup
            {
                juce::String name;
                std::function<void()> open;
                std::function<bool()> isOpen;
            };
            const std::vector<Popup> popups {
                { "the Search palette", [&] { ui.showActionSearchForCheck(); },
                  [&] { return ui.actionSearchForCheck() != nullptr && ui.actionSearchForCheck()->isVisible(); } },
                { "the Plugin picker", [&] { ui.togglePluginPickerForSnapshot(); },
                  [&] { return ui.pluginPickerForSnapshot() != nullptr && ui.pluginPickerForSnapshot()->isOnDesktop(); } },
                { "a call-out box", [&] {
                      auto label = std::make_unique<juce::Label> ("", "Volume");
                      label->setSize (160, 60);
                      juce::CallOutBox::launchAsynchronously (std::move (label), ui.getScreenBounds().withSize (20, 20).translated (300, 300), nullptr);
                  },
                  [&] { return callOutsOpen() > 0; } },
            };
            for (const auto& popup : popups)
            {
                inFront (true, 100);
                popup.open();
                const auto up = popup.isOpen(); // (read at once: on a CI runner JUCE's own timer closes a call-out box soon, LYNX not being in front)
                settle (150);
                const auto stays = popup.isOpen();
                inFront (false, outMs);
                // (round 192d: a sanitizer build on a busy machine turns the main timer later than that: up to 4 s more, no longer)
                for (int k = 0; k < 40 && popup.isOpen(); ++k)
                    settle (100);
                const auto closed = ! popup.isOpen();
                inFront (true, 200);
                const auto back = popup.isOpen();
                check ("C " + popup.name + ": opens in front, closes once LYNX has left the front, does not come back",
                       up && closed && ! back, "open " + juce::String ((int) up) + ", closed " + juce::String ((int) closed) + ", back " + juce::String ((int) back));
                if (popup.name != "a call-out box") // (the call-out box: closed by JUCE's own timer on a runner where LYNX is not in front)
                    check ("C " + popup.name + ": stays open while LYNX is in front", stays);
                closeAll();
            }
            check ("C.4 nothing left to close", ui.closeTransientPopupsForAppChange() == 0);
        }

        // ---- D. quick tips
        {
            ui::QuickTipWindow tips;
            juce::Component control;
            control.setSize (120, 30);
            ui::setQuickTip (control, "Metronome");
            ui.addAndMakeVisible (control);
            inFront (true, 60);
            const auto before = tips.getTipFor (control);
            inFront (false, outMs);
            const auto out = tips.getTipFor (control);
            inFront (true, 60);
            const auto back = tips.getTipFor (control);
            check ("D.0 quick tips: a tip in front, none once LYNX has left the front, a tip again in front",
                   before.isNotEmpty() && out.isEmpty() && back.isNotEmpty(), "'" + before + "' / '" + out + "' / '" + back + "'");
            ui.removeChildComponent (&control);
        }

        // ---- E. windows stay
        {
            juce::DocumentWindow detached ("LYNX 191ab detached", juce::Colours::black, juce::DocumentWindow::closeButton);
            detached.setUsingNativeTitleBar (true);
            detached.setSize (300, 200);
            detached.setTopLeftPosition (600, 120);
            detached.setVisible (true);
            juce::DocumentWindow pinned ("LYNX 191ab pinned", juce::Colours::black, juce::DocumentWindow::closeButton);
            pinned.setUsingNativeTitleBar (true);
            pinned.setSize (300, 200);
            pinned.setTopLeftPosition (650, 380);
            pinned.setAlwaysOnTop (true);
            pinned.setVisible (true);
            inFront (true, 120);
            inFront (false, outMs);
            check ("E.0 LYNX left the front: a detached window and an always-on-top (pinned plugin) window stay",
                   detached.isOnDesktop() && detached.isVisible() && pinned.isOnDesktop() && pinned.isVisible());
            inFront (true, 60);
        }

        // ---- F. a menu opened out of front is left to JUCE's own rule (a menu without a submenu: on Windows and macOS JUCE closes
        // a menu out of front as soon as the pointer is off any of its windows, an open submenu's included)
        {
            inFront (false, 120);
            juce::PopupMenu menu;
            menu.addItem (1, "Properties...");
            menu.addItem (2, "Split here");
            menu.addItem (3, "Delete");
            const auto picked = std::make_shared<int> (-1); // (shared with the menu's callback, which may outlive this block)
            showAroundPointer (menu, picked);
            settle (80);
            const auto* root = firstMenu();
            const auto pointerOn = root != nullptr && root->getScreenBounds().contains (juce::Desktop::getMousePosition());
            settle (outMs);
            if (pointerOn)
                check ("F.0 a menu opened while LYNX was out of front, the pointer on it, stays (JUCE's rule; fix 610 leaves it)",
                       menusOpen() >= 1 && *picked == -1, juce::String (menusOpen()) + " menu windows, picked " + juce::String (*picked));
            else
                log << "     F: skipped (the pointer is off the menu: JUCE's own rule closes it, as before)\n";
            closeAll();
            inFront (true, 60);
        }

        juce::lynxMenuForegroundOverride = -1;
        closeAll();
        ui.removeFromDesktop();
        settle (300); // (the Plugin picker's and the call-out box's deferred deletions, before the next check)
        return result;
    }
