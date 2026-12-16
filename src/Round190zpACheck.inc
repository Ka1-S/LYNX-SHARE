    // Round 190zp sub-round A (0.1.35 UX part 4, the look: the plugin editors' cut captions, the Export window at a larger
    // Text size, the error box titles, the F1 sheet's columns). Included in the app class of Main.cpp;
    // --round190zpatest <report> [<shot prefix>] and --selftest "round190zpA". Opens no window on the desktop and leaves no
    // modal behind. Shots (with a prefix): <prefix>-<name>.png and @150.png.
    juce::String zpaShots;
    void zpaSnap (juce::Component& c, const juce::String& name)
    {
        if (zpaShots.isEmpty() || c.getWidth() <= 0 || c.getHeight() <= 0)
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
            const juce::File file (zpaShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190zpACheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zpaShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto english = i18n::current() == "en";
        const auto find = [] (juce::Component& root, const std::function<bool (juce::Component&)>& match) {
            std::vector<juce::Component*> found;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                if (match (c))
                    found.push_back (&c);
                for (auto* child : c.getChildren())
                    walk (*child);
            };
            walk (root);
            return found;
        };

        // ---- 1 the plugin editors' generic captions (text-fit gate): the editors whose captions were cut in English at
        // 190zg's integration (gates/int3/textfit/en-textfit.txt) cut none now; every language's count is in the log
        {
            const juce::StringArray editors { "Vintage Phaser", "Hyper Chorus", "Vintage Chorus", "Transporter", "Gemini Doubler", "Frequency Shifter",
                                              "Emphasizer", "Pitch Shifter", "Glow Leveler", "Transient Processor", "Edison", "Newtone", "Newtime",
                                              "Horizon", "Vocoder", "Effector" };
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
            const auto noFl = juce::SystemStats::getEnvironmentVariable ("LYNX_NO_FL", {});
            setEnv ("LYNX_NO_FL", "1");
            refreshFlStudioAccess();
            textFitLog().clear();
            int seen = 0;
            forEachEditor190zg ([&editors] (const juce::String& name) { return editors.contains (name, true); },
                                [&] (juce::Component& c, const juce::String& kind, const juce::String& name, const juce::String&) {
                                    ++seen;
                                    checkTextFit (c, kind + "-" + name);
                                    if (name == "Vintage Phaser" || name == "Transporter")
                                        zpaSnap (c, "captions-" + name.toLowerCase().replaceCharacter (' ', '-'));
                                },
                                [] (const juce::String&, const juce::String&, const juce::String&) {});
            const auto cuts = textFitLog();
            textFitLog().clear();
            setEnv ("LYNX_NO_FL", noFl);
            refreshFlStudioAccess();
            check ("captions: the 16 editors were made", seen == editors.size(), juce::String (seen));
            if (english)
                check ("captions: no cut caption in those editors in English", cuts.isEmpty(), cuts.joinIntoString ("; ").substring (0, 400));
            else
                log << "info captions: " << cuts.size() << " cut texts in those editors in " << i18n::current() << "\n";
        }

        // ---- 2 the Export window at 100 and 150 % Text size: each Mix switch's name on one line, the label column whole
        for (const auto percent : { 100, 150 })
        {
            const auto was = theme::textSize();
            theme::setTextSize (percent);
            {
                AudioEngine engine (false);
                auto panel = makeExportPanel (engine);
                const auto at = " at " + juce::String (percent) + " %";
                int squeezed = 0, toggles = 0;
                juce::StringArray names;
                for (auto* c : find (*panel, [] (juce::Component& c) { return dynamic_cast<juce::ToggleButton*> (&c) != nullptr && c.isVisible(); }))
                {
                    auto& t = *static_cast<juce::ToggleButton*> (c);
                    if (t.getButtonText().isEmpty() || t.getWidth() <= 0)
                        continue;
                    ++toggles;
                    const auto fontSize = juce::jmin ((float) theme::type::body, (float) t.getHeight() * 0.75f);
                    const auto tick = juce::jmin (16.0f, (float) t.getHeight() - 4.0f);
                    const auto room = (float) t.getWidth() - (std::round (tick) + 8.0f) - 2.0f;
                    if (juce::GlyphArrangement::getStringWidth (theme::font (fontSize), t.getButtonText()) > room + 0.5f)
                    {
                        ++squeezed;
                        names.add (t.getButtonText());
                    }
                }
                check ("Export window: every switch's name on one line" + at + " (" + juce::String (toggles) + " switches)", toggles > 10 && squeezed == 0,
                       names.joinIntoString (" | "));
                int cutLabels = 0;
                juce::StringArray cut;
                for (auto* c : find (*panel, [] (juce::Component& c) { return dynamic_cast<juce::Label*> (&c) != nullptr && c.isVisible(); }))
                {
                    auto& l = *static_cast<juce::Label*> (c);
                    if (l.getText().isEmpty() || l.getWidth() <= 0 || l.getComponentID() == "export.summary")
                        continue;
                    const auto font = l.getLookAndFeel().getLabelFont (l);
                    if (juce::GlyphArrangement::getStringWidth (font, l.getText()) > (float) (l.getWidth() - l.getBorderSize().getLeftAndRight()) + 0.5f)
                    {
                        ++cutLabels;
                        cut.add (l.getText());
                    }
                }
                check ("Export window: every label whole" + at, cutLabels == 0, cut.joinIntoString (" | "));
                check ("Export window: no wider than 1180 px" + at, panel->getWidth() <= 1180, juce::String (panel->getWidth()));
                if (english && percent == 100)
                    check ("Export window: English at 100 % keeps its width (620 px, or the switches' need)", panel->getWidth() >= 620 && panel->getWidth() <= 700,
                           juce::String (panel->getWidth()));
                zpaSnap (*panel, "export-text" + juce::String (percent));
            }
            theme::setTextSize (was);
        }

        // ---- 3 an error box's title whole (190zg's note: ru "Не удалось экспортировать: причина указана ниже...")
        {
            const auto title = tr ("Could not export: see the reason below, then try again");
            std::unique_ptr<juce::AlertWindow> box (lookAndFeel.createAlertWindow (title, "The disk is full.", tr ("OK"), {}, {},
                                                                                  juce::MessageBoxIconType::WarningIcon, 1, nullptr));
            const auto need = juce::GlyphArrangement::getStringWidth (ui::dialog::titleFont(), title);
            check ("error box: the export failure title is whole", need <= (float) (box->getWidth() - 2 * 48),
                   juce::String (need, 1) + " of " + juce::String (box->getWidth() - 2 * 48));
            zpaSnap (*box, "export-failure-box");
        }

        // ---- 4 the F1 sheet reflows (audit K-scaling d811da: "F1 sheet 1500 px")
        {
            auto full = MainComponent::makeHelpContent (nullptr, [] {});
            check ("F1 sheet: 1500 px with the room for it", full != nullptr && full->getWidth() == 1500, juce::String (full != nullptr ? full->getWidth() : 0));
            auto small = MainComponent::makeHelpContent (nullptr, [] {}, 1366 - 40);
            check ("F1 sheet: inside a 1366 px screen", small != nullptr && small->getWidth() <= 1366 - 40, juce::String (small != nullptr ? small->getWidth() : 0));
            check ("F1 sheet: taller instead (its columns flow down)", small != nullptr && full != nullptr && small->getHeight() >= full->getHeight(),
                   juce::String (small != nullptr ? small->getHeight() : 0) + " vs " + juce::String (full != nullptr ? full->getHeight() : 0));
            if (small != nullptr)
                zpaSnap (*small, "f1-sheet-1366");
            auto narrow = MainComponent::makeHelpContent (nullptr, [] {}, 1024 - 40);
            check ("F1 sheet: two columns inside a 1024 px screen", narrow != nullptr && narrow->getWidth() <= 1024 - 40, juce::String (narrow != nullptr ? narrow->getWidth() : 0));
            const auto was = theme::textSize();
            theme::setTextSize (150);
            {
                auto big = MainComponent::makeHelpContent (nullptr, [] {}, 1920 - 40);
                check ("F1 sheet: at 150 % Text size on a 1920 px screen it fits it (fewer, wider columns)", big != nullptr && big->getWidth() <= 1920 - 40,
                       juce::String (big != nullptr ? big->getWidth() : 0));
                if (big != nullptr)
                    zpaSnap (*big, "f1-sheet-text150");
            }
            theme::setTextSize (was);
        }
        // ---- 5 the CJK face LYNX brings on Linux (audit K-typography e4efdd): every character of the four CJK tables has a
        // glyph in it (tools/make_cjk_subset.py must run again when a table gains one it lacks)
       #if JUCE_LINUX
        {
            auto face = theme::bundledCjkFace (false);
            auto bold = theme::bundledCjkFace (true);
            check ("CJK: LYNX's own face is there on Linux (regular and bold)", face != nullptr && bold != nullptr && face->getName() == "LYNX CJK",
                   face != nullptr ? face->getName() : juce::String ("none"));
            if (face != nullptr && bold != nullptr)
            {
                std::set<juce::juce_wchar> chars;
                for (const auto* lang : { "ja", "ko", "zh-Hans", "zh-Hant" })
                {
                    const auto table = i18n::tableText (lang);
                    for (auto p = table.getCharPointer(); ! p.isEmpty();)
                        if (const auto c = p.getAndAdvance(); c >= 0x2e80)
                            chars.insert (c);
                }
                juce::String missing;
                for (const auto c : chars)
                    if (! face->getNominalGlyphForCodepoint (c).has_value() || ! bold->getNominalGlyphForCodepoint (c).has_value())
                        missing << juce::String::charToString (c);
                check ("CJK: every character of the CJK tables has a glyph (" + juce::String ((int) chars.size()) + " characters)", chars.size() > 2000 && missing.isEmpty(),
                       missing.substring (0, 40));
            }
            if (needsCjkShot (i18n::current()))
            {
                juce::Label sample ({}, tr ("Settings") + "  " + tr ("Export") + "  " + tr ("Mixer"));
                sample.setFont (theme::font (theme::type::title));
                sample.setColour (juce::Label::backgroundColourId, theme::colour::bg2);
                sample.setSize (420, 40);
                zpaSnap (sample, "cjk-sample");
            }
        }
       #endif
        return result;
    }
    static bool needsCjkShot (const juce::String& lang) { return lang == "ja" || lang == "ko" || lang == "zh-Hans" || lang == "zh-Hant"; }
