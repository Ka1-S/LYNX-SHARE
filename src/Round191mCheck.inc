    // Round 191m (0.1.35, the issues still open in RC-1). Included in the app class of Main.cpp; --round191mtest <report>
    // and --selftest "round191m". Leaves no window behind.
    //  A. #468: the armed Voice / audio track's loop through the live engine on a stand-in device whose input is its own
    //     output a round trip later: reproduced with the input loop guard off, held within a second with it on
    //     (src/engine/LoopGuard191mTest.cpp).
    //  B. #519, JUCE fix 490: on every Settings page, the wheel on any slider (knobs and the Project page's bars) turns it
    //     and leaves the page where it was, through JUCE's own event dispatch (the window's peer: enter, the component,
    //     the Desktop's listeners, the component's listeners); a page scroll that reaches a bar goes on as far as over the
    //     rest of the page.
    //  C. #517: Help › Report a problem's upload still running at quit (an endpoint that never answers): the shutdown stops
    //     it in time and the upload thread has ended, so nothing is left for the static clean-up to kill (it aborted LYNX).
    //  D. #422: the area dots (Settings › Theme) set an area's own colour and the plugin windows' title strips take a tone
    //     of their own per kind (instrument / effect; one surface with the extra off). With `shots` (a path prefix) the
    //     theme page and the title strips are written as PNGs (100 % and 150 %).
    juce::String round191mCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };

        // ---- A. #468: the input loop guard through the live engine
        {
            juce::String engineLog;
            const auto r = AudioEngine::loopGuard191mSelfTest ([&engineLog] (const juce::String& line) { engineLog << "  " << line << "\n"; });
            log << engineLog;
            check ("A #468 the armed Voice track's loop: reproduced without the guard, held with it", r == "OK", r);
        }

        // ---- C. #517: an upload in flight at quit
        {
            const auto r = crashreporter::shutdownCheck191m();
            check ("C #517 an upload still running at quit is stopped in time, its thread ended", r == "OK" || r.startsWith ("SKIPPED"), r);
        }

        // ---- E. #483: WAV + MP3 from one render, the template's $bitdepthunit: each file its own name (the renames the
        //     Export window gives the options), the stems' and sections' renders carry them
        {
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx191m-483-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
            folder.createDirectory();
            exportopts::Options o;
            o.format = exportopts::Format::wav;
            o.range = exportopts::Range::pattern;
            o.moreFormats = 1u << (int) exportopts::Format::mp3;
            o.nameTemplate = "$project $bitdepthunit";
            o.formatRenames.resize ((std::size_t) exportopts::formatCount);
            o.formatRenames[(std::size_t) exportopts::Format::mp3] = { "24bit", "320kbps" };
            const auto wav = folder.getChildFile ("Song 24bit.wav");
            const auto mp3 = folder.getChildFile ("Song 320kbps.mp3");
            juce::String error;
            bool ran = false;
            {
                ExportJob job (Song::makeDefault(), o, wav);
                ran = job.run ([] (double) { return true; }, error);
            }
            check ("E #483 WAV + MP3: each format fills its own name", ran && wav.existsAsFile() && mp3.existsAsFile()
                                                                         && ! folder.getChildFile ("Song 24bit.mp3").exists(),
                   error + " " + juce::String (folder.findChildFiles (juce::File::findFiles, false).size()));
            auto stems = o;
            stems.stems = exportopts::Stems::mixerTracks;
            const auto plan = planStemExport (Song::makeDefault(), stems, folder.getChildFile ("Song 24bit - $track.wav"));
            bool carried = ! plan.items.empty();
            for (const auto& item : plan.items)
                carried = carried && item.options.formatRenames == o.formatRenames;
            for (const auto& set : plan.sets)
                carried = carried && set.options.formatRenames == o.formatRenames;
            check ("E #483 the stems' renders carry the names per format", carried, juce::String ((int) plan.items.size()) + " items");
            folder.deleteRecursively();
        }

        // ---- D. #422: the area colours and the plugin title tones
        {
            namespace areas = theme::colour::areas;
            const auto ownWas = areas::own;
            const auto tonesWas = areas::tones;
            areas::own = {};
            areas::tones = true;
            const auto inst = areas::pluginTitle (true), fx = areas::pluginTitle (false);
            check ("D #422 instrument and effect windows' title strips have tones of their own",
                   inst != fx && inst != theme::colour::bg3 && fx != theme::colour::bg3);
            areas::tones = false;
            check ("D #422 ... and one surface with the extra off", areas::pluginTitle (true) == theme::colour::bg3 && areas::pluginTitle (false) == theme::colour::bg3);
            areas::tones = true;
            areas::own[(std::size_t) areas::browserArea] = 0xff203040u;
            areas::own[(std::size_t) areas::effects] = 0xff402010u;
            check ("D #422 an area dot's colour wins", areas::browser() == juce::Colour (0xff203040u) && areas::pluginTitle (false) == juce::Colour (0xff402010u)
                                                         && areas::pluginTitle (true) == inst && areas::mixer() != juce::Colour (0xff203040u));
            areas::own = ownWas;
            areas::tones = tonesWas;
            check ("D #422 the area dots are theme dots after FL's", themes::dotCount == themes::firstAreaDot + (int) areas::count
                                                                     && juce::String (themes::dotId (themes::Dot::effects)) == "effects");
            const auto write = [&shots] (const juce::Image& im, const juce::String& name) {
                const juce::File file (shots + "-" + name + ".png");
                file.deleteFile();
                juce::PNGImageFormat png;
                if (auto out = file.createOutputStream())
                    png.writeImageToStream (im, *out);
            };
            if (shots.isNotEmpty())
            {
                juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel); // (--round191mtest runs before the main window sets it)
                for (const auto scale : { 1.0f, 1.5f })
                {
                    const juce::String suffix = scale > 1.2f ? "@150" : "";
                    auto page = themeui::makeThemePage();
                    page->setSize (760, 1100);
                    write (page->createComponentSnapshot (page->getLocalBounds(), true, scale), "422-theme-page" + suffix);
                    // the title strips: an effect's, an instrument's, then as before (one surface)
                    const int w = 560, h = 30;
                    juce::Image strips (juce::Image::ARGB, juce::roundToInt (w * scale), juce::roundToInt (h * 6 * scale), true);
                    juce::Graphics g (strips);
                    g.addTransform (juce::AffineTransform::scale (scale));
                    int row = 0;
                    for (const auto on : { true, false })
                    {
                        areas::tones = on;
                        for (const auto instrument : { true, false })
                        {
                            const auto r = juce::Rectangle<int> (0, row++ * h, w, h);
                            g.setColour (areas::pluginTitle (instrument));
                            g.fillRect (r);
                            g.setColour (theme::colour::border);
                            g.fillRect (r.withTop (r.getBottom() - 1));
                            g.setColour (theme::colour::textPrimary);
                            g.setFont (theme::font (theme::type::body, true));
                            g.drawText (instrument ? "Sytrus" : "Fruity Reeverb 2", r.withTrimmedLeft (48), juce::Justification::centredLeft);
                            g.setColour (theme::colour::textSecondary);
                            g.setFont (theme::font (theme::type::small));
                            g.drawText ((instrument ? "instrument" : "effect") + juce::String (on ? ", tones on" : ", tones off (one surface)"),
                                        r.withTrimmedRight (10), juce::Justification::centredRight);
                        }
                    }
                    areas::tones = tonesWas;
                    write (strips, "422-title-tones" + suffix);
                }
            }
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        // (as round 191j's check: the selftest has no message pump on macOS, and juce::detail::dispatchNextMessageOnSystemQueue
        // exists only in JUCE's Linux and Windows message loops)
        log << "B skipped on this platform (the check pumps the message queue)\n";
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

        // ---- B. #519: the wheel on every Settings page's sliders, through the window's peer
        {
            ui::installSliderContract();
            AudioEngine engine { false };
            auto panel = makeSettingsPanel (engine, SettingsPage::project);
            panel->setSize (900, 540);
            // On top, whoever has the foreground: Windows gives the wheel to the window that lies under the pointer, and a check
            // before this one that closed its last window leaves the foreground to another program (wip/193b's run 52009001842:
            // the runner's console lay over this window and got the wheel).
            panel->setAlwaysOnTop (true);
            panel->addToDesktop (juce::ComponentPeer::windowIsTemporary);
            panel->setVisible (true);
            panel->toFront (false);
            settle (120);
            juce::TabbedComponent* tabs = nullptr;
            std::function<void (juce::Component&)> findTabs = [&] (juce::Component& c) {
                if (auto* t = dynamic_cast<juce::TabbedComponent*> (&c); t != nullptr && tabs == nullptr)
                    tabs = t;
                for (auto* child : c.getChildren())
                    findTabs (*child);
            };
            findTabs (*panel);
            auto* peer = panel->getPeer();
            check ("B #519 the Settings window and its pages", tabs != nullptr && peer != nullptr && tabs->getNumTabs() >= 8);
            juce::int64 t = juce::Time::currentTimeMillis();
            int sliders = 0, bars = 0, pagesWithSliders = 0;
            juce::StringArray moved, unturned;
            bool scrollOverBar = false, scrollOverBarChecked = false;
            for (int tab = 0; tabs != nullptr && peer != nullptr && tab < tabs->getNumTabs(); ++tab)
            {
                tabs->setCurrentTabIndex (tab, false);
                settle (80);
                auto* page = tabs->getTabContentComponent (tab);
                if (page == nullptr)
                    continue;
                std::vector<juce::Component::SafePointer<juce::Slider>> found;
                std::function<void (juce::Component&)> collect = [&] (juce::Component& c) {
                    for (auto* child : c.getChildren())
                    {
                        if (auto* s = dynamic_cast<juce::Slider*> (child); s != nullptr && s->isShowing() && s->isEnabled()
                            && s->getSliderStyle() != juce::Slider::IncDecButtons && s->getSliderStyle() != juce::Slider::TwoValueHorizontal
                            && s->getSliderStyle() != juce::Slider::TwoValueVertical && s->getSliderStyle() != juce::Slider::ThreeValueHorizontal
                            && s->getSliderStyle() != juce::Slider::ThreeValueVertical && s->getMaximum() > s->getMinimum())
                            found.push_back (s);
                        collect (*child);
                    }
                };
                collect (*page);
                if (! found.empty())
                    ++pagesWithSliders;
                for (auto& safe : found)
                {
                    auto* s = safe.getComponent();
                    if (s == nullptr || ! s->isShowing())
                        continue;
                    auto* view = s->findParentComponentOfClass<juce::Viewport>();
                    if (view != nullptr && view->getViewedComponent() != nullptr)
                    {
                        const auto y = view->getViewedComponent()->getLocalPoint (s, juce::Point<int>()).y;
                        view->setViewPosition (view->getViewPositionX(), juce::jmax (0, y - view->getViewHeight() / 2));
                        settle (10);
                    }
                    if (s == nullptr || ! s->isShowing() || ! panel->getLocalBounds().contains (panel->getLocalPoint (s, s->getLocalBounds().getCentre())))
                        continue;
                    ++sliders;
                    const auto isBar = s->getSliderStyle() == juce::Slider::LinearBar || s->getSliderStyle() == juce::Slider::LinearBarVertical;
                    bars += isBar ? 1 : 0;
                    const auto before = s->getValue();
                    const auto up = before < s->getMaximum();
                    // (round 192b: a peer takes its points unscaled: times the global scale, LYNX's own UI scale)
                    const auto at = panel->getLocalPoint (s, s->getLocalBounds().getCentre()).toFloat() * panel->getDesktopScaleFactor();
                    const auto viewBefore = view != nullptr ? view->getViewPosition() : juce::Point<int>();
                    t += 2000; // (a pause: a new wheel gesture, started on the slider)
                    peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at, {}, 0.0f, 0.0f, t);
                    for (int k = 0; k < 3 && safe != nullptr; ++k)
                        peer->handleMouseWheel (juce::MouseInputSource::InputSourceType::mouse, at, t + 500 + 40 * k,
                                                { 0.0f, up ? 0.2f : -0.2f, false, false, false });
                    settle (350); // (Settings pages scroll smoothly: where the page ends up, not where it is mid-way)
                    if (safe == nullptr)
                        continue;
                    const auto name = tabs->getTabNames()[tab] + " / " + (s->getTitle().isNotEmpty() ? s->getTitle() : s->getName().isNotEmpty() ? s->getName() : juce::String (sliders));
                    if (view != nullptr && view->getViewPosition() != viewBefore)
                        moved.add (name + " (" + viewBefore.toString() + " -> " + view->getViewPosition().toString() + ")");
                    if (s->getValue() == before && ! s->getProperties().contains ("lynxOwnContract"))
                    {
                        unturned.add (name);
                        if (unturned.size() == 1 && ! peer->contains (at.roundToInt(), true))
                            log << "  not turned: another window lies over the Settings window\n";
                    }
                    s->setValue (before, juce::sendNotificationSync); // (the setting as it was)
                    // the Project page's Tempo bar: a page scroll that started on the page and reaches it goes on as far as
                    // over the page itself (the bar's value box drops the wheel: the slider contract passes it up, JUCE fix 490)
                    if (isBar && view != nullptr && ! scrollOverBarChecked && view->canScrollVertically())
                    {
                        const auto blank = panel->getLocalPoint (view, juce::Point<int> (view->getViewWidth() - 6, 4)).toFloat() * panel->getDesktopScaleFactor();
                        view->setViewPosition (0, 0);
                        settle (10);
                        t += 2000;
                        peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, blank, {}, 0.0f, 0.0f, t);
                        peer->handleMouseWheel (juce::MouseInputSource::InputSourceType::mouse, blank, t + 500, { 0.0f, -0.02f, false, false, false });
                        settle (350);
                        const auto overBlank = view->getViewPositionY();
                        if (s != nullptr && s->isShowing() && view->getScreenBounds().reduced (2).contains (s->getScreenBounds().getCentre()))
                        {
                            scrollOverBarChecked = true;
                            const auto barAt = panel->getLocalPoint (s, s->getLocalBounds().getCentre()).toFloat() * panel->getDesktopScaleFactor();
                            const auto value = s->getValue();
                            peer->handleMouseWheel (juce::MouseInputSource::InputSourceType::mouse, barAt, t + 540, { 0.0f, -0.02f, false, false, false });
                            settle (350);
                            const auto overBar = view->getViewPositionY() - overBlank;
                            const auto room = view->getViewedComponent()->getHeight() - view->getViewHeight();
                            // (as far again, or to the page's end)
                            scrollOverBar = overBlank > 0 && (std::abs (overBar - overBlank) <= 2 || (overBar > 0 && overBlank + overBar == room)) && s->getValue() == value;
                            log << "  page scroll: " << overBlank << " px over the page, then " << overBar << " px over the bar (room " << room << " px)\n";
                        }
                        settle (900); // (a page scroll holds the knobs' wheel for a moment: ui::wheelScrolling)
                    }
                }
            }
            log << "  " << sliders << " sliders (" << bars << " bars) on " << pagesWithSliders << " pages\n";
            check ("B #519 sliders on the Settings pages, the Project page's bars among them", sliders >= 8 && bars >= 3,
                   juce::String (sliders) + " / " + juce::String (bars));
            check ("B #519 the wheel on a slider leaves its page where it was, on every page", moved.isEmpty(), moved.joinIntoString ("; "));
            check ("B #519 ... and turns it", unturned.isEmpty(), unturned.joinIntoString ("; "));
            check ("B #519 a page scroll that reaches a bar goes on as far as over the page", scrollOverBarChecked && scrollOverBar);
            panel->removeFromDesktop();
            panel.reset();
            settle (40);
        }
        return result;
#endif
    }
