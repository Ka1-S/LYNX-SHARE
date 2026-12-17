    // Round 190zy (issue #528, "Scrolling lags for longer content" in Settings): the cost of one scroll frame on every
    // Settings page. Each page's panel (makeSettingsPanel, as the Settings window shows it) sits in a real window on the
    // display; its scrolling Viewport is moved down in 48 px steps from the top to the bottom and back, and each step's
    // move plus a paint of the whole window into an image (what the scrolled frame repaints) is counted
    // (message-thread instructions, Linux; ms for orientation). Also the page's content height and the message thread's
    // instructions per second with the page shown and nothing moving (its timers).
    // LYNX --settingsscroll190zy <report.tsv> [page,page...]   (a measurement route, not part of --selftest)
    bool settingsScroll190zy (const juce::File& out, const juce::String& onlyList)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::StringArray only;
        only.addTokens (onlyList.toLowerCase(), ",", "");
        only.trim();
        only.removeEmptyStrings();
        juce::StringArray rows { "page\tcontent_h\tview_h\tframes\tinstr_median\tinstr_mean\tinstr_max\tms_median\tidle_instr_s\tcomponents" };
        const platform::ThreadInstructions counter;
        const auto pump = [] (int forMs) {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            while (juce::Time::getMillisecondCounterHiRes() - start < forMs)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (1);
            }
        };
        const auto countComponents = [] (juce::Component& c) {
            int n = 0;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& x) { ++n; for (auto* k : x.getChildren()) walk (*k); };
            walk (c);
            return n;
        };
        const std::vector<std::pair<SettingsPage, const char*>> pages { { SettingsPage::project, "project" }, { SettingsPage::info, "info" },
                                                                         { SettingsPage::files, "files" },     { SettingsPage::general, "general" },
                                                                         { SettingsPage::audio, "audio" },     { SettingsPage::midi, "midi" },
                                                                         { SettingsPage::theme, "theme" },     { SettingsPage::extras, "extras" },
                                                                         { SettingsPage::link, "link" } };
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            juce::Desktop::setMousePosition (display->totalArea.getBottomRight() - juce::Point<int> (1, 1));
        bool ok = true;
        for (const auto& [page, name] : pages)
        {
            if (! only.isEmpty() && ! only.contains (name))
                continue;
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            offline.dispatchPendingMessages();
            auto panel = makeSettingsPanel (offline, page, false);
            juce::Component host;
            host.setOpaque (true);
            host.setSize (960, 720); // (the Settings window's default size)
            panel->setBounds (host.getLocalBounds());
            host.addAndMakeVisible (*panel);
            host.addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
            host.setVisible (true);
            pump (500);
            // the page's scrolling viewport: the visible Viewport with the tallest content
            juce::Viewport* view = nullptr;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                if (auto* v = dynamic_cast<juce::Viewport*> (&c); v != nullptr && v->isShowing() && v->getViewedComponent() != nullptr)
                    if (view == nullptr || v->getViewedComponent()->getHeight() > view->getViewedComponent()->getHeight())
                        view = v;
                for (auto* k : c.getChildren())
                    find (*k);
            };
            find (*panel);
            auto* peer = host.getPeer();
            if (view == nullptr || peer == nullptr)
            {
                rows.add (juce::String (name) + "\t-1\t-1\t0\t-1\t-1\t-1\t-1\t-1\t" + juce::String (countComponents (*panel)));
                host.removeFromDesktop();
                ok = false;
                continue;
            }
            const auto contentH = view->getViewedComponent()->getHeight();
            const auto viewH = view->getViewHeight();
            juce::Image frame (juce::Image::RGB, host.getWidth(), host.getHeight(), false, juce::SoftwareImageType());
            std::vector<long long> counts;
            std::vector<double> times;
            const auto step = [&] (int y) {
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                const auto i0 = counter.now();
                view->setViewPosition (0, y);
                // the frame the scroll asks for: the whole window painted (a scrolled viewport repaints its whole view)
                juce::Graphics g (frame);
                host.paintEntireComponent (g, true);
                const auto i1 = counter.now();
                times.push_back (juce::Time::getMillisecondCounterHiRes() - t0);
                if (i0 >= 0 && i1 >= i0)
                    counts.push_back (i1 - i0);
            };
            const auto maxY = juce::jmax (0, contentH - viewH);
            for (int y = 48; y <= maxY; y += 48)
                step (y);
            for (int y = maxY - 48; y >= 0; y -= 48)
                step (y);
            view->setViewPosition (0, 0);
            pump (300);
            const auto i0 = counter.now();
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            pump (1500);
            const auto i1 = counter.now();
            const auto idle = i0 >= 0 && i1 >= i0 ? (double) (i1 - i0) / ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0) : -1.0;
            auto sorted = counts;
            std::sort (sorted.begin(), sorted.end());
            auto ts = times;
            std::sort (ts.begin(), ts.end());
            long double sum = 0;
            for (auto c : counts)
                sum += c;
            rows.add (juce::String (name) + "\t" + juce::String (contentH) + "\t" + juce::String (viewH) + "\t" + juce::String ((int) times.size()) + "\t"
                      + (sorted.empty() ? juce::String ("-1") : juce::String (sorted[sorted.size() / 2])) + "\t"
                      + (sorted.empty() ? juce::String ("-1") : juce::String ((juce::int64) (sum / (long double) sorted.size()))) + "\t"
                      + (sorted.empty() ? juce::String ("-1") : juce::String (sorted.back())) + "\t"
                      + (ts.empty() ? juce::String ("-1") : juce::String (ts[ts.size() / 2], 3)) + "\t" + juce::String (idle, 0) + "\t"
                      + juce::String (countComponents (*panel)));
            host.removeFromDesktop();
            host.removeChildComponent (panel.get());
            panel.reset();
            pump (50);
        }
        // issue #527: with LYNX_SETTINGS527_SHOTS=<folder>, Settings › General scrolled to "Number of effect slots on new mixer
        // tracks", laid out as before (row527-before.png) and now (row527-after.png), at 960 px and at 720 px wide
        if (const auto dir = juce::SystemStats::getEnvironmentVariable ("LYNX_SETTINGS527_SHOTS", {}); dir.isNotEmpty())
        {
            juce::File folder (dir);
            folder.createDirectory();
            for (const auto before : { true, false })
                for (const auto width : { 960, 720 })
                {
                    rowsBefore527() = before;
                    AudioEngine offline (false);
                    offline.setSong (Song::makeDefault());
                    offline.dispatchPendingMessages();
                    auto panel = makeSettingsPanel (offline, SettingsPage::general, false);
                    panel->setSize (width, 720);
                    settingsFindForSnapshot (*panel, tr ("Number of effect slots on new mixer tracks"));
                    settingsFindForSnapshot (*panel, {}); // (the page stays where the search took it, without the outline)
                    saveSnapshot (*panel, folder.getChildFile (juce::String ("row527-") + (before ? "before" : "after") + "-" + juce::String (width) + ".png").getFullPathName());
                }
            rowsBefore527() = false;
        }
        out.replaceWithText (rows.joinIntoString ("\n") + "\n");
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return ok;
    }
