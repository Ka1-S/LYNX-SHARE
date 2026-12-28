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
            explicit Device (int b, double sampleRate = 48000.0) : juce::AudioIODevice ("slowhost191p", "test"), block (b), rate (sampleRate) {}
            juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { rate }; }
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
            double getCurrentSampleRate() override { return rate; }
            int getCurrentBitDepth() override { return 32; }
            juce::BigInteger getActiveOutputChannels() const override { return juce::BigInteger (3); }
            juce::BigInteger getActiveInputChannels() const override { return {}; }
            int getOutputLatencyInSamples() override { return 0; }
            int getInputLatencyInSamples() override { return 0; }
            const int block;
            const double rate;
        };

        static juce::AudioPluginInstance* pluginOf (lynx::AudioEngine& e, int channel)
        {
            auto* p = dynamic_cast<lynx::PluginInstrument*> (e.getChannelInstrument (channel).get());
            return p != nullptr ? &p->getInstance() : nullptr;
        }

        // until nothing loads any more (round 192a2: Reload returns at once, the plugin comes when its process has it; a note played
        // meanwhile is not kept). False: something still loads after 30 s
        static bool loaded (lynx::AudioEngine& e)
        {
            const auto pump = [] {
                for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
            };
            for (const auto start = juce::Time::getMillisecondCounter(); ! e.loadingPlugins().empty(); juce::Thread::sleep (5))
            {
                if (msSince (start) > 30000.0)
                    return false;
                pump();
                e.takeLoadedPlugins();
            }
            return true;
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

        // ---- B: held notes and the tempo -----------------------------------------------------------------------------
        enum class Move { up, down, faderUnderTempo, faderSteady, bpmByHand, seek, loop, songEnd, markerSkip, stop, clipLaunch, markerInJump, patternSwitch };
        struct Held
        {
            juce::String cuts;          // what the plugin was sent after its note on
            float quietest = 0.0f;      // of windows of 1024 samples after the attack, over their median (LYNX's synth)
            double worstTick = 0.0;     // the position against an export's (the tempo rendered, block by block), in ticks
            juce::uint64 ahead = 0;     // blocks render-ahead delivered from its ring
            bool dead = false;
            double end = 0.0;           // where the position is at the end
        };
        static void addTempo (lynx::Song& s, double from, double to, std::int64_t at)
        {
            using namespace lynx;
            Automation a;
            a.name = "Tempo";
            a.target = { AutomationTargetKind::tempo, 0, 0, 0 };
            AutomationPoint p0, p1;
            p0.tick = 0;
            p0.value = valueFromTempo (from);
            p0.mode = (std::uint8_t) flcurve::hold;
            p1 = p0;
            p1.tick = at;
            p1.value = valueFromTempo (to);
            a.points = { p0, p1 };
            s.automations.push_back (a);
            Clip c;
            c.kind = ClipKind::automation;
            c.automation = 0;
            c.length = 64 * ppq;
            c.track = 2;
            s.playlist.push_back (c);
        }
        Held hold (Move move, int block, bool ahead, int rev, bool hosted, bool sandboxed)
        {
            using namespace lynx;
            auto s = song (hosted ? std::vector<std::string> { stateOf (0, 0, 0, 0.5) } : std::vector<std::string>());
            s.tempoRev = rev;
            {
                // (the selected channel is played live, not rendered ahead: another, silent one is selected)
                ChannelDef other;
                other.instrument = InstrumentKind::synth;
                other.mixerTrack = 1;
                s.channels.push_back (other);
            }
            if (move == Move::up || move == Move::seek || move == Move::stop || move == Move::markerSkip || move == Move::markerInJump)
                addTempo (s, 120.0, 180.0, 2 * ppq);
            else if (move == Move::down || move == Move::loop || move == Move::songEnd || move == Move::clipLaunch)
                addTempo (s, 180.0, 120.0, 2 * ppq);
            else if (move == Move::faderUnderTempo)
                addTempo (s, 180.0, 180.0, 2 * ppq);
            if (move == Move::loop)
            {
                s.loopStart = ppq;
                s.loopEnd = 4 * ppq;
            }
            else if (move == Move::songEnd)
                for (auto& c : s.playlist.edit())
                    c.length = 4 * ppq;
            else if (move == Move::markerSkip) // (from beat 3 on to beat 8)
            {
                Marker a, b;
                a.tick = 3 * ppq;
                a.action = Marker::markerSkip;
                b.tick = 8 * ppq;
                s.markers() = { a, b };
            }
            else if (move == Move::markerInJump)
            {
                // (between the end planned for the block the tempo jumps in, at the tempo before it, and where it really ends)
                auto at = 0.0;
                const auto slow = block * ticksPerSample (120.0, 48000.0), fast = block * ticksPerSample (180.0, 48000.0);
                while (at + (rev == 0 ? 0.0 : slow) < 2.0 * ppq)
                    at += slow;
                const auto end = rev == 0 ? at + fast : 2.0 * ppq + (at + slow - 2.0 * ppq) * 1.5;
                Marker a, b;
                a.tick = (std::int64_t) std::floor ((at + slow + end) / 2.0);
                a.action = Marker::markerSkip;
                b.tick = 12 * ppq;
                s.markers() = { a, b };
            }
            else if (move == Move::patternSwitch) // (pattern mode; the second pattern is empty)
            {
                s.mode = PlayMode::pattern;
                s.patterns.push_back (s.patterns[0]);
                s.patterns[1].notes.clear();
                for (auto& n : s.patterns[0].notes) // (LYNX lets it sound to its own end: beat 4, with the switch at beat 3.2)
                    n.length = 4 * ppq;
                s.currentPattern = 0;
            }
            else if (move == Move::clipLaunch) // (the note plays in the clip grid; launching the clip below it ends it)
            {
                auto held = s.playlist.vec()[0];
                s.playlist.edit().erase (s.playlist.edit().begin());
                launcher::setClip (s, 0, 0, held);
                launcher::setClip (s, 0, 1, held);
                s.clipGrid->globalQuant = LaunchQuant::none;
            }
            const auto wasAhead = renderAheadOption().load();
            renderAheadOption().store (ahead);
            const auto logFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx191p", ".log");
            env ("LYNX_TEST_SLOW_LOG", hosted ? logFile.getFullPathName() : juce::String());
            const auto before = pluginSandboxMode();
            setPluginSandboxMode (sandboxed ? SandboxMode::perPlugin : SandboxMode::inProcess);
            Held held;
            {
                Device device (block);
                AudioEngine e (true, -1, false, true);
                e.setRenderAheadAlways (ahead);
                if (hosted)
                    e.getPluginHost().addPluginFile (plugin);
                e.setSong (s);
                e.setSelectedChannel ((int) s.channels.size() - 1);
                e.dispatchPendingMessages();
                e.getTransport().metronome.store (false);
                auto& cb = e.deviceCallback();
                cb.audioDeviceAboutToStart (&device);
                std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
                float* outs[] = { l.data(), r.data() };
                juce::AudioIODeviceCallbackContext context;
                for (int k = 0; k < 4; ++k)
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, context);
                e.seek (0.0);
                e.play();
                if (move == Move::clipLaunch)
                    e.launcherCommand ({ launcher::Command::Type::launch, 0, 0 });
                std::vector<float> windows;
                float peak = 0.0f;
                int inWindow = 0;
                const auto rate = 48000.0;
                const auto total = (int) (3.0 * rate) / block;
                const auto acted = (int) (1.6 * rate) / block; // (after the jump at 1 s / 0.67 s)
                auto position = 0.0;
                const auto start = std::chrono::steady_clock::now();
                for (int k = 0; k < total; ++k)
                {
                    if (move == Move::faderUnderTempo || move == Move::faderSteady)
                    {
                        if (k * block > (int) rate && k % juce::jmax (1, 2048 / block) == 0) // (the mixer's fader by hand)
                            e.editSong ([k] (Song& x) { x.mixer[1].volume = 0.6f + 0.1f * (float) (k & 1); }, false);
                    }
                    else if (move == Move::bpmByHand && k * block > (int) rate && k % juce::jmax (1, 4096 / block) == 0)
                        e.editSong ([k, block] (Song& x) { x.bpm = 120.0 + 3.0 * (k / juce::jmax (1, 4096 / block) % 20); }, false);
                    if (k == acted)
                    {
                        if (move == Move::seek)
                            e.seek (12.0 * ppq);
                        else if (move == Move::stop)
                            e.stop();
                        else if (move == Move::patternSwitch)
                            e.editSong ([] (Song& x) { x.currentPattern = 1; }, false);
                        else if (move == Move::clipLaunch)
                            e.launcherCommand ({ launcher::Command::Type::launch, 0, 1 });
                    }
                    const auto from = e.getTransport().positionTicks.load();
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, context);
                    const auto to = e.getTransport().positionTicks.load();
                    // (an export moves the position on with the tempo it rendered: Song::tempoAt at the block's start for a
                    // tempo held per block)
                    if ((move == Move::up || move == Move::down || move == Move::faderUnderTempo) && rev == 0)
                    {
                        const auto expected = position + block * tempomap::tempoAt (e.getSong(), position) * ppq / (60.0 * rate);
                        position = expected;
                        held.worstTick = juce::jmax (held.worstTick, std::abs (to - expected));
                    }
                    juce::ignoreUnused (from);
                    for (int i = 0; i < block; ++i)
                        peak = juce::jmax (peak, std::abs (l[(std::size_t) i]));
                    if ((inWindow += block) >= 1024)
                    {
                        windows.push_back (peak);
                        peak = 0.0f;
                        inWindow = 0;
                    }
                    if (k % 16 == 0)
                        e.dispatchPendingMessages();
                    if (sandboxed || ahead) // (a block of the plugin's process that comes too late is silence; render-ahead needs time to run ahead)
                        std::this_thread::sleep_until (start + std::chrono::duration<double> ((k + 1) * block / rate));
                }
                if (const auto* stats = e.renderAheadStats())
                    held.ahead = (juce::uint64) stats->fromRing.load();
                held.end = e.getTransport().positionTicks.load();
                if (auto* p = hosted ? pluginOf (e, 0) : nullptr)
                    held.dead = isSandboxedPluginDead (*p);
                if (windows.size() > 20)
                {
                    const std::vector<float> after (windows.begin() + 8, windows.end());
                    auto sorted = after;
                    std::sort (sorted.begin(), sorted.end());
                    const auto median = sorted[sorted.size() / 2], quietest = sorted.front(), loudest = sorted.back();
                    held.quietest = quietest / juce::jmax (1.0e-6f, juce::jmax (median, 0.25f * loudest));
                }
                // (what the plugin was sent while the song played: read before Stop)
                if (hosted)
                {
                    juce::StringArray lines;
                    logFile.readLines (lines);
                    auto on = false;
                    for (const auto& line : lines)
                    {
                        const auto w = juce::StringArray::fromTokens (line, " ", {});
                        if (w.size() < 4)
                            continue;
                        if (w[3] == "on")
                            on = true;
                        else if (on && (w[3] == "off" || w[3] == "cc" || w[3] == "choke" || w[3] == "reset"))
                            held.cuts << (held.cuts.isEmpty() ? "" : ", ") << w[3] << " " << w[4] << " @" << w[2];
                    }
                    if (! on)
                        held.cuts = "no note on";
                }
                e.stop();
                cb.audioDeviceStopped();
            }
            if (sandboxed)
                finishSandboxTeardowns (10000);
            logFile.deleteFile();
            env ("LYNX_TEST_SLOW_LOG", {});
            setPluginSandboxMode (before);
            renderAheadOption().store (wasAhead);
            return held;
        }

        void tempo (bool hosted, const std::vector<int>& blocks)
        {
            struct Case { Move move; const char* name; bool cut; };
            static const Case cases[] = {
                { Move::up, "tempo clip jumps 120 -> 180", false },
                { Move::down, "tempo clip jumps 180 -> 120", false },
                { Move::faderUnderTempo, "mixer fader by hand while a tempo clip holds 180", false },
                { Move::faderSteady, "mixer fader by hand, no tempo clip", false },
                { Move::bpmByHand, "the project's tempo by hand", false },
                { Move::seek, "a real seek", true },
                { Move::loop, "the loop region's wrap", true },
                { Move::songEnd, "the song's end wrap", true },
                { Move::markerSkip, "a marker's jump", true },
                { Move::markerInJump, "a marker's jump inside the block of the tempo jump", true },
                { Move::stop, "Stop", true },
                { Move::patternSwitch, "another pattern chosen in Pattern mode while a note sounds", true },
                { Move::clipLaunch, "a launched clip taking over", true },
            };
            for (const auto sandboxed : { false, true })
            {
                if (sandboxed && ! hosted)
                    continue;
                for (const auto& c : cases)
                    for (const auto rev : { 0, 2 })
                        for (const auto ahead : { false, true })
                        {
                            juce::String detail;
                            auto good = true;
                            for (const auto block : blocks)
                            {
                                const auto h = hold (c.move, block, ahead, rev, hosted, sandboxed);
                                const auto cut = hosted ? h.cuts.isNotEmpty() : h.quietest < 0.2f;
                                // (what LYNX's own synth is sent does not show: the note goes on at the new place, struck again)
                                const auto chased = ! hosted && (c.move == Move::seek || c.move == Move::songEnd || c.move == Move::markerSkip
                                                                 || c.move == Move::clipLaunch || c.move == Move::markerInJump);
                                const auto ran = ! ahead || h.ahead > 0 || c.move == Move::clipLaunch; // (never with clips launched)
                                const auto ok = (chased || cut == c.cut) && ran && h.worstTick < 1.0e-6 && ! h.dead && h.cuts != "no note on"
                                                && (c.move != Move::markerInJump || h.end > 12.0 * lynx::ppq);
                                good = good && ok;
                                detail << (detail.isEmpty() ? "" : "; ") << block << ": " << (ok ? "" : "WRONG ") << (cut ? "ended" : "held");
                                if (hosted && cut)
                                    detail << " (" << (h.cuts.length() > 60 ? h.cuts.substring (0, 60) + "..." : h.cuts) << ")";
                                else if (! hosted)
                                    detail << " (quietest " << juce::String (h.quietest, 2) << ")";
                                if (c.move == Move::markerInJump)
                                    detail << ", at beat " << juce::String (h.end / lynx::ppq, 2) << " (past 12 when it jumped)";
                                if (h.worstTick > 1.0e-6)
                                    detail << ", position " << juce::String (h.worstTick, 2) << " ticks off an export's";
                                if (ahead)
                                    detail << ", " << (juce::int64) h.ahead << " blocks from render-ahead";
                            }
                            check (juce::String ("B ") + (hosted ? sandboxed ? "plugin in its own process" : "plugin in LYNX" : "LYNX synth") + ", " + c.name + ", "
                                       + (rev == 0 ? "project saved before 0.1.35" : "new project") + ", render-ahead " + (ahead ? "on" : "off")
                                       + (c.cut ? hosted ? ": the plugin is told the note ends" : ": it plays on right" : ": the note is held"),
                                   good, detail);
                        }
            }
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
                       // (both have the same name, and a name is told once)
                       names.size() == (std::abs (valueOf (e.getSong(), 0) - 0.9) > 1.0e-3 || (group && std::abs (valueOf (e.getSong(), 1) - 0.9) > 1.0e-3) ? 1 : 0),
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

        // (round 192a) an export waits for each late block of a plugin in its own process: the file is the one of a plugin that is never
        // late. That the plugin was late is its own word (its log), not the time the exports took: on a busy machine the first one
        // alone took as long as the late one. In case D; alone, for a loaded machine: Dexport.
        void lateExport()
        {
           #if JUCE_LINUX || JUCE_WINDOWS // (as in case J)
            using namespace lynx;
            const auto before = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::perPlugin);
            struct Export
            {
                juce::MemoryBlock bytes;
                double ms = 0.0, readyMs = 0.0; // (all of it, and until the render began)
                int lateBlocks = 0;
            };
            juce::String error;
            const auto exported = [&] (int blockMs) {
                Export x;
                const auto logFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx192alate", ".log");
                env ("LYNX_TEST_SLOW_EVERY", blockMs > 0 ? "300,6" : "");
                env ("LYNX_TEST_SLOW_LOG", logFile.getFullPathName());
                const juce::ScopeGuard cleaned { [&logFile] {
                    env ("LYNX_TEST_SLOW_EVERY", {});
                    env ("LYNX_TEST_SLOW_LOG", {});
                    logFile.deleteFile();
                } };
                Device device (512);
                AudioEngine e (true, -1, false, true);
                e.getPluginHost().addPluginFile (plugin);
                e.deviceCallback().audioDeviceAboutToStart (&device);
                e.setSong (song ({ stateOf (0, 0, blockMs, 0.5) }));
                const juce::ScopeGuard stopped { [&e] { e.stop(); e.deviceCallback().audioDeviceStopped(); } };
                const auto file = juce::File::createTempFile ("lynx192agap.wav");
                exportopts::Options o;
                o.sampleRate = 48000.0;
                const auto start = juce::Time::getMillisecondCounterHiRes();
                auto ok = false;
                {
                    auto hold = LiveExportHold::open (e);
                    ExportJob job (e.getSong(), o, file);
                    x.readyMs = juce::Time::getMillisecondCounterHiRes() - start;
                    std::atomic<bool> done { false };
                    std::thread render ([&] { ok = job.run ([] (double) { return true; }, error); done = true; });
                    while (! done.load())
                    {
                        for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                        juce::Thread::sleep (2);
                    }
                    render.join();
                }
                x.ms = juce::Time::getMillisecondCounterHiRes() - start;
                if (ok)
                    file.loadFileAsData (x.bytes);
                file.deleteFile();
                juce::StringArray lines;
                logFile.readLines (lines);
                for (const auto& l : lines)
                    x.lateBlocks += juce::StringArray::fromTokens (l, " ", {})[3] == "blockwait" ? 1 : 0;
                return x;
            };
            const auto quick = exported (0), late = exported (400);
            const auto *a = static_cast<const char*> (quick.bytes.getData()), *b = static_cast<const char*> (late.bytes.getData());
            const auto common = juce::jmin (quick.bytes.getSize(), late.bytes.getSize());
            std::size_t first = 0, different = 0;
            for (std::size_t i = common; i-- > 0;)
                if (a[i] != b[i])
                {
                    first = i;
                    ++different;
                }
            const auto say = [] (const Export& x) {
                return juce::String ((juce::int64) x.bytes.getSize()) + " bytes in " + juce::String (x.ms, 0) + " ms (" + juce::String (x.readyMs, 0) + " until it began)";
            };
            check ("D an export with a plugin that is late again and again has no gap: the same file", quick.bytes.getSize() > 1000000 && quick.bytes == late.bytes,
                   say (quick) + " and " + say (late)
                       + (different > 0 ? ", " + juce::String ((juce::int64) different) + " bytes differ, the first at " + juce::String ((juce::int64) first) : juce::String())
                       + (error.isNotEmpty() ? ", " + error : juce::String()));
            check ("D ... and the plugin was late in it, six blocks of 400 ms", late.lateBlocks == 6 && quick.lateBlocks == 0,
                   juce::String (quick.lateBlocks) + " and " + juce::String (late.lateBlocks) + " late blocks");
            setPluginSandboxMode (before);
           #endif
        }

        // ---- D: one block that takes seconds ---------------------------------------------------------------------------
        void slowBlock()
        {
            using namespace lynx;
            const auto open = [this] (int blockMs) {
                juce::String error;
                auto p = createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, blockMs, 0.5), error);
                check ("D hosted", p != nullptr, error);
                if (p != nullptr)
                    check ("D it knows its rate, which the callback's wait follows from", std::abs (p->getSampleRate() - 48000.0) < 1.0, juce::String (p->getSampleRate(), 0) + " Hz");
                return p;
            };
            struct Played
            {
                double worst = 0.0, second = 0.0; // the longest and second longest block, ms (of LYNX's audio callback)
                double diedAfter = -1.0, soundAfter = -1.0; // ms
                float last = 0.0f;
                int waits = 0, blocks = 0, lateSilent = 0; // blocks over 10 ms; all; silent ones in the last second
            };
            const auto play = [] (juce::AudioPluginInstance& p, double ms, double offAt, bool realtime, const std::function<void (double)>& each = {}) {
                Played r;
                juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 512);
                auto pressed = false, released = false;
                const auto start = juce::Time::getMillisecondCounterHiRes();
                for (;;)
                {
                    const auto now = juce::Time::getMillisecondCounterHiRes() - start;
                    if (now >= ms)
                        break;
                    juce::MidiBuffer midi;
                    if (! std::exchange (pressed, true))
                        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                    if (offAt >= 0.0 && now >= offAt && ! std::exchange (released, true))
                        midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
                    buffer.clear();
                    const auto t = juce::Time::getMillisecondCounterHiRes();
                    p.processBlock (buffer, midi);
                    const auto took = juce::Time::getMillisecondCounterHiRes() - t;
                    if (took > r.worst)
                        r.second = std::exchange (r.worst, took);
                    else
                        r.second = juce::jmax (r.second, took);
                    r.last = buffer.getMagnitude (0, buffer.getNumSamples());
                    ++r.blocks;
                    r.waits += took > 10.0 ? 1 : 0;
                    r.lateSilent += now > ms - 1000.0 && r.last < 0.01f ? 1 : 0;
                    if (r.last > 0.01f && r.soundAfter < 0.0)
                        r.soundAfter = now + took;
                    if (r.diedAfter < 0.0 && isSandboxedPluginDead (p))
                        r.diedAfter = now + took;
                    if (each)
                        each (now);
                    if (realtime)
                        juce::Thread::sleep (juce::jmax (1, (int) (10.6 - took)));
                }
                return r;
            };
            const auto say = [] (const Played& r) {
                return "longest block " + juce::String (r.worst, 1) + " ms, second " + juce::String (r.second, 1) + " ms, sound after " + juce::String (r.soundAfter, 0)
                       + " ms, given up on after " + juce::String (r.diedAfter, 0) + " ms (-1: never)";
            };
            for (const auto ms : { 300, 2000, 8000 })
                if (auto p = open (ms))
                {
                    const auto r = play (*p, ms + 1500.0, -1.0, true);
                    // (16 ms: a block and a half, as before; the rest is the PC's own scheduling)
                    check ("D a block that takes " + juce::String (ms) + " ms: the plugin plays on, LYNX's audio callback never waits for it",
                           r.diedAfter < 0.0 && r.last > 0.01f && r.worst < 60.0 && r.second < 30.0, say (r));
                }
            // (round 192a: the same in LYNX's engine, which opens it by itself)
            {
                const auto before = pluginSandboxMode();
                setPluginSandboxMode (SandboxMode::perPlugin);
                Device device (512);
                AudioEngine e (true, -1, false, true);
                e.getPluginHost().addPluginFile (plugin);
                e.deviceCallback().audioDeviceAboutToStart (&device);
                e.setSong (song ({ stateOf (0, 0, 700, 0.5) }));
                const juce::ScopeGuard stopped { [&e] { e.stop(); e.deviceCallback().audioDeviceStopped(); } };
                std::vector<float> l (512), r (512);
                float* outs[] = { l.data(), r.data() };
                juce::AudioIODeviceCallbackContext context;
                auto worst = 0.0, sounds = -1.0;
                e.play();
                const auto start = juce::Time::getMillisecondCounterHiRes();
                for (auto now = 0.0; now < 2500.0; now = juce::Time::getMillisecondCounterHiRes() - start)
                {
                    const auto t = juce::Time::getMillisecondCounterHiRes();
                    e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                    worst = juce::jmax (worst, juce::Time::getMillisecondCounterHiRes() - t);
                    e.dispatchPendingMessages();
                    if (sounds < 0.0 && *std::max_element (l.begin(), l.end()) > 0.01f)
                        sounds = now;
                    juce::Thread::sleep (10);
                }
                const auto separate = pluginOf (e, 0) != nullptr && isSandboxedPlugin (*pluginOf (e, 0));
                check ("D in LYNX's engine: a block that takes 700 ms does not hold up the callback", separate && worst < 60.0 && sounds >= 0.0,
                       "longest block " + juce::String (worst, 1) + " ms, sounds after " + juce::String (sounds, 0) + " ms");
                setPluginSandboxMode (before);
            }
            // (round 192a: neither edge of a gap is a jump, and the plugin comes back by itself. The tone is a square wave of 0.1)
            env ("LYNX_TEST_SLOW_EVERY", "40,2");
            if (auto p = open (60))
            {
                juce::AudioBuffer<float> buffer (juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), 512);
                auto start = 0.0f, end = 0.0f, last = 0.0f; // the largest jump into a gap, and out of one
                auto sounded = false, silent = false;
                auto gaps = 0, back = 0;
                for (int i = 0; i < 200; ++i)
                {
                    juce::MidiBuffer midi;
                    if (i == 0)
                        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                    buffer.clear();
                    p->processBlock (buffer, midi);
                    const auto* x = buffer.getReadPointer (0);
                    const auto quiet = std::abs (x[511]) < 1.0e-4f;
                    if (sounded && quiet && ! silent)
                        for (int k = 0; k < 512; ++k)
                            start = juce::jmax (start, std::abs (x[k] - (k > 0 ? x[k - 1] : last)));
                    if (sounded && ! quiet && silent)
                        for (int k = 0; k < 64; ++k) // (over the ramp a sample may have)
                            end = juce::jmax (end, std::abs (x[k]) - 0.1f * (float) k / 64.0f);
                    last = x[511];
                    gaps += sounded && quiet && ! silent ? 1 : 0;
                    back += sounded && ! quiet && silent ? 1 : 0;
                    sounded = sounded || ! quiet;
                    silent = quiet;
                    juce::Thread::sleep (10);
                }
                check ("D a gap has no jump at its start or its end, and the plugin comes back by itself", gaps >= 1 && back == gaps && start < 0.003f && end < 0.003f,
                       juce::String (gaps) + " gap(s), " + juce::String (back) + " time(s) back, jumps " + juce::String (start, 4) + " and " + juce::String (end, 4));
            }
            // (a real-time export's file has no gap either: AudioEngine::startRealtimeBounce)
            env ("LYNX_TEST_SLOW_EVERY", "40,3");
            if (auto p = open (300))
            {
                livedeadline::patient() = true;
                const auto r = play (*p, 2500.0, -1.0, true);
                livedeadline::patient() = false;
                const auto dropped = sandboxBlockCost (*p).dropped;
                check ("D a real-time export waits for a block that is 300 ms late", dropped == 0 && r.worst > 250.0, juce::String ((juce::int64) dropped) + " dropped, " + say (r));
            }
            // several late ones in one block share its time
            {
                std::vector<std::unique_ptr<juce::AudioPluginInstance>> all;
                for (int i = 0; i < 6; ++i)
                    all.push_back (open (300));
                auto worst = 0.0;
                for (int i = 0; i < 100; ++i)
                {
                    const auto t = juce::Time::getMillisecondCounterHiRes();
                    hostTimeline().dueNs.store (livedeadline::after (livedeadline::nowNs(), livedeadline::callbackMs (1000.0 * 512 / 48000.0)));
                    for (auto& p : all)
                        if (p != nullptr)
                        {
                            juce::AudioBuffer<float> buffer (juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), 512);
                            juce::MidiBuffer midi;
                            buffer.clear();
                            p->processBlock (buffer, midi);
                        }
                    hostTimeline().dueNs.store (0);
                    worst = juce::jmax (worst, juce::Time::getMillisecondCounterHiRes() - t);
                    juce::Thread::sleep (10);
                }
                check ("D six late plugins in one block hold it up once, not once each", worst > 12.0 && worst < 50.0, juce::String (worst, 1) + " ms (16 for all; 96 would be each)");
            }
            lateExport();
            env ("LYNX_TEST_SLOW_EVERY", "3"); // (slow again and again)
            if (auto p = open (700))
            {
                const auto r = play (*p, 9000.0, -1.0, true);
                check ("D one that is slow again and again does not hold up the callback each time", r.diedAfter < 0.0 && r.waits <= 3 && r.worst < 60.0,
                       say (r) + ", " + juce::String (r.waits) + " of " + juce::String (r.blocks) + " blocks waited over 10 ms");
            }
            env ("LYNX_TEST_SLOW_EVERY", "40,2,6"); // (6 of a block's 10.7 ms always, and two long blocks)
            if (auto p = open (700))
            {
                const auto r = play (*p, 9000.0, -1.0, true);
                check ("D a heavy one that was slow twice plays on without gaps", r.diedAfter < 0.0 && r.lateSilent <= 3,
                       say (r) + ", " + juce::String (r.lateSilent) + " silent blocks in the last second");
            }
            env ("LYNX_TEST_SLOW_EVERY", {});
            if (auto p = open (2000))
            {
                const auto r = play (*p, 3500.0, 1000.0, true);
                check ("D a key let go of meanwhile does not sound on", r.diedAfter < 0.0 && r.last < 0.001f, say (r) + ", level at the end " + juce::String (r.last, 3));
            }
            // round 192a: what it gets of the blocks it missed, as it wrote it down: the last program and pressure, and the bank
            // before the program
            {
                const auto logFile = juce::File::createTempFile ("lynx192amidi.log");
                env ("LYNX_TEST_SLOW_LOG", logFile.getFullPathName());
                const juce::ScopeGuard logged { [&logFile] { env ("LYNX_TEST_SLOW_LOG", {}); logFile.deleteFile(); } };
                if (auto p = open (2000))
                {
                    juce::AudioBuffer<float> buffer (juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), 512);
                    const auto start = juce::Time::getMillisecondCounterHiRes();
                    auto sent = false;
                    while (juce::Time::getMillisecondCounterHiRes() - start < 3500.0)
                    {
                        juce::MidiBuffer midi;
                        if (juce::Time::getMillisecondCounterHiRes() - start > 1000.0 && ! std::exchange (sent, true))
                            for (const auto& m : { juce::MidiMessage::controllerEvent (1, 0, 2), juce::MidiMessage::programChange (1, 4), juce::MidiMessage::controllerEvent (1, 0, 3),
                                                   juce::MidiMessage::programChange (1, 7), juce::MidiMessage::channelPressureChange (1, 90), juce::MidiMessage::channelPressureChange (1, 40) })
                                midi.addEvent (m, midi.getNumEvents());
                        buffer.clear();
                        p->processBlock (buffer, midi);
                        juce::Thread::sleep (10);
                    }
                    juce::StringArray heard;
                    for (const auto& l : juce::StringArray::fromLines (logFile.loadFileAsString()))
                        if (const auto w = juce::StringArray::fromTokens (l, " ", {}); w.size() == 5 && (w[3] == "cc" || w[3] == "program" || w[3] == "pressure"))
                            heard.add (w[3] + " " + w[4]);
                    check ("D what a late plugin hears of the blocks it missed", heard.joinIntoString (", ") == "cc 0, program 7, pressure 40", heard.joinIntoString (", "));
                }
            }
            if (auto p = open (13000))
            {
                const auto r = play (*p, 12000.0, -1.0, true);
                check ("D a plugin that hangs is given up on after about 10 s", r.diedAfter > 9000.0 && r.diedAfter < 11500.0 && r.worst < 60.0, say (r));
            }
            if (auto p = open (0))
            {
                play (*p, 300.0, -1.0, true);
                crashSandboxedPluginForTest (*p);
                const auto r = play (*p, 1500.0, -1.0, true);
                check ("D a plugin that crashes is noticed at once", r.diedAfter >= 0.0 && r.diedAfter < 3000.0 && r.worst < 60.0, say (r)); // (10 ms; on a busy PC the system may write the core dump for a second first)
            }
            if (auto p = open (4000)) // (it crashes while it is late)
            {
                auto crashed = -1.0;
                const auto r = play (*p, 3000.0, -1.0, true, [&] (double now) {
                    if (crashed < 0.0 && now > 1000.0)
                    {
                        crashed = now;
                        crashSandboxedPluginForTest (*p);
                    }
                });
                check ("D also while it is late with a block", r.diedAfter >= crashed && r.diedAfter < crashed + 1000.0, say (r) + ", crashed at " + juce::String (crashed, 0) + " ms");
            }
            if (auto p = open (3000)) // an export waits for the block
            {
                p->setNonRealtime (true);
                const auto r = play (*p, 3500.0, -1.0, false);
                check ("D an export waits for a slow block instead of leaving it out", r.diedAfter < 0.0 && r.worst > 2500.0 && r.soundAfter > 0.0 && r.last > 0.01f, say (r));
            }
            if (auto p = open (3000)) // one that starts while the plugin is late from playback
            {
                play (*p, 1000.0, -1.0, true);
                p->setNonRealtime (true);
                juce::AudioBuffer<float> buffer (juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), 512);
                juce::MidiBuffer midi;
                const auto t = juce::Time::getMillisecondCounterHiRes();
                buffer.clear();
                p->processBlock (buffer, midi);
                const auto took = juce::Time::getMillisecondCounterHiRes() - t;
                check ("D also an export that starts while it is late", ! isSandboxedPluginDead (*p) && buffer.getMagnitude (0, 512) > 0.01f && took > 1000.0,
                       "its first block took " + juce::String (took, 0) + " ms, level " + juce::String (buffer.getMagnitude (0, 512), 3));
            }
            finishSandboxTeardowns (30000);
        }

        // ---- C: a plugin that takes long to load its settings ---------------------------------------------------------
        void slowLoad()
        {
            using namespace lynx;
            struct Opened
            {
                bool made = false, died = false;
                double ms = 0.0, value = -1.0;
                juce::String error;
            };
            const auto open = [this] (const std::string& state, const juce::String& group = {}) {
                Opened r;
                auto failure = SandboxFailure::none;
                const auto start = juce::Time::getMillisecondCounterHiRes();
                auto p = createSandboxedPlugin (*type, 48000.0, 512, state, r.error, group, &failure);
                r.ms = juce::Time::getMillisecondCounterHiRes() - start;
                r.made = p != nullptr;
                r.died = failure == SandboxFailure::died;
                if (p != nullptr && ! p->getParameters().isEmpty())
                    r.value = p->getParameters()[0]->getValue();
                return r;
            };
            const auto say = [] (const Opened& r) {
                return juce::String (r.made ? "open" : "not open") + " after " + juce::String (r.ms, 0) + " ms, value " + juce::String (r.value) + (r.error.isNotEmpty() ? ", " + r.error : juce::String());
            };
            env ("LYNX_TEST_OPEN_MS", "3000,3000,15000"); // (the 30 s, 30 s and 5 minutes of the app, shorter)
            {
                const auto r = open (stateOf (8000, 0, 0, 0.7, true));
                check ("C a plugin that still works past the limit is waited for", r.made && r.ms > 7000.0 && std::abs (r.value - 0.7) < 1.0e-3, say (r));
            }
            {
                const auto r = open (stateOf (10000, 0, 0, 0.7));
                check ("C one that does nothing is given up on at the limit", ! r.made && r.died && r.ms > 2500.0 && r.ms < 6000.0, say (r));
            }
            {
                const auto r = open (stateOf (30000, 0, 0, 0.7, true));
                check ("C one that works without an end is given up on at the cap", ! r.made && r.died && r.ms > 14000.0 && r.ms < 18000.0, say (r));
            }
            {
                // (the first plugin of the process is busy in its own audio block all along: that is not the second one's work)
                juce::String error;
                auto first = createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 8000, 0.2, true), error, "vendor:191pc");
                check ("C hosted", first != nullptr, error);
                if (first != nullptr)
                {
                    juce::AudioBuffer<float> buffer (juce::jmax (2, first->getTotalNumInputChannels(), first->getTotalNumOutputChannels()), 512);
                    juce::MidiBuffer midi;
                    first->processBlock (buffer, midi);
                    const auto r = open (stateOf (10000, 0, 0, 0.7), "vendor:191pc");
                    check ("C one that does nothing, in a process where another plugin works, is given up on too", ! r.made && r.ms > 2500.0 && r.ms < 6000.0, say (r));
                }
            }
            env ("LYNX_TEST_OPEN_MS", {});
            {
                const auto r = open (stateOf (36000, 0, 0, 0.7, true));
                check ("C with the app's own limits, one that works for 36 s opens", r.made && r.ms > 35000.0 && std::abs (r.value - 0.7) < 1.0e-3, say (r));
            }
            finishSandboxTeardowns (30000);
        }

        // ---- G0 (round 192a): what counts as a state that holds nothing, per format
        void stateOfNothing()
        {
            const auto encoded = [] (const juce::MemoryBlock& b) { return b.toBase64Encoding().toStdString(); };
            const auto vst3 = [&encoded] (const char* component, const char* controller) {
                juce::XmlElement x ("VST3PluginState");
                if (component != nullptr)
                    x.createNewChildElement ("IComponent")->addTextElement (component);
                if (controller != nullptr)
                    x.createNewChildElement ("IEditController")->addTextElement (controller);
                juce::MemoryBlock b;
                juce::AudioProcessor::copyXmlToBinary (x, b);
                return encoded (b);
            };
            const auto vst2 = [&encoded] (std::uint8_t flags, std::size_t chunk, std::size_t params) {
                lynx::FlVst2State v;
                v.flags = flags;
                v.chunk.assign (chunk, 7);
                v.params.assign (params, 0.5f);
                const auto bytes = lynx::writeFlVst2State (v);
                return encoded (juce::MemoryBlock (bytes.data(), bytes.size()));
            };
            const auto large = encoded (juce::MemoryBlock (3000000, true)), one = encoded (juce::MemoryBlock (1, true));
            struct Case { const char* name; std::string state; bool nothing; };
            const Case cases[] = {
                { "no state", {}, true }, { "an empty block", encoded ({}), true }, { "one byte", one, false }, { "3 MB", large, false },
                { "VST3 without a component state", vst3 (nullptr, "4.abcdef"), true }, { "VST3 with an empty one", vst3 ("0.", "4.abcdef"), true },
                { "VST3 without any", vst3 (nullptr, nullptr), true }, { "VST3 with one", vst3 ("4.abcdef", nullptr), false },
                { "VST2 whose chunk is missing", vst2 (8, 0, 20), true }, { "VST2 with a chunk", vst2 (8, 5, 0), false },
                { "VST2 that saves parameters", vst2 (0, 0, 20), false },
            };
            for (const auto& c : cases)
                check (juce::String ("G ") + c.name + (c.nothing ? " holds nothing" : " is a state"), lynx::pluginStateIsNothing (c.state) == c.nothing);
        }

        // ---- G (round 192a): a save that fails or gives nothing never replaces the state LYNX knows ----------------------
        void failingSave()
        {
            using namespace lynx;
            const auto before = pluginSandboxMode();
            const auto run = [] (AudioEngine& e, int ms) {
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
            const auto text = [] (double value, int fail) {
                const auto s = "load=0 save=0 block=0 value=" + juce::String (value, 4) + " busy=0" + (fail > 0 ? " fail=" + juce::String (fail) : juce::String());
                return juce::MemoryBlock (s.toRawUTF8(), s.getNumBytesAsUTF8()).toBase64Encoding().toStdString();
            };
            const auto saved = [] (const AudioEngine& e) { return std::string (e.getSong().channels[0].plugin.state); };
            const auto shown = [] (const std::string& state) {
                juce::MemoryBlock b;
                b.fromBase64Encoding (juce::String (state));
                return "\"" + b.toString() + "\"";
            };
            for (const auto sandboxed : { false, true })
            {
                const juce::String where = sandboxed ? "G in a process of its own" : "G in LYNX";
                setPluginSandboxMode (sandboxed ? SandboxMode::perPlugin : SandboxMode::inProcess);
                // (the first save works, and after the value moved every save fails)
                for (const auto fail : { 1, 2, 3 })
                {
                    const auto name = where + ", " + (fail == 1 ? "the save fails and writes nothing" : fail == 2 ? "the save fails half way" : "the save says it worked and wrote nothing");
                    Device device (512);
                    AudioEngine e (true, -1, false, true);
                    e.getPluginHost().addPluginFile (plugin);
                    e.setSong (song ({ text (0.1, fail) }));
                    e.deviceCallback().audioDeviceAboutToStart (&device);
                    const juce::ScopeGuard stopped { [&e] { e.stop(); e.deviceCallback().audioDeviceStopped(); } };
                    auto* p = pluginOf (e, 0);
                    check (name + ": hosted", p != nullptr && isSandboxedPlugin (*p) == sandboxed && ! p->getParameters().isEmpty());
                    if (p == nullptr)
                        continue;
                    e.play();
                    run (e, 200);
                    e.capturePluginStates();
                    const auto known = saved (e);
                    check (name + ": a save that works is taken", std::abs (valueIn (known) - 0.1) < 1.0e-3, shown (known));
                    p->getParameters()[0]->setValueNotifyingHost (0.9f);
                    run (e, 300);
                    takePluginStatesKept();
                    const auto told = pluginStateKeptNotices();
                    e.capturePluginStates();
                    e.capturePluginStates();
                    check (name + ": the user is told once, by name", pluginStateKeptNotices() == told + 1 && takePluginStatesKept() == juce::StringArray (type->name),
                           juce::String (pluginStateKeptNotices() - told));
                    check (name + ": the last state known is kept", saved (e) == known, shown (saved (e)));
                    {
                        // (a preset holds what the plugin has now, or is not written: never older settings, never none)
                        const juce::TemporaryFile preset (".lynxpreset");
                        juce::String why;
                        const auto written = lynx::pluginpresetui::save (*p, preset.getFile(), "192a", why);
                        check (name + ": no preset is saved, and it says so", ! written && ! preset.getFile().existsAsFile() && why.isNotEmpty(), (written ? "written; " : "") + why);
                    }
                    // (and the project opens with it)
                    AudioEngine again (true, -1, false, true);
                    again.getPluginHost().addPluginFile (plugin);
                    again.setSong (e.getSong());
                    auto* q = pluginOf (again, 0);
                    check (name + ": the project opens with it", q != nullptr && ! q->getParameters().isEmpty() && std::abs (q->getParameters()[0]->getValue() - 0.1f) < 1.0e-3f,
                           q != nullptr && ! q->getParameters().isEmpty() ? juce::String (q->getParameters()[0]->getValue()) : juce::String ("no plugin"));
                }
                {
                    // (no save ever worked here: what is known came from the project)
                    AudioEngine e (true, -1, false, true);
                    e.getPluginHost().addPluginFile (plugin);
                    const auto known = text (0.9, 1);
                    e.setSong (song ({ known }));
                    e.capturePluginStates();
                    check (where + ", the first save after the project opened fails: the project's state is kept", saved (e) == known, shown (saved (e)));
                }
                {
                    // (the Remote API gives a running plugin another state although its save fails, by undo and by an edit)
                    const auto name = where + ", the Remote API while the save fails: ";
                    const auto logFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx192a", ".log");
                    env ("LYNX_TEST_SLOW_LOG", logFile.getFullPathName());
                    const juce::ScopeGuard logged { [&logFile] { env ("LYNX_TEST_SLOW_LOG", {}); logFile.deleteFile(); } };
                    Device device (512);
                    AudioEngine e (true, -1, false, true);
                    e.getPluginHost().addPluginFile (plugin);
                    e.setSong (song ({ text (0.1, 1) }));
                    e.deviceCallback().audioDeviceAboutToStart (&device);
                    const juce::ScopeGuard stopped { [&e] { e.deviceCallback().audioDeviceStopped(); } };
                    const auto value = [&logFile] { // (what the plugin itself has, from its log)
                        juce::StringArray lines;
                        logFile.readLines (lines);
                        for (int k = lines.size(); --k >= 0;)
                            if (const auto w = juce::StringArray::fromTokens (lines[k], " ", {}); w.size() == 5 && (w[3] == "loaded" || w[3] == "value"))
                                return w[4].getDoubleValue();
                        return -1.0;
                    };
                    const auto tried = [] (const std::function<void()>& call) {
                        try { call(); }
                        catch (const RemoteError& x) { return juce::String (x.code) + ": " + x.what(); }
                        return juce::String();
                    };
                    const auto set = [&e, &text] (double v) {
                        e.editSongRemoteTransaction ([&] (Song& s) { s.channels[0].plugin.state = text (v, 1); });
                    };
                    const auto moved = [&] { // (from here on every save fails)
                        pluginOf (e, 0)->getParameters()[0]->setValueNotifyingHost (0.9f);
                        run (e, 300);
                        return std::abs (value() - 0.9) < 1.0e-3;
                    };
                    const auto is = [&] (double v) { return std::abs (value() - v) < 1.0e-3 && std::abs (valueIn (saved (e)) - v) < 1.0e-3; };
                    auto error = tried ([&] { set (0.2); });
                    run (e, 100);
                    check (name + "an edit sets it", error.isEmpty() && is (0.2), error + " value " + juce::String (value()));
                    auto was = moved();
                    error = tried ([&] { e.undoRemoteControl(); });
                    run (e, 100);
                    check (name + "undo brings the state before back", was && error.isEmpty() && is (0.1), error + " value " + juce::String (value()));
                    was = moved();
                    error = tried ([&] { set (0.3); });
                    run (e, 100);
                    check (name + "an edit replaces it", was && error.isEmpty() && is (0.3), error + " value " + juce::String (value()));
                }
                {
                    // (nothing known: as before)
                    env ("LYNX_TEST_SLOW_FAIL", "1");
                    AudioEngine e (true, -1, false, true);
                    e.getPluginHost().addPluginFile (plugin);
                    e.setSong (song ({ std::string() }));
                    e.capturePluginStates();
                    check (where + ", a plugin that never gave a state: as before", saved (e).empty() || saved (e) == "0.", saved (e));
                    if (auto* p = pluginOf (e, 0))
                    {
                        const juce::TemporaryFile preset (".lynxpreset");
                        juce::String why;
                        check (where + ", a plugin that never gave a state: its preset is saved as before", lynx::pluginpresetui::save (*p, preset.getFile(), "192a", why), why);
                    }
                    env ("LYNX_TEST_SLOW_FAIL", {});
                }
                finishSandboxTeardowns (15000);
            }
            setPluginSandboxMode (before);
        }

        // ---- P (round 192a, JUCE fix 641): a plugin's process that is frozen, its pipe full ------------------------------
        // LYNX sees it is gone as soon as before the fix, its message thread waits no longer than one write's time-out (10 s),
        // and removing the plugin or closing LYNX (finishSandboxTeardowns, as Main.cpp's shutdown) still works meanwhile.
        void frozenHost()
        {
           #if JUCE_LINUX
            using namespace lynx;
            juce::MemoryBlock large (1000000);
            large.fillWith ('x');
            // (runs the message loop; the longest time it did not get to run is what a user sees as a frozen window)
            const auto pump = [] (const std::function<bool()>& until, int ms, double& longestGap) {
                const auto start = juce::Time::getMillisecondCounterHiRes();
                auto last = start;
                while (! until() && juce::Time::getMillisecondCounterHiRes() - start < ms)
                {
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                    juce::Thread::sleep (5);
                    const auto now = juce::Time::getMillisecondCounterHiRes();
                    longestGap = juce::jmax (longestGap, now - last);
                    last = now;
                }
                return juce::Time::getMillisecondCounterHiRes() - start;
            };
            const auto timed = [] (const std::function<void()>& call) {
                const auto start = juce::Time::getMillisecondCounterHiRes();
                call();
                return juce::Time::getMillisecondCounterHiRes() - start;
            };
            const auto num = [] (double ms) { return juce::String (ms, 0) + " ms"; };
            const auto open = [this] (const juce::String& group) {
                juce::String error;
                return createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 0, 0.3), error, group);
            };
            // (closing: what LYNX's shutdown waits, 2 s at most; the rest goes on without it)
            const auto closing = [&] (const juce::String& name) {
                auto all = false;
                const auto quit = timed ([&] { all = finishSandboxTeardowns (2000); });
                const auto rest = timed ([] { finishSandboxTeardowns (40000); });
                check (name + ": closing LYNX waits 2 s at most, and the teardown ends", quit < 2300.0 && sandboxTeardownsRunning() == 0, num (quit) + (all ? "" : " (not done yet)") + ", then " + num (rest));
            };
            for (const auto full : { false, true })
            {
                const juce::String name = full ? "P frozen, a 1 MB state being loaded" : "P frozen while it plays";
                auto p = open ({});
                check (name + ": hosted", p != nullptr);
                if (p == nullptr)
                    continue;
                auto gap = 0.0;
                pump ([] { return false; }, 1500, gap);
                const auto pid = sandboxedPluginProcessId (*p);
                ::kill ((pid_t) pid, SIGSTOP);
                gap = 0.0;
                const auto start = juce::Time::getMillisecondCounterHiRes();
                const auto blocked = full ? timed ([&] { p->setStateInformation (large.getData(), (int) large.getSize()); }) : 0.0;
                // (round 192a: by a block that does not come back, or a write that does not end; no ping has to come any more)
                juce::AudioBuffer<float> buffer (juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), 512);
                pump ([&p, &buffer, full] {
                    juce::MidiBuffer midi;
                    if (! full)
                        p->processBlock (buffer, midi);
                    return isSandboxedPluginDead (*p);
                }, 40000, gap);
                const auto total = juce::Time::getMillisecondCounterHiRes() - start;
                check (name + ": LYNX notices it", isSandboxedPluginDead (*p) && total < 14000.0, "after " + num (total) + ", the message thread blocked " + num (blocked) + ", window's longest gap otherwise " + num (gap));
                check (name + ": the message thread waits one time-out at most", blocked < 11000.0 && gap < 500.0);
                const auto removed = timed ([&] { p = nullptr; });
                check (name + ": removing the plugin does not wait", removed < 500.0, num (removed));
                closing (name);
                ::kill ((pid_t) pid, SIGKILL); // (the process this test started and froze)
            }
            {
                const juce::String name = "P frozen, a write stuck while another plugin of the process is removed and LYNX closes";
                auto a = open ("vendor:192a"), b = open ("vendor:192a");
                check (name + ": hosted", a != nullptr && b != nullptr && sandboxedPluginProcessId (*a) == sandboxedPluginProcessId (*b));
                if (a != nullptr && b != nullptr)
                {
                    auto gap = 0.0;
                    pump ([] { return false; }, 1500, gap);
                    const auto pid = sandboxedPluginProcessId (*a);
                    ::kill ((pid_t) pid, SIGSTOP);
                    gap = 0.0;
                    const auto start = juce::Time::getMillisecondCounterHiRes();
                    std::atomic<double> blocked { 0.0 };
                    std::thread loading ([&] { blocked = timed ([&] { a->setStateInformation (large.getData(), (int) large.getSize()); }); });
                    pump ([] { return false; }, 1000, gap);
                    const auto removed = timed ([&] { b = nullptr; });
                    const auto quit = timed ([] { finishSandboxTeardowns (2000); });
                    pump ([&a] { return isSandboxedPluginDead (*a); }, 40000, gap);
                    const auto total = juce::Time::getMillisecondCounterHiRes() - start;
                    loading.join();
                    check (name + ": removed at once, closing 2 s at most", removed < 500.0 && quit < 2300.0, num (removed) + ", " + num (quit));
                    check (name + ": LYNX notices it, its window painting", isSandboxedPluginDead (*a) && total < 14000.0 && gap < 500.0,
                           "after " + num (total) + ", the write waited " + num (blocked.load()) + ", window's longest gap " + num (gap));
                    a = nullptr;
                    closing (name);
                    ::kill ((pid_t) pid, SIGKILL);
                }
            }
           #endif
        }

        // ---- H (round 192a): a plugin process LYNX is done with ends, whatever its plugin does ----------------------------
        // The app gives a process that is asked to end 30 s without any work, 5 minutes while it works, and 5 minutes for a
        // state that is being saved or loaded; LYNX itself ends it when it outlives that by a minute (LYNX_TEST_END_MS: idle,
        // working, saving, that minute, in ms, shorter here).
        static bool processRuns (int pid) { return lynx::processRunsForTest (pid); }
        static void endProcess (int pid) { lynx::endProcessForTest (pid); } // (one this test started)
        // the ms until the process is gone (-1: it still runs, and is ended here)
        static double goneAfter (int pid, int ms)
        {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            while (juce::Time::getMillisecondCounterHiRes() - start < ms)
            {
                if (! processRuns (pid))
                    return juce::Time::getMillisecondCounterHiRes() - start;
                juce::Thread::sleep (20);
            }
            endProcess (pid);
            return -1.0;
        }

        void stuckHost()
        {
            using namespace lynx;
            const auto open = [this] (const std::string& state, const juce::String& group = {}) {
                juce::String error;
                auto p = createSandboxedPlugin (*type, 48000.0, 512, state, error, group);
                check ("H hosted", p != nullptr, error);
                return p;
            };
            const auto say = [] (double ms) { return ms < 0.0 ? juce::String ("it still ran") : "gone after " + juce::String (ms, 0) + " ms"; };
            const auto logFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx192a", ".log");
            const juce::ScopeGuard back { [&logFile] {
                for (const auto* name : { "LYNX_TEST_END_MS", "LYNX_TEST_SLOW_DESTROY", "LYNX_TEST_SLOW_LOG", "LYNX_TEST_OPEN_MS" })
                    env (name, {});
                logFile.deleteFile();
            } };

            // macOS: such a process is gone sooner than its time limit (0.1.35.1 did the same: 1.0 to 1.2 s for one that never finishes
            // closing, 0.2 to 1.1 s for one that hangs while it saves; what ends it is not known), so only the upper limit counts
           #if JUCE_MAC
            constexpr double closingAtLeast = 0.0, savingAtLeast = 0.0;
           #else
            constexpr double closingAtLeast = 1300.0, savingAtLeast = 1800.0;
           #endif
            env ("LYNX_TEST_END_MS", "1500,4000,6000,3000");
            if (auto p = open (stateOf (0, 0, 0, 0.3)))
            {
                const auto pid = sandboxedPluginProcessId (*p);
                p = nullptr;
                const auto gone = goneAfter (pid, 8000);
                check ("H a plugin that closes as it should: its process ends by itself", gone >= 0.0 && gone < 1500.0, say (gone));
            }
            env ("LYNX_TEST_SLOW_DESTROY", "60000");
            if (auto p = open (stateOf (0, 0, 0, 0.3)))
            {
                const auto pid = sandboxedPluginProcessId (*p);
                p = nullptr;
                const auto gone = goneAfter (pid, 12000);
                check ("H a plugin that never finishes closing: its process ends, after the time it is given", gone >= closingAtLeast && gone < 5000.0, say (gone));
            }
            env ("LYNX_TEST_SLOW_DESTROY", {});
            env ("LYNX_TEST_END_MS", "1500,4000,13000,3000");
            if (auto p = open (stateOf (0, 25000, 0, 0.3))) // (its settings are read as it opens, too: below the 30 s LYNX gives that)
            {
                const auto pid = sandboxedPluginProcessId (*p);
                juce::MemoryBlock state;
                p->getStateInformation (state); // (LYNX waits 10 s for it)
                p = nullptr;
                const auto gone = goneAfter (pid, 15000);
                check ("H a plugin that hangs while it saves: it gets the longer time from when that began", gone >= savingAtLeast && gone < 7000.0, say (gone));
            }
            env ("LYNX_TEST_END_MS", "1000,4000,20000,3000");
            env ("LYNX_TEST_SLOW_LOG", logFile.getFullPathName());
            if (auto p = open (stateOf (0, 13000, 0, 0.3)))
            {
                const auto pid = sandboxedPluginProcessId (*p);
                juce::MemoryBlock state;
                p->getStateInformation (state);
                p = nullptr;
                const auto gone = goneAfter (pid, 15000);
                const auto text = logFile.loadFileAsString();
                check ("H a plugin that needs 13 s to save is not cut short", gone >= 0.0 && gone < 8000.0 && text.contains ("saved") && text.contains ("destroyed"), say (gone) + ", " + text.replace ("\n", "; "));
            }
            env ("LYNX_TEST_SLOW_LOG", {});
           #if ! JUCE_WINDOWS
            env ("LYNX_TEST_END_MS", "1000,1500,1500,1500");
            if (auto p = open (stateOf (0, 0, 0, 0.3)))
            {
                // (frozen: it cannot end itself)
                const auto pid = sandboxedPluginProcessId (*p);
                ::kill ((pid_t) pid, SIGSTOP);
                p = nullptr;
                const auto gone = goneAfter (pid, 20000);
                check ("H a process that is frozen is ended by LYNX, after the time it has itself", gone > 2500.0 && gone < 8000.0, say (gone));
            }
           #endif
            env ("LYNX_TEST_END_MS", "1500,4000,6000,3000");
            env ("LYNX_TEST_OPEN_MS", "2000,2000,8000");
            if (auto first = open (stateOf (0, 0, 0, 0.2), "vendor:192ah"))
            {
                // (the process is shared and its message thread hangs in the second plugin: LYNX gives up on both. The first one
                // stays in the project, with the state it had)
                const auto pid = sandboxedPluginProcessId (*first);
                juce::MemoryBlock state;
                first->getStateInformation (state);
                juce::String error;
                auto second = createSandboxedPlugin (*type, 48000.0, 512, stateOf (60000, 0, 0, 0.7), error, "vendor:192ah");
                check ("H a process that hangs is given up on", second == nullptr && isSandboxedPluginDead (*first), error);
                const auto gone = goneAfter (pid, 12000);
                check ("H a process that was given up on ends, its plugins still in the project", gone >= 0.0 && gone < 5000.0, say (gone));
                const auto kept = lastKnownPluginState (*first);
                check ("H the state it had is kept", kept && std::abs (valueIn (*kept) - 0.2) < 1.0e-3);
            }
            env ("LYNX_TEST_OPEN_MS", {});
            {
                // (another LYNX, killed while its plugin's process hangs)
                const auto pids = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx192a", ".pids");
                const auto profile = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx192a", "-profile");
                const auto ownProfile = juce::SystemStats::getEnvironmentVariable ("LYNX_PROFILE_DIR", {});
                env ("LYNX_TEST_HOST_PIDS", pids.getFullPathName());
                env ("LYNX_TEST_SLOW_DESTROY", "60000");
                env ("LYNX_PROFILE_DIR", profile.getFullPathName());
                juce::ChildProcess other;
                const auto started = other.start (juce::StringArray { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName(), "--slowhost191ptest",
                                                                      pids.withFileExtension ("txt").getFullPathName(), plugin.getFullPathName(), "Hchild" }, 0);
                env ("LYNX_PROFILE_DIR", ownProfile);
                env ("LYNX_TEST_SLOW_DESTROY", {});
                env ("LYNX_TEST_HOST_PIDS", {});
                juce::StringArray both;
                for (int k = 0; k < 600 && both.size() < 2; ++k)
                {
                    juce::Thread::sleep (100);
                    both = juce::StringArray::fromTokens (pids.loadFileAsString().trim(), " ", {});
                }
                check ("H another LYNX with a plugin in its own process", started && both.size() == 2);
                if (both.size() == 2)
                {
                    endProcess (both[0].getIntValue());
                    const auto gone = goneAfter (both[1].getIntValue(), 25000);
                    check ("H LYNX was killed: the plugin's process ends although its plugin hangs", gone >= 0.0 && gone < 8000.0, say (gone));
                }
                other.kill();
                pids.deleteFile();
                pids.withFileExtension ("txt").deleteFile();
                profile.deleteRecursively();
            }
            finishSandboxTeardowns (15000);
        }
        // (the other LYNX of that case: one plugin in its own process, until it is killed)
        void hostUntilKilled()
        {
            juce::String error;
            const auto p = lynx::createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 0, 0.3), error);
            if (p == nullptr)
                return;
            const auto own = lynx::ownProcessIdForTest();
            const juce::File out (juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_HOST_PIDS", {}));
            const juce::TemporaryFile written (out);
            written.getFile().replaceWithText (juce::String (own) + " " + juce::String (lynx::sandboxedPluginProcessId (*p)));
            written.overwriteTargetFileWithTemporary();
            juce::Thread::sleep (90000);
        }

        // ---- I (round 192a): many plugins in one process -----------------------------------------------------------------
        void sideBySide()
        {
            using namespace lynx;
            for (const auto count : { 2, 20 })
            {
                // (the order: a state read after another was loaded is the new one; so is one read after a parameter's block)
                const juce::String name = "I [guards the order, no proof of the fix: also ok before it] " + juce::String (count) + " plugins in one process: ";
                std::vector<std::unique_ptr<juce::AudioPluginInstance>> plugins;
                juce::String error;
                for (int k = 0; k < count && error.isEmpty(); ++k)
                    if (auto p = createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 0, 0.1), error, "vendor:192ai" + juce::String (count)))
                    {
                        p->setRateAndBufferSizeDetails (48000.0, 512);
                        plugins.push_back (std::move (p));
                    }
                auto together = (int) plugins.size() == count;
                for (const auto& p : plugins)
                    together = together && sandboxedPluginProcessId (*p) == sandboxedPluginProcessId (*plugins[0]);
                check (name + "hosted", together, error);
                if (! together)
                    continue;
                const auto valueOf = [] (juce::AudioPluginInstance& p) {
                    juce::MemoryBlock b;
                    p.getStateInformation (b);
                    return valueIn (b.toBase64Encoding().toStdString());
                };
                const auto load = [] (juce::AudioPluginInstance& p, double v) {
                    juce::MemoryBlock b;
                    b.fromBase64Encoding (juce::String (stateOf (0, 0, 0, v)));
                    p.setStateInformation (b.getData(), (int) b.getSize());
                };
                auto wrong = 0;
                for (int k = 0; k < count; ++k)
                    load (*plugins[(std::size_t) k], 0.2 + 0.01 * k);
                for (int k = 0; k < count; ++k)
                    wrong += std::abs (valueOf (*plugins[(std::size_t) k]) - (0.2 + 0.01 * k)) > 1.0e-3 ? 1 : 0;
                check (name + "every state read after a load is the loaded one", wrong == 0, juce::String (wrong) + " wrong");
                wrong = 0;
                for (int k = 0; k < count; ++k)
                {
                    auto& p = *plugins[(std::size_t) k];
                    p.getParameters()[0]->setValueNotifyingHost ((float) (0.5 + 0.01 * k));
                    juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 512);
                    juce::MidiBuffer midi;
                    p.setNonRealtime (true); // (it waits for the block's answer)
                    p.processBlock (buffer, midi);
                    wrong += std::abs (valueOf (p) - (0.5 + 0.01 * k)) > 1.0e-3 ? 1 : 0;
                }
                check (name + "every state read after a parameter's block has it", wrong == 0, juce::String (wrong) + " wrong");
                wrong = 0;
                for (int k = 0; k < count; ++k)
                {
                    auto& p = *plugins[(std::size_t) k];
                    load (p, 0.3);
                    load (p, 0.7 + 0.01 * k);
                    wrong += std::abs (valueOf (p) - (0.7 + 0.01 * k)) > 1.0e-3 ? 1 : 0;
                }
                check (name + "the last of two loads counts", wrong == 0, juce::String (wrong) + " wrong");
            }
            finishSandboxTeardowns (15000);

            const auto before = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::allTogether);
            {
                const juce::String name = "I six plugins in one process, the first saves in 25 s: ";
                constexpr int count = 6;
                Device device (512);
                AudioEngine e (true, -1, false, true);
                e.getPluginHost().addPluginFile (plugin);
                auto states = std::vector<std::string> { stateOf (0, 25000, 0, 0.1) };
                while ((int) states.size() < count)
                    states.push_back (stateOf (0, 0, 0, 0.1));
                e.setSong (song (states));
                e.deviceCallback().audioDeviceAboutToStart (&device);
                const juce::ScopeGuard stopped { [&e] { e.stop(); e.deviceCallback().audioDeviceStopped(); } };
                const auto run = [&e] (int ms) {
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
                e.play();
                run (300);
                auto hosted = true;
                for (int c = 0; c < count; ++c)
                    if (auto* p = pluginOf (e, c); p != nullptr && isSandboxedPlugin (*p) && ! p->getParameters().isEmpty())
                        p->getParameters()[0]->setValueNotifyingHost (0.9f);
                    else
                        hosted = false;
                check (name + "hosted", hosted);
                if (hosted)
                {
                    run (300);
                    const auto start = juce::Time::getMillisecondCounter();
                    e.capturePluginStates();
                    const auto waited = msSince (start);
                    auto dead = 0;
                    for (int c = 0; c < count; ++c)
                        dead += isSandboxedPluginDead (*pluginOf (e, c)) ? 1 : 0;
                    check (name + "a save waits for it once, not once per plugin", waited < 13000.0, "the save waited " + juce::String (waited, 0) + " ms");
                    check (name + "none is given up on", dead == 0, juce::String (dead));
                    run (juce::jmax (0, 27000 - (int) msSince (start)));
                    {
                        const ScopedStatePatience patience (StatePatience::background);
                        e.capturePluginStates();
                    }
                    auto right = 0;
                    for (int c = 0; c < count; ++c)
                        right += std::abs (valueIn (std::string (e.getSong().channels[(std::size_t) c].plugin.state)) - 0.9) < 1.0e-3 ? 1 : 0;
                    check (name + "the settings of all came late and are kept", right == count, juce::String (right) + " of " + juce::String (count));
                }
            }
            finishSandboxTeardowns (30000);
            setPluginSandboxMode (before);
            groupStaysTogether();
        }

        // Which process a plugin lands in does not depend on what the others are doing: it waits for its turn. Only a process
        // that is given up on is replaced, and the new one is then the group's.
        void groupStaysTogether()
        {
            using namespace lynx;
            const auto open = [this] (double value, juce::String& error, int save = 0) {
                return createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, save, 0, value), error, "vendor:192ag");
            };
            // (asked for its settings without waiting for them: the process is busy with them for `save` ms)
            const auto keepBusy = [] (juce::AudioPluginInstance& p) {
                juce::MemoryBlock state;
                p.getStateInformation (state); // (waits 10 s, so LYNX knows it as a slow one)
            };
            const juce::ScopeGuard back { [] { env ("LYNX_TEST_SILENT_MS", {}); } };
            juce::String error;
            {
                auto slow = open (0.2, error, 16000);
                check ("I a plugin joins a busy group: hosted", slow != nullptr, error);
                if (slow != nullptr)
                {
                    keepBusy (*slow);
                    const auto start = juce::Time::getMillisecondCounter();
                    auto next = open (0.4, error);
                    const auto waited = msSince (start);
                    check ("I a plugin joins a busy group: it waits for its turn and runs in the group's process",
                           next != nullptr && sandboxedPluginProcessId (*next) == sandboxedPluginProcessId (*slow) && waited > 3000.0 && waited < 12000.0,
                           error + " after " + juce::String (waited, 0) + " ms");
                    check ("I a plugin joins a busy group: nothing is given up on", ! isSandboxedPluginDead (*slow));
                }
            }
            finishSandboxTeardowns (30000);
            env ("LYNX_TEST_SILENT_MS", "15000");
            {
                auto stuck = open (0.2, error, 25000); // (it opens in that time, and hangs longer than the 15 s above)
                check ("I a group whose process is stuck: hosted", stuck != nullptr, error);
                if (stuck != nullptr)
                {
                    keepBusy (*stuck);
                    auto next = open (0.4, error);
                    check ("I a group whose process is stuck: it is given up on, and the new plugin gets a new one",
                           next != nullptr && ! isSandboxedPluginDead (*next) && isSandboxedPluginDead (*stuck)
                               && sandboxedPluginProcessId (*next) != sandboxedPluginProcessId (*stuck), error);
                    auto third = open (0.6, error);
                    check ("I a group whose process is stuck: the new one is the group's from then on",
                           next != nullptr && third != nullptr && sandboxedPluginProcessId (*third) == sandboxedPluginProcessId (*next), error);
                }
            }
            finishSandboxTeardowns (30000);
        }

        // ---- L (round 192a): the way out of the line ----------------------------------------------------------------------
        // A plugin added to a group whose process is busy waits for its turn, for minutes if need be, on the message thread.
        // LYNX says which plugin it waits for after a few seconds and takes a Cancel: nothing is added, the group goes on.
        void cancelInLine()
        {
            using namespace lynx;
            const auto modeBefore = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::perVendor);
            struct Seen
            {
                juce::String busy;
                int asked = 0, withoutCancel = 0;
                double cancelAfter = 4.0; // (seconds; below 0: never)
            };
            auto seen = std::make_shared<Seen>();
            auto watch = std::make_shared<PluginCreationWatch>();
            watch->line = [seen] (const PluginCreationWatch::Line& l) {
                ++seen->asked;
                if (l.busy.isNotEmpty())
                    seen->busy = l.busy;
                if (! l.canCancel)
                    ++seen->withoutCancel;
                return ! (l.canCancel && seen->cancelAfter >= 0.0 && l.seconds >= seen->cancelAfter);
            };
            setPluginCreationWatch (watch);
            const juce::ScopeGuard back { [modeBefore] {
                setPluginCreationWatch (nullptr);
                setPluginSandboxMode (modeBefore);
                finishSandboxTeardowns (30000);
            } };
            {
                AudioEngine e (false);
                e.getPluginHost().addPluginFile (plugin);
                auto s = song ({ stateOf (0, 25000, 0, 0.2) });
                e.setSong (std::move (s));
                auto* busy = pluginOf (e, 0);
                check ("L hosted in the group's process", busy != nullptr && isSandboxedPlugin (*busy));
                if (busy == nullptr)
                    return;
                const auto pid = sandboxedPluginProcessId (*busy);
                const auto keepBusy = [&busy] {
                    // (nobody waits for one known to be slow: it is still at it afterwards)
                    const ScopedStatePatience patience (StatePatience::background);
                    juce::MemoryBlock state;
                    busy->getStateInformation (state); // (25 s of work, LYNX waits 10)
                };
                const auto add = [this] (Song& target) {
                    auto c = song ({ stateOf (0, 0, 0, 0.4) }).channels[0];
                    c.instance = {};
                    target.channels.push_back (c);
                };
                e.editSong ([] (Song& target) { target.bpm = 121.0; });
                e.undo(); // (a step to redo: a cancelled add leaves it)
                keepBusy();
                const auto steps = e.canUndo(), changed = e.isModified();
                auto start = juce::Time::getMillisecondCounter();
                const auto added = e.editSongOrCancel (add);
                auto took = msSince (start);
                check ("L Cancel is asked for while a new plugin stands in line, and taken at once", ! added && took > 3500.0 && took < 6000.0, juce::String (took, 0) + " ms");
                check ("L the plugin that is waited for is named", seen->busy == type->name, seen->busy);
                check ("L cancelled: nothing was added", e.getSong().channels.size() == 1 && e.canUndo() == steps && e.isModified() == changed && e.canRedo());
                check ("L cancelled: no failure is told", e.getPluginHost().getLoadFailures().isEmpty(), e.getPluginHost().getLoadFailures().joinIntoString ("; "));
                check ("L cancelled: the plugin that was there is the same one, in the same process",
                       pluginOf (e, 0) == busy && ! isSandboxedPluginDead (*busy) && sandboxedPluginProcessId (*busy) == pid);

                // the same through undo: a deleted plugin that would have to wait in line to come back
                seen->cancelAfter = -1.0;
                e.editSong (add); // (it waits for the rest of the 25 s)
                check ("L without a Cancel the next one waits for its turn and is there", e.getSong().channels.size() == 2 && pluginOf (e, 1) != nullptr
                       && sandboxedPluginProcessId (*pluginOf (e, 1)) == pid);
                check ("L an edit that cannot be taken back is not offered a Cancel", seen->withoutCancel > 0);
                e.editSong ([] (Song& target) { target.channels.pop_back(); });
                keepBusy();
                seen->cancelAfter = 1.0;
                start = juce::Time::getMillisecondCounter();
                e.undo();
                took = msSince (start);
                check ("L an undo that is cancelled changes nothing, and can be done again", e.getSong().channels.size() == 1 && e.canUndo() && took < 4000.0,
                       juce::String (e.getSong().channels.size()) + " channels after " + juce::String (took, 0) + " ms");
                seen->cancelAfter = -1.0;
                e.undo();
                check ("L ... and is, when it is not cancelled", e.getSong().channels.size() == 2 && pluginOf (e, 1) != nullptr);
                check ("L the group's process is the same through all of it", ! isSandboxedPluginDead (*busy) && sandboxedPluginProcessId (*busy) == pid
                       && sandboxProcessCount() == 1, juce::String (sandboxProcessCount()) + " processes");
            }
            clickInTheWait();
        }

        // The Cancel button itself: the message thread is in the wait and dispatches nothing, so the click is looked for in
        // the window's own queue (ui/WaitClick.h). A real one, through XTest (Linux; elsewhere: said, not checked).
        void clickInTheWait()
        {
            using namespace lynx;
            juce::Component window;
            window.setSize (500, 300);
            window.setTopLeftPosition (100, 100);
            window.addToDesktop (0);
            window.setVisible (true);
            ui::addNoticeHost (&window);
            const juce::ScopeGuard gone { [&window] {
                ui::dismiss ("plugin.loading");
                ui::removeNoticeHost (&window);
            } };
            ui::Notice n;
            n.id = "plugin.loading";
            n.text = tr ("Loading {0}...", { "B" });
            n.detail = tr ("Waiting for {0} to get ready...", { "A" });
            n.actionText = tr ("Cancel");
            n.action = [] {};
            ui::notify (std::move (n));
            ui::paintNoticesNow();
            const auto button = ui::noticeActionArea ("plugin.loading");
            check ("L the note has a Cancel button", ! button.isEmpty(), button.toString());
            check ("L no click, no Cancel", ! ui::noticeActionClicked ("plugin.loading"));
           #if JUCE_LINUX
            auto* xtst = dlopen ("libXtst.so.6", RTLD_NOW);
            auto* x11 = dlopen ("libX11.so.6", RTLD_NOW);
            auto motion = xtst != nullptr ? (int (*) (void*, int, int, int, unsigned long)) dlsym (xtst, "XTestFakeMotionEvent") : nullptr;
            auto press = xtst != nullptr ? (int (*) (void*, unsigned int, int, unsigned long)) dlsym (xtst, "XTestFakeButtonEvent") : nullptr;
            auto key = xtst != nullptr ? (int (*) (void*, unsigned int, int, unsigned long)) dlsym (xtst, "XTestFakeKeyEvent") : nullptr;
            auto keycode = x11 != nullptr ? (unsigned char (*) (void*, unsigned long)) dlsym (x11, "XKeysymToKeycode") : nullptr;
            auto openDisplay = x11 != nullptr ? (void* (*) (const char*)) dlsym (x11, "XOpenDisplay") : nullptr;
            auto closeDisplay = x11 != nullptr ? (int (*) (void*)) dlsym (x11, "XCloseDisplay") : nullptr;
            auto flush = x11 != nullptr ? (int (*) (void*)) dlsym (x11, "XFlush") : nullptr;
            auto* display = openDisplay != nullptr ? openDisplay (nullptr) : nullptr;
            if (display != nullptr && motion != nullptr && press != nullptr && flush != nullptr)
            {
                const auto click = [&] (juce::Point<int> at) {
                    at = juce::Desktop::getInstance().getDisplays().logicalToPhysical (at.toFloat() * juce::Desktop::getInstance().getGlobalScaleFactor()).roundToInt();
                    motion (display, -1, at.x, at.y, 0);
                    press (display, 1, 1, 0);
                    press (display, 1, 0, 0);
                    flush (display);
                    juce::Thread::sleep (200); // (as the wait does: nothing is dispatched)
                };
                click (button.getTopLeft() - juce::Point<int> (0, 30));
                check ("L a click beside it is not a Cancel", ! ui::noticeActionClicked ("plugin.loading"));
                click (button.getCentre());
                check ("L a click on it is", ui::noticeActionClicked ("plugin.loading"));
                check ("L ... once", ! ui::noticeActionClicked ("plugin.loading"));
                // Esc is the same, in whatever LYNX window the keys go to; what else was typed stays for later
                juce::Component focused;
                focused.setSize (200, 100);
                focused.setTopLeftPosition (700, 100);
                focused.setWantsKeyboardFocus (true);
                focused.addToDesktop (0);
                focused.setVisible (true);
                focused.toFront (true);
                focused.grabKeyboardFocus();
                // (until the window manager gave it the keys: a fixed 200 ms was too short once on a busy machine)
                for (int i = 0; i < 20 || (i < 1000 && ! focused.hasKeyboardFocus (false)); ++i)
                {
                    for (int k = 0; k < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++k) {}
                    juce::Thread::sleep (10);
                }
                const auto typeKey = [&] (unsigned long symbol) {
                    const auto code = keycode (display, symbol);
                    key (display, code, 1, 0);
                    key (display, code, 0, 0);
                    flush (display);
                    juce::Thread::sleep (200);
                };
                if (key != nullptr && keycode != nullptr && focused.hasKeyboardFocus (false))
                {
                    typeKey ('a');
                    check ("L another key is not a Cancel", ! ui::noticeActionClicked ("plugin.loading"));
                    typeKey (0xff1b); // (XK_Escape)
                    check ("L Esc is a Cancel, also after another key", ui::noticeActionClicked ("plugin.loading"));
                    check ("L ... once (Esc)", ! ui::noticeActionClicked ("plugin.loading"));
                }
                else
                    check ("L the keys go to a LYNX window", false);
                closeDisplay (display);
                return;
            }
           #endif
            log << "info L the click itself: not checked here\n";
        }

        // ---- M (round 192a): LYNX and the plugin's process are not of the same version --------------------------------------
        // LYNX-bridge32.exe left behind by an older installation, or LYNX's own file replaced while it runs (Linux, macOS). What
        // the two share in memory has another layout then: neither side may read it, and the user is told what to do.
        void otherVersion()
        {
            using namespace lynx;
            const juce::ScopeGuard back { [] {
                env ("LYNX_TEST_HOST_FORMAT", {});
                env ("LYNX_TEST_LYNX_FORMAT", {});
                finishSandboxTeardowns (30000);
            } };
            const auto deaths = pluginSandboxDeathCount();
            // (1: as LYNX SHARE 0.1.35 and before did it)
            for (const auto* older : { "LYNX_TEST_HOST_FORMAT", "LYNX_TEST_LYNX_FORMAT" })
            {
                const auto what = "M " + juce::String (juce::String (older) == "LYNX_TEST_HOST_FORMAT" ? "an older plugin process: " : "an older LYNX SHARE: ");
                env (older, "1");
                juce::String error;
                auto failure = SandboxFailure::none;
                const auto start = juce::Time::getMillisecondCounter();
                const auto p = createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 0, 0.2), error, {}, &failure);
                const auto took = msSince (start);
                env (older, {});
                check (what + "the plugin is refused at once", p == nullptr && failure == SandboxFailure::failed && took < 10000.0,
                       juce::String (took, 0) + " ms");
                check (what + "the user reads what to do", error.contains ("Close it and start it again"), error);
            }
            check ("M nobody is told that a plugin crashed", pluginSandboxDeathCount() == deaths);
            juce::String error;
            check ("M the same version loads it", createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 0, 0.2), error) != nullptr, error);
        }

        // ---- N (round 192a): a hosted plugin when another project opens, and with "Revert to last backup" -------------------
        // The same plugin in the same place, saved with the same settings, was kept running, so a knob moved since the save
        // stayed where it was: Revert did not bring the saved sound back, and the next save wrote the moved knob.
        void openedOver()
        {
            using namespace lynx;
            const auto before = pluginSandboxMode();
            const juce::ScopeGuard back { [before] {
                setPluginSandboxMode (before);
                finishSandboxTeardowns (30000);
            } };
            for (const auto sandboxed : { false, true })
            {
                const juce::String name = sandboxed ? "N in a process of its own: " : "N in LYNX: ";
                setPluginSandboxMode (sandboxed ? SandboxMode::perPlugin : SandboxMode::inProcess);
                Device device (512);
                AudioEngine e (true, -1, false, true);
                e.getPluginHost().addPluginFile (plugin);
                const auto project = song ({ stateOf (0, 0, 0, 0.2) });
                // (the device first: another rate makes the plugins again, here with the edit below, from the project's settings)
                e.deviceCallback().audioDeviceAboutToStart (&device);
                e.setSong (project);
                const juce::ScopeGuard stopped { [&e] { e.stop(); e.deviceCallback().audioDeviceStopped(); } };
                const auto run = [&e] (int blocks) {
                    std::vector<float> l (512), r (512);
                    float* outs[] = { l.data(), r.data() };
                    juce::AudioIODeviceCallbackContext context;
                    for (int k = 0; k < blocks; ++k)
                    {
                        e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                        juce::Thread::sleep (2);
                    }
                };
                // what the plugin itself has now (its own save), not what LYNX shows or the project says
                const auto has = [&e, this] {
                    juce::MemoryBlock b;
                    if (auto* p = pluginOf (e, 0))
                        p->getStateInformation (b);
                    return valueIn (b.toBase64Encoding().toStdString());
                };
                const auto is = [&has] (double v) { return std::abs (has() - v) < 1.0e-3; };
                const auto move = [&] (float v) {
                    if (auto* p = pluginOf (e, 0); p != nullptr && ! p->getParameters().isEmpty())
                        p->getParameters()[0]->setValueNotifyingHost (v);
                    run (30);
                };
                e.play();
                run (30);
                const auto hosted = pluginOf (e, 0) != nullptr && isSandboxedPlugin (*pluginOf (e, 0)) == sandboxed && is (0.2);
                check (name + "hosted", hosted, juce::String (has(), 3));
                if (! hosted)
                    continue;

                move (0.9f);
                check (name + "the knob is moved", is (0.9), juce::String (has(), 3));
                const auto running = e.getChannelInstrument (0);
                e.editSong ([] (Song& s) { s.channels[0].volume *= 0.5f; });
                run (4);
                const auto edited = is (0.9) && e.getChannelInstrument (0) == running;
                e.undo();
                run (4);
                check (name + "an edit and Undo keep the running plugin and its knob", edited && is (0.9) && e.getChannelInstrument (0) == running, juce::String (has(), 3));

                // Revert to last backup: stop, rewind, the file's song (nothing was captured since the save)
                e.stop();
                e.rewind();
                e.setSong (project);
                run (30);
                check (name + "Revert brings the saved value back", is (0.2), juce::String (has(), 3));
                e.capturePluginStates();
                check (name + "and the next save writes it", std::abs (valueIn (e.getSong().channels[0].plugin.state) - 0.2) < 1.0e-3, juce::String (valueIn (e.getSong().channels[0].plugin.state), 3));

                // the settings are in the project before the instance goes: a save first, then another project, then this one
                move (0.7f);
                e.capturePluginStates();
                const auto kept = e.getSong();
                e.setSong (song ({ stateOf (0, 0, 0, 0.4) }));
                run (30);
                check (name + "another project plays its own settings", is (0.4), juce::String (has(), 3));
                e.setSong (kept);
                run (30);
                check (name + "the first one comes back as it was saved", is (0.7), juce::String (has(), 3));
            }
        }

        // Nmemory (only when asked for; a measurement, no check): what LYNX and its plugin processes hold together at most
        // while a project opens over one with the same plugin (LYNX_TEST_SLOW_MEMORY=500), and how long the open takes
        void memoryWhileOpening()
        {
           #if JUCE_LINUX
            using namespace lynx;
            const auto held = [] { // MB: this process and its children (/proc)
                const auto own = (int) ::getpid();
                auto kb = 0.0;
                for (const auto& d : juce::File ("/proc").findChildFiles (juce::File::findDirectories, false))
                    if (d.getFileName().containsOnly ("0123456789"))
                    {
                        auto parent = 0;
                        auto rss = 0.0;
                        std::ifstream in (upath::fromUtf8 (d.getChildFile ("status").getFullPathName().toStdString()));
                        for (std::string l; std::getline (in, l);)
                        {
                            if (l.rfind ("PPid:", 0) == 0) parent = std::atoi (l.c_str() + 5);
                            if (l.rfind ("VmRSS:", 0) == 0) rss = std::atof (l.c_str() + 6);
                        }
                        if (parent == own || d.getFileName().getIntValue() == own)
                            kb += rss;
                    }
                return kb / 1024.0;
            };
            const auto before = pluginSandboxMode();
            for (const auto sandboxed : { false, true })
            {
                setPluginSandboxMode (sandboxed ? SandboxMode::perPlugin : SandboxMode::inProcess);
                {
                    Device device (512);
                    AudioEngine e (true, -1, false, true);
                    e.getPluginHost().addPluginFile (plugin);
                    e.deviceCallback().audioDeviceAboutToStart (&device);
                    const auto run = [&e] {
                        std::vector<float> l (512), r (512);
                        float* outs[] = { l.data(), r.data() };
                        juce::AudioIODeviceCallbackContext context;
                        for (int k = 0; k < 20; ++k)
                        {
                            e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                            e.dispatchPendingMessages();
                            juce::Thread::sleep (5);
                        }
                    };
                    const auto start = held();
                    e.setSong (song ({ stateOf (0, 0, 0, 0.2) }));
                    run();
                    const auto one = held();
                    std::atomic<bool> stop { false };
                    std::atomic<double> peak { 0.0 };
                    std::thread watch ([&] {
                        while (! stop.load())
                        {
                            peak = juce::jmax (peak.load(), held());
                            juce::Thread::sleep (5);
                        }
                    });
                    const auto t = juce::Time::getMillisecondCounterHiRes();
                    e.setSong (song ({ stateOf (0, 0, 0, 0.2) }));
                    const auto took = juce::Time::getMillisecondCounterHiRes() - t;
                    run();
                    finishSandboxTeardowns (30000);
                    juce::Thread::sleep (200);
                    stop = true;
                    watch.join();
                    log << "info Nmemory " << (sandboxed ? "own process" : "in LYNX") << ": empty " << juce::String (start, 0) << " MB, one project " << juce::String (one, 0)
                        << " MB, at most while the next one opens " << juce::String (peak.load(), 0) << " MB, afterwards " << juce::String (held(), 0) << " MB; the open took "
                        << juce::String (took, 0) << " ms\n";
                    e.deviceCallback().audioDeviceStopped();
                }
                finishSandboxTeardowns (30000);
            }
            setPluginSandboxMode (before);
           #endif
        }

        // ---- J (round 192a): a plugin set up again in its process (an export's start and end, another sample rate) ---------
        // The set-up belongs to the process's message thread. It ran on its audio thread, inside the first block. JUCE's VST3
        // host takes the message thread's lock for it, so a save that waits for the set-up and a set-up that waits for the
        // message thread stood still together.
        void setUpAgain()
        {
            using namespace lynx;
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx192aj", {});
            folder.createDirectory();
            const juce::ScopeGuard back { [&folder] {
                for (const auto* name : { "LYNX_TEST_SYNTH_LOG", "LYNX_TEST_SYNTH_STATE_MS", "LYNX_TEST_SLOW_ACTIVATE", "LYNX_TEST_OPEN_MS", "LYNX_TEST_SLOW_LOG" })
                    env (name, {});
                folder.deleteRecursively();
            } };
            juce::String error;

            // LYNX_TEST_SYNTH_VST3: LYNX Test Synth.vst3 (CLAP plugins are set up by LYNX's own host, which waits at most 5 s)
            const juce::File synthFile (juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_SYNTH_VST3", {}));
            std::optional<juce::PluginDescription> synth;
            {
                AudioEngine e (false);
                e.getPluginHost().addPluginFile (synthFile);
                for (const auto& t : e.getPluginHost().getKnownPlugins().getTypes())
                    if (t.name == "LYNX Test Synth" && t.pluginFormatName == "VST3")
                        synth = t;
            }
            check ("J LYNX Test Synth (VST3) is found (LYNX_TEST_SYNTH_VST3)", synth.has_value(), synthFile.getFullPathName());
            env ("LYNX_TEST_SYNTH_LOG", folder.getChildFile ("synth").getFullPathName());
            env ("LYNX_TEST_SYNTH_STATE_MS", "700");
            if (auto p = synth ? createSandboxedPlugin (*synth, 48000.0, 512, {}, error) : nullptr)
            {
                p->setRateAndBufferSizeDetails (48000.0, 512);
                p->prepareToPlay (48000.0, 512);
                juce::AudioBuffer<float> buffer (juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), 512);
                juce::MidiBuffer midi;
                std::thread save ([&p] {
                    juce::MemoryBlock state;
                    p->getStateInformation (state);
                });
                juce::Thread::sleep (300); // (the process's message thread is in the save)
                p->releaseResources();
                p->setNonRealtime (true);
                p->setRateAndBufferSizeDetails (96000.0, 512);
                p->prepareToPlay (96000.0, 512);
                const auto start = juce::Time::getMillisecondCounterHiRes();
                p->processBlock (buffer, midi);
                const auto took = juce::Time::getMillisecondCounterHiRes() - start;
                save.join();
                auto elsewhere = 0, inPlace = 0, stuck = 0;
                for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, "synth.*"))
                {
                    juce::String own;
                    for (const auto& l : juce::StringArray::fromLines (f.loadFileAsString()))
                    {
                        const auto parts = juce::StringArray::fromTokens (l, " ", {});
                        if (parts.size() > 1 && parts[0].startsWith ("W") && parts[1] == "timeout")
                            ++stuck;
                        if (parts.size() < 4 || ! parts[0].startsWith ("S"))
                            continue;
                        if (parts[1] == "made")
                            own = parts[3];
                        else
                            (parts[3] == own ? inPlace : elsewhere) += 1;
                    }
                }
                check ("J a save and a set-up do not wait for each other", stuck == 0 && took < 4000.0 && ! isSandboxedPluginDead (*p),
                       juce::String (stuck) + " save(s) timed out, the first block took " + juce::String (took, 0) + " ms");
                check ("J a VST3 is set up on its process's message thread", elsewhere == 0 && inPlace > 0,
                       juce::String (inPlace) + " call(s) there, " + juce::String (elsewhere) + " elsewhere");
            }
            else if (synth)
                check ("J hosted (VST3)", false, error);
            env ("LYNX_TEST_SYNTH_STATE_MS", {});
            env ("LYNX_TEST_SYNTH_LOG", {});
            finishSandboxTeardowns (15000);

            // live, at another sample rate: that plugin is silent for as long as it needs, the callback and the others play on
            {
                const juce::String name = "J [guards, no proof of the fix] a plugin that needs 13 s at another sample rate: ";
                const auto open = [&] {
                    auto p = createSandboxedPlugin (*type, 44100.0, 512, stateOf (0, 0, 0, 0.5), error);
                    if (p != nullptr)
                        p->setRateAndBufferSizeDetails (44100.0, 512);
                    return p;
                };
                auto other = open();
                env ("LYNX_TEST_SLOW_ACTIVATE", "13000");
                auto slow = open();
                env ("LYNX_TEST_SLOW_ACTIVATE", {});
                check (name + "hosted", other != nullptr && slow != nullptr, error);
                if (other != nullptr && slow != nullptr)
                {
                    juce::AudioBuffer<float> buffer (juce::jmax (2, slow->getTotalNumInputChannels(), slow->getTotalNumOutputChannels()), 512);
                    auto worst = 0.0, slowBack = -1.0;
                    auto otherSilent = 0, blocks = 0;
                    const auto play = [&] (double ms) {
                        const auto start = juce::Time::getMillisecondCounterHiRes();
                        for (auto now = 0.0; now < ms; now = juce::Time::getMillisecondCounterHiRes() - start)
                        {
                            for (auto* p : { slow.get(), other.get() })
                            {
                                juce::MidiBuffer midi;
                                if (blocks % 5 == 0) // (a set-up ends the notes)
                                    midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                                buffer.clear();
                                const auto t = juce::Time::getMillisecondCounterHiRes();
                                p->processBlock (buffer, midi);
                                worst = juce::jmax (worst, juce::Time::getMillisecondCounterHiRes() - t);
                                const auto sounds = buffer.getMagnitude (0, 512) > 0.01f;
                                if (p == slow.get() && sounds && slowBack < 0.0)
                                    slowBack = now;
                                if (p == other.get() && ! sounds)
                                    ++otherSilent;
                            }
                            ++blocks;
                            juce::Thread::sleep (10);
                        }
                    };
                    play (500.0);
                    for (auto* p : { slow.get(), other.get() })
                    {
                        p->releaseResources();
                        p->setRateAndBufferSizeDetails (48000.0, 512);
                        p->prepareToPlay (48000.0, 512);
                    }
                    play (200.0); // (the block that was on its way)
                    worst = 0.0;
                    otherSilent = 0;
                    slowBack = -1.0;
                    play (17000.0);
                    check (name + "it comes back by itself", ! isSandboxedPluginDead (*slow) && slowBack > 8000.0, "after " + juce::String (slowBack, 0) + " ms");
                    check (name + "nothing else waits or is silent", worst < 60.0 && otherSilent <= 3,
                           "longest block " + juce::String (worst, 1) + " ms, " + juce::String (otherSilent) + " silent block(s) of the other plugin");
                }
            }
            finishSandboxTeardowns (30000);

            exportsWhileNotReady (folder);
        }

        // An export asks a plugin in a separate process to be set up (its mode, and another rate than the device's). Here that
        // takes 3 s (Cancel) or 60 s (it never gets ready). No file, the older one stays, and the plugin plays live again. One that
        // works for 12 s, past the limit (8 s here), is waited for as long as a progress window shows it, with its Cancel.
        void exportsWhileNotReady (const juce::File& folder)
        {
            using namespace lynx;
           #if JUCE_LINUX || JUCE_WINDOWS // (the export's own thread needs this one to answer messages meanwhile)
            juce::String error;
            const auto before = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::perPlugin);
            const auto clap = type;
            std::optional<juce::PluginDescription> vst3;
            const juce::File synthFile (juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_SYNTH_VST3", {}));
            {
                AudioEngine e (false);
                e.getPluginHost().addPluginFile (synthFile);
                for (const auto& t : e.getPluginHost().getKnownPlugins().getTypes())
                    if (t.name == "LYNX Test Synth" && t.pluginFormatName == "VST3")
                        vst3 = t;
            }
            enum class Wait { cancelled, never, works, unseen, ready }; // (ready: after 3 s, and the export is done)
            struct Export
            {
                Wait wait;
                double rate; // (the device's: 48000)
                bool synth;  // LYNX Test Synth (VST3), else LYNX Test Slow (CLAP)
                bool newRate = false; // the device gets another one meanwhile
            };
            for (const auto& [wait, rate, isSynth, newRate] : { Export { Wait::cancelled, 48000.0, false }, Export { Wait::never, 48000.0, false }, Export { Wait::cancelled, 44100.0, false },
                                                       Export { Wait::never, 44100.0, false }, Export { Wait::cancelled, 44100.0, false, true },
                                                       Export { Wait::never, 44100.0, false, true }, Export { Wait::ready, 44100.0, false, true }, Export { Wait::ready, 44100.0, false }, Export { Wait::cancelled, 48000.0, true }, Export { Wait::never, 48000.0, true },
                                                       Export { Wait::cancelled, 44100.0, true }, Export { Wait::never, 44100.0, true }, Export { Wait::ready, 44100.0, true },
                                                       Export { Wait::works, 44100.0, false }, Export { Wait::unseen, 44100.0, false } })
            {
                const auto cancels = wait == Wait::cancelled, ready = wait == Wait::ready, never = ! cancels && ! ready, works = wait == Wait::works, seen = wait != Wait::unseen;
                const auto at = juce::String (rate, 0);
                const auto name = juce::String ("J an export at ") + at + " Hz " + (isSynth ? "(VST3) " : "")
                                  + (newRate ? "(another device rate meanwhile) " : "")
                                  + (cancels ? "cancelled while a plugin gets ready: " : ready ? "whose plugin gets ready: " : works ? "whose plugin works for long: " : seen ? "whose plugin never gets ready: "
                                                                                                                                       : "whose plugin works for long, with no window: ");
                error.clear();
                type = isSynth ? vst3 : clap;
                check (name + "the plugin is found", type.has_value());
                if (! type)
                    continue;
                const auto pluginName = type->name;
                const auto takes = cancels || ready ? "3000" : works || ! seen ? "12000" : "60000";
                const auto heard = folder.getChildFile ("export" + juce::String ((int) wait) + at + (isSynth ? "synth" : "") + (newRate ? "new" : "") + ".log"); // (what LYNX asked of the plugin)
                env ("LYNX_TEST_SLOW_LOG", heard.getFullPathName());
                env ("LYNX_TEST_SLOW_ACTIVATE", takes);
                env ("LYNX_TEST_SYNTH_ACTIVATE_MS", takes);
                env ("LYNX_TEST_SLOW_ACTIVATE_BUSY", works || ! seen ? "1" : "");
                (void) takeBackupAfterSetUp(); // (the case before)
                if (never)
                    env ("LYNX_TEST_OPEN_MS", "2000,2000,8000");
                else
                    env ("LYNX_TEST_OPEN_MS", {});
                Device device (512);
                AudioEngine e (true, -1, false, true);
                e.getPluginHost().addPluginFile (isSynth ? synthFile : plugin);
                // (the device first: another rate afterwards makes the plugins again, and one that has not played yet is set up at once)
                e.deviceCallback().audioDeviceAboutToStart (&device);
                e.setSong (song ({ isSynth ? std::string() : stateOf (0, 0, 0, 0.5) }));
                const juce::ScopeGuard stopped { [&e] { e.stop(); e.deviceCallback().audioDeviceStopped(); } };
                const auto pump = [] {
                    for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                };
                // the ms until the engine sounds (-1: not within `ms`)
                const auto soundsAfter = [&] (double ms) {
                    std::vector<float> l (512), r (512);
                    float* outs[] = { l.data(), r.data() };
                    juce::AudioIODeviceCallbackContext context;
                    e.getTransport().positionTicks.store (0.0); // (from the note's start)
                    e.play();
                    const auto start = juce::Time::getMillisecondCounterHiRes();
                    for (auto now = 0.0; now < ms; now = juce::Time::getMillisecondCounterHiRes() - start)
                    {
                        e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                        pump();
                        e.dispatchPendingMessages();
                        if (*std::max_element (l.begin(), l.end()) > 0.01f)
                            return now;
                        juce::Thread::sleep (10);
                    }
                    return -1.0;
                };
                const auto hosted = soundsAfter (5000.0) >= 0.0 && pluginOf (e, 0) != nullptr && isSandboxedPlugin (*pluginOf (e, 0));
                auto instances = 0;
                for (const auto& word : juce::StringArray::fromTokens (heard.loadFileAsString(), " \n", {}))
                    instances += word == "made" ? 1 : 0;
                check (name + "hosted, one instance", hosted && (isSynth || instances == 1), juce::String (instances) + " made");
                if (! hosted)
                    continue;
                if (! isSynth) // (a knob turned since the project was saved: 0.5 there)
                {
                    pluginOf (e, 0)->getParameters()[0]->setValueNotifyingHost (0.9f);
                    soundsAfter (5000.0);
                }
                e.stop();
                exportopts::Options o;
                o.sampleRate = rate;
                const auto file = folder.getChildFile ("song.wav");
                file.replaceWithText ("an older file");
                auto ok = true, named = false, backedUp = false, tooSoon = false;
                auto took = -1.0, longestTurn = 0.0, inBackup = -1.0;
                juce::String how;
                {
                    const auto opening = juce::Time::getMillisecondCounterHiRes();
                    auto hold = LiveExportHold::open (e);
                    ExportJob job (e.getSong(), o, file);
                    how << "ready to start after " << juce::String (juce::Time::getMillisecondCounterHiRes() - opening, 0) << " ms with " << job.livePlugins() << " live plugin(s)";
                    std::atomic<bool> done { false }, cancel { false };
                    std::thread render ([&] {
                        ok = job.run ([&] (double) { return ! cancel.load(); }, error);
                        done = true;
                    });
                    const auto start = juce::Time::getMillisecondCounterHiRes();
                    while (! done.load())
                    {
                        const auto turn = juce::Time::getMillisecondCounterHiRes();
                        pump();
                        if ((cancels || newRate) && ! backedUp && turn - start > 200.0) // (the timed backup, as MainComponent::autosave reads the settings)
                        {
                            const ScopedStatePatience patience (StatePatience::background);
                            e.capturePluginStates();
                            backedUp = true;
                            inBackup = isSynth ? -1.0 : valueIn (e.getSong().channels[0].plugin.state);
                            tooSoon = takeBackupAfterSetUp();
                            if (newRate)
                                e.getTransport().sampleRate.store (96000.0);
                        }
                        longestTurn = juce::jmax (longestTurn, juce::Time::getMillisecondCounterHiRes() - turn);
                        juce::Thread::sleep (2);
                        if (seen && AudioEngine::renderWaitsFor() == pluginName) // (the progress window's text: it asks again and again)
                            named = true;
                        if (cancels && juce::Time::getMillisecondCounterHiRes() - start > 500.0)
                            cancel = true;
                    }
                    took = juce::Time::getMillisecondCounterHiRes() - start;
                    render.join();
                    if (newRate) // (its process is gone or done with it: the plugin made now is quick)
                    {
                        env ("LYNX_TEST_SLOW_ACTIVATE", {});
                        env ("LYNX_TEST_OPEN_MS", {});
                    }
                }
                const auto wavs = folder.findChildFiles (juce::File::findFiles, false, "*.wav").size();
                const auto said = (ok ? juce::String ("a file was written") : error) + ", after " + juce::String (took, 0) + " ms; " + how + ", the message thread's longest turn "
                                  + juce::String (longestTurn, 0) + " ms; the plugin: "
                                  + juce::StringArray::fromLines (heard.loadFileAsString().trim()).joinIntoString (" / ").substring (0, 1500);
                if (works || ready)
                    check (name + "the export waits for it and is complete", ok && took > (ready ? 2500.0 : 11000.0) && file.getSize() > 8000000 && wavs == 1,
                           said + "; " + juce::String (file.getSize()) + " bytes, " + juce::String (wavs) + " file(s)");
                else
                {
                    check (name + (never ? "it stops and says which plugin" : "Cancel works at once"),
                           ! ok && (never ? error.contains (pluginName) && took < 12000.0 : took < 1500.0), said);
                    check (name + "the older file of that name stays, and nothing else", file.loadFileAsString() == "an older file" && wavs == 1,
                           juce::String (file.getSize()) + " bytes, " + juce::String (wavs) + " file(s)");
                }
                if (cancels || newRate)
                {
                    check (name + "nothing holds the window up meanwhile, a timed backup neither", backedUp && longestTurn < 250.0, juce::String (longestTurn, 0) + " ms");
                    if (! isSynth)
                        check (name + "that backup has the plugin's last settings", std::abs (inBackup - 0.9) < 1.0e-3 && ! tooSoon, juce::String (inBackup, 3));
                    auto again = false;
                    const auto from = juce::Time::getMillisecondCounterHiRes();
                    while (! again && juce::Time::getMillisecondCounterHiRes() - from < 30000.0)
                    {
                        pump();
                        again = takeBackupAfterSetUp();
                        juce::Thread::sleep (10);
                    }
                    check (name + "the backup is due again when the plugin is ready, once", again && ! takeBackupAfterSetUp(),
                           "after " + juce::String (juce::Time::getMillisecondCounterHiRes() - from, 0) + " ms");
                }
                if (newRate)
                {
                    const auto sounds = soundsAfter (15000.0);
                    juce::MemoryBlock b;
                    auto* p = pluginOf (e, 0);
                    if (p != nullptr)
                        p->getStateInformation (b);
                    const auto has = valueIn (b.toBase64Encoding().toStdString());
                    const auto at96 = p != nullptr ? p->getSampleRate() : 0.0;
                    check (name + "the plugin is made again for that rate, with its settings, and plays", sounds >= 0.0 && std::abs (at96 - 96000.0) < 1.0 && std::abs (has - 0.9) < 1.0e-3,
                           juce::String (at96, 0) + " Hz, " + juce::String (has, 3) + ", sounds after " + juce::String (sounds, 0) + " ms");
                }
                if (never && ! works && isSynth) // (given up on: the Reload of the message)
                {
                    env ("LYNX_TEST_SYNTH_ACTIVATE_MS", {});
                    env ("LYNX_TEST_OPEN_MS", {});
                    const auto again = e.reloadHostedPlugins (e.downHostedPlugins());
                    check (name + "Reload brings it back, and it plays", again == 1 && loaded (e) && soundsAfter (15000.0) >= 0.0, juce::String (again) + " back");
                }
                if (isSynth) // (its pitch says at which rate it runs: the note is 261.63 Hz)
                {
                    (void) soundsAfter (30000.0);
                    std::vector<float> all, l (512), r (512);
                    float* outs[] = { l.data(), r.data() };
                    juce::AudioIODeviceCallbackContext context;
                    for (int i = 0; i < 140; ++i)
                    {
                        e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                        pump();
                        if (i >= 40)
                            all.insert (all.end(), l.begin(), l.end());
                        juce::Thread::sleep (2);
                    }
                    auto crossings = 0;
                    std::size_t first = 0, last = 0;
                    for (std::size_t i = 1; i < all.size(); ++i)
                        if (all[i - 1] < 0.0f && all[i] >= 0.0f)
                        {
                            if (crossings++ == 0)
                                first = i;
                            last = i;
                        }
                    const auto hz = crossings > 1 ? (crossings - 1) * 48000.0 / (double) (last - first) : 0.0;
                    check (name + "afterwards it plays in tune", std::abs (hz / 261.6256 - 1.0) < 0.005, juce::String (hz, 2) + " Hz (261.63 is right, 284.76 is 44.1 kHz's)");
                }
                if (! isSynth && ! newRate && (cancels || ready)) // (one that works for 12 s each time is past this test's 8 s once no window shows)
                {
                    const auto last = [&heard] { return heard.loadFileAsString().fromLastOccurrenceOf ("activate ", false, false).getDoubleValue(); };
                    const auto live = [&] { return pluginOf (e, 0) != nullptr && pluginSetUp (*pluginOf (e, 0)) == PluginSetUp::ready; };
                    const auto from = juce::Time::getMillisecondCounterHiRes();
                    while (! live() && juce::Time::getMillisecondCounterHiRes() - from < 60000.0)
                    {
                        pump();
                        juce::Thread::sleep (10);
                    }
                    check (name + "the plugin is back at the device's rate", live() && std::abs (last() - 48000.0) < 1.0, juce::String (last(), 0) + " Hz");
                }
                if (never && seen)
                    check (name + "the progress window names it while the export waits, and not after", named && AudioEngine::renderWaitsFor().isEmpty());
                if (never && ! works && ! isSynth && ! newRate)
                {
                    // the export gave up on the plugin and its process ended: only the export is lost
                    env ("LYNX_TEST_SLOW_ACTIVATE", {});
                    env ("LYNX_TEST_OPEN_MS", {});
                    const auto down = e.downHostedPlugins();
                    e.capturePluginStates(); // (what a save does)
                    const auto saved = valueIn (e.getSong().channels[0].plugin.state);
                    check (name + "a save keeps the plugin's last settings", down.size() == 1 && std::abs (saved - 0.9) < 1.0e-3,
                           juce::String (saved, 3) + ", " + juce::String ((int) down.size()) + " down");
                    const auto again = e.reloadHostedPlugins (down); // (the Reload of the message)
                    const auto sounds = loaded (e) ? soundsAfter (15000.0) : -1.0;
                    juce::MemoryBlock b;
                    if (auto* p = pluginOf (e, 0))
                        p->getStateInformation (b);
                    const auto has = valueIn (b.toBase64Encoding().toStdString());
                    check (name + "Reload brings it back with them, and it plays", again == 1 && sounds >= 0.0 && std::abs (has - 0.9) < 1.0e-3,
                           juce::String (again) + " back, " + juce::String (has, 3) + ", sounds after " + juce::String (sounds, 0) + " ms");
                }
                if (never && ! works && ! isSynth && ! newRate) // (Reload made it anew)
                    check (name + "it was opened again at the device's rate", std::abs (heard.loadFileAsString().fromLastOccurrenceOf ("activate ", false, false).getDoubleValue() - 48000.0) < 1.0);
                if (cancels && ! newRate)
                {
                    const auto sounds = soundsAfter (30000.0);
                    check (name + "the plugin plays live again by itself", sounds >= 0.0 && ! pluginOf (e, 0)->isNonRealtime(), "after " + juce::String (sounds, 0) + " ms");
                }
            }
            type = clap;
            for (const auto* variable : { "LYNX_TEST_SLOW_ACTIVATE", "LYNX_TEST_SYNTH_ACTIVATE_MS", "LYNX_TEST_SLOW_ACTIVATE_BUSY", "LYNX_TEST_SLOW_LOG" })
                env (variable, {});
            env ("LYNX_TEST_OPEN_MS", {});
            finishSandboxTeardowns (30000);
            setPluginSandboxMode (before);
           #else
            juce::ignoreUnused (folder);
           #endif
        }

        // ---- K (round 192a): the parameter values LYNX shows after a state was loaded in a separate process ---------------
        void valuesAfterLoad()
        {
            using namespace lynx;
            juce::String error;
            const auto open = [&] {
                auto p = createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 0, 0.5), error);
                if (p != nullptr)
                {
                    p->setRateAndBufferSizeDetails (48000.0, 512);
                    p->prepareToPlay (48000.0, 512);
                }
                check ("K hosted", p != nullptr && ! p->getParameters().isEmpty(), error);
                return p != nullptr && ! p->getParameters().isEmpty() ? std::move (p) : nullptr;
            };
            // (LYNX Test Slow takes the time of the state it is given: "load" is how long this very load takes)
            const auto load = [] (juce::AudioPluginInstance& p, double value, int ms) {
                juce::MemoryBlock b;
                b.fromBase64Encoding (juce::String (stateOf (ms, 0, 0, value)));
                p.setStateInformation (b.getData(), (int) b.getSize());
            };
            const auto block = [] (juce::AudioPluginInstance& p) {
                juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 512);
                juce::MidiBuffer midi;
                p.setNonRealtime (true); // (it waits for the block's answer)
                p.processBlock (buffer, midi);
                p.setNonRealtime (false);
            };
            const auto same = [] (double a, double b) { return std::abs (a - b) < 1.0e-3; };
            if (auto p = open())
            {
                load (*p, 0.8, 0);
                const auto shown = p->getParameters()[0]->getValue();
                check ("K LYNX shows the loaded value", same (shown, 0.8), juce::String (shown, 3));

                p->getParameters()[0]->setValue (0.2f); // (it goes to the plugin with the next block)
                load (*p, 0.6, 0);
                block (*p);
                juce::MemoryBlock state;
                p->getStateInformation (state);
                const auto has = valueIn (state.toBase64Encoding().toStdString());
                check ("K a change made before a state was loaded does not overwrite it", same (has, 0.6) && same (p->getParameters()[0]->getValue(), 0.6),
                       "the plugin has " + juce::String (has, 3) + ", LYNX shows " + juce::String (p->getParameters()[0]->getValue(), 3));
            }
            if (auto p = open())
            {
                load (*p, 0.8, 12000); // (LYNX waits 10 s for it)
                juce::Thread::sleep (3500);
                const auto shown = p->getParameters()[0]->getValue();
                check ("K also when the load took longer than LYNX waits", same (shown, 0.8), juce::String (shown, 3));
            }
            if (auto p = open())
            {
                load (*p, 0.8, 12000);
                p->getParameters()[0]->setValue (0.3f); // (the user, while the plugin still loads)
                juce::Thread::sleep (3500);
                block (*p);
                const auto shown = p->getParameters()[0]->getValue();
                check ("K a change made while it loads stays [guards, no proof of the fix]", same (shown, 0.3), juce::String (shown, 3));
            }
            finishSandboxTeardowns (15000);
        }

        // ---- Q (round 192a): the connection to a plugin's process -----------------------------------------------------------
        // JUCE called it lost after 10 s without a ping or a message, whatever the reason: a busy PC, LYNX or the plugin's process
        // stopped for a while. The plugin was dead then, although nothing was wrong with it.

        void connection()
        {
            using namespace lynx;
            setPluginSandboxAlerts (true); // (only for the record of the lost ones, pluginSandboxDeaths: no main window, no box)
            const juce::ScopeGuard quiet { [] { setPluginSandboxAlerts (false); } };
           #if JUCE_LINUX || JUCE_WINDOWS
            const auto pump = [] {
                for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
            };
            struct Played
            {
                double longestGap = 0.0; // (between two turns of this loop: longer than the pause = LYNX itself was stopped)
                double silentFrom = -1.0, soundsAgain = -1.0, deadAfter = -1.0;
                int blocks = 0, silent = 0;
            };
            // one plugin played for `ms` (with `ask` false: nothing is asked of it)
            const auto play = [&pump] (juce::AudioPluginInstance& p, int ms, bool ask = true, const std::function<bool()>& until = {}) {
                juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 512);
                Played r;
                const auto start = juce::Time::getMillisecondCounterHiRes();
                auto last = start;
                for (auto now = start; now - start < ms && ! (until && until()); now = juce::Time::getMillisecondCounterHiRes())
                {
                    r.longestGap = juce::jmax (r.longestGap, now - last);
                    last = now;
                    pump();
                    if (ask)
                    {
                        juce::MidiBuffer midi;
                        if (r.blocks % 5 == 0)
                            midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                        buffer.clear();
                        p.processBlock (buffer, midi);
                        ++r.blocks;
                        if (buffer.getMagnitude (0, 512) > 0.01f)
                            r.soundsAgain = r.silentFrom >= 0.0 && r.soundsAgain < 0.0 ? now - start : r.soundsAgain;
                        else if (r.blocks > 5)
                        {
                            ++r.silent;
                            r.silentFrom = r.silentFrom < 0.0 ? now - start : r.silentFrom;
                        }
                    }
                    if (r.deadAfter < 0.0 && isSandboxedPluginDead (p))
                        r.deadAfter = now - start;
                    juce::Thread::sleep (10);
                }
                return r;
            };
            const auto say = [] (const Played& r) {
                return juce::String (r.blocks) + " blocks, " + juce::String (r.silent) + " silent, from " + juce::String (r.silentFrom, 0) + " ms, sound again at " + juce::String (r.soundsAgain, 0)
                       + " ms, given up on at " + juce::String (r.deadAfter, 0) + " ms (-1: never), longest stop " + juce::String (r.longestGap, 0) + " ms";
            };
            const auto open = [this] {
                juce::String error;
                auto p = createSandboxedPlugin (*type, 48000.0, 512, stateOf (0, 0, 0, 0.5), error);
                check ("Q hosted", p != nullptr, error);
                return p;
            };
            const auto wellAgain = [&] (juce::AudioPluginInstance& p, int pid) { return ! isSandboxedPluginDead (p) && sandboxedPluginProcessId (p) == pid && processRuns (pid) && play (p, 1000).silent <= 2; };

            if (auto p = open())
            {
                const auto pid = sandboxedPluginProcessId (*p);
                juce::ChildProcess helper;
                const auto started = BusyHost192a::stopLater (helper, ownProcessIdForTest(), 15000, plugin);
                const auto r = play (*p, 60000, true, [&, from = juce::Time::getMillisecondCounterHiRes()] () mutable { // (until 2 s after it went on)
                    static double went = 0.0;
                    const auto now = juce::Time::getMillisecondCounterHiRes();
                    if (now - from > 10000.0)
                        went = now;
                    from = now;
                    return went > 0.0 && now - went > 2000.0;
                });
                check ("Q LYNX was stopped for 15 s (else the next one says nothing)", started && r.longestGap > 12000.0, say (r));
                check ("Q LYNX stopped for 15 s while a plugin plays: the plugin plays on", r.deadAfter < 0.0 && wellAgain (*p, pid), say (r));
                helper.waitForProcessToFinish (20000);
            }
            for (const auto ms : { 5000, 15000 })
                if (auto p = open())
                {
                    const auto pid = sandboxedPluginProcessId (*p);
                    const auto name = "Q a plugin's process stopped for " + juce::String (ms / 1000) + " s, ";
                    juce::ChildProcess helper;
                    if (ms == 5000) // (it plays: silent meanwhile, and nothing is lost)
                    {
                        const auto started = BusyHost192a::stopLater (helper, pid, ms, plugin);
                        const auto r = play (*p, 30000, true, [&helper] { return ! helper.isRunning(); });
                        const auto well = wellAgain (*p, pid);
                        check (name + "playing: it comes back by itself", started && r.silent > 50 && r.longestGap < 1000.0 && r.deadAfter < 0.0 && well, say (r));
                    }
                    else
                    {
                        const auto started = BusyHost192a::stopLater (helper, pid, ms, plugin);
                        const auto r = play (*p, 40000, false, [&helper] { return ! helper.isRunning(); });
                        check (name + "nothing asked of it: it plays on afterwards", started && r.deadAfter < 0.0 && wellAgain (*p, pid), say (r));
                    }
                }
            if (auto p = open())
            {
                // (its blocks never come back: that is noticed, by the block and not by the ping)
                const auto pid = sandboxedPluginProcessId (*p);
                (void) play (*p, 500);
                juce::ChildProcess helper;
                const auto started = BusyHost192a::stopLater (helper, pid, 25000, plugin);
                const auto r = play (*p, 20000);
                const auto all = pluginSandboxDeaths();
                check ("Q a plugin whose block never comes is given up on after 10 s", started && r.silentFrom >= 0.0 && r.deadAfter - r.silentFrom > 9000.0 && r.deadAfter - r.silentFrom < 12000.0 && r.longestGap < 1000.0, say (r));
                check ("Q ... and is said to have stopped responding", ! all.empty() && ! all.back().crashed && ! all.back().cutOff && ! isSandboxedPluginCutOff (*p));
                helper.waitForProcessToFinish (30000);
                p = nullptr;
                const auto gone = goneAfter (pid, 45000);
                check ("Q ... and its process ends once it runs again", gone >= 0.0, juce::String (gone, 0) + " ms");
            }
            finishSandboxTeardowns (30000);

            cutOff (pump);
           #endif
        }

        // The connection breaks although both processes run: the plugin comes back by itself, once, with its settings; an export
        // it happens in stops and says which plugin, and the older file stays.
        void cutOff (const std::function<void()>& pump)
        {
            using namespace lynx;
            const auto before = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::perPlugin);
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx192aq", {});
            folder.createDirectory();
            const juce::ScopeGuard back { [&] {
                finishSandboxTeardowns (30000);
                setPluginSandboxMode (before);
                folder.deleteRecursively();
            } };
            Device device (512);
            AudioEngine e (true, -1, false, true);
            e.getPluginHost().addPluginFile (plugin);
            e.deviceCallback().audioDeviceAboutToStart (&device);
            e.setSong (song ({ stateOf (0, 0, 0, 0.5) }));
            const juce::ScopeGuard stopped { [&e] { e.stop(); e.deviceCallback().audioDeviceStopped(); } };
            const auto sounds = [&] {
                std::vector<float> l (512), r (512);
                float* outs[] = { l.data(), r.data() };
                juce::AudioIODeviceCallbackContext context;
                e.getTransport().positionTicks.store (0.0);
                e.play();
                auto heard = false;
                for (const auto start = juce::Time::getMillisecondCounterHiRes(); ! heard && juce::Time::getMillisecondCounterHiRes() - start < 5000.0; juce::Thread::sleep (10))
                {
                    e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                    pump();
                    e.dispatchPendingMessages();
                    heard = *std::max_element (l.begin(), l.end()) > 0.01f;
                }
                e.stop();
                return heard;
            };
            check ("Q cut off: hosted", pluginOf (e, 0) != nullptr && sounds());
            if (pluginOf (e, 0) == nullptr)
                return;
            pluginOf (e, 0)->getParameters()[0]->setValueNotifyingHost (0.8f);
            (void) sounds();
            e.capturePluginStates(); // (what a save or a backup does)
            auto waits = false;
            const auto pid = sandboxedPluginProcessId (*pluginOf (e, 0));

            exportopts::Options o;
            const auto file = folder.getChildFile ("song.wav");
            file.replaceWithText ("an older file");
            {
                auto hold = LiveExportHold::open (e);
                ExportJob job (e.getSong(), o, file);
                juce::String error;
                std::atomic<bool> done { false }, cut { false };
                auto ok = true;
                std::thread render ([&] {
                    ok = job.run ([&] (double p) {
                        if (p > 0.0 && ! cut.exchange (true)) // (the song is being rendered)
                            cutOffSandboxedPluginForTest (*pluginOf (e, 0));
                        return true;
                    }, error);
                    done = true;
                });
                while (! done.load())
                {
                    pump();
                    juce::Thread::sleep (2);
                }
                render.join();
                check ("Q an export whose plugin is cut off stops and says which plugin", cut && ! ok && error.contains (type->name), ok ? juce::String ("a file was written") : error);
                check ("Q ... and the older file of that name stays, and nothing else", file.loadFileAsString() == "an older file" && folder.getNumberOfChildFiles (juce::File::findFiles) == 1);
                (void) e.cutOffHostedPlugins (waits);
                check ("Q ... the plugin comes back once the export has ended", waits);
            }
            pump();
            const auto all = pluginSandboxDeaths();
            auto which = e.cutOffHostedPlugins (waits);
            check ("Q a cut-off plugin is no crashed one", ! all.empty() && all.back().cutOff && which.size() == 1 && ! waits, juce::String ((int) which.size()) + " to bring back");
            const auto again = e.reloadHostedPlugins (which);
            e.noteBroughtBack (which);
            (void) loaded (e);
            juce::MemoryBlock b;
            if (auto* p = pluginOf (e, 0))
                p->getStateInformation (b);
            const auto value = valueIn (b.toBase64Encoding().toStdString());
            check ("Q it comes back in a new process with its last settings, and plays",
                   again == 1 && pluginOf (e, 0) != nullptr && sandboxedPluginProcessId (*pluginOf (e, 0)) != pid && std::abs (value - 0.8) < 1.0e-3 && sounds(), juce::String (value, 3));
            const auto gone = goneAfter (pid, 45000);
            check ("Q the process it was cut off from ends", gone >= 0.0, juce::String (gone, 0) + " ms");
            if (auto* p = pluginOf (e, 0))
            {
                cutOffSandboxedPluginForTest (*p);
                pump();
                which = e.cutOffHostedPlugins (waits);
                check ("Q the second time the user decides (Reload)", which.empty() && ! waits && e.downHostedPlugins().size() == 1);
                check ("Q Reload brings it back, and it plays", e.reloadHostedPlugins (e.downHostedPlugins()) == 1 && loaded (e) && sounds());
            }
            // a plugin an earlier version took for a crashed one: the Plugin manager forgets it, by its menu
            {
                const auto was = crashProneSeparate();
                setCrashProneSeparate (true);
                setPluginSandboxMode (SandboxMode::inProcess); // (with every plugin separate there is nothing to forget)
                const juce::String other ("LYNX Test Other");
                const auto listed = pluginsRememberedAsCrashed();
                rememberPluginCrash (type->name);
                rememberPluginCrash (other);
                check ("Q a remembered crash: the plugin runs separately", pluginSeparateByDefault (type->name) && pluginsRememberedAsCrashed().contains (type->name));
                const auto item = tr ("Forget that {0} crashed (from its next load it runs inside LYNX SHARE)", { type->name });
                const auto forget = [&] { // (the item's place in the menu is not what is asked)
                    const auto panel = makePluginManagerPanel (e, true);
                    const auto menu = pluginManagerRowMenuForCheck (*panel, false, type->name);
                    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                        if (it.getItem().text == item)
                        {
                            it.getItem().action();
                            return true;
                        }
                    return false;
                };
                check ("Q ... the Plugin manager's menu forgets it, once", forget() && ! forget());
                check ("Q ... only that one is forgotten", ! pluginSeparateByDefault (type->name) && pluginSeparateByDefault (other));
                forgetPluginCrash (other);
                check ("Q ... and the list is as before", pluginsRememberedAsCrashed() == listed);
                setCrashProneSeparate (was);
            }
        }

        // ---- E: the tempo display -------------------------------------------------------------------------------------
        void tempoShown()
        {
           #if ! defined(LYNX_191P_BASE)
            using namespace lynx;
            Device device (512);
            AudioEngine e (true, -1, false, true);
            auto s = song ({});
            addTempo (s, 130.0, 180.0, 2 * ppq);
            e.setSong (s);
            e.dispatchPendingMessages();
            auto& cb = e.deviceCallback();
            cb.audioDeviceAboutToStart (&device);
            std::vector<float> l (512), r (512);
            float* outs[] = { l.data(), r.data() };
            juce::AudioIODeviceCallbackContext context;
            const auto run = [&] (int blocks) {
                for (int k = 0; k < blocks; ++k)
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
            };
            const auto same = [] (double a, double b) { return std::abs (a - b) < 0.0011; };
            run (4);
            auto edited = true;
            const auto shown = [&] { edited = edited && e.shownTempo() == e.getSong().bpm; return e.displayedTempo(); };
            check ("E before Play the display shows the project's tempo", same (shown(), 120.0), juce::String (shown(), 3));
            e.seek (0.0);
            e.play();
            run (20);
            check ("E it follows the tempo clip: 130 at the start", same (shown(), 130.0), juce::String (shown(), 3));
            run (110);
            check ("E and 180 after the jump", same (shown(), 180.0), juce::String (shown(), 3));
            auto steady = true;
            for (int k = 0; k < 40; ++k)
            {
                e.editSong ([k] (Song& x) { x.mixer[1].volume = 0.6f + 0.1f * (float) (k & 1); }, false);
                steady = steady && same (shown(), 180.0);
                run (1);
                steady = steady && same (shown(), 180.0);
            }
            check ("E a fader moved meanwhile does not make it flicker", steady);
            e.stop();
            run (4);
            check ("E stopped, it keeps the last tempo that played (FL)", same (shown(), 180.0), juce::String (shown(), 3));
            e.editSong ([] (Song& x) { x.bpm = 121.0; });
            check ("E an edit changes the project's tempo and is shown", same (shown(), 121.0), juce::String (shown(), 3));
            check ("E what an edit starts from is the project's tempo throughout", edited);
            e.play();
            run (4);
            e.stop();
            e.setSong (song ({}));
            check ("E another project shows its own", same (shown(), 120.0), juce::String (shown(), 3));
            e.play();
            run (40);
            check ("E without a tempo clip nothing else is shown", same (shown(), 120.0), juce::String (shown(), 3));
            e.stop();
            cb.audioDeviceStopped();
           #endif
        }

        // The left button is down for whoever asks, also in real time. Without the second part a timer that asks the X server
        // (no real button is down there) put "no button" into currentModifiers, and the engine, which publishes a drag's
        // levels at the release, published them in the middle of the drag: the whole window was painted anew and a check
        // saw nothing stand still (round 192b)
        struct HeldButton
        {
            struct Peer : juce::ComponentPeer
            {
                using juce::ComponentPeer::getNativeRealtimeModifiers; // (protected there)
            };
            HeldButton() { hold(); }
            ~HeldButton() { Peer::getNativeRealtimeModifiers = before; }
            // (again before each message: a window opened meanwhile puts the platform's own question back)
            void hold() const
            {
                juce::ModifierKeys::currentModifiers = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                Peer::getNativeRealtimeModifiers = [] { return juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier); };
            }
            const std::function<juce::ModifierKeys()> before = Peer::getNativeRealtimeModifiers;
        };

        // ---- F: a knob turns while it is dragged ---------------------------------------------------------------------
        // A window whose content is kept as a picture, as the system keeps a window: only what a component asked to repaint is
        // painted anew. (The kept picture is `kept`'s, a child: painting a component itself never uses its own picture. Round 192b:
        // and a component of its own around the content: a Playlist has a picture cache of its own, setBufferedToImage does
        // nothing then, everything was painted anew at each look and no check could see what stood still)
        struct Screen final : juce::Component
        {
            Screen (juce::Component& contentToShow, juce::Rectangle<int> size) : content (contentToShow)
            {
                setSize (size.getWidth(), size.getHeight());
                kept.setBounds (getLocalBounds());
                content.setBounds (kept.getLocalBounds());
                kept.addAndMakeVisible (content);
                addAndMakeVisible (kept);
                kept.setBufferedToImage (true);
                setTopLeftPosition (40, 40);
                addToDesktop (juce::ComponentPeer::windowIsTemporary); // (what is not on the screen may skip its repaints)
                setVisible (true);
                shown();
            }
            ~Screen() override
            {
                removeFromDesktop();
                kept.removeChildComponent (&content);
            }
            juce::Image shown()
            {
                juce::Image image (juce::Image::RGB, getWidth(), getHeight(), true, juce::SoftwareImageType());
                juce::Graphics g (image);
                paintEntireComponent (g, false);
                return image;
            }
            // the picture with everything painted anew
            juce::Image whole()
            {
                kept.repaint();
                return shown();
            }
            // pixels of `area` (of `of`, inside `clip`) that differ between the two pictures
            int different (const juce::Image& a, const juce::Image& b, const juce::Component& of, juce::Rectangle<int> area, const juce::Component* clip = nullptr) const
            {
                area = getLocalArea (&of, area).getIntersection (clip != nullptr ? getLocalArea (clip, clip->getLocalBounds()) : getLocalBounds());
                int n = 0;
                for (int y = area.getY(); y < area.getBottom(); ++y)
                    for (int x = area.getX(); x < area.getRight(); ++x)
                    {
                        const auto p = a.getPixelAt (x, y), q = b.getPixelAt (x, y); // (an edge of the repainted part may be a shade off)
                        n += std::abs (p.getRed() - q.getRed()) + std::abs (p.getGreen() - q.getGreen()) + std::abs (p.getBlue() - q.getBlue()) > 12 ? 1 : 0;
                    }
                return n;
            }
            juce::Component& content;
            juce::Component kept;
        };

        void knobsTurn()
        {
            using namespace lynx;
            const auto modsWere = juce::ModifierKeys::currentModifiers;
            const juce::ScopedValueSetter<bool> showing (ui::showingForShots(), true);
            // (rollup 0.1.36: the rack stays where it was scrolled. With Follow on it pages to the playing step, on a busy machine only
            // after the knob's place was worked out here: the check then looked beside the knob, "0 pixels to change")
            struct RackStays
            {
                using View = EditorGlobals::FollowView;
                const bool was = EditorGlobals::get().isFollowingView (View::channelRack);
                RackStays() { EditorGlobals::get().setFollowingView (View::channelRack, false, false); }
                ~RackStays() { EditorGlobals::get().setFollowingView (View::channelRack, was, false); }
            } stays;
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
            const auto event = [&] (juce::Component& c, juce::Point<int> p, juce::Point<int> down, bool dragged) {
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent (source, p.toFloat(), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down.toFloat(), now, 1, dragged);
            };
            constexpr int block = 512;
            Device device (block);
            AudioEngine e (true, -1, false, true);
            auto s = song ({});
            s.patterns[0].notes.clear();
            s.patterns[0].lengthTicks = 16 * ppq; // (four bars: wider than the rack here, as the user's 38 bars)
            for (int i = 0; i < 2; ++i)
                s.channels.push_back (s.channels[0]);
            while (s.mixer.size() < 20)
                s.mixer.emplace_back();
            {
                Automation a; // the third channel's volume
                a.name = "Volume";
                a.target = { AutomationTargetKind::channelVolume, 2, 0, 0 };
                AutomationPoint p0, p1;
                p0.value = 0.2f;
                p0.mode = (std::uint8_t) flcurve::hold;
                p1 = p0;
                p1.tick = 3 * ppq;
                p1.value = 0.9f;
                a.points = { p0, p1 };
                s.automations.push_back (a);
                Clip c;
                c.kind = ClipKind::automation;
                c.automation = 0;
                c.length = 64 * ppq;
                c.track = 2;
                s.playlist.push_back (c);
            }
            e.setSong (s);
            auto& cb = e.deviceCallback();
            cb.audioDeviceAboutToStart (&device);
            std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
            float* outs[] = { l.data(), r.data() };
            juce::AudioIODeviceCallbackContext context;
            const auto run = [&] (int blocks) {
                for (int k = 0; k < blocks; ++k)
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, context);
            };
            // `held`: the mouse button stays down meanwhile (LYNX asks the real mouse now and then, which is idle here; a level
            // drag taken for ended publishes the song, and everything is painted anew: the fault would not show)
            auto behind = false; // the last round stopped with messages still waiting
            auto delivered = 0;
            const auto pump = [&] (int ms, bool held = false) {
                const auto hold = [&] {
                    if (held)
                        juce::ModifierKeys::currentModifiers = left;
                };
                for (const auto start = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - start < (juce::uint32) ms;)
                {
                    hold();
                    e.dispatchPendingMessages();
                    behind = true;
                   #if JUCE_LINUX || JUCE_WINDOWS
                    for (int i = 0; i < 64; ++i)
                    {
                        hold();
                        if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
                        {
                            behind = false;
                            break;
                        }
                        ++delivered;
                    }
                   #elif JUCE_MAC // (without it the rack never hears of the drag's changes: the self-test runs no message loop)
                    const macpump::Marker end; // (round 192b: up to what is queued now, every waiting source: platform/MacMessagePump.h)
                    for (int i = 0; i < 64; ++i)
                    {
                        hold();
                        macpump::turn();
                        if (end.delivered())
                        {
                            behind = false;
                            break;
                        }
                        ++delivered;
                    }
                   #endif
                    juce::Thread::sleep (5);
                }
            };
            run (4);
            const auto levels = [&] { // (each drag starts from the same values, away from the ends)
                e.editSong ([] (Song& x) {
                    for (auto& c : x.channels)
                    {
                        c.volume = 0.7f;
                        c.pan = 0.3f;
                    }
                    for (auto& m : x.mixer)
                        m.volume = 0.7f;
                    x.automations[0].rangeMin = 0.0f;
                    x.automations[0].rangeMax = 1.0f;
                }, false);
                pump (40);
            };
            ChannelRackComponent rack (e);
            rack.setVisible (true);
            juce::Viewport rackView;
            rackView.setViewedComponent (&rack, false);
            Screen rackScreen (rackView, { 0, 0, 420, 260 });
            MixerComponent mixer (e);
            Screen mixerScreen (mixer, { 0, 0, 700, 560 });
            auto& strips = mixer.getStripsForSnapshot();
            pump (100);
            // Round 191o: the whole self-test runs without a message loop, so on macOS hundreds of messages of earlier checks
            // wait here, and the first drag's change came 338 ms after it, behind them (1-4 ms in a process of its own)
            // (every picture below, the one before a drag too, is taken after this)
            {
                const auto start = juce::Time::getMillisecondCounter();
                while (behind && juce::Time::getMillisecondCounter() - start < 10000)
                    pump (20);
                log << (behind ? "note F NOT all waiting messages were delivered: stopped after " : "note F the waiting messages were delivered in ")
                    << juce::String (juce::Time::getMillisecondCounter() - start) << " ms, " << delivered << " messages since the check began\n";
            }
            // the picture once the drag's change is painted, however late (up to 1 s, then as it is: the check fails). Nothing
            // here asks for a repaint: what is waited for is the control's own
            const auto painted = [&] (Screen& screen, const juce::Image& before, juce::Component& c, juce::Rectangle<int> area, const juce::Component* clip, juce::String& took) {
                const auto start = juce::Time::getMillisecondCounter();
                for (;;)
                {
                    pump (60, true);
                    auto now = screen.shown();
                    const auto ms = juce::Time::getMillisecondCounter() - start;
                    const auto changed = screen.different (before, now, c, area, clip) > 0;
                    if (changed || ms >= 1000)
                    {
                        took = changed ? ", painted within " + juce::String (ms) + " ms" : ", nothing painted in " + juce::String (ms) + " ms";
                        return now;
                    }
                }
            };
            for (const auto playing : { false, true })
                for (const auto scrolled : { false, true })
                {
                    if (playing)
                        e.play();
                    run (playing ? 20 : 1);
                    rackView.setViewPosition (scrolled ? 150 : 0, 0);
                    pump (60);
                    const juce::String when = juce::String (scrolled ? "in a rack scrolled sideways" : "in a rack not scrolled") + (playing ? ", playing" : ", stopped");
                    const auto turn = [&] (const juce::String& what, Screen& screen, juce::Component& c, juce::Point<int> at, juce::Rectangle<int> area) {
                        levels();
                        screen.shown();
                        juce::ModifierKeys::currentModifiers = left;
                        c.mouseDown (event (c, at, at, false));
                        pump (60, true);
                        const auto before = screen.shown();
                        for (int i = 1; i <= 6; ++i)
                            c.mouseDrag (event (c, at.translated (0, i * 8), at, true));
                        juce::String took;
                        const auto during = painted (screen, before, c, area, nullptr, took), right = screen.whole();
                        const auto moved = screen.different (before, right, c, area), stale = screen.different (during, right, c, area);
                        c.mouseUp (event (c, at.translated (0, 48), at, true));
                        if (const auto folder = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_SHOTS", {}); folder.isNotEmpty())
                            for (const auto& [picture, name] : { std::pair (&before, "before"), std::pair (&during, "during"), std::pair (&right, "right") })
                                if (juce::FileOutputStream out (juce::File (folder).getChildFile (juce::File::createLegalFileName (what + " " + when + "-" + name + ".png"))); out.openedOk())
                                    juce::PNGImageFormat().writeImageToStream (*picture, out);
                        juce::ModifierKeys::currentModifiers = modsWere;
                        pump (40);
                        check ("F " + what + " turns while it is dragged, " + when, moved > 10 && stale == 0,
                               juce::String (moved) + " pixels to change, " + juce::String (stale) + " of them not painted yet" + took);
                    };
                    const juce::Point<int> column (rackView.getViewPositionX(), 0);
                    turn ("a channel's volume knob", rackScreen, rack, rack.volumeKnobForTests (1) + column, rack.knobsForTests (1, false));
                    turn ("a channel's pan knob", rackScreen, rack, rack.panKnobForTests (1) + column, rack.knobsForTests (1, false));
                    const auto range = rack.knobsForTests (0, true);
                    turn ("an automation clip's MAX knob", rackScreen, rack, { range.getX() + range.getWidth() * 3 / 4, range.getCentreY() }, range);
                }
            // the Mixer's strips, which repaint one control the same way (scrolled too)
            for (const auto scrolled : { false, true })
            {
                mixer.scrollForCheck ({ scrolled ? 200 : 0, 0 });
                pump (60);
                auto* view = strips.findParentComponentOfClass<juce::Viewport>();
                const auto track = scrolled ? 8 : 2;
                struct Control { const char* name; juce::Rectangle<int> area; };
                for (const auto& control : { Control { "a Mixer fader", strips.faderAreaForSnapshot (track) }, Control { "a Mixer pan knob", strips.panAreaForSnapshot (track) } })
                {
                    levels();
                    const auto at = control.name[8] == 'f' ? strips.faderCapForSnapshot (track).getCentre() : control.area.getCentre();
                    mixerScreen.shown();
                    juce::ModifierKeys::currentModifiers = left;
                    strips.mouseDown (event (strips, at, at, false));
                    pump (60, true);
                    const auto was = mixerScreen.shown();
                    for (int i = 1; i <= 6; ++i)
                        strips.mouseDrag (event (strips, at.translated (0, i * 8), at, true));
                    juce::String took;
                    const auto now = painted (mixerScreen, was, strips, control.area, view, took), whole = mixerScreen.whole();
                    strips.mouseUp (event (strips, at.translated (0, 48), at, true));
                    juce::ModifierKeys::currentModifiers = modsWere;
                    pump (40);
                    const auto moved = mixerScreen.different (was, whole, strips, control.area, view), stale = mixerScreen.different (now, whole, strips, control.area, view);
                    check (juce::String ("F ") + control.name + " moves while it is dragged" + (scrolled ? ", scrolled" : ""), moved > 10 && stale == 0,
                           juce::String (moved) + " pixels to change, " + juce::String (stale) + " of them not painted yet" + took);
                }
            }
            cb.audioDeviceStopped();
        }

        // LYNX_TEST_LIVE_RENDER=<project>|<out.f32>|<block>|<seconds>|<0/1 render-ahead>: the song played through this
        // engine's device callback, as heard (what two builds play live is compared so)
        void renderLive (const juce::StringArray& p)
        {
            using namespace lynx;
            juce::String error;
            const auto song = ProjectFile::load (juce::File (p[0]), error);
            const auto block = p[2].getIntValue();
            check ("live render: the project opens", song.has_value() && block > 0, error);
            if (! song || block <= 0)
                return;
            const auto ahead = p[4].getIntValue() != 0;
            const auto wasAhead = renderAheadOption().load();
            renderAheadOption().store (ahead);
            {
                Device device (block);
                AudioEngine e (true, -1, false, true);
                e.setRenderAheadAlways (ahead);
                e.setSong (*song);
                e.dispatchPendingMessages();
                e.getTransport().metronome.store (false);
                auto& cb = e.deviceCallback();
                cb.audioDeviceAboutToStart (&device);
                const auto blocks = (int) (p[3].getDoubleValue() * 48000.0) / block;
                juce::AudioBuffer<float> out (2, blocks * block), scratch (2, block);
                juce::AudioIODeviceCallbackContext context;
                for (int k = 0; k < 4; ++k)
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, scratch.getArrayOfWritePointers(), 2, block, context);
                e.seek (0.0);
                e.play();
                for (int k = 0; k < blocks; ++k)
                {
                    float* at[] = { out.getWritePointer (0, k * block), out.getWritePointer (1, k * block) };
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, at, 2, block, context);
                    if (ahead)
                        juce::Thread::sleep (1);
                }
                log << "end tick " << juce::String (e.getTransport().positionTicks.load(), 6) << "\n";
                e.stop();
                cb.audioDeviceStopped();
                const juce::File file (p[1]);
                file.deleteFile();
                if (auto stream = file.createOutputStream()) // (raw 32-bit floats, one channel after the other)
                    for (int c = 0; c < 2; ++c)
                        stream->write (out.getReadPointer (c), sizeof (float) * (std::size_t) out.getNumSamples());
            }
            renderAheadOption().store (wasAhead);
        }

        void run (const juce::StringArray& cases)
        {
            using namespace lynx;
            if (const auto live = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_LIVE_RENDER", {}); live.isNotEmpty())
            {
                renderLive (juce::StringArray::fromTokens (live, "|", {}));
                return;
            }
            const auto wanted = [&cases] (const char* c) { return cases.isEmpty() || cases.contains (c); };
            if (plugin == juce::File())
            {
                tempo (false, { 512 });
                tempoShown();
                knobsTurn();
                stateOfNothing();
                return;
            }
            if (cases.size() == 1 && cases[0] == "F")
            {
                knobsTurn();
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
            if (wanted ("D"))
                slowBlock();
            if (cases.contains ("Dexport")) // (part of D)
                lateExport();
            if (wanted ("C"))
                slowLoad();
            if (wanted ("G"))
                failingSave();
            if (cases.contains ("Hchild"))
            {
                hostUntilKilled();
                return;
            }
            if (wanted ("H"))
                stuckHost();
            if (wanted ("I"))
                sideBySide();
            if (wanted ("J"))
                setUpAgain();
            if (wanted ("K"))
                valuesAfterLoad();
            if (wanted ("L"))
                cancelInLine();
            if (wanted ("M"))
                otherVersion();
            if (wanted ("N"))
                openedOver();
            if (cases.contains ("Nmemory"))
                memoryWhileOpening();
            if (wanted ("P"))
                frozenHost();
            if (wanted ("Q"))
                connection();
            if (wanted ("Bnative"))
                tempo (false, { 64, 256, 512, 2048 });
            if (cases.contains ("B512"))
                tempo (true, { 512 });
            if (wanted ("B"))
                tempo (true, { 64, 256, 512, 2048 });
        }
    };
    juce::String slowHost191pCheck (juce::String& log, const juce::File& plugin = {}, const juce::StringArray& cases = {})
    {
        SlowHost191p r { log, plugin };
        r.run (cases);
        return r.result;
    }
