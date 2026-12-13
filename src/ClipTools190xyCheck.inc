    // Round 190xy (issue #367): the audio clip tools "Tame sibilance..." and "Level the clip..." (core/ClipTools.h,
    // ui/ClipToolsDialog). Included in the app class of Main.cpp; --round190xytest <report> [<shot prefix>] and
    // --selftest "round190xy". No audio device, no network; the take is a WAV written to the temp folder and removed.
    //  1. the audio clip menu: both items in the LYNX extras column after Clip envelope, enabled on an audio clip;
    //  2. Tame sibilance: the panel opens at once and measures on a worker (the message thread stays free), finds the
    //     esses of the take, re-plans from the controls, Apply writes dips into the clip's volume envelope (shown) in
    //     one undo step;
    //  3. Level the clip: the target starts at the clip's loudness, a higher one raises the clip volume (the envelope
    //     only turns down) and rides the quiet phrase up, one undo step;
    //  4. Cancel stops the worker; the real dialog window opens modal, fits the screen, and closes with nothing left;
    //  5. the new texts are translated in every language; in German and Russian (the longest) the panels fit (shots).
    juce::String round190xyCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&"); };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        juce::ignoreUnused (check, plain, shots);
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
        const auto shot = [&shots] (juce::Component& c, const juce::String& name) {
            if (shots.isNotEmpty())
                savePng (lynx::shot::snapshot (c), shots + "-" + name + ".png");
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const bool hadLook = &juce::LookAndFeel::getDefaultLookAndFeel() == &lookAndFeel;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        closeModals();

        // the take: 8 s at 44.1 kHz, a voiced tone in four phrases (two at −26 dBFS, two at −12), six esses where the
        // voice stops for them (5…8 kHz noise, 6…12 dB under the vowel), quiet hiss everywhere
        const double rate = 44100.0, seconds = 8.0;
        const std::pair<double, double> esses[] { { 0.9, 1.02 }, { 1.7, 1.78 }, { 3.1, 3.24 }, { 4.4, 4.5 }, { 5.8, 5.9 }, { 7.0, 7.13 } };
        struct Phrase { double a, b, db; };
        const Phrase phrases[] { { 0.3, 1.9, -26.0 }, { 2.3, 3.9, -12.0 }, { 4.2, 5.4, -26.0 }, { 5.6, 7.6, -12.0 } };
        const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-190xy-take", ".wav", false);
        {
            juce::AudioBuffer<float> buffer (1, (int) (rate * seconds));
            juce::Random noise (190);
            double phase = 0.0;
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto t = i / rate;
                float v = (noise.nextFloat() - 0.5f) * 0.001f;
                auto inEss = false;
                for (const auto& [a, b] : esses)
                    inEss = inEss || (t >= a && t < b);
                for (const auto& p : phrases)
                    if (t >= p.a && t < p.b && ! inEss)
                    {
                        phase += 140.0 / rate;
                        float s = 0.0f;
                        for (int h = 1; h <= 16; ++h)
                            s += (float) (std::sin (juce::MathConstants<double>::twoPi * phase * h) / (h * h));
                        v += (float) std::pow (10.0, p.db / 20.0) * 1.2f * s;
                    }
                buffer.setSample (0, i, v);
            }
            for (const auto& [a, b] : esses)
            {
                double y1 = 0.0, y2 = 0.0; // a resonant band pass round 6.5 kHz on white noise
                const auto w = juce::MathConstants<double>::twoPi * 6500.0 / rate, r = 0.93;
                double level = 0.0;
                for (const auto& p : phrases)
                    if (a >= p.a && a < p.b)
                        level = std::pow (10.0, (p.db + 4.0) / 20.0);
                for (int i = (int) (a * rate); i < (int) (b * rate); ++i)
                {
                    const auto y = (noise.nextFloat() - 0.5) + 2.0 * r * std::cos (w) * y1 - r * r * y2;
                    y2 = y1;
                    y1 = y;
                    const auto edge = std::min ({ 1.0, (i - a * rate) / (0.004 * rate), (b * rate - i) / (0.004 * rate) });
                    buffer.addSample (0, i, (float) (edge * level * 0.25 * y));
                }
            }
            juce::WavAudioFormat format;
            if (auto out = std::unique_ptr<juce::AudioFormatWriter> (format.createWriterFor (wav.createOutputStream().release(), rate, 1, 24, {}, 0)))
                out->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        }
        check ("the take is written", wav.existsAsFile(), wav.getFullPathName());

        AudioEngine eng (false);
        {
            auto song = Song::makeDefault();
            song.channels.push_back ({});
            song.channels.back().name = "Vocal take";
            song.channels.back().instrument = InstrumentKind::audioClip;
            song.channels.back().samplePath = wav.getFullPathName().toStdString();
            Clip c;
            c.kind = ClipKind::audio;
            c.channel = (int) song.channels.size() - 1;
            c.track = 1;
            c.start = 4 * ppq;
            c.length = (std::int64_t) std::llround (seconds * song.bpm / 60.0 * ppq); // (the whole file at the song tempo)
            c.uid = 0x190f;
            song.playlist.push_back (c);
            eng.setSong (std::move (song));
        }
        eng.dispatchPendingMessages();
        MainComponent mainUi (eng, false);
        mainUi.setSize (1600, 900);
        mainUi.setVisible (true);
        mainUi.showPanelsForSnapshot ({ workspace::Panel::playlist });
        mainUi.resized();
        auto& playlist = mainUi.getPlaylistForSnapshot();
        const auto index = (int) eng.getSong().playlist.size() - 1;
        const auto tickOf = [&] (double s) { return s * eng.getSong().bpm / 60.0 * ppq; }; // (clip ticks: offset 0)
        const auto envelopeDbAt = [&] (double s) {
            const auto& song = eng.getSong();
            const auto* e = clipenv::of (song, song.playlist[(std::size_t) index]);
            return e == nullptr ? 0.0f : 20.0f * std::log10 (std::max (1.0e-6f, clipenv::gainAt (*e, tickOf (s))));
        };

        // ---- 1. the clip menu
        {
            const auto menu = playlist.getClipMenuForSnapshot (index);
            juce::StringArray texts;
            std::vector<bool> enabled;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                texts.add (plain (it.getItem().text));
                enabled.push_back (it.getItem().isEnabled);
            }
            const auto envelope = texts.indexOf (tr ("Clip envelope")), tame = texts.indexOf (tr ("Tame sibilance...")), level = texts.indexOf (tr ("Level the clip..."));
            check ("the clip menu: Tame sibilance... and Level the clip... right after Clip envelope", envelope >= 0 && tame == envelope + 1 && level == tame + 1,
                   juce::String (envelope) + " " + juce::String (tame) + " " + juce::String (level));
            check ("both enabled on an audio clip", tame >= 0 && level >= 0 && enabled[(std::size_t) tame] && enabled[(std::size_t) level]);
            check ("both after the LYNX extras header", texts.indexOf (tr ("LYNX extras")) >= 0 && texts.indexOf (tr ("LYNX extras")) < tame);
            if (shots.isNotEmpty())
                savePng (columnMenuImage (menu), shots + "-clip-menu.png");
        }

        // ---- 2. Tame sibilance
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            auto panel = ui::cliptoolsdlg::makePanel (eng, index, ui::cliptoolsdlg::Tool::sibilance, false);
            const auto openMs = juce::Time::getMillisecondCounterHiRes() - t0;
            check ("the panel opens", panel != nullptr);
            if (panel != nullptr)
            {
                check ("it opens at once: the measuring runs on a worker thread", openMs < 250.0, juce::String (openMs, 1) + " ms");
                const auto measured = ui::cliptoolsdlg::waitForAnalysis (*panel, 30000);
                const auto totalMs = juce::Time::getMillisecondCounterHiRes() - t0;
                check ("the worker measures the clip", measured, juce::String (totalMs, 1) + " ms for " + juce::String (seconds, 0) + " s of audio");
                const auto found = ui::cliptoolsdlg::planSize (*panel);
                check ("the six esses are found", found == 6, juce::String (found) + "; " + ui::cliptoolsdlg::summaryOf (*panel));
                check ("the defaults: sensitivity 50, depth 6 dB, attack 5 ms, release 40 ms",
                       ui::cliptoolsdlg::controlValue (*panel, "sensitivity") == 50.0 && ui::cliptoolsdlg::controlValue (*panel, "depth") == 6.0
                           && ui::cliptoolsdlg::controlValue (*panel, "attack") == 5.0 && ui::cliptoolsdlg::controlValue (*panel, "release") == 40.0);
                shot (*panel, "tame-sibilance");
                const auto r0 = juce::Time::getMillisecondCounterHiRes();
                ui::cliptoolsdlg::setControl (*panel, "sensitivity", 0.0);
                const auto replanMs = juce::Time::getMillisecondCounterHiRes() - r0;
                check ("sensitivity 0 finds no more", ui::cliptoolsdlg::planSize (*panel) <= found, juce::String (ui::cliptoolsdlg::planSize (*panel)));
                check ("a control re-plans on the message thread quickly", replanMs < 100.0, juce::String (replanMs, 2) + " ms");
                ui::cliptoolsdlg::setControl (*panel, "sensitivity", 50.0);
                ui::cliptoolsdlg::setControl (*panel, "depth", 9.0);
                shot (*panel, "tame-sibilance-depth9");
                const auto historyBefore = eng.getSong().clipEnvelopes.size();
                check ("Apply", ui::cliptoolsdlg::applyPanel (*panel));
                eng.dispatchPendingMessages();
                const auto& song = eng.getSong();
                const auto* e = clipenv::of (song, song.playlist[(std::size_t) index]);
                check ("the clip has its volume envelope, shown", e != nullptr && e->shown == clipenv::volumeLane && e->volume.size() >= 6 * 3,
                       e != nullptr ? juce::String ((int) e->volume.size()) + " points" : juce::String ("none"));
                int dipped = 0;
                float deepest = 0.0f;
                for (const auto& [a, b] : esses)
                {
                    const auto db = envelopeDbAt ((a + b) / 2.0);
                    dipped += db < -4.0f ? 1 : 0;
                    deepest = std::min (deepest, db);
                }
                check ("each ess is turned down (4.5 … 9 dB)", dipped == 6 && deepest > -9.2f, juce::String (dipped) + ", deepest " + juce::String (deepest, 2) + " dB");
                check ("the vowels stay at unity", std::abs (envelopeDbAt (0.6)) < 0.15f && std::abs (envelopeDbAt (2.8)) < 0.15f && std::abs (envelopeDbAt (6.5)) < 0.15f,
                       juce::String (envelopeDbAt (0.6), 2) + " / " + juce::String (envelopeDbAt (2.8), 2) + " / " + juce::String (envelopeDbAt (6.5), 2));
                check ("the clip volume is unchanged", std::abs (song.playlist[(std::size_t) index].gain - 1.0f) < 1e-6f);
                if (shots.isNotEmpty())
                {
                    eng.dispatchPendingMessages();
                    mainUi.resized();
                    savePng (lynx::shot::snapshot (mainUi, juce::Rectangle<int> (0, 0, 1600, 420)), shots + "-playlist-dips.png");
                }
                eng.undo();
                eng.dispatchPendingMessages();
                check ("one undo step takes it back", clipenv::activeOf (eng.getSong(), eng.getSong().playlist[(std::size_t) index]) == nullptr
                                                          && eng.getSong().clipEnvelopes.size() <= historyBefore + 0);
            }
        }

        // ---- 3. Level the clip
        {
            auto panel = ui::cliptoolsdlg::makePanel (eng, index, ui::cliptoolsdlg::Tool::level, false);
            check ("the level panel opens", panel != nullptr);
            if (panel != nullptr)
            {
                check ("the level panel measures", ui::cliptoolsdlg::waitForAnalysis (*panel, 30000));
                const auto target = ui::cliptoolsdlg::controlValue (*panel, "target");
                check ("the target starts at the clip's loudness", target < -12.0 && target > -30.0, juce::String (target, 1) + " LUFS");
                check ("the defaults: range 6 dB, smoothing 400 ms",
                       ui::cliptoolsdlg::controlValue (*panel, "range") == 6.0 && ui::cliptoolsdlg::controlValue (*panel, "smoothing") == 400.0);
                shot (*panel, "level-the-clip");
                ui::cliptoolsdlg::setControl (*panel, "target", -14.0);
                ui::cliptoolsdlg::setControl (*panel, "range", 12.0);
                check ("the summary names the boost into the clip volume", ui::cliptoolsdlg::summaryOf (*panel).contains ("+"), ui::cliptoolsdlg::summaryOf (*panel));
                shot (*panel, "level-the-clip-target14");
                check ("Apply (level)", ui::cliptoolsdlg::applyPanel (*panel));
                eng.dispatchPendingMessages();
                const auto& clip = eng.getSong().playlist[(std::size_t) index];
                const auto clipDb = 20.0f * std::log10 (clip.gain);
                // the quiet phrases (−26) ride up more than the loud ones (−12): their total gain is higher
                const auto quiet = clipDb + envelopeDbAt (1.3), loud = clipDb + envelopeDbAt (3.5);
                check ("the clip volume went up (the envelope only turns down)", clipDb > 0.5f, juce::String (clipDb, 2) + " dB");
                check ("the quiet phrase is raised more than the loud one", quiet - loud > 6.0f,
                       "quiet " + juce::String (quiet, 2) + " dB, loud " + juce::String (loud, 2) + " dB");
                check ("the envelope never goes over unity", envelopeDbAt (1.3) <= 0.01f && envelopeDbAt (3.5) <= 0.01f);
                if (shots.isNotEmpty())
                {
                    mainUi.resized();
                    savePng (lynx::shot::snapshot (mainUi, juce::Rectangle<int> (0, 0, 1600, 420)), shots + "-playlist-ride.png");
                }
                eng.undo();
                eng.dispatchPendingMessages();
                check ("one undo step takes the ride and the clip volume back", std::abs (eng.getSong().playlist[(std::size_t) index].gain - 1.0f) < 1e-6f
                                                                                    && clipenv::activeOf (eng.getSong(), eng.getSong().playlist[(std::size_t) index]) == nullptr);
            }
        }

        // ---- 4. Cancel, and the real window
        {
            auto panel = ui::cliptoolsdlg::makePanel (eng, index, ui::cliptoolsdlg::Tool::sibilance, false);
            if (panel != nullptr)
            {
                ui::cliptoolsdlg::cancelPanel (*panel);
                check ("after Cancel nothing is measured and Apply does nothing", ui::cliptoolsdlg::planSize (*panel) == 0 && ! ui::cliptoolsdlg::applyPanel (*panel));
            }
            const auto modalsBefore = juce::ModalComponentManager::getInstance()->getNumModalComponents();
            for (const auto tool : { ui::cliptoolsdlg::Tool::sibilance, ui::cliptoolsdlg::Tool::level })
                for (int pass = 0; pass < 2; ++pass)
                {
                    const auto t0 = juce::Time::getMillisecondCounterHiRes();
                    ui::cliptoolsdlg::open (eng, index, tool);
                    const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
                    auto* window = dynamic_cast<juce::DialogWindow*> (juce::Component::getCurrentlyModalComponent());
                    const auto name = ui::cliptoolsdlg::titleOf (tool);
                    check (name + ": the window opens modal (" + juce::String (pass + 1) + ")", window != nullptr && window->getName().startsWith (name),
                           window != nullptr ? window->getName() : juce::String ("none"));
                    if (window != nullptr)
                    {
                        const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                                              ? juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea
                                              : juce::Rectangle<int> (0, 0, 1366, 768);
                        const auto size = window->getBounds();
                        check (name + ": it fits a 1366 x 768 screen and the display", size.getWidth() <= 1366 && size.getHeight() <= 740 && size.getHeight() <= area.getHeight(),
                               juce::String (size.getWidth()) + " x " + juce::String (size.getHeight()) + ", " + juce::String (ms, 1) + " ms");
                        log << "     window " << name << " pass " << (pass + 1) << ": " << size.getWidth() << " x " << size.getHeight() << ", opened in " << juce::String (ms, 1) << " ms\n";
                        if (pass == 1 && shots.isNotEmpty())
                        {
                            settle (300); // (the worker measures; its result arrives on the timer)
                            if (auto* content = window->getContentComponent())
                                shot (*content, tool == ui::cliptoolsdlg::Tool::sibilance ? "window-tame-sibilance" : "window-level-the-clip");
                        }
                        window->exitModalState (0); // (Cancel / Escape: the window and its worker go)
                    }
                    settle (60);
                }
            check ("no window is left behind", juce::ModalComponentManager::getInstance()->getNumModalComponents() <= modalsBefore,
                   juce::String (juce::ModalComponentManager::getInstance()->getNumModalComponents()));
        }

        // ---- 5. translations
        {
            const auto before = i18n::current();
            juce::StringArray untranslated;
            for (const auto& language : i18n::languages())
            {
                const juce::String lang (language.id);
                if (lang == "en")
                    continue;
                i18n::apply (lang);
                for (const char* key : { "Tame sibilance...", "Level the clip...", "Tame sibilance", "Level the clip",
                                         "Higher finds more. If it turns down sounds that are not esses, lower it.",
                                         "How far a strong ess is turned down. A borderline one gets half.", "How early each dip starts before the ess.",
                                         "How fast the volume comes back after it. Too short can sound choppy.",
                                         "The loudness to ride towards. It starts at the clip's own average.", "The most the volume moves up or down.",
                                         "How slowly the volume moves. If it pumps, make it slower.",
                                         "Finds the S, SH and T sounds of the clip and turns its volume down there, before the mixer's effects. A de-esser after it then has less to do.",
                                         "Rides the clip's volume towards a steady loudness, before the mixer's effects. A compressor after it then has less to do.",
                                         "It adds to the volume envelope the clip has.", "Tame sibilance: {0} dips in the clip's volume envelope",
                                         "Level the clip: the clip's volume envelope rides it to {0} LUFS", "Measuring the clip...",
                                         "No esses found at this sensitivity.", "{0} esses found, turned down {1} to {2} dB.", "One ess found, turned down {0} dB.", "{0} esses found, each turned down {1} dB.", "Nothing to level: the clip is silent.",
                                         "Volume rides {0} to {1} dB; loudness {2} to {3} LUFS.", "The clip volume goes up {0} dB (the envelope only turns down)." })
                    if (tr (key) == juce::String (key))
                        untranslated.add (lang + ": " + key);
            }
            i18n::apply (before);
            check ("the new texts are translated in every language", untranslated.isEmpty(), untranslated.joinIntoString (", "));

            // the longest tables: the panels grow with their wrapped texts and still fit a 1366 x 768 screen
            for (const char* lang : { "de", "ru" })
            {
                i18n::apply (lang);
                for (const auto tool : { ui::cliptoolsdlg::Tool::sibilance, ui::cliptoolsdlg::Tool::level })
                    if (auto panel = ui::cliptoolsdlg::makePanel (eng, index, tool, false))
                    {
                        ui::cliptoolsdlg::waitForAnalysis (*panel, 30000);
                        settle (5);
                        const auto name = juce::String (lang) + (tool == ui::cliptoolsdlg::Tool::sibilance ? "-tame-sibilance" : "-level-the-clip");
                        check (name + ": the panel fits a 1366 x 768 screen", panel->getWidth() <= 1366 && panel->getHeight() <= 768 - 40,
                               juce::String (panel->getWidth()) + " x " + juce::String (panel->getHeight()));
                        shot (*panel, name);
                    }
            }
            i18n::apply (before);
        }

        closeModals();
        wav.deleteFile();
        layoutstyle::setCurrent (layoutBefore);
        if (! hadLook)
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return result;
#endif
    }
