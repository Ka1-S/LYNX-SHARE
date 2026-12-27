    // Round 192a: healthy plugins in processes of their own on a busy PC. Included in the app class of Main.cpp;
    // --busyhost192atest <report> <LYNX Test Slow.clap> [<cases, comma separated>]:
    //   (none)       25 s with every core busy in the ways a user has it, and LYNX stopped for 15 s: no plugin may be lost
    //   deadline     by name only, a report: how many blocks each way of waiting drops (core/LiveDeadline.h)
    //   burn         this process keeps every core busy at normal priority: "another program"
    //   stop,<pid>,<ms>   it stops that process for a while (Windows)
    // The engine is LYNX's own on a stand-in device. Its callback runs as a driver's thread does, raised by the engine itself; no
    // JUCE real-time thread on Windows, which would give the whole process the real-time class and lift every thread of this
    // process above everything in the plugins'. LYNX_192A_BASE: built with 0.1.35.1, which has no deadline.
    struct BusyHost192a
    {
        using Device = SlowHost191p::Device;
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

        enum class Load { none, otherProgram, ownThreads, overload, windowBusy, stopped };
        struct Live
        {
            int callbacks = 0, late = 0, plugins = 0, lost = 0, tracks = 0;
            double longest = 0.0, firstLost = -1.0, longestStop = 0.0; // (ms; the first one lost: after the load began)
            std::uint64_t answered = 0, dropped = 0;
            bool loaded = true;
        };
        struct Body final : juce::Thread
        {
            Body (const juce::String& name, std::function<void()> f) : juce::Thread (name), body (std::move (f)) {}
            void run() override { body(); }
            std::function<void()> body;
        };
        struct Burn
        {
            explicit Burn (bool on)
            {
                for (int i = 0; on && i < juce::SystemStats::getNumCpus(); ++i)
                {
                    threads.push_back (std::make_unique<Body> ("load", [this] {
                        volatile double x = 1.0;
                        while (! rest.load (std::memory_order_relaxed))
                            x = x * 1.0000001 + 1.0e-9;
                    }));
                    threads.back()->startThread (juce::Thread::Priority::normal);
                }
            }
            ~Burn()
            {
                rest = true;
                for (auto& t : threads)
                    t->stopThread (5000);
            }
            std::atomic<bool> rest { false };
            std::vector<std::unique_ptr<Body>> threads;
        };

        static int ownPid()
        {
           #if JUCE_WINDOWS
            juce::DynamicLibrary kernel ("kernel32.dll");
            const auto f = (unsigned long (__stdcall*)()) kernel.getFunction ("GetCurrentProcessId");
            return f != nullptr ? (int) f() : 0;
           #else
            return (int) getpid();
           #endif
        }
        static void stopFor (int pid, int ms)
        {
           #if JUCE_WINDOWS
            juce::DynamicLibrary kernel ("kernel32.dll"), nt ("ntdll.dll");
            const auto open = (void* (__stdcall*) (unsigned long, int, unsigned long)) kernel.getFunction ("OpenProcess");
            const auto close = (int (__stdcall*) (void*)) kernel.getFunction ("CloseHandle");
            const auto suspend = (long (__stdcall*) (void*)) nt.getFunction ("NtSuspendProcess");
            const auto resume = (long (__stdcall*) (void*)) nt.getFunction ("NtResumeProcess");
            if (open == nullptr || close == nullptr || suspend == nullptr || resume == nullptr || pid <= 0 || pid == ownPid())
                return;
            if (auto* h = open (0x0800 /* PROCESS_SUSPEND_RESUME */, 0, (unsigned long) pid); h != nullptr)
            {
                suspend (h);
                juce::Thread::sleep (ms);
                resume (h);
                close (h);
            }
           #else
            juce::ignoreUnused (pid, ms);
           #endif
        }
        // another process of this program (`file`: where it writes its report, once it is at work)
        static bool startHelper (juce::ChildProcess& helper, const juce::String& what, const juce::File& file, const juce::File& plugin)
        {
            return helper.start (juce::StringArray { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName(), "--busyhost192atest", file.getFullPathName(),
                                                     plugin.getFullPathName(), what }, 0);
        }
        // `pid` is stopped for `ms`, about a second from now
        static bool stopLater (juce::ChildProcess& helper, int pid, int ms, const juce::File& plugin)
        {
           #if JUCE_WINDOWS
            return startHelper (helper, "stop," + juce::String (pid) + "," + juce::String (ms), juce::File::createTempFile (".txt"), plugin);
           #else
            juce::ignoreUnused (plugin);
            return helper.start (juce::StringArray { "/bin/sh", "-c", "sleep 1; kill -STOP " + juce::String (pid) + "; sleep " + juce::String (ms / 1000) + "; kill -CONT " + juce::String (pid) }, 0);
           #endif
        }

        static juce::AudioPluginInstance* pluginOf (lynx::AudioEngine& e, int channel) { return SlowHost191p::pluginOf (e, channel); }

        // `extra` mixer tracks beside the plugins', each with one of LYNX's synths and ten effects that are always worked out
        lynx::Song song (int plugins, int extra)
        {
            SlowHost191p slow { log, plugin };
            slow.type = type;
            auto s = slow.song (std::vector<std::string> ((std::size_t) plugins, SlowHost191p::stateOf (0, 0, 0, 0.5)));
            for (int i = 0; i < extra; ++i)
            {
                lynx::ChannelDef c;
                c.instrument = lynx::InstrumentKind::synth;
                c.mixerTrack = (int) s.mixer.size();
                s.channels.push_back (c);
                lynx::Note n;
                n.channel = plugins + i;
                n.key = 60;
                n.length = 64 * lynx::ppq;
                s.patterns[0].notes.push_back (n);
                lynx::MixerTrack track;
                for (int k = 0; k < 10; ++k)
                {
                    auto slot = lynx::makeEffectSlot (k % 2 == 0 ? lynx::EffectKind::maximus : lynx::EffectKind::reverb);
                    slot.smartDisable = false;
                    track.effects.push_back (slot);
                }
                s.mixer.push_back (track);
            }
            return s;
        }

        Live live (int block, int plugins, bool ahead, Load load, int limit, int ms, bool highClass)
        {
            using namespace lynx;
            renderAheadOption().store (ahead);
           #if ! defined(LYNX_192A_BASE)
            sandboxLiveWaitMs().store (limit);
           #else
            juce::ignoreUnused (limit);
           #endif
           #if JUCE_WINDOWS
            // (what the app has: normal, or high once a WinMM device is open, see choosePriorityClass in AudioEngine.cpp)
            juce::Process::setPriority (highClass ? juce::Process::HighPriority : juce::Process::NormalPriority);
            const juce::ScopeGuard usualClass { [] { juce::Process::setPriority (juce::Process::NormalPriority); } };
           #else
            juce::ignoreUnused (highClass);
           #endif
            Live r;
            r.plugins = plugins;
            Device device (block);
            AudioEngine e (true, -1, false, true);
            e.getPluginHost().addPluginFile (plugin);
            e.deviceCallback().audioDeviceAboutToStart (&device);
            e.setSong (song (plugins, 0));
            std::atomic<bool> measured { false }, end { false };
            std::atomic<int> callbacks { 0 }, late { 0 };
            std::atomic<double> longest { 0.0 };
            Body callback ("live", [&] {
                std::vector<float> left ((std::size_t) block), right ((std::size_t) block);
                float* outs[] = { left.data(), right.data() };
                juce::AudioIODeviceCallbackContext context;
                const auto period = std::chrono::duration<double, std::milli> (1000.0 * block / 48000.0);
                auto due = std::chrono::steady_clock::now();
                while (! end.load())
                {
                    const auto from = std::chrono::steady_clock::now();
                    e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, context);
                    const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - from;
                    if (measured.load())
                    {
                        ++callbacks;
                        late += took > period ? 1 : 0;
                        longest = juce::jmax (longest.load(), took.count());
                    }
                    due += std::chrono::duration_cast<std::chrono::steady_clock::duration> (period);
                    if (const auto now = std::chrono::steady_clock::now(); now > due)
                        due = now; // (the device goes on, too)
                    std::this_thread::sleep_until (due);
                }
            });
           #if JUCE_WINDOWS
            callback.startThread (juce::Thread::Priority::highest);
           #else
            if (! callback.startRealtimeThread (juce::Thread::RealtimeOptions().withPriority (8).withPeriodMs (1000.0 * block / 48000.0)))
                callback.startThread (juce::Thread::Priority::highest);
           #endif
            std::set<int> gone;
            auto began = juce::Time::getMillisecondCounterHiRes(), last = began;
            const auto wait = [&] (int forMs) {
                for (const auto start = juce::Time::getMillisecondCounterHiRes(); juce::Time::getMillisecondCounterHiRes() - start < (double) forMs;)
                {
                   #if JUCE_LINUX || JUCE_WINDOWS
                    for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                   #endif
                    e.dispatchPendingMessages();
                    const auto now = juce::Time::getMillisecondCounterHiRes();
                    r.longestStop = juce::jmax (r.longestStop, now - last);
                    last = now;
                    for (int c = 0; c < plugins; ++c)
                        if (auto* p = pluginOf (e, c); (p == nullptr || isSandboxedPluginDead (*p)) && gone.insert (c).second && r.firstLost < 0.0)
                            r.firstLost = now - began;
                    juce::Thread::sleep (10);
                }
            };
            e.play();
            wait (1000);
            if (load == Load::overload) // (as many mixer tracks as this PC cannot play)
            {
                measured = true;
                for (r.tracks = 10; r.tracks <= 320; r.tracks *= 2)
                {
                    e.stop();
                    e.setSong (song (plugins, r.tracks));
                    e.seek (0.0); // (the notes are held from the song's start on)
                    e.play();
                    wait (1000);
                    callbacks = late = 0;
                    wait (1000);
                    if (late.load() > callbacks.load() * 9 / 10)
                        break;
                }
                r.loaded = r.tracks <= 320;
                measured = false;
            }
            juce::ChildProcess helper;
            const auto file = juce::File::createTempFile (".txt");
            file.deleteFile();
            if (load == Load::otherProgram)
            {
                r.loaded = startHelper (helper, "burn", file, plugin);
                for (int i = 0; i < 300 && ! file.existsAsFile(); ++i)
                    wait (100);
                r.loaded = r.loaded && file.existsAsFile();
            }
            auto own = std::make_unique<Burn> (load == Load::ownThreads);
            if (load == Load::stopped)
                r.loaded = stopLater (helper, ownPid(), 15000, plugin);
            const auto counted = [&] {
                std::pair<std::uint64_t, std::uint64_t> n;
                for (int c = 0; c < plugins; ++c)
                    if (auto* p = pluginOf (e, c))
                    {
                        const auto cost = sandboxBlockCost (*p);
                        n.first += cost.blocks;
                       #if ! defined(LYNX_192A_BASE)
                        n.second += cost.dropped;
                       #endif
                    }
                return n;
            };
            began = last = juce::Time::getMillisecondCounterHiRes();
            callbacks = late = 0;
            longest = r.longestStop = 0.0;
            const auto from = counted();
            measured = true;
            if (load == Load::windowBusy)
                juce::Thread::sleep (15000);
            wait (ms);
            measured = false;
            const auto to = counted();
            if (load == Load::stopped)
                r.loaded = r.loaded && r.longestStop > 12000.0;
            own = nullptr;
            if (load == Load::otherProgram)
                helper.kill();
            wait (load == Load::none ? 0 : 1500);
            end = true;
            callback.stopThread (5000);
            r.callbacks = callbacks;
            r.late = late;
            r.longest = longest;
            r.lost = (int) gone.size();
            r.answered = to.first - from.first;
            r.dropped = to.second - from.second;
            e.stop();
            e.deviceCallback().audioDeviceStopped();
            file.deleteFile();
            return r;
        }
        static juce::String say (const Live& r)
        {
            const auto played = (juce::int64) r.callbacks * r.plugins, asked = (juce::int64) (r.answered + r.dropped);
            return "plugin blocks dropped " + juce::String ((juce::int64) r.dropped) + " of " + juce::String (played) + ", not asked " + juce::String (played - asked) + ", callbacks late "
                   + juce::String (r.late) + " of " + juce::String (r.callbacks) + ", longest " + juce::String (r.longest, 1) + " ms, plugins lost " + juce::String (r.lost)
                   + (r.firstLost >= 0.0 ? " (the first after " + juce::String (r.firstLost / 1000.0, 1) + " s)" : juce::String()) + (r.tracks > 0 ? ", " + juce::String (r.tracks) + " full mixer tracks beside them" : juce::String())
                   + (r.longestStop > 1000.0 ? ", window's thread stopped for " + juce::String (r.longestStop / 1000.0, 1) + " s" : juce::String()) + (r.loaded ? "" : ", NOT LOADED");
        }

        void withLiveSettings (const std::function<void()>& run)
        {
            using namespace lynx;
            const auto before = pluginSandboxMode();
            setPluginSandboxMode (SandboxMode::perPlugin);
            const auto wasAhead = renderAheadOption().load();
           #if ! defined(LYNX_192A_BASE)
            const auto usual = sandboxLiveWaitMs().load();
           #endif
            log << "machine: " << juce::SystemStats::getNumCpus() << " CPUs, " << juce::SystemStats::getOperatingSystemName() << "\n";
            run();
            renderAheadOption().store (wasAhead);
           #if ! defined(LYNX_192A_BASE)
            sandboxLiveWaitMs().store (usual);
           #endif
            finishSandboxTeardowns (30000);
            setPluginSandboxMode (before);
        }
        static std::vector<bool> classes()
        {
           #if JUCE_WINDOWS
            return { false, true };
           #else
            return { false };
           #endif
        }
        static juce::String inClass (bool high)
        {
           #if JUCE_WINDOWS
            return high ? ", LYNX in the high class" : ", LYNX in the normal class";
           #else
            juce::ignoreUnused (high);
            return {};
           #endif
        }

        void nobodyIsLost()
        {
            withLiveSettings ([this] {
                const auto cell = [this] (const juce::String& name, Load load, bool high, int ms) {
                    log << "from " << juce::String (juce::Time::getMillisecondCounter()) << "\n"; // (the clock of the processes' logs, LYNX_SANDBOX_LOG)
                    const auto r = live (512, 2, true, load, 0, ms, high);
                    check (name + inClass (high) + ": no plugin is lost", r.lost == 0 && r.loaded, say (r));
                };
                cell ("nothing else runs", Load::none, false, 25000);
                for (const auto high : classes())
                {
                    cell ("another program keeps every core busy", Load::otherProgram, high, 25000);
                    cell ("LYNX's own threads keep every core busy", Load::ownThreads, high, 25000);
                    cell ("the project needs more than this PC has", Load::overload, high, 25000);
                }
                cell ("LYNX's window does not answer for 15 s", Load::windowBusy, false, 5000);
                cell ("LYNX is stopped for 15 s", Load::stopped, false, 22000);
            });
        }
        void deadline()
        {
            withLiveSettings ([this] {
                for (const auto block : { 64, 128, 512 })
                    for (const auto& [plugins, ahead] : { std::pair { 1, true }, std::pair { 8, true }, std::pair { 8, false } }) // (one: the selected channel is always live)
                        for (const auto load : { Load::none, Load::otherProgram })
                            for (const auto high : load == Load::none ? std::vector<bool> { false } : classes())
                            {
                                log << block << " samples, " << plugins << " plugin(s), " << (load == Load::none ? "idle" : "another program busy") << ", render ahead " << (ahead ? "on" : "off") << inClass (high) << "\n";
                                for (const auto limit : { 500, 0 })
                                    log << (limit > 0 ? "    at least " + juce::String (limit) + " ms: " : juce::String ("    until it is due: ")) << say (live (block, plugins, ahead, load, limit, 4000, high)) << "\n";
                            }
            });
        }

        void run (const juce::StringArray& cases, const juce::File& report)
        {
            using namespace lynx;
            if (cases[0] == "burn")
            {
                Burn all (true);
                report.replaceWithText ("busy\n");
                juce::Thread::sleep (120000); // (it is ended before; and never outlives the test for long)
                return;
            }
            if (cases[0] == "stop")
            {
                stopFor (cases[1].getIntValue(), cases[2].getIntValue());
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
            cases.contains ("deadline") ? deadline() : nobodyIsLost();
        }
    };
