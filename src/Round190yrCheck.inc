    // Round 190yr (0.1.35 GitHub issues): #505 the in-place type-in box survives the focus the window gets back late (Linux)
    // and still cancels on a focus change after that; #479 the swing hint's reasons; #508 "Silence at start" in the exported
    // file; #503 visual spacers (the track menu, the rows below move down, saved only when set); #501 the glide's switch
    // (off: the wheel jumps at once, to where the glide ends); #504 the Settings' Denominator. Included in the app class of
    // Main.cpp; --round190yrtest <report> [<shot prefix>] and --selftest "round190yr". Opens no menu on screen. Shots (with a
    // prefix): <prefix>-<name>.png and @150.png.
    juce::String yrShots;
    void yrSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (yrShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (yrShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190yrCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        yrShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        // (integration 190yx: as Round190yqCheck.inc; juce::detail::dispatchNextMessageOnSystemQueue is not on macOS)
        juce::ignoreUnused (check);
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
        const auto findAll = [] (juce::Component& root, auto&& keep) {
            std::vector<juce::Component*> out;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                if (keep (c))
                    out.push_back (&c);
                for (auto* child : c.getChildren())
                    walk (*child);
            };
            walk (root);
            return out;
        };

        // ---- #479: why the swing knob changed nothing (TESTBEAT: every hit on an eighth; its drums at Swing mix 0)
        {
            auto s = Song::makeDefault();
            s.swing = 1.0f;
            s.patterns.assign (1, {});
            for (int k = 0; k < 8; ++k)
            {
                Note n;
                n.channel = 0;
                n.key = 60;
                n.start = (std::int64_t) k * ppq / 2; // (eighths)
                n.length = ppq / 4;
                s.patterns[0].notes.push_back (n);
            }
            const auto eighths = MainComponent::swingSilentReason (s);
            check ("479 notes on eighths and beats only: the hint says swing moves the off-beat 1/16 steps", eighths.contains ("1/16"), eighths);
            Note off;
            off.channel = 0;
            off.key = 62;
            off.start = ppq / 4; // (step 2)
            off.length = ppq / 4;
            s.patterns[0].notes.push_back (off);
            s.channels[0].swingMix = 0.0f;
            const auto mix = MainComponent::swingSilentReason (s);
            check ("479 an off-beat 1/16 on a channel at Swing mix 0: the hint names the Swing mix", mix.contains ("Swing mix"), mix);
            s.channels[0].swingMix = 1.0f;
            check ("479 an off-beat 1/16 that swings: no hint", MainComponent::swingSilentReason (s).isEmpty());
            s.swing = 0.0f;
            check ("479 swing at 0: no hint", MainComponent::swingSilentReason (s).isEmpty());
        }

        // ---- #508: "Silence at start": the same music, after that many seconds of digital silence
        {
            auto s = Song::makeDefault();
            s.patterns.assign (1, {});
            Note n;
            n.channel = 0;
            n.key = 60;
            n.start = 0;
            n.length = 2 * ppq;
            s.patterns[0].notes.push_back (n);
            Clip clip;
            clip.kind = ClipKind::pattern;
            clip.pattern = 0;
            clip.length = 4 * ppq;
            s.playlist = { clip };
            const auto render = [] (const Song& song, double lead, juce::String& error) {
                exportopts::Options o;
                o.wavBits = 32;
                o.dither = exportopts::DitherMode::none;
                o.tail = exportopts::TailMode::cut;
                o.leadSeconds = lead;
                const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx190yr-lead-" + juce::String (juce::Random::getSystemRandom().nextInt()) + ".wav");
                juce::AudioBuffer<float> buffer;
                ExportJob job (song, o, file);
                if (job.run ([] (double) { return true; }, error))
                {
                    juce::AudioFormatManager formats;
                    formats.registerBasicFormats();
                    if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file)); reader != nullptr)
                    {
                        buffer.setSize ((int) reader->numChannels, (int) reader->lengthInSamples);
                        reader->read (&buffer, 0, buffer.getNumSamples(), 0, true, true);
                    }
                }
                file.deleteFile();
                return buffer;
            };
            juce::String error;
            const auto plain = render (s, 0.0, error);
            const auto led = render (s, 1.0, error);
            const auto lead = 44100;
            check ("508 the file is one second longer", plain.getNumSamples() > 0 && led.getNumSamples() == plain.getNumSamples() + lead,
                   error + " " + juce::String (plain.getNumSamples()) + " / " + juce::String (led.getNumSamples()));
            auto silent = led.getNumSamples() >= lead;
            for (int c = 0; c < led.getNumChannels() && silent; ++c)
                silent = led.getMagnitude (c, 0, lead) == 0.0f;
            check ("508 its first second is digital silence", silent);
            auto same = plain.getNumChannels() == led.getNumChannels() && led.getNumSamples() == plain.getNumSamples() + lead;
            for (int c = 0; c < plain.getNumChannels() && same; ++c)
                for (int i = 0; i < plain.getNumSamples() && same; ++i)
                    same = plain.getSample (c, i) == led.getSample (c, i + lead);
            check ("508 then the same music, sample for sample", same && plain.getMagnitude (0, plain.getNumSamples()) > 0.001f);
        }

        // ---- #505: the box keeps the focus the window takes back late, then cancels on a focus change as before
        {
            juce::Component host, other;
            host.setSize (600, 300);
            other.setWantsKeyboardFocus (true);
            other.setBounds (20, 200, 100, 30);
            host.addAndMakeVisible (other);
            host.addToDesktop (juce::ComponentPeer::windowHasTitleBar);
            host.setVisible (true);
            host.toFront (true);
            settle (150);
            bool accepted = false;
            auto* box = ui::openInlineTypeIn ("0", "Semitones", [&accepted] (const juce::String&) { accepted = true; }, 202, &host,
                                              host.localPointToGlobal (juce::Point<int> (40, 40)));
            check ("505 the box opens", box != nullptr);
            const auto focusable = host.getPeer() != nullptr && host.getPeer()->isFocused();
            if (box != nullptr)
                yrSnap (host, {}, "505-box");
            if (box != nullptr && ! focusable)
                log << "505: the window has no keyboard focus here (no window manager): the focus part is skipped\n";
            if (box != nullptr && focusable)
            {
                other.grabKeyboardFocus(); // (what X11 did: the window's focus confirmed late, given back to what had it)
                settle (200);
                const auto stays = ui::InlineTypeInHolder::get().box.get() == box && ! box->isFinished();
                check ("505 a focus change right after it opened: the box stays open", stays);
                juce::TextEditor* editor = nullptr;
                if (stays)
                    for (auto* c : box->getChildren())
                        if (auto* t = dynamic_cast<juce::TextEditor*> (c))
                            editor = t;
                check ("505 ...and its text box has the keyboard again", editor != nullptr && editor->hasKeyboardFocus (false));
                settle (1100); // (past the settling second)
                other.grabKeyboardFocus();
                settle (100);
                check ("505 later, a focus change elsewhere cancels it (FL's click elsewhere)",
                       ui::InlineTypeInHolder::get().box == nullptr && ! accepted);
            }
            if (auto& holder = ui::InlineTypeInHolder::get(); holder.box != nullptr)
                holder.box.reset();
            host.removeFromDesktop();
            settle (50);
        }

        // ---- #503: visual spacers in the Pattern layout's Playlist
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 900);
            auto& playlist = main->getPlaylistForSnapshot();
            settle (50);
            const auto plainJson = ProjectFile::toJson (engine.getSong(), false);
            check ("503 a project without spacers saves no spacer key", ! plainJson.contains ("playlistTrackSpacers"));
            const auto gapBefore = playlist.trackYForSnapshot (2) - playlist.trackYForSnapshot (1);
            const auto menu = playlist.trackMenuForCheck (1);
            const juce::PopupMenu* spacing = nullptr;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().text == tr ("Visual spacer"))
                    spacing = it.getItem().subMenu.get();
            check ("503 the track menu has Visual spacer", spacing != nullptr);
            bool ran = false;
            if (spacing != nullptr)
                for (juce::PopupMenu::MenuItemIterator it (*spacing); it.next();)
                    if (it.getItem().text == tr ("Insert spacer below") && it.getItem().action && it.getItem().isEnabled)
                        it.getItem().action(), ran = true;
            settle (50);
            check ("503 Insert spacer below sets the track's spacer", ran && spacers::below (engine.getSong(), 1));
            const auto gapAfter = playlist.trackYForSnapshot (2) - playlist.trackYForSnapshot (1);
            check ("503 the rows below move down by the spacer", gapAfter == gapBefore + spacers::gapHeight,
                   juce::String (gapBefore) + " -> " + juce::String (gapAfter));
            check ("503 a click in the band is no new row: the row above's", playlist.trackAtYForSnapshot (playlist.trackYForSnapshot (2) - 3) == 1);
            if (yrShots.isNotEmpty())
            {
                playlist.repaint();
                yrSnap (playlist, playlist.getLocalBounds().withHeight (juce::jmin (playlist.getHeight(), 420)), "503-spacer");
            }
            const auto json = ProjectFile::toJson (engine.getSong(), false);
            juce::String error;
            const auto back = ProjectFile::fromJson (json, error);
            check ("503 saved and read back", json.contains ("playlistTrackSpacers") && back.has_value() && spacers::below (*back, 1) && ! spacers::below (*back, 0), error);
            engine.undo();
            settle (50);
            check ("503 one undo step takes it away", ! spacers::below (engine.getSong(), 1)
                                                           && playlist.trackYForSnapshot (2) - playlist.trackYForSnapshot (1) == gapBefore);
            spacers::enabled = false;
            engine.editSong ([] (Song& s) { spacers::set (s, 1, true); });
            settle (50);
            playlist.repaint();
            check ("503 the extra off: the rows sit together (the spacer stays in the project)",
                   playlist.trackYForSnapshot (2) - playlist.trackYForSnapshot (1) == gapBefore && spacers::below (engine.getSong(), 1));
            spacers::enabled = true;

            // ---- #501: the glide's switch: off, a notch of the wheel jumps at once to where the glide ends
            {
                const auto before = playlist.viewForSnapshot();
                juce::MouseWheelDetails wheel {};
                wheel.deltaY = -0.25f;
                const auto at = playlist.getLocalBounds().getCentre().toFloat();
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                const juce::MouseEvent e (source, at, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &playlist, &playlist, now, at, now, 1, false);
                const auto smoothBefore = ui::motion::smoothView();
                ui::motion::smoothView() = false;
                static_cast<juce::Component&> (playlist).mouseWheelMove (e, wheel);
                const auto jumped = playlist.viewForSnapshot();
                const auto movedAtOnce = jumped.scrollTicks != before.scrollTicks || jumped.scrollY != before.scrollY;
                playlist.setScrollYForSnapshot (before.scrollY);
                ui::motion::smoothView() = true;
                const auto start = playlist.viewForSnapshot();
                static_cast<juce::Component&> (playlist).mouseWheelMove (e, wheel);
                settle (600);
                const auto glided = playlist.viewForSnapshot();
                ui::motion::smoothView() = smoothBefore;
                check ("501 off: the wheel's notch moves the view at once", movedAtOnce);
                if (playlist.getPeer() == nullptr) // (the glide's frames come at the display's refresh: none off screen)
                    log << "501: the Playlist is off screen here: the glide's end is not checked\n";
                else
                    check ("501 on: the glide ends where the jump went",
                       std::abs ((glided.scrollTicks - start.scrollTicks) - (jumped.scrollTicks - before.scrollTicks)) < 1.0
                           && std::abs ((glided.scrollY - start.scrollY) - (jumped.scrollY - before.scrollY)) <= 1,
                       juce::String (jumped.scrollTicks - before.scrollTicks) + " / " + juce::String (glided.scrollTicks - start.scrollTicks) + ", "
                           + juce::String (jumped.scrollY - before.scrollY) + " / " + juce::String (glided.scrollY - start.scrollY));
            }
            main.reset();
            settle (30);
        }

        // ---- #504: Settings › Project's Denominator (time-signature mode): FL's 2 / 4 / 8 / 16
        {
            AudioEngine engine { false };
            auto song = Song::makeDefault();
            song.timeSignatureMode = true;
            song.bpm = 96.0;
            song.beatsPerBar = 6;
            engine.setSong (song);
            if (auto panel = makeSettingsPanel (engine, SettingsPage::project))
            {
                panel->setSize (900, 700);
                const auto boxes = findAll (*panel, [] (juce::Component& c) {
                    auto* b = dynamic_cast<juce::ComboBox*> (&c);
                    return b != nullptr && b->getNumItems() == 4 && b->getItemText (0) == "2" && b->getItemText (3) == "16";
                });
                auto* box = boxes.empty() ? nullptr : dynamic_cast<juce::ComboBox*> (boxes.front());
                check ("504 the Denominator list: 2, 4, 8, 16, shown in time-signature mode", box != nullptr && box->isVisible() && box->getSelectedId() == 4);
                if (box != nullptr)
                {
                    box->setSelectedId (8, juce::sendNotificationSync);
                    settle (30);
                    check ("504 8 sets the song's beat unit", engine.getSong().beatUnit == 8, juce::String (engine.getSong().beatUnit));
                    // the owner's decision: BPM stays in quarter notes; 6/8 at 96 BPM is felt as dotted quarter = 64
                    const auto hints = findAll (*panel, [] (juce::Component& c) {
                        auto* l = dynamic_cast<juce::Label*> (&c);
                        return l != nullptr && l->isVisible() && l->getText().startsWith (tr ("BPM counts quarter notes, as in FL Studio: {0} = {1}").upToFirstOccurrenceOf (":", false, false));
                    });
                    const auto hint = hints.empty() ? juce::String() : dynamic_cast<juce::Label*> (hints.front())->getText();
                    check ("504 6/8 at 96 BPM: the hint says dotted quarter = 64", hint.contains (tr ("dotted quarter")) && hint.endsWith ("= 64"), hint);
                    if (yrShots.isNotEmpty())
                        yrSnap (*panel, {}, "504-denominator");
                    box->setSelectedId (4, juce::sendNotificationSync);
                    settle (30);
                    check ("504 back to 4", engine.getSong().beatUnit == 4 || engine.getSong().beatUnit == 0, juce::String (engine.getSong().beatUnit));
                }
            }
            else
                check ("504 the Project page", false);
        }
        return result;
#endif
    }
