    // Round 190xm, part "ui" (see Round190xmCheck.inc): #498 (the working-time pause), #481 (right-click on the target
    // channel box), #421 (group frames in the LYNX headers), #377 (the hidden Mixer solo tag), #422 (area tones), #452
    // (the Simple metronome lit), #442 (the save status), #445 (the metronome volume's own read-out). Included in the app
    // class of Main.cpp. Shots: <prefix>-ui-*.png at 100 % and 150 %.
    void round190xmUi (Xm190Kit& kit)
    {
        using namespace lynx;
        struct Keep
        {
            layoutstyle::Style was = layoutstyle::current();
            bool tones = theme::colour::areas::tones, active = workclock::activeOnly, solo = clipcues::insertSolo;
            ~Keep()
            {
                layoutstyle::setCurrent (was);
                theme::colour::areas::tones = tones;
                workclock::activeOnly = active;
                clipcues::insertSolo = solo;
            }
        } keep;

        // ---- #498: FL's clock by default; the extra pauses it, the time so far kept
        {
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            check498 (kit, offline);
        }

        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1400, 820);
        const auto settle = [&offline] {
            for (int k = 0; k < 4; ++k)
                offline.dispatchPendingMessages();
            Xm190Kit::settle (30);
        };

        // ---- #481: a right-click on the piano roll's target channel box asks for that channel's instrument
        {
            Song s = Song::makeDefault();
            offline.setSong (std::move (s));
            settle();
            auto& roll = ui.getPianoRollForSnapshot();
            int opened = -2;
            const auto was = roll.onOpenChannelInstrument;
            roll.onOpenChannelInstrument = [&opened] (int channel) { opened = channel; };
            auto& box = roll.channelBoxForSnapshot();
            box.mouseDown (Xm190Kit::event (box, { 6, 6 }, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier)));
            box.mouseUp (Xm190Kit::event (box, { 6, 6 }, {}));
            Xm190Kit::closeModals();
            kit.check ("#481 right-click on the channel box opens the selected channel's instrument", opened == offline.getSelectedChannel(),
                       juce::String (opened));
            opened = -2;
            box.mouseDown (Xm190Kit::event (box, { 6, 6 }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier)));
            box.mouseUp (Xm190Kit::event (box, { 6, 6 }, {}));
            Xm190Kit::closeModals();
            kit.check ("#481 a left click still opens the list, not the instrument", opened == -2, juce::String (opened));
            roll.onOpenChannelInstrument = was;
        }

        // ---- #421 / #377: a group of three under a header, insert 10 soloed with no track linked to it
        const auto groupSong = [] {
            Song s = Song::makeDefault();
            s.mode = PlayMode::song;
            s.playlistTracks.resize (6);
            const char* names[] = { "Drums", "Keys", "Bass", "Bell", "Pad", "Vox" };
            for (int t = 0; t < 6; ++t)
                s.playlistTracks[(std::size_t) t].name = names[t];
            s.playlistTracks[1].colour = 0xff4aa3a8;
            s.playlistTracks[2].grouped = true;
            s.playlistTracks[3].grouped = true;
            if (s.mixer.size() < 12)
                s.mixer.resize (12);
            s.mixer[10].name = "Reverb bus";
            s.mixer[10].solo = true;
            return s;
        };
        for (const auto style : { layoutstyle::Style::simple, layoutstyle::Style::clipLaunch, layoutstyle::Style::pattern })
        {
            const juce::String name = style == layoutstyle::Style::simple ? "simple" : style == layoutstyle::Style::clipLaunch ? "cliplaunch" : "pattern";
            ui.setLayoutStyle (style);
            offline.setSong (groupSong());
            if (style == layoutstyle::Style::clipLaunch) // (round 190y0: a new song opens in Live's Session view; the Arrangement is wanted here)
                ui.setClipGridView (PlaylistArea::GridView::beside);
            settle();
            if (style == layoutstyle::Style::pattern)
                ui.selectTabForSnapshot (2);
            settle();
            auto& pl = ui.getPlaylistForSnapshot();
            const auto unshown = clipcues::unshownSolos (offline.getSong());
            kit.check ("#377 " + name + ": the soloed insert 10 is one no track shows", unshown == std::vector<int> { 10 });
            if (pl.isVisible() && pl.getWidth() > 0 && pl.getHeight() > 0) // (the check's window is not on the desktop: isShowing is false)
            {
                const auto rows = pl.trackRowForSnapshot (0).getUnion (pl.trackRowForSnapshot (5));
                kit.snap (pl, rows.withX (0).withWidth (juce::jmin (pl.getWidth(), 420)), "ui-421-group-" + name);
                kit.snap (pl, pl.getLocalBounds().removeFromTop (juce::jmin (pl.getHeight(), 140)).removeFromRight (360), "ui-377-solo-tag-" + name);
            }
            else
                kit.check ("#421 " + name + ": the Playlist shows", false);
        }

        // ---- #422: the area tones, on (the default) and off, in the Pattern layout and the Simple one
        for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::simple })
        {
            const juce::String name = style == layoutstyle::Style::simple ? "simple" : "pattern";
            ui.setLayoutStyle (style);
            offline.setSong (Song::makeDefault());
            settle();
            ui.showDesktopForSnapshot (true);
            settle();
            for (const auto on : { true, false })
            {
                theme::colour::areas::tones = on;
                ui.repaint();
                settle();
                kit.snap (ui, {}, "ui-422-tones-" + name + (on ? "-on" : "-off"));
            }
            theme::colour::areas::tones = true;
        }
        kit.check ("#422 the tones differ from the plain surfaces",
                   theme::colour::areas::browser() != theme::colour::bg2 && theme::colour::areas::mixer() != theme::colour::bg1
                       && theme::colour::areas::toolbarTop() != theme::colour::areas::toolbarFoot());

        // ---- #452 / #442: the Simple top bar's metronome lit, the save status without its icon
        {
            ui.setLayoutStyle (layoutstyle::Style::simple);
            offline.setSong (Song::makeDefault());
            settle();
            auto* metronome = ui.toolbarPartForSnapshot ("metronome");
            if (auto* b = dynamic_cast<juce::Button*> (metronome); b != nullptr && b->isVisible() && ! b->getBounds().isEmpty())
            {
                const auto area = b->getBounds().getUnion (ui.toolbarPartForSnapshot ("cycle") != nullptr ? ui.toolbarPartForSnapshot ("cycle")->getBounds() : b->getBounds()).expanded (8);
                b->setToggleState (false, juce::dontSendNotification);
                settle();
                const auto off = ui.createComponentSnapshot (area);
                b->setToggleState (true, juce::dontSendNotification);
                settle();
                const auto on = ui.createComponentSnapshot (area);
                kit.snap (ui, area, "ui-452-metronome-on");
                bool differs = false;
                for (int y = 0; y < on.getHeight() && ! differs; ++y)
                    for (int x = 0; x < on.getWidth() && ! differs; ++x)
                        differs = on.getPixelAt (x, y) != off.getPixelAt (x, y);
                kit.check ("#452 the metronome is drawn lit while on", differs);
                b->setToggleState (false, juce::dontSendNotification);
            }
            else
                kit.check ("#452 the Simple top bar shows the metronome", false);

            // #443: the New-track chooser's Guitar / bass and Loops tiles draw the track icons
            if (auto* simple = ui.getSimpleWorkflowForSnapshot())
                if (auto* chooser = simple->chooserForSnapshot())
                {
                    if (chooser->getWidth() <= 0)
                        chooser->setSize (760, 520);
                    settle();
                    kit.snap (*chooser, {}, "ui-443-new-track");
                }
            Xm190Kit::closeModals();

            ui.setLayoutStyle (layoutstyle::Style::pattern);
            settle();
            if (auto* status = ui.toolbarPartForSnapshot ("status"); status != nullptr && status->isVisible() && ! status->getBounds().isEmpty())
                for (const auto state : { toolbarlayout::SaveState::unsaved, toolbarlayout::SaveState::saved })
                {
                    ui.setSaveStatusForSnapshot (state);
                    settle();
                    kit.snap (ui, status->getBounds().expanded (6), juce::String ("ui-442-status-") + (state == toolbarlayout::SaveState::saved ? "saved" : "unsaved"));
                }
        }

        // ---- #445: a slider with its own read-out gets no value bubble
        {
            juce::Slider plain, owned;
            plain.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            owned.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            ui::setOwnReadout (owned);
            kit.check ("#445 the own read-out mark is set", owned.getProperties().contains ("lynxOwnReadout") && ! plain.getProperties().contains ("lynxOwnReadout"));
        }
        Xm190Kit::closeModals();
    }

    void check498 (Xm190Kit& kit, lynx::AudioEngine& engine)
    {
        using namespace lynx;
        kit.check ("#498 the clock runs by default (FL)", engine.isWorkClockRunning() && ! workclock::activeOnly);
        juce::Thread::sleep (60);
        engine.setWorkClockRunning (false);
        const auto paused = engine.workSecondsNow();
        kit.check ("#498 pausing keeps the time so far", paused >= 0.05, juce::String (paused, 3));
        juce::Thread::sleep (120);
        const auto later = engine.workSecondsNow();
        kit.check ("#498 nothing is added while paused", std::abs (later - paused) < 0.01, juce::String (later - paused, 3));
        engine.setWorkClockRunning (true);
        juce::Thread::sleep (60);
        const auto again = engine.workSecondsNow();
        kit.check ("#498 it runs on after the pause", again > later + 0.03, juce::String (again - later, 3));
    }
