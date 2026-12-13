    // Round 190yo (0.1.35, audit batch B14: per-plugin leftovers): FL 2026's FPC takes several samples dropped on a pad
    // (REA rea-fpc/NOTES.md), Live's Drum Rack Ctrl-drag copies a pad, Live's chain menu (Cut / Copy, then Paste) and
    // zone menu (Delete / Distribute Ranges Equally), and the FL import's FLEX channels say they are stand-ins (tag +
    // hint). Included in the app class of Main.cpp; --round190yotest <report> [<shot prefix>] and --selftest "round190yo".
    // Opens no menu or dialog on screen (menus are built and their items run). Shots (with a prefix): <prefix>-<name>.png
    // and @150.png.
    juce::String yoShots;
    void yoSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (yoShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (yoShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }
    void yoSnapMenu (const juce::String& title, const juce::PopupMenu& menu, const juce::String& name)
    {
        if (yoShots.isEmpty())
            return;
        saveMenus (juce::StringArray { title }, std::vector<juce::PopupMenu> { menu }, yoShots + "-" + name + ".png");
    }

    juce::String round190yoCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        yoShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto menuItems = [] (const juce::PopupMenu& menu) {
            juce::StringArray items;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (! it.getItem().isSeparator)
                    items.add (it.getItem().text + (it.getItem().isEnabled ? "" : " (off)"));
            return items;
        };
        const auto run = [] (const juce::PopupMenu& menu, const juce::String& text) {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().text == text && it.getItem().action)
                    return it.getItem().action(), true;
            return false;
        };

        // ---- FPC: three samples dropped on a pad fill its free layer, then two new layers (ledger A-FPC:9.0:521ed3)
        {
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190yo-fpc-" + juce::String (juce::Time::currentTimeMillis()));
            dir.createDirectory();
            juce::StringArray files;
            for (const auto* name : { "Kick soft", "Kick mid", "Kick hard" })
            {
                const auto f = dir.getChildFile (juce::String (name) + ".wav");
                juce::AudioBuffer<float> b (1, 4410);
                for (int i = 0; i < b.getNumSamples(); ++i)
                    b.setSample (0, i, 0.5f * std::sin ((float) i * 0.05f) * (1.0f - (float) i / 4410.0f));
                juce::WavAudioFormat wav;
                if (auto stream = f.createOutputStream())
                    if (auto writer = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (stream.release(), 44100.0, 1, 16, {}, 0)))
                        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                files.add (f.getFullPathName());
            }
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.channels.resize (1);
            if (auto def = natives::makeChannel (InstrumentKind::fpc, natives::FlAccess {}))
                song.channels[0] = *def;
            offline.setSong (song);
            auto editor = makeFpcEditor (offline, [] (Song& s) -> ChannelDef* { return s.channels.empty() ? nullptr : &s.channels[0]; }, 0);
            editor->setSize (988, 459);
            auto* target = dynamic_cast<juce::FileDragAndDropTarget*> (editor.get());
            juce::Component* grid = nullptr;
            for (auto* c : editor->getChildren())
                if (c->getName() == "fpc pads")
                    grid = c;
            check ("the FPC editor takes files and has its pad grid", target != nullptr && grid != nullptr);
            if (target != nullptr && grid != nullptr)
            {
                check ("several samples are taken (FL 2026)", target->isInterestedInFileDrag (files));
                // (inside the bottom-left pad, Pad 1: the grid's centre is the gap between four pads)
                const auto at = grid->getBounds().getRelativePoint (0.12f, 0.88f);
                target->filesDropped (files, at.x, at.y);
                for (int k = 0; k < 4; ++k)
                    offline.dispatchPendingMessages();
                const auto& ch = offline.getSong().channels[0];
                const auto kit = fpc::read (ch.pluginState);
                const fpc::Pad* dropped = nullptr;
                if (kit)
                    for (const auto& p : kit->pads)
                        if (fpc::toUtf8 (p.name) == "Kick soft")
                            dropped = &p;
                check ("the pad holds the three samples in order, named after the first", dropped != nullptr && dropped->layers.size() == 3
                           && juce::File (utf8text::toJuce (fpc::toUtf8 (dropped->layers[2].path))).getFileName() == "Kick hard.wav",
                       dropped != nullptr ? juce::String ((int) dropped->layers.size()) + " layers" : juce::String ("no pad named Kick soft"));
                check ("... and the channel plays three samples", ch.zones.size() == 3, juce::String ((int) ch.zones.size()));
                editor->repaint();
                yoSnap (*editor, {}, "01-fpc-three-layers");
                // a file that is not a sample first: FL refuses the whole drop
                check ("a drop led by a non-sample is refused", ! target->isInterestedInFileDrag (juce::StringArray { dir.getChildFile ("notes.txt").getFullPathName(), files[0] }));
            }
            editor.reset();
            dir.deleteRecursively();
        }

        // ---- Live's Drum Rack: Ctrl-drag copies a pad (ledger A-DrumRack:9.0:7f8642); chain Cut / Copy / Paste
        // (A-InstrumentRack:4.5:c9d4e6, B-AudioEffectRack:4.5:c30590); the zone menu (A-InstrumentRack:6.0:150810)
        {
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.channels.resize (1);
            auto& ch = song.channels[0];
            ch.name = "Drum Rack";
            ch.instrument = InstrumentKind::patcher;
            ch.patcher = rack::makeDrumRack();
            PatchNode synth;
            synth.generator = true;
            synth.channel.instrument = InstrumentKind::synth;
            synth.channel.name = "Synth";
            rack::addPad (ch.patcher, 36, "Kick", synth);
            rack::addPad (ch.patcher, 38, "Snare", synth);
            rack::rackOf (ch.patcher)->showChains = true;
            offline.setSong (song);
            auto view = RackWindows::makeChannelView (offline, 0, true);
            view->setSize (900, 300);
            view->padCopyForCheck (36, 38);
            for (int k = 0; k < 4; ++k)
                offline.dispatchPendingMessages();
            const auto* r = rack::rackOf (offline.getSong().channels[0].patcher);
            const auto c38 = r != nullptr ? rack::padChain (*r, 38) : -1;
            check ("Ctrl-drag: the Kick pad copied onto D1 (the Snare is gone)", c38 >= 0 && r->chains[(std::size_t) c38].name == "Kick" && r->chains.size() == 2);
            view->repaint();
            const auto chainMenu = view->chainMenuForCheck (0);
            const auto items = menuItems (chainMenu);
            check ("the chain menu: Cut, Copy, Paste (greyed with nothing copied)", items.contains ("Cut") && items.contains ("Copy") && items.contains ("Paste (off)"),
                   items.joinIntoString (" | "));
            yoSnapMenu (tr ("Chain"), chainMenu, "02-chain-menu");
            check ("Copy runs", run (chainMenu, "Copy"));
            view->repaint();
            const auto afterCopy = view->chainMenuForCheck (0);
            check ("... then Paste is on", menuItems (afterCopy).contains ("Paste"));
            yoSnapMenu (tr ("Chain"), afterCopy, "03-chain-menu-paste");
            run (afterCopy, "Paste");
            for (int k = 0; k < 4; ++k)
                offline.dispatchPendingMessages();
            check ("Paste: a third chain, the copy on the pad's note", rack::rackOf (offline.getSong().channels[0].patcher)->chains.size() == 3);

            // the zone menu (an Instrument Rack's Key zones)
            auto inst = Song::makeDefault();
            inst.channels.resize (1);
            auto& ic = inst.channels[0];
            ic.name = "Instrument Rack";
            ic.instrument = InstrumentKind::patcher;
            ic.patcher = rack::makeRack (RackDoc::Kind::instrument);
            rack::addChain (ic.patcher);
            rack::addChain (ic.patcher);
            auto* ir = rack::rackOf (ic.patcher);
            ir->showChains = true;
            ir->zoneEditor = 0;
            offline.setSong (inst);
            auto instView = RackWindows::makeChannelView (offline, 0, true);
            instView->setSize (900, 300);
            const auto zoneMenu = instView->zoneMenuForCheck (1);
            const auto zoneItems = menuItems (zoneMenu);
            check ("the zone menu: Delete, Distribute Ranges Equally (Live's)", zoneItems == juce::StringArray { "Delete", "Distribute Ranges Equally" }, zoneItems.joinIntoString (" | "));
            yoSnapMenu (tr ("Zones"), zoneMenu, "04-zone-menu");
            run (zoneMenu, "Distribute Ranges Equally");
            for (int k = 0; k < 4; ++k)
                offline.dispatchPendingMessages();
            const auto* after = rack::rackOf (offline.getSong().channels[0].patcher);
            check ("Distribute: three Key zones side by side over 0...127", after != nullptr && after->chains.size() == 3
                       && after->chains[0].key == (RackZone { 0, 41, 0, 41 }) && after->chains[1].key == (RackZone { 42, 84, 42, 84 })
                       && after->chains[2].key == (RackZone { 85, 127, 85, 127 }));
        }

        // ---- FLEX stand-ins: the tag and the hint in the Channel rack (ledger A-FLFLEX:9.0:6f4c39)
#if JUCE_LINUX || JUCE_WINDOWS
        {
            AudioEngine offline (false);
            MainComponent ui (offline, false);
            ui.setSize (1400, 820);
            ui.setVisible (true);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            auto song = makeNewProject();
            song.channels.resize (2);
            song.channels[1] = ChannelDef {};
            song.channels[1].name = "FLEX Piano";
            song.channels[1].instrument = InstrumentKind::synth;
            song.channels[1].flOrigin.plugin = "FLEX";
            offline.setSong (song);
            ui.selectTabForSnapshot (0);
            for (int round = 0; round < 40; ++round)
            {
                for (int k = 0; k < 4; ++k)
                    offline.dispatchPendingMessages();
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
            auto& rackView = ui.getRackForSnapshot();
            const auto hint = rackView.getChannelHintForSnapshot (1).text;
            check ("a FLEX channel's hint says it is a stand-in", hint.contains ("FLEX") && hint.contains (tr ("FLEX stand-in: FLEX's sound packs are not opened in LYNX SHARE, a LYNX synth preset chosen by the FLEX preset's name plays (the FLEX settings go back with an export to FL Studio)")), hint);
            check ("a plain synth channel says nothing of it", ! rackView.getChannelHintForSnapshot (0).text.contains ("FLEX"));
            rackView.repaint();
            const auto top = rackView.rowTopForSnapshot (0);
            yoSnap (rackView, juce::Rectangle<int> (0, juce::jmax (0, top - 4), juce::jmin (rackView.getWidth(), 760), 2 * 44 + 12), "05-flex-tag");
        }
#endif
        return result;
    }
