    // Round 190yl (0.1.35, audit batches B7 / B8 and the S items of 190vp's owner questions): Live's keys in the Clip-launch
    // layout (Alt+0 … Alt+7 focus, Ctrl+T / Ctrl+Shift+T, Shift + a single-letter key, the Computer MIDI Keyboard's map),
    // the clip grid's undo names, the motion tokens, the panel fade switch and a still splash with Animations off.
    // Included in the app class of Main.cpp; --round190yltest <report> and --selftest "round190yl". Opens no window.
    juce::String round190ylCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // ---- 190vp OWNER-Q 5 (owner decision D6): Live's Navigate keys in Clip-launch only; FL's recent projects elsewhere
        {
            using livekeys::Command;
            const auto clip = layoutstyle::Style::clipLaunch;
            const Command expected[] = { Command::focusControlBar, Command::focusSession, Command::focusArrangement, Command::focusClipView,
                                         Command::focusDeviceView, Command::focusBrowser, Command::focusGroovePool, Command::focusHelp };
            bool all = true, captions = true;
            for (int n = 0; n < 8; ++n)
            {
                all = all && livekeys::commandFor ({ '0' + n, keys::alt }, clip) == expected[n];
                captions = captions && juce::String (livekeys::menuKey (expected[n], clip)) // (round 190zp-B: in the platform's key names)
                                       == "\t" + juce::String (keytext::chordLabel ({ '0' + n, keys::alt }, keytext::displayOs()));
            }
            check ("Clip-launch: Alt+0 … Alt+7 are Live's focus keys", all);
            check ("Clip-launch: the focus keys' captions", captions);
            check ("Clip-launch: Alt+8 / Alt+9 stay free", livekeys::commandFor ({ '8', keys::alt }, clip) == Command::none
                                                                  && livekeys::commandFor ({ '9', keys::alt }, clip) == Command::none);
            check ("Pattern and Simple: Alt+1 is not a Live key (FL's Open recent project 1)",
                   livekeys::commandFor ({ '1', keys::alt }, layoutstyle::Style::pattern) == Command::none
                       && livekeys::commandFor ({ '1', keys::alt }, layoutstyle::Style::simple) == Command::none);
            check ("Pattern: no Live caption", juce::String (livekeys::menuKey (Command::focusSession, layoutstyle::Style::pattern)).isEmpty());
        }

        // ---- C-clipGrid 81904b: Ctrl+T / Ctrl+Shift+T insert an audio / MIDI track from any panel in Clip-launch
        {
            using livekeys::Command;
            const auto clip = layoutstyle::Style::clipLaunch;
            check ("Clip-launch: Ctrl+T = Insert Audio Track", livekeys::commandFor ({ 'T', keys::ctrl }, clip) == Command::insertAudioTrack);
            check ("Clip-launch: Ctrl+Shift+T = Insert MIDI Track", livekeys::commandFor ({ 'T', keys::ctrl | keys::shift }, clip) == Command::insertMidiTrack);
            check ("Pattern: Ctrl+T stays FL's typing keyboard", livekeys::commandFor ({ 'T', keys::ctrl }, layoutstyle::Style::pattern) == Command::none);
            check ("Clip-launch: Insert Audio Track's caption", juce::String (livekeys::menuKey (Command::insertAudioTrack, clip))
                                                                   == "\t" + juce::String (keytext::chordLabel ({ 'T', keys::ctrl }, keytext::displayOs())));
            // Live 12: Shift + a single-letter shortcut acts while the Computer MIDI Keyboard takes the letter
            check ("Clip-launch: Shift+O / Shift+M are the metronome and the computer keyboard",
                   livekeys::commandFor ({ 'O', keys::shift }, clip) == Command::metronome
                       && livekeys::commandFor ({ 'M', keys::shift }, clip) == Command::computerKeyboard);
        }

        // ---- K-a11yKeyboard db39cb / K-layoutClipLaunch 424aad: Live's Computer MIDI Keyboard map
        {
            const auto semitone = [] (char c) { return livekeys::liveTypingKey (c).semitone; };
            check ("Live keyboard: A S D F G H J K play C D E F G A B C", semitone ('A') == 0 && semitone ('S') == 2 && semitone ('D') == 4
                                                                              && semitone ('F') == 5 && semitone ('G') == 7 && semitone ('H') == 9
                                                                              && semitone ('J') == 11 && semitone ('K') == 12);
            check ("Live keyboard: W E T Y U O P play the black keys", semitone ('W') == 1 && semitone ('E') == 3 && semitone ('T') == 6
                                                                           && semitone ('Y') == 8 && semitone ('U') == 10 && semitone ('O') == 13
                                                                           && semitone ('P') == 15);
            check ("Live keyboard: L and ; end the row (D, E)", semitone ('L') == 14 && semitone (';') == 16);
            check ("Live keyboard: lowercase keys too", semitone ('a') == 0 && livekeys::liveTypingKey ('z').octaveStep == -1);
            check ("Live keyboard: Z / X octave, C / V velocity", livekeys::liveTypingKey ('Z').octaveStep == -1 && livekeys::liveTypingKey ('X').octaveStep == 1
                                                                       && livekeys::liveTypingKey ('C').velocityStep == -1
                                                                       && livekeys::liveTypingKey ('V').velocityStep == 1);
            bool free = true;
            for (const char c : std::string ("BMNQRI1234567890"))
                free = free && ! livekeys::liveTypingKey (c).taken();
            check ("Live keyboard: B, M, N, Q, R, I and the number row stay shortcuts", free);
            check ("Live keyboard: the A key starts at C3 (MIDI 60), velocity 100",
                   livekeys::liveTypingBaseNote == 60 && livekeys::liveTypingVelocityStart == 100);
        }

        // ---- B7 undo names: the clip grid's steps carry Live's names (Live 12 Edit menu; captures 190td / 190tb)
        {
            using undonames::Action;
            const auto live = [] (Action a) { return juce::String (undonames::inLayout (a, {}, layoutstyle::Style::clipLaunch, true)); };
            const auto fl = [] (Action a) { return juce::String (undonames::inLayout (a, {}, layoutstyle::Style::pattern, false)); };
            check ("undo: Duplicate Clip(s)", live (Action::clipDuplicate) == "Duplicate Clip(s)", live (Action::clipDuplicate));
            check ("undo: Insert MIDI Track", live (Action::trackInsertMidi) == "Insert MIDI Track", live (Action::trackInsertMidi));
            check ("undo: Insert Scene", live (Action::sceneInsert) == "Insert Scene", live (Action::sceneInsert));
            check ("undo: Set Clip Color", live (Action::clipColour) == "Set Clip Color", live (Action::clipColour));
            check ("undo: Capture and Insert Scene", live (Action::sceneCapture) == "Capture and Insert Scene", live (Action::sceneCapture));
            bool allNamed = true;
            for (const auto a : { Action::clipCut, Action::clipDuplicate, Action::clipColour, Action::trackDuplicate, Action::trackInsertMidi,
                                  Action::sceneInsert, Action::sceneDuplicate, Action::sceneDelete, Action::sceneCapture, Action::sceneEdit })
                allNamed = allNamed && live (a).isNotEmpty() && fl (a).isNotEmpty();
            check ("undo: every new clip-grid step has an FL and a Live name", allNamed);
            check ("undo: Simple shows LYNX's own names", juce::String (undonames::inLayout (Action::clipDuplicate, {}, layoutstyle::Style::simple, true)).isEmpty());
        }

        // ---- B7 animations: the motion tokens, the panel fade switch, a still splash
        {
            check ("motion: fast 110 ms, slow 220 ms, the panel fade is the fast one",
                   ui::motion::fastMs == 110 && ui::motion::slowMs == 220 && ui::motion::panelFadeMs == ui::motion::fastMs);
            bool listed = false;
            for (const auto& item : extras::items)
                if (item.id == "appearance.panelFade")
                    listed = true;
            check ("extras: 'Panels fade in and out' is listed", listed);
            check ("extras: the panel fade is on by default (visual only)", extras::defaultOn ("appearance.panelFade"));
            {
                // the card at 0.1 s: mid-drop normally, the landed card when still (Animations off)
                const auto draw = [] (bool still) {
                    juce::Image image (juce::Image::ARGB, SplashScreen::width, SplashScreen::height, true);
                    juce::Graphics g (image);
                    SplashFrame frame;
                    frame.t = 0.1;
                    frame.still = still;
                    frame.version = "0.1.35";
                    drawSplashFrame (g, frame);
                    return image;
                };
                const auto moving = draw (false), still = draw (true);
                int differing = 0;
                for (int y = 0; y < SplashScreen::height; y += 4)
                    for (int x = 0; x < SplashScreen::width; x += 4)
                        differing += moving.getPixelAt (x, y) != still.getPixelAt (x, y) ? 1 : 0;
                check ("splash: Animations off draws the landed card at once", differing > 50, juce::String (differing) + " sampled pixels differ");
            }
            check ("splash: its fade-out is the slow token", juce::approximatelyEqual (SplashScreen::fadeOutTime, ui::motion::slowMs / 1000.0));
        }
        // ---- leftovers: Vintage Phaser's texts as FL's hints show them (190y9 raw/vp_hints.png)
        {
            const auto text = [] (int param, float v) { return lynx::utf8text::toJuce (formatEffectParam (EffectKind::vintagePhaser, param, v, 120.0)); };
            check ("VP: Min Frequency 87.24 Hz", text (0, 0.4375f) == "87.24 Hz", text (0, 0.4375f));
            check ("VP: Max Frequency 2326.96 Hz", text (1, 0.7758789f) == "2326.96 Hz", text (1, 0.7758789f));
            check ("VP: Speed 0.340 Hz", text (6, 0.3f) == "0.340 Hz", text (6, 0.3f));
            check ("VP: Mix 75% Dry / 25% Wet", text (21, 0.25f) == "75% Dry / 25% Wet", text (21, 0.25f));
            check ("VP: Noise off is -inf", text (22, 0.0f) == juce::String::fromUTF8 ("-\xe2\x88\x9e"), text (22, 0.0f));
            check ("VP: Tension 0.0%", text (9, 0.0f) == "0.0%", text (9, 0.0f));
        }

        // ---- C-simpleDock 18b4fd: the Simple dock's Tracker tab is a LYNX extra, off by default
        {
            bool listed = false;
            for (const auto& item : extras::items)
                listed = listed || item.id == "simple.trackerTab";
            check ("extras: 'Tracker tab in the track dock' is listed", listed);
            check ("extras: the Simple Tracker tab is off by default", ! extras::defaultOn ("simple.trackerTab"));
        }

        // ---- C-startPage 3f016d: the start page's template rows have the New project window's line
        {
            const auto names = templateNames();
            const auto line = names.empty() ? juce::String() : templateChoiceDescription ({ TemplateChoice::Kind::builtIn, names.front() });
            check ("start page: a built-in template has its description", line.isNotEmpty(), line);
            check ("start page: LYNX's default has its description", templateChoiceDescription ({}).isNotEmpty());
        }

        // ---- C-automation e93a4b: the point edits' names
        {
            using undonames::Action;
            check ("automation: FL's 'automation add point' in Pattern",
                   juce::String (undonames::inLayout (Action::pointAdd, {}, layoutstyle::Style::pattern, false)) == "automation add point");
            check ("automation: Live's 'Insert Breakpoint' in Clip-launch",
                   juce::String (undonames::inLayout (Action::pointAdd, {}, layoutstyle::Style::clipLaunch, false)) == "Insert Breakpoint");
            check ("piano roll: FL's 'legato' and 'rotate'", juce::String (undonames::inLayout (Action::noteLegato, {}, layoutstyle::Style::pattern, false)) == "legato"
                                                                 && juce::String (undonames::inLayout (Action::noteRotate, {}, layoutstyle::Style::pattern, false)) == "rotate");
        }

        // ---- C-controlMenu 846138: Live 12's parameter menu in Clip-launch (capture 190yl L4), FL's under More
        {
            auto spec = ui::percentSpec ("Decay", 0.5);
            spec.target = AutomationTarget { AutomationTargetKind::effectParam, 1, 0, 0 };
            juce::Component dummy;
            juce::PopupMenu menu;
            ui::addLiveValueItems (menu, dummy, nullptr, spec, 0.5, [] (double) {});
            juce::StringArray items;
            bool fl = false;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().text.isNotEmpty())
                {
                    items.add (it.getItem().text);
                    fl = fl || (it.getItem().subMenu != nullptr && it.getItem().subMenu->getNumItems() > 0);
                }
            // (integration 190zw: since round 190zp-B the key is written in the platform's key names, "⌘K" on macOS;
            // sessionkeys::caption, core/KeyText.h)
            const auto keyMapKey = lynx::utf8text::toJuce (sessionkeys::caption ({ 'K', keys::ctrl }));
            check ("control menu: Live's order in Clip-launch",
                   items.size() == 7 && items[0] == tr ("Show Automation") && items[1] == tr ("Show Automation In New Lane")
                       && items[2] == tr ("Return to Default") && items[3].startsWith (tr ("Edit MIDI Map"))
                       && items[4] == tr ("Edit Key Map") + keyMapKey && (keytext::displayOs() == modmap::Os::mac || keyMapKey == "\tCtrl+K")
                       && items[5] == tr ("Copy Parameter Name"),
                   items.joinIntoString (" | ").replace ("\t", " "));
            check ("control menu: FL's items one step away", fl && items[6] == tr ("More (FL Studio's menu)"));
        }

        // ---- C-liveArrangement 2c7ece: Live's Loop Start / Loop Length boxes (capture 190yl L2: "3. 1. 1", "4. 0. 0")
        {
            const std::int64_t beat = ppq, bar = 4 * beat;
            using F = toolbar::LoopField;
            check ("loop boxes: Live's start text", F::format (2 * bar, false, bar, beat) == "3. 1. 1", F::format (2 * bar, false, bar, beat));
            check ("loop boxes: Live's length text", F::format (4 * bar, true, bar, beat) == "4. 0. 0", F::format (4 * bar, true, bar, beat));
            check ("loop boxes: a sixteenth", F::format (bar + beat + ppq / 4, false, bar, beat) == "2. 2. 2");
            check ("loop boxes: typed values", F::parse ("3.1.1", false, bar, beat) == std::optional<std::int64_t> (2 * bar)
                                                  && F::parse ("4", true, bar, beat) == std::optional<std::int64_t> (4 * bar)
                                                  && F::parse ("0.2", true, bar, beat) == std::optional<std::int64_t> (2 * beat)
                                                  && ! F::parse ("0.1.1", false, bar, beat) && ! F::parse ("abc", true, bar, beat));
            check ("loop boxes: in Live's loop group", toolbarlayout::livebar::sectionOf (toolbarlayout::livebar::Item::loopStart) == toolbarlayout::livebar::Section::loop
                                                         && toolbarlayout::livebar::sectionOf (toolbarlayout::livebar::Item::loopLength) == toolbarlayout::livebar::Section::loop);
        }
        return result;
    }
