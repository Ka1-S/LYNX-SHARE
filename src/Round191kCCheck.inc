    // Round 191k-C (0.1.35 follow-up), the parts that need the project file (JUCE; the engine parts are in
    // tests/Follow191kCTests.inc): Facet EQ's per-band dynamics (191k-6) and a channel's Velocity slot (191k-7) leave the
    // .lynx text as it was while unused and are saved / read back when set; every copy for an older LYNX drops them with
    // one line; the 0.1.26 target (191h D6) and sub-round A's 0.1.35 fields in the older targets.
    // --round191kctest <report> runs it alone; --selftest runs it too.
    juce::String round191kcCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto linesOf = [] (const olderlynx::Copy& copy) {
            juce::String text;
            for (const auto& l : copy.lost)
                text << juce::String (l.text) << "\n";
            return text;
        };
        juce::String error;

        // ---- 191k-6: Facet EQ's per-band dynamics in the project file
        {
            auto song = Song::makeDefault();
            auto slot = makeEffectSlot (EffectKind::facetEq);
            slot.params[(std::size_t) facet::param (1, 0)] = facet::shapeValue (facet::Shape::bell);
            slot.params[(std::size_t) (facet::rangeParam0 + 1)] = facet::rangeValue (-15.0);
            song.mixer[1].effects.push_back (slot);
            const auto before = ProjectFile::toJson (song, false);
            auto back = ProjectFile::fromJson (before, error);
            check ("191k-6 a dynamic band without its own settings: the .lynx text reads back the same",
                   back && ProjectFile::toJson (*back, false) == before && back->mixer[1].effects.back().params == slot.params);
            auto& params = song.mixer[1].effects.back().params;
            params[(std::size_t) facet::bandAttackParam0 + 1] = facet::bandTimeValue (0.2f);
            params[(std::size_t) facet::sideChainParam0 + 1] = facet::sideChainValue (true, true);
            params[(std::size_t) facet::sideLowParam0 + 1] = facet::sideHzValue (150.0);
            const auto withBand = ProjectFile::toJson (song, false);
            back = ProjectFile::fromJson (withBand, error);
            check ("191k-6 the band's own attack / side chain are saved and read back", back && back->mixer[1].effects.back().params == params);
            const auto copy = olderlynx::forRelease (withBand, "0.1.33");
            check ("191k-6 a copy for 0.1.33 drops them with one line",
                   copy.ok && linesOf (copy).contains ("Facet EQ's per-band dynamics settings")
                       && (int) juce::JSON::parse (copy.json)["mixer"][1]["effects"][(int) song.mixer[1].effects.size() - 1]["params"].size() <= facet::bandAttackParam0);
        }

        // ---- 191k-7: the channel's Velocity slot in the project file
        {
            auto song = Song::makeDefault();
            const auto before = ProjectFile::toJson (song, false);
            check ("191k-7 no slot: nothing written", ! before.contains ("velocityFx"));
            auto back = ProjectFile::fromJson (before, error);
            check ("191k-7 no slot: the .lynx text reads back the same", back && ! back->channels[0].velocityFx.on && ProjectFile::toJson (*back, false) == before);
            song.channels[0].velocityFx = { true, false, -0.25f, 0.5f, 12.0f, 100, 20, 64, 30, 1, 2 };
            const auto saved = ProjectFile::toJson (song, false);
            back = ProjectFile::fromJson (saved, error);
            check ("191k-7 the slot is saved and read back", saved.contains ("\"velocityFx\"") && back && back->channels[0].velocityFx == song.channels[0].velocityFx);
            const auto copy = olderlynx::forRelease (saved, "0.1.33");
            int sound = 0;
            for (const auto& l : copy.lost)
                sound += juce::String (l.text).startsWith ("The Velocity slot") && l.sound ? 1 : 0;
            check ("191k-7 a copy for 0.1.33 drops it with one sound line", copy.ok && sound == 1 && ! copy.json.contains ("velocityFx"));
        }

        // ---- 191h D6: the 0.1.26 target
        {
            check ("D6 the targets, newest first, down to 0.1.26",
                   olderlynx::releases().joinIntoString (" ") == "0.1.33 0.1.32 0.1.31 0.1.30 0.1.29 0.1.28 0.1.27 0.1.26");
            // the default song: the 0.1.26 step adds no line to the 0.1.27 copy's (those are the older steps')
            const auto plain = olderlynx::forRelease (Song::makeDefault(), "0.1.26"), plain127 = olderlynx::forRelease (Song::makeDefault(), "0.1.27");
            juce::StringArray added;
            for (const auto& l : plain.lost)
                if (! linesOf (plain127).contains (juce::String (l.text)))
                    added.add (juce::String (l.text));
            log << "     default song, 0.1.27 copy: " << linesOf (plain127).replace ("\n", " | ") << "\n";
            check ("D6 the default song: no 0.1.26 line" + (added.isEmpty() ? juce::String() : " (" + added.joinIntoString (" | ") + ")"), plain.ok && added.isEmpty());
            auto song = Song::makeDefault();
            song.channels[0].misc.levels.volume = 0.5f;
            song.channels[1].sampler.stretchMul = 2;
            song.patternClipTakeover = true;
            song.loopOff = true;
            song.mixer[1].effects.push_back (makeEffectSlot (EffectKind::pocketComb));
            song.mixer[1].effects.push_back (makeEffectSlot (EffectKind::edison));
            const auto json = ProjectFile::toJson (song, false);
            const auto copy = olderlynx::forRelease (json, "0.1.26");
            const auto text = linesOf (copy);
            for (const char* line : { "FL Studio Mobile effects are not in this release", "Edison is not in this release", "The Levels adjustment",
                                      "Sampler settings (the audio's key", "Pattern clip takeover", "The Chord pad's chord set" })
                check (juce::String ("D6 0.1.26 line: ") + line, text.contains (line));
            const auto root = juce::JSON::parse (copy.json);
            check ("D6 stamped 0.1.26, 0.1.27's song fields gone",
                   copy.ok && root["savedBy"].toString() == "0.1.26" && ! root.hasProperty ("patternClipTakeover") && ! root.hasProperty ("loopOff"));
            check ("D6 0.1.27's effect kinds / Levels / Sampler keys gone",
                   ! copy.json.contains ("pocketComb") && ! copy.json.contains ("\"edison\"") && ! copy.json.contains ("\"levels\"") && ! copy.json.contains ("stretchMul"));
            check ("D6 the slots keep their places", root["mixer"][1]["effects"].size() == (int) song.mixer[1].effects.size());
            const auto for127 = olderlynx::forRelease (json, "0.1.27");
            check ("D6 the 0.1.27 copy keeps them", for127.ok && for127.json.contains ("pocketComb") && for127.json.contains ("stretchMul"));
            check ("D6 the copy reads in this build", ProjectFile::fromJson (copy.json, error).has_value());
        }

        // ---- sub-round A's 0.1.35 fields (FLM velocity -> pan law, 3x Osc state version 15) in every older target
        {
            auto json = juce::JSON::parse (ProjectFile::toJson (Song::makeDefault(), false));
            auto* c0 = json["channels"][0].getDynamicObject();
            auto* c1 = json["channels"][1].getDynamicObject();
            check ("A-fields the default song has two channels", c0 != nullptr && c1 != nullptr);
            if (c0 != nullptr && c1 != nullptr)
            {
                auto* misc = new juce::DynamicObject();
                misc->setProperty ("velocityTrackingFlm", juce::Array<juce::var> { 1.5, 0.2 });
                c0->setProperty ("misc", juce::var (misc));
                std::vector<std::uint8_t> state (64, 0); // (a stand-in: the version word, a body, the Free Run flags of osc 1 and 3)
                state[0] = 15;
                state[60] = 5;
                c1->setProperty ("instrument", "threeosc");
                c1->setProperty ("pluginState", juce::Base64::toBase64 (state.data(), state.size()));
                for (const char* release : { "0.1.33", "0.1.26" })
                {
                    const auto copy = olderlynx::forRelease (juce::JSON::toString (json, true), release);
                    const auto text = linesOf (copy);
                    const auto root = juce::JSON::parse (copy.json);
                    juce::MemoryOutputStream decoded;
                    const auto read = juce::Base64::convertFromBase64 (decoded, root["channels"][1]["pluginState"].toString());
                    check (juce::String ("A-fields ") + release + ": FLM tracking and Free Run lines, the field gone, the state version 14",
                           copy.ok && text.contains ("FL Studio Mobile 3x Osc channels pan by FL's velocity tracking curve")
                               && text.contains ("3x Osc Free Run is not in that LYNX version") && ! copy.json.contains ("velocityTrackingFlm") && read
                               && decoded.getDataSize() == 60 && static_cast<const std::uint8_t*> (decoded.getData())[0] == 14);
                }
            }
        }
        return result;
    }
