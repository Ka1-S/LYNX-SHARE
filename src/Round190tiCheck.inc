    // Round 190ti (QUEUE 0.1.33 items 88, 87, 43): Slicex's pitch automation paths as FL 2026's (live check 11-30), the
    // Playlist's Time markers › Add key marker, the Settings FL folder status. Through the real components, off screen.
    // Included in the app class of Main.cpp; --round190titest <report> [<shot prefix>] and --selftest "round190ti".
    juce::String round190tiCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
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
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (50);
        };
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&").removeCharacters (juce::String::charToString (1)); };
        const auto rows = [&plain] (const juce::PopupMenu& menu) {
            juce::StringArray out;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                const auto& item = it.getItem();
                out.add (item.isSeparator ? juce::String ("-") : item.isSectionHeader ? "#" + plain (item.text) : plain (item.text));
            }
            return out;
        };
        const auto find = [&plain] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (plain (it.getItem().text) == text)
                    return &it.getItem();
            return nullptr;
        };
        const auto shootMenu = [&shots] (const juce::String& name, const juce::PopupMenu& menu) {
            if (shots.isNotEmpty())
                saveMenus (juce::StringArray { name }, std::vector<juce::PopupMenu> { menu }, shots + "-" + name + ".png");
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);

        AudioEngine offline (false);
        int slx = -1;
        {
            auto song = Song::makeDefault();
            ChannelDef c;
            c.instrument = InstrumentKind::slicex;
            c.name = "Breaker";
            c.pluginState = slicex::write (slicex::fresh());
            song.channels.push_back (c);
            slx = (int) song.channels.size() - 1;
            offline.setSong (std::move (song));
        }
        offline.setSelectedChannel (slx);
        MainComponent mainUi (offline, false);
        mainUi.setSize (1600, 900);
        closeModals();

        // ---- item 87: FL's Playlist › Time markers › Add key marker ▸ (after Add time signature change..., before Place loop)
        {
            auto& pl = mainUi.getPlaylistForSnapshot();
            pl.setBounds (0, 0, 1400, 700);
            settle (30);
            const auto ruler = pl.rulerMenu (300);
            const auto* sub = find (ruler, tr ("Time markers"));
            check ("PL Time markers submenu", sub != nullptr && sub->subMenu != nullptr);
            if (sub != nullptr && sub->subMenu != nullptr)
            {
                const auto& tm = *sub->subMenu;
                shootMenu ("playlist-time-markers", tm);
                const auto list = rows (tm);
                log << "     Time markers: " << list.joinIntoString (" | ") << "\n";
                const juce::StringArray fl { tr ("Add one..."), tr ("Add auto"), tr ("Add two..."), tr ("Add one every"), tr ("Add jump to next bar"),
                                             tr ("Add time signature change..."), tr ("Add key marker"), tr ("Place loop"), tr ("Delete"),
                                             tr ("Change to marker loop") };
                juce::StringArray firstTen;
                for (int k = 0; k < fl.size() && k < list.size(); ++k)
                    firstTen.add (list[k]);
                check ("PL Time markers: FL 2026's ten items in FL's order (live check 11-30)", firstTen == fl, firstTen.joinIntoString (" | "));
                check ("PL Time markers: LYNX's Add tempo change... after FL's items", list.indexOf (tr ("Add tempo change...") + " (LYNX)") > list.indexOf (tr ("Change to marker loop")));
                const juce::String dorianName ("Other Dorian"); // (FL's scale name, translated by the scale list's own tr)
                const auto* key = find (tm, tr ("Add key marker"));
                check ("PL Add key marker is a submenu", key != nullptr && key->subMenu != nullptr && key->isEnabled);
                if (key != nullptr && key->subMenu != nullptr)
                {
                    const auto keyRows = rows (*key->subMenu);
                    shootMenu ("playlist-add-key-marker", *key->subMenu);
                    check ("PL Add key marker: Root note and Scale columns, as the Piano roll's", keyRows.contains ("#" + tr ("Root note")) && keyRows.contains ("#" + tr ("Scale"))
                                                                                                    && keyRows.contains (tr (dorianName)));
                    // pick FL's "Other Dorian": a key marker at the song position (0), named after its key
                    const juce::PopupMenu::Item* dorian = nullptr;
                    for (juce::PopupMenu::MenuItemIterator it (*key->subMenu); it.next();)
                        if (plain (it.getItem().text) == tr (dorianName))
                            dorian = &it.getItem();
                    if (dorian != nullptr && dorian->action != nullptr)
                        dorian->action();
                    settle (30);
                    const auto& markers = offline.getSong().markers();
                    const auto at = std::find_if (markers.begin(), markers.end(), [] (const Marker& m) { return m.action == Marker::keyScale; });
                    check ("PL Add key marker adds FL's key marker", at != markers.end() && at->tick == 0 && at->name == "C Other Dorian",
                           at != markers.end() ? juce::String (at->name) + " @" + juce::String (at->tick) : juce::String ("none"));
                    // the marker's own menu: FL's 9 actions, none ticked for a key marker
                    if (at != markers.end())
                    {
                        const auto m = pl.markerMenuForSnapshot ((int) (at - markers.begin()));
                        shootMenu ("playlist-key-marker-menu", m);
                    }
                    // the ruler with the key marker (FL: a note before its key, "♪ C Other Dorian")
                    if (shots.isNotEmpty())
                    {
                        pl.repaint();
                        settle (60);
                        const auto picture = pl.createComponentSnapshot ({ 0, 0, juce::jmin (900, pl.getWidth()), 120 }, true, 1.0f);
                        juce::File (shots + "-playlist-key-marker-ruler.png").deleteFile();
                        juce::FileOutputStream stream (juce::File (shots + "-playlist-key-marker-ruler.png"));
                        juce::PNGImageFormat().writeImageToStream (picture, stream);
                    }
                    // the project file keeps the Playlist key marker's key (round 190nu's "markerKeys", beside the song's markers)
                    juce::String error;
                    const auto back = ProjectFile::fromJson (ProjectFile::toJson (offline.getSong()), error);
                    const auto again = back ? keyregions::stateAt (back->markers(), 0) : keyregions::State {};
                    check ("PL key marker: its key survives saving", back.has_value() && again.kind == keyregions::State::key && again.value.root == 0
                                                                       && again.value.flScale == keyregions::flScaleNamed ("Other Dorian"));
                }
            }
        }

        // ---- item 88: Slicex's paths to pitch automation (FL 2026, live check 11-30)
        {
            auto root = makeChannelWindowForShot (offline, slx, 0);
            root->setBounds (0, 0, 760, 560);
            settle (60);
            // the wrapper menu's Parameters section: Link all parameters... and Browse parameters, as FL's on Slicex
            if (const auto wrapper = channelWrapperMenu (*root))
            {
                shootMenu ("slicex-wrapper-menu", *wrapper);
                const auto* link = find (*wrapper, tr ("Link all parameters..."));
                const auto* browse = find (*wrapper, tr ("Browse parameters"));
                check ("Slicex wrapper: Link all parameters... enabled", link != nullptr && link->isEnabled);
                check ("Slicex wrapper: Browse parameters enabled", browse != nullptr && browse->isEnabled);
            }
            else
                check ("Slicex wrapper menu", false);
            // the master pitch slider: FL's parameter menu (its own, no plain value menu)
            juce::Slider* pitch = nullptr;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                if (auto* s = dynamic_cast<juce::Slider*> (&c); s != nullptr && c.getProperties()["lynxHint"].toString() == tr ("Master pitch"))
                    pitch = s;
                for (auto* child : c.getChildren())
                    walk (*child);
            };
            walk (*root);
            check ("Slicex master pitch slider found", pitch != nullptr);
            const AutomationTarget target { AutomationTargetKind::channelParam, slx, 0, slicex::mPitch };
            if (pitch != nullptr)
            {
                check ("Slicex master pitch has FL's parameter menu", pitch->getProperties().contains ("lynxOwnMenu"));
                // the menu showSliderMenu opens (ui::showValueMenu's items for this target)
                ui::ValueSpec spec;
                spec.name = tr ("Master pitch");
                spec.minimum = -1200.0, spec.maximum = 1200.0;
                spec.target = target;
                juce::PopupMenu menu;
                menu.addSectionHeader (spec.name + ": " + pitch->getTextFromValue (pitch->getValue()));
                ui::addValueItems (menu, *pitch, &offline, spec, pitch->getValue(), [] (double) {});
                shootMenu ("slicex-master-pitch-menu", menu);
                const auto* create = find (menu, tr ("Create automation clip"));
                check ("Slicex master pitch: Create automation clip", create != nullptr && create->isEnabled && create->action != nullptr);
                if (create != nullptr && create->action != nullptr)
                    create->action();
                settle (40);
                closeModals();
                const auto& autos = offline.getSong().automations;
                const auto clip = std::find_if (autos.begin(), autos.end(), [&] (const Automation& a) { return a.target == target; });
                check ("Slicex master pitch: the clip targets FL's parameter 5", clip != autos.end());
                if (clip != autos.end())
                    check ("Slicex master pitch: the clip's name and first value (0 cents)", juce::String (clip->name).contains ("Master pitch") && ! clip->points.empty()
                                                                                            && std::abs (clip->points[0].value - 0.5f) < 1e-4f,
                           juce::String (clip->name));
            }
            // the channel's PITCH knob: FL's channel parameter 4
            const AutomationTarget knob { AutomationTargetKind::channelParam, slx, 0, channelPitchParam };
            createAutomationClip (offline, knob);
            settle (40);
            closeModals();
            const auto& autos = offline.getSong().automations;
            const auto clip = std::find_if (autos.begin(), autos.end(), [&] (const Automation& a) { return a.target == knob; });
            check ("channel PITCH knob: Create automation clip", clip != autos.end() && ! clip->points.empty() && std::abs (clip->points[0].value - 0.5f) < 1e-4f);
            // the Browser lists Slicex's masters (FL's Browse parameters)
            check ("Browse parameters opens Slicex's entry", mainUi.getBrowserForSnapshot().revealProjectParameters (false, slx, 0));
        }
        // ---- the plugin menus' "Automation for last tweaked parameter": the last moved control, when it is the plugin's own
        {
            const AutomationTarget pitch { AutomationTargetKind::channelParam, slx, 0, slicex::mPitch };
            const AutomationTarget slicexOwner { AutomationTargetKind::channelParam, slx, 0, 0 }, firstOwner { AutomationTargetKind::channelParam, 0, 0, 0 };
            const auto plainText = tr ("Automation for last tweaked parameter");
            const auto clipsOn = [&offline] (const AutomationTarget& t) {
                const auto& autos = offline.getSong().automations;
                return (int) std::count_if (autos.begin(), autos.end(), [&] (const Automation& a) { return a.target == t; });
            };
            {
                auto root = makeChannelWindowForShot (offline, 0, 0);
                const auto wrapper = channelWrapperMenu (*root);
                const auto* item = wrapper ? find (*wrapper, plainText) : nullptr;
                check ("last tweaked item: greyed while nothing was moved in the plugin", item != nullptr && ! item->isEnabled);
            }
            const auto offered = [&offline] (const AutomationTarget& owner) { return automateLastTweakedItem (offline, owner).action != nullptr; };
            offline.noteTweaked (pitch);
            check ("last tweaked item: only in the menu of the channel it was moved in", offered (slicexOwner) && ! offered (firstOwner));
            offline.noteTweaked ({ AutomationTargetKind::channelVolume, 0 });
            check ("last tweaked item: another channel's control moved since", offered (firstOwner) && ! offered (slicexOwner));
            offline.noteTweaked ({ AutomationTargetKind::tempo, 0 });
            check ("last tweaked item: greyed once a control outside the plugins was moved", ! offered (firstOwner) && ! offered (slicexOwner));
            offline.noteTweaked (pitch);
            {
                auto root = makeChannelWindowForShot (offline, slx, 0);
                const auto wrapper = channelWrapperMenu (*root);
                const auto text = automateLastTweakedItem (offline, slicexOwner).text;
                const auto* item = wrapper ? find (*wrapper, text) : nullptr;
                check ("last tweaked item: enabled, with the parameter's name", item != nullptr && item->isEnabled && text.contains (describeAutomationTarget (offline, pitch)), text);
                if (wrapper)
                    shootMenu ("last-tweaked-wrapper-menu", *wrapper);
                const auto before = clipsOn (pitch);
                if (item != nullptr && item->action != nullptr)
                    item->action();
                settle (40);
                closeModals();
                check ("last tweaked item: makes the automation clip", clipsOn (pitch) == before + 1);
            }
            // a mixer effect slot
            offline.editSong ([] (Song& s) {
                EffectSlot fx;
                fx.kind = EffectKind::filter;
                s.mixer[1].effects.assign (2, fx);
            });
            const AutomationTarget knob { AutomationTargetKind::effectParam, 1, 0, 0 };
            offline.noteTweaked (knob);
            check ("last tweaked item: an effect slot's own", offered (knob) && ! offered ({ AutomationTargetKind::effectParam, 1, 1, 0 })
                                                                  && ! offered ({ AutomationTargetKind::channelParam, 1, 0, 0 }));
        }
        // ---- issue #360: a soloed Playlist track (every other track switched off) draws as FL 2026 does (live check 11-30): the
        // other tracks' clips as muted clips and their header plates grey, their lanes unchanged. PR #268's row veil is a
        // LYNX extra, off by default since this round
        {
            check ("#360: Darken switched-off tracks is off by default", ! PlaylistComponent::darkenMutedTracks);
            offline.editSong ([] (Song& s) {
                if (s.patterns.empty())
                    s.patterns.resize (1);
                auto& p = s.patterns[0];
                p.notes.clear();
                for (int k = 0; k < 8; ++k)
                {
                    Note n;
                    n.channel = 0;
                    n.key = 60 + k;
                    n.start = k * ppq / 2;
                    n.length = ppq / 2;
                    p.notes.push_back (n);
                }
                const auto bar = s.barTicks();
                s.playlist.clear();
                for (const auto [track, at] : { std::pair { 0, 0 }, { 1, 1 }, { 1, 4 }, { 2, 2 }, { 3, 3 }, { 3, 6 } })
                {
                    Clip c;
                    c.kind = ClipKind::pattern;
                    c.pattern = 0;
                    c.track = track;
                    c.start = at * bar;
                    c.length = bar;
                    s.playlist.push_back (c);
                }
                if (s.playlistTracks.size() < 8)
                    s.playlistTracks.resize (8);
                noteedit::soloTrack (s, 1, (int) s.playlistTracks.size());
            });
            settle (60);
            const auto& song = offline.getSong();
            check ("#360: the solo switched the other tracks off", song.playlistTracks.size() >= 4 && ! song.isTrackMuted (1) && song.isTrackMuted (0)
                                                                     && song.isTrackMuted (2) && song.isTrackMuted (3));
            auto& pl = mainUi.getPlaylistForSnapshot();
            pl.repaint();
            settle (60);
            if (shots.isNotEmpty())
            {
                const auto scale = (float) juce::jlimit (1.0, 3.0, juce::SystemStats::getEnvironmentVariable ("LYNX_SHOT_SCALE", "1").getDoubleValue());
                const auto picture = pl.createComponentSnapshot ({ 0, 0, juce::jmin (900, pl.getWidth()), 320 }, true, scale);
                const juce::File file (shots + "-360-solo" + juce::SystemStats::getEnvironmentVariable ("LYNX_SHOT_SUFFIX", "") + ".png");
                file.deleteFile();
                juce::FileOutputStream stream (file);
                juce::PNGImageFormat().writeImageToStream (picture, stream);
            }
        }
        closeModals();
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }
