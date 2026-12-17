    // Round 190yz (0.1.35, owner decision 4 a): the FL Studio Mobile module pages of eighteen more Pocket effects
    // (src/ui/PocketEditors190yz.inc). Each page is built for an effect on insert 1; its elements hold every parameter of
    // the effect (over all tabs and Sync states; Compressor's RMS has no control in FLM), every tab lays out controls,
    // a few values print as FLM's page prints them, and every tab paints. Included in the app class of Main.cpp;
    // --pocketui190yztest <report> [<shot prefix>] (with --lang / --shot-scale / --shot-suffix for the shots) and
    // --selftest "pocketui190yz". Opens no window.
    juce::String pocketUi190yzCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        struct Want
        {
            EffectKind kind;
            const char* slug;
            std::vector<int> noControl;                          // parameters FLM's page has no control for
            std::vector<std::tuple<int, float, juce::String>> texts; // parameter, value, the text the page shows
            std::vector<float> shotState {};                     // round 190zv-C1: the values of FL's shot (its project), else the defaults
            std::vector<std::tuple<int, int, float, const char*>> extraShots {}; // round 190zv-C1: tab, parameter, value, suffix
        };
        const std::vector<Want> wants {
            { EffectKind::pocketCompressor, "comp", { 8 }, { { 1, 1.0f, "+inf" }, { 6, 1.0f, "On" }, { 0, 0.499f, "-20.0 dB" } } },
            { EffectKind::pocketAutoduck, "duck", {}, { { 6, 0.8f, "S-Curve" }, { 3, 1.0f, "100 %" } } },
            { EffectKind::pocketFlanger, "flanger", {}, { { 2, 0.55f, "1.75 Hz" }, { 3, 0.5f, "Saw" }, { 5, 0.25f, "0.16 ms" } } },
            { EffectKind::pocketPhaser, "phaser", {}, { { 0, 1.0f, "16 Bars" }, { 0, 0.112222f, "3/8" }, { 3, 0.25f, "1047 Hz" } } },
            { EffectKind::pocketSpacer, "spacer", {}, { { 3, 1.0f / 3.0f, "Left" }, { 5, 1.0f, "Both" }, { 6, 0.5f, "Output M/S" }, { 1, 0.5f, "Center" } } },
            { EffectKind::pocketSpreader, "spread", {}, { { 3, 0.5f, "Original" }, { 1, 0.0f, "10 Hz" } } },
            { EffectKind::pocketTremolo, "trem", {}, { { 0, 0.045467f, "1.00 Hz" }, { 9, 0.5f, "0" }, { 8, 1.0f, "100" } } },
            { EffectKind::pocketWowFlutter, "wow", {}, { { 0, 0.184564f, "1.00 Hz" }, { 2, 0.25f, "25 %" } } },
            { EffectKind::pocketWaveshaper, "wshape", {}, { { 0, 0.0f, "Smooth" }, { 0, 0.5f, "Foldback" }, { 0, 1.0f, "Cyclone" }, { 6, 0.0f, "0" },
                                                          // (round 190zv-C1, FL's AMP / EQ / LFO shots)
                                                          { 5, 0.5f, "0.0 dB" }, { 7, 1.0f, "100" }, { 8, 1.0f, "20.00 kHz" }, { 9, 0.0f, "20.0 Hz" },
                                                          { 16, 0.5f, "beat" }, { 18, 0.0f, "0.0 %" } },
              {}, { { 3, 15, 1.0f, "sync" } } },
            { EffectKind::pocketComb, "comb", {}, { { 0, 0.0f, "Manual" }, { 7, 0.0f, "Both +" }, { 10, 0.4f, "E" }, { 8, 0.5f, "0.0 %" } } },
            { EffectKind::pocketGraphicEq, "geq", {}, {} },
            { EffectKind::pocketMultiband, "mbc", {}, { { 3, 2.0f / 3.0f, "Mid" }, { 1, 0.3f, "130.0 Hz" }, { 29, 1.0f, "Safe" },
                                                        // (round 190zv-C1, FL's band tabs: "4.5 ms", "307.0 ms", Ratio "1.0", "Bps")
                                                        { 8, 0.3f, "4.5 ms" }, { 9, 0.3f, "307.0 ms" }, { 7, 0.0f, "1.0" }, { 11, 0.5f, "Bps" } },
              {}, { { 1, 3, 1.0f / 3.0f, "solo" } } },
            { EffectKind::pocketTapeStop, "tstop", {}, { { 5, 0.5f, "0%" } } },
            { EffectKind::pocketEq, "peq", {}, { { 1, 0.2f, "115.4 Hz" }, { 2, 0.5f, "50" }, { 3, 0.51f, "Peak" }, { 16, 0.75f, "Opp. L" } } },
            { EffectKind::pocketFilter, "filter", {}, { { 2, 1.0f, "High Pass" }, { 3, 0.5f, "48 dB/Oct" }, { 1, 0.0f, "0" } } },
            { EffectKind::pocketReverb2, "rev2", {}, { { 8, 0.56f, "70%" },
                                                       // (round 190zv-C1, FL's TUNE shot)
                                                       { 10, 0.0f, "0" }, { 12, 0.334931f, "33%" }, { 13, 0.28f, "1.0" }, { 14, 0.5f, "0%" },
                                                       { 15, 0.33f, "33%" }, { 16, 0.2405f, "500Hz" }, { 17, 0.5f, "0%" } },
              // FL's shot project (fxcap035_190zv/gui/proj/rev2_D.flp, its module's values)
              { 0.225608f, 0.230597f, 0.998991f, 0.0458058f, 1.0f, 0.0706179f, 0.8f, 0.8f, 0.56f, 0.0f, 0.0f, 0.0f, 0.334931f, 0.28f, 0.5f, 0.33f, 0.2405f, 0.5f } },
            { EffectKind::pocketReverb, "rev", {}, { { 0, 0.4f, "40" }, { 6, 1.0f, "100" }, { 13, 1.0f, "100" }, { 3, 0.5f, "0" } } },
            // (round 190zv-C1: FL's TUNE / MIXER pages have no control for Input / Dry / ER / Wet off)
            { EffectKind::pocketReverbClassic, "revc", { 12, 13, 14, 15 }, { { 0, 0.4f, "40" }, { 1, 0.8f, "80" }, { 10, 0.25f, "25" }, { 9, 1.0f, "100" } } },
        };
        const auto english = i18n::current() == "en";
        for (const auto& want : wants)
        {
            const auto name = juce::String (effectInfo (want.kind).name);
            check (name + ": a Pro window", ProEditorWindows::handles (want.kind));
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.mixer.resize (2);
            song.mixer[1].effects.assign (1, makeEffectSlot (want.kind));
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            auto editor = makeProEditor (offline, 1, 0, false);
            check (name + ": the page builds", editor != nullptr && editor->getWidth() > 0 && editor->getHeight() > 0);
            if (editor == nullptr) continue;
            std::vector<int> held, perPage;
            check (name + ": a Pocket page", ProEditorWindows::pocketPageReport (*editor, held, perPage));
            juce::StringArray missing;
            for (int p = 0; p < (int) effectInfo (want.kind).params.size(); ++p)
            {
                const auto has = std::find (held.begin(), held.end(), p) != held.end();
                const auto none = std::find (want.noControl.begin(), want.noControl.end(), p) != want.noControl.end();
                if (has == none) missing.add (juce::String (p) + (none ? " (has a control FLM lacks)" : ""));
            }
            check (name + ": every parameter has its control", missing.isEmpty(), missing.joinIntoString (", "));
            juce::StringArray pages;
            auto empty = false;
            for (const auto n : perPage) { pages.add (juce::String (n)); empty = empty || n == 0; }
            check (name + ": every tab lays out controls", ! perPage.empty() && ! empty, pages.joinIntoString ("/"));
            if (english)
                for (const auto& [p, x, text] : want.texts)
                {
                    offline.editSong ([p = p, x = x] (Song& s) { s.mixer[1].effects[0].params[(std::size_t) p] = x; });
                    offline.dispatchPendingMessages();
                    const auto got = ProEditorWindows::pocketShownText (*editor, p);
                    check (name + ": parameter " + juce::String (p) + " at " + juce::String (x, 4) + " reads " + text, got == text, "shows \"" + got + "\"");
                }
            // every tab paints (and, with a prefix, is saved)
            editor->setVisible (true);
            for (int pg = 0; pg < (int) perPage.size(); ++pg)
            {
                offline.editSong ([&want] (Song& s) {
                    s.mixer[1].effects[0] = makeEffectSlot (want.kind); // the defaults again (or FL's shot's values)
                    for (std::size_t p = 0; p < want.shotState.size() && p < s.mixer[1].effects[0].params.size(); ++p)
                        s.mixer[1].effects[0].params[p] = want.shotState[p];
                });
                offline.dispatchPendingMessages();
                ProEditorWindows::pocketShowPage (*editor, pg);
                if (shots.isNotEmpty())
                    saveSnapshot (*editor, shots + "-" + want.slug + (pg > 0 ? "-p" + juce::String (pg) : juce::String()) + ".png");
                else
                    editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            }
            for (const auto& [pg, p, x, suffix] : want.extraShots) // (round 190zv-C1) a second state of a tab: Sync on, a band soloed
            {
                offline.editSong ([&want, p = p, x = x] (Song& s) {
                    s.mixer[1].effects[0] = makeEffectSlot (want.kind);
                    s.mixer[1].effects[0].params[(std::size_t) p] = x;
                });
                offline.dispatchPendingMessages();
                ProEditorWindows::pocketShowPage (*editor, pg);
                if (shots.isNotEmpty())
                    saveSnapshot (*editor, shots + "-" + want.slug + "-p" + juce::String (pg) + "-" + suffix + ".png");
                else
                    editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            }
            check (name + ": every tab paints", true, juce::String ((int) perPage.size()) + " tab(s)");
        }
        // round 190zv-C1 (A-PocketSuperSaw 71aa96): FL Studio Mobile's SuperSaw page (src/ui/PocketSuperSawPage.inc): a
        // Pocket SuperSaw channel window shows it; it holds every parameter but FLM's unread 43 (LYNX 42); every tab lays
        // out controls in each state (SuperSync, the LFO's Tmp Sync); FLM's value texts of the default shots; every tab paints
        {
            const juce::String name ("Pocket SuperSaw");
            {
                AudioEngine offline (false);
                Song song;
                song.mixer = Song::defaultMixer (2);
                ChannelDef c;
                c.name = "SuperSaw";
                c.instrument = InstrumentKind::pocketSuperSaw;
                song.channels.push_back (c);
                song.patterns.emplace_back();
                offline.setSong (std::move (song));
                offline.dispatchPendingMessages();
                auto frame = makeChannelFrame (offline, 0, 0);
                check (name + ": its channel window shows FLM's page", frame != nullptr && sawpagecheck::hasPage (*frame));
            }
            auto page = sawpagecheck::make ({});
            check (name + ": the page builds", page != nullptr && page->getWidth() > 0 && page->getHeight() > 0);
            if (page != nullptr)
            {
                const auto held = sawpagecheck::held (*page);
                juce::StringArray missing;
                for (int p = 0; p < 59; ++p)
                    if ((std::find (held.begin(), held.end(), p) != held.end()) == (p == 42))
                        missing.add (juce::String (p) + (p == 42 ? " (FLM reads no 43)" : ""));
                check (name + ": every parameter has its control", missing.isEmpty(), missing.joinIntoString (", "));
                juce::StringArray counts;
                auto empty = false;
                for (int t = 0; t < sawpagecheck::tabCount(); ++t)
                    for (int state = 0; state < 4; ++state)
                    {
                        const auto n = sawpagecheck::controlsOn (*page, t, state);
                        empty = empty || n == 0;
                        if (state == 0) counts.add (juce::String (n));
                    }
                check (name + ": every tab lays out controls in every state", ! empty, counts.joinIntoString ("/"));
                if (english)
                    for (const auto& [p, x, text] : std::vector<std::tuple<int, float, juce::String>> {
                             { 3, 0.0f, "Single" }, { 50, 0.5f, "5 Voices" }, { 47, 0.5f, "3 Oct" }, { 36, 0.1f, "2 St" }, { 46, 0.2f, "1/4" },
                             { 53, 0.775f, "3/4" }, { 39, 0.0f, "0.03 Hz" }, { 52, 1.0f, "0 dB" }, { 31, 1.0f, "100" }, { 32, 0.5f, "0.0" },
                             { 40, 0.0f, "Hertz" }, { 9, 0.0f, "SUPERSAW" }, { 48, 0.0f, "Off" }, { 44, 0.0f, "Cutoff" }, { 35, 0.5f, "0" },
                             { 57, 0.5f, "0.0" }, { 58, 0.0f, "Cutoff" }, { 38, 0.0f, "Sine" }, { 41, 0.45f, "beat" }, { 45, 0.0f, "0" } })
                    {
                        sawpagecheck::setValue (*page, p, x);
                        const auto got = sawpagecheck::shownText (*page, p);
                        check (name + ": parameter " + juce::String (p) + " at " + juce::String (x, 4) + " reads " + text, got == text, "shows \"" + got + "\"");
                    }
                {
                    // FL's ss_voices_up.png: a click on Poly lists "1 Voice" … "8 Voices"; the other steppers have no list
                    const auto poly = sawpagecheck::listOf (*page, 50);
                    check (name + ": Poly is a drop-down of 8 voice counts", poly.size() == 8 && sawpagecheck::listOf (*page, 3).isEmpty()
                                                                                 && (! english || (poly[0] == "1 Voice" && poly[4] == "5 Voices" && poly[7] == "8 Voices")),
                           poly.joinIntoString (" | "));
                }
                page->setVisible (true);
                const auto shoot = [&] (const juce::String& suffix) {
                    if (shots.isNotEmpty())
                        saveSnapshot (*page, shots + "-supersaw" + suffix + ".png");
                    else
                        page->createComponentSnapshot (page->getLocalBounds(), true, 1.0f);
                };
                for (int t = 0; t < sawpagecheck::tabCount(); ++t)
                {
                    page = sawpagecheck::make ({}); // FLM's defaults (= FL's shot, fxcap035_190zv/gui/proj/flm_supersaw.flp)
                    page->setVisible (true);
                    sawpagecheck::showTab (*page, t);
                    shoot (t > 0 ? "-p" + juce::String (t) : juce::String());
                }
                for (const auto& [t, p, x, suffix] : std::vector<std::tuple<int, int, float, const char*>> { { 0, 9, 1.0f, "-p0-sync" }, { 2, 40, 1.0f, "-p2-tmp" } })
                {
                    page = sawpagecheck::make ({});
                    page->setVisible (true);
                    sawpagecheck::setValue (*page, p, x);
                    sawpagecheck::showTab (*page, t);
                    shoot (suffix);
                }
                check (name + ": every tab paints", true, juce::String (sawpagecheck::tabCount()) + " tab(s) + 2 states");
            }
        }
        {
            int cut = 0;
            for (const auto& line : sawpagecheck::squeezed())
                cut += line.contains ("\tCUT\t") ? 1 : 0;
            for (const auto& line : ProEditorWindows::pocketSqueezedCaptions())
                cut += line.contains ("\tCUT\t") ? 1 : 0;
            check ("every caption fits its column at 60 % of its size or more", cut == 0, juce::String (cut) + " cut");
        }
        if (shots.isNotEmpty()) // the texts the pages' painting cut (none expected), next to the shots
        {
            juce::File (shots + "-textfit.txt").replaceWithText (textFitLog().joinIntoString ("\n") + "\n");
            juce::File (shots + "-squeezed.txt").replaceWithText (ProEditorWindows::pocketSqueezedCaptions().joinIntoString ("\n") + "\n"
                                                                  + sawpagecheck::squeezed().joinIntoString ("\n") + "\n");
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return result;
    }
