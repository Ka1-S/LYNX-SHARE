    // --midi190zbashot <prefix> (round 190zb, sub-round a): off screen at 100 % and @150 in en / de / ru / pt-BR:
    //   - FL's "Mapping" window (DFM TEnvMapForm; FL captions it "Note on velocity mapping"), straight and with a bent
    //     three-point curve: <prefix>-mapping-<lang>[@150].png
    //   - the metronome menu's LYNX items (extra "metronome.accents" on): <prefix>-metronome-<lang>[@150].png
    // and the checks behind them in <prefix>-checks.txt (result=OK / FAIL): the buttons' captions fit, Reset gives the
    // straight line back, Accept hands the curve over, the new texts are translated in every language. An empty prefix
    // writes no picture (for a --selftest item).
    bool runMidi190zbaShot (const juce::String& prefix, juce::String* selftestResult = nullptr)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        juce::StringArray checks;
        bool allOk = true;
        const auto check = [&checks, &allOk] (const juce::String& what, bool ok) {
            checks.add ((ok ? "ok   " : "FAIL ") + what);
            allOk = allOk && ok;
        };
        const auto both = [&prefix] (juce::Component& c, const juce::String& name) {
            if (prefix.isEmpty())
                return;
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
        };
        // every button caption fits its button (the LookAndFeel's text button font, 8 px of margin)
        const std::function<bool (juce::Component&, juce::String&)> captionsFit = [&captionsFit] (juce::Component& c, juce::String& bad) {
            auto ok = true;
            if (auto* b = dynamic_cast<juce::TextButton*> (&c))
            {
                const auto font = c.getLookAndFeel().getTextButtonFont (*b, b->getHeight());
                const auto width = juce::GlyphArrangement::getStringWidth (font, b->getButtonText());
                if (width > (float) b->getWidth() - 8.0f)
                {
                    bad << b->getButtonText() << " (" << juce::String (width, 1) << " > " << (b->getWidth() - 8) << ") ";
                    ok = false;
                }
            }
            for (auto* child : c.getChildren())
                ok = captionsFit (*child, bad) && ok;
            return ok;
        };

        const auto before = i18n::current();
        for (const char* lang : { "en", "de", "ru", "pt-BR" })
        {
            i18n::apply (lang);
            std::vector<velmap::Point> accepted;
            auto panel = makeMappingCurvePanel (velmap::straight(), [&accepted] (std::vector<velmap::Point> p) { accepted = std::move (p); });
            panel->setVisible (true);
            panel->resized();
            juce::String bad;
            check (juce::String (lang) + ": the Mapping window's buttons fit their captions", captionsFit (*panel, bad));
            if (bad.isNotEmpty())
                checks.add ("     " + bad);
            check (juce::String (lang) + ": the window keeps FL's proportions (227 x 292 form units x 1.3)",
                   panel->getWidth() == juce::roundToInt (227 * 1.3f) && panel->getHeight() == juce::roundToInt (292 * 1.3f));
            both (*panel, "mapping-straight-" + juce::String (lang));
            auto bent = velmap::straight();
            velmap::addPoint (bent, 0.35f, 0.6f);
            velmap::setTension (bent, 2, -0.4f);
            mappingCurvePanelSetPoints (*panel, bent);
            both (*panel, "mapping-" + juce::String (lang));
            mappingCurvePanelPress (*panel, 0); // Reset
            check (juce::String (lang) + ": Reset gives FL's straight line back", velmap::isStraight (mappingCurvePanelPoints (*panel)));
            mappingCurvePanelSetPoints (*panel, bent);
            mappingCurvePanelPress (*panel, 1); // Accept
            check (juce::String (lang) + ": Accept hands the curve over", accepted == bent);

            // the metronome menu's LYNX items (the extra on; the FL menu itself is unchanged with it off)
            const auto wasOn = metronome::extrasOn.load();
            juce::PopupMenu off;
            metronome::extrasOn.store (false);
            workflowextras::addMetronomeExtraItems (off, 4, {});
            check (juce::String (lang) + ": with the extra off the metronome menu gets nothing", off.getNumItems() == 0);
            metronome::extrasOn.store (true);
            juce::PopupMenu menu;
            menu.addSectionHeader (tr ("Metronome sound"));
            for (int i = 0; i < metronome::soundCount; ++i)
                menu.addItem (tr (metronome::soundName (i)), true, i == metronome::defaultSound, [] {});
            workflowextras::addMetronomeExtraItems (menu, 4, {});
            metronome::extrasOn.store (wasOn);
            if (prefix.isNotEmpty())
                for (const auto scale : { 1.0f, 1.5f })
                {
                    lynx::shot::scaleOverride() = scale;
                    saveMenus (juce::StringArray { tr ("Metronome") }, std::vector<juce::PopupMenu> { menu },
                               prefix + "-metronome-" + juce::String (lang) + (scale > 1.0f ? "@150.png" : ".png"));
                }
            lynx::shot::scaleOverride() = 0.0f;
        }
        i18n::apply (before);

        // the new texts are in every table
        {
            juce::StringArray untranslated;
            for (const auto& language : i18n::languages())
            {
                const juce::String lang (language.id);
                if (lang == "en")
                    continue;
                i18n::apply (lang);
                for (const char* key : { "Note on velocity mapping", "Edit mapping curve", "Back to the straight line", "Subdivisions (LYNX)",
                                         "Accents (LYNX)", "First beat (FL Studio)", "Beats only", "Eighths", "Triplets", "Sixteenths",
                                         "Controller kind (LYNX)", "Step edit: step {0}", "Step edit: the step follows the snap" })
                    // (French writes "Subdivisions" and "Accents" as English does: the same words are its translation)
                    if (tr (key) == juce::String (key)
                        && ! (lang == "fr" && (juce::String (key) == "Subdivisions (LYNX)" || juce::String (key) == "Accents (LYNX)")))
                        untranslated.add (lang + ": " + key);
            }
            i18n::apply (before);
            check ("the new texts are translated in every language", untranslated.isEmpty());
            if (! untranslated.isEmpty())
                checks.add ("     " + untranslated.joinIntoString (", "));
        }

        checks.add (juce::String ("result=") + (allOk ? "OK" : "FAIL"));
        if (prefix.isNotEmpty())
            juce::File (prefix + "-checks.txt").replaceWithText (checks.joinIntoString ("\n") + "\n");
        if (selftestResult != nullptr)
            *selftestResult = allOk ? "OK" : "ERROR " + checks.joinIntoString ("; ");
        return allOk;
    }
