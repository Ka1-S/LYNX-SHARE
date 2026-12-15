    // Round 190wm (0.1.35's second batch): #469 a double click on a track divider only resizes, #470 the Simple header's
    // double click (name = rename, elsewhere = what the track's clip opens), #473 the row under the last Simple track, #466
    // the TRACK box's number, #471 the dialogs' keyboard ring, #467 the FX count switch, #454 the live accent, #468 the output
    // guard's notice, #462 the About text, #450 (Windows) the exe without high-entropy VA. #456 / #468's guard / #476 are
    // tests/Bugs035b_190wmTests.inc.
    // Included in the app class of Main.cpp; --round190wmtest <report> [<shot prefix>] and --selftest "round190wm".
    // Every dialog and menu it opens is closed before it returns.
    juce::String round190wmCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (shots);
        log << "skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto modalShown = [] { return juce::Component::getCurrentlyModalComponent() != nullptr; };
        const auto modalName = [] {
            const auto* modal = juce::Component::getCurrentlyModalComponent();
            return modal == nullptr ? juce::String() : ", modal " + juce::String (typeid (*modal).name()) + " \"" + modal->getName() + "\"";
        };
        const auto closeModals = [&settle] {
            juce::PopupMenu::dismissAllActiveMenus();
            settle (40);
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (30);
        };
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto event = [&source] (juce::Component& c, juce::Point<int> p, juce::ModifierKeys mods, int clicks) {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, p.toFloat(), now, clicks, false);
        };
        const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        // a double click as JUCE delivers it: press, release, press (2 clicks), release, then mouseDoubleClick
        const auto doubleClick = [&event, &left] (juce::Component& c, juce::Point<int> p) {
            c.mouseDown (event (c, p, left, 1));
            c.mouseUp (event (c, p, {}, 1));
            c.mouseDown (event (c, p, left, 2));
            c.mouseUp (event (c, p, {}, 2));
            c.mouseDoubleClick (event (c, p, left, 2));
        };
        const auto snap = [&shots] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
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
        };
        struct Keep
        {
            layoutstyle::Style was = layoutstyle::current();
            bool fxCount = simpletracks::fxShowsCount;
            themes::Palette palette = theme::currentPalette();
            ~Keep()
            {
                layoutstyle::setCurrent (was);
                simpletracks::fxShowsCount = fxCount;
                theme::setPalette (palette);
            }
        } keep;
        closeModals();

        // a Simple song: an Instrument track (Keys), an Audio track (Voice, no clip yet), a Drums-less Audio track with a
        // chain preset (Guitar)
        const auto simpleSong = [] (AudioEngine& engine) {
            engine.editSongStructural ([] (Song& s) {
                simpletracks::Request keys;
                keys.kind = simpletracks::Kind::instrument;
                keys.name = "Keys";
                ChannelDef synth;
                synth.instrument = InstrumentKind::synth;
                keys.channel = synth;
                keys.emptyBars = 4;
                simpletracks::addTrack (s, keys);
                simpletracks::Request voice;
                voice.kind = simpletracks::Kind::audio;
                voice.name = "Voice";
                simpletracks::addTrack (s, voice);
                simpletracks::Request guitar;
                guitar.kind = simpletracks::Kind::audio;
                guitar.name = "Guitar";
                const auto made = simpletracks::addTrack (s, guitar);
                if (const auto* preset = chains::find ("Clear Voice"); preset != nullptr && made.insert > 0)
                    chains::apply (s, made.insert, *preset);
            });
        };

        // ===== #469: a double click on a track's resize band only resizes (both layouts) =================================
        for (const auto simple : { false, true })
        {
            AudioEngine engine (false);
            if (simple)
                simpleSong (engine);
            else
                engine.editSongStructural ([] (Song& s) {
                    for (int t = 0; t < 6; ++t)
                    {
                        if ((int) s.playlistTracks.size() <= t)
                            s.playlistTracks.resize ((std::size_t) t + 1);
                        s.playlistTracks[(std::size_t) t].name = "Row " + std::to_string (t + 1);
                    }
                });
            PlaylistComponent playlist (engine);
            playlist.setSimpleHeaders (simple);
            playlist.setBounds (0, 0, 1400, 700);
            playlist.setVisible (true);
            const auto img = playlist.createComponentSnapshot (playlist.getLocalBounds(), true, 1.0f); // (the boxes of the last paint)
            juce::ignoreUnused (img);
            const auto row = playlist.trackRowForSnapshot (1);
            // the band's middle, and its left end (the Pattern layout's lock strip: FL's click there flips the lock)
            juce::Point<int> band;
            int bandY = 0;
            for (int y = row.getBottom() - 1; y > row.getY() && bandY == 0; --y)
                if (playlist.dividerAtForCheck ({ playlist.headerWidthForSnapshot() / 2, y }) == 1)
                    bandY = y;
            if (bandY > 0)
                band = { playlist.headerWidthForSnapshot() / 2, bandY };
            const auto names = [&engine] {
                juce::StringArray n;
                for (const auto& t : engine.getSong().playlistTracks)
                    n.add (lynx::utf8text::toJuce (t.name));
                return n;
            };
            const auto before = names();
            const auto layout = juce::String (simple ? "Simple" : "Pattern");
            check ("#469 " + layout + ": a resize band found under track 2", band.y > 0);
            // the band's left end (the Pattern layout's lock strip, x < 8), looked up again before its double click: the
            // first one may have locked the row to another size
            const auto findLeftEnd = [&playlist] {
                const auto r = playlist.trackRowForSnapshot (1);
                for (int y = r.getBottom() + 3; y > r.getY(); --y)
                    for (int x = 2; x < 8; ++x)
                        if (playlist.dividerAtForCheck ({ x, y }) == 1)
                            return juce::Point<int> { x, y };
                return juce::Point<int>();
            };
            if (! simple)
                check ("#469 Pattern: the band reaches the lock strip", findLeftEnd().y > 0);
            for (const auto leftOne : { false, true })
                if (const auto at = leftOne ? findLeftEnd() : band; at.y > 0)
                {
                    const auto where = leftOne ? juce::String ("its left end") : juce::String ("its middle");
                    doubleClick (playlist, at);
                    settle (60);
                    const auto* modal = juce::Component::getCurrentlyModalComponent();
                    check ("#469 " + layout + ": a double click on the band (" + where + ") opens no rename window", modal == nullptr,
                           modal != nullptr ? juce::String (typeid (*modal).name()) + " \"" + modal->getName() + "\" at " + at.toString() : juce::String());
                    check ("#469 " + layout + ": no track was renamed (" + where + ")", names() == before);
                    closeModals();
                }
        }

        // ===== #470: the Simple header's double click; #473: the row under the last track; #467: the FX count ===========
        {
            AudioEngine engine (false);
            simpleSong (engine);
            PlaylistComponent playlist (engine);
            playlist.setSimpleHeaders (true);
            playlist.setBounds (0, 0, 1400, 700);
            playlist.setVisible (true);
            int notesOpened = -1;
            playlist.onOpenTrackClipNotes = [&notesOpened] (int track) { notesOpened = track; };
            const auto paintNow = [&playlist] { juce::ignoreUnused (playlist.createComponentSnapshot (playlist.getLocalBounds(), true, 1.0f)); };
            paintNow();
            const auto& boxes = playlist.simpleNameTargets();
            const auto keys = 0, voice = 1;
            check ("#470: the Simple headers' names were laid out", boxes.count (keys) == 1 && boxes.count (voice) == 1);
            if (boxes.count (keys) == 1 && boxes.count (voice) == 1)
            {
                for (const auto track : { keys, voice })
                {
                    const auto name = boxes.at (track);
                    const auto onName = juce::Point<int> (name.getX() + 6, name.getCentreY());
                    check ("#470: the name of track " + juce::String (track + 1) + " is a name hit", playlist.simpleNameHitForCheck (track, onName));
                    doubleClick (playlist, onName);
                    settle (60);
                    check ("#470: a double click on the name of track " + juce::String (track + 1) + " renames it", modalShown());
                    closeModals();
                }
                // elsewhere on the Instrument track's header (right of its name, left of M): its notes, as its clip opens
                const auto name = boxes.at (keys);
                // right of the short name "Keys", on none of the header's controls (other checks of --selftest may have
                // left switches on that add some: an input, a version chip...)
                auto beside = juce::Point<int> (name.getRight() - 4, name.getCentreY());
                for (int x = name.getRight() - 4; x > name.getX(); x -= 2)
                    if (const juce::Point<int> q { x, name.getCentreY() };
                        ! playlist.simpleNameHitForCheck (keys, q) && playlist.headerPartsAtForCheck (keys, q).isEmpty())
                    {
                        beside = q;
                        break;
                    }
                check ("#470: right of a short name is not the name", ! playlist.simpleNameHitForCheck (keys, beside)
                                                                         && playlist.headerPartsAtForCheck (keys, beside).isEmpty(),
                       playlist.headerPartsAtForCheck (keys, beside));
                notesOpened = -1;
                closeModals();
                const auto modalBefore = modalName();
                doubleClick (playlist, beside);
                settle (60);
                // (the claim is about the rename window; in --selftest a menu of another check's has shown up here)
                const auto* afterwards = juce::Component::getCurrentlyModalComponent();
                check ("#470: a double click beside the Instrument track's name opens its notes, not the rename window",
                       notesOpened == keys && (afterwards == nullptr || ! juce::String (typeid (*afterwards).name()).contains ("NameAndColourWindow")), "opened " + juce::String (notesOpened) + modalName()
                                                                  + (modalBefore.isNotEmpty() ? " (before it" + modalBefore + ")" : juce::String()));
                closeModals();
                snap (playlist, { 0, playlist.trackRowForSnapshot (0).getY(), playlist.headerWidthForSnapshot() + 420, 300 }, "simple-headers");
            }

            // #473: the row under the last track: no highlight, no "Track 4" in the hint bar, no rename
            const auto lane = playlist.dropLaneTrackForCheck();
            const auto laneRow = playlist.trackRowForSnapshot (lane);
            const auto inGrid = juce::Point<int> (playlist.headerWidthForSnapshot() + 200, laneRow.getCentreY());
            check ("#473: the row under the last track is no track under the pointer", playlist.hoverTrackForCheck (inGrid) < 0,
                   "track " + juce::String (playlist.hoverTrackForCheck (inGrid)));
            const auto hint = playlist.hintAt (inGrid);
            check ("#473: the hint bar does not call it \"Track " + juce::String (lane + 1) + "\"",
                   ! (hint.text + " " + hint.value).contains (tr ("Track {0}", { juce::String (lane + 1) }))
                       && ! hint.value.contains (tr ("Track {0}", { "0" })), hint.text + " | " + hint.value);
            doubleClick (playlist, { 40, laneRow.getCentreY() });
            settle (60);
            check ("#473: a double click on its header renames nothing", ! modalShown());
            closeModals();
            playlist.mouseMove (event (playlist, inGrid, {}, 0));
            snap (playlist, { 0, playlist.trackRowForSnapshot (0).getY(), 900, 320 }, "simple-ghost-row-hover");

            // #467: the Guitar track's chain preset: BandLab's pill, or (the switch) the usual "FX n" button
            const auto guitar = 2;
            simpletracks::fxShowsCount = false;
            paintNow();
            const auto pill = playlist.trackFxForSnapshot (guitar).getWidth();
            const auto plain = playlist.trackFxForSnapshot (voice).getWidth();
            snap (playlist, { 0, playlist.trackRowForSnapshot (0).getY(), playlist.headerWidthForSnapshot(), 260 }, "fx-pill-preset");
            simpletracks::fxShowsCount = true;
            playlist.repaint();
            paintNow();
            const auto counted = playlist.trackFxForSnapshot (guitar).getWidth();
            snap (playlist, { 0, playlist.trackRowForSnapshot (0).getY(), playlist.headerWidthForSnapshot(), 260 }, "fx-count-switch");
            check ("#467: a chain preset widens the pill (BandLab, the default)", pill > plain, juce::String (pill) + " vs " + juce::String (plain));
            check ("#467: with the switch the preset's track keeps the usual FX button", counted == plain, juce::String (counted) + " vs " + juce::String (plain));
            simpletracks::fxShowsCount = false;
        }

        // ===== #466: the TRACK box shows the number only; the hint bar names the insert ================================
        {
            AudioEngine engine (false);
            engine.editSongStructural ([] (Song& s) {
                ChannelDef c;
                c.name = "Lead";
                c.mixerTrack = 3;
                s.channels.push_back (c);
                if ((int) s.mixer.size() <= 3)
                    s.mixer.resize (4);
                s.mixer[3].name = "Drum bus with a long name";
            });
            if (auto strip = makeChannelHeaderControls (engine, (int) engine.getSong().channels.size() - 1))
            {
                strip->setSize (channelHeaderControlsWidth(), 64);
                const auto [box, value] = channelTrackBoxForCheck (*strip);
                check ("#466: the TRACK box shows the number only", box == "3", box);
                check ("#466: its hint names the insert", value.contains ("Drum bus"), value);
                snap (*strip, {}, "track-box");
            }
            else
                check ("#466: the channel strip was made", false);
            // round 190zg: routed to the Master the box shows FL's "---" (FL 2026: "808 Kick (Master)", box "---"; LYNX
            // showed "M..."), its hint still names the Master
            engine.editSongStructural ([] (Song& s) { s.channels.back().mixerTrack = 0; });
            if (auto strip = makeChannelHeaderControls (engine, (int) engine.getSong().channels.size() - 1))
            {
                strip->setSize (channelHeaderControlsWidth(), 64);
                const auto [box, value] = channelTrackBoxForCheck (*strip);
                check ("190zg: routed to the Master, the TRACK box shows FL's \"---\"", box == "---", box);
                check ("190zg: its hint names the Master", value.contains (tr ("Master")), value);
                // round 190zg (sub-round b's K-a11yScreenReader d5a8e4, the channel window's knobs): each header knob is a
                // slider for a screen reader, with its name and its value
                // (a handler exists only on screen: the strip goes on the desktop for the walk, as sub-round b's check does)
                strip->addToDesktop (juce::ComponentPeer::windowIsTemporary);
                strip->setVisible (true);
                int sliders = 0;
                juce::String firstTitle;
                for (auto* child : strip->getChildren())
                    if (auto* h = child->getAccessibilityHandler(); h != nullptr && h->getRole() == juce::AccessibilityRole::slider && h->getValueInterface() != nullptr)
                    {
                        if (firstTitle.isEmpty())
                            firstTitle = h->getTitle();
                        ++sliders;
                    }
                check ("190zg: the header's knobs read as sliders with a name (PAN VOL PITCH RANGE TRACK)", sliders >= 5 && firstTitle.isNotEmpty(),
                       juce::String (sliders) + " " + firstTitle);
                strip->removeFromDesktop();
            }
        }

        // ===== #471: Tab / arrows move a focus ring over the dialog's buttons, Enter / Space press it ===================
        {
            auto window = std::make_unique<ui::dialog::Dialog> (tr ("Confirm"), 400, juce::MessageBoxIconType::QuestionIcon);
            window->setSentence (ui::dialog::sentence (tr ("Save changes to {0}?"), "song.lynx", theme::font (theme::type::title)));
            window->addDialogButton (tr ("Save"), 1, true, false, "y");
            window->addDialogButton (tr ("Discard"), 2, false, false, "n");
            window->addDialogButton (tr ("Cancel"), 0, false, true);
            int pressed = -1;
            for (int i = 0; i < window->numDialogButtons(); ++i)
                window->dialogButton (i)->onClick = [&pressed, i] { pressed = i; };
            const auto key = [&window] (int code, juce::ModifierKeys m = {}) { return window->keyPressed (juce::KeyPress (code, m, 0)); };
            check ("#471: no ring before a key", window->focusRingIndex() == -1);
            key (juce::KeyPress::returnKey);
            settle (30); // (Button::triggerClick is asynchronous)
            check ("#471: Enter presses the highlighted button (Save) as before", pressed == 0);
            pressed = -1;
            key (juce::KeyPress::tabKey);
            check ("#471: the first Tab shows the ring on the highlighted button", window->focusRingIndex() == 0);
            snap (*window, {}, "dialog-ring-save");
            key (juce::KeyPress::tabKey);
            check ("#471: Tab moves it to Discard", window->focusRingIndex() == 1);
            key (juce::KeyPress::rightKey);
            check ("#471: Right moves it to Cancel", window->focusRingIndex() == 2);
            snap (*window, {}, "dialog-ring-cancel");
            key (juce::KeyPress::rightKey);
            check ("#471: and wraps to Save", window->focusRingIndex() == 0);
            key (juce::KeyPress::leftKey);
            key (juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier);
            check ("#471: Left and Shift+Tab go back", window->focusRingIndex() == 1);
            key (juce::KeyPress::spaceKey);
            settle (30);
            check ("#471: Space presses the button with the ring (Discard)", pressed == 1);
            pressed = -1;
            key (juce::KeyPress::returnKey);
            settle (30);
            check ("#471: and so does Enter", pressed == 1);

            // the Alert form (JUCE's buttons): the same keys, in the row's order on screen
            ui::dialog::Alert alert (tr ("Delete"), tr ("Delete selected"), juce::MessageBoxIconType::QuestionIcon);
            alert.addButton (tr ("Delete"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            alert.addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            int alertPressed = -1;
            for (int i = 0; i < alert.getNumButtons(); ++i)
                alert.getButton (i)->onClick = [&alertPressed, i] { alertPressed = i; };
            alert.keyPressed (juce::KeyPress (juce::KeyPress::tabKey));
            const auto& row = alert.buttonsOnScreen();
            const auto first = alert.focusRingIndex();
            check ("#471 Alert: Tab shows the ring on the Return button",
                   first >= 0 && first < (int) row.size() && row[(std::size_t) first] == alert.getButton (0));
            alert.keyPressed (juce::KeyPress (juce::KeyPress::leftKey));
            const auto second = alert.focusRingIndex();
            check ("#471 Alert: Left moves it", second >= 0 && second != first);
            snap (alert, {}, "alert-ring");
            alert.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
            settle (30);
            check ("#471 Alert: Space presses it", second >= 0 && second < (int) row.size() && alertPressed >= 0
                                                       && alert.getButton (alertPressed) == row[(std::size_t) second]);
        }
        closeModals();

        // ===== #454: a live accent change reaches buttons and plugin pages built before it =============================
        {
            IconButton tool ("tool", Icon::draw);
            tool.setClickingTogglesState (true);
            tool.setOnColour (theme::colour::accent.withAlpha (0.3f)); // (EditorTools' tool buttons)
            tool.setIconColourWhenOn (theme::colour::accentHover);
            tool.setToggleState (true, juce::dontSendNotification);
            tool.setSize (40, 32);
            IconButton plain ("plain", Icon::metronome);
            plain.setClickingTogglesState (true);
            plain.setToggleState (true, juce::dontSendNotification);
            plain.setSize (40, 32);
            snap (plain, {}, "accent-before");
            const auto blue = juce::Colour (0xff2f6fed);
            auto bluePalette = keep.palette; // (as Settings › Theme sets an accent: the palette, then the windows)
            bluePalette.accent = blue.getARGB();
            bluePalette.accentHover = blue.brighter (0.2f).getARGB();
            bluePalette.accentPressed = blue.darker (0.2f).getARGB();
            bluePalette.accentMuted = blue.darker (0.6f).getARGB();
            theme::setPalette (bluePalette);
            const auto bluish = [] (juce::Colour c) { return c.getBlue() > c.getRed() + 40; };
            const auto centre = [] (juce::Component& c) {
                const auto im = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
                return im.getPixelAt (4, im.getHeight() / 2);
            };
            check ("#454: a default switch's on fill follows a live accent change", bluish (centre (plain)), centre (plain).toDisplayString (true));
            const auto toolFill = centre (tool);
            check ("#454: a faded accent (a tool button's 30 % fill) follows it too", toolFill.getBlue() > toolFill.getRed(), toolFill.toDisplayString (true));
            check ("#454 (owner): the plugin crimson follows the accent", skin::colour::crimson.get() == blue);
            check ("#454 (owner): record red stays red", theme::colour::record.getRed() > theme::colour::record.getBlue());
            snap (plain, {}, "accent-after");
            snap (tool, {}, "accent-tool-after");
            theme::setPalette (keep.palette);
        }

        // ===== #468: the output guard's notice; #462: the About text =================================================
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1400, 800);
            settle (60);
            ui::clearNotices();
            ui.outputGuardTrippedForCheck();
            settle (40);
            check ("#468: a mute by the output guard shows a notice", ui::shownNoticeCount() == 1);
            if (auto* card = ui::shownNotice (0))
                snap (*card, {}, "output-guard-notice");
            ui::clearNotices();
            ui::postNotice ({}, 0); // (the hint bar's copy of the notice too: the checks after this one read the hint bar)
            if (auto about = MainComponent::makeAboutWindow())
            {
                snap (*about, {}, "about");
                check ("#462: the About window was made", about->getHeight() > 300);
            }
        }
        // ===== #450: LYNX.exe without high-entropy VA (as FL64.exe; scripts/pe_no_heva.py), ASLR and DEP on =============
#if JUCE_WINDOWS && (defined (_M_X64) || defined (__x86_64__))
        if (const auto* image = static_cast<const unsigned char*> (juce::Process::getCurrentModuleInstanceHandle()))
        {
            std::uint32_t pe = 0;
            std::uint16_t magic = 0, characteristics = 0;
            std::memcpy (&pe, image + 0x3c, sizeof (pe));
            std::memcpy (&magic, image + pe + 24, sizeof (magic));
            std::memcpy (&characteristics, image + pe + 24 + 70, sizeof (characteristics));
            check ("#450: LYNX.exe has no high-entropy VA (a legacy VST2 keeping a pointer in 32 bits works, as in FL), ASLR and DEP on",
                   magic == 0x20b && (characteristics & 0x20) == 0 && (characteristics & 0x40) != 0 && (characteristics & 0x100) != 0,
                   "DllCharacteristics 0x" + juce::String::toHexString ((int) characteristics));
        }
        else
            check ("#450: the exe's header was found", false);
#endif
        closeModals();
        check ("no window left open", ! modalShown());
        return result;
#endif
    }
