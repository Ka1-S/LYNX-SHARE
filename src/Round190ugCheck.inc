    // Round 190ug (the 0.1.34 Ableton Live study, /mnt/e/lynx-work/ableton034_190ug/PLAN-0.1.34-LIVE.md; docs/analise/
    // REA_rodada190ug.md): (1) a Live set's MIDI clip envelopes (Live's Session automation) become their patterns' event
    // lanes, and a grid MIDI clip's events on its own track's mixer go back out as the Session clip's clip envelopes;
    // (2) Live 12's Create Follow Action Chain in the Clip-launch layout's clip menu (several clips selected) and on
    // Ctrl+Shift+Enter, through the real clip grid, off screen. Included in the app class of Main.cpp;
    // --round190ugtest <report> [<shot prefix>] and --selftest "round190ug". `shots`: the clip menu with the new item,
    // <prefix>-clip-menu-chain.png (@150 with LYNX_SHOT_SCALE=1.5 LYNX_SHOT_SUFFIX=@150, as the other shot routes).
    juce::String round190ugCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto v = [] (const char* n, const std::string& value) { return std::string ("<") + n + " Value=\"" + value + "\" />"; };
        const auto fe = [] (double t, double value) {
            return "<FloatEvent Id=\"0\" Time=\"" + std::to_string (t) + "\" Value=\"" + std::to_string (value) + "\" />";
        };
        const auto db = [] (float position) {
            const auto g = faderGain (position);
            return g > 0.0f ? 20.0 * std::log10 ((double) g) : -200.0;
        };

        // ---- (1) a Session MIDI clip whose envelope moves its track's volume (0 dB → −12 dB at beat 2 → 0 dB at 4)
        {
            const auto env = "<ClipEnvelope Id=\"0\"><EnvelopeTarget>" + v ("PointeeId", "100") + "</EnvelopeTarget><Automation><Events>" + fe (0, 1.0) +
                             fe (2, 0.251189) + fe (4, 1.0) + "</Events></Automation></ClipEnvelope>";
            const auto clip = "<MidiClip Id=\"0\" Time=\"0\">" + v ("CurrentStart", "0") + v ("CurrentEnd", "4") + v ("Name", "Riff") + "<Loop>" +
                              v ("LoopStart", "0") + v ("LoopEnd", "4") + v ("StartRelative", "0") + v ("LoopOn", "true") + v ("OutMarker", "4") +
                              "</Loop><Envelopes><Envelopes>" + env + "</Envelopes></Envelopes><Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" +
                              "<MidiNoteEvent Time=\"0\" Duration=\"1\" Velocity=\"100\" OffVelocity=\"64\" IsEnabled=\"true\" /></Notes>" +
                              v ("MidiKey", "60") + "</KeyTrack></KeyTracks></Notes></MidiClip>";
            const std::string set = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">"
                                    "<LiveSet><Tracks><MidiTrack Id=\"10\"><Name>"
                                    + v ("EffectiveName", "Keys") + v ("UserName", "Keys") + "</Name>" + v ("TrackGroupId", "-1") +
                                    "<DeviceChain><Mixer><Volume><Manual Value=\"1\" /><AutomationTarget Id=\"100\" /></Volume><Pan><Manual Value=\"0\" />"
                                    "<AutomationTarget Id=\"101\" /></Pan><Speaker><Manual Value=\"true\" /></Speaker><Sends /></Mixer><AudioOutputRouting>"
                                    + v ("Target", "AudioOut/Main") + "</AudioOutputRouting><MainSequencer><ClipTimeable><ArrangerAutomation><Events />"
                                    "</ArrangerAutomation></ClipTimeable><ClipSlotList><ClipSlot Id=\"0\"><ClipSlot><Value>" + clip +
                                    "</Value></ClipSlot></ClipSlot></ClipSlotList></MainSequencer><DeviceChain><Devices /></DeviceChain></DeviceChain>"
                                    "<AutomationEnvelopes><Envelopes /></AutomationEnvelopes></MidiTrack></Tracks><MainTrack><DeviceChain><Mixer><Volume>"
                                    "<Manual Value=\"1\" /><AutomationTarget Id=\"900\" /></Volume><Tempo><Manual Value=\"120\" /><AutomationTarget Id=\"950\" />"
                                    "</Tempo></Mixer></DeviceChain></MainTrack><Scenes><Scene Id=\"0\">" + v ("Name", "One") + "</Scene></Scenes></LiveSet></Ableton>";
            AlsImportOptions o;
            o.common.projectFolder = "E:/sets";
            o.common.fileExists = [] (const std::string&) { return true; };
            FlpImportReport report;
            o.common.report = &report;
            o.sessionOnPlaylist = false;
            std::string error;
            const auto song = importAls (std::vector<std::uint8_t> (set.begin(), set.end()), o, &error);
            check ("import: the set opens", song.has_value(), juce::String (error));
            const PatternEvents* lane = nullptr;
            if (song)
                for (const auto& p : song->patterns)
                    if (p.name == "Riff")
                        for (const auto& l : p.events)
                            if (l.target.kind == AutomationTargetKind::mixerVolume)
                                lane = &l;
            check ("import: the clip envelope is the pattern's volume events", lane != nullptr);
            if (lane != nullptr)
            {
                check ("import: 0 dB at the clip's start", std::abs (db (lane->valueAt (0.0))) < 0.2, juce::String (db (lane->valueAt (0.0)), 2));
                check ("import: -12 dB at beat 2", std::abs (db (lane->valueAt (2.0 * ppq)) + 12.0) < 0.3, juce::String (db (lane->valueAt (2.0 * ppq)), 2));
            }
            int converted = 0;
            for (const auto& [text, n] : report.converted)
                if (text.find ("Clip envelopes of MIDI clips") != std::string::npos)
                    converted += n;
            check ("import: the report lists it as converted", converted == 1, juce::String (converted));
            if (song)
            {
                const auto out = exportAls (*song);
                check ("export: the Session clip carries a clip envelope", out.xml.find ("<ClipEnvelope") != std::string::npos);
                check ("export: its target is an id (no placeholder left)", out.xml.find ("@lynx-") == std::string::npos);
                const auto back = importAls (std::vector<std::uint8_t> (out.xml.begin(), out.xml.end()), o, &error);
                const PatternEvents* again = nullptr;
                if (back)
                    for (const auto& p : back->patterns)
                        if (p.name == "Riff")
                            for (const auto& l : p.events)
                                if (l.target.kind == AutomationTargetKind::mixerVolume)
                                    again = &l;
                check ("round trip: the volume events come back", again != nullptr && std::abs (db (again->valueAt (2.0 * ppq)) + 12.0) < 0.4);
            }
        }

        // ---- (2) Create Follow Action Chain through the real clip grid (Clip-launch layout)
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (shots);
        log << "the clip grid part skipped on this platform (the check pumps the message queue)\n";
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
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&").removeCharacters (juce::String::charToString (1)); };
        const auto find = [&plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (plain (it.getItem().text) == text)
                    return &it.getItem();
            return nullptr;
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.patterns.resize (1);
            song.patterns[0].name = "Riff";
            song.patterns[0].lengthTicks = 4 * ppq;
            Note n;
            n.channel = 0;
            song.patterns[0].notes = { n };
            auto& grid = launcher::ensureGrid (song);
            grid.scenes.resize (4);
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.length = 4 * ppq;
            for (int scene = 0; scene < 3; ++scene)
                launcher::setClip (song, 0, scene, c);
            engine.setSong (song);
            engine.dispatchPendingMessages();
            auto view = makeClipGrid (engine);
            view->setSize (1200, 600);
            settle (30);
            const auto followOf = [&engine] (int scene) {
                auto copy = *engine.getSong().clipGrid;
                const auto* slot = launcher::settingsAt (copy, 0, scene);
                return slot != nullptr ? slot->follow : ClipFollow {};
            };
            // one clip selected: no chain item (Live shows it with several clips selected)
            clipGridSelectRangeForSnapshot (*view, 0, 1, 0, 1);
            check ("one clip selected: no Create Follow Action Chain", find (clipGridSlotMenu (*view, 0, 1), "Create Follow Action Chain") == nullptr);
            clipGridSelectRangeForSnapshot (*view, 0, 0, 0, 2);
            const auto menu = clipGridSlotMenu (*view, 0, 1);
            const auto* item = find (menu, "Create Follow Action Chain");
            check ("three clips selected: the menu offers Create Follow Action Chain", item != nullptr && item->isEnabled);
            if (item != nullptr)
                check ("its key is Live's Ctrl+Shift+Enter", item->text.contains ("Ctrl+Shift+Enter"), item->text);
            if (shots.isNotEmpty())
                saveMenus (juce::StringArray { "clip-menu-chain" }, std::vector<juce::PopupMenu> { menu }, shots + "-clip-menu-chain.png");
            if (item != nullptr && item->action != nullptr)
            {
                item->action();
                settle (30);
            }
            check ("the chain: Next 100 % on the first two clips", followOf (0).enabled && followOf (0).a == FollowKind::next && followOf (0).chanceA == 100
                                                                      && followOf (1).a == FollowKind::next && followOf (1).linked);
            check ("the chain: the last clip jumps to the first", followOf (2).a == FollowKind::jump && followOf (2).jumpA == 0);
            check ("the chain is one undo step", engine.canUndo());
            // the key: Ctrl+Shift+Enter on a selection of several clips
            engine.editSong ([] (Song& s) {
                for (auto& slot : s.clipGrid->slots)
                    slot.follow = {};
            });
            clipGridSelectRangeForSnapshot (*view, 0, 0, 0, 2);
            const auto taken = clipGridKeyForSnapshot (*view, juce::KeyPress (juce::KeyPress::returnKey, juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::shiftModifier, 0));
            settle (30);
            check ("Ctrl+Shift+Enter makes the chain", taken && followOf (2).a == FollowKind::jump && followOf (0).a == FollowKind::next);
            // in FL's Pattern layout the key is not taken and the menu row shows no key
            check ("Pattern layout: the item's key is not shown", juce::String (sessionkeys::menuKey (sessionkeys::Command::gridFollowChain, layoutstyle::Style::pattern)).isEmpty());
            // the owner's decision (12-03): the chain is in the Pattern layout's grid menu too, menu only
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            engine.editSong ([] (Song& s) {
                for (auto& slot : s.clipGrid->slots)
                    slot.follow = {};
            });
            clipGridSelectRangeForSnapshot (*view, 0, 0, 0, 2);
            const auto patternMenu = clipGridSlotMenu (*view, 0, 1);
            const auto* chainItem = find (patternMenu, "Create Follow Action Chain");
            check ("Pattern layout: the grid menu offers Create Follow Action Chain, without a key", chainItem != nullptr && ! chainItem->text.contains ("\t"));
            if (shots.isNotEmpty())
                saveMenus (juce::StringArray { "clip-menu-chain-pattern" }, std::vector<juce::PopupMenu> { patternMenu }, shots + "-clip-menu-chain-pattern.png");
            if (chainItem != nullptr && chainItem->action != nullptr)
            {
                chainItem->action();
                settle (30);
            }
            check ("Pattern layout: the chain is made", followOf (2).a == FollowKind::jump && followOf (0).a == FollowKind::next);
        }
        // the owner's decision (12-03): audio dropped in the Clip-launch layout follows the tempo (Live's Auto-Warp), a LYNX
        // extra on there and off in the Pattern layout
        check ("auto-warp on drop: on in Clip-launch, off in the Pattern and Simple layouts",
               clipwarp::dropAutoWarps (layoutstyle::Style::clipLaunch) && ! clipwarp::dropAutoWarps (layoutstyle::Style::pattern)
                   && ! clipwarp::dropAutoWarps (layoutstyle::Style::simple));
        check ("auto-warp on drop: both switches are LYNX extras", workflowextras::extraOn ("audio.autoWarpDropClipLaunch").value_or (false)
                                                                     && ! workflowextras::extraOn ("audio.autoWarpDrop").value_or (true));
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
