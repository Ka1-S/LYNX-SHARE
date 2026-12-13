    // Round 190xs (owner decision, 0.1.35): Braid's modulation matrix page (ui/BraidMatrix.h), modelled on Live's Meld
    // matrix, so a Braid made in LYNX can use its LFOs and modulation envelopes. Included in the app class of Main.cpp;
    // --braid190xstest <report>, --selftest "braid190xs" and --braid190xsshot <prefix> [<Meld .adv>…] (the page at 100 % and
    // 150 %: a new Braid, then each preset as imported). Opens no modal window (the page's menus are run as items).
    //  1. a Braid channel's window has the Modulation matrix tab after FL's two pages (Misc stays last), and the page paints;
    //  2. a new Braid lists Live's default Meld rows (Detune, Pitch Mod, Pan, Volume on engine A) with Live's cell texts;
    //  3. Add target / a drag / Copy to B / Clear / Return to Default edit the channel's matrix, and the route plays: a
    //     Braid whose LFO 1 moves its filter renders differently from one without the route;
    //  4. the menu sweep: every Add target item adds its row (both engines), the cell menu's item resets its cell;
    //  5. text fit in all 14 languages: no column, row, button or hint text is cut.
    static juce::Component* braid190xsFind (juce::Component& c, const juce::String& name)
    {
        if (c.getName() == name)
            return &c;
        for (auto* child : c.getChildren())
            if (auto* found = braid190xsFind (*child, name))
                return found;
        return nullptr;
    }

    juce::String braid190xsCheck (juce::String& log, const juce::String& shotPrefix = {}, const juce::StringArray& presets = {})
    {
        using namespace lynx;
        namespace b = braid;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto braidSong = [] (const ChannelDef* from) {
            ChannelDef c;
            if (from != nullptr)
                c = *from;
            c.instrument = InstrumentKind::braid;
            if (c.name.empty())
                c.name = "Braid";
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels.push_back (c);
            song.patterns.emplace_back();
            return song;
        };
        const auto cell = [] (const Song& s, int target, int source) {
            const auto& mp = s.channels.front().modelParams;
            const auto i = (std::size_t) b::matrixIndex (target, source);
            return i < mp.size() ? (double) mp[i] : b::defaults()[i];
        };

        // 2b. Live's cell texts [SHOT 190xs l08, l10, l13]
        check ("cell texts: Pitch Mod <- LFO 1 0.25 = 12, Pitch Quant <- LFO 1 FX 0.3 = 14.4, Pitch Mod <- PB 7/48 = 7, Filter Freq 0.5 = 50, -0.25 = -25",
               braidmatrix::cellText (b::tgt::pitch, 0.25) == "12" && braidmatrix::cellText (b::tgt::pitchQuant, 0.3) == "14.4"
                   && braidmatrix::cellText (b::tgt::pitch, 0.1458333284) == "7" && braidmatrix::cellText (b::tgt::filterFreq, 0.5) == "50"
                   && braidmatrix::cellText (b::tgt::perEngine + b::tgt::volume, -0.25) == "-25" && braidmatrix::cellText (b::tgt::pan, 0.0).isEmpty());

        AudioEngine engine (false);
        engine.setSong (braidSong (nullptr));
        engine.dispatchPendingMessages();

        // 1. the window's tab
        {
            // (Braid has no Envelope / instrument page: Plugin, Modulation matrix, Misc)
            auto frame = makeChannelFrame (engine, 0, 1);
            auto* page = frame != nullptr ? dynamic_cast<braidmatrix::Page*> (braid190xsFind (*frame, "Braid modulation matrix")) : nullptr;
            check ("1 a Braid channel's window has the Modulation matrix page on its second tab, after Plugin", page != nullptr && page->isVisible());
            auto misc = makeChannelFrame (engine, 0, -1);
            check ("1 Misc is still the last tab", misc != nullptr && braid190xsFind (*misc, "Braid modulation matrix") != nullptr
                                                        && ! braid190xsFind (*misc, "Braid modulation matrix")->isVisible());
            if (frame != nullptr)
                check ("1 the window paints with the page", frame->createComponentSnapshot (frame->getLocalBounds(), true, 1.0f).isValid());
        }

        braidmatrix::Page page (engine, [] (Song& s) -> ChannelDef* { return s.channels.empty() ? nullptr : &s.channels.front(); }, 0);
        page.setSize (braidmatrix::Page::pageWidth, braidmatrix::Page::pageHeight);
        // 2. a new Braid: Live's default Meld rows
        {
            const std::vector<int> want { b::tgt::detune, b::tgt::pitch, b::tgt::pan, b::tgt::volume };
            check ("2 a new Braid lists Detune, Pitch Mod, Pan and Volume on engine A (Live's default Meld)", page.rows() == want);
            page.showEngine (1);
            std::vector<int> wantB;
            for (const auto t : want)
                wantB.push_back (t + b::tgt::perEngine);
            check ("2 and the same four on engine B", page.rows() == wantB);
            page.showEngine (0);
        }
        // 3. edits
        {
            const auto addable = page.addable();
            const auto at = std::find (addable.begin(), addable.end(), (int) b::tgt::filterFreq);
            check ("3 Add target offers Filter Freq", at != addable.end());
            if (at != addable.end())
                page.runMenuItem (0, (int) (at - addable.begin()));
            const auto rows = page.rows();
            check ("3 the added row is listed", std::find (rows.begin(), rows.end(), (int) b::tgt::filterFreq) != rows.end());
            // a drag on the Filter Freq x LFO 1 cell, as the mouse does it: 50 px up = 0.5
            const auto rowIndex = (int) (std::find (rows.begin(), rows.end(), (int) b::tgt::filterFreq) - rows.begin());
            const auto r = page.cellBounds (rowIndex, 2); // (Matrix tab: Amp Env, Mod Env, LFO 1…)
            const auto at0 = r.getCentre().toFloat();
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            const auto time = juce::Time::getCurrentTime();
            const juce::MouseEvent down (src, at0, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0, 0, 0, 0, &page, &page, time, at0, time, 1, false);
            page.mouseDown (down);
            const juce::MouseEvent drag (src, at0.translated (0, -50), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0, 0, 0, 0, &page, &page, time, at0, time, 1, true);
            page.mouseDrag (drag);
            page.mouseUp (drag);
            engine.dispatchPendingMessages();
            check ("3 a 50 px drag up on Filter Freq x LFO 1 sets 0.5", std::abs (cell (engine.getSong(), b::tgt::filterFreq, b::src::aLfo1) - 0.5) < 1e-6,
                   juce::String (cell (engine.getSong(), b::tgt::filterFreq, b::src::aLfo1)));
            // the route plays: LFO 1 at 2 Hz on a 400 Hz low-pass, with and without the route
            {
                std::vector<double> state (engine.getSong().channels.front().modelParams.begin(), engine.getSong().channels.front().modelParams.end());
                state.resize ((std::size_t) b::stateSize);
                state[(std::size_t) (b::engineBase (0) + b::eng::filterFreq)] = 400.0;
                state[(std::size_t) (b::engineBase (0) + b::eng::lfo1Rate)] = 2.0;
                auto without = state;
                without[(std::size_t) b::matrixIndex (b::tgt::filterFreq, b::src::aLfo1)] = 0.0;
                const std::vector<b::RefNote> notes { { 0, 48, 1.0f, -1 } };
                const auto w = b::renderReference (state, notes, 48000.0, 48000), o = b::renderReference (without, notes, 48000.0, 48000);
                double diff = 0.0, ref = 0.0;
                for (std::size_t i = 0; i < w.size() && i < o.size(); ++i)
                    diff += (w[i] - o[i]) * (w[i] - o[i]), ref += o[i] * o[i];
                const auto db = 10.0 * std::log10 ((diff + 1e-30) / (ref + 1e-30));
                check ("3 the route plays (LFO 1 -> Filter Freq: difference " + juce::String (db, 1) + " dB)", ref > 0.0 && db > -20.0);
            }
            page.copyToOther();
            engine.dispatchPendingMessages();
            check ("3 Copy to B: B Filter Freq <- B LFO 1 = 0.5", std::abs (cell (engine.getSong(), b::tgt::perEngine + b::tgt::filterFreq, b::src::bLfo1) - 0.5) < 1e-6);
            check ("3 Copy to B keeps B's own Spread amounts as A's (+50 on Detune)", std::abs (cell (engine.getSong(), b::tgt::perEngine + b::tgt::detune, b::src::spread) - 0.5) < 1e-6);
            page.showEngine (1);
            page.clearTab();
            engine.dispatchPendingMessages();
            check ("3 Clear on B's Matrix tab: B's routes from its envelopes, LFOs and spread are 0",
                   cell (engine.getSong(), b::tgt::perEngine + b::tgt::filterFreq, b::src::bLfo1) == 0.0
                       && cell (engine.getSong(), b::tgt::perEngine + b::tgt::detune, b::src::spread) == 0.0);
            check ("3 Clear leaves the MIDI tab's amounts (B Volume <- Vel 0.5)", std::abs (cell (engine.getSong(), b::tgt::perEngine + b::tgt::volume, b::src::velocity) - 0.5) < 1e-6);
            page.showEngine (0);
            page.selectCell (b::tgt::filterFreq, b::src::aLfo1);
            check ("3 the cell menu has its item", page.menuItemCount (1) == 1);
            page.runMenuItem (1, 0);
            engine.dispatchPendingMessages();
            check ("3 Return to Default sets the cell to 0", cell (engine.getSong(), b::tgt::filterFreq, b::src::aLfo1) == 0.0);
            page.selectCell (b::tgt::volume, b::src::velocity);
            page.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
            engine.dispatchPendingMessages();
            check ("3 Delete sets the selected cell to 0", cell (engine.getSong(), b::tgt::volume, b::src::velocity) == 0.0);
        }
        // 4. the menu sweep: every Add target item of both engines
        for (int k = 0; k < 2; ++k)
        {
            engine.setSong (braidSong (nullptr));
            engine.dispatchPendingMessages();
            page.showEngine (k);
            int added = 0, items = page.menuItemCount (0);
            for (int guard = 0; guard < 64 && page.menuItemCount (0) > 0; ++guard)
            {
                const auto before = page.rows().size();
                page.runMenuItem (0, 0);
                added += page.rows().size() == before + 1 ? 1 : 0;
            }
            check ("4 engine " + juce::String (k == 0 ? "A" : "B") + ": every Add target item adds its row (" + juce::String (added) + " / " + juce::String (items) + ")",
                   added == items && items == b::tgt::perEngine - 4 && (int) page.rows().size() == b::tgt::perEngine);
            check ("4 with every row listed the page paints", page.createComponentSnapshot (page.getLocalBounds(), true, 1.0f).isValid());
        }
        // 5. text fit, every language
        {
            const auto keep = i18n::current();
            juce::StringArray cut;
            for (const auto& language : i18n::languages())
            {
                i18n::apply (language.id);
                braidmatrix::Page p (engine, [] (Song& s) -> ChannelDef* { return s.channels.empty() ? nullptr : &s.channels.front(); }, 0);
                for (const auto& t : p.cutTexts())
                    cut.addIfNotAlreadyThere (juce::String (language.id) + ": " + t);
            }
            i18n::apply (keep);
            check ("5 text fit in " + juce::String ((int) i18n::languages().size()) + " languages", cut.isEmpty(), cut.joinIntoString ("; "));
        }
        // pictures: a new Braid, then each preset as imported (engine A's Matrix tab, as Live's shots)
        if (shotPrefix.isNotEmpty())
        {
            const auto save = [&] (juce::Component& c, const juce::String& name) {
                for (const auto scale : { 1.0f, 1.5f })
                {
                    const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
                    const auto out = juce::File (shotPrefix + "-" + name + (scale > 1.0f ? "@150" : "") + ".png");
                    out.deleteFile();
                    juce::FileOutputStream stream (out);
                    juce::PNGImageFormat png;
                    check ("picture " + out.getFileName(), stream.openedOk() && png.writeImageToStream (image, stream));
                }
            };
            engine.setSong (braidSong (nullptr));
            engine.dispatchPendingMessages();
            {
                braidmatrix::Page p (engine, [] (Song& s) -> ChannelDef* { return s.channels.empty() ? nullptr : &s.channels.front(); }, 0);
                save (p, "new-a-matrix");
                p.showTab (braidmatrix::midiTab);
                save (p, "new-a-midi");
                p.showTab (braidmatrix::mpeTab);
                save (p, "new-a-mpe");
                p.showEngine (1);
                p.showTab (braidmatrix::matrixTab);
                save (p, "new-b-matrix");
                p.showEngine (0);
                p.showTab (braidmatrix::matrixTab);
                const auto list = p.addable();
                if (! list.empty())
                    p.runMenuItem (0, (int) (std::find (list.begin(), list.end(), (int) b::tgt::oscMacro1) - list.begin()));
                save (p, "new-a-added-row");
                auto frame = makeChannelFrame (engine, 0, 1);
                if (frame != nullptr)
                    save (*frame, "window");
            }
            for (const auto& path : presets)
            {
                juce::MemoryBlock raw;
                juce::File (path).loadFileAsData (raw);
                juce::MemoryInputStream in (raw, false);
                juce::GZIPDecompressorInputStream gz (&in, false, juce::GZIPDecompressorInputStream::gzipFormat);
                xml::Document doc;
                ChannelDef c;
                c.instrument = InstrumentKind::braid;
                alsdev::Notes notes;
                const auto ok = doc.parse (gz.readEntireStreamAsString().toStdString()) && ! doc.root().children().empty()
                                && alsdev::meldToBraid (doc.root().children().front(), c, notes);
                check ("preset imported: " + path, ok);
                if (! ok)
                    continue;
                engine.setSong (braidSong (&c));
                engine.dispatchPendingMessages();
                braidmatrix::Page p (engine, [] (Song& s) -> ChannelDef* { return s.channels.empty() ? nullptr : &s.channels.front(); }, 0);
                const auto name = juce::File (path).getFileNameWithoutExtension().toLowerCase().replaceCharacter (' ', '-').removeCharacters ("'");
                save (p, name + "-a-matrix");
                p.showEngine (1);
                save (p, name + "-b-matrix");
            }
        }
        engine.setSong (Song {});
        return result;
    }
