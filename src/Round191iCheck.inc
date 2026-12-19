    // Round 191i (0.1.35 leftover UI and views rows): FL's Picker panel › Sort › Audio / Automations (C-patterns 6d1565), the
    // video lanes' header and lane menus named and run (C-videoTracks 2da502), Settings' words without FL's name outside the
    // Pattern layout (C-settings 6fa113). Included in the app class of Main.cpp; --round191itest <report> [<shot prefix>] and
    // --selftest "round191i". Opens no menu on screen and leaves no modal behind (CI runs it without LYNX_TEST_MODE). Shots
    // (with a prefix): <prefix>-<name>.png and @150.png.
    juce::String round191iShots;
    void round191iSnapMenu (const juce::PopupMenu& menu, const juce::String& name)
    {
        if (round191iShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            lynx::shot::scaleOverride() = scale;
            const auto im = columnMenuImage (menu);
            lynx::shot::scaleOverride() = 0.0f;
            const juce::File file (round191iShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (im.isValid())
                if (auto out = file.createOutputStream())
                    png.writeImageToStream (im, *out);
        }
    }

    juce::String round191iCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        round191iShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        // a menu's item by its text (recursively), without its key column and accelerator mark
        const auto plain = [] (const juce::String& text) {
            auto t = text.upToFirstOccurrenceOf ("\t", false, false);
            const juce::String mark = juce::String::charToString ((juce::juce_wchar) 1);
            if (const auto at = t.indexOf (" (" + mark); at >= 0)
                t = t.substring (0, at);
            return t.removeCharacters (mark);
        };
        const auto find = [plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (plain (it.getItem().text) == text)
                    return &it.getItem();
            return nullptr;
        };
        // the item `text` of the submenu `sub` (one level), so equal names in two submenus stay apart
        const auto findIn = [find, plain] (const juce::PopupMenu& menu, const juce::String& sub, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (plain (it.getItem().text) == sub && it.getItem().subMenu != nullptr)
                    if (const auto* item = find (*it.getItem().subMenu, text))
                        return item;
            return nullptr;
        };
        const auto runItem = [] (const juce::PopupMenu::Item* item) {
            if (item == nullptr || ! item->isEnabled || ! item->action)
                return false;
            item->action();
            return true;
        };

        // ---- C-patterns 6d1565: FL's Picker panel › Sort › Audio (By name / By color / By mixer track number) and
        // › Automations (By name / By color) (FL 2026 main form DFM; REA in core/RackOps.h)
        {
            AudioEngine engine { false };
            auto song = Song::makeDefault();
            const auto first = (int) song.channels.size();
            for (const auto* name : { "Vox take", "Bass take" })
            {
                ChannelDef audio;
                audio.name = name;
                audio.instrument = InstrumentKind::audioClip;
                song.channels.push_back (audio);
            }
            for (const auto* name : { "Filter cutoff", "Amp volume" })
            {
                Automation a;
                a.name = name;
                a.points.push_back ({ 0, 0.5f });
                song.automations.push_back (a);
            }
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            PatternPicker picker (engine, playlist);
            picker.setSize (150, 500);
            auto menu = picker.pickerMenu();
            const auto sortItem = [&] (const juce::String& sub, const juce::String& text) -> const juce::PopupMenu::Item* {
                for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                    if (plain (it.getItem().text) == tr ("Sort") && it.getItem().subMenu != nullptr)
                        return findIn (*it.getItem().subMenu, sub, text);
                return nullptr;
            };
            juce::StringArray missing;
            for (const auto& [sub, text] : { std::pair { tr ("Patterns"), tr ("By name") }, std::pair { tr ("Patterns"), tr ("By color") },
                                              std::pair { tr ("Audio"), tr ("By name") }, std::pair { tr ("Audio"), tr ("By color") },
                                              std::pair { tr ("Audio"), tr ("By mixer track number") },
                                              std::pair { tr ("Automations"), tr ("By name") }, std::pair { tr ("Automations"), tr ("By color") } })
                if (sortItem (sub, text) == nullptr)
                    missing.add (sub + " › " + text);
            check ("6d1565 Sort › Patterns / Audio (By name, By color, By mixer track number) / Automations (By name, By color), as FL's DFM",
                   missing.isEmpty(), missing.joinIntoString (" | "));
            round191iSnapMenu (menu, "picker-menu");
            if (const auto* sort = find (menu, tr ("Sort")); sort != nullptr && sort->subMenu != nullptr)
            {
                round191iSnapMenu (*sort->subMenu, "picker-sort");
                for (juce::PopupMenu::MenuItemIterator it (*sort->subMenu, false); it.next();)
                    if (it.getItem().subMenu != nullptr && plain (it.getItem().text) == tr ("Audio"))
                        round191iSnapMenu (*it.getItem().subMenu, "picker-sort-audio");
            }
            check ("6d1565 Sort › Audio › By name puts the audio clip channels in name order in their rows",
                   runItem (sortItem (tr ("Audio"), tr ("By name"))) && engine.getSong().channels[(std::size_t) first].name == "Bass take"
                       && engine.getSong().channels[(std::size_t) first + 1].name == "Vox take");
            menu = picker.pickerMenu();
            check ("6d1565 Sort › Automations › By name sorts the Picker's automation list",
                   runItem (sortItem (tr ("Automations"), tr ("By name"))) && engine.getSong().automations.size() >= 2
                       && engine.getSong().automations[engine.getSong().automations.size() - 2].name < engine.getSong().automations.back().name);
            check ("6d1565 each sort is one undo step", engine.canUndo());
        }

        // ---- C-videoTracks 2da502: the video lanes' header and lane menus named and run
        {
            AudioEngine engine { false };
            auto song = Song::makeDefault();
            song.videoTracks.push_back ({});
            VideoClip clip;
            clip.path = "/no/such/folder/scene.mp4";
            clip.start = 0.0;
            clip.length = 4.0;
            clip.duration = 4.0;
            clip.uid = 9191;
            song.videoTracks[0].clips.push_back (clip);
            engine.setSong (song);
            PlaylistComponent playlist (engine);
            playlist.setSize (1200, 600);
            auto* lanes = playlist.getVideoLanesForSnapshot();
            check ("2da502 the Playlist has its video lanes", lanes != nullptr);
            if (lanes != nullptr)
            {
                auto header = lanes->headerMenuForCheck (0);
                juce::StringArray missing;
                for (const auto& r : { tr ("Rename and color..."), tr ("Mute"), tr ("Open the video window"), tr ("Size"), tr ("Add a video track"),
                                       tr ("Delete this video track") })
                    if (find (header, r) == nullptr)
                        missing.add (r);
                check ("2da502 the header menu: Rename and color..., Mute, Open the video window, Size, Add a video track, Delete this video track",
                       missing.isEmpty(), missing.joinIntoString (" | "));
                runItem (find (header, tr ("Mute")));
                check ("2da502 Mute switches the track", engine.getSong().videoTracks[0].muted);
                runItem (find (lanes->headerMenuForCheck (0), tr ("Mute")));
                check ("2da502 Mute again unmutes", ! engine.getSong().videoTracks[0].muted);
                runItem (find (lanes->headerMenuForCheck (0), "90 px"));
                check ("2da502 Size › 90 px sets the lane's height", engine.getSong().videoTracks[0].height == 90);
                runItem (find (lanes->headerMenuForCheck (0), tr ("Add a video track")));
                check ("2da502 Add a video track adds one", engine.getSong().videoTracks.size() == 2);
                runItem (find (lanes->headerMenuForCheck (1), tr ("Delete this video track")));
                check ("2da502 Delete this video track takes it away", engine.getSong().videoTracks.size() == 1);
                check ("2da502 a track that is not there has no header menu", lanes->headerMenuForCheck (5).getNumItems() == 0);

                auto lane = lanes->laneMenuForCheck (0, -1, 400);
                missing.clear();
                for (const auto& r : { tr ("Import video file..."), tr ("Add a video track"), tr ("Open the video window"), tr ("Frame rate"),
                                       tr ("Start timecode..."), tr ("Timecode ruler"), tr ("Burn-in timecode") })
                    if (find (lane, r) == nullptr)
                        missing.add (r);
                check ("2da502 the lane menu: Import video file..., Add a video track, Open the video window, Frame rate, Start timecode..., Timecode ruler, Burn-in timecode",
                       missing.isEmpty(), missing.joinIntoString (" | "));
                const auto ruler = engine.getSong().video.showTimecodeRuler, burn = engine.getSong().video.burnIn;
                runItem (find (lane, tr ("Timecode ruler")));
                check ("2da502 Timecode ruler switches", engine.getSong().video.showTimecodeRuler != ruler);
                runItem (find (lanes->laneMenuForCheck (0, -1, 400), tr ("Burn-in timecode")));
                check ("2da502 Burn-in timecode switches", engine.getSong().video.burnIn != burn);
                const auto clipMenu = lanes->laneMenuForCheck (0, 0, 400);
                missing.clear();
                for (const auto& r : { tr ("Split at the play position"), tr ("Move the clip's start to the play position"), tr ("Clip start timecode..."),
                                       tr ("Extract the sound to an audio clip"), tr ("Delete") })
                    if (find (clipMenu, r) == nullptr)
                        missing.add (r);
                check ("2da502 a clip's menu: Split at the play position, Move the clip's start..., Clip start timecode..., Extract the sound..., Delete",
                       missing.isEmpty(), missing.joinIntoString (" | "));
                runItem (find (clipMenu, tr ("Delete")));
                check ("2da502 Delete takes the clip away", engine.getSong().videoTracks[0].clips.empty());
                round191iSnapMenu (lanes->laneMenuForCheck (0, -1, 400), "video-lane-menu");
            }
        }

        // ---- C-settings 6fa113: the Settings words name FL Studio only in the Pattern layout
        {
            const auto before = layoutstyle::current();
            const char* withFl = "Off: the pieces join seamlessly, as in FL Studio. Also in Settings › LYNX extras";
            const char* without = "Off: the pieces join seamlessly. Also in Settings › LYNX extras";
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            const auto inPattern = layoutwords::fl (withFl, without);
            layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
            const auto inClipLaunch = layoutwords::fl (withFl, without);
            layoutstyle::setCurrent (layoutstyle::Style::simple);
            const auto inSimple = layoutwords::fl (TR_NOOP ("BPM counts quarter notes, as in FL Studio: {0} = {1}"), TR_NOOP ("BPM counts quarter notes: {0} = {1}"),
                                                   { "1/4", "120" });
            layoutstyle::setCurrent (before);
            check ("6fa113 FL's name in the Pattern layout only (Clip-launch / Simple say the same without it)",
                   inPattern == tr (withFl) && inClipLaunch == tr (without) && ! inSimple.contains ("FL") && inSimple.contains ("120"),
                   inClipLaunch + " / " + inSimple);
        }
        return result;
    }
