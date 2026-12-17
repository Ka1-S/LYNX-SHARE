    // Round 190zo-B (audit 190zl finding 7): what creating a native instrument costs on the UI path, without the Remote
    // Control API's transaction: per engine, 4 channels added one after the other to an offline engine as the Channel
    // Rack adds one (natives::makeChannel, then AudioEngine::editSong, whose publish builds the rack with the app's own
    // factories: the sample library, FL's files), each timed (ms) and counted (message-thread instructions, Linux).
    // The first of a kind in the process is the cold one (static tables, decoded samples, FL file reads).
    // LYNX --createbench190zob <report.tsv> [name,name...] (a measurement route, not part of --selftest)
    juce::String createBench190zoB (const juce::String& onlyList)
    {
        using namespace lynx;
        juce::StringArray only;
        only.addTokens (onlyList.toLowerCase(), ",", "");
        only.trim();
        only.removeEmptyStrings();
        juce::StringArray rows { "name\tinstance\tmake_ms\tmake_minstr\tedit_ms\tedit_minstr\tchannels" };
        const platform::ThreadInstructions counter;
        for (const auto& e : natives::instrumentEngines())
        {
            const auto name = juce::String (e.name);
            if (! only.isEmpty() && ! only.contains (name.toLowerCase()))
                continue;
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            offline.dispatchPendingMessages();
            for (int i = 0; i < 4; ++i)
            {
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                const auto i0 = counter.now();
                auto channel = natives::makeChannel (e.kind, flStudioAccess());
                const auto i1 = counter.now();
                const auto t1 = juce::Time::getMillisecondCounterHiRes();
                if (! channel)
                {
                    rows.add (name + "\t" + juce::String (i) + "\tno channel (needs FL Studio)\t\t\t\t");
                    break;
                }
                offline.editSong ([&] (Song& s) { s.channels.push_back (*channel); });
                offline.dispatchPendingMessages();
                const auto i2 = counter.now();
                const auto t2 = juce::Time::getMillisecondCounterHiRes();
                const auto minstr = [] (long long a, long long b) { return a >= 0 && b >= a ? juce::String ((double) (b - a) / 1.0e6, 2) : juce::String ("-1"); };
                rows.add (name + "\t" + juce::String (i) + "\t" + juce::String (t1 - t0, 2) + "\t" + minstr (i0, i1) + "\t" + juce::String (t2 - t1, 2) + "\t"
                          + minstr (i1, i2) + "\t" + juce::String ((int) offline.getSong().channels.size()));
            }
        }
        return rows.joinIntoString ("\n") + "\n";
    }
