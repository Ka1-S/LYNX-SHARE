    // Round 190tm (QUEUE 0.1.33 items 91 and 93, FL 2026 live check 12-01): Channel settings › Reload reads a changed file
    // again; the Playlist ▾ menu's Time markers ›; a Playlist key marker leaves the Piano roll alone in Song mode; muted
    // clips without a frame. Through the real components, off screen; no window is opened.
    // Included in the app class of Main.cpp; --round190tmtest <report> [<shot prefix>] and --selftest "round190tm".
    juce::String round190tmCheck (juce::String& log, const juce::String& shots = {})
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
        const auto pumpUntil = [] (int ms, const std::function<bool()>& done) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end && ! done())
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (3);
            }
            return done();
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
        const auto shotScale = (float) juce::jlimit (1.0, 3.0, juce::SystemStats::getEnvironmentVariable ("LYNX_SHOT_SCALE", "1").getDoubleValue());
        const auto shotSuffix = juce::SystemStats::getEnvironmentVariable ("LYNX_SHOT_SUFFIX", "");
        const auto shoot = [&] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            if (shots.isEmpty())
                return;
            const auto picture = c.createComponentSnapshot (area, true, shotScale);
            const juce::File file (shots + "-" + name + shotSuffix + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat().writeImageToStream (picture, stream);
        };
        const auto shootMenu = [&] (const juce::String& name, const juce::PopupMenu& menu) {
            if (shots.isNotEmpty())
                saveMenus (juce::StringArray { name }, std::vector<juce::PopupMenu> { menu }, shots + "-" + name + shotSuffix + ".png");
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);

        // the test WAVs: A a loud saw then silence, B silence then a square (FL's live check used the same two)
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190tm-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
        folder.createDirectory();
        const auto writeWav = [] (const juce::File& file, bool second) {
            file.deleteFile();
            juce::AudioBuffer<float> b (1, 4410);
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const auto t = (double) i / 44100.0;
                const auto firstHalf = i < b.getNumSamples() / 2;
                b.setSample (0, i, ! second ? (firstHalf ? (float) (0.8 * (2.0 * std::fmod (t * 220.0, 1.0) - 1.0)) : 0.0f)
                                            : (firstHalf ? 0.0f : (std::fmod (t * 440.0, 1.0) < 0.5 ? 0.7f : -0.7f)));
            }
            juce::WavAudioFormat wav;
            if (auto out = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (file.createOutputStream().release(), 44100.0, 1, 16, {}, 0)))
                out->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
            return file;
        };
        const auto samplesOf = [] (const SampleData& d) { return std::vector<float> (d.leftData(), d.leftData() + d.frames()); };
        const auto tone = writeWav (folder.getChildFile ("tone 190tm.wav"), false);
        const auto path = tone.getFullPathName();
        std::vector<float> wantA, wantB;
        {
            SampleLibrary scratch;
            if (auto a = scratch.load (path))
                wantA = samplesOf (*a);
            scratch.forget (path);
            const auto other = writeWav (folder.getChildFile ("toneB 190tm.wav"), true);
            if (auto b = scratch.load (other.getFullPathName()))
                wantB = samplesOf (*b);
            scratch.forget (other.getFullPathName());
        }
        check ("the two test sounds differ", ! wantA.empty() && wantA.size() == wantB.size() && wantA != wantB);

        // ---- item 91: Channel settings › Reload (FL 2026, live check 12-01: the file read from disk again, the settings kept)
        {
            AudioEngine engine (false);
            {
                auto song = Song::makeDefault();
                auto& chans = song.channels.edit();
                chans.resize (2);
                for (int k = 0; k < 2; ++k)
                {
                    audioclips::loadSampleInto (chans[(std::size_t) k], path.toStdString(), k == 0 ? "toneR" : "tone");
                    chans[(std::size_t) k].sampler.reverse = k == 0; // (FL's check: Reverse stays on after Reload)
                }
                engine.setSong (std::move (song));
            }
            auto& library = engine.getSampleLibrary();
            settle (40);
            std::weak_ptr<const SampleData> old = library.findLoaded (path);
            check ("Reload: the channels play the file's first sound", ! old.expired() && samplesOf (*old.lock()) == wantA);
            // the control (the menu's way before this round): the library forgets the file and the channel is "edited" with the
            // same path: the rack keeps its sampler instrument, which keeps the first sound
            writeWav (tone, true);
            tone.setLastModificationTime (juce::Time::getCurrentTime() + juce::RelativeTime::seconds (5.0));
            library.forget (path);
            engine.editSong ([p = path.toStdString()] (Song& s) { s.channels.edit()[0].samplePath = p; });
            pumpUntil (1500, [&] { engine.dispatchPendingMessages(); return old.expired(); });
            check ("control: the old way (forget, the same path) leaves the rack on the first sound", ! old.expired());
            writeWav (tone, false);
            tone.setLastModificationTime (juce::Time::getCurrentTime() + juce::RelativeTime::seconds (6.0));
            library.forget (path);
            const auto before = engine.getSong().channels[0];
            const auto undoBefore = engine.canUndo();
            auto frame = makeChannelFrame (engine, 0, 0);
            frame->setSize (frame->getWidth() > 0 ? frame->getWidth() : 700, frame->getHeight() > 0 ? frame->getHeight() : 720);
            samplerPageTurn (*frame, "show", 0.0);
            frame->createComponentSnapshot (frame->getLocalBounds());
            ui::WaveformCache::getInstance()->waitUntilIdle (8000);
            settle (40);
            shoot (*frame, frame->getLocalBounds(), "reload-before");

            // the file changes on disk (FL's check: same name, new audio), then Reload from the waveform menu
            writeWav (tone, true);
            tone.setLastModificationTime (juce::Time::getCurrentTime() + juce::RelativeTime::seconds (8.0));
            {
                // (the menu's own items hold the sample they act on, e.g. "Copy audio to clipboard": it goes after the click)
                const auto menu = samplerWaveMenu (*frame);
                const auto* reload = menu.has_value() ? find (*menu, tr ("Reload")) : nullptr;
                check ("Reload: FL's first item of the waveform menu, enabled", reload != nullptr && reload->isEnabled && menu.has_value() && rows (*menu)[0] == tr ("Reload"));
                if (menu.has_value())
                    shootMenu ("reload-menu", *menu);
                if (reload != nullptr && reload->action != nullptr)
                    reload->action();
            }
            settle (60);
            const auto now = library.findLoaded (path);
            check ("Reload: the file is read again: the channel plays its new sound", now != nullptr && samplesOf (*now) == wantB);
            const auto& after = engine.getSong().channels[0];
            check ("Reload: the channel's settings are kept (Reverse on, the same file)", after.sampler.reverse && after.samplePath == before.samplePath
                                                                                          && after.volume == before.volume && after.name == before.name);
            check ("Reload: no undo step (FL's Reload is not an edit)", engine.canUndo() == undoBefore);
            frame->createComponentSnapshot (frame->getLocalBounds());
            ui::WaveformCache::getInstance()->waitUntilIdle (8000);
            settle (40);
            shoot (*frame, frame->getLocalBounds(), "reload-after");
            check ("Reload: the page shows the new sound", samplerPageQuery (*frame, "waveHint").isNotEmpty());
            frame.reset();
            // with the page gone nothing but the rack can hold the first sound: the rack built the channels anew (before
            // round 190tm the rack kept the sampler instrument, and with it the old audio, for good)
            const auto released = pumpUntil (5000, [&] { engine.dispatchPendingMessages(); return old.expired(); });
            check ("Reload: the channels let the old audio go (a new sampler instrument in the rack)", released);
            library.forget (path);
        }

        // ---- the Playlist (items 93: the ▾ menu's Time markers, the Song mode Piano roll, muted clips)
        writeWav (tone, false);
        tone.setLastModificationTime (juce::Time::getCurrentTime() + juce::RelativeTime::seconds (10.0));
        AudioEngine offline (false);
        {
            auto song = Song::makeDefault();
            auto& chans = song.channels.edit();
            chans.resize (3);
            audioclips::loadSampleInto (chans[0], path.toStdString(), "toneR");
            audioclips::loadSampleInto (chans[1], path.toStdString(), "tone");
            chans[2] = ChannelDef {};
            chans[2].instrument = InstrumentKind::audioClip;
            audioclips::loadSampleInto (chans[2], path.toStdString(), "tone audio");
            chans[2].instrument = InstrumentKind::audioClip;
            song.patterns.clear();
            for (int pi = 0; pi < 2; ++pi)
            {
                Pattern p;
                p.name = "Pattern " + std::to_string (pi + 1);
                for (int k = 0; k < 8; ++k)
                {
                    Note n;
                    n.channel = pi;
                    n.key = 60 + 2 * k;
                    n.start = k * ppq / 2;
                    n.length = ppq / 2;
                    p.notes.push_back (n);
                }
                song.patterns.push_back (p);
            }
            song.currentPattern = 0;
            Automation a;
            a.name = "toneR - Pitch";
            a.target = { AutomationTargetKind::channelParam, 0, 0, channelPitchParam };
            a.points.edit() = { { 0, 0.2f, 0.0f }, { 2 * ppq, 0.8f, 0.0f }, { 4 * ppq, 0.4f, 0.0f } };
            song.automations.clear();
            song.automations.push_back (a);
            const auto bar = song.barTicks();
            song.playlist.clear();
            const auto clip = [&song, bar] (ClipKind kind, int pattern, int channel, int track, int atBar, bool muted) {
                Clip c;
                c.kind = kind;
                c.pattern = kind == ClipKind::pattern ? pattern : 0;
                c.channel = kind == ClipKind::audio ? channel : -1;
                c.automation = kind == ClipKind::automation ? 0 : -1;
                c.track = track;
                c.start = atBar * bar;
                c.length = bar;
                c.muted = muted;
                song.playlist.push_back (c);
            };
            // FL's live check project (t190tm.flp): each kind unmuted then muted, a current and another pattern
            clip (ClipKind::pattern, 0, -1, 0, 0, false);
            clip (ClipKind::pattern, 0, -1, 0, 1, true);
            clip (ClipKind::pattern, 1, -1, 1, 0, true);
            clip (ClipKind::pattern, 1, -1, 1, 1, false);
            clip (ClipKind::audio, 0, 2, 2, 0, false);
            clip (ClipKind::audio, 0, 2, 2, 1, true);
            clip (ClipKind::automation, 0, -1, 3, 0, false);
            clip (ClipKind::automation, 0, -1, 3, 1, true);
            clip (ClipKind::pattern, 0, -1, 4, 2, false);
            if (song.playlistTracks.size() < 8)
                song.playlistTracks.resize (8);
            keyregions::State d;
            d.kind = keyregions::State::key;
            d.value = { 2, keyregions::minorScale() };
            keyregions::addKeyMarker (song.markers(), 0, d);
            keyregions::State f;
            f.kind = keyregions::State::key;
            f.value = { 6, keyregions::majorScale() };
            keyregions::addKeyMarker (song.markers(), 2 * bar, f);
            offline.setSong (std::move (song));
        }
        MainComponent mainUi (offline, false);
        mainUi.setSize (1600, 900);
        closeModals();
        auto& pl = mainUi.getPlaylistForSnapshot();
        pl.setBounds (0, 0, 1400, 700);
        settle (40);
        const auto bar = offline.getSong().barTicks();

        // ---- item 93: FL's Playlist ▾ › Time markers (FL 2026, live check 190ti raw/a10 and 190tm raw/f19: Edit, Tools, View,
        // Snap, Select, Group, Zoom, Time markers, Picker panel ...), the ruler menu's submenu
        {
            const auto panel = mainUi.getPanelMenuForSnapshot (workspace::Panel::playlist);
            const auto list = rows (panel);
            const auto zoom = list.indexOf (tr ("Zoom")), markersAt = list.indexOf (tr ("Time markers"));
            check ("▾ menu: Time markers right after Zoom (FL's place)", zoom >= 0 && markersAt == zoom + 1, list.joinIntoString (" | "));
            const auto* sub = find (panel, tr ("Time markers"));
            const auto ruler = pl.rulerMenu (300);
            const auto* rulerSub = find (ruler, tr ("Time markers"));
            check ("▾ menu: Time markers is a submenu", sub != nullptr && sub->subMenu != nullptr && sub->isEnabled);
            if (sub != nullptr && sub->subMenu != nullptr && rulerSub != nullptr && rulerSub->subMenu != nullptr)
            {
                shootMenu ("playlist-menu", panel);
                shootMenu ("playlist-menu-time-markers", *sub->subMenu);
                const auto mine = rows (*sub->subMenu);
                check ("▾ menu: the same Time markers items as the ruler's (FL's ten, then LYNX's tempo change)", mine == rows (*rulerSub->subMenu), mine.joinIntoString (" | "));
                const juce::StringArray fl { tr ("Add one..."), tr ("Add auto"), tr ("Add two..."), tr ("Add one every"), tr ("Add jump to next bar"),
                                             tr ("Add time signature change..."), tr ("Add key marker"), tr ("Place loop"), tr ("Delete"),
                                             tr ("Change to marker loop") };
                juce::StringArray firstTen;
                for (int k = 0; k < fl.size() && k < mine.size(); ++k)
                    firstTen.add (mine[k]);
                check ("▾ menu: FL 2026's Time markers order", firstTen == fl, firstTen.joinIntoString (" | "));
                // "Add jump to next bar" from the ▾ menu: at the song position (FL: a Marker skip there and a marker a bar on)
                offline.getTransport().songMode.store (true);
                offline.getTransport().positionTicks.store ((double) (2 * bar)); // (offline: no audio thread applies a seek; inside the song)
                settle (30);
                const auto again = mainUi.getPanelMenuForSnapshot (workspace::Panel::playlist);
                const auto* tm = find (again, tr ("Time markers"));
                const auto* jump = tm != nullptr && tm->subMenu != nullptr ? find (*tm->subMenu, tr ("Add jump to next bar")) : nullptr;
                if (jump != nullptr && jump->action != nullptr)
                    jump->action();
                settle (30);
                const auto& ms = offline.getSong().markers();
                const auto skip = std::find_if (ms.begin(), ms.end(), [] (const Marker& m) { return m.action == Marker::markerSkip; });
                check ("▾ menu: Add jump to next bar puts FL's skip at the song position", skip != ms.end() && skip->tick == 2 * bar,
                       skip != ms.end() ? juce::String (skip->tick) + " (bar " + juce::String (bar) + ")" : juce::String ("none"));
                offline.undo();
                settle (30);
                offline.getTransport().songMode.store (false);
                offline.getTransport().positionTicks.store (0.0);
            }
        }

        // ---- item 93: a Playlist key marker in Song mode leaves the Piano roll alone (FL 2026, live check 12-01: Pattern 1
        // under "F# Major (Ionian)" opened in the Piano roll in Song mode: its rows the editor's own, Black notes and
        // Automatic; no Playlist marker in its ruler)
        {
            auto& pr = mainUi.getPianoRollForSnapshot();
            offline.getTransport().songMode.store (true);
            offline.getTransport().positionTicks.store ((double) (2 * bar));
            settle (40);
            const auto under = keyregions::stateAt (offline.getSong().markers(), 2 * bar);
            const auto mine = pr.scaleDegreesAt (0);
            // the same Piano roll with no Playlist key marker at all
            const auto saved = offline.getSong().markers();
            offline.editSong ([] (Song& s) { s.markers().erase (std::remove_if (s.markers().begin(), s.markers().end(), [] (const Marker& m) { return keyregions::isKeyMarker (m); }), s.markers().end()); });
            settle (30);
            const auto without = pr.scaleDegreesAt (0);
            offline.undo();
            settle (30);
            check ("Song mode: the Playlist's F# Major marker is in force at the clip", under.kind == keyregions::State::key && under.value.root == 6);
            check ("Song mode: the Piano roll's scale is its own, as without Playlist key markers (FL)", mine.root == without.root && mine.steps == without.steps
                                                                                                         && offline.getSong().markers() == saved);
            if (shots.isNotEmpty())
            {
                mainUi.setSize (1600, 900);
                pr.setBounds (0, 0, 1200, 640);
                pr.repaint();
                settle (60);
                shoot (pr, pr.getLocalBounds(), "pianoroll-song-mode");
            }
            offline.getTransport().songMode.store (false);
            offline.getTransport().positionTicks.store (0.0);
        }

        // ---- item 93: muted clips as FL 2026 draws them (live check 12-01, raw/f05 / f21 at 100 %): no frame around a muted
        // clip (LYNX drew its outline over the veil, light on the current pattern's clips). The selection keeps its frame.
        {
            pl.setBounds (0, 0, 1400, 700);
            pl.setViewForSnapshot (240.0, 0, 0);
            pl.setTrackHeightsForTest ({ 0, 1, 2, 3, 4 }, 90);
            pl.selectClipsForSnapshot ({});
            pl.repaint();
            settle (80);
            ui::WaveformCache::getInstance()->waitUntilIdle (8000);
            settle (40);
            const auto image = pl.createComponentSnapshot (pl.getLocalBounds(), true, 1.0f);
            // the left edge of a clip, half way down its body, against a pixel 4 px inside: the muted clips have no frame there
            const auto edge = [&] (int index) {
                const auto r = pl.clipBoundsForSnapshot (index).toFloat();
                const auto y = (int) (r.getY() + r.getHeight() * 0.75f);
                const auto at = image.getPixelAt ((int) r.getX(), y), inside = image.getPixelAt ((int) r.getX() + 4, y);
                return std::abs (at.getBrightness() - inside.getBrightness());
            };
            const auto mutedCurrent = edge (1), mutedOther = edge (2), unmutedCurrent = edge (0);
            log << "     edge contrast: muted current " << mutedCurrent << ", muted other " << mutedOther << ", unmuted current " << unmutedCurrent << "\n";
            check ("muted clips: no frame (FL), the current pattern's muted clip too", mutedCurrent < 0.03f && mutedOther < 0.03f,
                   juce::String (mutedCurrent, 3) + " / " + juce::String (mutedOther, 3));
            check ("unmuted clips keep LYNX's outline (the current pattern's light one)", unmutedCurrent > 0.08f, juce::String (unmutedCurrent, 3));
            shoot (pl, { 0, 0, 1000, 560 }, "muted-clips");
            // a selected muted clip keeps the selection's frame
            pl.selectClipsForSnapshot ({ 1 });
            settle (40);
            const auto selected = pl.createComponentSnapshot (pl.getLocalBounds(), true, 1.0f);
            const auto r = pl.clipBoundsForSnapshot (1).toFloat();
            const auto y = (int) (r.getY() + r.getHeight() * 0.75f);
            const auto contrast = std::abs (selected.getPixelAt ((int) r.getX() + 1, y).getBrightness() - selected.getPixelAt ((int) r.getX() + 5, y).getBrightness());
            check ("a selected muted clip keeps the selection's frame", contrast > 0.08f, juce::String (contrast, 3));
            pl.selectClipsForSnapshot ({});
            settle (20);
        }

        // ---- item 5, issue #361 (FL 2026 live check 12-01, raw/g03..g11): FL's icon row at the strip's foot, above the route
        // arrow: "Enable effect slots / view editors" (click: the insert's effects off / on; right-click: their editors),
        // "Track latency" (FL's latency menu), "Arm disk recording" (the arm, moved there from the header)
        {
            offline.editSong ([] (Song& s) {
                if (s.mixer.size() < 4)
                    s.mixer.resize (4);
                s.mixer[1].effects.clear();
                EffectSlot a, b;
                a.kind = EffectKind::eq;
                b.kind = EffectKind::delay;
                b.enabled = false; // (a slot switched off on its own)
                s.mixer[1].effects.push_back (a);
                s.mixer[1].effects.push_back (b);
                s.mixer[2].effects.clear();
            });
            mainUi.selectTabForSnapshot (3);
            settle (60);
            auto& mixer = mainUi.getMixerForSnapshot();
            auto& strips = mixer.getStripsForSnapshot();
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto press = [&source, &strips] (juce::Point<int> p, juce::ModifierKeys mods) {
                const auto now = juce::Time::getCurrentTime();
                const juce::MouseEvent e (source, p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &strips, &strips, now, p.toFloat(), now, 1, false);
                strips.mouseMove (e);
                strips.mouseDown (e);
                strips.mouseUp (e);
            };
            const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
            for (const auto layout : { mixerlayout::Layout::wide, mixerlayout::Layout::compact, mixerlayout::Layout::wideAlt, mixerlayout::Layout::extraLarge })
            {
                strips.setLayout (layout);
                settle (30);
                const auto fx = strips.effectSlotsIconForSnapshot (1), clock = strips.latencyIconForSnapshot (1), arm = strips.armAreaForSnapshot (1);
                const auto lname = juce::String ((int) layout);
                // (round 190to, FL 2026 raw a12: Extra large splits it: latency and arm under the fader, the plug under the
                // slots' names)
                const auto xl = layout == mixerlayout::Layout::extraLarge;
                check ("#361 layout " + lname + ": FL's icon row (effect slots, latency, arm) top to bottom, under the fader, above the route arrow",
                       ! fx.isEmpty() && (xl ? clock.getY() < arm.getY() && arm.getBottom() < fx.getY() : fx.getY() < clock.getY() && clock.getY() < arm.getY())
                           && juce::jmax (arm.getBottom(), fx.getBottom()) <= strips.getHeight() && juce::jmin (fx.getY(), clock.getY()) > strips.getHeight() / 2,
                       fx.toString() + " / " + clock.toString() + " / " + arm.toString());
                check ("#361 layout " + lname + ": the Master has the icons too", ! strips.effectSlotsIconForSnapshot (0).isEmpty() && ! strips.latencyIconForSnapshot (0).isEmpty());
                if (shots.isNotEmpty())
                {
                    const auto area = juce::Rectangle<int> (0, fx.getY() - 70, juce::jmin (strips.getWidth(), strips.armAreaForSnapshot (3).getRight() + 40), 70 + 3 * 18 + 40)
                                          .getIntersection (strips.getLocalBounds());
                    shoot (strips, area, "mixer-icon-row-" + lname);
                }
            }
            strips.setLayout (mixerlayout::Layout::wide);
            settle (30);
            if (shots.isNotEmpty())
                shoot (strips, strips.getLocalBounds().withWidth (juce::jmin (strips.getWidth(), 900)), "mixer-wide");
            const auto fxOf = [&] { return mixerops::effectsPlaying (offline.getSong(), 1); }; // (round 190to: the insert's switch)
            const auto fx = strips.effectSlotsIconForSnapshot (1).getCentre();
            check ("#361: insert 1's effects play (its icon lit)", fxOf());
            press (fx, left);
            settle (20);
            check ("#361: a click on the icon switches the insert's effects off (the Effects panel's FX switch, one state)", ! fxOf());
            check ("#361: one undo step", offline.canUndo());
            press (fx, left);
            settle (20);
            check ("#361: a second click switches them on", fxOf());
            offline.undo();
            settle (20);
            check ("#361: undo switches them off again", ! fxOf());
            offline.undo();
            settle (20);
            const auto& back = offline.getSong().mixer[1].effects;
            check ("#361: undo again: the slots as they were (the second one off on its own)", back.size() == 2 && back[0].enabled && ! back[1].enabled);
            // an empty insert: nothing to switch (FL 2026: no change, no History step; round 190to a07)
            press (strips.effectSlotsIconForSnapshot (2).getCentre(), left);
            settle (20);
            check ("#361: an empty insert's icon changes nothing", offline.getSong().mixer[2].effects.empty() && offline.getSong().mixer[2].effectsOn);
            // the clock: FL's latency menu (a menu, no window; dismissed here)
            press (strips.latencyIconForSnapshot (1).getCentre(), left);
            settle (40);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (20);
            check ("#361: the latency menu leaves the project as it was", offline.getSong().mixer[1].latencyMs == 0.0f);
            // the arm in FL's place: a click there arms the insert
            press (strips.armAreaForSnapshot (2).getCentre(), left);
            settle (30);
            const auto armed = offline.isInsertArmed (2);
            closeModals();
            if (armed)
                offline.setInsertArmed (2, false);
            check ("#361: the arm under the clock arms the insert (FL's \"Arm disk recording\")", armed);
        }

        closeModals();
        layoutstyle::setCurrent (layoutBefore);
        folder.deleteRecursively();
        return result;
#endif
    }
