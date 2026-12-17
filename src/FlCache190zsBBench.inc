    // Round 190zs-B (follow-up 5b): what natives::makeChannel costs per new channel with FL's preset folders and files read
    // through the process cache (NativeEngines.h withFileCache) and without it (the old way), in one binary: per engine
    // and mode, the first channel (cold for that engine), one right after (warm), and one 6 s later (the app's own 5 s
    // listing memo has run out, as between two channels a user adds); each channel compared with the old way's.
    // LYNX --flcachebench190zsb <report.tsv> [name,name...] (a measurement route, not part of --selftest)
    juce::String flCacheBench190zsB (const juce::String& onlyList)
    {
        using namespace lynx;
        juce::StringArray only;
        only.addTokens (onlyList.toLowerCase(), ",", "");
        only.trim();
        only.removeEmptyStrings();
        juce::StringArray rows { "name\tmode\tcold_ms\twarm_ms\twarm6s_ms\tsame_as_off\tlist_hits\tread_hits\tbytes_held" };
        const auto& fl = flStudioAccess();
        const auto wasOn = natives::flcache::enabled();
        for (const auto& e : natives::instrumentEngines())
        {
            const auto name = juce::String (e.name);
            if (! only.isEmpty() && ! only.contains (name.toLowerCase()))
                continue;
            std::optional<ChannelDef> reference;
            for (const auto on : { false, true })
            {
                natives::flcache::setEnabled (on);
                natives::flcache::clear();
                double ms[3] {};
                bool same = true;
                for (int i = 0; i < 3; ++i)
                {
                    if (i == 2)
                        juce::Thread::sleep (6000);
                    const auto t0 = juce::Time::getMillisecondCounterHiRes();
                    const auto made = natives::makeChannel (e.kind, fl);
                    ms[i] = juce::Time::getMillisecondCounterHiRes() - t0;
                    if (! on && i == 0)
                        reference = made;
                    else
                        same = same && made.has_value() == reference.has_value() && (! made.has_value() || *made == *reference);
                }
                const auto st = natives::flcache::stats();
                rows.add (name + "\t" + (on ? "cache" : "off") + "\t" + juce::String (ms[0], 2) + "\t" + juce::String (ms[1], 2) + "\t" + juce::String (ms[2], 2)
                          + "\t" + (same ? "yes" : "NO") + "\t" + juce::String ((juce::int64) st.listHits) + "\t" + juce::String ((juce::int64) st.readHits)
                          + "\t" + juce::String ((juce::int64) st.bytesHeld));
            }
        }
        natives::flcache::setEnabled (wasOn);
        return rows.joinIntoString ("\n") + "\n";
    }
