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

    // `strictCaptions`: the English editors' captions must all be whole (--round190zpatest, a fresh start); in --selftest the
    // checks before it leave other fonts and sizes behind (bold text, interface font), so there the count is only logged
    juce::String round190zpACheck (juce::String& log, const juce::String& shots = {}, bool strictCaptions = true)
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
            check ("captions: the 16 editors were made", seen >= editors.size(), juce::String (seen)); // (two kinds may share a name)
            if (english && strictCaptions)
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
        // ---- 6 the script form as FL's (audit C-scriptPanel 7f78c5): the title at the left, × instead of Cancel, two columns of
        // name / value box / knob cells for a script with many controls
        {
            int shotsTaken = 0;
            for (const auto& script : prscript::builtins())
            {
                prscript::Score score;
                const auto out = prscript::run (script.source, score, {});
                if (out.status != prscript::Outcome::Status::needsForm)
                    continue;
                ScriptPanel::Options options;
                options.acceptText = tr ("Accept");
                ScriptPanel panel (out.form, [] (const scriptform::Form&) {}, [] (const scriptform::Form&) {}, nullptr, options);
                const auto many = out.form.controls.size() > 5;
                juce::Component* cancel = nullptr;
                juce::Label* title = nullptr;
                for (auto* c : panel.getChildren())
                {
                    if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == tr ("Cancel"))
                        cancel = b;
                    if (auto* l = dynamic_cast<juce::Label*> (c); l != nullptr && title == nullptr)
                        title = l;
                }
                if (shotsTaken == 0)
                {
                    check ("script form: no Cancel button shown (FL's × closes)", cancel != nullptr && ! cancel->isVisible());
                    check ("script form: the title at the left", title != nullptr && title->getJustificationType().testFlags (juce::Justification::left));
                }
                if (many || shotsTaken == 0)
                {
                    zpaSnap (panel, juce::String ("script-form-") + (many ? "many" : "few"));
                    ++shotsTaken;
                }
                if (many)
                {
                    int sliders = 0, left = 0;
                    for (auto* c : panel.getChildren())
                        if (dynamic_cast<juce::Slider*> (c) != nullptr)
                        {
                            ++sliders;
                            left += c->getX() < panel.getWidth() / 2 ? 1 : 0;
                        }
                    check ("script form: a script with many controls lays them in two columns (" + juce::String (script.name) + ")", sliders == 0 || (left > 0 && left < sliders),
                           juce::String (left) + " of " + juce::String (sliders) + " left");
                    break;
                }
            }
        }

        // (the two-column form: a form with FL's Humanize Tool's nine controls, for the pair shot; LYNX ships no script that big)
        {
            scriptform::Form form;
            form.title = "Humanize Tool";
            form.description = "Adds random jitter and offset to note start times, lengths, and velocities.";
            // (FL's defaults: Ranges 0..1 at 0.1 / 0.1 / 0.2, Offsets -1..1 at 0)
            for (const auto& [name, value, low] : { std::tuple<const char*, double, double> { "Start Time Range", 0.1, 0.0 }, { "Start Time Offset", 0.0, -1.0 },
                                                    { "Duration Range", 0.1, 0.0 }, { "Duration Offset", 0.0, -1.0 },
                                                    { "Velocity Range", 0.2, 0.0 }, { "Velocity Offset", 0.0, -1.0 } })
            {
                scriptform::Control c;
                c.type = scriptform::Control::Type::knob;
                c.name = name;
                c.value = value;
                c.minimum = low;
                c.maximum = 1.0;
                form.controls.push_back (c);
            }
            for (const auto& [name, options] : { std::pair<const char*, std::vector<std::string>> { "Distribution", { "Quasi-Normal", "Uniform" } },
                                                 { "Start Time Ref", { "1/64", "1/32" } }, { "Seed", { "None", "1" } } })
            {
                scriptform::Control c;
                c.type = scriptform::Control::Type::combo;
                c.name = name;
                c.options = options;
                form.controls.push_back (c);
            }
            ScriptPanel::Options options;
            options.acceptText = tr ("Accept");
            ScriptPanel panel (form, [] (const scriptform::Form&) {}, [] (const scriptform::Form&) {}, nullptr, options);
            int left = 0, sliders = 0;
            for (auto* c : panel.getChildren())
                if (dynamic_cast<juce::Slider*> (c) != nullptr)
                {
                    ++sliders;
                    left += c->getX() < panel.getWidth() / 2 ? 1 : 0;
                }
            check ("script form: nine controls lay out in two columns", sliders == 6 && left == 3, juce::String (left) + " of " + juce::String (sliders));
            // (FL shows "Quasi-Normal" whole; an offset's knob is bipolar)
            bool whole = true, bipolar = false;
            for (auto* c : panel.getChildren())
            {
                if (auto* box = dynamic_cast<juce::ComboBox*> (c))
                    for (int o = 0; o < box->getNumItems(); ++o)
                        whole = whole && juce::GlyphArrangement::getStringWidth (box->getLookAndFeel().getComboBoxFont (*box), box->getItemText (o)) + 40.0f <= (float) box->getWidth(); // (arrow 14 + 12 + 2, the label's borders 10)
                if (auto* s = dynamic_cast<juce::Slider*> (c); s != nullptr && s->getMinimum() < 0.0)
                    bipolar = (bool) s->getProperties().getWithDefault ("lynxBipolar", false);
            }
            check ("script form: every list option fits its box (Quasi-Normal)", whole);
            check ("script form: an offset's knob draws from its centre", bipolar);
            zpaSnap (panel, "script-form-many");
        }

        // ---- 7 How-to cards (audit K-onboarding 31e348): the Event editor has one; each card is its own window's (the Settings card
        // stood at the Channel settings' place)
        {
            check ("How-to: the Event editor's card", juce::String (howto::title (howto::Window::eventEditor)) == "How to use the Event editor"
                                                          && howto::stepCount (howto::Window::eventEditor) == 4);
            bool own = true;
            for (int w = 0; w < howto::windowCount; ++w)
            {
                const auto id = juce::String (howto::windowId ((howto::Window) w));
                const juce::StringArray ids { "playlist", "channelRack", "pianoRoll", "mixer", "browser", "clipGrid", "deviceView", "simple", "tracker",
                                              "automation", "settings", "channelSettings", "audioEditor", "eventEditor" };
                own = own && ids[w] == id;
            }
            check ("How-to: every card belongs to its window (Settings shows Settings')", own && juce::String (howto::title (howto::Window::settings)) == "How to use Settings");
            auto card = howto::makeCard (howto::Window::eventEditor);
            zpaSnap (*card, "howto-event-editor");
        }

        // ---- 8 Pocket Reverb 2 on FL Studio Mobile's two pages (audit C-nativeEditorKit 9c2918)
        {
            check ("Pocket Reverb 2: its own page layout with MAIN and TUNE", plugui::layoutFor (EffectKind::pocketReverb2).pages.size() == 2);
            if (auto slotFx = natives::newEffect (EffectKind::pocketReverb2, flStudioAccess()))
                for (int page = 0; page < 2; ++page)
                {
                    AudioEngine offline (false);
                    auto song = Song::makeDefault();
                    song.mixer.resize (2);
                    song.mixer[1].effects.assign (1, *slotFx);
                    offline.setSong (std::move (song));
                    offline.dispatchPendingMessages();
                    if (auto editor = makeNativeEffectEditor (offline, 1, 0, 1.0f, page))
                    {
                        editor->setVisible (true);
                        offline.dispatchPendingMessages();
                        textFitLog().clear();
                        checkTextFit (*editor, "pocket-reverb-2");
                        check ("Pocket Reverb 2 page " + juce::String (page + 1) + ": no cut text", textFitLog().isEmpty() || ! english,
                               textFitLog().joinIntoString ("; ").substring (0, 200));
                        textFitLog().clear();
                        zpaSnap (*editor, "pocket-reverb-2-page" + juce::String (page + 1));
                    }
                }
        }

        // ---- 9 issue #518 (macOS: the Ko-fi support note's "Support" touched "Not now"): one gap between every two buttons of the
        // note and of the latency card, at 100 and 150 % Text size, also with a font that measures wider
        for (const auto percent : { 100, 150 })
        {
            const auto was = theme::textSize();
            theme::setTextSize (percent);
            const auto gaps = [&] (juce::Component& card, const juce::String& what) {
                std::vector<juce::Rectangle<int>> boxes;
                for (auto* c : card.getChildren())
                    if (dynamic_cast<juce::TextButton*> (c) != nullptr && c->isVisible() && c->getWidth() > 0 && c->getHeight() >= 20)
                        boxes.push_back (c->getBounds());
                std::sort (boxes.begin(), boxes.end(), [] (auto a, auto b) { return a.getX() < b.getX(); });
                int smallest = 1000;
                for (std::size_t i = 1; i < boxes.size(); ++i)
                    if (boxes[i].getY() == boxes[i - 1].getY())
                        smallest = juce::jmin (smallest, boxes[i].getX() - boxes[i - 1].getRight());
                const auto inside = std::all_of (boxes.begin(), boxes.end(), [&card] (auto b) { return card.getLocalBounds().contains (b); });
                check ("issue #518: " + what + ": the buttons keep a gap of at least 6 px and stay on the card at " + juce::String (percent) + " % Text size",
                       boxes.size() >= 2 && smallest >= 6 && inside, juce::String (smallest) + " px");
            };
            {
                support::NoteCard note ([] (supportnote::Choice) {});
                note.resized();
                gaps (note, "the support note");
                zpaSnap (note, "issue518-support-note-text" + juce::String (percent));
            }
            {
                latencynotice::Card card ("Focusrite USB", [] (bool) {});
                card.resized();
                gaps (card, "the latency card");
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
            // round 192f: whatever is installed here, the font LYNX picks for each of them has its characters (GitHub's Linux has
            // Droid Sans Fallback, which knows next to no Korean)
            for (const auto* lang : { "ja", "ko", "zh-Hans", "zh-Hant" })
            {
                const auto began = juce::Time::getMillisecondCounterHiRes();
                const auto family = theme::uiFontForLanguage (lang);
                const auto asked = juce::Time::getMillisecondCounterHiRes();
                theme::uiFontForLanguage (lang);
                log << "     asking for " << lang << ": " << juce::String (asked - began, 2) << " ms, again " << juce::String (juce::Time::getMillisecondCounterHiRes() - asked, 3) << " ms\n";
                const auto picked = family.isEmpty() ? face : juce::Font (juce::FontOptions (family, 16.0f, juce::Font::plain)).getTypefacePtr();
                std::set<juce::juce_wchar> chars, missing;
                const auto table = i18n::tableText (lang);
                for (auto p = table.getCharPointer(); ! p.isEmpty();)
                    if (const auto c = p.getAndAdvance(); c >= 0x2e80)
                    {
                        chars.insert (c);
                        if (picked == nullptr || ! picked->getNominalGlyphForCodepoint (c).has_value())
                            missing.insert (c);
                    }
                std::set<juce::juce_wchar> listed; // (src/ui/I18nCharacters.h, what the font is asked for at start-up)
                for (const auto& list : i18n::data::characters)
                    if (juce::String (lang) == list.id)
                        for (const auto* c = list.text; *c != 0; ++c)
                            listed.insert ((juce::juce_wchar) *c);
                chars.erase (chars.lower_bound (0x10000), chars.end());
                check ("CJK: the list of " + juce::String (lang) + "'s characters is its table's (else: python3 tools/make_i18n.py)", listed == chars);
                check ("CJK: the font LYNX picks for " + juce::String (lang) + " has its characters (" + (family.isEmpty() ? juce::String ("LYNX's own") : family) + ")",
                       chars.size() > 500 && missing.size() * 50 < chars.size(), juce::String ((int) missing.size()) + " of " + juce::String ((int) chars.size()) + " missing");
            }
            // names in these scripts (files, tracks, presets), whatever language LYNX runs in: no character stays blank. The Korean
            // ones here are everyday ones LYNX's own texts don't use
            {
                const auto names = juce::String (juce::CharPointer_UTF8 ("Lead 쨍한 꿩 뜻밖의 빛 ・ 音楽を録音 ・ 播放音乐 ・ 錄音軌道"));
                const auto font = theme::font (theme::type::title);
                juce::String blank;
                for (auto p = names.getCharPointer(); ! p.isEmpty();)
                {
                    const auto c = p.getAndAdvance();
                    if (const auto face = font.findSuitableFontForText (juce::String::charToString (c)).getTypefacePtr(); face == nullptr || ! face->getNominalGlyphForCodepoint (c).has_value())
                        blank << juce::String::charToString (c);
                }
                check ("CJK: a name in Korean, Japanese or Chinese has every character, also in a LYNX in " + i18n::current(), blank.isEmpty(), blank);
                juce::Label sample ({}, names);
                sample.setFont (font);
                sample.setColour (juce::Label::backgroundColourId, theme::colour::bg2);
                sample.setSize (720, 40);
                zpaSnap (sample, "cjk-names");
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

    // Round 190zp-a (audit K-icons 987a9c): LYNX --toolsguideglyphs <dir>: each Tools guide row's glyph as a picture for the
    // wiki (website/assets/img/glyphs/<row id>.png, 48 px, the accent on a clear ground; the site's build puts it before the
    // title of a page whose front matter names the row: "glyph: win.playlist"). Generated from the app's own icons.
    bool writeToolsGuideGlyphs190zpa (const juce::File& dir)
    {
        using namespace lynx;
        dir.createDirectory();
        int written = 0;
        for (const auto& item : toolsguide::items())
        {
            const auto glyph = toolsguide::glyphOf (item.id);
            if (glyph <= 0 || glyph >= iconCount)
                continue;
            juce::Image image (juce::Image::ARGB, 48, 48, true);
            {
                juce::Graphics g (image);
                icons::draw (g, (Icon) glyph, { 4.0f, 4.0f, 40.0f, 40.0f }, juce::Colour (themes::defaultAccent));
            }
            const auto file = dir.getChildFile (juce::String (item.id) + ".png");
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream(); out != nullptr && png.writeImageToStream (image, *out))
                ++written;
        }
        return written > 0;
    }
