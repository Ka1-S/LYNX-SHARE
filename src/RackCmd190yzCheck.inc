    // Round 190yz, sub-round rackcmd (0.1.35 B14 part 2): Live 12's mappable rack variation commands — the variations'
    // map-mode strip and its spots, the variations menu's learn items, a controller moved during a learn, a mapped
    // controller firing through the main window — and Live's chain / pad extract (what a chain row's or a pad's drag
    // carries, dropped as a new track). Included in the app class of Main.cpp; --rackcmd190yztest <report> [<shot prefix>]
    // (with --lang xx for the shots' language). Opens no menu or dialog on screen. Shots: <prefix>-<name>.png and @150.png.
    juce::String rackcmdShots;
    void rackcmdSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (rackcmdShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (rackcmdShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String rackcmd190yzCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        rackcmdShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto pump = [] (AudioEngine& e) {
            for (int k = 0; k < 4; ++k)
                e.dispatchPendingMessages();
        };
        // an Instrument Rack channel: two chains, macro 1 on chain 2's volume, three variations
        const auto rackSong = [] {
            auto song = Song::makeDefault();
            song.channels.resize (1);
            for (auto& p : song.patterns) // (the default song's demo notes play channels that are gone now)
                p.notes.clear();
            auto& ch = song.channels[0];
            ch.name = "Keys";
            ch.instrument = InstrumentKind::patcher;
            ch.patcher = rack::makeRack (RackDoc::Kind::instrument);
            PatchNode synth;
            synth.generator = true;
            synth.channel.instrument = InstrumentKind::synth;
            synth.channel.name = "Synth";
            rack::addDevice (ch.patcher, 0, synth);
            const auto lead = rack::addChain (ch.patcher, "Lead");
            rack::addDevice (ch.patcher, lead, synth);
            rack::map (ch.patcher, 0, RackMapping { RackMapping::Target::chainVolume, -1, lead, 0, 0.0f, 1.0f });
            for (const auto v : { 20.0f, 70.0f, 120.0f })
            {
                rack::setMacro (ch.patcher, 0, v);
                rack::storeVariation (ch.patcher);
            }
            rack::setMacro (ch.patcher, 0, 0.0f);
            auto* r = rack::rackOf (ch.patcher);
            r->showVariations = r->showChains = true;
            r->selectedVariation = 1;
            return song;
        };
        AutomationTarget channel0;
        channel0.kind = AutomationTargetKind::channelParam;
        channel0.index = 0;
        const auto menuItems = [] (const juce::PopupMenu& menu) {
            juce::StringArray items;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (! it.getItem().isSeparator)
                    items.add (it.getItem().text + (it.getItem().isEnabled ? "" : " (off)"));
            return items;
        };

        // ---- the variations' strip, the menu's learn, a learned controller (ledger A-InstrumentRack:6.0:e1d1f5)
        {
            AudioEngine offline (false);
            offline.setSong (rackSong());
            auto view = RackWindows::makeChannelView (offline, 0, true);
            view->setSize (900, 300);
            std::vector<mapmode::Spot> spots;
            view->mapSpots (spots);
            check ("no map mode: only New is a mappable element", spots.size() == 1 && spots[0].target.action == RemoteAction::rackVariationNew
                                                                       && spots[0].target.param == channel0, juce::String ((int) spots.size()));
            rackcmdSnap (*view, {}, "01-variations");
            view->setMapStripForSnapshot (true);
            spots.clear();
            view->mapSpots (spots);
            juce::StringArray actions;
            for (const auto& s : spots)
                actions.add (juce::String ((int) s.target.action));
            check ("a map mode: New, then Live's strip (launch, down, up, select, last)", actions.joinIntoString (",") == "27,22,24,23,25,26",
                   actions.joinIntoString (","));
            auto inside = true;
            for (const auto& s : spots)
                inside = inside && view->getLocalBounds().contains (s.area) && ! s.area.isEmpty();
            check ("... every spot inside the rack", inside);
            rackcmdSnap (*view, {}, "02-variations-map-strip");
            view->setMapStripForSnapshot (false);

            const auto menu = view->variationMenuForCheck (1);
            const juce::PopupMenu* sub = nullptr;
            juce::String subName;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().subMenu != nullptr && it.getItem().text == tr ("Link to controller"))
                    sub = it.getItem().subMenu.get(), subName = it.getItem().text;
            check ("the variations menu has Link to controller (Pattern layout)", sub != nullptr);
            if (sub != nullptr)
            {
                const auto items = menuItems (*sub);
                check ("... with Live's six commands and Remove link (off: nothing mapped)",
                       items.size() == 7 && items[0] == tr ("Variation Launch") && items[4] == tr ("Latest Variation Launch") && items[5] == tr ("New")
                           && items[6] == tr ("Remove link") + " (off)",
                       items.joinIntoString (" | "));
                if (rackcmdShots.isNotEmpty())
                    saveMenus (juce::StringArray { tr ("Variation"), subName }, std::vector<juce::PopupMenu> { menu, *sub }, rackcmdShots + "-03-variation-menu.png");
            }
            // learn: the next controller moved is the command's
            view->learnVariationCommandForCheck (RemoteAction::rackVariationLaunch);
            check ("a learn waits", view->isLearningForCheck());
            offline.injectControllerForTest (20, 0, 127);
            check ("... a controller moved ends it", ! view->isLearningForCheck());
            pump (offline);
            const auto& maps = offline.getSong().remoteMappings;
            check ("... and maps it to Variation Launch on this rack", maps.size() == 1 && maps[0].action == RemoteAction::rackVariationLaunch
                                                                         && maps[0].number == 20 && maps[0].channel == 0 && maps[0].target == channel0);
            const auto after = view->variationMenuForCheck (1);
            for (juce::PopupMenu::MenuItemIterator it (after); it.next();)
                if (it.getItem().subMenu != nullptr && it.getItem().text == tr ("Link to controller"))
                {
                    const auto items = menuItems (*it.getItem().subMenu);
                    check ("... the menu shows its controller", items.size() == 7 && items[0] == tr ("Variation Launch") + "  (1/20)" && items[6] == tr ("Remove link"),
                           items.joinIntoString (" | "));
                    if (rackcmdShots.isNotEmpty())
                        saveMenus (juce::StringArray { tr ("Link to controller") }, std::vector<juce::PopupMenu> { *it.getItem().subMenu },
                                   rackcmdShots + "-04-link-menu-mapped.png");
                }
            // the commands, run as the main window runs them
            RackWindows::runVariationCommand (offline, channel0, rack::VariationCommand::up, -1);
            pump (offline);
            check ("Variation Up: the highlight moves, nothing launches", rack::rackOf (offline.getSong().channels[0].patcher)->selectedVariation == 0
                                                                          && rack::rackOf (offline.getSong().channels[0].patcher)->macros[0].value == 0.0f);
            RackWindows::runVariationCommand (offline, channel0, rack::VariationCommand::launch, -1);
            pump (offline);
            check ("Variation Launch: the highlighted one plays", rack::rackOf (offline.getSong().channels[0].patcher)->macros[0].value == 20.0f);
            RackWindows::runVariationCommand (offline, channel0, rack::VariationCommand::select, 127);
            RackWindows::runVariationCommand (offline, channel0, rack::VariationCommand::latest, -1);
            pump (offline);
            check ("Select 127 then Latest: the last one stays highlighted, the recalled one relaunches",
                   rack::rackOf (offline.getSong().channels[0].patcher)->selectedVariation == 0 // (launched: the highlight follows it)
                       && rack::rackOf (offline.getSong().channels[0].patcher)->macros[0].value == 20.0f);
            RackWindows::runVariationCommand (offline, channel0, rack::VariationCommand::store, -1);
            pump (offline);
            check ("New: a fourth variation", rack::rackOf (offline.getSong().channels[0].patcher)->variations.size() == 4);
        }

        // where two project texts first differ ("" when equal)
        const auto firstDiff = [] (const juce::String& a, const juce::String& b) {
            int i = 0;
            while (i < a.length() && i < b.length() && a[i] == b[i])
                ++i;
            return a == b ? juce::String() : a.substring (std::max (0, i - 80), i + 80) + " <> " + b.substring (std::max (0, i - 80), i + 80);
        };
        // ---- the .lynx: unchanged without rack mappings; rack commands keep their rack through a save and a load
        {
            using namespace remotemap;
            auto plain = rackSong();
            assignKey (plain, Target::of (RemoteAction::play), 'P');
            const auto plainText = ProjectFile::toJson (plain, false);
            juce::String error;
            const auto plainBack = ProjectFile::fromJson (plainText, error);
            check ("a project without rack mappings reads back and writes the same text", plainBack.has_value() && ProjectFile::toJson (*plainBack, false) == plainText,
                   plainBack.has_value() ? firstDiff (plainText, ProjectFile::toJson (*plainBack, false)) : error);
            check ("... with no rack field written", ! plainText.contains ("latestVariation") && plainBack->remoteMappings.size() == 1
                                                         && plainBack->remoteMappings[0].target.kind == AutomationTargetKind::none);
            auto launched = plain;
            rack::launchVariation (launched.channels[0].patcher, 2);
            auto reference = plain;
            rack::rackOf (reference.channels[0].patcher)->selectedVariation = 2;
            rack::setMacro (reference.channels[0].patcher, 0, 120.0f);
            check ("a launch's session 'latest' writes nothing", ProjectFile::toJson (launched, false) == ProjectFile::toJson (reference, false));

            auto song = rackSong();
            song.mixer.resize (std::max<std::size_t> (song.mixer.size(), 3));
            const auto at = (int) song.mixer[2].effects.size();
            song.mixer[2].effects.push_back (rack::makeRackSlot (RackDoc::Kind::audioEffect));
            AutomationTarget slotRack;
            slotRack.kind = AutomationTargetKind::effectParam;
            slotRack.index = 2;
            slotRack.slot = at;
            auto all = true;
            for (const auto a : { RemoteAction::rackVariationLaunch, RemoteAction::rackVariationUp, RemoteAction::rackVariationDown,
                                  RemoteAction::rackVariationSelect, RemoteAction::rackVariationLatest, RemoteAction::rackVariationNew })
                all = all && assignMidi (song, Target::rackCommand (a, channel0), { 1, 30 + (int) a, 2 }) == Refusal::none;
            all = all && assignKey (song, Target::rackCommand (RemoteAction::rackVariationNew, slotRack), 'N') == Refusal::none;
            check ("seven rack command mappings made", all && song.remoteMappings.size() == 7);
            const auto text = ProjectFile::toJson (song, false);
            const auto back = ProjectFile::fromJson (text, error);
            check ("... read back equal and written the same", back.has_value() && back->remoteMappings == song.remoteMappings && ProjectFile::toJson (*back, false) == text,
                   back.has_value() ? firstDiff (text, ProjectFile::toJson (*back, false)) : error);
            check ("... the slot rack's key and the channel rack's port kept", back.has_value() && back->remoteMappings.size() == 7 && back->remoteMappings[6].target == slotRack
                                                                                   && back->remoteMappings[6].key == 'N' && back->remoteMappings[1].action == RemoteAction::rackVariationUp
                                                                                   && back->remoteMappings[1].port == 2);
            auto parsed = juce::JSON::parse (text);
            auto removed = 0;
            if (auto* list = parsed["remoteMappings"].getArray())
                for (auto& m : *list)
                    if ((int) m.getProperty ("action", -1) == (int) RemoteAction::rackVariationNew)
                        if (auto* o = m.getDynamicObject(); o != nullptr && o->hasProperty ("target"))
                        {
                            o->removeProperty ("target");
                            ++removed;
                        }
            const auto dropped = ProjectFile::fromJson (juce::JSON::toString (parsed), error);
            check ("a rack command without its rack is left out on load", removed == 2 && dropped.has_value() && dropped->remoteMappings.size() == 5);
        }

#if JUCE_LINUX || JUCE_WINDOWS
        // ---- end to end: a mapped controller through the engine and the main window (Pattern layout)
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1400, 820);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            auto song = rackSong();
            remotemap::assignMidi (song, remotemap::Target::rackCommand (RemoteAction::rackVariationSelect, channel0), { 0, 21, -1 });
            remotemap::assignMidi (song, remotemap::Target::rackCommand (RemoteAction::rackVariationLaunch, channel0), { 0, 22, -1 });
            offline.setSong (song);
            offline.injectControllerForTest (21, 0, 127);
            offline.injectControllerForTest (22, 0, 127);
            pump (offline);
            const auto* r = rack::rackOf (offline.getSong().channels[0].patcher);
            check ("a mapped encoder selects the last variation and a mapped button launches it", r != nullptr && r->selectedVariation == 2 && r->macros[0].value == 120.0f,
                   r != nullptr ? juce::String (r->selectedVariation) + " / " + juce::String (r->macros[0].value) : juce::String());
            check ("the Clip-launch map hook is set by the main window", mapmode::onEditMap != nullptr);
        }
#endif

        // ---- extract: a chain row / a pad's drag carries a new rack (ledger A-InstrumentRack:4.5:c9d4e6, B-AudioEffectRack:4.5:c30590,
        // B-LiveAudioEffectRack:3.0:42455c, A-DrumRack:4.5:a19567)
        {
            AudioEngine offline (false);
            auto song = rackSong();
            song.channels.resize (2);
            auto& drums = song.channels[1];
            drums.name = "Drums";
            drums.instrument = InstrumentKind::patcher;
            drums.patcher = rack::makeDrumRack();
            PatchNode synth;
            synth.generator = true;
            synth.channel.instrument = InstrumentKind::synth;
            synth.channel.name = "Synth";
            rack::addPad (drums.patcher, 36, "Kick", synth);
            rack::addPad (drums.patcher, 38, "Snare", synth);
            song.mixer.resize (std::max<std::size_t> (song.mixer.size(), 4));
            const auto fxSlot = (int) song.mixer[3].effects.size();
            song.mixer[3].effects.push_back (rack::makeRackSlot (RackDoc::Kind::audioEffect));
            offline.setSong (song);
            auto view = RackWindows::makeChannelView (offline, 0, true);
            view->setSize (900, 300);
            std::optional<ChannelDef> channel;
            std::optional<EffectSlot> slot;
            check ("an Instrument Rack chain carries a channel with a one-chain Instrument Rack",
                   view->extractForCheck (1, -1, channel, slot) && channel && ! slot && channel->name == "Lead" && rack::isRack (*channel)
                       && rack::rackOf (channel->patcher)->chains.size() == 1);
            if (channel)
            {
                const auto before = offline.getSong().channels.size();
                offline.editSong ([&] (Song& s) { plugindrop::instrumentOnSessionTrack (s, *channel, trackmodes::firstFreeTrack (s)); });
                check ("... dropped on the grid's drop area: a new channel (one undo step)", offline.getSong().channels.size() == before + 1 && offline.canUndo());
            }
            auto drumView = RackWindows::makeChannelView (offline, 1, true);
            drumView->setSize (900, 300);
            channel.reset();
            check ("a Drum Rack pad carries a Drum Rack with that pad", drumView->extractForCheck (-1, 36, channel, slot) && channel
                                                                          && rack::isDrumRack (*channel) && rack::rackOf (channel->patcher)->chains.size() == 1
                                                                          && rack::padChain (*rack::rackOf (channel->patcher), 36) == 0);
            check ("an empty pad carries nothing", ! drumView->extractForCheck (-1, 40, channel, slot));
            auto fxView = RackWindows::makeSlotView (offline, 3, fxSlot, true);
            fxView->setSize (900, 300);
            channel.reset();
            slot.reset();
            check ("an Audio Effect Rack chain carries a mixer slot", fxView->extractForCheck (0, -1, channel, slot) && slot && ! channel && rack::isRack (*slot));
        }
        return result;
    }
