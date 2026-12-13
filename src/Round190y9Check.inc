    // Round 190y9 (0.1.35, FL interop part 2). Included in the app class of Main.cpp; --round190y9test <report> and
    // --selftest "round190y9". No audio device, no network; the take is a WAV written to the temp folder and removed.
    //  1. FL's wheel nudge in the Playlist (FL 2026 checked live, round 190y9: Shift+Alt+wheel always, Shift+wheel while
    //     Edit › "Nudge clips with mouse wheel" is on), Pattern layout:
    //     - nothing selected: the content of the clip under the mouse shifts (pattern, audio and automation clips alike),
    //       wheel up = earlier, a notch = FL's step (ceil of the ticks per pixel at 96 PPQ), the clip stays; one undo step
    //       for the burst; no waveform zoom; over an empty part of the grid nothing happens;
    //     - clips selected (#147, FL's way): they move one FL step a notch, no snap, wheel down = later, one undo step for the
    //       burst; the zoom stays;
    //     - the option off: Shift+wheel edits nothing (it scrolls), Shift+Alt+wheel still nudges;
    //     - the Simple layout keeps LYNX's selected-clip nudge: one grid step a notch, wheel up = later;
    //     - Playlist › View › "Waveform zoom (LYNX)" › "Zoom in" shows no wheel shortcut in the Pattern layout (FL's gesture
    //       there), and shows it in the Simple layout;
    //  2. Blood Overdrive's knob texts are FL's (Post gain: raw / 10000 − 1);
    //  3. the F1 sheet's Shift+Alt+wheel row, translated.
    juce::String round190y9Check (juce::String& log)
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
        juce::ignoreUnused (check);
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
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const bool hadLook = &juce::LookAndFeel::getDefaultLookAndFeel() == &lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        closeModals();
        const auto zoomBefore = PlaylistComponent::waveZoom;
        auto& nudging = EditorGlobals::get().wheelNudging;
        const auto nudgingBefore = nudging;
        PlaylistComponent::waveZoom = 1.0f;

        const double rate = 44100.0;
        const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-190y9-take", ".wav", false);
        {
            juce::AudioBuffer<float> buffer (1, (int) (rate * 2.0));
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (0, i, (float) (0.5 * std::exp (-2.6 * i / rate) * std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / rate)));
            juce::WavAudioFormat format;
            if (auto out = std::unique_ptr<juce::AudioFormatWriter> (format.createWriterFor (wav.createOutputStream().release(), rate, 1, 24, {}, 0)))
                out->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        }

        // a pattern clip (track 1), an audio clip (track 2) and an automation clip (track 3), each from bar 3, shortened by a
        // beat at both ends (content offset one beat: room for a content shift either way)
        constexpr std::uint64_t patternUid = 0x19091, audioUid = 0x19092, autoUid = 0x19093;
        AudioEngine eng (false);
        {
            auto song = Song::makeDefault();
            song.mixer = Song::defaultMixer (3);
            song.playlist.clear();
            song.automations.clear();
            auto& p = song.patterns[0];
            p.notes.clear();
            for (const auto at : { 0, ppq, ppq + ppq / 2, 3 * ppq })
            {
                Note n;
                n.start = at;
                n.length = ppq / 4;
                n.channel = 0;
                n.key = 60;
                p.notes.push_back (n);
            }
            p.sortNotes();
            song.channels.push_back ({});
            song.channels.back().name = "Take";
            song.channels.back().instrument = InstrumentKind::audioClip;
            song.channels.back().samplePath = wav.getFullPathName().toStdString();
            song.channels.back().mixerTrack = 1;
            Clip pc;
            pc.pattern = 0;
            pc.track = 0;
            pc.start = 8 * ppq;
            pc.offset = ppq;
            pc.length = 2 * ppq;
            pc.uid = patternUid;
            Clip ac;
            ac.kind = ClipKind::audio;
            ac.channel = (int) song.channels.size() - 1;
            ac.track = 1;
            ac.start = 8 * ppq;
            ac.offset = ppq;
            ac.length = 2 * ppq;
            ac.uid = audioUid;
            song.playlist = { pc, ac };
            const auto r = prefx::appendAutomationClip (song, { AutomationTargetKind::mixerVolume, 1, 0, 0 }, "Ramp", 0.0f, false, 0);
            song.automations[(std::size_t) r].points[1].value = 1.0f;
            for (auto& c : song.playlist)
                if (c.kind == ClipKind::automation)
                {
                    c.track = 2;
                    c.start = 8 * ppq;
                    c.offset = ppq;
                    c.length = 2 * ppq;
                    c.uid = autoUid;
                }
            eng.setSong (std::move (song));
        }
        eng.dispatchPendingMessages();
        MainComponent mainUi (eng, false);
        mainUi.setSize (1600, 900);
        mainUi.setVisible (true);
        mainUi.setLayoutStyle (layoutstyle::Style::pattern, false);
        mainUi.showPanelsForSnapshot ({ workspace::Panel::playlist });
        mainUi.resized();
        settle (60);
        auto& playlist = mainUi.getPlaylistForSnapshot();

        const auto clipOf = [&eng] (std::uint64_t uid) {
            for (const auto& c : eng.getSong().playlist)
                if (c.uid == uid)
                    return c;
            return Clip {};
        };
        const auto indexOf = [&eng] (std::uint64_t uid) {
            const auto& clips = eng.getSong().playlist;
            for (int i = 0; i < (int) clips.size(); ++i)
                if (clips[(std::size_t) i].uid == uid)
                    return i;
            return -1;
        };
        const auto wheelAt = [&] (juce::Point<int> at, float delta, juce::ModifierKeys mods) {
            juce::MouseWheelDetails wheel {};
            wheel.deltaY = delta;
            const auto e = juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                             &playlist, &playlist, juce::Time::getCurrentTime(), at.toFloat(), juce::Time::getCurrentTime(), 1, false);
            playlist.mouseWheelMove (e, wheel);
        };
        const juce::ModifierKeys shiftAlt (juce::ModifierKeys::altModifier | juce::ModifierKeys::shiftModifier);
        const juce::ModifierKeys shiftOnly (juce::ModifierKeys::shiftModifier);
        const auto centreOf = [&] (std::uint64_t uid) {
            const auto box = playlist.clipBoundsForSnapshot (indexOf (uid));
            return box.getCentre().translated (0, box.getHeight() / 4);
        };
        const auto same = [] (const Clip& a, const Clip& b) { return a.start == b.start && a.offset == b.offset && a.length == b.length && a.track == b.track; };
        const auto describe = [] (const Clip& c) {
            return "start " + juce::String ((juce::int64) c.start) + " offset " + juce::String ((juce::int64) c.offset) + " length "
                   + juce::String ((juce::int64) c.length);
        };
        for (const auto uid : { patternUid, audioUid, autoUid })
            check ("clip " + juce::String::toHexString ((juce::int64) uid) + " is on screen", ! playlist.clipBoundsForSnapshot (indexOf (uid)).isEmpty());

        const auto step = clipops::wheelNudgeTicks (playlist.pixelsPerTickForTests());
        {
            const auto flTicksPerPixel = 96.0 / ppq / playlist.pixelsPerTickForTests();
            check ("the nudge's step is FL's: ceil of the ticks per pixel at 96 PPQ, not a grid step",
                   step == (std::int64_t) std::ceil (flTicksPerPixel - 1.0e-9) * (ppq / 96) && step > 0 && step < ppq / 4,
                   juce::String ((juce::int64) step) + " ticks, FL " + juce::String (flTicksPerPixel, 3) + " ticks a pixel");
        }

        // ---- 1. nothing selected: the content of the clip under the mouse (Shift+Alt+wheel whatever the option;
        // Shift+wheel with the option on)
        playlist.selectForSnapshot ({});
        const std::pair<juce::ModifierKeys, bool> gestures[] { { shiftAlt, true }, { shiftAlt, false }, { shiftOnly, true } };
        for (const auto& gesture : gestures)
        {
            nudging = gesture.second;
            const juce::String how = juce::String (gesture.first.isAltDown() ? "Shift+Alt+wheel" : "Shift+wheel")
                                     + (gesture.second ? " (Nudge with wheel on)" : " (Nudge with wheel off)");
            for (const auto uid : { patternUid, audioUid, autoUid })
            {
                const juce::String kind = uid == patternUid ? "pattern" : uid == audioUid ? "audio" : "automation";
                settle (750); // (a new burst)
                const auto before = clipOf (uid);
                const auto stamp = eng.getHistoryPosition();
                wheelAt (centreOf (uid), 0.25f, gesture.first);
                settle (20);
                eng.dispatchPendingMessages();
                const auto up = clipOf (uid);
                for (int k = 0; k < 3; ++k)
                    wheelAt (centreOf (uid), -0.25f, gesture.first);
                settle (20);
                eng.dispatchPendingMessages();
                const auto down = clipOf (uid);
                check (kind + " clip, nothing selected, " + how + ": a notch up shifts the content one step earlier, three down two steps later; the clip stays, no zoom",
                       up.offset == before.offset + step && down.offset == before.offset - 2 * step && up.start == before.start
                           && down.start == before.start && down.length == before.length && PlaylistComponent::waveZoom == 1.0f,
                       describe (before) + " -> " + describe (up) + " -> " + describe (down));
                check (kind + " clip: one undo step for the burst (" + how + ")", eng.getHistoryPosition() == stamp + 1);
                eng.undo();
                settle (20);
                eng.dispatchPendingMessages();
                check (kind + " clip: undo puts the content back (" + how + ")", same (clipOf (uid), before), describe (clipOf (uid)));
            }
        }
        // over an empty part of the grid nothing happens; the option off, Shift+wheel edits nothing
        {
            settle (750);
            const auto stamp = eng.getHistoryPosition();
            const auto box = playlist.clipBoundsForSnapshot (indexOf (audioUid));
            nudging = true;
            wheelAt ({ box.getRight() + 300, box.getCentreY() }, 0.25f, shiftAlt);
            wheelAt ({ box.getRight() + 300, box.getCentreY() }, 0.25f, shiftOnly);
            nudging = false;
            for (const auto uid : { patternUid, audioUid, autoUid })
                wheelAt (centreOf (uid), 0.25f, shiftOnly);
            settle (20);
            eng.dispatchPendingMessages();
            check ("an empty spot (Shift+Alt+wheel, Shift+wheel) and Shift+wheel with the option off edit nothing", eng.getHistoryPosition() == stamp);
            nudging = nudgingBefore;
        }

        // ---- 1. clips selected (#147, FL's way): they move, wheel down = later
        for (const auto mods : { shiftAlt, shiftOnly })
        {
            const juce::String how = mods.isAltDown() ? "Shift+Alt+wheel" : "Shift+wheel";
            nudging = true;
            settle (750);
            playlist.selectForSnapshot ({ indexOf (patternUid), indexOf (audioUid), indexOf (autoUid) });
            const auto p0 = clipOf (patternUid), a0 = clipOf (audioUid), t0 = clipOf (autoUid);
            const auto undo0 = eng.getHistoryPosition();
            for (int k = 0; k < 5; ++k)
                wheelAt (centreOf (audioUid), -0.25f, mods); // down = later
            settle (30);
            eng.dispatchPendingMessages();
            const auto p1 = clipOf (patternUid), a1 = clipOf (audioUid), t1 = clipOf (autoUid);
            check ("selected clips, " + how + ": 5 notches down move them 5 steps later, the content with them, no snap, no zoom",
                   p1.start == p0.start + 5 * step && a1.start == a0.start + 5 * step && t1.start == t0.start + 5 * step && p1.offset == p0.offset
                       && a1.offset == a0.offset && t1.offset == t0.offset && PlaylistComponent::waveZoom == 1.0f,
                   describe (p0) + " -> " + describe (p1));
            playlist.selectForSnapshot ({ indexOf (patternUid), indexOf (audioUid), indexOf (autoUid) });
            for (int k = 0; k < 2; ++k)
                wheelAt (centreOf (audioUid), 0.25f, mods); // up = earlier
            settle (30);
            eng.dispatchPendingMessages();
            const auto p2 = clipOf (patternUid);
            check ("selected clips, " + how + ": 2 notches up move them 2 steps earlier", p2.start == p1.start - 2 * step, describe (p1) + " -> " + describe (p2));
            check ("selected clips, " + how + ": one undo step for the burst", eng.getHistoryPosition() == undo0 + 1);
            eng.undo();
            settle (30);
            eng.dispatchPendingMessages();
            check ("selected clips, " + how + ": undo puts the burst back", clipOf (patternUid).start == p0.start && clipOf (autoUid).start == t0.start,
                   describe (clipOf (patternUid)));
        }
        {
            // the option off: Shift+Alt+wheel still moves the selection
            nudging = false;
            settle (750);
            playlist.selectForSnapshot ({ indexOf (patternUid) });
            const auto s0 = clipOf (patternUid);
            wheelAt (centreOf (patternUid), -0.25f, shiftAlt);
            settle (30);
            eng.dispatchPendingMessages();
            check ("Nudge with wheel off: Shift+Alt+wheel still moves the selection", clipOf (patternUid).start == s0.start + step, describe (clipOf (patternUid)));
            eng.undo();
            settle (30);
            eng.dispatchPendingMessages();
            nudging = nudgingBefore;
        }
        {
            // the Simple layout keeps LYNX's nudge for a selection: a grid step a notch, wheel up = later
            layoutstyle::setCurrent (layoutstyle::Style::simple);
            settle (750);
            playlist.selectForSnapshot ({ indexOf (patternUid) });
            const auto grid = playlist.gridForSnapshot();
            const auto s0 = clipOf (patternUid);
            wheelAt (centreOf (patternUid), 0.25f, shiftAlt);
            settle (30);
            eng.dispatchPendingMessages();
            const auto s1 = clipOf (patternUid);
            check ("Simple layout: a selected clip moves a grid step later a notch up", s1.start == s0.start + grid,
                   describe (s0) + " -> " + describe (s1) + ", grid " + juce::String ((juce::int64) grid));
            eng.undo();
            settle (30);
            eng.dispatchPendingMessages();
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            playlist.selectForSnapshot ({});
        }

        // ---- 1. the View menu's shortcut text: none in the Pattern layout (FL's gesture there), shown in the Simple layout
        {
            const auto shownIn = [&] (layoutstyle::Style style) {
                layoutstyle::setCurrent (style);
                bool shown = false;
                const auto menu = mainUi.getPanelMenuForSnapshot (workspace::Panel::playlist);
                for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                    if (it.getItem().text.startsWith (tr ("Zoom in")) && it.getItem().text.contains ("\tAlt+Shift+" + tr ("wheel")))
                        shown = true;
                return shown;
            };
            const auto simple = shownIn (layoutstyle::Style::simple);
            const auto pattern = shownIn (layoutstyle::Style::pattern);
            check ("Playlist › View › Waveform zoom (LYNX) › Zoom in: Alt+Shift+wheel shown in the Simple layout, not in the Pattern layout", simple && ! pattern);
        }

        // ---- 2. Blood Overdrive's texts
        {
            const auto params = makeEffectSlot (EffectKind::fruityBloodOverdrive).params;
            const auto post = formatEffectParam (EffectKind::fruityBloodOverdrive, 5, 0.3068f, 120.0, params);
            const auto band = formatEffectParam (EffectKind::fruityBloodOverdrive, 0, 0.8813f, 120.0, params);
            check ("Blood Overdrive: Post gain reads as FL's (-0.6932), Pre band 0.8813", post == "-0.6932" && band == "0.8813", post + " / " + band);
        }

        // ---- 3. the F1 sheet's new row, in every language
        {
            const auto& rows = keys::sheet::rows();
            check ("the F1 sheet lists Shift+Alt+wheel in the Playlist",
                   std::any_of (rows.begin(), rows.end(), [] (const keys::sheet::Row& r) { return juce::String (r.gesture) == "Shift+Alt+wheel"; }));
            const auto before = i18n::current();
            juce::StringArray untranslated;
            const char* texts[] = { "Shift+Alt+wheel", "Nudge the selected clips, or the content of the clip under the mouse" };
            for (const auto& language : i18n::languages())
            {
                const juce::String lang (language.id);
                if (lang == "en")
                    continue;
                i18n::apply (lang);
                for (const auto* key : texts)
                    if (tr (key) == juce::String (key) && juce::String (key) != "Shift+Alt+wheel")
                        untranslated.add (lang + ": " + key);
            }
            i18n::apply (before);
            check ("the new texts are translated in every language", untranslated.isEmpty(), untranslated.joinIntoString ("; "));
        }

        closeModals();
        PlaylistComponent::waveZoom = zoomBefore;
        nudging = nudgingBefore;
        layoutstyle::setCurrent (layoutBefore);
        if (! hadLook)
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        wav.deleteFile();
        return result;
#endif
    }
