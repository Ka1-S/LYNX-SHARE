    // Round 192b: FL's in-place type-in box in the real main window. Included in the app class of Main.cpp; --nameboxtest
    // <report> [picture folder] and --selftest "namebox192b". Leaves no window behind.
    // A middle-click on a filled mixer slot opens "Plugin name" with the keyboard in it. The box lies in the window beside
    // MainComponent, whose timer (30 Hz) takes the keyboard back when none of its own parts has it: the box saw "a click
    // elsewhere" and closed by itself within a tick. The earlier checks missed it: flparity190tc's window is off screen
    // (nothing has the focus there), Round190yrCheck's host is no MainComponent.
    juce::String nameBox192bCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        auto* lookBefore = &juce::LookAndFeel::getDefaultLookAndFeel();
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopeGuard lookBack { [lookBefore] { juce::LookAndFeel::setDefaultLookAndFeel (lookBefore); } };
        const auto name = [] (juce::Component* c) { return c == nullptr ? juce::String ("nothing") : juce::String (typeid (*c).name()) + " \"" + c->getName() + "\""; };
        // every change of the keyboard focus: when, and who has it now
        struct Focus final : juce::FocusChangeListener
        {
            Focus() { juce::Desktop::getInstance().addFocusChangeListener (this); }
            ~Focus() override { juce::Desktop::getInstance().removeFocusChangeListener (this); }
            void globalFocusChanged (juce::Component* c) override
            {
                changes << (int) (juce::Time::getMillisecondCounter() - since) << " ms: "
                        << (c == nullptr ? juce::String ("nothing") : juce::String (typeid (*c).name())) << (juce::Process::isForegroundProcess() ? "" : " (LYNX not in front)") << "; ";
            }
            juce::uint32 since = juce::Time::getMillisecondCounter();
            juce::String changes;
        } focus;

        AudioEngine engine (false);
        juce::DocumentWindow window ("LYNX name box", theme::window, juce::DocumentWindow::allButtons);
        window.setUsingNativeTitleBar (true);
        auto* ui = new MainComponent (engine, false);
        window.setContentOwned (ui, true);
        window.centreWithSize (1280, 760);
        window.setVisible (true);
        setMainWindowForOwnership (&window);
        const juce::ScopeGuard windowGone { [&window] {
            ui::InlineTypeInHolder::get().box.reset();
            setMainWindowForOwnership (nullptr);
            window.setVisible (false);
        } };
        const auto settle = [&engine] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                engine.dispatchPendingMessages();
               #if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #elif JUCE_MAC
                CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, false);
               #endif
                juce::Thread::sleep (3);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto shoot = [&] (const juce::String& what) {
            if (shots.isNotEmpty())
                savePng (window.createComponentSnapshot (window.getLocalBounds()), juce::File (shots).getChildFile (what + ".png").getFullPathName());
        };
        const auto field = []() -> juce::TextEditor* {
            if (auto* box = ui::InlineTypeInHolder::get().box.get())
                for (auto* c : box->getChildren())
                    if (auto* t = dynamic_cast<juce::TextEditor*> (c))
                        return t;
            return nullptr;
        };

        settle (300);
        ui->workspaceForTest().show (workspace::Panel::mixer);
        engine.editSong ([] (Song& s) {
            s.mixer.resize (std::max<std::size_t> (s.mixer.size(), 3));
            s.mixer[1].effects = { makeEffectSlot (EffectKind::fruitySoftClipper) };
        });
        ui->getMixerForSnapshot().selectTrack (1);
        juce::Process::makeForegroundProcess();
        window.toFront (true);
        ui->grabKeyboardFocus();
        settle (600);
        shoot ("1-before");
        auto& panel = ui->getMixerForSnapshot().getEffectsForSnapshot();
        auto* peer = panel.getPeer();
        const auto inWindow = [&] { return peer->getComponent().getLocalPoint (&panel, panel.slotBoundsForCheck (0).getCentre().toFloat()); };
        auto* under = peer != nullptr ? peer->getComponent().getComponentAt (inWindow()) : nullptr;
        const auto shown = under != nullptr && (under == &panel || panel.isParentOf (under));
        check ("the slot lies under the pointer", shown, name (under));
        // (needs the system's keyboard in the window, or in the panel when that is a native window of its own: Windows' docked panels)
        const auto hasKeys = [] (juce::Component& c) { return c.getPeer() != nullptr && c.getPeer()->isFocused(); };
        const auto active = juce::Process::isForegroundProcess() && (hasKeys (window) || hasKeys (panel));
        log << "     LYNX in front " << (int) juce::Process::isForegroundProcess() << ", the keyboard in the window " << (int) hasKeys (window) << ", in the panel's "
            << (int) hasKeys (panel) << ", the panel is a window of its own " << (int) (panel.getTopLevelComponent() != &window) << ", focus on "
            << name (juce::Component::getCurrentlyFocusedComponent()) << "\n";
        if (! shown || ! active)
        {
            log << "     SKIPPED: the rest needs LYNX in front with the keyboard\n";
            return result;
        }

        // the keyboard is back: in the main view, or in the docked panel the box was in (Windows: a native window of its own,
        // whose keys reach the main view too), and not in a text field
        const auto keysBack = [&] {
            auto* focused = juce::Component::getCurrentlyFocusedComponent();
            if (field() != nullptr || focused == nullptr || dynamic_cast<juce::TextInputTarget*> (focused) != nullptr)
                return false;
            return ui->hasKeyboardFocus (true) || nativechild::isAttached (*focused->getTopLevelComponent());
        };
        for (int round = 0; round < 3; ++round)
        {
            const auto wanted = "xyz" + juce::String (round);
            const auto which = " (" + juce::String (round + 1) + ")";
            focus.changes.clear();
            focus.since = juce::Time::getMillisecondCounter();
            const auto now = juce::Time::currentTimeMillis();
            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, inWindow(), juce::ModifierKeys (juce::ModifierKeys::middleButtonModifier), 1.0f, 0.0f, now);
            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, inWindow(), juce::ModifierKeys(), 1.0f, 0.0f, now + 40);
            check ("a middle-click on the slot opens the name box" + which, field() != nullptr && field()->hasKeyboardFocus (false),
                   "focus on " + name (juce::Component::getCurrentlyFocusedComponent()));
            shoot ("2-open" + juce::String (round));
            settle (700); // (the user reads the old name)
            shoot ("3-later" + juce::String (round));
            const auto stays = field() != nullptr && field()->hasKeyboardFocus (false);
            check ("0.7 s later the box is still open and has the keyboard" + which, stays, "focus: " + focus.changes);
            for (auto c : wanted)
                if (auto* focused = juce::Component::getCurrentlyFocusedComponent(); stays && focused != nullptr && focused->getPeer() != nullptr)
                    focused->getPeer()->handleKeyPress (juce::KeyPress ((int) c, juce::ModifierKeys(), c));
            check ("typed text lands in it" + which, field() != nullptr && field()->getText() == wanted, field() != nullptr ? field()->getText() : juce::String ("no box"));
            if (field() != nullptr && field()->getPeer() != nullptr)
                field()->getPeer()->handleKeyPress (juce::KeyPress (juce::KeyPress::returnKey));
            settle (150);
            const auto& mixer = engine.getSong().mixer;
            const auto title = mixer.size() > 1 && ! mixer[1].effects.empty() ? juce::String (mixer[1].effects[0].title) : juce::String ("(no slot)");
            check ("Return names the slot, the box is gone, the window has the keyboard" + which,
                   title == wanted && keysBack(), "slot \"" + title + "\", focus: " + focus.changes);
            ui::InlineTypeInHolder::get().box.reset();
            settle (50);
        }
        // what follows a closed box: the window has the keyboard again and Space plays (what the taking back is for)
        const auto press = [] (const juce::KeyPress& key) {
            auto* focused = juce::Component::getCurrentlyFocusedComponent();
            return focused != nullptr && focused->getPeer() != nullptr && focused->getPeer()->handleKeyPress (key);
        };
        const auto spacePlays = [&] (const juce::String& after) {
            settle (150);
            auto* focused = juce::Component::getCurrentlyFocusedComponent();
            const auto back = keysBack();
            press (juce::KeyPress (juce::KeyPress::spaceKey, juce::ModifierKeys(), ' '));
            settle (50);
            const auto plays = engine.getTransport().playing.load();
            engine.stop();
            check (after + ": the box is gone, the window has the keyboard, Space plays", back && plays,
                   "box " + juce::String ((int) (field() != nullptr)) + ", focus on " + name (focused) + ", plays " + juce::String ((int) plays));
        };
        const auto openName = [&] {
            const auto now = juce::Time::currentTimeMillis();
            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, inWindow(), juce::ModifierKeys (juce::ModifierKeys::middleButtonModifier), 1.0f, 0.0f, now);
            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, inWindow(), juce::ModifierKeys(), 1.0f, 0.0f, now + 40);
            settle (200);
            return field() != nullptr && field()->hasKeyboardFocus (false);
        };
        const auto titleNow = [&] { return juce::String (engine.getSong().mixer[1].effects[0].title); };
        check ("the name box opens for Return", openName());
        press (juce::KeyPress (juce::KeyPress::returnKey));
        spacePlays ("Return");
        const auto title = titleNow();
        check ("the name box opens for Esc", openName());
        press (juce::KeyPress ((int) 'q', juce::ModifierKeys(), 'q'));
        press (juce::KeyPress (juce::KeyPress::escapeKey));
        spacePlays ("Esc");
        check ("Esc keeps the name", titleNow() == title, titleNow());
        {
            check ("the name box opens for a click elsewhere", openName());
            press (juce::KeyPress ((int) 'q', juce::ModifierKeys(), 'q'));
            // (a left click on the background of the Mixer or of its frame: no control, outside the box, not under another docked panel)
            auto& whole = peer->getComponent();
            auto* mixer = &ui->getMixerForSnapshot();
            auto* box = ui::InlineTypeInHolder::get().box.get();
            juce::Point<float> at;
            juce::Component* hit = nullptr;
            for (int y = whole.getHeight() - 3; y > 0 && hit == nullptr; y -= 7)
                for (int x = 3; x < whole.getWidth() && hit == nullptr; x += 7)
                    if (auto* c = whole.getComponentAt (x, y); (c == mixer || c == mixer->getParentComponent()) && peer->contains ({ x, y }, false) // (no other window over it)
                                                               && (box == nullptr || ! box->getScreenBounds().expanded (8).contains (whole.localPointToGlobal (juce::Point<int> (x, y)))))
                    {
                        hit = c;
                        at = { (float) x, (float) y };
                    }
            check ("there is a background to click on", hit != nullptr, name (hit) + " at " + at.toString());
            const auto now = juce::Time::currentTimeMillis();
            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, now);
            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at, juce::ModifierKeys(), 1.0f, 0.0f, now + 40);
            spacePlays ("a click elsewhere");
            check ("a click elsewhere keeps the name", titleNow() == title, titleNow());
        }

        // "Transpose..." (Channel rack, Piano roll) is the same box: it keeps the keyboard too, issue #505
        {
            focus.changes.clear();
            focus.since = juce::Time::getMillisecondCounter();
            int given = 0;
            showTransposeDialog ([&given] (int semitones) { given = semitones; });
            settle (700);
            const auto stays = field() != nullptr && field()->hasKeyboardFocus (false);
            check ("Transpose...: its box is still open after 0.7 s and has the keyboard", stays, "focus: " + focus.changes);
            shoot ("4-transpose");
            if (stays)
            {
                press (juce::KeyPress ((int) '7', juce::ModifierKeys(), '7'));
                press (juce::KeyPress (juce::KeyPress::returnKey));
            }
            spacePlays ("Transpose... and Return");
            check ("Transpose... gives the 7 that was typed", given == 7, juce::String (given));
        }

        // the box in the main window itself (Windows: the panels are native windows of their own, the main window is not)
        {
            focus.changes.clear();
            focus.since = juce::Time::getMillisecondCounter();
            juce::String given;
            window.toFront (true);
            ui->grabKeyboardFocus();
            ui::openInlineTypeIn ({}, tr ("Semitones"), [&given] (const juce::String& typed) { given = typed; }, 202, &window);
            settle (700);
            check ("a box in the main window itself is still open after 0.7 s and has the keyboard", field() != nullptr && field()->hasKeyboardFocus (false),
                   "the window has the system's keyboard " + juce::String ((int) hasKeys (window)) + ", focus: " + focus.changes);
            if (field() != nullptr)
            {
                press (juce::KeyPress ((int) '5', juce::ModifierKeys(), '5'));
                press (juce::KeyPress (juce::KeyPress::returnKey));
            }
            spacePlays ("the main window's box and Return");
            check ("it gives the 5 that was typed", given == "5", given);
        }

        // not text: a button beside the view that took the keyboard gives it back
        {
            juce::TextButton button ("beside");
            window.juce::Component::addAndMakeVisible (button);
            button.setBounds (4, 4, 80, 24);
            button.grabKeyboardFocus();
            const auto had = button.hasKeyboardFocus (false);
            settle (200);
            check ("a button in the window beside the view does not keep the keyboard", had && ! button.hasKeyboardFocus (false) && ui->hasKeyboardFocus (true),
                   "it had it " + juce::String ((int) had) + ", now " + name (juce::Component::getCurrentlyFocusedComponent()));
            window.juce::Component::removeChildComponent (&button);
        }

        // a docked plugin window is a native window of its own inside the main window (Windows; Linux with LYNX_DOCKED_PLUGINS=1):
        // the keyboard stays in it, with text and without
        if (nativechild::dockingEnabled())
        {
            struct Pane final : juce::Component
            {
                Pane()
                {
                    setWantsKeyboardFocus (true);
                    addAndMakeVisible (text);
                    text.setBounds (10, 10, 120, 24);
                    setSize (240, 100);
                }
                juce::TextEditor text;
            } pane;
            const auto attached = nativechild::attach (pane, *ui, 0);
            check ("docked: a native window in the main window", attached);
            if (attached)
            {
                nativechild::place (pane, *ui, { 300, 200, 240, 100 });
                pane.setVisible (true);
                settle (200);
                for (auto* c : { (juce::Component*) &pane, (juce::Component*) &pane.text })
                {
                    focus.changes.clear();
                    c->grabKeyboardFocus();
                    settle (400);
                    const auto kept = c->hasKeyboardFocus (false);
                   #if JUCE_LINUX // (LYNX_DOCKED_PLUGINS=1 is a trial there: X11's main window counts as focused with its child windows)
                    if (c == &pane)
                    {
                        log << "info docked, no text: the keyboard stays in it: " << (int) kept << "\n";
                        continue;
                    }
                   #endif
                    check (juce::String ("docked: the keyboard stays in it, ") + (c == &pane ? "no text" : "a text field"), kept, "focus: " + focus.changes);
                }
                nativechild::detach (pane);
            }
        }
        else
            log << "     docked plugin windows are off here: that part skipped\n";
        // (last: Return has a meaning of its own in the main view) after the name's Return, one more presses no button of the Mixer
        check ("the name box opens for a second Return", openName());
        press (juce::KeyPress (juce::KeyPress::returnKey));
        settle (150);
        const auto tracks = engine.getSong().mixer.size();
        press (juce::KeyPress (juce::KeyPress::returnKey));
        settle (100);
        check ("a second Return changes no Mixer track", engine.getSong().mixer.size() == tracks,
               juce::String ((int) tracks) + " -> " + juce::String ((int) engine.getSong().mixer.size()));
        return result;
    }
