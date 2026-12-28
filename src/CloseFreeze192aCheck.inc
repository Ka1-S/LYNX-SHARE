    // Round 192a (issue #556, "Edit in ARA" 0.1.35.1 through yabridge): LYNX froze for good while it closed a plugin's window. The
    // plugin's GUI thread waited for LYNX's run loop, LYNX's message thread waited inside IPlugView::removed() for that GUI
    // thread. Included in the app class of Main.cpp; Linux only:
    //   LYNX --closefreeze192atest <report> <LYNX Test ARA.vst3> <case>      (LYNX_TEST_ARA_MODE as below; one process per case)
    // The plugin (tools/testplugin/lynx_test_ara_vst3.cpp) runs in LYNX's own process; its request goes out the moment its window is
    // hidden, right before it is deleted. That no close hangs, whichever way the window goes ("close"):
    //   button    the window's close button            slot     its mixer slot is removed
    //   project   another project is opened            quit     every window, then the engine, go
    // what the served request does itself ("close"): size-refused, asks-close, asks-remove, flood (it never stops asking)
    //   normal    nothing waits: how long a close takes, and that the plugin gets no size any more ("close")
    //   after-fault  the request crashes in the plugin's code while it is served; then another project's plugin closes with a request
    //   onsize    it answers the size it gets as its window hides ("close-onsize")
    // and a close that hangs all the same:
    //   served    the unsaved project is there after it ("close-served")
    //   saved     nothing unsaved: no copy is written ("close-served")
    //   slow      the close comes back after 6 s: LYNX goes on and the copy is gone ("close-slow")
    //   cost      what the watching costs a close, and the copy a hanging one, with a large project ("close")
    // A frozen message thread can't report: a second thread does, 12 s after its last sign of life, and ends the process.
    static bool closeFreeze192a ([[maybe_unused]] const juce::File& report, [[maybe_unused]] const juce::File& pluginFile, [[maybe_unused]] const juce::String& name)
    {
#if JUCE_LINUX
        using namespace lynx;
        const auto now = [] { return juce::Time::getMillisecondCounterHiRes(); };
        const auto hangs = name == "served" || name == "saved";
        juce::String log;
        auto good = true;
        const auto check = [&log, &good] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            good = good && ok;
        };
        const auto finish = [&] {
            report.replaceWithText (log + "closefreeze192a " + name + "=" + (good ? "OK" : "FAILED") + "\n");
            return good;
        };
        const auto pluginLog = report.getSiblingFile (report.getFileNameWithoutExtension() + "-plugin.log");
        pluginLog.deleteFile();
        ::setenv ("LYNX_TEST_ARA_LOG", pluginLog.getFullPathName().toRawUTF8(), 1);
        const auto lines = [&pluginLog] { return juce::StringArray::fromLines (pluginLog.loadFileAsString()); };
        const auto folder = autosaveFolder();
        const auto copies = [folder] { return folder.findChildFiles (juce::File::findFiles, false, "recovered *" + juce::String (ProjectFile::extension)); };
        for (const auto& old : copies())
            old.deleteFile();

        std::atomic<double> alive { now() };
        std::atomic<bool> ended { false };
        std::thread watch ([&] {
            while (! ended)
            {
                std::this_thread::sleep_for (std::chrono::milliseconds (100));
                if (ended || now() - alive.load() < 12000.0)
                    continue;
                // (the message thread is stuck: nothing else uses the log)
                check ("the close hangs only where it must", hangs);
                const auto kept = copies();
                log << "copies: " << kept.size() << (kept.isEmpty() ? juce::String() : ", " + kept[0].getFileName()) << "\n";
                if (name == "served")
                {
                    juce::String error;
                    ProjectFile::WindowLayout layout;
                    const auto song = kept.isEmpty() ? std::optional<Song>() : ProjectFile::load (kept[0], error, nullptr, &layout);
                    check ("the unsaved project is there after it", song.has_value() && std::abs (song->bpm - 137.0) < 1.0e-6, error);
                    check ("... with the plugin and its settings", song.has_value() && song->mixer.size() > 1 && song->mixer[1].effects.size() == 1
                                                                       && ! song->mixer[1].effects[0].plugin.id.empty());
                    check ("... and with where the windows were, as in every saved project", layout.text.isNotEmpty() && ! layout.places.isVoid(), juce::String (layout.text.length()) + " letters");
                }
                else if (name == "saved")
                    check ("nothing unsaved: no copy", kept.isEmpty());
                finish();
                std::_Exit (good ? 0 : 3);
            }
        });
        const juce::ScopeGuard joined { [&] {
            ended = true;
            watch.join();
        } };
        const auto pump = [&] (double ms) {
            for (const auto until = now() + ms; now() < until;)
            {
                for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (5);
                alive = now();
            }
        };

        auto engine = std::make_unique<AudioEngine> (false);
        engine->getPluginHost().addPluginFile (pluginFile);
        std::optional<juce::PluginDescription> type;
        for (const auto& t : engine->getPluginHost().getKnownPlugins().getTypes())
            if (juce::File (t.fileOrIdentifier).getFileName() == pluginFile.getFileName())
                type = t;
        if (! type)
        {
            check ("the test plugin is found", false, pluginFile.getFileName());
            return finish();
        }
        auto main = std::make_unique<MainComponent> (*engine, false);
        main->keepLayoutInSavesForSnapshot(); // (as in LYNX with its window)
        main->setSize (1200, 800);
        const auto withPlugin = [&type] {
            auto s = Song::makeDefault();
            while (s.mixer.size() < 2)
                s.mixer.emplace_back();
            for (auto& m : s.mixer)
                m.effects.clear();
            EffectSlot fx;
            fx.kind = EffectKind::plugin;
            fx.plugin.id = type->createIdentifierString().toStdString();
            fx.plugin.name = type->name.toStdString();
            s.mixer[1].effects.push_back (fx);
            return s;
        };

        // the plugin's request, handed to LYNX's run loop the moment its window is hidden
        using Ask = bool (*) (const char*, void (*) (void*), void*);
        const auto* library = ::dlopen ((pluginFile.getFullPathName() + "/Contents/x86_64-linux/" + pluginFile.getFileNameWithoutExtension() + ".so").toRawUTF8(), RTLD_NOW);
        const auto ask = library != nullptr ? reinterpret_cast<Ask> (::dlsym (const_cast<void*> (library), "lynxTestAsk")) : nullptr;
        struct WhenHidden final : juce::ComponentListener
        {
            void componentVisibilityChanged (juce::Component& c) override
            {
                if (! c.isVisible() && act != nullptr)
                    std::exchange (act, nullptr)();
            }
            std::function<void()> act;
        };
        struct Asked
        {
            std::function<void()> does;
            int calls = 0;
        } asked;
        const auto call = [] (void* ctx) {
            auto& a = *static_cast<Asked*> (ctx);
            ++a.calls;
            if (a.does != nullptr)
                a.does();
        };

        const auto plugin = [&engine]() -> juce::AudioPluginInstance* {
            auto* p = dynamic_cast<PluginEffect*> (engine->getEffect (1, 0).get());
            return p != nullptr ? &p->getInstance() : nullptr;
        };
        WhenHidden hidden;
        juce::Component::SafePointer<juce::Component> window;
        const auto open = [&]() -> bool {
            auto* p = plugin();
            if (p == nullptr)
                return false;
            PluginWindows::WrapperContext context;
            context.engine = engine.get();
            context.track = 1;
            context.slot = 0;
            context.find = [] (Song& s) -> PluginRef* { return s.mixer.size() > 1 && ! s.mixer[1].effects.empty() ? &s.mixer[1].effects[0].plugin : nullptr; };
            PluginWindows::open (engine->getEffect (1, 0), *p, p->getName(), context);
            for (int i = 0; i < 100 && p->getActiveEditor() == nullptr; ++i)
                pump (20.0);
            pump (300.0);
            auto* editor = p->getActiveEditor();
            window = editor != nullptr ? editor->getTopLevelComponent() : nullptr;
            return window != nullptr && lines().contains ("attached");
        };
        engine->setSong (withPlugin());
        engine->dispatchPendingMessages();
        if (! open())
        {
            check ("the plugin's window is open", false, plugin() == nullptr ? "no plugin" : "no window");
            return finish();
        }
        if (name == "cost")
        {
            // 400 channels, 200 of them with 256 KB of plugin settings, and 200 000 notes
            auto s = engine->getSong();
            for (int i = 0; i < 400; ++i)
            {
                ChannelDef c;
                c.name = "Channel " + std::to_string (i);
                if (i % 2 == 0)
                    c.plugin.state = std::string (256 * 1024, (char) ('a' + i % 26));
                s.channels.push_back (c);
            }
            s.patterns.resize (100);
            for (auto& p : s.patterns)
                for (int i = 0; i < 2000; ++i)
                {
                    Note n;
                    n.channel = i % 400;
                    n.start = i * 24;
                    p.notes.push_back (n);
                }
            engine->editSong ([&s] (Song& song) { song = s; });
            std::vector<double> costs;
            for (int i = 0; i < 2000; ++i)
            {
                const auto from = now();
                {
                    const closerescue::Closing watched ("LYNX Test ARA");
                }
                costs.push_back (now() - from);
            }
            std::sort (costs.begin(), costs.end());
            const auto from = now();
            const auto copy = std::make_shared<const Song> (engine->getSong());
            log << "watching a close, with its snapshot: middle " << juce::String (costs[1000], 3) << " ms, longest " << juce::String (costs.back(), 3)
                << " ms; the copy a hanging one makes (or a return waits for): " << juce::String (now() - from, 2) << " ms (" << (int) copy->channels.size() << " channels)\n";
            check ("a close waits less than 5 ms for it", costs[1980] < 5.0, juce::String (costs[1980], 3) + " ms in 99 of 100");
        }
        engine->editSong ([] (Song& s) { s.bpm = 137.0; });
        if (name != "served" && name != "slow" && name != "cost")
            engine->markSaved();
        pump (200.0);
        const auto sizesBefore = [&lines] {
            int n = 0;
            for (const auto& l : lines())
                n += l.startsWith ("size ") ? 1 : 0;
            return n;
        };
        if (name == "after-fault")
        {
            const auto separate = crashProneSeparate();
            setCrashProneSeparate (false); // (else the next one runs in a process of its own)
            const juce::ScopeGuard back { [separate] { setCrashProneSeparate (separate); } };
            const auto caught = [] { return juce::StringArray::fromTokens (PluginHost::settingsFolder().getChildFile ("plugin-crashes.log").loadFileAsString(), "\n", {}); };
            const auto crashes = caught().size();
            window->addComponentListener (&hidden);
            auto asks = false;
            hidden.act = [&] { asks = ask != nullptr && ask ("fault", nullptr, nullptr); };
            if (auto* p = plugin())
                PluginWindows::close (*p);
            pump (300.0);
            check ("the request crashed in the plugin's code while its window closed, and LYNX went on", asks && caught().size() > crashes && caught().joinIntoString (" ").contains ("editor close:"),
                   caught().joinIntoString (" | "));
            engine->setSong (Song::makeDefault());
            pump (500.0);
            engine->setSong (withPlugin());
            engine->dispatchPendingMessages();
            check ("the same plugin opens in another project", open());
            if (window == nullptr)
                return finish();
            engine->markSaved();
        }
        const auto sizes = sizesBefore();
        auto sent = false;
        window->addComponentListener (&hidden);
        if (name == "button" || name == "slot" || name == "project" || name == "quit" || name == "size-refused" || name == "after-fault")
            hidden.act = [&] { sent = ask != nullptr && ask ("size", nullptr, nullptr); };
        else if (name == "asks-close" || name == "asks-remove")
        {
            asked.does = [&] {
                if (auto* p = plugin())
                    PluginWindows::close (*p);
                if (name == "asks-remove")
                    engine->editSong ([] (Song& s) { s.mixer[1].effects.clear(); });
            };
            hidden.act = [&] { sent = ask != nullptr && ask ("call", call, &asked); };
        }
        else if (name == "flood")
            hidden.act = [&] { sent = ask != nullptr && ask ("never quiet", nullptr, nullptr); };
        else
            sent = true; // (nothing waits, or the plugin does it by itself)

        alive = now();
        const auto start = now();
        if (name == "button")
        {
            if (auto* w = dynamic_cast<juce::DocumentWindow*> (window.getComponent()))
                w->closeButtonPressed();
            pump (300.0);
        }
        else if (name == "slot")
        {
            engine->editSong ([] (Song& s) { s.mixer[1].effects.clear(); });
            for (int i = 0; i < 100 && window != nullptr; ++i)
                pump (50.0);
        }
        else if (name == "project")
        {
            engine->setSong (Song::makeDefault());
            for (int i = 0; i < 100 && window != nullptr; ++i)
                pump (50.0);
        }
        else if (name == "quit")
            PluginWindows::closeAll();
        else if (auto* p = plugin())
            PluginWindows::close (*p);
        const auto took = now() - start;
        alive = now();
        check ("the plugin's request waited for LYNX as its window went", sent);
        check ("the window is gone and the plugin closed it", window == nullptr && lines().contains ("removed: done"), juce::String (took, 1) + " ms");
        if (name == "size-refused")
            check ("a size asked for by a window that is going is refused", lines().contains ("asked for a size: refused"));
        if (name == "asks-close" || name == "asks-remove")
            check ("what it asked for ran, once", asked.calls == 1, juce::String (asked.calls));
        if (name == "asks-remove")
            check ("... its slot is empty", engine->getSong().mixer[1].effects.empty());
        if (name == "flood")
            check ("a plugin that never stops asking holds the close for a moment only", took < 400.0, juce::String (took, 1) + " ms");
        if (name == "normal")
        {
            check ("no size is sent to a view that goes", sizesBefore() == sizes, juce::String (sizesBefore() - sizes));
            std::vector<double> times;
            for (int i = 0; i < 20; ++i)
            {
                if (! open())
                    break;
                const auto from = now();
                PluginWindows::close (*plugin());
                times.push_back (now() - from);
            }
            std::sort (times.begin(), times.end());
            check ("closed 20 times", times.size() == 20);
            if (! times.empty())
                log << "a close: middle " << juce::String (times[times.size() / 2], 2) << " ms, longest " << juce::String (times.back(), 2) << " ms\n";
        }
        if (name == "slow")
        {
            check ("the close took its time", took > 5000.0, juce::String (took, 0) + " ms");
            for (int i = 0; i < 60 && ! copies().isEmpty(); ++i)
                pump (50.0);
            check ("LYNX goes on: no copy is left", copies().isEmpty());
            engine->editSong ([] (Song& s) { s.bpm = 99.0; });
            check ("... and the project can be edited", std::abs (engine->getSong().bpm - 99.0) < 1.0e-6);
        }
        check ("a close that ends writes no copy", copies().isEmpty());
        pump (100.0);
        main.reset();
        engine.reset();
        check ("the engine went too", true);
        return finish();
#else
        report.replaceWithText ("closefreeze192a=Linux only\n");
        return true;
#endif
    }
