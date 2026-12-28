    // --windowgate190xq <report.tsv> [shots folder] (round 190xq; MASTER-0.1.35 §0 "a per-release regression gate for every
    // window", NOTES-SWEEP A1): every window LYNX opens by itself, opened twice and measured, at the interface scale of the
    // run (LYNX_UI_SCALE=150 for 150 %):
    //   - every built-in effect window and instrument window, as the Mixer and the Channel rack open them (the set of
    //     --windowopentime, round 190rd);
    //   - every "..." item of every menu but Help (FL's sign for "opens a window"; Help holds the web links), with JUCE's
    //     built-in file chooser as the menu check does (src/MenuWindows190skCheck.inc), each window cancelled again.
    // One row per window: its size, the first and the second open (wall ms; message-thread instructions on Linux, from the
    // call to its first frame painted), the instructions of that first frame's paint alone, and a hash of the window's
    // pixels once the window settled (its opening animation over: the message loop runs 250-400 ms first). With a shots
    // folder each window is also saved as
    // <name>@<scale %>.png. scripts/window-gate.sh runs a build and its baseline at 100 % and 150 % and compares them
    // (scripts/window_gate.py). No network (offline), no audio device. Included in the app class of Main.cpp.
    bool runWindowGate190xq (const juce::String& reportPath, const juce::String& shotsPath)
    {
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::File (reportPath).replaceWithText ("# skipped on this platform (the menu part pumps the message loop by hand)\n");
        juce::ignoreUnused (shotsPath);
        return true;
#else
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        offline::set (true); // (nothing a window starts goes to the network)
        const auto scale = juce::Desktop::getInstance().getGlobalScaleFactor();
        const auto percent = juce::roundToInt (scale * 100.0f);
        const juce::File shots (shotsPath);
        if (shotsPath.isNotEmpty())
            shots.createDirectory();
        const platform::ThreadInstructions instructions;
        juce::String tsv;
        tsv << "# LYNX " << getApplicationVersion() << ", interface scale " << percent << " %, " << juce::SystemStats::getCpuModel() << "\n"
            // (round 192c: up to there, not to the end of the checksum over its pixels: that loop, compiled one instruction a byte longer in
            // one of two builds, made every window look up to 8 % dearer. window_gate.py compares two reports only if both count so)
            << "# counted to\tthe end of the first paint\n"
            << "window\twidth\theight\tfirst_ms\tfirst_instr\tsecond_ms\tsecond_instr\tpaint_instr\thash\n";
        int rows = 0, empty = 0;

        const auto shownWindows = [] {
            std::set<juce::Component*> list;
            auto& desktop = juce::Desktop::getInstance();
            for (int k = 0; k < desktop.getNumComponents(); ++k)
                if (auto* c = desktop.getComponent (k); c != nullptr && c->isVisible())
                    list.insert (c);
            return list;
        };
        struct Frame
        {
            int width = 0, height = 0;
            long long paint = -1, painted = -1; // (its instructions, and the count when it was done)
            juce::String hash;
            juce::Image image;
        };
        // the largest window that is new since `before` (or, with no new window, the largest new panel of `inside`): its
        // first frame painted into a picture at the run's scale
        const auto paintNew = [&] (const std::set<juce::Component*>& before, juce::Component* inside, const std::set<juce::Component*>& panelsBefore) {
            juce::Component* biggest = nullptr;
            const auto consider = [&biggest] (juce::Component* c) {
                if (c != nullptr && c->isVisible() && c->getWidth() > 0 && c->getHeight() > 0 && c->getWidth() < 8000 && c->getHeight() < 8000
                    && (biggest == nullptr || c->getWidth() * c->getHeight() > biggest->getWidth() * biggest->getHeight()))
                    biggest = c;
            };
            for (auto* c : shownWindows())
                if (before.count (c) == 0)
                    consider (c);
            if (biggest == nullptr && inside != nullptr)
                for (auto* c : inside->getChildren())
                    if (panelsBefore.count (c) == 0 && c->getWidth() >= 120 && c->getHeight() >= 60)
                        consider (c);
            Frame f;
            if (biggest == nullptr)
                return f;
            f.width = biggest->getWidth();
            f.height = biggest->getHeight();
            f.image = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) f.width * scale)),
                                   juce::jmax (1, juce::roundToInt ((float) f.height * scale)), true);
            {
                juce::Graphics g (f.image);
                g.addTransform (juce::AffineTransform::scale (scale));
                const auto i0 = instructions.now();
                biggest->paintEntireComponent (g, true); // (true: without the window's fade-in alpha, the frame as it ends up)
                const auto i1 = instructions.now();
                f.paint = i0 >= 0 && i1 >= i0 ? i1 - i0 : -1;
                f.painted = i1;
            }
            const juce::Image::BitmapData data (f.image, juce::Image::BitmapData::readOnly);
            std::uint64_t h = 1469598103934665603ull; // (FNV-1a over the pixels, row by row)
            for (int y = 0; y < data.height; ++y)
                for (const auto* b = data.getLinePointer (y), * end = b + (size_t) data.width * (size_t) data.pixelStride; b < end; ++b)
                    h = (h ^ *b) * 1099511628211ull;
            f.hash = juce::String::toHexString ((juce::int64) h).paddedLeft ('0', 16).substring (0, 12);
            return f;
        };
        const auto safeName = [] (const juce::String& name) {
            return name.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ._-()>").replace (" > ", "-").replaceCharacter (' ', '_');
        };
        const auto row = [&] (const juce::String& name, const Frame& frame, const double (&ms)[2], const long long (&instr)[2], bool atBase = false) {
            if (atBase)
                tsv << "# atbase\t";
            else if (++rows; frame.width == 0)
                ++empty;
            tsv << name.replaceCharacters ("\t\n", "  ") << "\t" << frame.width << "\t" << frame.height << "\t" << juce::String (ms[0], 2) << "\t"
                << juce::String ((juce::int64) instr[0]) << "\t" << juce::String (ms[1], 2) << "\t" << juce::String ((juce::int64) instr[1]) << "\t"
                << juce::String ((juce::int64) frame.paint) << "\t" << (frame.hash.isEmpty() ? juce::String ("none") : frame.hash) << "\n";
            juce::File (reportPath).replaceWithText (tsv);
            if (shotsPath.isNotEmpty() && frame.image.isValid())
            {
                const auto file = shots.getChildFile (safeName (name) + (atBase ? "-atbase@" : "@") + juce::String (percent) + ".png");
                file.deleteFile();
                if (auto out = file.createOutputStream())
                    juce::PNGImageFormat().writeImageToStream (frame.image, *out);
            }
        };

        // the message loop for `ms` (a window's opening animation, its lists, its pictures), by hand as the menu check does
        const auto pumpFor = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (10);
            }
        };

        // 1. the built-in effect and instrument windows (as --windowopentime opens them): open + first frame, twice.
        // Round 192c: the effects twice over. `atBase`: each at the size of the one before it in the slot, as 0.1.35.1 opened them all,
        // in the same order with nothing opened before that 0.1.35.1 did not open: "# atbase" lines, whose cost can be compared with
        // it. As users have them now (each at its own size), after everything else
        const auto builtIn = [&] (bool atBase) {
            AudioEngine engine (false);
            const auto measure = [&] (const juce::String& name, const std::function<void()>& open, const std::function<void()>& close, bool effectAtBase = false) {
                Frame first;
                double ms[2] {};
                long long instr[2] { -1, -1 };
                for (int pass = 0; pass < 2; ++pass)
                {
                    const auto before = shownWindows();
                    const auto w0 = juce::Time::getMillisecondCounterHiRes();
                    const auto i0 = instructions.now();
                    open();
                    auto frame = paintNew (before, nullptr, {});
                    const auto i1 = frame.painted >= 0 ? frame.painted : instructions.now();
                    ms[pass] = juce::Time::getMillisecondCounterHiRes() - w0;
                    instr[pass] = i0 >= 0 && i1 >= i0 ? i1 - i0 : -1;
                    if (pass == 0) // (round 192c: the page's own size and the room on the screen: scripts/page_sizes.py says how large each page is drawn)
                        for (auto* c : shownWindows())
                            if (const auto* keeps = dynamic_cast<KeepsProportion*> (c); keeps != nullptr && before.count (c) == 0)
                            {
                                const auto page = keeps->proportionPage();
                                juce::BorderSize<int> border, frame;
                                if (auto* w = dynamic_cast<juce::ResizableWindow*> (c))
                                    border = w->getContentComponentBorder();
                                if (auto* peer = c->getPeer())
                                    if (const auto size = peer->getFrameSizeIfPresent())
                                        frame = *size;
                                const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (c->getBounds());
                                const auto room = display != nullptr ? frame.subtractedFrom (display->userArea) : juce::Rectangle<int>();
                                tsv << "# page\t" << name.replaceCharacters ("\t\n", "  ") << "\t" << page.width << "\t" << page.height << "\t" << border.getLeftAndRight() << "\t"
                                    << border.getTopAndBottom() + page.fixedHeight << "\t" << room.getWidth() << "\t" << room.getHeight() << "\n";
                            }
                    if (pass == 0)
                    {
                        // the picture and its hash: the window once its opening animation ended (the first frame's paint cost kept)
                        engine.dispatchPendingMessages();
                        pumpFor (400);
                        first = paintNew (before, nullptr, {});
                        first.paint = frame.paint;
                    }
                    close();
                }
                row (name, first, ms, instr, effectAtBase);
            };
            const auto songWith = [] (const EffectSlot& fx) {
                auto song = Song::makeDefault();
                song.mixer.resize (2);
                song.mixer[0].name = "Master";
                song.mixer[1].name = "Insert 1";
                song.mixer[1].effects.assign (1, fx);
                return song;
            };
            for (int k = 0; k <= (int) lastEffectKind; ++k)
            {
                const auto kind = (EffectKind) k;
                if (! NativeEffectWindows::canOpen (kind) || kind == EffectKind::patcher)
                    continue;
                engine.setSong (songWith (natives::newEffect (kind, flStudioAccess()).value_or (makeEffectSlot (kind))));
                engine.dispatchPendingMessages();
                const auto name = "effect " + juce::String::fromUTF8 (effectInfo (kind).name);
                if (atBase) // (nobody's size: the next effect takes it, as from a project of 0.1.35.1)
                    if (const auto it = windowplaces::all().find (windowplaces::slotKey (1, 0)); it != windowplaces::all().end())
                        it->second.kind = {};
                const auto beforeRow = shownWindows();
                // (Edison's is a tool window, which closeAll leaves open: closed with its button, or it is no new window when opened alone.
                // Tool windows keep one remembered place, so Edison's size alone is the one it had in the row above)
                bool stayed = false;
                const auto closeToolWindows = [&] {
                    std::vector<juce::Component::SafePointer<juce::DocumentWindow>> closed;
                    for (auto* c : shownWindows())
                        if (auto* w = dynamic_cast<juce::DocumentWindow*> (c); w != nullptr && beforeRow.count (c) == 0)
                            closed.emplace_back (w);
                    for (auto& w : closed)
                        if (w != nullptr)
                            w->closeButtonPressed();
                    for (int k = 0; k < 40 && std::any_of (closed.begin(), closed.end(), [] (const auto& w) { return w != nullptr; }); ++k)
                        pumpFor (30);
                    if (std::any_of (closed.begin(), closed.end(), [] (const auto& w) { return w != nullptr; }))
                    {
                        stayed = true;
                        std::fprintf (stderr, "window gate: %s: the window closed with its button is still there\n", name.toRawUTF8());
                    }
                };
                measure (name, [&engine] { NativeEffectWindows::open (engine, 1, 0); }, [] { NativeEffectWindows::closeAll(); }, atBase);
                if (atBase)
                    continue;
                // round 192c: the size it has alone, in a slot that never held another effect. The row above has it where the effect
                // before had its window: every one opened at 525 x 341, and the job was green
                closeToolWindows();
                const auto places = windowplaces::all();
                windowplaces::all().erase (windowplaces::slotKey (1, 0));
                const auto before = shownWindows();
                NativeEffectWindows::open (engine, 1, 0);
                juce::Component* own = nullptr;
                for (auto* c : shownWindows())
                    if (before.count (c) == 0 && (own == nullptr || c->getWidth() * c->getHeight() > own->getWidth() * own->getHeight()))
                        own = c;
                if (own != nullptr && ! stayed) // (without its line the gate fails it as "no size")
                    tsv << "# own\t" << name.replaceCharacters ("\t\n", "  ") << "\t" << own->getWidth() << "\t" << own->getHeight() << "\n";
                NativeEffectWindows::closeAll();
                closeToolWindows();
                windowplaces::all() = places;
            }
            for (int k = 0; atBase && k <= (int) InstrumentKind::soundfont; ++k)
            {
                const auto kind = (InstrumentKind) k;
                if (kind == InstrumentKind::plugin || kind == InstrumentKind::patcher)
                    continue;
                auto song = Song::makeDefault();
                ChannelDef def;
                def.instrument = kind;
                def.name = "Test";
                const auto channel = natives::makeChannel (kind, flStudioAccess());
                song.channels.push_back (channel ? *channel : def);
                const auto index = (int) song.channels.size() - 1;
                engine.setSong (std::move (song));
                engine.dispatchPendingMessages();
                measure ("instrument " + juce::String (genpresets::engineName (kind)), [&engine, index] { openChannelSettings (engine, index); },
                         [] { closeChannelSettings(); });
            }
            NativeEffectWindows::closeAll();
        };
        builtIn (true);

        // 2. every "..." item of every menu but Help, through the real menu (MainComponent's items and their own actions)
        {
            const auto setEnv = [] (const char* name, const juce::String& value) {
 #if JUCE_WINDOWS
                _putenv_s (name, value.toRawUTF8());
 #else
                if (value.isEmpty())
                    unsetenv (name);
                else
                    setenv (name, value.toRawUTF8(), 1);
 #endif
            };
            const auto oldDialog = juce::SystemStats::getEnvironmentVariable ("LYNX_FILE_DIALOG", {});
            setEnv ("LYNX_FILE_DIALOG", "builtin");
            {
                AudioEngine offline (false);
                MainComponent ui (offline, false);
                ui.setSize (1600, 900);
                ui.setVisible (true);
                const auto settle = [&offline] {
                    for (int k = 0; k < 4; ++k)
                        offline.dispatchPendingMessages();
                    for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                };
                const auto pump = [&settle] (int ms) {
                    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
                    while (juce::Time::getMillisecondCounter() < end)
                    {
                        settle();
                        juce::Thread::sleep (10);
                    }
                };
                pump (300);
                auto* modal = juce::ModalComponentManager::getInstance();
                const auto panels = [&ui] {
                    std::set<juce::Component*> s;
                    for (auto* c : ui.getChildren())
                        if (c->isVisible())
                            s.insert (c);
                    return s;
                };
                const auto baseModal = modal->getNumModalComponents();
                const auto baseWindows = shownWindows();
                const auto basePanels = panels();
                // closes whatever the item opened (as the menu check does): Cancel on every modal window, the close button
                // of new windows, new panels of the main window hidden
                const auto closeAll = [&] {
                    for (int round = 0; round < 6; ++round)
                    {
                        modal->cancelAllModalComponents();
                        pump (120);
                        for (auto* c : shownWindows())
                            if (baseWindows.count (c) == 0)
                            {
                                if (auto* w = dynamic_cast<juce::DocumentWindow*> (c))
                                    w->closeButtonPressed();
                                else
                                    c->setVisible (false);
                            }
                        for (auto* c : panels())
                            if (basePanels.count (c) == 0)
                                c->setVisible (false);
                        pump (80);
                        if (modal->getNumModalComponents() <= baseModal && shownWindows().size() <= baseWindows.size())
                            return;
                    }
                };
                struct Entry
                {
                    juce::String path;
                    std::function<void()> action;
                };
                std::vector<Entry> entries;
                const auto skip = juce::StringArray { "exit", "quit", "update", "report", "website", "discord", "donate", "sponsor", "github", "feedback" };
                const auto bare = [] (const juce::String& text) { return text.upToFirstOccurrenceOf ("\t", false, false).trim(); };
                std::function<void (const juce::PopupMenu&, const juce::String&)> add = [&] (const juce::PopupMenu& m, const juce::String& prefix) {
                    for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
                    {
                        const auto& item = it.getItem();
                        const auto text = bare (item.text);
                        if (item.subMenu != nullptr)
                        {
                            add (*item.subMenu, prefix + text + " > ");
                            continue;
                        }
                        const auto lower = text.toLowerCase();
                        if (item.isEnabled && item.action && (text.endsWith ("...") || text.endsWith (juce::String::fromUTF8 ("\xe2\x80\xa6")))
                            && std::none_of (skip.begin(), skip.end(), [&lower] (const juce::String& s) { return lower.contains (s); }))
                            entries.push_back ({ prefix + text, item.action });
                    }
                };
                const auto names = ui.getMenuNamesForSnapshot();
                for (int i = 0; i < names.size(); ++i)
                    if (names[i] != "Help" && names[i] != TRANS ("Help"))
                        add (ui.menuForCheck (i, names[i]), names[i] + " > ");
                for (const auto& e : entries)
                {
                    Frame settled;
                    double ms[2] {};
                    long long instr[2] { -1, -1 };
                    for (int pass = 0; pass < 2; ++pass)
                    {
                        offline.markSaved(); // ("New project..." and "Open..." open their own window, not "save changes?")
                        const auto before = shownWindows();
                        const auto panelsBefore = panels();
                        const auto w0 = juce::Time::getMillisecondCounterHiRes();
                        const auto i0 = instructions.now();
                        e.action();
                        auto first = paintNew (before, &ui, panelsBefore);
                        const auto i1 = first.painted >= 0 ? first.painted : instructions.now();
                        ms[pass] = juce::Time::getMillisecondCounterHiRes() - w0;
                        instr[pass] = i0 >= 0 && i1 >= i0 ? i1 - i0 : -1;
                        pump (250); // (what the window does after its first frame: lists filled, pictures decoded)
                        if (pass == 0)
                        {
                            settled = paintNew (before, &ui, panelsBefore);
                            settled.paint = first.paint;
                            // (round 192c: a call-out panel, "Metronome volume (100%)...", closes itself after 200 ms while LYNX is not the
                            // foreground program: JUCE's juce_CallOutBox.cpp. On a Windows runner the first program the job starts may not be)
                            if (settled.width == 0 && first.width > 0)
                                tsv << "# closed by itself\t" << e.path.replaceCharacters ("\t\n", "  ") << "\t" << first.width << "\t" << first.height << "\t"
                                    << (juce::Process::isForegroundProcess() ? "in front" : "not in front") << "\n";
                        }
                        closeAll();
                    }
                    row (e.path, settled, ms, instr);
                }
                closeAll();
            }
            setEnv ("LYNX_FILE_DIALOG", oldDialog);
        }

        // 3. the effects at their own size
        builtIn (false);
        tsv << "# windows " << rows << ", without a window " << empty << "\n";
        juce::File (reportPath).replaceWithText (tsv);
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return rows > 0;
#endif
    }
