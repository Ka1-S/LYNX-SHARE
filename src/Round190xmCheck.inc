    // Round 190xm (0.1.35's GitHub issues batch). One check per part, each in its own file so the round's parts can be
    // written side by side: Round190xmEng.inc (engine bugs), Round190xmWin.inc (plugin windows / window hints),
    // Round190xmPl.inc (Playlist mouse and scrolling), Round190xmDev.inc (raw MIDI, FPC envelope), Round190xmPins.inc
    // (pinned actions and key-map actions), Round190xmUi.inc (the rest of the UI issues).
    // Included in the app class of Main.cpp; --round190xmtest <report> [<shot prefix>] [part] and --selftest "round190xm".
    // Every dialog and menu a part opens is closed before it returns.
    struct Xm190Kit
    {
        juce::String& log;
        juce::String shots;
        juce::String result { "OK" };

        void check (const juce::String& what, bool ok, const juce::String& detail = {})
        {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        }
#if JUCE_LINUX || JUCE_WINDOWS
        static void settle (int ms)
        {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        }
#else
        static void settle (int) {}
#endif
        static void closeModals()
        {
            juce::PopupMenu::dismissAllActiveMenus();
            settle (40);
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (30);
        }
        static juce::MouseEvent event (juce::Component& c, juce::Point<int> p, juce::ModifierKeys mods, int clicks = 1)
        {
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p.toFloat(), now, clicks, false);
        }
        // a shot at 100 % and 150 % (<prefix>-<name>.png and <prefix>-<name>@150.png); nothing without a prefix
        void snap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) const
        {
            if (shots.isEmpty())
                return;
            for (const auto scale : { 1.0f, 1.5f })
            {
                const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
                const juce::File file (shots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
                file.deleteFile();
                juce::PNGImageFormat png;
                if (auto out = file.createOutputStream())
                    png.writeImageToStream (im, *out);
            }
        }
    };

#include "Round190xmEng.inc"
#include "Round190xmWin.inc"
#include "Round190xmPl.inc"
#include "Round190xmDev.inc"
#include "Round190xmPins.inc"
#include "Round190xmUi.inc"

    // part: "" = every part; else eng / win / pl / dev / pins / ui
    juce::String round190xmCheck (juce::String& log, const juce::String& shots = {}, const juce::String& part = {})
    {
        Xm190Kit kit { log, shots };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        return kit.result;
#else
        const SelfTestPatternLayout patternLayout; // (round 193r: it left the Simple layout to the checks after it)
        Xm190Kit::closeModals();
        const auto run = [&] (const char* name, auto fn) {
            if (part.isNotEmpty() && part != name)
                return;
            log << "-- " << name << "\n";
            (this->*fn) (kit);
            Xm190Kit::closeModals();
        };
        run ("eng", &LynxApplication::round190xmEng);
        run ("win", &LynxApplication::round190xmWin);
        run ("pl", &LynxApplication::round190xmPl);
        run ("dev", &LynxApplication::round190xmDev);
        run ("pins", &LynxApplication::round190xmPins);
        run ("ui", &LynxApplication::round190xmUi);
        return kit.result;
#endif
    }
