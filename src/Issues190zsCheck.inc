    // Round 190zs (issues #521, #522, #524): --selftest "issues190zs". Included in the app class of Main.cpp.
    //  - #521 / #522: a hosted plugin's window opened from a Mixer slot is titled as LYNX's own effect windows,
    //    "<plugin> [VST3] - <insert> (slot N)" (the format while the LYNX extra is on), follows the extra and the insert's
    //    name, and on Linux the native window carries the title as WM_NAME and _NET_WM_NAME. A stand-in plugin (no plugin
    //    code; it calls itself VST3).
    //  - #524: Delta listen is the engine's monitoring only: on for a slot's running unit, never in the song or its file,
    //    gone with another project.
    struct Issues190zsProbe final : juce::AudioPluginInstance
    {
        Issues190zsProbe() : AudioPluginInstance (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}
        const juce::String getName() const override { return "LYNX title check"; }
        void fillInPluginDescription (juce::PluginDescription& d) const override
        {
            d.name = getName();
            d.pluginFormatName = "VST3";
            d.fileOrIdentifier = "lynx-title-check";
        }
        void prepareToPlay (double, int) override {}
        void releaseResources() override {}
        void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { b.clear(); }
        double getTailLengthSeconds() const override { return 0.0; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        juce::AudioProcessorEditor* createEditor() override { return new Editor (*this); }
        bool hasEditor() const override { return true; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock&) override {}
        void setStateInformation (const void*, int) override {}
        struct Editor final : juce::AudioProcessorEditor
        {
            explicit Editor (Issues190zsProbe& p) : juce::AudioProcessorEditor (p) { setSize (320, 200); }
            void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::darkslategrey); }
        };
    };

    // (5d) a stand-in hosted plugin: its saved state is `live` (what the user did in it), and every capture is counted
    struct Issues190zsStatePlugin final : juce::AudioPluginInstance
    {
        explicit Issues190zsStatePlugin (int n) : AudioPluginInstance (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo(), true)
                                                                                  .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
                                                  live ("live-" + std::to_string (n)) {}
        static std::atomic<int>& captures() { static std::atomic<int> n { 0 }; return n; }
        std::string live;
        const juce::String getName() const override { return "LYNX state check"; }
        void fillInPluginDescription (juce::PluginDescription& d) const override { d = description(); }
        static juce::PluginDescription description()
        {
            juce::PluginDescription d;
            d.name = "LYNX state check";
            d.pluginFormatName = "LYNXStateCheck";
            d.fileOrIdentifier = "lynx-state-check";
            d.uniqueId = d.deprecatedUid = 0x190a5d;
            d.category = "Fx";
            d.numInputChannels = d.numOutputChannels = 2;
            return d;
        }
        void prepareToPlay (double, int) override {}
        void releaseResources() override {}
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
        double getTailLengthSeconds() const override { return 0.0; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        juce::AudioProcessorEditor* createEditor() override { return nullptr; }
        bool hasEditor() const override { return false; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock& m) override
        {
            ++captures();
            m.replaceAll (live.data(), live.size());
        }
        void setStateInformation (const void* data, int size) override { live.assign (static_cast<const char*> (data), (std::size_t) juce::jmax (0, size)); }
    };
    struct Issues190zsStateFormat final : juce::AudioPluginFormat
    {
        int made = 0;
        juce::String getName() const override { return "LYNXStateCheck"; }
        void findAllTypesForFile (juce::OwnedArray<juce::PluginDescription>&, const juce::String&) override {}
        bool fileMightContainThisPluginType (const juce::String& f) override { return f == "lynx-state-check"; }
        juce::String getNameOfPluginFromIdentifier (const juce::String&) override { return "LYNX state check"; }
        bool pluginNeedsRescanning (const juce::PluginDescription&) override { return false; }
        bool doesPluginStillExist (const juce::PluginDescription&) override { return true; }
        bool canScanForPlugins() const override { return false; }
        bool isTrivialToScan() const override { return true; }
        juce::StringArray searchPathsForPlugins (const juce::FileSearchPath&, bool, bool) override { return {}; }
        juce::FileSearchPath getDefaultLocationsToSearch() override { return {}; }
        bool requiresUnblockedMessageThreadDuringCreation (const juce::PluginDescription&) const override { return false; }
        void createPluginInstance (const juce::PluginDescription&, double, int, PluginCreationCallback callback) override
        {
            callback (std::make_unique<Issues190zsStatePlugin> (++made), {});
        }
    };

    juce::String issues190zsCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok)
                result = "FAILED";
        };
        const auto settle = [] (int ms) {
           #if JUCE_LINUX || JUCE_WINDOWS
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
           #else
            juce::ignoreUnused (ms);
           #endif
        };
        const auto keepFormat = plugintitle::showFormat;

        AudioEngine engine (false);
        auto song = Song::makeDefault();
        if (song.mixer.size() < 2)
            song.mixer = Song::defaultMixer (3);
        song.mixer[1].name = "Kick rock";
        EffectSlot slot;
        slot.kind = EffectKind::plugin;
        slot.plugin.id = "VST3-TitleCheck190zs";
        slot.plugin.name = "ZL Equalizer 2";
        slot.plugin.detached = true; // (a window of its own, as the reporter's)
        song.mixer[1].effects.push_back (slot);
        engine.setSong (song);

        // --- #521 / #522 ---------------------------------------------------------------------------------------------
       #if JUCE_LINUX || JUCE_WINDOWS
        {
            plugintitle::showFormat = true;
            auto probe = std::make_shared<Issues190zsProbe>();
            std::vector<juce::Component*> before;
            for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
                before.push_back (juce::Desktop::getInstance().getComponent (i));
            PluginWindows::WrapperContext context { &engine, [] (Song& s) -> PluginRef* {
                                                        return s.mixer.size() > 1 && ! s.mixer[1].effects.empty() ? &s.mixer[1].effects[0].plugin : nullptr;
                                                    }, false, 1, 0, {}, {} };
            PluginWindows::open (probe, *probe, "ZL Equalizer 2", context);
            settle (300);
            juce::DocumentWindow* window = nullptr;
            for (int i = 0; i < juce::Desktop::getInstance().getNumComponents() && window == nullptr; ++i)
                if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::Desktop::getInstance().getComponent (i)))
                    if (std::find (before.begin(), before.end(), w) == before.end())
                        window = w;
            check ("#521: the plugin window opened", window != nullptr);
            if (window != nullptr)
            {
                const juce::Component::SafePointer<juce::DocumentWindow> safe (window);
                check ("#521/#522: titled as LYNX's effect windows, with the format", window->getName() == "ZL Equalizer 2 [VST3] - Kick rock (slot 1)", window->getName());
               #if JUCE_LINUX
                const auto seen = windowhints::titleSeenForTest (*window);
                check ("#521: the native window carries it (WM_NAME and _NET_WM_NAME)",
                       seen.isEmpty() || seen == "WM_NAME=ZL Equalizer 2 [VST3] - Kick rock (slot 1)|_NET_WM_NAME=ZL Equalizer 2 [VST3] - Kick rock (slot 1)", seen);
               #endif
                plugintitle::showFormat = false;
                engine.editSong ([] (Song& s) { s.mixer[1].name = "Bass"; });
                settle (1300); // (the title follows within a second)
                check ("#522 off (FL-exact) and the insert renamed: the title follows", safe != nullptr && safe->getName() == "ZL Equalizer 2 - Bass (slot 1)",
                       safe != nullptr ? safe->getName() : juce::String ("window gone"));
               #if JUCE_LINUX
                if (safe != nullptr)
                {
                    const auto again = windowhints::titleSeenForTest (*safe);
                    check ("#521: the native window follows too", again.isEmpty() || again.endsWith ("_NET_WM_NAME=ZL Equalizer 2 - Bass (slot 1)"), again);
                }
               #endif
            }
            PluginWindows::close (*probe);
            settle (200);
            PluginWindows::closeAll();
            settle (100);
        }
       #endif
        plugintitle::showFormat = keepFormat;
        // the title of anything else that is no Mixer slot: its name, never empty (#521)
        check ("#521: a stand-alone title is never empty", lynx::utf8text::toJuce (plugintitle::nameWithFormat ("Serum", "VST3", true)) == "Serum [VST3]");

        // --- #524 ----------------------------------------------------------------------------------------------------
        {
            AudioEngine e (false);
            auto s = Song::makeDefault();
            if (s.mixer.size() < 2)
                s.mixer = Song::defaultMixer (3);
            EffectSlot fx;
            fx.kind = EffectKind::compressor;
            s.mixer[1].effects.push_back (fx);
            e.setSong (s);
            const auto hasUnit = e.getEffect (1, 0) != nullptr;
            check ("#524: the slot has a running unit", hasUnit);
            const auto bytesBefore = ProjectFile::toJsonExact (e.getSong());
            e.setSlotDelta (1, 0, true);
            check ("#524: Delta listen on", ! hasUnit || (e.slotDelta (1, 0) && e.slotDeltaCount() == 1),
                   juce::String ((int) e.slotDelta (1, 0)) + " / " + juce::String (e.slotDeltaCount()));
            check ("#524: the song (and its file) never has it", ProjectFile::toJsonExact (e.getSong()) == bytesBefore);
            e.setSlotDelta (1, 0, false);
            check ("#524: off again", ! e.slotDelta (1, 0) && e.slotDeltaCount() == 0);
            e.setSlotDelta (1, 0, true);
            e.setSong (s);
            check ("#524: another project clears it", ! e.slotDelta (1, 0) && e.slotDeltaCount() == 0);
        }
        // --- 190zo follow-up 5d: a Remote API edit captures only the hosted plugins it touches -------------------------
        {
            AudioEngine e (false);
            auto* format = new Issues190zsStateFormat();
            e.getPluginHost().getFormats().addFormat (format); // (owned by the format manager)
            const auto d = Issues190zsStatePlugin::description();
            e.getPluginHost().getKnownPlugins().addType (d);
            auto s = Song::makeDefault();
            if (s.mixer.size() < 3)
                s.mixer = Song::defaultMixer (3);
            for (int k = 0; k < 4; ++k)
            {
                EffectSlot fx;
                fx.kind = EffectKind::plugin;
                fx.plugin.id = d.createIdentifierString().toStdString();
                fx.plugin.name = "LYNX state check";
                fx.plugin.state = juce::MemoryBlock (("saved-" + std::to_string (k)).c_str(), 7).toBase64Encoding().toStdString();
                fx.smartDisable = false;
                s.mixer[k < 3 ? 1 : 2].effects.push_back (fx);
            }
            e.setSong (s);
            const auto unit = [&e] (int t, int k) -> Issues190zsStatePlugin* {
                auto* p = dynamic_cast<PluginEffect*> (e.getEffect (t, k).get());
                return p != nullptr ? dynamic_cast<Issues190zsStatePlugin*> (&p->getInstance()) : nullptr;
            };
            const auto made = unit (1, 0) != nullptr && unit (1, 1) != nullptr && unit (1, 2) != nullptr && unit (2, 0) != nullptr;
            check ("5d: four stand-in plugins run", made, juce::String (format->made));
            if (made)
            {
                // the user changes the 4th one inside the plugin (no edit, nothing captured yet)
                unit (2, 0)->live = "tweaked";
                auto& count = Issues190zsStatePlugin::captures();
                count = 0;
                const auto tempo = e.editSongRemoteTransaction ([] (Song& x) { x.bpm = 140.0; });
                check ("5d: a tempo edit captures no plugin", tempo && count.load() == 0, juce::String (count.load()) + " captures");
                count = 0;
                const auto small = juce::MemoryBlock ("new", 3).toBase64Encoding().toStdString();
                const auto edited = e.editSongRemoteTransaction ([&small] (Song& x) { x.mixer[1].effects[1].plugin.state = small; });
                check ("5d: a state edit captures only that plugin (before, the restore check, after)", edited && count.load() >= 1 && count.load() <= 3 && unit (1, 1) != nullptr && unit (1, 1)->live == "new",
                       juce::String (count.load()) + " captures, live " + juce::String (unit (1, 1) != nullptr ? unit (1, 1)->live : std::string ("gone")));
                check ("5d: the untouched ones keep their own state", unit (1, 0)->live == "saved-0" && unit (2, 0)->live == "tweaked");
                // a move: the moved plugin is captured and keeps its live state in its new place
                unit (1, 0)->live = "moved one";
                count = 0;
                e.editSongRemoteTransaction ([] (Song& x) { mixerops::moveEffectBy (x, 1, 0, 1); });
                const auto moved = unit (1, 1);
                check ("5d: a moved plugin keeps its live state", moved != nullptr && moved->live == "moved one" && count.load() >= 1,
                       juce::String (moved != nullptr ? moved->live : std::string ("gone")) + ", " + juce::String (count.load()) + " captures");
                // remote undo: allowed although an untouched plugin changed (it is not part of the edit), and it is left alone
                unit (2, 0)->live = "tweaked again";
                bool undone = true;
                try
                {
                    e.undoRemoteControl ({});
                }
                catch (...)
                {
                    undone = false;
                }
                check ("5d: remote undo is allowed and leaves the untouched plugin alone", undone && unit (2, 0) != nullptr && unit (2, 0)->live == "tweaked again");
                // remote undo again (the state edit): the touched plugin gets its old live state back
                try
                {
                    e.undoRemoteControl ({});
                }
                catch (...)
                {
                    undone = false;
                }
                check ("5d: undo of the state edit restores that plugin, the untouched one stays", undone && unit (1, 1) != nullptr && unit (1, 1)->live == "saved-1"
                                                                                       && unit (2, 0) != nullptr && unit (2, 0)->live == "tweaked again",
                       unit (1, 1) != nullptr ? juce::String (unit (1, 1)->live) : juce::String ("gone"));
            }
        }
        // --- round 191c (H-pluginState, 190zz decision D1): a change in a hosted plugin's own editor is one undo step -----
        {
            AudioEngine e (false);
            auto* format = new Issues190zsStateFormat();
            e.getPluginHost().getFormats().addFormat (format); // (owned by the format manager)
            const auto d = Issues190zsStatePlugin::description();
            e.getPluginHost().getKnownPlugins().addType (d);
            auto s = Song::makeDefault();
            if (s.mixer.size() < 2)
                s.mixer = Song::defaultMixer (3);
            EffectSlot fx;
            fx.kind = EffectKind::plugin;
            fx.plugin.id = d.createIdentifierString().toStdString();
            fx.plugin.name = "LYNX state check";
            fx.plugin.state = juce::MemoryBlock ("saved-a", 7).toBase64Encoding().toStdString();
            fx.smartDisable = false;
            s.mixer[1].effects.push_back (fx);
            e.setSong (s);
            auto* adapter = dynamic_cast<PluginEffect*> (e.getEffect (1, 0).get());
            auto* p = adapter != nullptr ? dynamic_cast<Issues190zsStatePlugin*> (&adapter->getInstance()) : nullptr;
            check ("191c: the stand-in plugin runs", p != nullptr && p->live == "saved-a");
            if (p != nullptr)
            {
                const auto& plugin = adapter->getInstance();
                const auto steps = e.getHistorySize();
                const auto savedNow = [&e] { return e.getSong().mixer[1].effects[0].plugin.state.str(); };
                // two parameters' gestures that overlap: one step, taken when the last one ends
                e.pluginEditBegin (plugin, true);
                e.pluginEditBegin (plugin, true);
                p->live = "gesture one";
                e.pluginEditEnd (plugin, true);
                const auto heldNoStep = e.getHistorySize() == steps;
                e.pluginEditEnd (plugin, true);
                const auto live1 = adapter->captureState();
                check ("191c: two overlapping gestures are one step, taken at the end; the song holds the new state",
                       heldNoStep && e.getHistorySize() == steps + 1 && live1 && savedNow() == *live1,
                       juce::String (e.getHistorySize() - steps) + " steps");
                e.undo();
                check ("191c: undo sets the running plugin's state back (and the song's)", p->live == "saved-a" && savedNow() == fx.plugin.state.str(),
                       juce::String (p->live));
                e.redo();
                check ("191c: redo sets the new state again", p->live == "gesture one" && live1 && savedNow() == *live1, juce::String (p->live));
                // moves its window saw without a gesture: those within the quiet gap are one step
                p->live = "move 1";
                e.pluginEditBegin (plugin, false);
                e.pluginEditEnd (plugin, false);
                p->live = "move 2";
                e.pluginEditBegin (plugin, false);
                e.pluginEditEnd (plugin, false);
                const auto waits = e.getHistorySize() == steps + 1;
                e.flushPluginEdits();
                check ("191c: moves without gestures join one step after the quiet gap", waits && e.getHistorySize() == steps + 2,
                       juce::String (e.getHistorySize() - steps) + " steps");
                e.undo();
                check ("191c: its undo goes back to the state after the gesture before", p->live == "gesture one", juce::String (p->live));
                // a gesture that changes nothing makes no step
                const auto before = e.getHistorySize();
                e.pluginEditBegin (plugin, true);
                e.pluginEditEnd (plugin, true);
                check ("191c: a gesture that changes nothing makes no step", e.getHistorySize() == before);
                // a jump in the history passes the steps and the plugin follows
                e.jumpToHistory (e.getHistorySize() - 1);
                check ("191c: a jump forward in the history sets the plugin's state too", p->live == "move 2", juce::String (p->live));
                e.jumpToHistory (0);
                check ("191c: a jump back to the start too", p->live == "saved-a", juce::String (p->live));
            }
        }
        return result;
    }
