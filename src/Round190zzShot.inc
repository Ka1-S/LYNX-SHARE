    // --round190zzshot <prefix> (round 190zz, items 1b / 1c): the LYNX side of the pair shots against FL 2026's captures in
    // /mnt/e/lynx-work/polish035_190zx/raw: a Synth channel window's Misc tab (the Arpeggiator's TIME knob, FL's order TIME
    // GATE Range Repeat), the TIME knob's menu with FL's Set submenu, and the Time signature change window (labels beside
    // the boxes). The Piano roll's grid shots come from --round190zxshot (Invert grid ticked = dark lines since 190zz).
    bool runRound190zzShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        auto ok = true;
        const auto save = [&prefix] (juce::Component& c, const juce::String& name) {
            savePng (shot::snapshot (c), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
        };
        {
            AudioEngine offline { false };
            offline.setSong (Song::makeDefault());
            offline.editSong ([] (Song& s) {
                if (s.channels.empty())
                    s.channels.emplace_back();
                s.channels[0].instrument = InstrumentKind::synth;
                s.channels[0].name = "Synth Bass";
                s.channels[0].mixerTrack = 0;
                s.channels[0].arp.direction = 1; // (Up: the arpeggiator on, as FL's capture)
            }, false);
            offline.dispatchPendingMessages();
            if (auto window = makeChannelWindowForShot (offline, 0, 0))
            {
                ok = showChannelWindowTab (*window, -1) && ok;
                offline.dispatchPendingMessages();
                save (*window, "misc");
            }
            else
                ok = false;
        }
        // the TIME knob's menu: Reset, Set (FL's 1/4 step .. 4 steps), then the control menu as every knob's
        {
            ui::ValueSpec spec;
            spec.name = "Synth Bass - " + tr ("Arpeggiator time: the length of each step");
            spec.maximum = 1446.0;
            spec.defaultValue = 1024.0;
            for (const auto& [name, beats] : std::initializer_list<std::pair<const char*, double>> {
                     { "1/4 step", 1.0 / 16.0 }, { "1/2 step", 1.0 / 8.0 }, { "1 step", 0.25 }, { "2 steps", 0.5 }, { "3 steps", 0.75 }, { "4 steps", 1.0 } })
                spec.presets.push_back ({ tr (name), (double) channelmisc::flTimeKnobValue (beats) });
            juce::Component holder;
            juce::PopupMenu menu;
            ui::addValueItems (menu, holder, nullptr, spec, 1024.0, [] (double) {});
            savePng (columnMenuImage (menu), prefix + "-arp-time-menu.png");
            juce::PopupMenu set;
            for (const auto& [name, value] : spec.presets)
                set.addItem (name, true, false, [] {});
            savePng (columnMenuImage (set), prefix + "-arp-time-set-submenu.png");
        }
        {
            auto window = PianoRollComponent::makeSignatureWindow (4, 4, nullptr);
            window->setVisible (true);
            save (*window, "timesig");
        }
        return ok;
    }
