    // Round 190ts (0.1.33 block E, "hosted plugin memory [32]"): the memory N instances of one hosted plugin take, through
    // LYNX's wrapper or through JUCE alone (the plugin's own memory: what any JUCE host pays), so LYNX's own share per
    // instance can be told apart. Included in the app class of Main.cpp.
    //   LYNX --hostmem190ts <plugin file> <report.txt> [--counts 1,8,16,32] [--how lynx|raw] [--blocks B] [--buffer N]
    // For each count the instances are made (the first type of the file; an instrument gets a chord held), prepared at
    // 44.1 kHz with the buffer, B blocks played through each, then the process's memory is read (Linux: smaps_rollup's
    // Rss / private / anonymous; Windows: private bytes and the working set) and all are destroyed before the next count.
    // "lynx" makes them as a project's plugin channel does (PluginHost::createInstrument: LYNX's PluginInstrument with its
    // queues and buffers, the same block size LYNX prepares); "raw" with juce::AudioPluginFormatManager at the device's block.
    static juce::String processMemory190ts()
    {
       #if JUCE_WINDOWS
        PROCESS_MEMORY_COUNTERS_EX counters {};
        if (GetProcessMemoryInfo (GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &counters, sizeof (counters)))
            return "private_mb=" + juce::String ((double) counters.PrivateUsage / 1048576.0, 1) + " ws_mb="
                   + juce::String ((double) counters.WorkingSetSize / 1048576.0, 1);
        return "private_mb=? ws_mb=?";
       #elif JUCE_LINUX
        juce::StringArray lines;
        lines.addLines (juce::File ("/proc/self/smaps_rollup").loadFileAsString());
        auto kb = [&lines] (const char* key) {
            for (const auto& l : lines)
                if (l.startsWith (key))
                    return l.fromFirstOccurrenceOf (":", false, false).trim().getLargeIntValue();
            return (juce::int64) 0;
        };
        const auto mb = [] (juce::int64 k) { return juce::String ((double) k / 1024.0, 1); };
        // the plugin processes (separate-process modes): their private memory, summed
        juce::int64 kids = 0, kidCount = 0;
        for (const auto& task : juce::File ("/proc/self/task").findChildFiles (juce::File::findDirectories, false))
            for (const auto& pid : juce::StringArray::fromTokens (task.getChildFile ("children").loadFileAsString(), " \n", ""))
                if (pid.getIntValue() > 0)
                {
                    juce::StringArray k;
                    k.addLines (juce::File ("/proc/" + pid + "/smaps_rollup").loadFileAsString());
                    for (const auto& l : k)
                        if (l.startsWith ("Private_Clean:") || l.startsWith ("Private_Dirty:"))
                            kids += l.fromFirstOccurrenceOf (":", false, false).trim().getLargeIntValue();
                    ++kidCount;
                }
        return "rss_mb=" + mb (kb ("Rss:")) + " private_mb=" + mb (kb ("Private_Clean:") + kb ("Private_Dirty:")) + " anon_mb="
               + mb (kb ("Anonymous:")) + " children=" + juce::String (kidCount) + " children_private_mb=" + mb (kids);
       #else
        return "memory=?";
       #endif
    }

    void runHostMem190ts (const juce::File& pluginFile, const juce::File& report, const juce::String& countList, const juce::String& how,
                          int blocks, int block)
    {
        auto text = std::make_shared<juce::String>();
        auto step = [report, text] (const juce::String& line) { *text << line << "\n"; report.replaceWithText (*text); };
        const auto rate = 44100.0;
        step ("hostmem (round 190ts): " + pluginFile.getFullPathName() + ", how=" + how + ", buffer " + juce::String (block) + ", "
              + juce::String (blocks) + " blocks each");
        lynx::setPluginSandboxAlerts (false);
        // "sandbox": as "lynx", each instance in a process of its own (Options › "Run plugins in a separate process")
        lynx::setPluginSandboxMode (how == "sandbox" ? lynx::SandboxMode::perPlugin : lynx::SandboxMode::inProcess);
        lynx::PluginHost host (false);
        host.addPluginFile (pluginFile);
        std::optional<juce::PluginDescription> type; // (a copy: getTypes() hands out a temporary list)
        for (const auto& t : host.getKnownPlugins().getTypes())
            if (juce::File (t.fileOrIdentifier) == pluginFile || t.fileOrIdentifier == pluginFile.getFullPathName())
            {
                type = t;
                break;
            }
        if (! type)
        {
            step ("FAIL: no plugin type in the file");
            setApplicationReturnValue (1);
            quit();
            return;
        }
        const auto description = *type;
        step ("plugin " + description.name + " (" + description.pluginFormatName + ", " + (description.isInstrument ? "instrument" : "effect") + ")");
        step ("before: " + processMemory190ts());
        juce::AudioPluginFormatManager formats;
        lynx::addPluginFormats (formats);
        for (const auto& countText : juce::StringArray::fromTokens (countList, ",", ""))
        {
            const auto count = juce::jlimit (1, 256, countText.getIntValue());
            std::vector<std::unique_ptr<juce::AudioPluginInstance>> raw;
            std::vector<std::shared_ptr<lynx::Instrument>> wrapped;
            std::vector<std::shared_ptr<lynx::Effect>> wrappedFx;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int k = 0; k < count; ++k)
            {
                if (how == "raw")
                {
                    juce::String error;
                    auto instance = formats.createPluginInstance (description, rate, block, error);
                    if (instance == nullptr)
                    {
                        step ("FAIL create " + juce::String (k) + ": " + error);
                        break;
                    }
                    instance->enableAllBuses();
                    instance->setRateAndBufferSizeDetails (rate, block);
                    instance->prepareToPlay (rate, block);
                    raw.push_back (std::move (instance));
                }
                else
                {
                    lynx::PluginRef ref;
                    ref.id = description.createIdentifierString().toStdString();
                    ref.name = description.name.toStdString();
                    juce::String error;
                    if (description.isInstrument)
                    {
                        if (auto i = host.makeInstrument (ref, rate, &error))
                            wrapped.push_back (std::move (i));
                        else
                            step ("FAIL create " + juce::String (k) + ": " + error);
                    }
                    else if (auto e = host.makeEffect (ref, rate, &error))
                        wrappedFx.push_back (std::move (e));
                    else
                        step ("FAIL create " + juce::String (k) + ": " + error);
                }
            }
            const auto made = juce::Time::getMillisecondCounterHiRes();
            // play: a chord held through the blocks (an instrument), a sine through an effect
            juce::AudioBuffer<float> buffer (64, block);
            std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
            for (auto& i : wrapped)
                for (const int key : { 48, 55, 60, 64, 67 })
                    i->noteOn (key, 0.8f);
            juce::MidiBuffer midi;
            for (int b = 0; b < blocks; ++b)
            {
                for (auto& p : raw)
                {
                    buffer.setSize (juce::jmax (2, juce::jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels())), block, false, false, true);
                    buffer.clear();
                    midi.clear();
                    if (b == 0 && p->acceptsMidi())
                        for (const int key : { 48, 55, 60, 64, 67 })
                            midi.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) 100), 0);
                    if (! p->acceptsMidi())
                        for (int s = 0; s < block; ++s)
                            buffer.setSample (0, s, 0.25f * std::sin ((float) (b * block + s) * 0.05f));
                    p->processBlock (buffer, midi);
                }
                for (auto& i : wrapped)
                {
                    std::fill (l.begin(), l.end(), 0.0f);
                    std::fill (r.begin(), r.end(), 0.0f);
                    i->beginChunk (block);
                    i->render (l.data(), r.data(), block, 1.0f, 1.0f);
                }
                for (auto& e : wrappedFx)
                {
                    for (int s = 0; s < block; ++s)
                        l[(std::size_t) s] = r[(std::size_t) s] = 0.25f * std::sin ((float) (b * block + s) * 0.05f);
                    lynx::EffectParams params {};
                    e->process (l.data(), r.data(), block, params, 120.0);
                }
            }
            step ("count " + juce::String (count) + ": made " + juce::String ((int) (raw.size() + wrapped.size() + wrappedFx.size())) + " in "
                  + juce::String (made - t0, 0) + " ms; " + processMemory190ts());
            raw.clear();
            wrapped.clear();
            wrappedFx.clear();
            step ("  after release: " + processMemory190ts());
        }
        step ("result=OK");
        setApplicationReturnValue (0);
        quit();
    }
