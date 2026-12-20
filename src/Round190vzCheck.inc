    // Round 190vz (0.1.34 RC, from round 190vw's run): a 0.1.33 copy in a 0.1.34 Online session silently dropped the host's
    // Diptych (its slot stayed empty, -21.9 against -21.2 dBFS) and no side said anything: the gate (live::insertItemsSince)
    // still read "0.1.33". The gate is now live::itemBoundaries, which must follow the "Save a copy for an older LYNX" steps
    // (olderlynx::releases()): every release step from 0.1.32's on needs an entry after it and no later than the next release.
    // Checks: that rule against this build's real step list; the gate for this build and its neighbours; the three notices
    // (Diptych only, host and guest, and the appended line) translated in every language. No protocol change.
    // Included in the app class of Main.cpp; --round190vztest <report> and --selftest "round190vz". No window, no network.
    juce::String round190vzCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const std::string self = JUCE_APPLICATION_VERSION_STRING;
        // 1. the gate follows the downgrade steps
        const auto releases = olderlynx::releases(); // newest first
        // (before the version bump the build still carries the newest step's number: that step's entry is then the next
        // release, whatever it is)
        std::string next = releases.isEmpty() || safety::compareVersions (self, releases[0].toStdString()) > 0 ? self : std::string();
        bool allCovered = true;
        juce::String uncovered;
        for (const auto& r : releases)
        {
            const std::string step = r.toStdString();
            if (safety::compareVersions (step, live::insertItemsSince) < 0 && step != "0.1.32")
                break;
            bool covered = false;
            for (const char* b : live::itemBoundaries)
                covered = covered || (safety::compareVersions (b, step) > 0 && (next.empty() || safety::compareVersions (b, next) <= 0));
            if (! covered)
            {
                allCovered = false;
                uncovered << step << " ";
            }
            next = step;
        }
        check ("every release step has its live-session gate entry (live::itemBoundaries)", allCovered && ! releases.isEmpty(), "missing after: " + uncovered);
        check ("this build has the Diptych gate", safety::compareVersions (self, live::diptychSince) >= 0, juce::String (self));
        // 2. the gate, as the host (accept) and the guest (first snapshot) use it
        struct Case
        {
            const char* other;
            bool items, diptych;
        };
        for (const auto& c : { Case { "0.1.33", false, true }, Case { "0.1.33.1", false, true }, Case { "0.1.32", true, true },
                               Case { "0.1.31.2", true, true }, Case { "0.1.34", false, false }, Case { "", false, false } })
            check ("0.1.34 meets " + juce::String (*c.other ? c.other : "(no version)") + ": items " + (c.items ? "noticed" : "silent")
                       + ", Diptych " + (c.diptych ? "noticed" : "silent"),
                   live::missesInsertItems (c.other, "0.1.34") == c.items && live::missesDiptych (c.other, "0.1.34") == c.diptych
                       && live::missesLiveItems (c.other, "0.1.34") == (c.items || c.diptych) && ! live::missesLiveItems (c.other, c.other));
        check ("a 0.1.33 build keeps the 0.1.32 notice without Diptych", live::missesInsertItems ("0.1.32", "0.1.33") && ! live::missesDiptych ("0.1.32", "0.1.33"));
        // 3. the notices in every language
        const char* const hostDiptych = "{0} uses LYNX SHARE {1}: update it so the Diptych effect stays in sync";
        const char* const guestDiptych = "The host uses LYNX SHARE {0}: ask the host to update it so the Diptych effect stays in sync";
        const char* const toolate = "Its version also lacks the Diptych effect: updating adds it.";
        const auto languageWas = i18n::current();
        int languages = 0;
        juce::StringArray untranslated;
        for (const auto& l : i18n::languages())
        {
            const juce::String id (l.id);
            if (id == "en")
                continue;
            ++languages;
            i18n::apply (id);
            const auto a = tr (hostDiptych, { "Ana", "0.1.33" }), b = tr (guestDiptych, { "0.1.33" }), c = tr (toolate);
            const bool ok = a != juce::String (hostDiptych).replace ("{0}", "Ana").replace ("{1}", "0.1.33") && a.contains ("Ana") && a.contains ("0.1.33")
                         && ! a.contains ("{") && b != juce::String (guestDiptych).replace ("{0}", "0.1.33") && b.contains ("0.1.33") && ! b.contains ("{")
                         && c != juce::String (toolate) && c.isNotEmpty();
            if (! ok)
                untranslated.add (id);
        }
        i18n::apply ("en");
        check ("the three notices translated in " + juce::String (languages) + " languages", languages == 14 && untranslated.isEmpty(), untranslated.joinIntoString (", "));
        check ("host notice in English", tr (hostDiptych, { "Ana", "0.1.33" }) == "Ana uses LYNX SHARE 0.1.33: update it so the Diptych effect stays in sync");
        check ("guest notice in English", tr (guestDiptych, { "0.1.33" }) == "The host uses LYNX SHARE 0.1.33: ask the host to update it so the Diptych effect stays in sync");
        i18n::apply (languageWas);
        return result;
    }
