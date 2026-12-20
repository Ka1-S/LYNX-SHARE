    // --shots191kb <folder> ["<a CLAP plugin file>"] [--shot-scale 1.5 --shot-suffix @150] (round 191k-B): the LYNX side of the
    // pair shots of 191h D3 and D4, off screen, with this run's own profile (LYNX_PROFILE_DIR):
    //   browser-fastscan.png: the Browser's Plugin database after a fast scan (FL captures io2035_191h/shots and scan/db): an
    //     unverified VST2 ("LYNX Test Fast2 191h.dll", a file nothing of which runs) under Generators › Installed AND
    //     Effects › Installed, and in each kind's Installed › New; the CLAP (described from its descriptors, as FL's "[verified
    //     from meta data]") in Effects › Installed and its New;
    //   projectfiles.png: File › Project files... with used, missing and unused files (ui/ProjectFilesWindow.h);
    //   settings-steppreview.png: Settings › LYNX extras at issue #536's switch (core/StepPreview.h).
    void runShots191kB (const juce::String& folderPath, const juce::String& clap)
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::File folder (folderPath);
        folder.createDirectory();
        juce::StringArray made;
        {
            lynx::AudioEngine offline (false);
            auto& host = offline.getPluginHost();
            // a fast scan's result as PluginHost::fastScan leaves it: the VST2 not verified, the CLAP described
            const auto plug = folder.getChildFile ("plug");
            plug.createDirectory();
            const auto vst2 = plug.getChildFile ("LYNX Test Fast2 191h.dll");
            if (! vst2.existsAsFile())
                vst2.replaceWithText ("not a plugin: listed by name only\n");
            juce::StringArray found { vst2.getFullPathName() };
            if (clap.isNotEmpty() && juce::File (clap).exists())
            {
                host.addPluginFile (juce::File (clap));
                found.add (juce::File (clap).getFullPathName());
            }
            const auto settings = lynx::PluginHost::settingsFolder();
            settings.createDirectory();
            settings.getChildFile ("plugins-unverified.txt").replaceWithText (vst2.getFullPathName() + "\n");
            found.sort (false);
            settings.getChildFile ("plugins-new.txt").replaceWithText (found.joinIntoString ("\n") + "\n");

            lynx::MainComponent ui (offline, false);
            ui.setSize (1280, 720);
            offline.dispatchPendingMessages();
            ui.waitForBrowserForSnapshot();
            ui.getBrowserForSnapshot().showPluginFoldersForSnapshot ({ lynx::tr ("Plugin database"), lynx::tr ("Plugin database") + "/" + lynx::tr ("Generators"),
                                                                      lynx::tr ("Generators") + "/" + lynx::tr ("Installed"), lynx::tr ("Installed") + "/" + lynx::tr ("New"),
                                                                      lynx::tr ("Plugin database") + "/" + lynx::tr ("Effects"),
                                                                      lynx::tr ("Effects") + "/" + lynx::tr ("Installed") });
            offline.dispatchPendingMessages();
            saveArea (ui, ui.getBrowserForSnapshot().getBoundsInParent(), folder.getChildFile ("browser-fastscan.png").getFullPathName());
            made.add ("browser-fastscan.png");
            saveSnapshot (ui, folder.getChildFile ("browser-fastscan-window.png").getFullPathName());
            made.add ("browser-fastscan-window.png");
            // the File menu around FL's place for "Delete unused files and save project" (after Save as template...)
            const auto fileMenu = ui.getMenuForSnapshot (0); // (an iterator over a temporary menu would read freed items)
            juce::StringArray items;
            for (juce::PopupMenu::MenuItemIterator it (fileMenu); it.next();)
                items.add (it.getItem().isSeparator ? juce::String ("---") : it.getItem().text);
            const auto at = items.indexOf (lynx::tr ("Project files..."));
            made.add ("File menu: " + (at < 0 ? juce::String ("NO Project files... item")
                                              : items.joinIntoString (" | ", juce::jmax (0, at - 3), juce::jmin (6, items.size() - juce::jmax (0, at - 3)))));
        }
        {
            lynx::ProjectFilesActions actions;
            actions.missingFiles = [] {};
            actions.purgeUnusedClips = [] {};
            actions.deleteUnusedAndSave = [] {};
            actions.collectAndSave = [] {};
            actions.openProjectFolder = [] {};
            auto panel = lynx::makeProjectFilesPanel (lynx::projectFilesSnapshotInfo(), actions, 1);
            saveSnapshot (*panel, folder.getChildFile ("projectfiles.png").getFullPathName());
            made.add ("projectfiles.png");
        }
        {
            // issue #536: Settings › LYNX extras, the Channel Rack area with "Play a step's sound when it is turned on"
            lynx::AudioEngine offline (false);
            auto panel = lynx::makeSettingsPanel (offline, lynx::SettingsPage::extras);
            panel->setSize (1000, 700);
            const auto pump = [&offline] {
                offline.dispatchPendingMessages();
#if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#endif
            };
            pump();
            std::function<juce::Component* (juce::Component&)> find = [&find] (juce::Component& c) -> juce::Component* {
                if (c.getComponentID() == "rack.stepPreview")
                    return &c;
                for (auto* child : c.getChildren())
                    if (auto* f = find (*child))
                        return f;
                return nullptr;
            };
            if (auto* toggle = find (*panel))
            {
                if (auto* viewport = toggle->findParentComponentOfClass<juce::Viewport>())
                    if (auto* content = viewport->getViewedComponent())
                        viewport->setViewPosition (0, juce::jmax (0, content->getLocalPoint (toggle, juce::Point<int>()).y - 160));
                pump();
                saveSnapshot (*panel, folder.getChildFile ("settings-steppreview.png").getFullPathName());
                made.add ("settings-steppreview.png");
            }
            else
                made.add ("settings-steppreview: rack.stepPreview not found");
        }
        lynx::shot::file (folder.getChildFile ("shots191kb.txt")).replaceWithText (made.joinIntoString ("\n") + "\n");
        setApplicationReturnValue (0);
        quit();
    }
