    // Round 190zu-C (0.1.35 engine part 10, 190zq owner decisions 9 / 12): the new .lynx fields. Included in the app class of
    // Main.cpp; LYNX --dec190zuctest <report> (headless, no window). EffectSlot::sideTap / sideMono and Song::panLawDb are
    // written only when not their default (a project without them saves the same bytes) and read back.
    juce::String decision190zuCCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        auto song = Song::makeDefault();
        while (song.mixer.size() < 3)
            song.mixer.push_back (MixerTrack {});
        auto comp = makeEffectSlot (EffectKind::compressor);
        comp.sidechain = 1;
        song.mixer[2].effects.push_back (comp);
        const auto plain = ProjectFile::toJson (song, false);
        check ("default: no sideTap / sideMono / panLawDb written", ! plain.contains ("\"sideTap\"") && ! plain.contains ("\"sideMono\"") && ! plain.contains ("\"panLawDb\""));
        for (const auto tap : { EffectSlot::SideTap::preFx, EffectSlot::SideTap::postFx, EffectSlot::SideTap::postMixer })
            for (const auto mono : { false, true })
            {
                auto s = song;
                s.mixer[2].effects[0].sideTap = tap;
                s.mixer[2].effects[0].sideMono = mono;
                const auto json = ProjectFile::toJson (s, false);
                juce::String error;
                const auto back = ProjectFile::fromJson (json, error);
                const auto& fx = back ? back->mixer[2].effects[0] : comp;
                check ("sideTap " + juce::String ((int) tap) + " mono " + juce::String ((int) mono) + " round trip",
                       back && fx.sideTap == tap && fx.sideMono == mono && fx.sidechain == 1
                           && json.contains ("\"sideTap\"") == (tap != EffectSlot::SideTap::postMixer) && json.contains ("\"sideMono\"") == mono);
                if (tap == EffectSlot::SideTap::postMixer && ! mono)
                    check ("postMixer, not mono: the same text as the default", json == plain);
            }
        for (std::uint8_t law = 0; law <= 4; ++law)
        {
            auto s = song;
            s.panLawDb = law;
            const auto json = ProjectFile::toJson (s, false);
            juce::String error;
            const auto back = ProjectFile::fromJson (json, error);
            check ("panLawDb " + juce::String ((int) law) + " round trip", back && back->panLawDb == law && json.contains ("\"panLawDb\"") == (law != 0));
            // with FL's triangular law too (the channels' law stays FL's)
            s.panTriangular = true;
            const auto back2 = ProjectFile::fromJson (ProjectFile::toJson (s, false), error);
            check ("panLawDb " + juce::String ((int) law) + " + triangular", back2 && back2->panLawDb == law && back2->panTriangular);
        }
        return result;
    }
