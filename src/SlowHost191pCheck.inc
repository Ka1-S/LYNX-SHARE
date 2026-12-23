    // Round 191p's second part (the first is src/Round191pCheck.inc; 0.1.35, a user's report on 0.1.34): what LYNX does with a
    // plugin that is slow (a sampler with a large library), and with a note held over a tempo jump. Included in the app class
    // of Main.cpp; --selftest "slowhost191p" (the cases without a plugin), and
    // --slowhost191ptest <report> [<LYNX Test Slow.clap> [<cases, comma separated>]] (tools/testplugin/lynx_test_slow.c,
    // which logs what the host sends it). Every engine here is LYNX's own, on a stand-in device driven by hand.
    struct SlowHost191p
    {
        juce::String& log;
        juce::File plugin;
        juce::String result = "OK";
        std::optional<juce::PluginDescription> type;

        void check (const juce::String& what, bool ok, const juce::String& detail = {})
        {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        }
        static void env (const char* name, const juce::String& value)
        {
           #if JUCE_WINDOWS
            _putenv_s (name, value.toRawUTF8());
           #else
            setenv (name, value.toRawUTF8(), 1);
           #endif
        }
        static std::string stateOf (int load, int save, int block, double value, bool busy = false)
        {
            const auto text = "load=" + juce::String (load) + " save=" + juce::String (save) + " block=" + juce::String (block) + " value=" + juce::String (value, 4) + (busy ? " busy=1" : " busy=0");
            return juce::MemoryBlock (text.toRawUTF8(), text.getNumBytesAsUTF8()).toBase64Encoding().toStdString();
        }
        static double valueIn (const std::string& base64)
        {
            juce::MemoryBlock b;
            b.fromBase64Encoding (juce::String (base64));
            const auto text = b.toString();
            return text.contains ("value=") ? text.fromLastOccurrenceOf ("value=", false, false).getDoubleValue() : -1.0;
        }
        static double msSince (juce::uint32 start) { return (double) (juce::Time::getMillisecondCounter() - start); }

        struct Device final : juce::AudioIODevice
        {
            explicit Device (int b) : juce::AudioIODevice ("slowhost191p", "test"), block (b) {}
            juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
            juce::Array<int> getAvailableBufferSizes() override { return { block }; }
            int getDefaultBufferSize() override { return block; }
            juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
            void close() override {}
            bool isOpen() override { return true; }
            void start (juce::AudioIODeviceCallback*) override {}
            void stop() override {}
            bool isPlaying() override { return true; }
            juce::String getLastError() override { return {}; }
            int getCurrentBufferSizeSamples() override { return block; }
            double getCurrentSampleRate() override { return 48000.0; }
            int getCurrentBitDepth() override { return 32; }
            juce::BigInteger getActiveOutputChannels() const override { return juce::BigInteger (3); }
            juce::BigInteger getActiveInputChannels() const override { return {}; }
            int getOutputLatencyInSamples() override { return 0; }
            int getInputLatencyInSamples() override { return 0; }
            const int block;
        };

        static juce::AudioPluginInstance* pluginOf (lynx::AudioEngine& e, int channel)
        {
            auto* p = dynamic_cast<lynx::PluginInstrument*> (e.getChannelInstrument (channel).get());
            return p != nullptr ? &p->getInstance() : nullptr;
        }

        // `states`: one LYNX Test Slow channel each; none = LYNX's own synth
        lynx::Song song (const std::vector<std::string>& states)
        {
            using namespace lynx;
            auto s = Song::makeDefault();
            s.mode = PlayMode::song;
            s.bpm = 120.0;
            s.playlist.clear();
            s.patterns.resize (1);
            s.patterns[0].notes.clear();
            while (s.mixer.size() < 2)
                s.mixer.emplace_back();
            for (auto& m : s.mixer)
                m.effects.clear();
            s.channels.clear();
            for (std::size_t i = 0; i < juce::jmax (states.size(), (std::size_t) 1); ++i)
            {
                ChannelDef c;
                c.mixerTrack = 1;
                c.instrument = states.empty() ? InstrumentKind::synth : InstrumentKind::plugin;
                if (! states.empty())
                {
                    c.plugin.id = type->createIdentifierString().toStdString();
                    c.plugin.name = type->name.toStdString();
                    c.plugin.state = states[i];
                }
                s.channels.push_back (c);
                Note n;
                n.channel = (int) i;
                n.key = 60;
                n.length = 64 * ppq;
                s.patterns[0].notes.push_back (n);
            }
            s.patterns[0].lengthTicks = 64 * ppq;
            Clip clip;
            clip.length = 64 * ppq;
            s.playlist.push_back (clip);
            return s;
        }

        // ---- A: a slow state -----------------------------------------------------------------------------------------
        void slowState()
        {
            using namespace lynx;
            const auto before = pluginSandboxMode();
            const auto valueOf = [] (const Song& s, int c) { return valueIn (std::string (s.channels[(std::size_t) c].plugin.state)); };
            // (with audio: a value set reaches the plugin with a block)
            const auto wait = [] (AudioEngine& e, int ms) {
                std::vector<float> l (512), r (512);
                float* outs[] = { l.data(), r.data() };
                juce::AudioIODeviceCallbackContext context;
                for (const auto start = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - start < (juce::uint32) ms;)
                {
                    e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                    e.dispatchPendingMessages();
                    juce::Thread::sleep (10);
                }
            };
            for (const auto group : { false, true })
            {
                const juce::String name = group ? "A two plugins in one process, the first saves in 12 s" : "A a plugin that saves in 12 s";
                setPluginSandboxMode (group ? SandboxMode::allTogether : SandboxMode::perPlugin);
                Device device (512);
                AudioEngine e (true, -1, false, true);
                e.getPluginHost().addPluginFile (plugin);
                auto states = std::vector<std::string> { stateOf (0, 12000, 0, 0.1) };
                if (group)
                    states.push_back (stateOf (0, 0, 0, 0.1));
                e.setSong (song (states));
                e.deviceCallback().audioDeviceAboutToStart (&device);
                const juce::ScopeGuard stopped { [&e] { e.stop(); e.deviceCallback().audioDeviceStopped(); } };
                e.play();
                wait (e, 500);
                const auto count = (int) states.size();
                auto loaded = true;
                for (int c = 0; c < count; ++c)
                    if (auto* p = pluginOf (e, c); p != nullptr && isSandboxedPlugin (*p) && ! p->getParameters().isEmpty())
                        p->getParameters()[0]->setValueNotifyingHost (0.9f);
                    else
                        loaded = false;
                check (name + ": it is hosted in a process", loaded);
                if (! loaded)
                    continue;
                wait (e, 300);
                auto start = juce::Time::getMillisecondCounter();
                e.capturePluginStates();
                const auto first = msSince (start);
                auto dead = 0;
                for (int c = 0; c < count; ++c)
                    dead += isSandboxedPluginDead (*pluginOf (e, c)) ? 1 : 0;
                check (name + ": it keeps running", dead == 0, "the save waited " + juce::String (first, 0) + " ms, " + juce::String (dead) + " given up on");
               #if ! defined(LYNX_191P_BASE)
                const auto names = pluginStatesNotRead (true);
                check (name + ": the save names every plugin whose settings are not the current ones",
                       names.size() == (std::abs (valueOf (e.getSong(), 0) - 0.9) < 1.0e-3 ? 0 : 1) + (group && std::abs (valueOf (e.getSong(), 1) - 0.9) > 1.0e-3 ? 1 : 0),
                       names.joinIntoString (", ") + "; saved " + juce::String (valueOf (e.getSong(), 0)) + (group ? " / " + juce::String (valueOf (e.getSong(), 1)) : juce::String()));
                // a timed backup while it is still busy, and later: never a wait of seconds
                const auto background = [&] {
                    const ScopedStatePatience patience (StatePatience::background);
                    const auto t = juce::Time::getMillisecondCounter();
                    e.capturePluginStates();
                    return msSince (t);
                };
                const auto busy = background();
                check (name + ": a backup meanwhile does not wait", busy < 1500.0, juce::String (busy, 0) + " ms");
               #endif
                wait (e, 4000);
               #if ! defined(LYNX_191P_BASE)
                const auto known = background();
                check (name + ": a later backup does not wait and has the settings that came late", known < 1500.0 && std::abs (valueOf (e.getSong(), 0) - 0.9) < 1.0e-3,
                       juce::String (known, 0) + " ms, saved " + juce::String (valueOf (e.getSong(), 0)));
               #endif
                start = juce::Time::getMillisecondCounter();
                e.capturePluginStates();
                auto kept = true;
                for (int c = 0; c < count; ++c)
                    kept = kept && std::abs (valueOf (e.getSong(), c) - 0.9) < 1.0e-3;
                check (name + ": saving again saves the current settings", kept,
                       "after " + juce::String (msSince (start), 0) + " ms: " + juce::String (valueOf (e.getSong(), 0)) + (group ? " / " + juce::String (valueOf (e.getSong(), 1)) : juce::String()) + " (0.9 is right)");
               #if ! defined(LYNX_191P_BASE)
                check (name + ": nothing is left to name", pluginStatesNotRead (true).isEmpty());
               #endif
            }
            finishSandboxTeardowns (20000);
            // a state that takes 12 s to load into the running plugin (an undo, a preset)
            for (const auto group : { false, true })
            {
                const juce::String name = group ? "A a state that loads in 12 s, another plugin in the process" : "A a state that loads in 12 s";
                juce::String error;
                auto p = createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 0, 0.1), error, group ? "vendor:191p" : juce::String());
                auto other = group ? createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 0, 0.3), error, "vendor:191p") : nullptr;
                check (name + ": hosted", p != nullptr && (! group || other != nullptr), error);
                if (p == nullptr || (group && other == nullptr))
                    continue;
                juce::MemoryBlock b;
                b.fromBase64Encoding (juce::String (stateOf (12000, 0, 0, 0.7)));
                const auto start = juce::Time::getMillisecondCounter();
                p->setStateInformation (b.getData(), (int) b.getSize());
                const auto waited = msSince (start);
                check (name + ": it keeps running", ! isSandboxedPluginDead (*p) && (other == nullptr || ! isSandboxedPluginDead (*other)), "waited " + juce::String (waited, 0) + " ms");
                juce::Thread::sleep (3500);
                juce::MemoryBlock now;
                p->getStateInformation (now);
                check (name + ": it has the new settings", std::abs (valueIn (now.toBase64Encoding().toStdString()) - 0.7) < 1.0e-3, juce::String (valueIn (now.toBase64Encoding().toStdString())));
            }
            finishSandboxTeardowns (20000);
            setPluginSandboxMode (before);
        }

        void run (const juce::StringArray& cases)
        {
            using namespace lynx;
            const auto wanted = [&cases] (const char* c) { return cases.isEmpty() || cases.contains (c); };
            if (plugin == juce::File())
            {
                return;
            }
            setPluginSandboxAlerts (false);
            {
                AudioEngine e (false);
                e.getPluginHost().addPluginFile (plugin);
                for (const auto& t : e.getPluginHost().getKnownPlugins().getTypes())
                    if (juce::File (t.fileOrIdentifier) == plugin)
                        type = t;
            }
            check ("LYNX Test Slow is found", type.has_value(), plugin.getFullPathName());
            if (! type)
                return;
            if (wanted ("A"))
                slowState();
        }
    };
    juce::String slowHost191pCheck (juce::String& log, const juce::File& plugin = {}, const juce::StringArray& cases = {})
    {
        SlowHost191p r { log, plugin };
        r.run (cases);
        return r.result;
    }
