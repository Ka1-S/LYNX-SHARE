    // Round 190vk (issue #398): Diptych, LYNX's stereo dimension chorus (core/Diptych.h), in the real app.
    //  1. the live engine on a stand-in device plays a held chord on insert 1 through Diptych: the sides open wide (the
    //     side carries the effect), the mono sum keeps the dry level (the full cross-mix), no NaN; the editor's live meters
    //     are published (input peak, the compander's gain, the LFO moving); the same chord with the slot switched off has
    //     no side at all;
    //  2. a project saves and loads it ("diptych", every parameter), the copy for 0.1.32 turns it into a switched-off
    //     Utility with one loss line naming it;
    //  3. the Mixer's effect menu lists it under LYNX SHARE (the Add menu's folder groups) and the effect entries; the
    //     presets bank (each mode, "80s vocal", "Wide guitar");
    //  4. its native editor builds and paints at 100 % and 150 % (the two sweeps, the In / Out meter, the compander meter);
    //     with a shot prefix the two pictures are written.
    // Included in the app class of Main.cpp; --round190vktest <report> [<shot prefix>] and --selftest "round190vk".
    juce::String round190vkCheck (juce::String& log, const juce::String& shotPrefix = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        namespace d = diptych;
        constexpr double rate = 44100.0;

        // ---- 1. the live engine: a held chord through insert 1
        const auto chordSong = [] (bool on) {
            Song s;
            s.bpm = 120.0;
            s.mixer = Song::defaultMixer (2);
            ChannelDef c;
            c.name = "Synth";
            c.instrument = InstrumentKind::synth;
            c.mixerTrack = 1;
            c.volume = 0.5f;
            s.channels.push_back (c);
            auto fx = makeEffectSlot (EffectKind::diptych);
            fx.enabled = on;
            s.mixer[1].effects.push_back (fx);
            auto& p = s.patterns.emplace_back();
            for (const auto k : { 57, 60, 64 })
            {
                Note n;
                n.channel = 0;
                n.start = 0;
                n.length = 4 * ppq;
                n.key = k;
                n.velocity = 0.6f;
                p.notes.push_back (n);
            }
            s.mode = PlayMode::pattern;
            s.currentPattern = 0;
            return s;
        };
        struct Taken
        {
            std::vector<float> l, r;
            std::array<float, 4> meters {}; // in peak, compander dB, LFO at two reads
            bool ok = false;
        };
        const auto play = [&] (bool on) {
            Taken t;
            std::mutex lock;
            bool capture = false;
            AudioEngine live (false);
            const auto error = live.openStandInDevice (rate, 256, [&] (const juce::AudioBuffer<float>& b) {
                const std::lock_guard<std::mutex> g (lock);
                if (capture)
                    for (int i = 0; i < b.getNumSamples(); ++i)
                    {
                        t.l.push_back (b.getReadPointer (0)[i]);
                        t.r.push_back (b.getReadPointer (1)[i]);
                    }
            });
            if (error.isNotEmpty())
            {
                check ("the stand-in device opens", false, error);
                return t;
            }
            const auto settle = [&live] (int ms) {
                const auto start = juce::Time::getMillisecondCounter();
                while (juce::Time::getMillisecondCounter() - start < (juce::uint32) ms)
                {
                    live.timerCallbackForTests();
                    juce::Thread::sleep (5);
                }
            };
            const auto frames = [&] {
                const std::lock_guard<std::mutex> g (lock);
                return t.l.size();
            };
            live.setSong (chordSong (on));
            settle (300);
            {
                const std::lock_guard<std::mutex> g (lock);
                capture = true;
            }
            live.play();
            const auto start = juce::Time::getMillisecondCounter();
            const auto meter = [&live] (int o) {
                const auto* times = live.getProcessTimes();
                const auto key = (std::size_t) (1 * maxEffectSlots + 0) * ProcessTimes::meterOutputs + (std::size_t) o;
                return times != nullptr && key < times->effectMeters.size() ? times->effectMeters[key].load() : 0.0f;
            };
            bool firstRead = false;
            while (frames() < (std::size_t) (1.6 * rate) && juce::Time::getMillisecondCounter() - start < 120000)
            {
                settle (2);
                if (! firstRead && frames() > (std::size_t) (0.8 * rate))
                {
                    t.meters[2] = meter (7);
                    firstRead = true;
                }
            }
            t.meters[0] = meter (2);
            t.meters[1] = meter (5);
            t.meters[3] = meter (7);
            t.ok = frames() >= (std::size_t) (1.6 * rate);
            live.stop();
            live.closeStandInDevice();
            const std::lock_guard<std::mutex> g (lock);
            capture = false;
            return t;
        };
        const auto midSide = [] (const Taken& t, double& mid, double& side, bool& finite) {
            mid = side = 0.0;
            finite = true;
            const auto a = (std::size_t) (0.4 * rate), b = std::min (t.l.size(), (std::size_t) (1.5 * rate));
            for (auto i = a; i < b; ++i)
            {
                const double m = 0.5 * (t.l[i] + t.r[i]), s = 0.5 * (t.l[i] - t.r[i]);
                mid += m * m;
                side += s * s;
                finite = finite && std::isfinite (t.l[i]) && std::isfinite (t.r[i]);
            }
            const auto n = (double) std::max<std::size_t> (1, b > a ? b - a : 1);
            mid = 10.0 * std::log10 (mid / n + 1.0e-30);
            side = 10.0 * std::log10 (side / n + 1.0e-30);
        };
        const auto wet = play (true), dry = play (false);
        check ("the live engine played both runs", wet.ok && dry.ok);
        if (wet.ok && dry.ok)
        {
            double wm = 0.0, ws = 0.0, dm = 0.0, ds = 0.0;
            bool wf = true, df = true;
            midSide (wet, wm, ws, wf);
            midSide (dry, dm, ds, df);
            log << "     mid / side, Diptych on: " << juce::String (wm, 1) << " / " << juce::String (ws, 1) << " dB; off: " << juce::String (dm, 1)
                << " / " << juce::String (ds, 1) << " dB\n";
            check ("no NaN or inf in the output", wf && df);
            check ("the chord sounds", dm > -60.0, juce::String (dm, 1) + " dB");
            check ("Diptych opens the sides (side within 15 dB of the mid)", ws > wm - 15.0, juce::String (ws - wm, 1) + " dB");
            check ("switched off, the chord has no side", ds < dm - 80.0, juce::String (ds - dm, 1) + " dB");
            check ("the mono sum keeps the dry level (full cross-mix)", std::abs (wm - dm) < 1.0, juce::String (wm - dm, 2) + " dB");
            log << "     meters: input peak " << juce::String (wet.meters[0], 3) << ", compander " << juce::String (wet.meters[1], 1) << " dB, LFO "
                << juce::String (wet.meters[2], 4) << " -> " << juce::String (wet.meters[3], 4) << "\n";
            check ("the editor's meters are published: input peak", wet.meters[0] > 0.001f);
            check ("... the compander's gain (within its +-24 dB)", wet.meters[1] != 0.0f && std::abs (wet.meters[1]) <= 24.0f);
            check ("... and the LFO moving", wet.meters[2] != wet.meters[3] && wet.meters[3] >= 0.0f && wet.meters[3] < 1.0f);
        }

        // ---- 2. the project file and the copy for 0.1.32
        {
            auto song = chordSong (true);
            auto& fx = song.mixer[1].effects[0];
            fx.params[(std::size_t) d::mode] = d::modeValue (5);
            fx.params[(std::size_t) d::input] = d::inputValue (6.0);
            fx.params[(std::size_t) d::inputMode] = 1.0f;
            fx.params[(std::size_t) d::cross] = 0.37f;
            const auto json = ProjectFile::toJson (song);
            juce::String error;
            const auto back = ProjectFile::fromJson (json, error);
            const auto* again = back && back->mixer.size() > 1 && ! back->mixer[1].effects.empty() ? &back->mixer[1].effects[0] : nullptr;
            check ("a project saves and loads Diptych", json.contains ("\"diptych\"") && again != nullptr && again->kind == EffectKind::diptych, error);
            if (again != nullptr)
            {
                bool same = true;
                for (int k = 0; k < d::count; ++k)
                    same = same && again->params[(std::size_t) k] == fx.params[(std::size_t) k];
                check ("... with every parameter", same);
            }
            const auto copy = olderlynx::forRelease (song, "0.1.32");
            bool named = false;
            for (const auto& l : copy.lost)
                named = named || juce::String (l.text).startsWith ("Diptych");
            check ("the copy for 0.1.32 has no Diptych (a switched-off Utility) and names it", copy.ok && ! copy.json.contains ("\"diptych\"") && named);
        }

        // ---- 3. the menus and the presets
        {
            AudioEngine offline (false);
            int found = 0;
            for (const auto& e : quickpick::effectEntries (offline, true))
                if (e.key == "lynx:fx:Diptych")
                    found += e.available && e.folder == 0 && ! e.flPlugin ? 1 : 100;
            check ("the effect entries list Diptych once, as LYNX's own", found == 1);
            juce::PopupMenu menu;
            quickpick::addFolderGroups (menu, offline, std::function<void (EffectSlot)> ([] (EffectSlot) {}));
            juce::StringArray where;
            std::function<void (const juce::PopupMenu&, const juce::String&)> walk = [&] (const juce::PopupMenu& m, const juce::String& path) {
                juce::String heading;
                for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
                {
                    const auto& item = it.getItem();
                    if (item.isSectionHeader)
                        heading = item.text;
                    if (item.subMenu != nullptr)
                        walk (*item.subMenu, path + item.text + " > ");
                    else if (item.text == "Diptych")
                        where.add (path + (heading.isNotEmpty() ? "[" + heading + "] " : juce::String()) + item.text);
                }
            };
            walk (menu, {});
            log << "     Add menu: " << where.joinIntoString (" | ") << "\n";
            check ("the Mixer's Add menu lists Diptych under LYNX SHARE", where.size() == 1 && where[0].contains (plugincatalog::lynxCategory));
            const auto& bank = presets::factory (EffectKind::diptych);
            bool resolved = bank.size() == 9;
            for (const auto& preset : bank)
            {
                std::vector<std::string> unresolved;
                presets::apply (EffectKind::diptych, preset, 120.0, &unresolved);
                resolved = resolved && unresolved.empty();
            }
            check ("the presets: each mode, 80s vocal and Wide guitar, every value resolved", resolved, juce::String ((int) bank.size()));
        }

        // ---- 4. the editor at 100 % and 150 %
        {
            AudioEngine offline (false);
            Song song;
            song.mixer.resize (2);
            song.mixer[0].name = "Master";
            song.mixer[1].name = "Insert 1";
            song.mixer[1].effects.push_back (makeEffectSlot (EffectKind::diptych));
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            setNativeEditorDemo (true);
            for (const auto scale : { 1.0f, 1.5f })
            {
                auto editor = makeNativeEffectEditor (offline, 1, 0, scale, 0);
                const auto ok = editor != nullptr && editor->getWidth() >= (int) (600 * scale) && editor->getHeight() >= (int) (280 * scale);
                check ("the editor builds at " + juce::String ((int) (scale * 100)) + " %",
                       ok, editor != nullptr ? juce::String (editor->getWidth()) + " x " + juce::String (editor->getHeight()) : juce::String ("none"));
                if (editor == nullptr)
                    continue;
                const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
                check ("... and paints", image.isValid());
                if (shotPrefix.isNotEmpty())
                {
                    const auto file = shotPrefix + (scale > 1.0f ? "-diptych@150.png" : "-diptych.png");
                    savePng (image, file);
                    log << "     shot " << file << "\n";
                }
            }
            setNativeEditorDemo (false);
        }
        return result;
    }
