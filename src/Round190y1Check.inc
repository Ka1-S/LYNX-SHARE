    // Round 190y1 (issue #315 + the 0.1.35 Master / editing pack). Included in the app class of Main.cpp;
    // --round190y1test <report> [<shot prefix>] and --selftest "round190y1". No audio device, no network; the take is a WAV
    // written to the temp folder and removed.
    //  1. #315: the mixer track menu's "Create pre-FX volume automation" puts Fruity Balance in slot 1 of a track whose
    //     slot 1 is taken (the effects move down to the first gap, the one after it stays), makes a clip of its Volume
    //     named "<track> - Pre-FX volume" and opens it, as ONE undo step; a second time it uses that Balance; the control
    //     menus: the item right under "Create automation clip" on a mixer track's volume and on a channel's volume when
    //     the channel plays into an insert (named), none on a channel that goes straight to the Master; shots;
    //  2. the phase panel beside the Master: off by default (nothing read); on, it sits right of the Master (and of the
    //     loudness panel); mono reads +1.00, out of phase -1.00 in red, two unrelated sides about 0; the goniometer view
    //     and its button; the hint; the paint time of the panel; shots;
    //  3. round 190y9: in the Pattern layout with nothing selected Shift+Alt+wheel over a clip shifts its content (FL 2026's,
    //     checked live in round 190y9; round 190y5 had read it as doing nothing), no zoom;
    //     the waveform zoom: Alt+Shift+wheel over an audio clip zooms (the Simple / Clip-launch layouts since round 190y5)
    //     (the factor in the hint bar), not over an empty
    //     spot; in the Pattern layout a selection keeps FL's Shift+Alt+wheel nudge (the clips move, the zoom stays); the
    //     menu's Reset; shots at 100 % and 400 %;
    //  4. the Simple layout's loudness panel: on by default there while the Pattern layout's switch stays off; a layout
    //     switch shows / hides it and starts / stops the measurement;
    //  5. the new texts are translated in every language.
    juce::String round190y1Check (juce::String& log, const juce::String& shots = {})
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
        juce::ignoreUnused (check, shots);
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
            settle (30);
        };
        const auto shotOf = [&shots] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            if (shots.isNotEmpty() && ! area.isEmpty())
                savePng (lynx::shot::snapshot (c, area.getIntersection (c.getLocalBounds())), shots + "-" + name + ".png");
        };
        const auto menuTexts = [] (const juce::PopupMenu& menu) {
            juce::StringArray texts;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                texts.add (it.getItem().text.upToFirstOccurrenceOf ("\t", false, false));
            return texts;
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const bool hadLook = &juce::LookAndFeel::getDefaultLookAndFeel() == &lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        closeModals();
        const auto loudnessBefore = MixerStrips::showLoudness, loudnessSimpleBefore = MixerStrips::showLoudnessSimple;
        const auto phaseBefore = MixerStrips::showPhase, gonioBefore = MixerStrips::phaseGoniometer;
        const auto zoomBefore = PlaylistComponent::waveZoom;
        MixerStrips::showLoudness = false;
        MixerStrips::showPhase = false;
        check ("defaults: the Simple layout's loudness panel on, the phase panel off, the goniometer view on",
               loudnessSimpleBefore && ! phaseBefore && gonioBefore && extras::defaultOn ("mixer.loudnessSimple") && ! extras::defaultOn ("mixer.phase")
                   && ! extras::defaultOn ("mixer.loudness"));

        // a short take for the audio clip: 2 s of a 220 Hz tone that fades from -6 dBFS to about -50 dBFS (the waveform is
        // drawn to its peak, so the zoom shows on the quiet end)
        const double rate = 44100.0;
        const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-190y1-take", ".wav", false);
        {
            juce::AudioBuffer<float> buffer (1, (int) (rate * 2.0));
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (0, i, (float) (0.5 * std::exp (-2.6 * i / rate) * std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / rate)));
            juce::WavAudioFormat format;
            if (auto out = std::unique_ptr<juce::AudioFormatWriter> (format.createWriterFor (wav.createOutputStream().release(), rate, 1, 24, {}, 0)))
                out->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        }

        AudioEngine eng (false);
        {
            auto song = Song::makeDefault();
            song.mixer = Song::defaultMixer (4);
            song.mixer[1].name = "Vocals";
            // FL's own effects: slot 1 Fruity Compressor, slot 2 Fruity Limiter, slot 4 Fruity Delay 3 (a gap at slot 3)
            for (const auto& [kind, row] : { std::pair { EffectKind::fruityCompressor, 0 }, std::pair { EffectKind::fruityLimiter, 1 },
                                             std::pair { EffectKind::fruityDelay3, 3 } })
            {
                auto fx = makeEffectSlot (kind);
                fx.row = row;
                song.mixer[1].effects.push_back (fx);
            }
            song.channels.push_back ({});
            song.channels.back().name = "Vocal take";
            song.channels.back().instrument = InstrumentKind::audioClip;
            song.channels.back().samplePath = wav.getFullPathName().toStdString();
            song.channels.back().mixerTrack = 1;
            Clip c;
            c.kind = ClipKind::audio;
            c.channel = (int) song.channels.size() - 1;
            c.track = 0;
            c.start = 0;
            c.length = (std::int64_t) std::llround (2.0 * song.bpm / 60.0 * ppq);
            c.uid = 0x1901;
            song.playlist = { c };
            song.automations.clear();
            eng.setSong (std::move (song));
        }
        eng.dispatchPendingMessages();
        MainComponent mainUi (eng, false);
        mainUi.setSize (1600, 900);
        mainUi.setVisible (true);
        mainUi.setLayoutStyle (layoutstyle::Style::pattern, false); // (FL's layout, whatever the profile says)
        mainUi.showPanelsForSnapshot ({ workspace::Panel::playlist, workspace::Panel::mixer });
        mainUi.resized();
        settle (60);
        auto& strips = mainUi.getMixerForSnapshot().getStripsForSnapshot();
        auto& playlist = mainUi.getPlaylistForSnapshot();

        // ---- 1. #315
        {
            const auto item = tr ("Create pre-FX volume automation");
            // the control menus: right under FL's "Create automation clip"
            const auto under = [&] (const AutomationTarget& target) {
                juce::PopupMenu menu;
                addAutomationItem (menu, eng, target);
                const auto texts = menuTexts (menu);
                const auto at = texts.indexOf (tr ("Create automation clip"));
                return at >= 0 && at + 1 < texts.size() ? texts[at + 1] : juce::String();
            };
            check ("a mixer track's volume menu: the item right under Create automation clip",
                   under ({ AutomationTargetKind::mixerVolume, 1 }) == item, under ({ AutomationTargetKind::mixerVolume, 1 }));
            const auto channel = (int) eng.getSong().channels.size() - 1;
            check ("a channel's volume menu names the insert it plays into",
                   under ({ AutomationTargetKind::channelVolume, channel }) == tr ("Create pre-FX volume automation ({0})", { "Vocals" }),
                   under ({ AutomationTargetKind::channelVolume, channel }));
            eng.editSong ([] (Song& s) { s.channels[0].mixerTrack = 0; }, false); // (the default song routes it to insert 1)
            eng.dispatchPendingMessages();
            check ("a channel straight to the Master: no such item", ! under ({ AutomationTargetKind::channelVolume, 0 }).startsWith (item),
                   under ({ AutomationTargetKind::channelVolume, 0 }));
            check ("a pan menu: no such item", under ({ AutomationTargetKind::mixerPan, 1 }) != item);

            // the mixer track menu, run as the menu runs it (the selected track's)
            strips.selectTrack (1);
            settle (30);
            const auto before = eng.getSong();
            check ("the mixer track menu runs it", strips.runMenuItem (item));
            settle (60);
            const auto& song = eng.getSong();
            const auto& fx = song.mixer[1].effects;
            const auto rows = mixerops::effectRows (fx);
            check ("Fruity Balance in slot 1, the compressor and the limiter one slot down, the delay after the gap stays",
                   fx.size() == 4 && fx[0].kind == EffectKind::fruityBalance && fx[1].kind == EffectKind::fruityCompressor
                       && fx[2].kind == EffectKind::fruityLimiter && fx[3].kind == EffectKind::fruityDelay3 && rows == std::vector<int> { 0, 1, 2, 3 },
                   juce::String ((int) fx.size()) + " effects");
            const auto& autos = song.automations;
            check ("the automation clip of its Volume, named, at the knob's value",
                   autos.size() == 1 && autos[0].target == AutomationTarget { AutomationTargetKind::effectParam, 1, 0, prefx::balanceVolumeParam }
                       && autos[0].name == "Vocals - " + tr ("Pre-FX volume").toStdString() && autos[0].points.size() == 2
                       && std::abs (autos[0].points[0].value - 0.8f) < 1.0e-4f,
                   autos.empty() ? juce::String ("none") : juce::String (autos[0].name));
            const auto clips = std::count_if (song.playlist.begin(), song.playlist.end(), [] (const Clip& c) { return c.kind == ClipKind::automation; });
            check ("its clip in the Playlist, where FL's Create automation clip puts one", clips == 1);
            // (issue #594, round 194t: FL opens no window on Create automation clip; the LYNX extra off by default)
            auto* editor = targetLinksPanelOf (0);
            check ("the clip's editor stays closed, as FL's", editor == nullptr);
            if (shots.isNotEmpty())
            {
                // the Mixer's Effects panel with the Balance in slot 1, and the Playlist with the clip
                auto& mixerPanel = mainUi.getMixerForSnapshot();
                shotOf (mixerPanel, mixerPanel.getLocalBounds(), "prefx-mixer");
                shotOf (playlist, playlist.getLocalBounds().withHeight (juce::jmin (playlist.getHeight(), 260)), "prefx-playlist");
            }
            if (shots.isNotEmpty()) // (the result as a project, for the FL comparison: --export-flp of it opens in FL Studio)
            {
                juce::String error;
                ProjectFile::save (eng.getSong(), juce::File (shots + "-prefx.lynx"), error);
            }
            closeAutomationEditors();
            settle (30);
            // ONE undo step back to the song before
            eng.undo();
            settle (30);
            const auto& undone = eng.getSong();
            check ("one undo step takes both back", undone.mixer[1].effects.size() == 3 && undone.mixer[1].effects[0].kind == EffectKind::fruityCompressor
                                                        && undone.automations.empty() && undone.playlist.size() == before.playlist.size()
                                                        && mixerops::effectRows (undone.mixer[1].effects) == std::vector<int> { 0, 1, 3 });
            eng.redo();
            settle (30);
            // a second time: the same Balance, a second clip
            const auto again = createPreFxVolumeAutomation (eng, 1);
            closeAutomationEditors();
            settle (30);
            check ("again: the Balance in slot 1 is used, no second one", again == 1 && eng.getSong().mixer[1].effects.size() == 4
                                                                              && eng.getSong().automations.size() == 2
                                                                              && eng.getSong().automations[1].target.slot == 0);
        }

        // ---- 2. the phase panel
        {
            check ("off: no panel, the tap is not running", strips.phaseArea().isEmpty() && ! eng.getMeters().scope.isWanted());
            strips.setShowLoudness (true);
            strips.setShowPhase (true);
            settle (60);
            const auto phase = strips.phaseArea(), loud = strips.loudnessArea();
            check ("on: right of the loudness panel, beside the Master", ! phase.isEmpty() && ! loud.isEmpty() && phase.getX() >= loud.getRight()
                                                                           && phase.getHeight() == loud.getHeight());
            check ("the goniometer's square fits in the panel", ! strips.phaseScopeArea().isEmpty() && phase.contains (strips.phaseScopeArea()),
                   strips.phaseScopeArea().toString());
            const int n = 2048;
            std::vector<float> l ((std::size_t) n), r ((std::size_t) n), wide ((std::size_t) n), anti ((std::size_t) n);
            juce::Random noise (1901);
            for (int i = 0; i < n; ++i)
            {
                l[(std::size_t) i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 330.0 * i / rate);
                r[(std::size_t) i] = 0.7f * l[(std::size_t) i];
                anti[(std::size_t) i] = -l[(std::size_t) i];
                wide[(std::size_t) i] = 0.3f * (noise.nextFloat() * 2.0f - 1.0f);
            }
            const auto valueText = [&] { return strips.hintAt (phase.getCentre().withY (phase.getY() + 30)).value; };
            strips.feedPhaseForSnapshot (l.data(), r.data(), n);
            settle (30);
            check ("mono (L and R in phase) reads +1.00", valueText().endsWith ("+1.00"), valueText());
            shotOf (strips, phase.expanded (130, 0).withTop (0).withBottom (phase.getBottom() + 4), "phase-mono");
            strips.feedPhaseForSnapshot (l.data(), wide.data(), n);
            settle (30);
            {
                const auto v = valueText().fromLastOccurrenceOf (" ", false, false).getFloatValue();
                check ("two unrelated sides read about 0", std::abs (v) < 0.15f, valueText());
            }
            shotOf (strips, phase.expanded (130, 0).withTop (0).withBottom (phase.getBottom() + 4), "phase-wide");
            strips.feedPhaseForSnapshot (l.data(), anti.data(), n);
            settle (30);
            check ("out of phase reads -1.00", valueText().endsWith ("-1.00"), valueText());
            shotOf (strips, phase.expanded (130, 0).withTop (0).withBottom (phase.getBottom() + 4), "phase-anti");
            check ("the hint explains the scale", strips.hintAt (phase.getCentre()).text.contains ("+1"));
            // the paint cost of the panel: a frame of the whole panel (values + goniometer) in ms
            {
                strips.feedPhaseForSnapshot (l.data(), wide.data(), n);
                juce::Image image (juce::Image::ARGB, strips.getWidth(), strips.getHeight(), true);
                // (round 190yn: the hosted Windows runner failed this once on a mean of 50 frames: a preempted thread or a
                // page fault in one frame moves a mean. The cost is now the median of 60 frames timed one by one, after
                // three warm-up frames; the bound stays 2 ms, the mean is logged too)
                const auto frame = [&] {
                    juce::Graphics g (image);
                    g.reduceClipRegion (phase);
                    strips.paintEntireComponent (g, false);
                };
                for (int k = 0; k < 3; ++k)
                    frame();
                std::vector<double> times;
                times.reserve (60);
                for (int k = 0; k < 60; ++k)
                {
                    const auto t0 = juce::Time::getMillisecondCounterHiRes();
                    frame();
                    times.push_back (juce::Time::getMillisecondCounterHiRes() - t0);
                }
                double total = 0.0;
                for (const auto t : times)
                    total += t;
                std::sort (times.begin(), times.end());
                const auto ms = (times[29] + times[30]) * 0.5;
                log << "     phase panel repaint: median " << juce::String (ms, 3) << " ms, mean " << juce::String (total / 60.0, 3)
                    << " ms (the panel's area, values and 192 points)\n";
                check ("the panel repaints in under 2 ms", ms < 2.0, juce::String (ms, 3) + " ms (median of 60 frames)");
            }
            // the goniometer's button switches the view off (the bar and the number stay)
            strips.setPhaseGoniometer (false);
            check ("the goniometer view off: no square", strips.phaseScopeArea().isEmpty());
            strips.setPhaseGoniometer (true);
            if (shots.isNotEmpty())
            {
                const auto before = MixerStrips::layout;
                strips.setLayout (mixerlayout::Layout::compact);
                settle (60);
                const auto p2 = strips.phaseArea();
                strips.feedPhaseForSnapshot (l.data(), wide.data(), n);
                shotOf (strips, p2.expanded (130, 0).withTop (0).withBottom (p2.getBottom() + 4), "phase-compact");
                strips.setLayout (before);
                settle (30);
            }
            strips.setShowPhase (false);
            strips.setShowLoudness (false);
            settle (30);
            check ("off again: the panel is gone", strips.phaseArea().isEmpty() && strips.loudnessArea().isEmpty());
        }

        // ---- 3. the waveform zoom
        {
            int audioIndex = -1;
            for (int i = 0; i < (int) eng.getSong().playlist.size(); ++i)
                if (eng.getSong().playlist[(std::size_t) i].kind == ClipKind::audio)
                    audioIndex = i;
            const auto box = audioIndex >= 0 ? playlist.clipBoundsForSnapshot (audioIndex) : juce::Rectangle<int>();
            check ("the audio clip is on screen", ! box.isEmpty(), box.toString());
            const auto wheelAt = [&] (juce::Point<int> at, float delta) {
                juce::MouseWheelDetails wheel {};
                wheel.deltaY = delta;
                const auto e = juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(),
                                                 juce::ModifierKeys (juce::ModifierKeys::altModifier | juce::ModifierKeys::shiftModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                 &playlist, &playlist, juce::Time::getCurrentTime(), at.toFloat(), juce::Time::getCurrentTime(), 1, false);
                playlist.mouseWheelMove (e, wheel);
            };
            const auto centre = box.getCentre().translated (0, box.getHeight() / 4);
            playlist.selectForSnapshot ({});
            PlaylistComponent::waveZoom = 1.0f;
            // round 190y9 (FL-exact, checked live in FL 2026): in the Pattern layout, with nothing selected, Shift+Alt+wheel
            // over a clip shifts the clip's content (a notch up = one step earlier), whatever Edit › "Nudge clips with mouse
            // wheel" says: no waveform zoom, the clip stays; undo puts it back
            {
                const auto clipNow = [&eng] {
                    for (const auto& c : eng.getSong().playlist)
                        if (c.uid == 0x1901)
                            return c;
                    return Clip {};
                };
                const auto before = clipNow();
                const auto step = clipops::wheelNudgeTicks (playlist.pixelsPerTickForTests());
                auto& nudging = EditorGlobals::get().wheelNudging;
                const auto nudgingBefore = nudging;
                for (const bool option : { true, false })
                {
                    nudging = option;
                    settle (750); // (a new burst)
                    wheelAt (centre, 0.25f);
                    settle (30);
                    eng.dispatchPendingMessages();
                    const auto after = clipNow();
                    check (juce::String ("Pattern layout, nothing selected: Shift+Alt+wheel up over the audio clip shifts its content a step earlier, no zoom (Nudge with wheel ")
                               + (option ? "on" : "off") + ")",
                           after.start == before.start && after.length == before.length && after.offset == before.offset + step
                               && PlaylistComponent::waveZoom == 1.0f,
                           "start " + juce::String ((juce::int64) before.start) + " -> " + juce::String ((juce::int64) after.start) + ", offset "
                               + juce::String ((juce::int64) before.offset) + " -> " + juce::String ((juce::int64) after.offset) + ", zoom "
                               + juce::String (PlaylistComponent::waveZoom, 2));
                    eng.undo();
                    settle (30);
                    eng.dispatchPendingMessages();
                    check ("undo puts the content back", clipNow().offset == before.offset);
                }
                nudging = nudgingBefore;
            }
            layoutstyle::setCurrent (layoutstyle::Style::simple); // (round 190y5: the zoom's gesture is the Simple / Clip-launch layouts')
            settle (300); // (the waveform's peaks are read in the background)
            shotOf (playlist, box.expanded (40, 8), "wavezoom-100");
            for (int k = 0; k < 12; ++k)
                wheelAt (centre, 0.25f);
            const auto zoomed = PlaylistComponent::waveZoom;
            check ("Alt+Shift+wheel up over an audio clip zooms the waveform", zoomed > 2.0f, juce::String (zoomed, 2));
            {
                const auto posted = ui::postedHint();
                const auto text = posted ? posted->text + " " + posted->value : juce::String();
                check ("the hint bar shows the factor", text.contains (juce::String (juce::roundToInt (zoomed * 100.0f)) + " %"), text);
            }
            playlist.setWaveZoom (4.0f, false);
            settle (30);
            shotOf (playlist, box.expanded (40, 8), "wavezoom-400");
            const auto clipStart = eng.getSong().playlist[(std::size_t) audioIndex].start;
            wheelAt ({ box.getRight() + 200, box.getCentreY() + 200 }, 0.25f);
            check ("not over an audio clip: no zoom", PlaylistComponent::waveZoom == 4.0f);
            // Pattern layout, a clip selected: FL's Shift+Alt+wheel nudge, no zoom (round 190y9: FL's way, wheel down = later)
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            playlist.selectForSnapshot ({ audioIndex });
            wheelAt (centre, -0.25f);
            settle (40);
            eng.dispatchPendingMessages();
            {
                // (by its uid: the Playlist re-sorts its clips after a move, so the index may now be another clip's)
                std::int64_t movedTo = -1;
                for (const auto& c : eng.getSong().playlist)
                    if (c.uid == 0x1901)
                        movedTo = c.start;
                check ("with a selection (Pattern layout): FL's nudge moves the clip, the zoom stays",
                       PlaylistComponent::waveZoom == 4.0f && movedTo != clipStart,
                       "zoom " + juce::String (PlaylistComponent::waveZoom, 2) + ", start " + juce::String ((juce::int64) clipStart) + " -> "
                           + juce::String ((juce::int64) movedTo));
            }
            eng.undo();
            settle (30);
            playlist.selectForSnapshot ({});
            layoutstyle::setCurrent (layoutstyle::Style::simple);
            for (int k = 0; k < 40; ++k)
                wheelAt (centre, -0.25f);
            check ("down to 100 % and no further", PlaylistComponent::waveZoom == 1.0f, juce::String (PlaylistComponent::waveZoom, 3));
            playlist.setWaveZoom (3.0f, false);
            playlist.setWaveZoom (1.0f); // (the menu's Reset)
            check ("Reset: 100 %", PlaylistComponent::waveZoom == 1.0f);
            playlist.selectForSnapshot ({});
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
        }

        // ---- 4. the Simple layout's loudness panel
        {
            MixerStrips::showLoudness = false;
            MixerStrips::showLoudnessSimple = true;
            mainUi.setLayoutStyle (layoutstyle::Style::simple, false);
            settle (80);
            check ("Simple layout: the loudness panel shows and measures", ! strips.loudnessArea().isEmpty() && eng.getMeters().loudness.isEnabled());
            shotOf (strips, strips.loudnessArea().expanded (130, 0).withTop (0).withBottom (strips.loudnessArea().getBottom() + 4), "simple-loudness");
            mainUi.setLayoutStyle (layoutstyle::Style::pattern, false);
            settle (80);
            check ("Pattern layout: FL's mixer (no panel, nothing measured)", strips.loudnessArea().isEmpty() && ! eng.getMeters().loudness.isEnabled());
            MixerStrips::showLoudnessSimple = false;
            mainUi.setLayoutStyle (layoutstyle::Style::simple, false);
            settle (80);
            check ("Simple layout with its switch off: no panel", strips.loudnessArea().isEmpty() && ! eng.getMeters().loudness.isEnabled());
            mainUi.setLayoutStyle (layoutstyle::Style::pattern, false);
            settle (60);
        }

        // ---- 5. translations
        {
            const auto before = i18n::current();
            juce::StringArray untranslated;
            const char* keys[] = { "Create pre-FX volume automation", "Create pre-FX volume automation ({0})", "Pre-FX volume",
                                   "{0} has no free effect slot for Fruity Balance.", "Phase meter beside the Master (LYNX)", // ("Goniometer" is the same word in de, nl, id)
                                   "Show or hide the goniometer", "Waveform zoom", "Waveform zoom (LYNX)", "Reset (100 %)",
                                   "{0} % (Alt+Shift+wheel over an audio clip)", "Loudness meter beside the Master in the Simple layout (LYNX)",
                                   "For a whole mixer track, use \"Create pre-FX volume automation\" in its menu." };
            for (const auto& language : i18n::languages())
            {
                const juce::String lang (language.id);
                if (lang == "en")
                    continue;
                i18n::apply (lang);
                for (const auto* key : keys)
                    if (tr (key) == juce::String (key))
                        untranslated.add (lang + ": " + key);
            }
            i18n::apply (before);
            check ("the new texts are translated in every language", untranslated.isEmpty(), untranslated.joinIntoString ("; "));
        }

        closeAutomationEditors();
        closeModals();
        MixerStrips::showLoudness = loudnessBefore;
        MixerStrips::showLoudnessSimple = loudnessSimpleBefore;
        MixerStrips::showPhase = phaseBefore;
        MixerStrips::phaseGoniometer = gonioBefore;
        PlaylistComponent::waveZoom = zoomBefore;
        layoutstyle::setCurrent (layoutBefore);
        if (! hadLook)
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        wav.deleteFile();
        return result;
#endif
    }
