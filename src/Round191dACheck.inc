    // Round 191d sub-round A (0.1.35, NOTES-SWEEP must-haves): the Pattern layout's Browser lists its folder roots in FL
    // 2026's order (A15c), a damaged file's reader text is marked as technical English (B24), a disabled label takes the
    // one disabled alpha (C8), the Plugin performance monitor names the heaviest mixer tracks in all (C35) and the Pattern /
    // Clip-launch tours start with the first step in a new song (A15d), and a stem extraction's progress shows on its
    // source clip (B6). Included in the app class of Main.cpp;
    // --round191datest <report> and --selftest "round191da". Opens no window.
    juce::String round191daCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if JUCE_MAC
        // (round 191f: as 190sk's and 190sq's checks: the selftest has no message pump on macOS, and
        // juce::detail::dispatchNextMessageOnSystemQueue exists only in JUCE's Linux and Windows message loops)
        log << "skipped on macOS (the selftest has no message pump there)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
#if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#elif JUCE_MAC // (round 191h-C: JUCE has dispatchNextMessageOnSystemQueue on Linux / Windows only; as Stab190rpCheck.inc)
                for (int i = 0; i < 256 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
#endif
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        // ---- A15c: FL 2026's root order (round 190wt FL-PROOF Q5) in the Pattern layout's ALL tab
        {
            const auto layoutBefore = layoutstyle::current();
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine offline (false);
            const auto keepPrefs = BrowserComponent::readPrefs;
            BrowserComponent::readPrefs = false;
            {
                BrowserComponent browser (offline);
                browser.setSize (260, 900);
                browser.setTab (BrowserComponent::allTab);
                settle (30);
                const auto labels = browser.rowLabelsForCheck();
                // FL's order, by the names LYNX gives these roots (a root this PC lacks is skipped)
                const juce::StringArray flOrder { tr ("Current project"), tr ("Recent files"), tr ("Plugin database"), tr ("Plugin presets"),
                                                  tr ("Synth presets (FL)"), tr ("3x Osc presets (FL)"), tr ("Mixer presets"), tr ("Scores"),
                                                  tr ("Backup"), tr ("Clipboard files"), tr ("FL demo projects"), tr ("FL samples (Packs)"),
                                                  tr ("Recorded"), tr ("Rendered"), tr ("Speech (FL)"), tr ("Speech") };
                int last = -1, found = 0;
                juce::String outOfOrder;
                for (const auto& name : flOrder)
                    if (const auto at = labels.indexOf (name); at >= 0)
                    {
                        ++found;
                        if (at < last)
                            outOfOrder << name << " ";
                        last = juce::jmax (last, at);
                    }
                check ("A15c Browser: the FL roots in FL 2026's order", outOfOrder.isEmpty() && found >= 4,
                       outOfOrder + "| " + labels.joinIntoString (", ").substring (0, 400));
                // LYNX's own roots after FL's
                juce::String early;
                for (const auto& own : { tr ("Recent downloads"), tr ("Documents"), tr ("Music"), tr ("Desktop"), tr ("Downloads") })
                    if (const auto at = labels.indexOf (own); at >= 0 && at < last)
                        early << own << " ";
                check ("A15c ... LYNX's own roots (Recent downloads, Documents, Music...) follow FL's", early.isEmpty(), early);
            }
            BrowserComponent::readPrefs = keepPrefs;
            layoutstyle::setCurrent (layoutBefore);
        }

        // ---- B24: a damaged file's reader text, marked as technical English
        {
            const auto text = ui::readableReason (juce::String (saferead::damaged ("nested too deep at offset 4096").c_str()));
            check ("B24 the reader's words are marked as technical English", text.contains ("Technical detail (in English): nested too deep at offset 4096")
                                                                                 || i18n::current() != "en", text);
            check ("B24 ... translated in the tables", tr ("Technical detail (in English): {0}") != "Technical detail (in English): {0}" || i18n::current() == "en");
            check ("B24 ... a plain error stays as it is", ui::readableReason ("file not found") == "file not found");
        }

        // ---- C8: a disabled label's text at the one disabled alpha
        {
            juce::Label label ({}, "Disabled");
            label.setColour (juce::Label::textColourId, juce::Colours::white);
            label.setColour (juce::Label::backgroundColourId, juce::Colours::black);
            label.setFont (theme::font (theme::type::body, true));
            label.setBounds (0, 0, 120, 24);
            label.setEnabled (false);
            juce::Image image (juce::Image::RGB, 120, 24, true);
            {
                juce::Graphics g (image);
                lookAndFeel.drawLabel (g, label);
            }
            int brightest = 0;
            for (int y = 0; y < 24; ++y)
                for (int x = 0; x < 120; ++x)
                    brightest = juce::jmax (brightest, (int) image.getPixelAt (x, y).getGreen());
            const auto expected = juce::roundToInt (255.0f * theme::colour::disabledAlpha);
            check ("C8 a disabled label's text at theme::colour::disabledAlpha", std::abs (brightest - expected) <= 3,
                   juce::String (brightest) + " vs " + juce::String (expected));
        }

        // ---- C35: the heaviest mixer tracks in all (core/PluginMonitor.h trackSums) and the monitor's line
        {
            auto song = Song::makeDefault();
            song.channels[0].mixerTrack = 3;
            if (song.channels.size() > 1)
                song.channels[1].mixerTrack = 3;
            std::vector<perfmon::Row> rows;
            perfmon::Row a, b, c, d;
            a.source.channel = 0; a.current = 4.0;
            b.source.channel = 1; b.current = 2.0;
            c.source.track = 3; c.source.slot = 0; c.current = 5.0;
            d.source.track = 0; d.source.slot = 1; d.current = 6.0;
            rows = { a, b, c, d };
            const auto sums = perfmon::trackSums (rows, song);
            const auto ok = sums.size() == 2 && sums[0].track == 3 && std::abs (sums[0].current - 11.0) < 1.0e-9 && sums[0].sources == 3
                            && sums[1].track == 0 && std::abs (sums[1].current - 6.0) < 1.0e-9;
            check ("C35 track sums: the instruments routed to a track plus its slots, highest first", ok,
                   sums.empty() ? juce::String ("none") : juce::String (sums[0].track) + " " + juce::String (sums[0].current));
            AudioEngine offline (false);
            auto panel = makePluginMonitorPanel (offline);
            panel->setSize (840, 380);
            const auto line = pluginMonitorTracksTextForCheck (*panel);
            check ("C35 the monitor names the heaviest mixer tracks", line.startsWith (tr ("Heaviest mixer tracks: {0}").upToFirstOccurrenceOf ("{0}", false, false)), line);
        }

        // ---- A15d: the tours of the Pattern and Clip-launch layouts start with the first step in a new song
        {
            using namespace toolsguide;
            const auto pattern = tourStops (layoutstyle::Style::pattern), clipLaunch = tourStops (layoutstyle::Style::clipLaunch);
            check ("A15d the Pattern tour starts with 'Your first beat'", ! pattern.empty() && pattern.front() == "start.pattern" && findItem ("start.pattern") != nullptr);
            check ("A15d the Clip-launch tour starts with 'Your first clip'", ! clipLaunch.empty() && clipLaunch.front() == "start.clipLaunch"
                                                                                  && findItem ("start.clipLaunch") != nullptr);
            for (const auto* id : { "start.pattern", "start.clipLaunch" })
                if (const auto* item = findItem (id))
                    check (juce::String ("A15d ") + id + ": translated", tr (item->what) != juce::String (item->what) || i18n::current() == "en");
        }
        // ---- B6: a stem extraction's progress on its source clip
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.playlist.clear();
            Clip clip;
            clip.track = 0;
            clip.start = 0;
            clip.length = 4 * song.barTicks();
            clip.uid = 0x191dull;
            song.playlist.push_back (clip);
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 900, 300);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (80.0, 0, 0);
            const auto row = playlist.trackRowForSnapshot (0);
            const auto x = juce::roundToInt (playlist.xOfTickForSnapshot ((double) song.barTicks()));
            const auto probe = [&] {
                const auto image = playlist.createComponentSnapshot (playlist.getLocalBounds(), true, 1.0f);
                return image.getPixelAt (x, row.getBottom() - 5); // (the bar: the clip's bottom 3 px over a 2 px gap)
            };
            const auto none = probe();
            stemprogress::setShown ({ clip.uid, 0.5 });
            settle (20);
            const auto half = probe(); // (bar 1 of 4: inside the filled half)
            stemprogress::setShown ({});
            settle (20);
            const auto after = probe();
            const auto accent = theme::colour::accent;
            const auto near = [] (juce::Colour a, juce::Colour b) {
                return std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue()) <= 24;
            };
            check ("B6 the running extraction's bar fills its source clip's bottom in the accent", near (half, accent) && ! near (none, accent),
                   half.toDisplayString (false) + " / " + none.toDisplayString (false));
            check ("B6 ... and goes with the job", after == none, after.toDisplayString (false));
        }
        return result;
#endif
    }

    // --round191dashot <prefix>: the LYNX side of the pair shots (100 % and 150 %): the Pattern layout's Browser (ALL tab), the
    // Plugin performance monitor with its tracks line, and a disabled label next to an enabled one
    bool runRound191daShot (const juce::String& prefix)
    {
        using namespace lynx;
#if JUCE_MAC
        juce::ignoreUnused (prefix); // (round 191f: no message pump on macOS, as round191daCheck above)
        return false;
#else
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto save = [&prefix] (juce::Component& c, const juce::String& name) {
            savePng (shot::snapshot (c), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
        };
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
#if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#elif JUCE_MAC // (round 191h-C: JUCE has dispatchNextMessageOnSystemQueue on Linux / Windows only; as Stab190rpCheck.inc)
                for (int i = 0; i < 256 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
#endif
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine offline (false);
            BrowserComponent::readPrefs = false;
            BrowserComponent browser (offline);
            browser.setSize (260, 900);
            browser.setTab (BrowserComponent::allTab);
            settle (300);
            save (browser, "browser-roots");
        }
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.playlist.clear();
            Clip clip;
            clip.length = 4 * song.barTicks();
            clip.uid = 0x191dull;
            song.playlist.push_back (clip);
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            playlist.setBounds (0, 0, 900, 300);
            playlist.setVisible (true);
            playlist.setViewForSnapshot (80.0, 0, 0);
            stemprogress::setShown ({ 0x191dull, 0.42 });
            settle (50);
            save (playlist, "stem-progress");
            stemprogress::setShown ({});
        }
        {
            AudioEngine offline (false);
            auto panel = makePluginMonitorPanel (offline);
            panel->setSize (840, 380);
            settle (50);
            save (*panel, "plugin-monitor");
        }
        {
            juce::Component box;
            box.setSize (260, 40);
            juce::Label on ({}, tr ("Enabled")), off ({}, tr ("Disabled"));
            for (auto* l : { &on, &off })
            {
                l->setColour (juce::Label::textColourId, theme::colour::textPrimary);
                l->setFont (theme::font (theme::type::body));
                box.addAndMakeVisible (*l);
            }
            off.setEnabled (false);
            on.setBounds (10, 8, 110, 24);
            off.setBounds (130, 8, 120, 24);
            struct Bg : juce::Component { void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); } } bg;
            bg.setBounds (box.getLocalBounds());
            box.addAndMakeVisible (bg);
            bg.toBack();
            save (box, "disabled-label");
        }
        return true;
#endif
    }
