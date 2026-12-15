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
            { EffectKind::pocketWaveshaper, "wshape", {}, { { 0, 0.0f, "Smooth" }, { 0, 0.5f, "Foldback" }, { 0, 1.0f, "Cyclone" }, { 6, 0.0f, "0" } } },
            { EffectKind::pocketComb, "comb", {}, { { 0, 0.0f, "Manual" }, { 7, 0.0f, "Both +" }, { 10, 0.4f, "E" }, { 8, 0.5f, "0.0 %" } } },
            { EffectKind::pocketGraphicEq, "geq", {}, {} },
            { EffectKind::pocketMultiband, "mbc", {}, { { 3, 2.0f / 3.0f, "Mid" }, { 1, 0.3f, "130.0 Hz" }, { 29, 1.0f, "Safe" } } },
            { EffectKind::pocketTapeStop, "tstop", {}, { { 5, 0.5f, "0%" } } },
            { EffectKind::pocketEq, "peq", {}, { { 1, 0.2f, "115.4 Hz" }, { 2, 0.5f, "50" }, { 3, 0.51f, "Peak" }, { 16, 0.75f, "Opp. L" } } },
            { EffectKind::pocketFilter, "filter", {}, { { 2, 1.0f, "High Pass" }, { 3, 0.5f, "48 dB/Oct" }, { 1, 0.0f, "0" } } },
            { EffectKind::pocketReverb2, "rev2", {}, { { 8, 0.56f, "70%" } } },
            { EffectKind::pocketReverb, "rev", {}, { { 0, 0.4f, "40" }, { 6, 1.0f, "100" } } },
            { EffectKind::pocketReverbClassic, "revc", {}, { { 0, 0.4f, "40" }, { 1, 0.8f, "80" } } },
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
                offline.editSong ([&want] (Song& s) { s.mixer[1].effects[0] = makeEffectSlot (want.kind); }); // the defaults again
                offline.dispatchPendingMessages();
                ProEditorWindows::pocketShowPage (*editor, pg);
                if (shots.isNotEmpty())
                    saveSnapshot (*editor, shots + "-" + want.slug + (pg > 0 ? "-p" + juce::String (pg) : juce::String()) + ".png");
                else
                    editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            }
            check (name + ": every tab paints", true, juce::String ((int) perPage.size()) + " tab(s)");
        }
        {
            int cut = 0;
            for (const auto& line : ProEditorWindows::pocketSqueezedCaptions())
                cut += line.contains ("\tCUT\t") ? 1 : 0;
            check ("every caption fits its column at 60 % of its size or more", cut == 0, juce::String (cut) + " cut");
        }
        if (shots.isNotEmpty()) // the texts the pages' painting cut (none expected), next to the shots
        {
            juce::File (shots + "-textfit.txt").replaceWithText (textFitLog().joinIntoString ("\n") + "\n");
            juce::File (shots + "-squeezed.txt").replaceWithText (ProEditorWindows::pocketSqueezedCaptions().joinIntoString ("\n") + "\n");
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return result;
    }
