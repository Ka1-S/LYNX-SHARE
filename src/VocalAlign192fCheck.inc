    // Round 192f (issue #550): "Align to a lead vocal..." (core/VocalAlign.h, ui/VocalAlignDialog). Included in the app class
    // of Main.cpp; --round192ftest <report> [<shot prefix>] and --selftest "round192f". No audio device, no network; the
    // voices are made here, written to the temp folder and removed.
    //  1. the clip menu has the item after Level the clip...;
    //  2. the window picks the lead, aligns at once on a worker and says per layer what it does;
    //  3. Listen plays the song with either version and leaves the song exactly as it was, without an undo step;
    //  4. a marked part keeps its own timing; Tightness 0 % moves words less than 100 %;
    //  5. Apply writes warp markers, one undo step takes everything back;
    //     The real window: Space, Enter and Esc with a slider focused; a lead whose channel plays other clips too;
    //  6. a live session: Listen is off, clips changed by others are measured again;
    //  7. with LYNX_VALIGN_VOICES=<folder> and shots: pictures with real voices. Shots in every language at three sizes.
    juce::String round192fCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (as round190xy)\n";
        juce::ignoreUnused (check, shots);
        return result;
#else
        const auto shot = [&shots] (juce::Component& c, const juce::String& name) {
            if (shots.isNotEmpty())
                savePng (lynx::shot::snapshot (c), shots + "-" + name + ".png");
        };
        const bool hadLook = &juce::LookAndFeel::getDefaultLookAndFeel() == &lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);

        // a sung line: syllables of a pulse train through two resonances that differ per syllable, some with a hiss first
        const double rate = 44100.0, seconds = 16.0;
        struct Syllable { double at, length, f1, f2, level; bool hiss; };
        std::vector<Syllable> line;
        {
            juce::Random r (192);
            for (double t = 0.6; t < 14.8;)
            {
                for (int k = 0, n = 5 + r.nextInt (4); k < n && t < 14.8; ++k)
                {
                    const auto length = 0.14 + 0.26 * r.nextDouble();
                    line.push_back ({ t, length, 300.0 + 500.0 * r.nextDouble(), 900.0 + 1500.0 * r.nextDouble(), 0.4 + 0.6 * r.nextDouble(), r.nextInt (3) == 0 });
                    t += length + 0.03 + 0.10 * r.nextDouble();
                }
                t += 0.45 + 0.4 * r.nextDouble();
            }
        }
        std::vector<juce::File> files;
        const auto sing = [&] (double hz, const std::function<double (double)>& timing, int seed) {
            juce::AudioBuffer<float> buffer (1, (int) (rate * seconds));
            buffer.clear();
            juce::Random noise (seed);
            for (const auto& s : line)
            {
                const auto from = timing (s.at), to = timing (s.at + s.length);
                double phase = 0.0, a1 = 0.0, a2 = 0.0, b1 = 0.0, b2 = 0.0;
                const auto w1 = juce::MathConstants<double>::twoPi * s.f1 / rate, w2 = juce::MathConstants<double>::twoPi * s.f2 / rate;
                constexpr double r1 = 0.985, r2 = 0.975;
                for (int i = std::max (0, (int) (from * rate)); i < std::min (buffer.getNumSamples(), (int) (to * rate)); ++i)
                {
                    const auto t = i / rate - from;
                    phase += hz * (1.0 + 0.01 * std::sin (34.0 * t)) / rate;
                    const auto pulse = phase >= 1.0 ? 1.0 : 0.0;
                    phase -= std::floor (phase);
                    const auto hiss = s.hiss && t < 0.06;
                    const auto in = hiss ? 0.0 : pulse;
                    const auto y1 = in + 2.0 * r1 * std::cos (w1) * a1 - r1 * r1 * a2, y2 = in + 2.0 * r2 * std::cos (w2) * b1 - r2 * r2 * b2;
                    a2 = a1; a1 = y1; b2 = b1; b1 = y2;
                    const auto edge = std::min ({ 1.0, t / 0.012, (to - from - t) / 0.04 });
                    buffer.addSample (0, i, (float) (std::max (0.0, edge) * s.level * (hiss ? 0.10 * (noise.nextDouble() - 0.5) : 0.05 * (y1 + 0.6 * y2))));
                }
            }
            files.push_back (juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-192f-voice", ".wav", false));
            juce::WavAudioFormat format;
            if (auto out = std::unique_ptr<juce::AudioFormatWriter> (format.createWriterFor (files.back().createOutputStream().release(), rate, 1, 24, {}, 0)))
                out->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        };
        sing (220.0, [] (double t) { return t; }, 1);
        sing (221.5, [] (double t) { return t + 0.09 + 0.05 * std::sin (1.1 * t); }, 2);
        sing (277.0, [] (double t) { return t + 0.06 * std::sin (0.8 * t + 1.0); }, 3);
        sing (330.0, [] (double t) { return t - 0.05 + 0.04 * std::sin (1.7 * t); }, 4);

        AudioEngine eng (false);
        {
            auto song = Song::makeDefault();
            const char* names[] { "Lead vocal", "Double", "Harmony high", "Harmony low", "Ad-lib (reversed)" };
            song.playlistTracks.resize (std::max<std::size_t> (song.playlistTracks.size(), 6));
            for (int k = 0; k < 5; ++k)
            {
                song.channels.push_back ({});
                auto& ch = song.channels.back();
                ch.name = names[k];
                ch.instrument = InstrumentKind::audioClip;
                ch.samplePath = files[(std::size_t) std::min (k, 3)].getFullPathName().toStdString();
                ch.sampler.reverse = k == 4;
                Clip c;
                c.kind = ClipKind::audio;
                c.channel = (int) song.channels.size() - 1;
                c.track = k;
                c.start = 4 * ppq;
                c.length = (std::int64_t) std::llround (seconds * song.bpm / 60.0 * ppq);
                c.uid = (std::uint64_t) (0x192f0 + k);
                song.playlist.push_back (c);
            }
            // "Harmony low" was stretched by hand already
            auto& warped = song.channels[song.channels.size() - 2].sampler;
            warped.stretchBeats = (float) (seconds * song.bpm / 60.0);
            warped.keepPitch = true;
            eng.setSong (std::move (song));
        }
        eng.dispatchPendingMessages();
        const auto first = (int) eng.getSong().playlist.size() - 5;
        const std::vector<int> clips { first + 1, first + 2, first + 3, first + 4 };
        const auto stateOf = [&] {
            juce::String s;
            const auto& song = eng.getSong();
            for (const auto& c : song.playlist)
                s << c.start << "," << c.length << "," << c.offset << "," << c.channel << "," << c.stretch << ";";
            for (const auto& ch : song.channels)
                s << (int) ch.sampler.warp.size() << "," << ch.sampler.stretchBeats << "," << (int) ch.sampler.keepPitch << ";";
            return s << song.channels.size() << (song.mode == PlayMode::song ? "s" : "p");
        };
        const auto untouched = stateOf();
        const auto channelOf = [&] (int k) -> const ChannelDef& { return eng.getSong().channels[(std::size_t) eng.getSong().playlist[(std::size_t) (first + k)].channel]; };

        // ---- 1. the clip menu
        {
            MainComponent mainUi (eng, false);
            mainUi.setSize (1600, 900);
            const auto menu = mainUi.getPlaylistForSnapshot().getClipMenuForSnapshot (first + 1);
            juce::StringArray texts;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                texts.add (it.getItem().text.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&"));
            const auto level = texts.indexOf (tr ("Level the clip...")), align = texts.indexOf (tr ("Align to a lead vocal..."));
            check ("the clip menu: Align to a lead vocal... right after Level the clip...", level >= 0 && align == level + 1, juce::String (level) + " " + juce::String (align));
        }

        // ---- 2. the window
        if (auto panel = ui::vocalaligndlg::makePanel (eng, clips))
        {
            using namespace ui::vocalaligndlg;
            shot (*panel, "analysing");
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            check ("the worker measures the layers", waitForAnalysis (*panel, 120000), juce::String (juce::Time::getMillisecondCounterHiRes() - t0, 0) + " ms");
            check ("it starts with the lead's track", (int) controlValue (*panel, "lead") == 0 && layerCount (*panel) == 4);
            for (int k = 0; k < layerCount (*panel); ++k)
                log << "     layer " << k << ": " << statusOf (*panel, k) << "\n";
            check ("the double is said to be late, the reversed one why it stays", statusOf (*panel, 0).isNotEmpty() && statusOf (*panel, 3) == tr ("It plays backwards. Turn Reverse off to align it."), statusOf (*panel, 0));
            shot (*panel, "after");
            setControl (*panel, "after", 0.0);
            shot (*panel, "before");
            setControl (*panel, "after", 1.0);
            check ("nothing in the song has changed yet", stateOf() == untouched);

            // ---- 3. Listen
            const auto canUndoBefore = eng.canUndo();
            const auto pump = [&] (int ms) { // (the panel's own timer)
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                while (juce::Time::getMillisecondCounter() < end)
                {
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    juce::Thread::sleep (2);
                }
            };
            setControl (*panel, "listen", 1.0);
            for (int k = 0; k < 200 && channelOf (1).sampler.warp.empty(); ++k)
                pump (50);
            check ("Listen: the song has the aligned double", ! channelOf (1).sampler.warp.empty(), juce::String ((int) channelOf (1).sampler.warp.size()) + " markers");
            shot (*panel, "listening");
            setControl (*panel, "after", 0.0);
            for (int k = 0; k < 200 && ! channelOf (1).sampler.warp.empty(); ++k)
                pump (50);
            check ("Before while listening: the double as it was", channelOf (1).sampler.warp.empty());
            setControl (*panel, "after", 1.0);
            setControl (*panel, "listen", 0.0);
            check ("Stop leaves the song exactly as it was, without an undo step", stateOf() == untouched && eng.canUndo() == canUndoBefore);

            // ---- 4. the controls, as the mouse and the window's own timer drive them
            setControl (*panel, "listen", 1.0);
            pump (400);
            setControl (*panel, "most", 60.0);
            check ("Most it may move waits a moment, then measures the song, not the preview", ! waitForAnalysis (*panel, 0));
            for (int k = 0; k < 400 && ! waitForAnalysis (*panel, 0); ++k)
                pump (50);
            check ("a limit under the lateness holds", controlValue (*panel, "moves") > 5.0 && controlValue (*panel, "moves") < 61.0 && stateOf() == untouched, juce::String (controlValue (*panel, "moves"), 1) + " ms");
            setControl (*panel, "most", 300.0);
            waitForAnalysis (*panel, 120000);
            setControl (*panel, "tightness", 100.0);
            const auto tight = controlValue (*panel, "moves");
            setControl (*panel, "tightness", 0.0);
            const auto loose = controlValue (*panel, "moves");
            setControl (*panel, "tightness", 80.0);
            check ("Tightness 0 % moves the words less than 100 %, and still takes the lateness out", loose < tight - 5.0 && loose > 60.0, juce::String (loose, 0) + " / " + juce::String (tight, 0) + " ms");
            const auto drag = [&] (int from, int to, const juce::String& id = "lane1") {
                std::function<juce::Component*(juce::Component&)> find = [&find, &id] (juce::Component& c) -> juce::Component* {
                    for (auto* child : c.getChildren())
                        if (auto* hit = child->getComponentID() == id ? child : find (*child))
                            return hit;
                    return nullptr;
                };
                if (auto* lane = find (*panel))
                {
                    const auto at = [&] (int x) {
                        const auto now = juce::Time::getCurrentTime();
                        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { (float) x, 20.0f }, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, lane, lane, now,
                                                 { (float) from, 20.0f }, now, 1, x != from);
                    };
                    lane->mouseDown (at (from));
                    if (to != from)
                        lane->mouseDrag (at (to));
                    lane->mouseUp (at (to));
                }
            };
            drag (500, 640);
            check ("a drag over a layer marks a part that stays", (int) controlValue (*panel, "kept") == 1);
            shot (*panel, "stays");
            drag (560, 560);
            check ("a click on it frees it", (int) controlValue (*panel, "kept") == 0);
            keepRange (*panel, 1, 9.0, 11.0);
            std::vector<juce::String> langs { "en", "de", "ru", "pt-BR", "ja" };
            if (shots.isNotEmpty()) // (pictures: all of them)
            {
                langs.clear();
                for (const auto& l : i18n::languages())
                    langs.push_back (l.id);
            }
            for (const auto& lang : langs)
            {
                const auto before = i18n::current();
                i18n::apply (lang);
                if (auto p = makePanel (eng, clips))
                {
                    waitForAnalysis (*p, 120000);
                    keepRange (*p, 1, 9.0, 11.0);
                    shot (*p, juce::String ("980-") + lang);
                    p->setSize (890, 440); // (a 1366 x 768 screen at 150 %)
                    shot (*p, juce::String ("150-") + lang);
                    p->setSize (760, 420);
                    shot (*p, juce::String ("small-") + lang);
                }
                i18n::apply (before);
            }

            // Listen starts just before the first word (0.6 s into the clips, which start at beat 5), a click in the lead's
            // row from there; Space does what the button does
            const auto clipStart = 4.0 * 60.0 / eng.getSong().bpm;
            const auto wantedPlace = [&] {
                const auto& transport = eng.getTransport();
                const auto pending = transport.seekRequest.load();
                return (pending >= 0.0 ? pending : transport.positionTicks.load()) / (double) ppq * 60.0 / eng.getSong().bpm - clipStart;
            };
            panel->setSize (980, 620);
            check ("Space listens", panel->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)) && controlValue (*panel, "listen") > 0.5);
            for (int k = 0; k < 200 && channelOf (1).sampler.warp.empty(); ++k)
                pump (50);
            check ("from just before the first word", wantedPlace() > 0.05 && wantedPlace() < 0.6, juce::String (wantedPlace(), 2) + " s into the clips");
            shot (*panel, "listening");
            check ("Space stops", panel->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)) && controlValue (*panel, "listen") < 0.5 && stateOf() == untouched);
            drag (600, 600, "lane-1");
            for (int k = 0; k < 200 && channelOf (1).sampler.warp.empty(); ++k)
                pump (50);
            check ("a click in the lead's row plays from there", controlValue (*panel, "listen") > 0.5 && wantedPlace() > 5.0 && wantedPlace() < 11.0, juce::String (wantedPlace(), 2) + " s into the clips");
            setControl (*panel, "listen", 0.0);

            // ---- 5. Apply: the lead of this song plays at its own speed; it follows the tempo too unless told not to
            check ("letting the lead follow the tempo is offered, and on", controlValue (*panel, "follow") == 1.0);
            setControl (*panel, "follow", 0.0);
            shot (*panel, "lead-stays-behind");
            setControl (*panel, "follow", 1.0);
            const auto a0 = juce::Time::getMillisecondCounterHiRes();
            check ("Apply", applyPanel (*panel, 120000), juce::String (juce::Time::getMillisecondCounterHiRes() - a0, 0) + " ms");
            for (int k = 1; k <= 3; ++k)
                check ("layer " + juce::String (k) + " has markers", channelOf (k).sampler.warp.size() >= 3 && channelOf (k).sampler.keepPitch, juce::String ((int) channelOf (k).sampler.warp.size()));
            check ("the lead follows the tempo, unwarped; the reversed clip is untouched", channelOf (0).sampler.warp.empty() && channelOf (0).sampler.stretchBeats > 0.0f && channelOf (0).sampler.keepPitch
                                                                                              && channelOf (4).sampler.warp.empty() && channelOf (4).sampler.stretchBeats == 0.0f);
            eng.undo();
            check ("one undo step takes it all back", stateOf() == untouched);
        }
        else
            check ("the window opens", false);

        // ---- the real window, and its keys as they arrive from the system, with a slider focused as after a Tab
        const auto pumpFor = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto windowNow = [] { return dynamic_cast<juce::DialogWindow*> (juce::Component::getCurrentlyModalComponent()); };
        for (const auto key : { juce::KeyPress::escapeKey, juce::KeyPress::returnKey })
        {
            const auto name = juce::String (key == juce::KeyPress::returnKey ? "Enter" : "Esc");
            ui::vocalaligndlg::open (eng, clips);
            auto* window = windowNow();
            check (name + ": the real window opens", window != nullptr && window->getName().startsWith (ui::vocalaligndlg::title()) && window->getPeer() != nullptr);
            if (window == nullptr || window->getPeer() == nullptr)
                break;
            auto& panel = *window->getContentComponent();
            for (int k = 0; k < 400 && ! ui::vocalaligndlg::waitForAnalysis (panel, 0); ++k)
                pumpFor (50);
            if (shots.isNotEmpty())
                pumpFor (4000); // (time for a picture of the screen)
            std::function<juce::Slider*(juce::Component&)> firstSlider = [&firstSlider] (juce::Component& c) -> juce::Slider* {
                for (auto* child : c.getChildren())
                    if (auto* hit = dynamic_cast<juce::Slider*> (child) != nullptr ? dynamic_cast<juce::Slider*> (child) : firstSlider (*child))
                        return hit;
                return nullptr;
            };
            auto* slider = firstSlider (panel);
            window->toFront (true);
            pumpFor (100);
            if (slider != nullptr)
                slider->grabKeyboardFocus();
            pumpFor (50);
            check (name + ": a slider has the focus", slider != nullptr && slider->hasKeyboardFocus (true));
            const auto press = [&] (int code, juce::juce_wchar text) { window->getPeer()->handleKeyPress (juce::KeyPress (code, juce::ModifierKeys(), text)); };
            const auto tight = ui::vocalaligndlg::controlValue (panel, "tightness");
            press (juce::KeyPress::spaceKey, ' ');
            const auto on = ui::vocalaligndlg::controlValue (panel, "listen") > 0.5;
            press (juce::KeyPress::spaceKey, ' ');
            check (name + ": Space listens and stops while a slider has the focus", on && ui::vocalaligndlg::controlValue (panel, "listen") < 0.5 && ui::vocalaligndlg::controlValue (panel, "tightness") == tight);
            check (name + ": the song is untouched so far", stateOf() == untouched);
            const juce::Component::SafePointer<juce::DialogWindow> alive (window);
            press (key, key == juce::KeyPress::returnKey ? '\r' : (juce::juce_wchar) 27);
            for (int k = 0; k < 400 && alive != nullptr; ++k)
                pumpFor (50);
            check (name + ": the window closed", alive == nullptr && windowNow() == nullptr);
            if (key == juce::KeyPress::escapeKey)
                check ("Esc cancels: nothing changed", stateOf() == untouched);
            else
            {
                check ("Enter applies", ! channelOf (1).sampler.warp.empty());
                eng.undo();
                check ("and one undo step takes it back", stateOf() == untouched);
            }
        }

        // ---- the same keys right after it opened: nobody clicked or pressed Tab, the window's frame has the focus
        {
            ui::vocalaligndlg::open (eng, clips);
            const juce::Component::SafePointer<juce::DialogWindow> window (windowNow());
            if (window != nullptr && window->getPeer() != nullptr)
            {
                auto& panel = *window->getContentComponent();
                for (int k = 0; k < 400 && ! ui::vocalaligndlg::waitForAnalysis (panel, 0); ++k)
                    pumpFor (50);
                const auto press = [&] (int code, juce::juce_wchar text) { window->getPeer()->handleKeyPress (juce::KeyPress (code, juce::ModifierKeys(), text)); };
                press (juce::KeyPress::spaceKey, ' ');
                const auto on = ui::vocalaligndlg::controlValue (panel, "listen") > 0.5;
                press (juce::KeyPress::spaceKey, ' ');
                check ("right after opening: Space listens and stops", on && ui::vocalaligndlg::controlValue (panel, "listen") < 0.5 && stateOf() == untouched);
                press (juce::KeyPress::returnKey, '\r');
                for (int k = 0; k < 400 && window != nullptr; ++k)
                    pumpFor (50);
            }
            check ("right after opening: Enter applies", window == nullptr && ! channelOf (1).sampler.warp.empty());
            eng.undo();
            check ("and is undone", stateOf() == untouched);
        }

        // ---- a layer 400 ms late: with the limit the window starts with (300 ms) its row says that it may be further off
        eng.editSong ([&] (Song& s) { s.playlist[(std::size_t) (first + 2)].start += (std::int64_t) std::llround (0.4 * s.bpm / 60.0 * ppq); });
        if (auto panel = ui::vocalaligndlg::makePanel (eng, clips))
        {
            using namespace ui::vocalaligndlg;
            const auto says = [&] (int k) { return statusOf (*panel, k).contains (tr ("It may be further off: raise \"Most it may move\".")); };
            waitForAnalysis (*panel, 120000);
            check ("the limit starts at 300 ms, and only the layer 400 ms late says that it may be further off",
                   controlValue (*panel, "most") == 300.0 && ! says (0) && says (1) && ! says (2) && ! says (3), statusOf (*panel, 1));
            shot (*panel, "limit");
            panel->setSize (890, 440);
            shot (*panel, "limit-150");
            // no row cuts its text, in any language, at three sizes
            const auto wholeEverywhere = [&] {
                juce::String cut;
                const auto was = i18n::current();
                for (const auto& l : i18n::languages())
                {
                    i18n::apply (l.id);
                    for (const auto& [w, h] : { std::pair { 980, 620 }, std::pair { 890, 440 }, std::pair { 760, 420 } })
                    {
                        panel->setSize (w + 1, h); // (so that it lays out again)
                        panel->setSize (w, h);
                        if (controlValue (*panel, "cut") > 0.0)
                            cut << l.id << " " << w << "  ";
                    }
                }
                i18n::apply (was);
                return cut;
            };
            const auto cutLate = wholeEverywhere();
            check ("the notice is whole in every language", cutLate.isEmpty(), cutLate);
            setControl (*panel, "most", 50.0); // (every layer at its limit)
            waitForAnalysis (*panel, 120000);
            const auto cutAll = wholeEverywhere();
            check ("and with every layer at its limit", says (0) && says (1) && cutAll.isEmpty(), cutAll);
            panel->setSize (980, 620);
            setControl (*panel, "most", 1000.0);
            waitForAnalysis (*panel, 120000);
            check ("with 1000 ms it lines up and says so", ! says (1), statusOf (*panel, 1));
        }
        eng.undo();
        check ("the late layer undone", stateOf() == untouched);

        // ---- sync points
        if (auto panel = ui::vocalaligndlg::makePanel (eng, clips))
        {
            using namespace ui::vocalaligndlg;
            const auto clipStart = 4.0 * 60.0 / eng.getSong().bpm;
            const auto pump = [&] (int ms) { // (the panel's own timer)
                const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                while (juce::Time::getMillisecondCounter() < end)
                {
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    juce::Thread::sleep (2);
                }
            };
            const auto mouse = [&] (const juce::String& id, double fromX, double toX) {
                std::function<juce::Component*(juce::Component&)> find = [&find, &id] (juce::Component& c) -> juce::Component* {
                    for (auto* child : c.getChildren())
                        if (auto* hit = child->getComponentID() == id ? child : find (*child))
                            return hit;
                    return nullptr;
                };
                if (auto* lane = find (*panel))
                {
                    const auto at = [&] (double x) {
                        const auto now = juce::Time::getCurrentTime();
                        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { (float) x, 30.0f }, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, lane, lane, now,
                                                 { (float) fromX, 30.0f }, now, 1, std::abs (x - fromX) >= 1.0);
                    };
                    lane->mouseDown (at (fromX));
                    if (std::abs (toX - fromX) >= 1.0)
                        for (int k = 1; k <= 4; ++k)
                            lane->mouseDrag (at (fromX + (toX - fromX) * k / 4.0));
                    lane->mouseUp (at (toX));
                }
                waitForAnalysis (*panel, 30000);
            };
            const auto x = [&] (double s) { return pictureX (*panel, s); };
            const auto key = [&] (int code, int mods = 0) {
                const auto taken = panel->keyPressed (juce::KeyPress (code, juce::ModifierKeys (mods), 0));
                waitForAnalysis (*panel, 30000);
                return taken;
            };
            const auto points = [&] (int k) { return syncPoints (*panel, k); };
            const auto ms = [] (double s) { return juce::String (s * 1000.0, 1) + " ms"; };
            const auto closeTxt = tr ("Too close to a sync point."), staysTxt = tr ("No sync point here: this part stays where it is.");
            waitForAnalysis (*panel, 120000);
            const auto movesBefore = controlValue (*panel, "moves");
            const auto othersBefore = statusOf (*panel, 1) + statusOf (*panel, 2);

            const auto place = clipStart + 7.0;
            const auto id = addSyncPoint (*panel, 0, place);
            check ("a sync point nobody moved is hollow and changes nothing", id != 0 && points (0).size() == 1 && ! points (0)[0].set && std::abs (points (0)[0].shown - place) < 0.001
                                                                                  && std::abs (controlValue (*panel, "moves") - movesBefore) < 1.0e-9 && points (1).empty());
            shot (*panel, "sync-new");
            const auto first_ = points (0)[0];
            mouse ("lane0", x (first_.shown), x (first_.shown + 0.15));
            auto p = points (0)[0];
            check ("dragged, it is set, and the layer plays that word at the lead's place", p.set && std::abs (p.take - first_.take - 0.15) < 0.03 && std::abs (p.lead - first_.lead) < 1.0e-9 && std::abs (p.plays - p.take) < 0.0005
                                                                                               && std::abs (p.shown - p.lead) < 0.001, "moved " + ms (p.take - first_.take) + ", off by " + ms (p.plays - p.take));
            check ("the other layers stay as they were", statusOf (*panel, 1) + statusOf (*panel, 2) == othersBefore);
            shot (*panel, "sync-set");
            setControl (*panel, "after", 0.0);
            shot (*panel, "sync-set-before-view");
            setControl (*panel, "after", 1.0);
            const auto at0 = points (0)[0].take;
            key (juce::KeyPress::rightKey);
            key (juce::KeyPress::rightKey, juce::ModifierKeys::shiftModifier);
            check ("the arrow keys move it by 10 ms, with Shift by 1 ms", std::abs (points (0)[0].take - at0 - 0.011) < 1.0e-6, ms (points (0)[0].take - at0));

            // stopped at a neighbour, with the reason in the row
            const auto second = addSyncPoint (*panel, 0, points (0)[0].lead + 1.0);
            const auto s0 = points (0)[1].shown;
            mouse ("lane0", x (s0), x (s0 - 3.0));
            const auto a = points (0)[0], b = points (0)[1];
            check ("a point stops before its neighbour, and the row says why", second != 0 && b.set && b.take > a.take + (b.lead - a.lead) / 2.0 && statusOf (*panel, 0).contains (closeTxt) && std::abs (b.plays - b.take) < 0.0005
                                                                                   && std::abs (points (0)[0].plays - a.take) < 0.0005, statusOf (*panel, 0));
            shot (*panel, "sync-stopped");
            check ("no second point right beside one", addSyncPoint (*panel, 0, a.lead + 0.01) == 0 && points (0).size() == 2);

            // Ctrl+Z, one change at a time; Del
            const auto undo = [&] { key ('z', juce::ModifierKeys::commandModifier); };
            undo();
            check ("Ctrl+Z takes back the last move", points (0).size() == 2 && ! points (0)[1].set);
            undo();
            undo();
            undo();
            check ("and those before it", points (0).size() == 1 && points (0)[0].set && std::abs (points (0)[0].take - at0) < 1.0e-9);
            undo();
            undo();
            check ("back to none: the words are where they were", points (0).empty() && std::abs (controlValue (*panel, "moves") - movesBefore) < 1.0e-9);
            addSyncPoint (*panel, 0, place);
            check ("Del removes the chosen one", key (juce::KeyPress::deleteKey) && points (0).empty());

            // a part that stays
            keepRange (*panel, 1, clipStart + 9.0, clipStart + 11.0);
            check ("no point in a part that stays, and the row says so", addSyncPoint (*panel, 1, clipStart + 10.0) == 0 && points (1).empty() && statusOf (*panel, 1).contains (staysTxt), statusOf (*panel, 1));
            shot (*panel, "sync-refused");

            // from the lead's row: one per layer; its end there can be dragged too
            const auto all = addSyncPoint (*panel, -1, clipStart + 5.0);
            check ("a point from the lead's row stands in every layer that is aligned", all != 0 && points (0).size() == 1 && points (1).size() == 1 && points (2).size() == 1 && points (3).empty()
                                                                                             && ! points (0)[0].set && std::abs (points (2)[0].lead - clipStart - 5.0) < 1.0e-9);
            mouse ("lane2", x (points (2)[0].shown), x (points (2)[0].shown + 0.08));
            check ("moved in one layer, the others leave it alone", points (2)[0].set && ! points (0)[0].set && ! points (1)[0].set && std::abs (points (2)[0].plays - points (2)[0].take) < 0.0005);
            shot (*panel, "sync-lead");
            mouse ("lane-1", x (points (2)[0].lead), x (points (2)[0].lead + 0.1));
            check ("its end in the lead's row moves too", std::abs (points (2)[0].lead - clipStart - 5.1) < 0.03 && points (2)[0].set && ! points (0)[0].set && std::abs (points (2)[0].plays - points (2)[0].take) < 0.0005, ms (points (2)[0].lead - clipStart));
            const auto own = addSyncPoint (*panel, 0, place);
            const auto ownLead = points (0)[1].lead;
            mouse ("lane-1", x (ownLead), x (ownLead + 0.06));
            check ("a point made in a layer can be set from the lead's end", own != 0 && points (0)[1].set && points (0)[1].lead > ownLead + 0.03 && std::abs (points (0)[1].plays - points (0)[1].take) < 0.0005);

            // texts: whole in every language, the two hints on two lines
            juce::String cut;
            for (const auto& l : i18n::languages())
            {
                const auto was = i18n::current();
                i18n::apply (l.id);
                addSyncPoint (*panel, 1, clipStart + 10.0); // (refused, in this language)
                for (const auto& [w, h] : { std::pair { 980, 620 }, std::pair { 890, 440 }, std::pair { 760, 420 } })
                {
                    panel->setSize (w + 1, h);
                    panel->setSize (w, h);
                    if (controlValue (*panel, "cut") > 0.0 || (w > 800 && controlValue (*panel, "hintLines") > 2.1))
                        cut << l.id << " " << w << "  ";
                    if (shots.isNotEmpty() && w < 980)
                        shot (*panel, "sync-" + juce::String (w) + "-" + l.id);
                    else if (shots.isNotEmpty())
                        shot (*panel, "sync-980-" + juce::String (l.id));
                }
                i18n::apply (was);
            }
            check ("the hints take two lines and no row is cut, in every language", cut.isEmpty(), cut);
            panel->setSize (980, 620);

            // Listen plays it without opening anything again; Apply writes the marker there
            const auto held_ = points (0)[1];
            const auto markerAt = [&] (double lead_, double take) { // what the applied layer plays at `lead_`, against the untouched one at `take`
                const auto& s = eng.getSong();
                const auto& c = s.playlist[(std::size_t) (first + 1)];
                const auto sample = eng.getSampleLibrary().load (lynx::utf8text::toJuce (s.channels[(std::size_t) c.channel].samplePath));
                vocalalign::Timing t;
                return vocalalign::timingOf (s, first + 1, sample, t) ? t.fileAt (lead_) - take : 1.0e9;
            };
            const auto fileTake = markerAt (held_.take, 0.0);
            setControl (*panel, "listen", 1.0);
            for (int k = 0; k < 400 && channelOf (1).sampler.warp.empty(); ++k)
                pump (20);
            check ("Listen plays it", std::abs (markerAt (held_.lead, fileTake)) < 0.002, ms (markerAt (held_.lead, fileTake)));
            mouse ("lane0", x (points (0)[1].shown), x (points (0)[1].shown + 0.05));
            const auto later = points (0)[1];
            for (int k = 0; k < 400 && std::abs (markerAt (later.lead, fileTake + later.take - held_.take)) > 0.002; ++k)
                pump (20);
            check ("and where it was moved to, while the song plays", std::abs (markerAt (later.lead, fileTake + later.take - held_.take)) < 0.002, ms (markerAt (later.lead, fileTake + later.take - held_.take)));
            setControl (*panel, "listen", 0.0);
            check ("Listen off: the song is untouched", stateOf() == untouched);
            check ("Apply", applyPanel (*panel, 60000));
            check ("the applied layer plays the word at the lead's place", std::abs (markerAt (later.lead, fileTake + later.take - held_.take)) < 0.002, ms (markerAt (later.lead, fileTake + later.take - held_.take)));
        }
        if (auto panel = ui::vocalaligndlg::makePanel (eng, clips))
        {
            ui::vocalaligndlg::waitForAnalysis (*panel, 120000);
            check ("opened again, no point is shown", ui::vocalaligndlg::syncPoints (*panel, 0).empty() && ui::vocalaligndlg::syncPoints (*panel, 1).empty() && ui::vocalaligndlg::syncPoints (*panel, 2).empty());
        }
        eng.undo();
        check ("one undo takes it all back", stateOf() == untouched);

        // ---- Esc while it still measures, and while Apply still works: the window goes, the song stays as it was
        for (const auto applying : { false, true })
        {
            const auto name = juce::String (applying ? "Esc during Apply" : "Esc while measuring");
            ui::vocalaligndlg::open (eng, clips);
            const juce::Component::SafePointer<juce::DialogWindow> window (windowNow());
            if (window == nullptr || window->getPeer() == nullptr)
            {
                check (name + ": the real window opens", false);
                break;
            }
            for (int k = 0; k < 400 && applying && ! ui::vocalaligndlg::waitForAnalysis (*window->getContentComponent(), 0); ++k)
                pumpFor (50);
            if (applying)
                window->getPeer()->handleKeyPress (juce::KeyPress (juce::KeyPress::returnKey, juce::ModifierKeys(), '\r'));
            window->getPeer()->handleKeyPress (juce::KeyPress (juce::KeyPress::escapeKey, juce::ModifierKeys(), (juce::juce_wchar) 27));
            for (int k = 0; k < 400 && window != nullptr; ++k)
                pumpFor (20);
            pumpFor (200);
            check (name + ": closed, nothing changed", window == nullptr && windowNow() == nullptr && stateOf() == untouched);
        }

        // ---- the lead's channel also plays a clip later on and one on another track: they keep their own speed
        {
            eng.editSong ([&] (Song& s) {
                auto later = s.playlist[(std::size_t) first];
                later.start += 64 * ppq;
                later.uid = 0x192e0;
                auto elsewhere = later;
                elsewhere.track = 5;
                elsewhere.uid = 0x192e1;
                s.playlist.push_back (later);
                s.playlist.push_back (elsewhere);
            });
            const auto leadChannel = eng.getSong().playlist[(std::size_t) first].channel;
            const auto before = eng.getSong().channels[(std::size_t) leadChannel].sampler;
            if (auto panel = ui::vocalaligndlg::makePanel (eng, clips))
            {
                ui::vocalaligndlg::waitForAnalysis (*panel, 120000);
                check ("a lead on a shared channel: following is offered", ui::vocalaligndlg::controlValue (*panel, "follow") == 1.0 && ui::vocalaligndlg::applyPanel (*panel, 120000));
                const auto& song = eng.getSong();
                const auto clipWith = [&] (std::uint64_t uid) -> const Clip& { return *std::find_if (song.playlist.begin(), song.playlist.end(), [uid] (const Clip& c) { return c.uid == uid; }); };
                const auto& leadNow = clipWith (0x192f0);
                check ("the lead beside the layers follows the tempo on a channel of its own", leadNow.channel != leadChannel && song.channels[(std::size_t) leadNow.channel].sampler.stretchBeats > 0.0f);
                check ("the lead's other clips keep their channel and their own speed", clipWith (0x192e0).channel == leadChannel && clipWith (0x192e1).channel == leadChannel
                                                                                            && song.channels[(std::size_t) leadChannel].sampler == before);
                eng.undo();
            }
            eng.undo();
            check ("undone", stateOf() == untouched);
        }

        // ---- 6. a live session: no preview, and what others changed meanwhile is measured again
        eng.setSessionHistory (true);
        if (auto panel = ui::vocalaligndlg::makePanel (eng, clips))
        {
            using namespace ui::vocalaligndlg;
            waitForAnalysis (*panel, 120000);
            shot (*panel, "session");
            const auto start = eng.getSong().playlist[(std::size_t) (first + 1)].start;
            eng.editSong ([&] (Song& s) { s.playlist[(std::size_t) (first + 1)].start += ppq / 8; }, false);
            check ("a clip moved meanwhile: Apply measures again instead", ! applyPanel (*panel, 0) && channelOf (1).sampler.warp.empty());
            waitForAnalysis (*panel, 120000);
            check ("and the next Apply works", applyPanel (*panel, 120000) && ! channelOf (1).sampler.warp.empty() && std::abs (eng.getSong().playlist[(std::size_t) (first + 1)].start - start) < ppq);
        }
        eng.setSessionHistory (false);

        // ---- 7. real voices for the pictures (a folder with guide.wav and dub.wav; not in the tree)
        if (const auto folder = juce::SystemStats::getEnvironmentVariable ("LYNX_VALIGN_VOICES", {}); folder.isNotEmpty() && shots.isNotEmpty())
        {
            eng.editSong ([&] (Song& s) {
                const char* names[] { "Lead vocal", "Double", "Double, later", "Double, earlier" };
                s.playlist.pop_back(); // (the reversed one)
                for (int k = 0; k < 4; ++k)
                {
                    auto& c = s.playlist[(std::size_t) (first + k)];
                    auto& ch = s.channels[(std::size_t) c.channel];
                    ch.name = names[k];
                    ch.samplePath = juce::File (folder).getChildFile (k == 0 ? "guide.wav" : "dub.wav").getFullPathName().toStdString();
                    ch.sampler = {};
                    c.start = 4 * ppq + (k == 2 ? ppq / 6 : k == 3 ? -ppq / 6 : 0);
                }
            });
            const std::vector<int> three { first + 1, first + 2, first + 3 };
            if (auto panel = ui::vocalaligndlg::makePanel (eng, three))
            {
                using namespace ui::vocalaligndlg;
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                waitForAnalysis (*panel, 120000);
                log << "     real voices: 3 layers of 16 s measured in " << juce::String (juce::Time::getMillisecondCounterHiRes() - t0, 0) << " ms\n";
                for (int k = 0; k < layerCount (*panel); ++k)
                    log << "     real layer " << k << ": " << statusOf (*panel, k) << "\n";
                for (const auto& [w, h, name] : { std::tuple { 980, 620, "voices" }, std::tuple { 760, 450, "voices-small" } })
                {
                    panel->setSize (w, h);
                    shot (*panel, juce::String (name) + "-after");
                    setControl (*panel, "after", 0.0);
                    shot (*panel, juce::String (name) + "-before");
                    setControl (*panel, "after", 1.0);
                }
                panel->setSize (980, 620);
                keepRange (*panel, 1, 8.0, 10.5);
                shot (*panel, "voices-stays");
            }
        }

        for (const auto& f : files)
            f.deleteFile();
        layoutstyle::setCurrent (layoutBefore);
        if (! hadLook)
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return result;
#endif
    }
