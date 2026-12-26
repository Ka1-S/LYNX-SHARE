    // TEMPORARY (round 192b, branch wip/192b-macdiag only, never merged): why JUCE's messages arrive late or not at all in the
    // self-test's own message pump on macOS (flparity190tc "the slot's name", round191ab "A.1 ... picked -1"), and whether a
    // user's click into a mixer slot's name gets the keyboard there.
#if JUCE_MAC
    static juce::String macDiagFolder() { return juce::SystemStats::getEnvironmentVariable ("LYNX_MACDIAG", {}); }

    // the pump of the checks (stops a pass after the first source that did something) and the one that serves every waiting source
    static void macTurnOld (int most = 64)
    {
        for (int i = 0; i < most && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
    }
    static void macTurnAll() { CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, false); }

    // how long a message posted now takes to arrive with one of the pumps; -1 = not within the limit
    static int macMessageTakes (bool all, int limitMs)
    {
        const auto arrived = std::make_shared<bool> (false);
        juce::MessageManager::callAsync ([arrived] { *arrived = true; });
        const auto start = juce::Time::getMillisecondCounter();
        while (! *arrived && (int) (juce::Time::getMillisecondCounter() - start) < limitMs)
        {
            if (all)
                macTurnAll();
            else
                macTurnOld();
            juce::Thread::sleep (5);
        }
        return *arrived ? (int) (juce::Time::getMillisecondCounter() - start) : -1;
    }

    static juce::String macRunLoopText()
    {
        juce::String text;
        if (auto* described = CFCopyDescription (CFRunLoopGetMain()))
        {
            text = juce::String::fromCFString (described);
            CFRelease (described);
        }
        return text;
    }

    // the state of the main run loop when a check's message has not arrived: which sources wait, and what each pump does about it
    static void macDiagDump (const juce::String& what)
    {
        const auto folder = macDiagFolder();
        if (folder.isEmpty())
            return;
        const auto text = macRunLoopText();
        juce::File (folder).getChildFile (what + "-runloop.txt").replaceWithText (text);
        juce::StringArray lines, waiting;
        lines.addLines (text);
        for (const auto& l : lines)
            if (l.contains ("signalled = Yes"))
                waiting.addIfNotAlreadyThere (l.trim().substring (0, 230));
        juce::String report;
        report << "== " << what << "\nwaiting sources: " << waiting.size() << "\n" << waiting.joinIntoString ("\n") << "\n";
        int handled = 0;
        SInt32 last = 0;
        for (int i = 0; i < 2000; ++i, ++handled)
            if ((last = CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true)) != kCFRunLoopRunHandledSource)
                break;
        report << "old pump: " << handled << " passes in a row said 'handled a source' (2000 = never idle), last answer " << (int) last << "\n";
        report << "a new message, old pump: " << macMessageTakes (false, 1000) << " ms (limit 1000)\n";
        report << "a new message, every source: " << macMessageTakes (true, 1000) << " ms (limit 1000)\n";
        report << "a new message, old pump again: " << macMessageTakes (false, 1000) << " ms (limit 1000)\n";
        juce::File (folder).getChildFile ("diag.txt").appendText (report);
    }

    // the cause made on purpose: a source of order 0 that is always waiting; JUCE's own has order 1 (juce_MessageQueue_mac.h)
    static juce::String macStarveTest()
    {
        struct Busy
        {
            CFRunLoopSourceRef source = nullptr;
            int runs = 0;
            static void perform (void* info)
            {
                auto& self = *static_cast<Busy*> (info);
                ++self.runs;
                CFRunLoopSourceSignal (self.source);
            }
        } busy;
        juce::String report;
        report << "quiet: old pump " << macMessageTakes (false, 1000) << " ms, every source " << macMessageTakes (true, 1000) << " ms\n";
        CFRunLoopSourceContext context = {};
        context.info = &busy;
        context.perform = Busy::perform;
        busy.source = CFRunLoopSourceCreate (kCFAllocatorDefault, 0, &context);
        CFRunLoopAddSource (CFRunLoopGetMain(), busy.source, kCFRunLoopCommonModes);
        CFRunLoopSourceSignal (busy.source);
        const auto old = macMessageTakes (false, 1000);
        const auto oldRuns = busy.runs;
        const auto all = macMessageTakes (true, 1000);
        report << "a source of order 0 always waiting: old pump " << old << " ms (it ran " << oldRuns << " times), every source " << all << " ms\n";
        CFRunLoopRemoveSource (CFRunLoopGetMain(), busy.source, kCFRunLoopCommonModes);
        CFRunLoopSourceInvalidate (busy.source);
        CFRelease (busy.source);
        return report;
    }

    // the user's way: the real window, the app's own message loop, the system's mouse and key events
    void runMacNameBoxTest (const juce::String& reportPath)
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        struct NameBox final : juce::Timer, juce::FocusChangeListener
        {
            NameBox() { juce::Desktop::getInstance().addFocusChangeListener (this); }
            ~NameBox() override { juce::Desktop::getInstance().removeFocusChangeListener (this); }
            void globalFocusChanged (juce::Component* c) override
            {
                line ("    " + juce::String ((int) (juce::Time::getMillisecondCounter() - clicked)) + " ms after the click: the focus goes to "
                      + (c == nullptr ? juce::String ("nothing") : c == field() ? juce::String ("the box") : juce::String (typeid (*c).name()) + " \"" + c->getName() + "\"")
                      + ", LYNX in front " + juce::String ((int) juce::Process::isForegroundProcess()));
                if (c != nullptr && c != field() && field() != nullptr && traces++ < 3)
                    line (juce::SystemStats::getStackBacktrace().substring (0, 2500));
            }
            juce::uint32 clicked = juce::Time::getMillisecondCounter();
            int traces = 0;
            juce::String underPointer() const
            {
                auto& p = panel();
                auto* c = main->getComponentAt (main->getLocalPoint (&p, p.slotBoundsForCheck (0).getCentre()));
                return c == nullptr ? juce::String ("nothing") : c == &p || p.isParentOf (c) ? juce::String ("the slot") : juce::String (typeid (*c).name());
            }
            void shoot (const juce::String& what)
            {
                savePng (main->createComponentSnapshot (main->getLocalBounds()), juce::File (reportPath).getSiblingFile (juce::String (round) + "-" + what + ".png").getFullPathName());
            }
            juce::String reportPath, report;
            bool ok = true;
            int stepIndex = 0, round = 0;
            std::unique_ptr<lynx::AudioEngine> engine;
            lynx::MainComponent* ui = nullptr;
            std::unique_ptr<juce::DocumentWindow> main;
            std::function<void()> done;

            void line (const juce::String& text)
            {
                report << text << "\n";
                juce::File (reportPath).replaceWithText (report);
            }
            static juce::TextEditor* field()
            {
                if (auto* box = lynx::ui::InlineTypeInHolder::get().box.get())
                    for (auto* c : box->getChildren())
                        if (auto* t = dynamic_cast<juce::TextEditor*> (c))
                            return t;
                return nullptr;
            }
            static void systemClick (juce::Point<float> at)
            {
                const auto where = CGPointMake (at.x, at.y);
                for (auto type : { kCGEventMouseMoved, kCGEventOtherMouseDown, kCGEventOtherMouseUp })
                    if (auto event = CGEventCreateMouseEvent (nullptr, type, where, kCGMouseButtonCenter))
                    {
                        CGEventPost (kCGHIDEventTap, event);
                        CFRelease (event);
                        juce::Thread::sleep (30);
                    }
            }
            static void systemKey (int code)
            {
                for (bool down : { true, false })
                    if (auto event = CGEventCreateKeyboardEvent (nullptr, (CGKeyCode) code, down))
                    {
                        CGEventPost (kCGHIDEventTap, event);
                        CFRelease (event);
                        juce::Thread::sleep (20);
                    }
            }
            juce::String state() const
            {
                auto* focused = juce::Component::getCurrentlyFocusedComponent();
                return "LYNX in front " + juce::String ((int) juce::Process::isForegroundProcess()) + ", its window has the keys "
                       + juce::String ((int) (main->getPeer() != nullptr && main->getPeer()->isFocused())) + ", box " + juce::String ((int) (field() != nullptr))
                       + ", focus on " + (focused == nullptr ? juce::String ("nothing") : focused == field() ? juce::String ("the box") : juce::String (typeid (*focused).name()))
                       + ", text \"" + (field() != nullptr ? field()->getText() : juce::String()) + "\", slot \"" + slotTitle() + "\"";
            }
            juce::String slotTitle() const
            {
                const auto& song = engine->getSong();
                return song.mixer.size() > 1 && ! song.mixer[1].effects.empty() ? juce::String (song.mixer[1].effects[0].title) : juce::String ("(no slot)");
            }
            lynx::EffectsPanel& panel() const { return ui->getMixerForSnapshot().getEffectsForSnapshot(); }

            void timerCallback() override
            {
                switch (stepIndex++)
                {
                    case 0: break; // (the window's own first second)
                    case 1: break;
                    case 2:
                        line ("before: the Mixer on screen " + juce::String ((int) ui->workspaceForTest().isPanelVisible (lynx::workspace::Panel::mixer)));
                        ui->workspaceForTest().show (lynx::workspace::Panel::mixer);
                        engine->editSong ([] (lynx::Song& s) {
                            s.mixer.resize (std::max<std::size_t> (s.mixer.size(), 3));
                            s.mixer[1].effects = { lynx::makeEffectSlot (lynx::EffectKind::fruitySoftClipper) };
                        });
                        ui->getMixerForSnapshot().selectTrack (1);
                        juce::Process::makeForegroundProcess();
                        main->toFront (true);
                        break;
                    case 3:
                        clicked = juce::Time::getMillisecondCounter();
                        shoot ("a-start");
                        line ("round " + juce::String (round + 1) + ", under the pointer: " + underPointer() + "; start: " + state());
                        engine->editSong ([] (lynx::Song& s) { s.mixer[1].effects[0].title.clear(); });
                        systemClick (panel().localAreaToGlobal (panel().slotBoundsForCheck (0)).getCentre().toFloat());
                        break;
                    case 4:
                        shoot ("b-clicked");
                        line ("after the system's middle click: " + state());
                        if (field() == nullptr) // (the runner may not let a program post mouse events)
                        {
                            auto* peer = panel().getPeer();
                            const auto at = peer->getComponent().getLocalPoint (&panel(), panel().slotBoundsForCheck (0).getCentre().toFloat());
                            const auto now = juce::Time::currentTimeMillis();
                            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at, juce::ModifierKeys (juce::ModifierKeys::middleButtonModifier), 1.0f, 0.0f, now);
                            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at, juce::ModifierKeys(), 1.0f, 0.0f, now + 40);
                            line ("the click through JUCE's window instead (under the pointer: " + underPointer() + "): " + state());
                            shoot ("c-clicked-juce");
                        }
                        break;
                    case 5:
                        shoot ("d-later");
                        line ("half a second later: " + state());
                        for (int code : { 7, 16, 6 }) // x y z
                            systemKey (code);
                        break;
                    case 6:
                        shoot ("e-typed");
                        line ("after typing xyz: " + state());
                        systemKey (36); // Return
                        break;
                    case 7:
                    {
                        const auto good = slotTitle() == "xyz";
                        line ((good ? "ok   " : "FAIL ") + juce::String ("after Return: ") + state());
                        ok = ok && good;
                        lynx::ui::InlineTypeInHolder::get().box.reset();
                        if (++round < 5)
                        {
                            stepIndex = 3;
                            break;
                        }
                        savePng (ui->createComponentSnapshot (ui->getLocalBounds()), juce::File (reportPath).withFileExtension ("png").getFullPathName());
                        line (ok ? "result=OK" : "result=FAILED");
                        stopTimer();
                        done();
                        break;
                    }
                    default: break;
                }
            }
        };
        auto* test = new NameBox();
        test->reportPath = reportPath;
        startFocusTestWindow (*test);
        test->startTimer (600);
    }
#endif
