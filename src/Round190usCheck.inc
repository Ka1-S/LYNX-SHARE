    // Round 190us:
    //  1. issue #388 (stabbing-emoji, with WordCraft's font list as the model): Settings › General › Interface font draws every
    //     family of its list in that family (core/FontPreview.h, theme::fontpreview). Faces load when their row is first
    //     painted and stay cached (the most recently drawn 96); opening the list loads only the rows on screen; a family that
    //     can't draw its own name (a symbol font, an icon or script-only face) shows it in the UI font; the list keeps its
    //     type-ahead and arrow keys, and opens at 100 / 150 / 200 %.
    //  2. queue item 134 (190uq's owner question 2): the Clip-launch layout plays on past the arranged song's end unless the
    //     loop region loops, as Ableton Live's Arrangement with Loop off (Live 12, checked live in round 190us), so launched
    //     clips are never cut there; Pattern and Simple keep FL's loop at the song's end. Hosted plugins see the transport
    //     that plays in every layout (HostRun: on past the end, no one-bar loop in an empty song, the song's end as the wrap
    //     while the loop switch is off). Exports are unchanged (an export's engine has no device; the live engine's render
    //     ends the song as before).
    // Included in the app class of Main.cpp; --round190ustest <report> [<shot prefix>] and --selftest "round190us".
    juce::String round190usCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto wasStyle = layoutstyle::current();
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };

        // --- 1.0 the rules: a face that can draw its own name; the cache ------------------------------------------------
        {
            // a text face: Latin letters, its own glyphs; a symbol-encoded face: 'A' is the glyph of U+F041; an icon face:
            // no letters; a Nerd Font: letters and icons in the private range, different glyphs
            const auto text = [] (char32_t c) -> std::optional<std::uint32_t> { return c < 0x3000 ? std::optional<std::uint32_t> ((std::uint32_t) c + 3) : std::nullopt; };
            const auto symbol = [] (char32_t c) -> std::optional<std::uint32_t> {
                if (c >= 0xF020 && c <= 0xF0FF)
                    return (std::uint32_t) (c - 0xF000 + 3);
                if (c >= 0x20 && c <= 0xFF)
                    return (std::uint32_t) (c + 3); // (the shaper's symbol mapping: the same glyph)
                return std::nullopt;
            };
            const auto icons = [] (char32_t c) -> std::optional<std::uint32_t> { return c >= 0xE000 ? std::optional<std::uint32_t> ((std::uint32_t) c) : std::nullopt; };
            const auto nerd = [] (char32_t c) -> std::optional<std::uint32_t> { return std::optional<std::uint32_t> ((std::uint32_t) c + 7); };
            check ("1.0 a text face draws its own name", fontpreview::showsOwnName (U"DejaVu Sans", text));
            check ("... a symbol-encoded face (Wingdings: its letters are pictures) does not", ! fontpreview::showsOwnName (U"Wingdings", symbol));
            check ("... an icon face without letters does not", ! fontpreview::showsOwnName (U"Segoe MDL2 Assets", icons));
            check ("... a text face with icons in the private range (a Nerd Font) does", fontpreview::showsOwnName (U"Hack Nerd Font", nerd));
            check ("... a name of blanks only shows nothing of its own", ! fontpreview::showsOwnName (U"  ", text));
            fontpreview::Lru<int> lru (2);
            lru.put ("a", 1);
            lru.put ("b", 2);
            const auto foundA = lru.find ("a") != nullptr; // (a is now the most recent: b goes when c comes)
            lru.put ("c", 3);
            check ("... the cache keeps the most recently drawn faces", foundA && lru.size() == 2 && lru.find ("b") == nullptr && lru.find ("a") != nullptr
                                                                                && lru.find ("c") != nullptr);
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "the window parts are skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto closeModals = [&settle] {
            juce::PopupMenu::dismissAllActiveMenus();
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            settle (40);
        };
        const auto savePng = [] (const juce::Image& image, const juce::String& path) {
            juce::File file (path);
            file.getParentDirectory().createDirectory();
            file.deleteFile();
            juce::FileOutputStream out (file);
            if (out.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, out);
        };
        ui::installTypeAhead();

        // --- 1. the Interface font list --------------------------------------------------------------------------------
        {
            const auto families = theme::installedUiFonts();
            AudioEngine engine (false);
            auto page = makeGeneralPage (engine, {}, false);
            juce::Component host;
            host.setSize (980, 720);
            page->setBounds (host.getLocalBounds());
            host.addAndMakeVisible (*page);
            host.setOpaque (true);
            host.addToDesktop (juce::ComponentPeer::windowIsTemporary);
            host.setTopLeftPosition (40, 40);
            host.setVisible (true);
            settle (100);
            juce::ComboBox* box = nullptr;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* combo = dynamic_cast<juce::ComboBox*> (child); combo != nullptr && combo->getProperties().contains (theme::fontpreview::property))
                        box = combo;
                    find (*child);
                }
            };
            find (*page);
            check ("1.1 Settings › General › Interface font draws its families in themselves (their rows from item 2; \"Default\" in the UI font)",
                   box != nullptr && (int) box->getProperties()[theme::fontpreview::property] == 2 && box->getNumItems() == families.size() + 1,
                   juce::String (families.size()) + " families");
            log << "     " << families.size() << " installed families\n";

            juce::Component* menu = nullptr;
            const auto open = [&] {
                closeModals();
                box->showPopup();
                // (no message loop until the list is used: a menu of an app that isn't in the foreground closes itself on
                // its timer, as on Windows while the check runs behind other windows)
                menu = juce::Component::getCurrentlyModalComponent();
                return menu;
            };
            if (box != nullptr && families.size() > 0)
            {
                // the open time: the list built, shown and its first frame painted; the faces cold (no cache: the first
                // open) and warm, against the list without the previews (the list before this round)
                const auto timeOpen = [&] (bool preview, bool cold) {
                    std::vector<double> ms;
                    for (int run = 0; run < 5; ++run)
                    {
                        closeModals();
                        if (preview)
                            theme::fontpreview::enable (*box, 2);
                        else
                            box->getProperties().remove (theme::fontpreview::property);
                        if (cold)
                        {
                            theme::fontpreview::clearCache();
                            juce::Typeface::clearTypefaceCache();
                        }
                        const auto start = juce::Time::getMillisecondCounterHiRes();
                        box->showPopup();
                        if (auto* m = juce::Component::getCurrentlyModalComponent())
                            (void) m->createComponentSnapshot (m->getLocalBounds(), true, 1.0f); // (its first frame)
                        ms.push_back (juce::Time::getMillisecondCounterHiRes() - start);
                        closeModals();
                    }
                    std::sort (ms.begin(), ms.end());
                    return ms[ms.size() / 2];
                };
                const auto before = timeOpen (false, true);
                const auto coldAfter = timeOpen (true, true);
                const auto warmAfter = timeOpen (true, false);
                theme::fontpreview::enable (*box, 2);
                log << "     open + first frame (median of 5): without previews " << juce::String (before, 2) << " ms, with previews cold "
                    << juce::String (coldAfter, 2) << " ms, warm " << juce::String (warmAfter, 2) << " ms\n";

                theme::fontpreview::clearCache();
                const auto shown = open();
                auto firstFrame = shown != nullptr ? shown->createComponentSnapshot (shown->getLocalBounds(), true, 1.0f) : juce::Image();
                const auto afterOpen = theme::fontpreview::stats();
                const auto rowsOnScreen = shown != nullptr ? shown->getHeight() / juce::jmax (1, theme::menus::itemHeight()) + 2 : 0;
                // (round 190vc: "never the whole list" = fewer faces than families whenever they don't all fit; it was "fewer than
                // half", which a tall screen fails with a short list: 31 of 55 families at 1920 x 1080)
                check ("1.2 opening the list loads only the faces of the rows on screen, never the whole list", shown != nullptr && afterOpen.loads > 0
                           && afterOpen.loads <= rowsOnScreen && (families.size() <= rowsOnScreen || afterOpen.loads < families.size()),
                       juce::String (afterOpen.loads) + " loaded of " + juce::String (families.size()) + " (" + juce::String (rowsOnScreen) + " rows fit), "
                           + juce::String (afterOpen.loadMs, 2) + " ms, " + juce::String (afterOpen.ownName) + " draw their own name");
                log << "     a face loads in " << juce::String (afterOpen.loads > 0 ? afterOpen.loadMs / afterOpen.loads : 0.0, 3) << " ms on average\n";
                if (shots.isNotEmpty() && firstFrame.isValid())
                    savePng (firstFrame, shots + "-font-list.png");
                if (shots.isNotEmpty() && shown != nullptr)
                    savePng (shown->createComponentSnapshot (shown->getLocalBounds(), true, 1.5f), shots + "-font-list@150.png");

                // painting the same rows again loads nothing; the rows below load as they scroll into view
                if (shown != nullptr)
                    (void) shown->createComponentSnapshot (shown->getLocalBounds(), true, 1.0f);
                const auto repainted = theme::fontpreview::stats();
                check ("... painted again, the rows on screen come from the cache", repainted.loads == afterOpen.loads, juce::String (repainted.loads));
                // a family far down the list, by its own first letters (the type-ahead scrolls there): its rows load then
                const auto uniquePrefix = [&families] (int from) -> std::pair<juce::String, juce::String> {
                    for (int i = juce::jmax (0, from); i < families.size(); ++i)
                    {
                        const auto& f = families[i];
                        const auto p = f.substring (0, 3).toLowerCase();
                        if (p.length() < 3 || ! juce::CharacterFunctions::isLetter (p[0]) || p == "def")
                            continue;
                        int same = 0;
                        for (const auto& g : families)
                            same += g.toLowerCase().startsWith (p) ? 1 : 0;
                        if (same == 1)
                            return { f, p };
                    }
                    return {};
                };
                // (round 190vc: each condition on its own line. The 0.1.33 release runner, 1024 x 720 and 90 families,
                // highlighted the typed row but never brought it on screen: the list's window was cut at the top (its
                // first rows open over the box) and JUCE measured the row against the uncut height; JUCE fix 65, "fix 190vc" in 0.1.33)
                // the menu's rows: "Default", a separator, the families (row i + 2); the rows wholly inside its window and
                // clear of its scroll zones (JUCE's 24 px at the top while rows are hidden above, at the bottom while rows
                // are hidden below: a row under a zone's arrow is not readable; the release runner's first fix left it there)
                const auto rowsInView = [] (juce::Component& m) {
                    std::pair<int, int> range { -1, -1 };
                    const auto n = m.getNumChildComponents();
                    auto area = m.getLocalBounds();
                    if (n > 0 && ! area.contains (m.getChildComponent (0)->getBounds()))
                        area.removeFromTop (24);
                    if (n > 0 && ! m.getLocalBounds().contains (m.getChildComponent (n - 1)->getBounds()))
                        area.removeFromBottom (24);
                    for (int i = 0; i < n; ++i)
                        if (area.contains (m.getChildComponent (i)->getBounds()))
                            range = { range.first < 0 ? i : range.first, i };
                    return range;
                };
                const auto rangeText = [] (std::pair<int, int> r) { return juce::String (r.first) + ".." + juce::String (r.second); };
                const auto rowsMatch = [&families] (juce::Component& m) { return m.getNumChildComponents() == families.size() + 2; };
                if (const auto [far, farPrefix] = uniquePrefix (rowsOnScreen + 4); shown != nullptr && far.isNotEmpty())
                {
                    const auto farRow = families.indexOf (far) + 2;
                    const auto before = rowsInView (*shown);
                    const auto windowBefore = shown->getScreenBounds();
                    ui::typeAheadState() = {};
                    for (int k = 0; k < farPrefix.length(); ++k)
                        shown->keyPressed (juce::KeyPress (0, {}, farPrefix[k]));
                    const auto stillShown = juce::Component::getCurrentlyModalComponent() == shown;
                    if (stillShown)
                        (void) shown->createComponentSnapshot (shown->getLocalBounds(), true, 1.0f);
                    const auto after = stillShown ? rowsInView (*shown) : std::pair<int, int> { -1, -1 };
                    const auto scrolledLoads = theme::fontpreview::stats().loads;
                    log << "     typed \"" << farPrefix << "\": " << far << " is row " << farRow << " of " << shown->getNumChildComponents()
                        << "; the list's window " << windowBefore.toString() << " -> " << (stillShown ? shown->getScreenBounds().toString() : juce::String ("closed"))
                        << "; rows in view " << rangeText (before) << " -> " << rangeText (after) << "; faces loaded " << repainted.loads << " -> "
                        << scrolledLoads << "\n";
                    check ("... typing a family far down the list (" + farPrefix + " -> " + far + ") keeps the list open", stillShown);
                    check ("... the family was below the rows in view before, and its row is in view after (it scrolls there)",
                           stillShown && rowsMatch (*shown) && farRow > before.second && farRow >= after.first && farRow <= after.second,
                           "row " + juce::String (farRow) + ": " + rangeText (before) + " -> " + rangeText (after));
                    check ("... and the rows it brings in load then", stillShown && scrolledLoads > repainted.loads,
                           juce::String (repainted.loads) + " -> " + juce::String (scrolledLoads));
                    if (shots.isNotEmpty() && stillShown)
                        savePng (shown->createComponentSnapshot (shown->getLocalBounds(), true, 1.0f), shots + "-font-list-scrolled.png");
                }
                else
                    log << "     (scroll part skipped: the list fits on the screen)\n";
                closeModals();


                // the type-ahead: a family's first letters jump to it, Return picks it (a prefix only one family has)
                const auto [target, prefix] = uniquePrefix (0);
                if (target.isNotEmpty())
                {
                    const auto selectedBefore = box->getSelectedId();
                    ui::typeAheadState() = {}; // (a new word: not the letters typed into the list before, within the second)
                    if (auto* m = open())
                    {
                        for (int k = 0; k < prefix.length(); ++k)
                            m->keyPressed (juce::KeyPress (0, {}, prefix[k]));
                        m->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
                    }
                    settle (80);
                    check ("1.3 typing a family's first letters in the open list jumps to it, Return picks it (" + prefix + " -> " + target + ")",
                           box->getText() == target && juce::Component::getCurrentlyModalComponent() == nullptr, box->getText());
                    box->setSelectedId (selectedBefore, juce::dontSendNotification);
                }
                else
                    log << "     (1.3 skipped: no family has a prefix of its own)\n";

                // a family that can't draw its own name shows it in the UI font
                juce::String symbolFamily;
                for (const auto* name : { "Wingdings", "Webdings", "Symbol", "Marlett", "Segoe MDL2 Assets", "Noto Color Emoji" })
                    if (families.contains (name))
                    {
                        symbolFamily = name;
                        break;
                    }
                const auto menuFont = juce::Font (juce::FontOptions (14.0f));
                if (symbolFamily.isNotEmpty())
                    check ("1.4 a symbol or icon font (" + symbolFamily + ") shows its name in the UI font", ! theme::fontpreview::fontFor (symbolFamily, menuFont).has_value());
                else
                    log << "     (1.4: no symbol font installed here; the rule is 1.0's)\n";
                const auto plainFamily = families.contains ("DejaVu Sans") ? juce::String ("DejaVu Sans") : families.contains ("Segoe UI") ? juce::String ("Segoe UI") : families[0];
                const auto plain = theme::fontpreview::fontFor (plainFamily, menuFont);
                check ("... a text font (" + plainFamily + ") is drawn in itself, at the menu's height", plain.has_value() && plain->getTypefaceName() == plainFamily
                                                                                                         && std::abs (plain->getHeight() - menuFont.getHeight()) < 0.01f,
                       plain.has_value() ? plain->getTypefaceName() : juce::String ("none"));
                check ("... a family that isn't installed shows its name in the UI font", ! theme::fontpreview::fontFor ("No Such Family 190us", menuFont).has_value());

                // 100 / 150 / 200 %: the list opens on the screen, takes the arrow keys and closes
                for (const auto scale : { 1.0f, 1.5f, 2.0f })
                {
                    juce::Desktop::getInstance().setGlobalScaleFactor (scale);
                    settle (60);
                    auto* m = open();
                    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
                    const auto bounds = m != nullptr ? m->getScreenBounds() : juce::Rectangle<int>(); // (m is gone once the list closes)
                    const auto inside = m != nullptr && display != nullptr && display->userArea.contains (bounds);
                    if (m != nullptr)
                    {
                        m->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
                        m->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
                        if (shots.isNotEmpty())
                            savePng (m->createComponentSnapshot (m->getLocalBounds(), true, scale), shots + "-font-list-ui" + juce::String (juce::roundToInt (scale * 100)) + ".png");
                    }
                    const auto stillOpen = juce::Component::getCurrentlyModalComponent() == m;
                    closeModals();
                    check ("1.5 at " + juce::String (juce::roundToInt (scale * 100)) + " % the list opens on the screen and takes the arrow keys",
                           m != nullptr && inside && stillOpen && juce::Component::getCurrentlyModalComponent() == nullptr,
                           m != nullptr ? bounds.toString() + " in " + (display != nullptr ? display->userArea.toString() : juce::String()) : juce::String ("no menu"));
                }
                juce::Desktop::getInstance().setGlobalScaleFactor (1.0f);
                settle (60);
            }
            closeModals();
            host.removeFromDesktop();
            theme::fontpreview::clearCache();
        }

        // --- 2. the song's end: Clip-launch plays on (Live), Pattern / Simple loop (FL); the plugins' transport --------
        {
            check ("2.0 playsOnPastEnd: Clip-launch, Song mode, loop off", [] {
                auto s = Song::makeDefault();
                s.mode = PlayMode::song;
                const auto onClip = songwrap::playsOnPastEnd (s, true), onPattern = songwrap::playsOnPastEnd (s, false);
                s.loopStart = 0;
                s.loopEnd = s.barTicks();
                const auto looped = songwrap::playsOnPastEnd (s, true);
                s.loopOff = true;
                const auto loopOff = songwrap::playsOnPastEnd (s, true);
                s.performanceMode = true;
                const auto perf = songwrap::playsOnPastEnd (s, true);
                s.performanceMode = false;
                s.mode = PlayMode::pattern;
                const auto patternMode = songwrap::playsOnPastEnd (s, true);
                return onClip && ! onPattern && ! looped && loopOff && ! perf && ! patternMode;
            }());

            struct StandIn final : juce::AudioIODevice
            {
                StandIn() : juce::AudioIODevice ("round190us", "test") {}
                juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
                juce::StringArray getInputChannelNames() override { return {}; }
                juce::Array<double> getAvailableSampleRates() override { return { 44100.0 }; }
                juce::Array<int> getAvailableBufferSizes() override { return { 256 }; }
                int getDefaultBufferSize() override { return 256; }
                juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
                void close() override {}
                bool isOpen() override { return true; }
                void start (juce::AudioIODeviceCallback*) override {}
                void stop() override {}
                bool isPlaying() override { return true; }
                juce::String getLastError() override { return {}; }
                int getCurrentBufferSizeSamples() override { return 256; }
                double getCurrentSampleRate() override { return 44100.0; }
                int getCurrentBitDepth() override { return 32; }
                juce::BigInteger getActiveOutputChannels() const override
                {
                    juce::BigInteger bits;
                    bits.setRange (0, 2, true);
                    return bits;
                }
                juce::BigInteger getActiveInputChannels() const override { return {}; }
                int getOutputLatencyInSamples() override { return 0; }
                int getInputLatencyInSamples() override { return 0; }
            };
            auto device = std::make_unique<StandIn>();
            const auto bar = Song::makeDefault().barTicks();
            enum class Loop
            {
                none,
                on,
                off // (a loop range with the loop switch off)
            };
            // a synth (LYNX's own: full sustain); `arranged`: a one-bar pattern clip with a short note at bar 1 (the song
            // is one bar long); `launched`: a 4-bar clip in the grid holding one 4-bar note; Song mode, 120 BPM (a bar = 2 s)
            const auto makeSong = [bar] (bool launched, bool arranged, Loop loop) {
                auto s = Song::makeDefault();
                s.playlist.clear();
                for (auto& p : s.patterns)
                    p.notes.clear();
                s.bpm = 120.0;
                ChannelDef synth;
                synth.name = "Pad";
                synth.instrument = InstrumentKind::synth;
                synth.mixerTrack = 0;
                s.channels.push_back (synth);
                const auto ch = (int) s.channels.size() - 1;
                const auto note = [ch] (int key, std::int64_t start, std::int64_t length) {
                    Note n;
                    n.channel = ch;
                    n.key = key;
                    n.start = start;
                    n.length = length;
                    return n;
                };
                if (launched)
                {
                    Pattern p;
                    p.name = "held";
                    p.notes = { note (60, 0, 4 * bar) };
                    p.lengthTicks = 4 * bar;
                    s.patterns.push_back (std::move (p));
                    Clip k;
                    k.kind = ClipKind::pattern;
                    k.pattern = (int) s.patterns.size() - 1;
                    k.length = 4 * bar;
                    launcher::setClip (s, 0, 0, k);
                    s.clipGrid->globalQuant = LaunchQuant::none;
                }
                if (arranged)
                {
                    Pattern p;
                    p.name = "song";
                    p.notes = { note (67, 0, bar / 8) };
                    p.lengthTicks = bar;
                    s.patterns.push_back (std::move (p));
                    Clip k;
                    k.kind = ClipKind::pattern;
                    k.pattern = (int) s.patterns.size() - 1;
                    k.track = 5;
                    k.length = bar;
                    s.playlist.push_back (k);
                }
                if (loop != Loop::none)
                {
                    s.loopStart = 0;
                    s.loopEnd = 2 * bar; // (past the one-bar song: the region decides)
                    s.loopOff = loop == Loop::off;
                }
                s.mode = PlayMode::song;
                return std::make_pair (s, ch);
            };
            struct Run
            {
                float quietest = 0.0f, loudest = 0.0f;
                int quietBlock = -1;
                double position = 0.0, shown = 0.0, maxPosition = 0.0;
                double hostTick = -1.0, hostWrapAt = -1.0;
                bool hostLooping = false;
                double afterSwitch = -1.0; // (the position a few blocks after the layout went to Pattern)
            };
            // `seconds` of playback: the level of every block from 0.1 s on, where the transport is, what plugins are told
            const auto play = [&] (bool launched, bool arranged, Loop loop, layoutstyle::Style style, double seconds, bool switchToPattern = false) {
                layoutstyle::setCurrent (style);
                auto [s, ch] = makeSong (launched, arranged, loop);
                AudioEngine e (true, 0, false, true); // (ready to play, no device: driven by hand)
                e.setSong (s);
                e.dispatchPendingMessages();
                e.deviceCallback().audioDeviceAboutToStart (device.get());
                std::vector<float> l (256), r (256);
                juce::AudioIODeviceCallbackContext context;
                float* outs[] = { l.data(), r.data() };
                e.play();
                e.dispatchPendingMessages();
                if (launched)
                {
                    launcher::Command go;
                    go.type = launcher::Command::Type::launch;
                    go.track = 0;
                    go.scene = 0;
                    e.launcherCommand (go);
                }
                else
                    e.sendLiveNote (ch, 60, 0.8f, true);
                Run run;
                run.quietest = 1.0e9f;
                const auto blocks = (int) (seconds * 44100.0 / 256.0);
                for (int k = 0; k < blocks; ++k)
                {
                    e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context);
                    float peak = 0.0f;
                    for (std::size_t i = 0; i < 256; ++i)
                        peak = std::max (peak, std::max (std::abs (l[i]), std::abs (r[i])));
                    if (k * 256 >= (int) (0.1 * 44100.0))
                    {
                        run.loudest = std::max (run.loudest, peak);
                        if (peak < run.quietest)
                        {
                            run.quietest = peak;
                            run.quietBlock = k;
                        }
                    }
                    run.maxPosition = std::max (run.maxPosition, e.getTransport().positionTicks.load());
                    if (k % 50 == 0)
                        e.dispatchPendingMessages();
                }
                run.position = e.getTransport().positionTicks.load();
                run.shown = e.songPlayheadTicks();
                const auto& timeline = hostTimeline();
                run.hostTick = timeline.tick.load();
                run.hostWrapAt = timeline.wrapAt.load();
                run.hostLooping = timeline.looping.load();
                if (switchToPattern)
                {
                    layoutstyle::setCurrent (layoutstyle::Style::pattern);
                    e.layoutStyleChanged();
                    for (int k = 0; k < 4; ++k)
                        e.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context);
                    run.afterSwitch = e.getTransport().positionTicks.load();
                }
                if (! launched)
                    e.sendLiveNote (ch, 60, 0.0f, false);
                e.stop();
                e.dispatchPendingMessages();
                return run;
            };
            const auto beats = [] (double ticks) { return juce::String (ticks / (double) ppq, 2); };
            const auto describe = [&] (const Run& r) {
                return "quietest " + juce::String (r.quietest, 4) + " at " + juce::String (r.quietBlock * 256.0 / 44100.0, 2) + " s, loudest "
                       + juce::String (r.loudest, 4) + ", position " + beats (r.position) + " beats (max " + beats (r.maxPosition) + "), shown "
                       + beats (r.shown) + "; plugins: " + beats (r.hostTick) + " beats, wrap at " + beats (r.hostWrapAt) + ", looping "
                       + (r.hostLooping ? "yes" : "no");
            };
            const auto oneBlock = 256.0 * ppq * 2.0 / 44100.0 + 1.0; // (a block's ticks at 120 BPM)
            const auto sounds = [] (const Run& r) { return r.loudest > 0.01f && r.quietest > 0.3f * r.loudest; };

            const auto live = play (true, true, Loop::none, layoutstyle::Style::clipLaunch, 5.0);
            check ("2.1 Clip-launch, a one-bar arranged song, loop off: the transport plays on past the song's end (5 s = 2.5 bars), as Live",
                   live.position > 9.5 * ppq && live.maxPosition <= live.position + 1.0 && live.shown > 9.5 * ppq, describe (live));
            check ("... the launched 4-bar clip is never cut at the song's end (was: every bar)", sounds (live), describe (live));
            check ("... plugins are told the position runs on: no wrap, no loop", std::abs (live.hostTick - live.position) <= oneBlock && live.hostWrapAt == 0.0
                                                                                     && ! live.hostLooping,
                   describe (live));
            const auto looped = play (true, true, Loop::on, layoutstyle::Style::clipLaunch, 5.0);
            check ("2.2 Clip-launch with the loop region on: it loops (2 bars), plugins see the loop", looped.maxPosition < 2.0 * bar + oneBlock
                                                                                                         && looped.hostWrapAt == (double) (2 * bar) && looped.hostLooping,
                   describe (looped));
            const auto rangeOff = play (true, true, Loop::off, layoutstyle::Style::clipLaunch, 5.0);
            check ("2.3 Clip-launch with a loop range and the loop switch off: plays on past both", rangeOff.position > 9.5 * ppq && sounds (rangeOff)
                                                                                                    && rangeOff.hostWrapAt == 0.0 && ! rangeOff.hostLooping,
                   describe (rangeOff));
            const auto fl = play (true, true, Loop::none, layoutstyle::Style::pattern, 5.0);
            check ("2.4 Pattern layout: FL's Song mode loops at the song's end (unchanged); plugins see that wrap",
                   fl.maxPosition < (double) bar + oneBlock && fl.hostWrapAt == (double) bar && ! fl.hostLooping, describe (fl));
            const auto simple = play (false, true, Loop::none, layoutstyle::Style::simple, 3.0);
            check ("2.5 Simple layout: loops at the song's end too (FL)", simple.maxPosition < (double) bar + oneBlock && simple.hostWrapAt == (double) bar, describe (simple));
            const auto flOff = play (false, true, Loop::off, layoutstyle::Style::pattern, 5.0);
            check ("2.6 Pattern, a loop range with the switch off: the song loops at its end and plugins are told that wrap (they were told none)",
                   flOff.maxPosition < (double) bar + oneBlock && flOff.hostWrapAt == (double) bar && ! flOff.hostLooping, describe (flOff));
            const auto empty = play (false, false, Loop::none, layoutstyle::Style::pattern, 5.0);
            check ("2.7 Pattern, an empty song (190uq: no wrap): plugins see the position run on, not a one-bar loop",
                   empty.position > 9.5 * ppq && std::abs (empty.hostTick - empty.position) <= oneBlock && empty.hostWrapAt == 0.0 && sounds (empty), describe (empty));
            const auto switched = play (true, true, Loop::none, layoutstyle::Style::clipLaunch, 3.0, true);
            check ("2.8 past the end in Clip-launch, a switch to the Pattern layout goes back to the song's start (FL's loop)",
                   switched.position > (double) bar && switched.afterSwitch >= 0.0 && switched.afterSwitch < 4.0 * oneBlock + 1.0,
                   "before " + beats (switched.position) + ", after " + beats (switched.afterSwitch));

            // exports: the same samples whatever the layout (an export's engine has no device; the live engine's render
            // ends the song as every render does)
            const auto render = [&] (layoutstyle::Style style, bool liveEngine) {
                layoutstyle::setCurrent (style);
                auto [s, ch] = makeSong (false, true, Loop::none);
                juce::ignoreUnused (ch);
                AudioEngine e (liveEngine, 0, false, liveEngine);
                e.setSong (s);
                e.dispatchPendingMessages();
                juce::MemoryBlock data;
                {
                    auto* stream = new juce::MemoryOutputStream (data, false);
                    juce::WavAudioFormat wav;
                    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream, 44100.0, 2, 24, {}, 0));
                    if (writer == nullptr)
                        delete stream;
                    else
                        e.renderOffline (6.0, 44100.0, writer.get());
                }
                return data;
            };
            const auto pattern = render (layoutstyle::Style::pattern, false);
            const auto clip = render (layoutstyle::Style::clipLaunch, false);
            const auto liveClip = render (layoutstyle::Style::clipLaunch, true);
            check ("2.9 an export of the song is the same in the Clip-launch and Pattern layouts (the song's end, the tail)",
                   pattern.getSize() > 44100 && pattern == clip, juce::String ((int) pattern.getSize()) + " / " + juce::String ((int) clip.getSize()) + " bytes");
            check ("... and the same from the playing engine's render in the Clip-launch layout", liveClip == pattern,
                   juce::String ((int) liveClip.getSize()) + " bytes");
        }

        layoutstyle::setCurrent (wasStyle);
        closeModals();
        return result;
#endif
    }
