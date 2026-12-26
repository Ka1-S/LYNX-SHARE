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
        // (what the fault needs: the window has the system's keyboard)
        const auto active = peer != nullptr && peer->isFocused() && juce::Process::isForegroundProcess();
        log << "     LYNX in front " << (int) juce::Process::isForegroundProcess() << ", its window has the keyboard " << (int) (peer != nullptr && peer->isFocused())
            << ", the panel is a window of its own " << (int) (panel.getTopLevelComponent() != &window) << "\n";
        if (! shown || ! active)
        {
            log << "     the rest needs the window in front: skipped\n";
            return result;
        }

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
                   title == wanted && field() == nullptr && ui->hasKeyboardFocus (true), "slot \"" + title + "\", focus: " + focus.changes);
            ui::InlineTypeInHolder::get().box.reset();
            settle (50);
        }
        return result;
    }
