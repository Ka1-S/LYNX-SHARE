    // --uhe190sjtest report.txt plugin.vst3 [plugin.vst3 ...] (round 190sj, issue #329 / #255): the steps of #329's report
    // with any VST3 / CLAP instruments: the first one's editor opened and closed, the next one loaded, its editor opened and
    // closed, the plugin removed 11 s later (the song's removal: the rack's retired state lets it go on the message thread,
    // as in the report's frames); then all loaded again with every editor open at once, closed, and removed together; then
    // removed while their editors are still open. Each step is written before it runs: a crash ends the report there.
    void runUhe190sjTest (const juce::String& reportPath, const juce::StringArray& pluginPaths)
    {
        struct Seq final : juce::Timer
        {
            juce::String reportPath, report;
            std::unique_ptr<lynx::AudioEngine> engine;
            std::vector<lynx::PluginRef> refs;
            std::vector<juce::String> names;
            std::vector<std::function<bool()>> steps; // true: go on
            std::size_t at = 0;
            juce::uint32 waitUntil = 0;

            void step (const juce::String& text)
            {
                report << juce::Time::getCurrentTime().toString (false, true, true, true) << " " << text << "\n";
                juce::File (reportPath).replaceWithText (report);
            }
            int channelOf (const std::string& id) const
            {
                const auto& song = engine->getSong();
                for (int c = 0; c < (int) song.channels.size(); ++c)
                    if (song.channels[(std::size_t) c].instrument == lynx::InstrumentKind::plugin && song.channels[(std::size_t) c].plugin.id == id)
                        return c;
                return -1;
            }
            juce::AudioPluginInstance* instanceOf (std::size_t i) const
            {
                const auto c = channelOf (refs[i].id);
                if (c < 0)
                    return nullptr;
                if (auto* p = dynamic_cast<lynx::PluginInstrument*> (engine->getChannelInstrument (c).get()))
                    return &p->getInstance();
                return nullptr;
            }
            void add (std::size_t i)
            {
                step ("loading " + names[i]);
                engine->editSong ([this, i] (lynx::Song& song) {
                    lynx::ChannelDef c;
                    c.name = refs[i].name;
                    c.instrument = lynx::InstrumentKind::plugin;
                    c.plugin = refs[i];
                    song.channels.push_back (c);
                });
            }
            bool hosted (std::size_t i) { return instanceOf (i) != nullptr; }
            void open (std::size_t i)
            {
                auto* inst = instanceOf (i);
                step ("opening the editor of " + names[i] + (inst == nullptr ? " (not hosted)" : ""));
                if (inst == nullptr)
                    return;
                const auto c = channelOf (refs[i].id);
                std::shared_ptr<void> owner = engine->getChannelInstrument (c);
                const auto id = refs[i].id;
                lynx::PluginWindows::open (owner, *inst, inst->getName(),
                                           { engine.get(), [this, id] (lynx::Song& song) -> lynx::PluginRef* {
                                                const auto ch = channelOf (id);
                                                return ch < 0 ? nullptr : &song.channels[(std::size_t) ch].plugin;
                                            }, true, -1, -1 });
                step ("editor open: " + names[i] + " = " + juce::String ((int) lynx::PluginWindows::isOpen (*inst)));
            }
            void close (std::size_t i)
            {
                if (auto* inst = instanceOf (i))
                {
                    step ("closing the editor of " + names[i]);
                    lynx::PluginWindows::close (*inst);
                }
            }
            void remove (std::size_t i)
            {
                step ("removing " + names[i]);
                const auto id = refs[i].id;
                engine->editSong ([this, id] (lynx::Song& song) {
                    if (const auto c = channelOf (id); c >= 0)
                        song.channels.erase (song.channels.begin() + c);
                });
            }
            void wait (int ms) { waitUntil = juce::Time::getMillisecondCounter() + (juce::uint32) ms; }

            void timerCallback() override
            {
                if (juce::Time::getMillisecondCounter() < waitUntil)
                    return;
                while (at < steps.size())
                {
                    const auto next = steps[at++];
                    if (! next())
                    {
                        --at; // (not ready: tried again on the next tick)
                        return;
                    }
                    if (juce::Time::getMillisecondCounter() < waitUntil)
                        return;
                }
                step ("result=OK (no crash)");
                stopTimer();
                lynx::PluginWindows::closeAll();
                juce::JUCEApplicationBase::getInstance()->setApplicationReturnValue (0);
                juce::JUCEApplicationBase::quit();
            }
        };

        auto* test = new Seq();
        test->reportPath = reportPath;
        test->engine = std::make_unique<lynx::AudioEngine> (false);
        auto& host = test->engine->getPluginHost();
        for (const auto& path : pluginPaths)
        {
            host.addPluginFile (juce::File (path));
            for (const auto& type : host.getKnownPlugins().getTypes())
                if (juce::File (type.fileOrIdentifier).getFileName() == juce::File (path).getFileName() || type.fileOrIdentifier == path)
                {
                    lynx::PluginRef ref;
                    ref.id = type.createIdentifierString().toStdString();
                    ref.name = type.name.toStdString();
                    test->refs.push_back (ref);
                    test->names.push_back (type.name + " (" + type.pluginFormatName + " " + type.version + ")");
                    break;
                }
        }
        test->step ("plugins: " + juce::String ((int) test->refs.size()) + " of " + juce::String (pluginPaths.size()));
        const auto n = test->refs.size();
        auto& s = test->steps;
        const auto hostedAll = [test, n] {
            for (std::size_t i = 0; i < n; ++i)
                if (! test->hosted (i))
                    return false;
            return true;
        };
        // 1. #329's steps: A's editor opened and closed; B loaded, its editor opened, closed, B removed 11 s later
        for (std::size_t i = 0; i < n; ++i)
        {
            s.push_back ([test, i] { test->add (i); return true; });
            s.push_back ([test, i] { return test->hosted (i); });
            s.push_back ([test, i] { test->open (i); test->wait (3000); return true; });
            s.push_back ([test, i] { test->close (i); test->wait (i + 1 < test->refs.size() ? 2000 : 11000); return true; });
        }
        if (n > 0)
            s.push_back ([test, n] { test->remove (n - 1); test->wait (3000); return true; });
        for (std::size_t i = 0; i + 1 < n; ++i)
            s.push_back ([test, i] { test->remove (i); test->wait (3000); return true; });
        // 2. all loaded, every editor open at once, closed, removed together 11 s later
        for (std::size_t i = 0; i < n; ++i)
            s.push_back ([test, i] { test->add (i); return true; });
        s.push_back (hostedAll);
        for (std::size_t i = 0; i < n; ++i)
            s.push_back ([test, i] { test->open (i); test->wait (1500); return true; });
        s.push_back ([test] { test->wait (3000); return true; });
        for (std::size_t i = 0; i < n; ++i)
            s.push_back ([test, i] { test->close (i); test->wait (500); return true; });
        s.push_back ([test] { test->wait (11000); return true; });
        for (std::size_t i = 0; i < n; ++i)
            s.push_back ([test, i] { test->remove (i); return true; });
        s.push_back ([test] { test->wait (3000); return true; });
        // 3. removed while every editor is open
        for (std::size_t i = 0; i < n; ++i)
            s.push_back ([test, i] { test->add (i); return true; });
        s.push_back (hostedAll);
        for (std::size_t i = 0; i < n; ++i)
            s.push_back ([test, i] { test->open (i); test->wait (1500); return true; });
        for (std::size_t i = 0; i < n; ++i)
            s.push_back ([test, i] { test->remove (i); test->wait (2000); return true; });
        s.push_back ([test] { test->wait (3000); return true; });
        test->startTimerHz (20);
    }
