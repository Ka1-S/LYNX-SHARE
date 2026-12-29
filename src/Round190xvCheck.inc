    // Round 190xv (0.1.35 NOTES-SWEEP must-haves + the opt-in session counter). Included in the app class of Main.cpp;
    // --round190xvtest <report> [<shot prefix>] and --selftest "round190xv". No audio device, NO network: the counter's
    // endpoint is pointed at a file in the temp folder before anything could send.
    //  1. the session counter's body (core/SessionCounter.h through ui/SessionCounter.h): the six fields only;
    //  2. it never sends while quiet (test mode, CI, offline, --demo) and, when allowed, sends only to its endpoint (the
    //     file here); the switch is off on a fresh profile and the earlier state comes back at the end;
    //  3. Settings › General › Crash reports has the "Count sessions" switch, off;
    //  4. the CPU meter's hint names the audio buffer in samples and ms; the Master's loudness reading has the LRA;
    //  5. the Master's loudness panel shows M and LRA rows when they fit (shots), the hint lists M and LRA;
    //  6. the new texts are translated in every language.
    juce::String round190xvCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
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

        // ---- 1. the body
        {
            const auto body = sessioncounter::bodyForTest ("clean", 12.0);
            const auto parsed = juce::JSON::parse (body);
            auto* object = parsed.getDynamicObject();
            check ("the body is a JSON object", object != nullptr, body);
            if (object != nullptr)
            {
                juce::StringArray keys;
                for (const auto& p : object->getProperties())
                    keys.add (p.name.toString());
                check ("the body has the six fields and nothing else",
                       keys.joinIntoString (",") == "schema,version,os,arch,ended,minutes", keys.joinIntoString (","));
                check ("its values: schema 1, minutes bucketed, ended clean",
                       (int) object->getProperty ("schema") == 1 && object->getProperty ("minutes").toString() == "5-30"
                           && object->getProperty ("ended").toString() == "clean",
                       body);
                const auto os = object->getProperty ("os").toString();
                check ("the OS is a family without a version", os == "windows" || os == "linux" || os == "macos", os);
            }
            check ("the body is small (the server takes at most 256 bytes)", body.getNumBytesAsUTF8() < 160, juce::String (body.getNumBytesAsUTF8()));
            check ("an unknown end is sent as unclean", sessioncounter::bodyForTest ("C:\\Users\\x\\crash.txt", 500.0).contains ("\"ended\":\"unclean\",\"minutes\":\"120+\""));
        }

        // ---- 2. quiet runs never send; the switch
        {
            const auto endpointBefore = juce::SystemStats::getEnvironmentVariable ("LYNX_SESSION_ENDPOINT", {});
            const auto target = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-session190xv", ".txt", false);
            setEnv ("LYNX_SESSION_ENDPOINT", juce::URL (target).toString (false));
            check ("the endpoint is the test file now", sessioncounter::endpoint().startsWithIgnoreCase ("file:"), sessioncounter::endpoint());
            const auto wasOn = sessioncounter::enabled();
            if (! wasOn)
                check ("off by default (a fresh profile has no session-counter.txt)",
                       ! platform::settingsFile ("session-counter.txt").existsAsFile() || platform::settingsFile ("session-counter.txt").loadFileAsString().trim() != "1");
            check ("off: nothing is sent", sessioncounter::sendForTest (sessioncounter::bodyForTest ("clean", 1.0)) == "off" || wasOn);
            sessioncounter::setEnabled (true);
            const auto quiet = sessioncounter::quiet();
            const auto answer = sessioncounter::sendForTest (sessioncounter::bodyForTest ("clean", 1.0));
            if (quiet)
                check ("a quiet run (test mode / CI / offline / --demo) never sends", answer == "quiet" && ! target.existsAsFile(), answer);
            else
                check ("allowed: one body, to the endpoint only", answer.isEmpty() && juce::StringArray::fromLines (target.loadFileAsString().trim()).size() == 1, answer);
            if (platform::testMode())
                check ("test mode is quiet", quiet);
            // offline mode wins over the switch
            const auto offlineWas = offline::fromSettings();
            offline::setFromSettings (true);
            // round 192a: LYNX closed beside a stuck export is gone within a second, whatever the counter's server does
            const auto rest = sessioncounter::endWaitForTest (300), none = sessioncounter::endWaitForTest (0), more = sessioncounter::endWaitForTest (900);
            check ("the quit waits no longer for the counter than it is told", rest >= 250 && rest < 700 && none < 200 && more >= 850 && more < 1300,
                   juce::String (rest) + ", " + juce::String (none) + ", " + juce::String (more) + " ms for 300, 0 and 900");
            check ("offline mode is quiet", sessioncounter::quiet() && sessioncounter::sendForTest (sessioncounter::bodyForTest ("crash", 1.0)) == "quiet");
            offline::setFromSettings (offlineWas);
            sessioncounter::setEnabled (false);
            check ("off again: no marker is left", platform::settingsFile ("session-counter").findChildFiles (juce::File::findFiles, false, "open-*.txt").isEmpty());
            if (wasOn) // (the switch file only: this run starts no count of its own)
                platform::settingsFile ("session-counter.txt").replaceWithText ("1\n");
            target.deleteFile();
            setEnv ("LYNX_SESSION_ENDPOINT", endpointBefore);
        }

       #if JUCE_LINUX || JUCE_WINDOWS
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
       #else
        const auto settle = [] (int) {};
       #endif
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (30);
        };
        const auto onBackground = [] (const juce::Image& picture) {
            juce::Image out (juce::Image::ARGB, picture.getWidth(), picture.getHeight(), true);
            juce::Graphics g (out);
            g.fillAll (theme::colour::bg1);
            g.drawImageAt (picture, 0, 0);
            return out;
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const bool hadLook = &juce::LookAndFeel::getDefaultLookAndFeel() == &lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        AudioEngine eng (false);
        eng.setSong (Song::makeDefault());

        // ---- 3. Settings › General › Crash reports › Count sessions
        {
            SettingsHooks hooks;
            auto page = makeGeneralPage (eng, hooks, false);
            page->setSize (760, 4400);
            juce::ToggleButton* toggle = nullptr;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* t = dynamic_cast<juce::ToggleButton*> (child);
                        t != nullptr && t->getButtonText() == tr ("Count sessions (anonymous, helps measure stability)"))
                        toggle = t;
                    walk (*child);
                }
            };
            walk (*page);
            check ("Settings › General has the Count sessions switch", toggle != nullptr && toggle->isVisible());
            if (toggle != nullptr)
            {
                check ("it is off on this page's defaults", ! toggle->getToggleState());
                check ("its tooltip says what is sent", toggle->getTooltip().length() > 80 && toggle->getTooltip().contains ("Windows"));
                // the note under it is tall enough for every line it wraps to (text-fit: de / ru wrap to three)
                juce::Label* note = nullptr;
                std::function<void (juce::Component&)> findNote = [&] (juce::Component& c) {
                    for (auto* child : c.getChildren())
                    {
                        if (auto* l = dynamic_cast<juce::Label*> (child); l != nullptr && l->getText() == toggle->getTooltip())
                            note = l;
                        findNote (*child);
                    }
                };
                findNote (*page);
                if (note != nullptr)
                {
                    juce::AttributedString text (note->getText());
                    text.setFont (note->getFont());
                    juce::TextLayout fitted;
                    fitted.createLayout (text, (float) (note->getWidth() - note->getBorderSize().getLeftAndRight()));
                    check ("the note is not cut (its box holds every line)", fitted.getHeight() <= (float) (note->getHeight() - note->getBorderSize().getTopAndBottom()) + 1.0f,
                           juce::String (fitted.getNumLines()) + " lines, " + juce::String (fitted.getHeight(), 1) + " px in " + juce::String (note->getHeight()));
                }
                else
                    check ("the note is not cut (its box holds every line)", false, "no note label");
                if (shots.isNotEmpty())
                {
                    settle (60);
                    const auto at = page->getLocalArea (toggle, toggle->getLocalBounds());
                    const auto top = juce::jmax (0, at.getY() - 140);
                    savePng (onBackground (lynx::shot::snapshot (*page, juce::Rectangle<int> (0, top, page->getWidth(), at.getBottom() + 84 - top))),
                             shots + "-settings-crash-reports.png");
                }
            }
        }

        // ---- 4. the CPU hint's buffer; the loudness range
        {
            toolbar::PerformanceMeter meter;
            meter.setSize (120, 30);
            meter.setDeviceBuffer (256, 44100.0);
            const auto hint = meter.hintAt ({ 10, 2 }).text;
            check ("the CPU hint names the buffer in samples and ms", hint.contains (tr ("Audio buffer: {0} samples = {1} ms at {2} Hz", { "256", "5.8", "44100" })), hint);
            meter.setDeviceBuffer (0, 0.0);
            check ("no device: no buffer line", ! meter.hintAt ({ 10, 2 }).text.contains ("256"));

            MasterLoudness loud;
            loud.setEnabled (true);
            const double sr = 48000.0;
            std::vector<float> tone (480);
            for (int block = 0; block < 1500; ++block) // 15 s: 5 s at -26 dBFS, then 10 s at -14 dBFS (a range of about 12 LU)
            {
                const auto gain = std::pow (10.0, (block < 500 ? -26.0 : -14.0) / 20.0);
                for (int i = 0; i < 480; ++i)
                    tone[(std::size_t) i] = (float) (gain * std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (block * 480 + i) / sr));
                loud.push (tone.data(), tone.data(), 480, sr);
            }
            const auto r = loud.read();
            check ("the Master reading has the momentary loudness and the LRA", MasterLoudness::measured (r.momentary) && MasterLoudness::measured (r.range)
                                                                                    && r.range > 6.0f && r.range < 14.0f,
                   juce::String (r.momentary, 1) + " / " + juce::String (r.range, 1));
            loud.reset();
            check ("a reset clears the LRA", ! MasterLoudness::measured (loud.read().range));
        }

        // ---- 5. the Master's loudness panel with M and LRA (shots: Standard layout and the shortest one)
        {
            MainComponent mainUi (eng, false);
            mainUi.setSize (1600, 900);
            closeModals();
            auto& strips = mainUi.getMixerForSnapshot().getStripsForSnapshot();
            const auto was = MixerStrips::showLoudness;
            strips.setShowLoudness (true);
            {
                const double sr = 48000.0;
                std::vector<float> tone (480);
                auto& tap = eng.getMeters().loudness;
                for (int block = 0; block < 1200; ++block)
                {
                    const auto gain = std::pow (10.0, (block < 400 ? -20.0 : -14.0) / 20.0);
                    for (int i = 0; i < 480; ++i)
                        tone[(std::size_t) i] = (float) (gain * std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (block * 480 + i) / sr));
                    tap.push (tone.data(), tone.data(), 480, sr);
                }
            }
            strips.refreshLoudnessForSnapshot();
            settle (60);
            const auto area = strips.loudnessArea();
            const auto hint = strips.hintAt (area.getCentre()).value;
            check ("the panel's hint lists M, S, I, LRA and TP", hint.startsWith ("M ") && hint.contains ("  LRA ") && hint.contains ("  TP "), hint);
            if (shots.isNotEmpty() && ! area.isEmpty())
            {
                const auto around = area.expanded (90, 0).withTop (0).withBottom (juce::jmin (strips.getHeight(), area.getBottom() + 4))
                                        .getIntersection (strips.getLocalBounds());
                savePng (lynx::shot::snapshot (strips, around), shots + "-mixer-loudness.png");
                const auto before = MixerStrips::layout;
                strips.setLayout (mixerlayout::Layout::compact);
                settle (60);
                const auto a2 = strips.loudnessArea().expanded (90, 0).withTop (0).getIntersection (strips.getLocalBounds());
                savePng (lynx::shot::snapshot (strips, a2), shots + "-mixer-loudness-compact.png");
                strips.setLayout (before);
            }
            strips.setShowLoudness (was);
            closeModals();
        }

        // ---- 6. translations
        {
            const auto before = i18n::current();
            juce::StringArray untranslated;
            for (const auto& language : i18n::languages())
            {
                const juce::String lang (language.id);
                if (lang == "en")
                    continue;
                i18n::apply (lang);
                for (const char* key : { "Count sessions (anonymous, helps measure stability)",
                                         "When a session ends, LYNX SHARE sends only its version, the system family (Windows, macOS or Linux), the processor type, how it ended (closed, crashed, froze or stopped otherwise) and its rough length. No ID, no name, no file; your address is not stored. Off by default.",
                                         "M = momentary (400 ms, LUFS), LRA = loudness range (LU)", "Audio buffer: {0} samples = {1} ms at {2} Hz", "Backup saved {0}" })
                    if (tr (key) == juce::String (key))
                        untranslated.add (lang + ": " + key);
            }
            i18n::apply (before);
            check ("the new texts are translated in every language", untranslated.isEmpty(), untranslated.joinIntoString (", "));
        }

        closeModals();
        layoutstyle::setCurrent (layoutBefore);
        if (! hadLook)
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return result;
    }
