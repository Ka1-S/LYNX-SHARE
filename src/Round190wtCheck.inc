    // Round 190wt (0.1.35 UX fix batch 5, audit W3 /mnt/e/lynx-work/audit035/GAPS-W3.md): windows, design and usability.
    // Included in the app class of Main.cpp; --round190wttest <report> [<shot prefix>], --selftest "round190wt", and the
    // text-fit gate --textfitgate <outdir> [langs] [--baseline <tsv>] (tests/textfit-baseline.tsv). Every modal it could
    // open is answered by a hook (the audio editor's close question) or closed before it returns.

    // ---- the text-fit gate: the windows of the audit's --windowshots route, an empty project, 1600 x 900, in `lang`;
    // every cut text (widgets and painted text, checkTextFit + ui/TextFitProbe) once per window
    juce::StringArray textFitGate190wt (const juce::String& lang, const juce::File& shotsFolder = {})
    {
        using namespace lynx;
        i18n::apply (lang);
        textFitLog().clear();
        pluginthumbs::skipRenderingForChecks(); // (the picker below: no renderer child left to the checks after)
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            offline.dispatchPendingMessages();
            ui.waitForBrowserForSnapshot();
            const auto look = [&] (juce::Component& c, const juce::String& id) {
                if (c.getWidth() <= 0 || c.getHeight() <= 0)
                    return;
                if (shotsFolder != juce::File())
                    saveSnapshot (c, shotsFolder.getChildFile (lang + "-" + id + ".png").getFullPathName());
                else
                    checkTextFit (c, id);
            };
            ui.showDesktopForSnapshot (false);
            offline.dispatchPendingMessages();
            look (ui, "desktop");
            // round 193b2: the welcome box ("Langua...", "Soun..." in 0.1.35.1): this gate had never opened it
            {
                onboardui::WelcomeHost welcome;
                welcome.updatesShown = true;
                const auto box = onboardui::makeWelcomeOverlay (std::move (welcome));
                box->setSize (1408, 880);
                look (*box, "welcome");
            }
            const std::pair<int, const char*> tabs[] = { { 0, "channel-rack" }, { 1, "piano-roll" }, { 2, "playlist" }, { 3, "mixer" } };
            for (const auto& [tab, id] : tabs)
            {
                ui.selectTabForSnapshot (tab);
                offline.dispatchPendingMessages();
                look (ui, id);
            }
            ui.showDesktopForSnapshot (true);
            offline.dispatchPendingMessages();
            look (ui, "desktop-panels");
            look (ui.getBrowserForSnapshot(), "browser");
            {
                // round 191k-B (191h D4): File › Project files... with every kind of row, its buttons enabled
                ProjectFilesActions actions;
                actions.missingFiles = actions.purgeUnusedClips = actions.deleteUnusedAndSave = actions.collectAndSave = actions.openProjectFolder = [] {};
                auto files = makeProjectFilesPanel (projectFilesSnapshotInfo(), actions, 1);
                look (*files, "project-files");
            }
            ui.togglePluginPickerForSnapshot();
            offline.dispatchPendingMessages();
            if (auto* picker = ui.pluginPickerForSnapshot())
                look (*picker, "plugin-picker");
            ui.togglePluginPickerForSnapshot();
            ui.showDesktopForSnapshot (false);
            ui.selectTabForSnapshot (2);
            ui.setLayoutStyle (layoutstyle::Style::clipLaunch);
            offline.dispatchPendingMessages();
            ui.resized();
            look (ui, "layout-cliplaunch");
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            offline.dispatchPendingMessages();
            ui.selectTabForSnapshot (2);
            ui.setLayoutStyle (layoutstyle::Style::simple);
            offline.dispatchPendingMessages();
            if (auto* simple = ui.getSimpleWorkflowForSnapshot())
            {
                simple->hideChooser();
                offline.dispatchPendingMessages();
            }
            ui.resized();
            look (ui, "layout-simple");
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            offline.dispatchPendingMessages();
            ui.showDesktopForSnapshot (false);
            // a Sampler channel's settings window (FL's Channel settings: the "File" / "RANGE" captions)
            offline.editSong ([] (Song& s) {
                if (s.channels.empty())
                    s.channels.emplace_back();
                s.channels[0].instrument = InstrumentKind::sampler;
            }, false);
            if (auto panel = makeChannelSettingsPanel (offline, 0))
            {
                juce::Component frame;
                frame.setSize (panel->getWidth(), panel->getHeight());
                frame.addAndMakeVisible (*panel);
                panel->setTopLeftPosition (0, 0);
                look (frame, "channel-settings");
            }
            // round 190zg (to-do: "the Sampler window counts"): the docked window FL opens, routed to the Master, on its
            // three tabs: its title bar (the gear, the name), the header's TRACK box and the Misc tab were not measured
            offline.editSong ([] (Song& s) {
                s.channels[0].mixerTrack = 0;
                s.channels[0].name = "Sampler";
            }, false);
            offline.dispatchPendingMessages();
            if (auto window = makeChannelWindowForShot (offline, 0, 0))
            {
                look (*window, "sampler-window");
                showChannelWindowTab (*window, 1);
                look (*window, "sampler-window-envelope");
                showChannelWindowTab (*window, -1);
                look (*window, "sampler-window-misc");
                // (row 8ba1db, audit UX-channelSettings-C02: made smaller, the page shrank label by label) the window made
                // as small as the audit's 520 px: one factor for the whole page, as FL scales its windows
                showChannelWindowTab (*window, 0);
                window->setSize (520, juce::roundToInt ((double) window->getHeight() * 520.0 / juce::jmax (1, window->getWidth())));
                offline.dispatchPendingMessages();
                look (*window, "sampler-window-small");
            }
            // the Export window with its presets row (round 190wt: "Renam...", "Disk space: 477.1 ...")
            if (auto panel = makeExportPanelWithAdditions (offline))
            {
                juce::Component frame;
                frame.setSize (panel->getWidth(), panel->getHeight());
                frame.addAndMakeVisible (*panel);
                panel->setTopLeftPosition (0, 0);
                look (frame, "export");
            }
            // the stem separation options (coordinator 12-08: 190wr's "When done" box read "Mute source tr..."; measured
            // here so the gate sees it once that branch lands)
            if (auto stems = makeStemOptionsPanel (stemsplit::Options {}, [] (stemsplit::Options) {}))
            {
                if (stems->getWidth() <= 0 || stems->getHeight() <= 0)
                    stems->setSize (460, 320);
                juce::Component frame;
                frame.setSize (stems->getWidth(), stems->getHeight());
                frame.addAndMakeVisible (*stems);
                stems->setTopLeftPosition (0, 0);
                look (frame, "stem-options");
            }
            const std::pair<SettingsPage, const char*> pages[] = { { SettingsPage::audio, "settings-audio" },     { SettingsPage::general, "settings-general" },
                                                                   { SettingsPage::files, "settings-files" },     { SettingsPage::extras, "settings-extras" },
                                                                   { SettingsPage::project, "settings-project" } };
            for (const auto& [page, id] : pages)
            {
                auto panel = makeSettingsPanel (offline, page);
                if (panel == nullptr)
                    continue;
                juce::Component frame;
                frame.setSize (panel->getWidth(), panel->getHeight());
                frame.addAndMakeVisible (*panel);
                panel->setTopLeftPosition (0, 0);
                look (frame, id);
            }
            closeAllToolWindows();
        }
        // round 190zg (to-do: "the plugin editors count"): every editor --editorshots makes, as on a computer without FL
        // Studio (CI's runner: the same editors and texts on every machine; FL's own folders show nowhere)
        {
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
            auto slug = [] (juce::String n) { return n.toLowerCase().retainCharacters ("abcdefghijklmnopqrstuvwxyz0123456789 -").trim().replaceCharacter (' ', '-'); };
            forEachEditor190zg ([] (const juce::String&) { return true; },
                                [&] (juce::Component& c, const juce::String& kind, const juce::String& name, const juce::String&) {
                                    if (c.getWidth() > 0 && c.getHeight() > 0)
                                        shotsFolder != juce::File() ? saveSnapshot (c, shotsFolder.getChildFile (lang + "-" + kind + "-" + slug (name) + ".png").getFullPathName())
                                                                    : checkTextFit (c, kind + "-" + slug (name));
                                },
                                [] (const juce::String&, const juce::String&, const juce::String&) {});
            setEnv ("LYNX_NO_FL", noFl);
            refreshFlStudioAccess();
        }
        auto lines = textFitLog();
        textFitLog().clear();
        i18n::apply ("en");
        return lines;
    }

    // The committed counts (tests/textfit-baseline.tsv: lang <TAB> count); -1 when the language has no row. The rows are
    // the Linux build's (its bundled Open Sans, as CI draws); Windows / macOS fonts measure differently, so they read the
    // rows "<lang>@windows" / "<lang>@macos" and are not gated without one.
    static int textFitBaseline190wt (const juce::File& file, const juce::String& lang)
    {
       #if JUCE_WINDOWS
        const auto key = lang + "@windows";
       #elif JUCE_MAC
        const auto key = lang + "@macos";
       #else
        const auto key = lang;
       #endif
        juce::StringArray lines;
        lines.addLines (file.loadFileAsString());
        for (const auto& line : lines)
            if (line.upToFirstOccurrenceOf ("\t", false, false).trim() == key)
                return line.fromFirstOccurrenceOf ("\t", false, false).trim().getIntValue();
        return -1;
    }

    // --textfitgate <outdir> [langs|all] [--baseline <tsv>]: per language <outdir>/<lang>-textfit.txt and report.txt
    // (lang count baseline verdict); result FAIL when a language cuts more texts than its baseline row.
    bool runTextFitGate190wt (const juce::File& outdir, juce::String langs, const juce::File& baseline, bool shots)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        outdir.createDirectory();
        juce::StringArray list;
        if (langs.isEmpty() || langs == "all")
            for (const auto& l : i18n::languages())
                list.add (l.id);
        else
            list.addTokens (langs, ", ", ""); // (comma or space separated)
        list.removeEmptyStrings();
        juce::StringArray report { "lang\tcount\tbaseline\tverdict" };
        auto ok = true;
        for (const auto& lang : list)
        {
            const auto lines = textFitGate190wt (lang, shots ? outdir : juce::File());
            outdir.getChildFile (lang + "-textfit.txt").replaceWithText (lines.joinIntoString ("\n") + "\n");
            const auto base = baseline.existsAsFile() ? textFitBaseline190wt (baseline, lang) : -1;
            const auto fine = base < 0 || lines.size() <= base;
            ok = ok && fine;
            report.add (lang + "\t" + juce::String (lines.size()) + "\t" + juce::String (base) + "\t" + (fine ? "ok" : "MORE CUTS"));
        }
        report.add (juce::String ("result=") + (ok ? "OK" : "FAIL"));
        outdir.getChildFile ("report.txt").replaceWithText (report.joinIntoString ("\n") + "\n");
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return ok;
    }

    juce::String round190wtCheck (juce::String& log, const juce::String& shots = {})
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
        const auto closeModals = [&settle] {
            juce::PopupMenu::dismissAllActiveMenus();
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (40);
        };
        const auto mouseOn = [] (juce::Component& target, juce::Point<int> p, juce::ModifierKeys mods) {
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now, p.toFloat(), now, 1, false);
        };
        const auto shoot = [&shots] (juce::Component& c, const juce::String& name) {
            if (shots.isNotEmpty())
                saveSnapshot (c, shots + "-" + name + ".png");
        };
        std::function<juce::Component* (juce::Component&, std::function<bool (juce::Component&)>)> findIn
            = [&findIn] (juce::Component& root, std::function<bool (juce::Component&)> wanted) -> juce::Component* {
            for (auto* child : root.getChildren())
            {
                if (wanted (*child))
                    return child;
                if (auto* found = findIn (*child, wanted))
                    return found;
            }
            return nullptr;
        };

        // ============ item 11: the plugin picker's tiles say what a built-in plugin is for (its hint, one sentence)
        {
            const auto sytrus = pluginPickerPurposeForCheck ("Sytrus", true);
            check ("11 picker: Sytrus's hint has its purpose", sytrus.startsWith ("Six-operator FM") && sytrus.endsWith ("unison."), sytrus);
            check ("11 ... an effect's too (Delay)", pluginPickerPurposeForCheck ("Delay", false).startsWith ("Simple echo"));
            check ("11 ... none for a plugin the catalogue doesn't know", pluginPickerPurposeForCheck ("Some VST 3", false).isEmpty());
            i18n::apply ("de");
            const auto german = pluginPickerPurposeForCheck ("Sytrus", true);
            check ("11 ... in the UI language", german.isNotEmpty() && german != sytrus, german);
            i18n::apply ("ja");
            const auto japanese = pluginPickerPurposeForCheck ("Sytrus", true);
            check ("11 ... cut at the first Japanese full stop", japanese.isNotEmpty() && japanese.length() < tr ("Six-operator FM and ring-modulation synth with a modulation matrix, three filters and unison. It plays imported FL Studio Sytrus channels and presets.").length(),
                   japanese);
            i18n::apply ("en");
        }

        // ============ item 11: FL's daily Browser roots: Recent files under Current project, Recorded (FL-PROOF Q5)
        {
            AudioEngine offline (false);
            const auto keepPrefs = BrowserComponent::readPrefs;
            BrowserComponent::readPrefs = false;
            {
                BrowserComponent browser (offline);
                browser.setSize (260, 900);
                browser.setTab (BrowserComponent::allTab);
                settle (30);
                const auto labels = browser.rowLabelsForCheck();
                const auto project = labels.indexOf (tr ("Current project")), recentRow = labels.indexOf (tr ("Recent files"));
                check ("11 Browser: Recent files is the root after Current project", project >= 0 && recentRow == project + 1,
                       labels.joinIntoString (", ").substring (0, 400));
                check ("11 ... and Recorded is a root", labels.contains (tr ("Recorded")));
                shoot (browser, "browser-daily-roots");
            }
            BrowserComponent::readPrefs = keepPrefs;
        }

        // ============ item 4: the snap box's short form in every language (EditorTools.cpp grid::shortName)
        {
            check ("4 short form: English \"Line (follows zoom)\" -> \"Line\"", grid::shortName ("Line (follows zoom)") == "Line");
            check ("4 short form: Korean without a space before the note", grid::shortName (juce::String::fromUTF8 ("\xec\x84\xa0(\xec\xa4\x8c\xec\x9d\x84 \xeb\x94\xb0\xeb\xa6\x84)"))
                                                                             == juce::String::fromUTF8 ("\xec\x84\xa0"));
            check ("4 short form: Chinese fullwidth parenthesis", grid::shortName (juce::String::fromUTF8 ("\xe7\xba\xbf\xef\xbc\x88\xe8\xb7\x9f\xe9\x9a\x8f\xe7\xbc\xa9\xe6\x94\xbe\xef\xbc\x89"))
                                                                     == juce::String::fromUTF8 ("\xe7\xba\xbf"));
            check ("4 short form: a name without a note stays whole", grid::shortName ("1/4 step") == "1/4 step");
            for (const auto* lang : { "ko", "zh-Hans", "zh-Hant", "ja" })
            {
                i18n::apply (lang);
                const auto main = grid::mainText();
                const auto full = tr ("Line (follows zoom)");
                check (juce::String ("4 \"Main: Line\" in ") + lang + " has no note in parentheses", ! main.containsAnyOf (juce::String::fromUTF8 ("(\xef\xbc\x88")) && main.isNotEmpty(),
                       main + " / " + full);
            }
            i18n::apply ("en");
        }

        // ============ item 2: History, a right-click no longer goes to the step; Enter does; resets can be undone
        {
            AudioEngine offline (false);
            for (int i = 0; i < 4; ++i)
                offline.editSong ([i] (Song& s) { s.bpm = 100.0 + i; });
            settle (20);
            const auto steps = offline.getHistorySize();
            const auto position = offline.getHistoryPosition();
            {
                AudioEngine empty (false);
                auto emptyPanel = makeHistoryPanel (empty);
                emptyPanel->setSize (340, 420);
                shoot (*emptyPanel, "history-empty");
            }
            auto panel = makeHistoryPanel (offline);
            panel->setSize (340, 420);
            shoot (*panel, "history-steps");
            auto* list = dynamic_cast<juce::ListBox*> (findIn (*panel, [] (juce::Component& c) { return dynamic_cast<juce::ListBox*> (&c) != nullptr; }));
            check ("2 History panel has its list", list != nullptr && list->getListBoxModel() != nullptr);
            if (list != nullptr && list->getListBoxModel() != nullptr && steps >= 3)
            {
                auto* model = list->getListBoxModel();
                const auto row = 1; // (oldest first by default: row 1 = step 1, before the current one)
                model->listBoxItemClicked (row, mouseOn (*list, { 20, 30 }, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier | juce::ModifierKeys::popupMenuClickModifier)));
                settle (30);
                check ("2 a right-click on a History row keeps the project where it is", offline.getHistoryPosition() == position,
                       juce::String (offline.getHistoryPosition()) + " vs " + juce::String (position));
                closeModals();
                model->listBoxItemClicked (row, mouseOn (*list, { 20, 30 }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier)));
                settle (30);
                check ("2 a left-click goes to that step", offline.getHistoryPosition() != position, juce::String (offline.getHistoryPosition()));
                model->returnKeyPressed (model->getNumRows() - 1);
                settle (30);
                check ("2 Enter on a row goes to that step", offline.getHistoryPosition() == position, juce::String (offline.getHistoryPosition()));
                // FL's "Reset history" asks first: Cancel keeps every step, Reset drops them and keeps the song
                const auto bpm = offline.getSong().bpm;
                historyPanelResetForCheck (*panel, false);
                settle (20);
                check ("2 Reset history, answered Cancel, keeps the steps", offline.getHistorySize() == steps, juce::String (offline.getHistorySize()));
                historyPanelResetForCheck (*panel, true);
                settle (20);
                check ("2 ... answered Reset, leaves one step and the song as it was", offline.getHistorySize() == 1 && offline.getSong().bpm == bpm && ! offline.canUndo(),
                       juce::String (offline.getHistorySize()));
                for (int i = 0; i < 4; ++i)
                    offline.editSong ([i] (Song& s) { s.bpm = 110.0 + i; });
                settle (20);
            }
            // the reset of Customize › Menus can be undone from its notice
            {
                MainComponent ui (offline, false);
                ui.setSize (1400, 800);
                ui.setVisible (true);
                ui::addNoticeHost (&ui);
                auto saved = menuui::store();
                menuui::store().menus["File"].ordered = true;
                MenuEditorPage page ({ [] (const std::string&) { juce::PopupMenu m; m.addItem ("A", [] {}); return m; }, [] {} });
                page.setSize (600, 400);
                page.resetAll();
                settle (40);
                check ("2 Reset all menus empties the menus", menuui::store().isEmpty());
                juce::Button* undo = nullptr;
                for (int i = 0; i < ui::shownNoticeCount() && undo == nullptr; ++i)
                    if (auto* card = ui::shownNotice (i))
                        undo = dynamic_cast<juce::Button*> (findIn (*card, [] (juce::Component& c) { return c.getComponentID() == "notice.action"; }));
                check ("2 ... and its notice offers Undo", undo != nullptr);
                if (undo != nullptr)
                {
                    undo->triggerClick();
                    settle (60);
                    check ("2 ... which brings the menus back", ! menuui::store().isEmpty());
                }
                ui::clearNotices();
                ui::postNotice ({}, 0); // (and its line in the hint bar: the checks after read the bar's hints)
                ui::removeNoticeHost (&ui);
                menuui::store() = saved;
                menuui::save();
            }
        }

        // ============ item 1: the audio editor asks before it drops edits (Send to channel / Save as..., Discard, Cancel)
        {
            AudioEngine offline (false);
            const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190wt-edit.wav");
            {
                juce::AudioBuffer<float> buffer (1, 4410);
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                    buffer.setSample (0, i, (float) i / (float) buffer.getNumSamples());
                wav.deleteFile();
                juce::WavAudioFormat format;
                if (auto stream = std::unique_ptr<juce::OutputStream> (wav.createOutputStream()))
                    if (auto writer = std::unique_ptr<juce::AudioFormatWriter> (format.createWriterFor (stream.get(), 44100.0, 1, 16, {}, 0)))
                    {
                        stream.release();
                        writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
                    }
            }
            offline.editSong ([&wav] (Song& s) {
                if (s.channels.empty())
                    s.channels.emplace_back();
                s.channels[0].name = "Kick";
                s.channels[0].instrument = InstrumentKind::sampler;
                s.channels[0].samplePath = wav.getFullPathName().toStdString();
            }, false);
            auto editor = makeAudioEditorPanel (offline, 0, -1, false);
            check ("1 an audio editor on the channel's sample", editor != nullptr);
            if (editor != nullptr)
            {
                juce::String question;
                auto closed = 0;
                check ("1 without edits it closes at once", ! audioEditorCloseForCheck (*editor, false, 0, question, [&closed] { ++closed; }));
                const auto askedCancel = audioEditorCloseForCheck (*editor, true, 0, question, [&closed] { ++closed; });
                check ("1 with an edit it asks first", askedCancel && question.contains ("Kick") && question.contains (tr ("Send to channel"))
                                                           && question.contains (tr ("Discard")) && question.contains (tr ("Cancel")), question);
                check ("1 Cancel keeps the window and the edits", closed == 0 && audioEditorHasUnsentEditsForCheck (*editor));
                audioEditorCloseForCheck (*editor, false, 1, question, [&closed] { ++closed; });
                settle (30);
                const auto path = lynx::utf8text::toJuce (offline.getSong().channels[0].samplePath);
                check ("1 Send to channel: the channel plays the edited audio, then the window closes",
                       closed == 1 && path != wav.getFullPathName() && ! audioEditorHasUnsentEditsForCheck (*editor), path);
                audioEditorCloseForCheck (*editor, true, 2, question, [&closed] { ++closed; });
                check ("1 Discard closes without sending", closed == 2 && lynx::utf8text::toJuce (offline.getSong().channels[0].samplePath) == path);
                juce::File (path).deleteFile();
            }
            editor.reset();
            wav.deleteFile();
        }

        // ============ item 9: the Mixer outlines the strip a Browser / picker drop would land on
        {
            AudioEngine offline (false);
            MixerStrips strips (offline);
            strips.setSize (900, 420);
            settle (20);
            BrowserComponent::setDraggedPluginForCheck (nullptr, [] { return std::optional<EffectSlot> (makeEffectSlot (EffectKind::eq)); });
            const juce::var fxDrag (juce::String (BrowserComponent::effectDragDescription) + "|EQ");
            const auto x = strips.stripLeft (2) + strips.widthOf (2) / 2;
            strips.itemDragEnter ({ fxDrag, nullptr, { x, 200 } });
            check ("9 mixer: the strip under an effect drag is marked", strips.dropHoverForCheck() == 2, juce::String (strips.dropHoverForCheck()));
            shoot (strips, "mixer-drop-target");
            {
                // (a software image, its Graphics gone before the read: Windows' Direct2D images are drawn when it ends)
                juce::Image picture (juce::Image::ARGB, 900, 420, true, juce::SoftwareImageType());
                {
                    juce::Graphics g (picture);
                    strips.paintEntireComponent (g, true);
                }
                const auto edge = picture.getPixelAt (strips.stripLeft (2) + 1, 210);
                check ("9 ... with an accent outline", std::abs (edge.getHue() - theme::colour::accent.getHue()) < 0.05f && edge.getSaturation() > 0.3f,
                       edge.toDisplayString (true));
            }
            strips.itemDragExit ({ fxDrag, nullptr, { x, 200 } });
            check ("9 ... and unmarked when the drag leaves", strips.dropHoverForCheck() < 0);
            BrowserComponent::setDraggedPluginForCheck (nullptr, nullptr);
        }

        // ============ item 3: the Device View takes the first drop on a track without devices (Live)
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setVisible (true);
            const auto shownBefore = DetailView::shownSetting;
            const auto devicesBefore = DetailView::devicesPage;
            DetailView::shownSetting = true;
            DetailView::devicesPage = true;
            ui.setClipLaunchWorkflow (true);
            settle (40);
            ui.resized();
            if (auto* detail = ui.getDetailViewForSnapshot())
            {
                const auto track = trackmodes::firstFreeTrack (offline.getSong());
                detail->showSelection (track, 0);
                detail->setPage (DetailView::Page::devices);
                settle (40);
                check ("3 an empty track: no chain shown", detail->chainInsertForCheck() < 0 && detail->chainChannelForCheck() < 0,
                       "track " + juce::String (track));
                shoot (*detail, "device-view-empty");
                BrowserComponent::setDraggedPluginForCheck (nullptr, [] { return std::optional<EffectSlot> (makeEffectSlot (EffectKind::eq)); });
                const juce::var fxDrag (juce::String (BrowserComponent::effectDragDescription) + "|EQ");
                const auto taken = detail->dropOnChainForCheck ({ fxDrag, nullptr, { 40, 40 } });
                settle (40);
                const auto chain = detailchain::forTrack (offline.getSong(), track);
                check ("3 the empty Device View takes an audio effect", taken && chain.insert > 0, "insert " + juce::String (chain.insert));
                check ("3 ... into that track's chain",
                       chain.insert > 0 && ! offline.getSong().mixer[(std::size_t) chain.insert].effects.empty()
                           && offline.getSong().mixer[(std::size_t) chain.insert].effects.back().kind == EffectKind::eq);
                const auto other = trackmodes::firstFreeTrack (offline.getSong());
                detail->showSelection (other, 0);
                settle (40);
                BrowserComponent::setDraggedPluginForCheck ([] {
                    ChannelDef c;
                    c.name = "Synth";
                    c.instrument = InstrumentKind::synth;
                    return std::optional<ChannelDef> (c);
                }, nullptr);
                const juce::var genDrag (juce::String (BrowserComponent::generatorDragDescription) + "|Synth");
                const auto channelsBefore = offline.getSong().channels.size();
                const auto tookInstrument = detail->dropOnChainForCheck ({ genDrag, nullptr, { 40, 40 } });
                settle (40);
                check ("3 ... and an instrument (a new MIDI track)", tookInstrument && offline.getSong().channels.size() == channelsBefore + 1
                                                                       && detailchain::forTrack (offline.getSong(), other).channel >= 0);
                BrowserComponent::setDraggedPluginForCheck (nullptr, nullptr);
            }
            else
                check ("3 the Clip-launch layout has its Detail View", false);

            // ============ item 7: the clip grid scrolls with bars (Live's Session View), so no track hides past the edge
            if (auto* grid = ui.getClipGridForSnapshot())
            {
                const auto oldBounds = grid->getBounds();
                grid->setSize (460, 260);
                settle (30);
                juce::ScrollBar* horizontal = nullptr;
                for (auto* child : grid->getChildren())
                    if (auto* bar = dynamic_cast<juce::ScrollBar*> (child); bar != nullptr && ! bar->isVertical())
                        horizontal = bar;
                check ("7 the grid has a horizontal scroll bar", horizontal != nullptr);
                if (horizontal != nullptr)
                {
                    check ("7 ... shown when the tracks are wider than the grid", horizontal->isVisible() && horizontal->getWidth() > 0,
                           horizontal->getBounds().toString() + " range " + juce::String (horizontal->getMaximumRangeLimit()));
                    const auto before = clipGridCellForSnapshot (*grid, 0, 0, 0).getX();
                    horizontal->setCurrentRangeStart (horizontal->getMaximumRangeLimit());
                    settle (20);
                    const auto after = clipGridCellForSnapshot (*grid, 0, 0, 0).getX();
                    check ("7 ... and dragging it scrolls the tracks", after < before, juce::String (before) + " -> " + juce::String (after));
                    shoot (*grid, "clip-grid-scrollbar");
                    horizontal->setCurrentRangeStart (0.0);
                }
                grid->setBounds (oldBounds);
                settle (20);
            }
            DetailView::shownSetting = shownBefore;
            DetailView::devicesPage = devicesBefore;
            ui.setClipLaunchWorkflow (false);
            settle (20);
        }

        // ============ item 8b: a selected note stands apart from the notes (FL replaces its colour; LYNX's notes are red)
        {
            // (LYNX's own red notes by brightness at every velocity; the 15 other colour groups, a hue wheel, by colour:
            // FL's selection is one colour too, told apart from a group colour by its hue)
            const auto selectedNote = theme::selectedNoteColour();
            auto closestRed = 1.0f, closestGroup = 1.0f;
            const auto distance = [] (juce::Colour a, juce::Colour b) {
                const auto d = [] (juce::uint8 x, juce::uint8 y) { return ((float) x - (float) y) / 255.0f; };
                return std::sqrt ((d (a.getRed(), b.getRed()) * d (a.getRed(), b.getRed()) + d (a.getGreen(), b.getGreen()) * d (a.getGreen(), b.getGreen())
                                   + d (a.getBlue(), b.getBlue()) * d (a.getBlue(), b.getBlue())) / 3.0f);
            };
            for (auto velocity : { 0.0f, 0.5f, 0.8f, 1.0f })
                closestRed = juce::jmin (closestRed, std::abs (selectedNote.getPerceivedBrightness() - theme::noteGroupColour (0, velocity).getPerceivedBrightness()));
            for (int group = 1; group < 16; ++group)
                for (auto velocity : { 0.0f, 0.5f, 0.8f, 1.0f })
                    closestGroup = juce::jmin (closestGroup, distance (selectedNote, theme::noteGroupColour (group, velocity)));
            check ("8b a selected note is apart from LYNX's notes at every velocity by brightness", closestRed >= 0.12f, juce::String (closestRed, 3));
            check ("8b ... and from every other note colour group", closestGroup >= 0.12f, juce::String (closestGroup, 3));
            const auto red = std::abs (selectedNote.getPerceivedBrightness() - theme::noteGroupColour (0, 0.8f).getPerceivedBrightness());
            check ("8b ... clearly from LYNX's red notes", red >= 0.25f, juce::String (red, 3) + " " + selectedNote.toDisplayString (false));
        }

        // (the picture of a selected and an unselected run of notes, for the review against FL's fl-213-pr-selected.png)
        if (shots.isNotEmpty())
        {
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.patterns.resize (1);
            song.patterns[0].notes.clear();
            const int keys[] = { 60, 64, 67, 72, 71, 67, 64, 62 };
            for (int i = 0; i < 8; ++i)
            {
                Note n;
                n.channel = 0;
                n.key = keys[i];
                n.start = i * ppq;
                n.length = ppq / 2;
                n.velocity = 0.6f + 0.05f * (float) i;
                song.patterns[0].notes.push_back (n);
            }
            song.currentPattern = 0;
            offline.setSong (std::move (song));
            offline.setSelectedChannel (0);
            offline.dispatchPendingMessages();
            PianoRollComponent roll (offline);
            roll.setBounds (0, 0, 900, 520);
            roll.setVisible (true);
            roll.scrollToNotes (true);
            roll.setSelectionForSnapshot ({ 4, 5, 6, 7 });
            offline.dispatchPendingMessages();
            shoot (roll, "pianoroll-selected-notes");
        }

        // ============ item 8: a tool window reopens where it was
        {
            forgetToolWindowPlace ("check190wt");
            auto content = std::make_unique<juce::Component>();
            content->setSize (300, 200);
            if (auto* window = openToolWindow (std::move (content), "190wt", "check190wt:a", true))
            {
                window->setBounds (123, 145, 360, 240);
                auto* inside = window->getContentComponent();
                closeToolWindowOf (*inside);
                settle (60);
                const auto place = rememberedToolWindowPlace ("check190wt:b");
                check ("8 a closed tool window's place is kept for its kind", place == juce::Rectangle<int> (123, 145, 360, 240), place.toString());
                auto again = std::make_unique<juce::Component>();
                again->setSize (300, 200);
                if (auto* reopened = openToolWindow (std::move (again), "190wt", "check190wt:b", true))
                {
                    const auto display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (place);
                    const auto onScreen = display != nullptr && display->userArea.contains (place);
                    check ("8 ... and the next one of its kind opens there", ! onScreen || reopened->getBounds() == place, reopened->getBounds().toString());
                    closeToolWindowOf (*reopened->getContentComponent());
                    settle (40);
                }
            }
            forgetToolWindowPlace ("check190wt");
        }

        // ============ item 5: the text-fit check sees painted text, and English stays within its gate
        {
            juce::Component box;
            struct Painted final : juce::Component
            {
                void paint (juce::Graphics& g) override
                {
                    g.setFont (theme::font (14.0f));
                    g.drawText ("A much too long caption for this box", getLocalBounds(), juce::Justification::centredLeft, true);
                    textcache::drawText (g, theme::fitMiddle ("Insert 1 with a long name", g.getCurrentFont(), 40.0f), juce::Rectangle<int> (0, 20, 40, 18),
                                         juce::Justification::centredLeft, false);
                }
            } painted;
            box.setSize (200, 60);
            painted.setBounds (0, 0, 60, 40);
            painted.setName ("painted");
            box.addAndMakeVisible (painted);
            const auto cuts = textfit::paintedCuts (box);
            const auto has = [&cuts] (const char* kind) { return std::any_of (cuts.begin(), cuts.end(), [kind] (const auto& c) { return c.kind == kind; }); };
            check ("5 the probe sees a painted ellipsis", has ("ellipsis"), juce::String ((int) cuts.size()));
            check ("5 the probe sees FL's middle ellipsis", has ("middle"));
            check ("5 ... and names the component that drew them",
                   ! cuts.empty() && std::all_of (cuts.begin(), cuts.end(), [&painted] (const auto& c) { return c.component == &painted; }));
            const auto baseline = juce::File::getCurrentWorkingDirectory().getChildFile ("tests/textfit-baseline.tsv");
            const auto base = baseline.existsAsFile() ? textFitBaseline190wt (baseline, "en") : -1;
            juce::StringArray lines;
            auto measured = true;
            // (round 190zt, integration 5 fix item 3: the count is measured in process again. What the checks before left was
            // JUCE's typeface cache: a font first used while JUCE's own look was the default (the Browser roots and History
            // items build components before the app's look is set) keeps the typeface JUCE's look chose, and the editors'
            // small captions then measured wider: 136 cuts here, 183 on 190zg's build, where a fresh --textfitgate counts 72.
            // The gate below runs with the app's look and an empty typeface cache, as the route does. LYNX_TEXTFIT_CHILD=1
            // still measures in a fresh LYNX, as integration 5 did.)
            const auto viaRoute = [&] (juce::StringArray& out) {
                // (integration 5, round 190zr: where a row gates, a fresh LYNX runs the --textfitgate route itself, as CI's
                // Text-fit gate step does. Since round 190zg the gate counts every plugin editor, and inside the self-test
                // the checks before this one leave state the editors read: CI-way runs counted 91 / 138 English cuts, 183 on
                // 190zg's own build, where the route counts 72; the baseline rows are the route's counts)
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
                const auto dir = juce::File::createTempFile ("round190wt-textfit");
                dir.getChildFile ("profile").createDirectory();
                const auto oldProfile = juce::SystemStats::getEnvironmentVariable ("LYNX_PROFILE_DIR", {});
                setEnv ("LYNX_PROFILE_DIR", dir.getChildFile ("profile").getFullPathName());
                juce::ChildProcess child;
                const auto started = child.start (juce::StringArray { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName(),
                                                                      "--textfitgate", dir.getFullPathName(), "en", "--baseline", baseline.getFullPathName() }, 0);
                setEnv ("LYNX_PROFILE_DIR", oldProfile);
                const auto finished = started && child.waitForProcessToFinish (600000);
                if (started && ! finished)
                    child.kill();
                const auto ok = finished && dir.getChildFile ("report.txt").existsAsFile();
                out.addLines (dir.getChildFile ("en-textfit.txt").loadFileAsString());
                out.removeEmptyStrings();
                dir.deleteRecursively();
                return ok;
            };
            const auto childRoute = juce::SystemStats::getEnvironmentVariable ("LYNX_TEXTFIT_CHILD", {}) == "1";
            if (base >= 0 && childRoute)
            {
                measured = viaRoute (lines);
            }
            else
            {
                // (as the --textfitgate route measures: the app's look, an empty typeface cache and the default Pattern
                // layout, whatever the checks before left; without a row on this system the count is only logged)
                const auto layoutBefore = layoutstyle::current();
                layoutstyle::setCurrent (layoutstyle::Style::pattern);
                auto* lookBefore = &juce::LookAndFeel::getDefaultLookAndFeel();
                juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
                // (round 190zp-a: JUCE's typeface cache keeps the face it found for a font name and style through the default look of
                // the time it was first asked; checks before this one measure with the default look set to none, JUCE's own, whose
                // face is the system's (DejaVu Sans here, wider than LYNX's Open Sans). Measured with those faces the WM leg at 200 %
                // cut 102 English texts where the gate alone cuts 25. The caches that hold those faces (JUCE's, LYNX's fonts, the
                // text layouts and widths, the drawn images) are emptied with the look switch, and again when the look goes back,
                // so each look draws with its own faces)
                const auto forgetFaces = [] {
                    juce::Typeface::clearTypefaceCache();
                    theme::clearFontCache();
                    textcache::clearAll();
                    ui::clearImageCaches();
                };
                const auto cachedFace = [] {
                    const auto f = theme::font (9.5f, true);
                    auto* face = f.getTypefacePtr().get();
                    return (face != nullptr ? face->getName() + "/" + face->getStyle() : juce::String ("none")) + ", \"PREDELAY\" "
                           + juce::String (juce::GlyphArrangement::getStringWidth (f, "PREDELAY"), 1) + " px";
                };
                const auto faceBefore = cachedFace();
                forgetFaces();
                log << "     (text-fit faces: " << faceBefore << " as the checks before left them, " << cachedFace() << " in the app's look)\n";
                lines = textFitGate190wt ("en");
                juce::LookAndFeel::setDefaultLookAndFeel (lookBefore);
                forgetFaces();
                layoutstyle::setCurrent (layoutBefore);
            }
            // (round 191c: integration 7 measured the count over the row again in a fresh LYNX: in process, its CI-way run
            // kept 3 cuts, the File caption of the channel settings / Sampler window drawn "F…". That was JUCE's own cache
            // of shaped lines (Graphics' drawFittedText), keyed by the font's options and not by the face: a line shaped by a
            // check before this one, in JUCE's look's DejaVu Sans, was found again for the same text and box. JUCE fix 420
            // empties it with the typeface cache (forgetFaces above), so the in-process count is the route's and gates
            // alone.)
            check ("5 English text-fit gate: no more cut texts than tests/textfit-baseline.tsv", base < 0 || (measured && lines.size() <= base),
                   juce::String (measured ? "" : "the --textfitgate run gave no report; ") + juce::String (lines.size()) + " cut, baseline " + juce::String (base)
                       + (lines.size() > base ? ": " + lines.joinIntoString ("; ").substring (0, 600) : juce::String()));
            log << "     (English cuts: " << lines.size() << ")\n";
        }
        closeModals();
        ui::postNotice ({}, 0); // (no hint-bar line left to the checks after: round190vt reads the bar)
        ui::clearPostedHint();
        return result;
#endif
    }
