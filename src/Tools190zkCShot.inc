    // --tools190zkcshot <folder> (round 190zk-C, 0.1.35 B12 smart tools): LYNX's side of this round's views, drawn offscreen,
    // each at 1x and at 150 % ("@150"), plus <folder>/checks.txt:
    //  1. the Chord progression tool: FL's Play / Solo (top left), undo / redo, Names, Chord nudge, Snap (bottom bar); the
    //     strip after a slide and after a swap; FL's render law on the line of FL's shot f27 (A major: E A/E D Esus4).
    //  2. the slice preview (Channel rack › Slice sample) on a drum-and-keys loop at sensitivity 50 % and 90 %.
    //  3. Analyse sample on a 64-s recording that changes key half-way (C major, then E major, over a kick on each beat):
    //     the beat grid on the waveform, the key band, the alternatives line.
    //  4. the Tempo detection dialog with its beat preview (LYNX extra playlist.tempoBeatPreview).
    // Nothing here opens a modal window. Included in the app class of Main.cpp (savePng, lookAndFeel).
    bool runTools190zkCShot (const juce::File& folder)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        folder.createDirectory();
        juce::StringArray report;
        bool allOk = true;
        const auto check = [&report, &allOk] (const juce::String& name, bool ok, const juce::String& detail = {}) {
            report.add (name + "=" + (ok ? "OK" : "FAIL") + (detail.isEmpty() ? juce::String() : " " + detail));
            allOk = allOk && ok;
        };
        const auto shoot = [&] (juce::Component& c, const juce::String& name) {
            for (const auto scale : { 1.0f, 1.5f })
            {
                const auto f = folder.getChildFile (name + (scale > 1.0f ? "@150" : "") + ".png");
                f.deleteFile();
                const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
                bool ok = false;
                if (auto out = f.createOutputStream())
                    ok = juce::PNGImageFormat().writeImageToStream (image, *out);
                check ("png " + f.getFileName(), ok && image.getWidth() > 0);
            }
        };
#if JUCE_LINUX || JUCE_WINDOWS
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
#else
        const auto settle = [] (int) {};
#endif
        ui::setSmartJobsInline (true);

        // --- 1. the chord tool ----------------------------------------------------------------------------------------------
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.currentPattern = 0;
            song.patterns.front().notes.clear();
            engine.setSong (std::move (song));
            engine.setSelectedChannel (0);
            engine.dispatchPendingMessages();
            auto panel = makeNoteToolPanel (engine, NoteTool::chordProgression, {}, ticksPerStep);
            panel->setVisible (true);
            auto* state = noteToolChordStateForSnapshot (*panel);
            auto* view = noteToolChordViewForSnapshot (*panel);
            check ("chord tool built", state != nullptr && view != nullptr);
            if (state != nullptr && view != nullptr)
            {
                // FL's shot f27: A major, E | A/E | D | Esus4, a bar each
                const auto chord = [] (int root, std::vector<int> iv, int bass = -1) {
                    prtools::Chord c;
                    c.root = root;
                    c.intervals = std::move (iv);
                    c.bass = bass;
                    return c;
                };
                state->strip = chordstrip::fromChords ({ chord (4, { 0, 4, 7 }), chord (9, { 0, 4, 7 }, 4), chord (2, { 0, 4, 7 }), chord (4, { 0, 5, 7 }) }, 9, false,
                                                       4 * ppq, 4, false);
                view->remember();
                panel->resized();
                juce::StringArray inv;
                for (const auto& b : state->strip.blocks)
                    inv.add (juce::String (chordstrip::shownInversion (state->strip, b, 4)));
                check ("FL f27 inversions 2 0 2 1", inv.joinIntoString (" ") == "2 0 2 1", inv.joinIntoString (" "));
                shoot (*panel, "01-chordtool-f27-line");
                // slide block 2 a beat right, then swap block 1 past block 2's middle
                auto slid = state->strip;
                chordstrip::moveBlock (slid, 1, 4 * ppq + ppq, chordstrip::Nudge::slide);
                state->strip = slid;
                view->remember();
                view->repaint();
                check ("slide opens a gap", state->strip.blocks[1].gap == ppq);
                shoot (*panel, "02-chordtool-slide");
                check ("undo", view->undo() && state->strip.blocks[1].gap == 0);
                state->nudge = chordstrip::Nudge::swap;
                auto swapped = state->strip;
                chordstrip::moveBlock (swapped, 0, 2 * ppq + 1, chordstrip::Nudge::swap);
                state->strip = swapped;
                view->remember();
                check ("swap", state->strip.blocks[0].chord.root == 9 && state->strip.blocks[1].chord.root == 4);
                view->setSolo (true);
                check ("solo", state->solo && engine.getSong().channels.size() > 1 && engine.getSong().channels[1].muted);
                shoot (*panel, "03-chordtool-swap-solo");
                view->setSolo (false);
                check ("unsolo", ! state->solo && ! engine.getSong().channels[1].muted);
                // One note preview: C#5 plays block 2
                view->setOneNotePreview (true);
                check ("one note preview", view->oneNoteBlockForTests ({ 61 }) == 1 && view->oneNoteBlockForTests ({}) == -1);
                view->setOneNotePreview (false);
            }
            panel.reset();
        }

        // --- 2. the slice preview ------------------------------------------------------------------------------------------
        {
            AudioEngine engine (false);
            engine.setSong (makeNewProject());
            auto loop = std::make_shared<SampleData>();
            sampleanalysis::makeTestLoop (*loop, 100.0, 2, 44100.0);
            ui::SlicePreviewRequest request;
            request.title = "Slice";
            request.sample = loop;
            std::vector<float> committed;
            request.commit = [&committed] (std::vector<float> s) { committed = std::move (s); };
            auto panel = ui::makeSlicePreviewPanel (engine, request);
            check ("slice preview built", panel != nullptr);
            if (panel != nullptr)
            {
                panel->setVisible (true);
                const auto at50 = ui::setSlicePreviewSensitivity (*panel, 0.5f);
                shoot (*panel, "04-slice-preview-50");
                const auto at90 = ui::setSlicePreviewSensitivity (*panel, 0.9f);
                shoot (*panel, "05-slice-preview-90");
                check ("more slices when more sensitive", at90 >= at50 && at50 > 1, juce::String (at50) + " / " + juce::String (at90));
                const auto shown = ui::slicePreviewSlices (*panel);
                ui::pressSlicePreview (*panel, true);
                check ("OK makes the slices shown", committed == shown && ! committed.empty());
            }
            panel.reset();
        }

        // --- 3. Analyse sample: a key change, the beat grid ----------------------------------------------------------------
        {
            auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-shot190zkc", "", false);
            dir.createDirectory();
            const auto file = dir.getChildFile ("take 3.wav");
            {
                const double rate = 44100.0, bpm = 96.0;
                std::vector<float> x ((std::size_t) (rate * 64.0), 0.0f);
                const auto beat = 60.0 / bpm;
                const auto lead = 0.21; // (beat 0 a little after the start)
                // a kick (a falling sine) on every beat
                for (double t = lead; t < 64.0; t += beat)
                    for (std::size_t i = 0; i < (std::size_t) (0.12 * rate); ++i)
                    {
                        const auto u = (double) i / rate;
                        const auto at = (std::size_t) (t * rate) + i;
                        if (at < x.size())
                            x[at] += (float) (0.5 * std::exp (-u * 30.0) * std::sin (juce::MathConstants<double>::twoPi * (50.0 + 80.0 * std::exp (-u * 40.0)) * u));
                    }
                // I IV V I chords a bar each, C major for 32 s then E major
                const int prog[4][3] = { { 0, 4, 7 }, { 5, 9, 12 }, { 7, 11, 14 }, { 0, 4, 7 } };
                const auto bar = 4.0 * beat;
                int k = 0;
                for (double t = lead; t + bar <= 64.0; t += bar, ++k)
                {
                    const auto tonic = t < 32.0 ? 60 : 64;
                    for (int v = 0; v < 4; ++v)
                    {
                        const auto key = v < 3 ? tonic + prog[k % 4][v] : tonic - 24 + prog[k % 4][0];
                        const auto hz = 440.0 * std::pow (2.0, (key - 69) / 12.0);
                        for (std::size_t i = 0; i < (std::size_t) (bar * rate); ++i)
                        {
                            const auto u = (double) i / rate;
                            const auto env = std::min ({ 1.0, u / 0.01, (bar - u) / 0.03 });
                            double s = 0.0;
                            for (int h = 1; h <= 5; ++h)
                                s += std::sin (juce::MathConstants<double>::twoPi * hz * h * u) / h;
                            const auto at = (std::size_t) (t * rate) + i;
                            if (at < x.size())
                                x[at] += (float) ((v < 3 ? 0.06 : 0.09) * env * s);
                        }
                    }
                }
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::OutputStream> out (new juce::FileOutputStream (file));
                if (std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), rate, 1, 16, {}, 0)); w != nullptr)
                {
                    out.release();
                    const float* chans[] = { x.data() };
                    w->writeFromFloatArrays (chans, 1, (int) x.size());
                }
            }
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            auto panel = analysesample::makePanel (offline, { file, -1, {} });
            panel->addToDesktop (0);
            panel->setVisible (true);
            for (int t = 0; t < 60000 && ! analysesample::panelReady (*panel); t += 50)
                settle (50);
            settle (100);
            const auto state = analysesample::panelState (*panel);
            check ("analyse ready", analysesample::panelReady (*panel));
            check ("analyse sections C then E", state.contains ("sections=C major,") && state.fromFirstOccurrenceOf ("sections=", false, false).contains ("E major"),
                   state.fromFirstOccurrenceOf ("alternatives=", true, false));
            check ("analyse alternatives", state.fromFirstOccurrenceOf ("alternatives=", false, false).upToFirstOccurrenceOf (";", false, false).contains (","));
            shoot (*panel, "06-analyse-grid-sections");
            panel.reset();
            settle (50);
            dir.deleteRecursively();
        }

        // --- 4. the Tempo detection dialog with its beat preview --------------------------------------------------------------
        {
            auto loop = std::make_shared<SampleData>();
            sampleanalysis::makeTestLoop (*loop, 128.0, 4, 44100.0);
            ui::TempoDetectionRequest request;
            request.name = "drum loop.wav";
            request.sample = loop;
            request.projectBpm = 140.0;
            auto panel = ui::makeTempoDetectionPanel (request);
            panel->setVisible (true);
            settle (50);
            shoot (*panel, "07-tempo-detection-beats");
            check ("tempo dialog taller with the preview", panel->getHeight() > 300 + 62);
            panel.reset();
        }

        // --- 5. text fit: this round's captions in their boxes, every language (the strip's bottom bar and Solo, the slice
        //        preview, Analyse sample's alternatives line, the Tempo detection caption). 100 % (the boxes scale with the text)
        {
            struct Box
            {
                const char* text;
                int width;
                float size;
            };
            const Box boxes[] = {
                { "Chord nudge", 92, theme::type::small }, { "Names", 54, theme::type::small }, { "Snap", 38, theme::type::small },
                { "slide", 64 - 17, theme::type::caption }, { "swap", 64 - 17, theme::type::caption }, { "Solo", 64 - 22, theme::type::small },
                { "none", 74 - 20, theme::type::small }, { "1/2 step", 74 - 20, theme::type::small }, { "step", 74 - 20, theme::type::small },
                { "1/3 beat", 74 - 20, theme::type::small }, { "1/2 beat", 74 - 20, theme::type::small }, { "beat", 74 - 20, theme::type::small },
                { "One note preview", 220, theme::type::body },
            };
            juce::StringArray cut;
            for (const auto& language : i18n::languages())
            {
                const juce::String lang (language.id);
                i18n::apply (lang);
                for (const auto& b : boxes)
                {
                    const auto w = juce::GlyphArrangement::getStringWidthInt (theme::font (b.size), tr (b.text));
                    if (w > b.width)
                        cut.add (lang + ":" + b.text + "=" + juce::String (w) + ">" + juce::String (b.width));
                }
                // Analyse sample's alternatives line (560 − 24 − 84 px), with the longest relation names
                const auto line = tr ("Also possible: {0}", { "C# major (" + tr ("fifth down") + "), G# minor (" + tr ("parallel") + ")" });
                if (juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::small), line) > 560 - 24 - 84)
                    cut.add (lang + ":alternatives line");
            }
            i18n::apply ("en");
            check ("text fit (14 languages)", cut.isEmpty(), cut.joinIntoString (" "));
        }

        ui::setSmartJobsInline (false);
        folder.getChildFile ("checks.txt").replaceWithText (report.joinIntoString ("\n") + "\n");
        return allOk;
    }
