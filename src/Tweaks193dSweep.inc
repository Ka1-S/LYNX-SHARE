    // Round 193d (after PR #549): which knobs of LYNX's own plugins report no last tweaked parameter (Tools > Last tweaked,
    // "Automation for last tweaked parameter", automation recording). Every plugin is made by the add path (NoFl191pCheck.inc's
    // entries), and on every page of its window each control is moved with the mouse: a press, a pull up (down when that
    // changed nothing) and the release. A move that changes the plugin has to report a parameter.
    //   --tweaksweep193d <report.tsv> [name,name...]: a line per plugin, then a line per control that changed it in silence
    // Pages are found by clicking: a click that changes no parameter but a good part of the window opens another page.
    // What a silent control changed: a parameter LYNX has (it only has to be reported), several (a preset), or none (LYNX keeps
    // the value in the plugin's state, where nothing can automate it yet).
    //   LYNX_SWEEP_MENUS=1: before a control is moved, its right-click menu goes to <report>.menus.tsv (tests/round/deadclips193d.sh)
    //   LYNX_SWEEP_FL=1: with this computer's FL Studio found (its natives' own pages), else without
    //   [name,name...] = "@list": only writes the plugins' names, a line each (the round's script runs one process per plugin)
    struct Sweep193d
    {
        struct Made
        {
            std::unique_ptr<lynx::AudioEngine> engine;
            std::unique_ptr<juce::Component> page;
        };
        static constexpr int most = 24; // pages per plugin

        static juce::Component* under (juce::Component& window, juce::Point<int> at, juce::Point<int>& local)
        {
            auto* c = window.getComponentAt (at);
            if (c != nullptr)
                local = c->getLocalPoint (&window, at);
            return c;
        }
        static void click (juce::Component& window, juce::Point<int> at)
        {
            juce::Point<int> local;
            if (auto* c = under (window, at, local))
            {
                if (auto* b = dynamic_cast<juce::Button*> (c))
                {
                    const juce::Component::SafePointer<juce::Component> safe (b);
                    if (b->isEnabled())
                        b->triggerClick();
                    Xm190Kit::settle (4);
                }
                else
                {
                    const auto e = Xm190Kit::event (*c, local, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier));
                    const juce::Component::SafePointer<juce::Component> safe (c);
                    c->mouseDown (e);
                    if (safe != nullptr)
                        c->mouseUp (e);
                }
            }
            leaveNothing();
        }
        // the windows of its own that a click opened (channel settings, modulation, tools): as ~MainComponent, before their engine goes
        static void closeWindows()
        {
            lynx::NativeEffectWindows::closeAll();
            lynx::ParametricEqWindows::closeAll();
            lynx::PluginWindows::closeAll();
            lynx::closeAutomationEditors();
            lynx::closeChannelSettings();
            lynx::closeAllToolWindows();
            Xm190Kit::settle (2); // (what they put off with callAsync)
        }
        static void leaveNothing()
        {
            juce::PopupMenu::dismissAllActiveMenus();
            Xm190Kit::settle (2);
            for (int k = 0; k < 8; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0), Xm190Kit::settle (2);
        }
        // what a control is called: the hint bar's text there, else its tooltip or name
        static juce::String nameAt (juce::Component& c, juce::Point<int> local)
        {
            juce::String name;
            for (auto* p = &c; p != nullptr && name.isEmpty(); p = p->getParentComponent())
            {
                const auto at = p->getLocalPoint (&c, local);
                if (auto* source = dynamic_cast<lynx::ui::HintSource*> (p))
                    name = source->hintAt (at).text;
                if (auto* tip = dynamic_cast<juce::TooltipClient*> (p); name.isEmpty() && tip != nullptr)
                    name = tip->getTooltip();
                if (name.isEmpty())
                    name = p->getName();
                if (name.isEmpty())
                    name = p->getTitle();
            }
            return name.replaceCharacters ("\t\n\r", "   ").substring (0, 90);
        }
        static bool looksDifferent (const juce::Image& a, const juce::Image& b)
        {
            if (a.getBounds() != b.getBounds())
                return true;
            const juce::Image::BitmapData x (a, juce::Image::BitmapData::readOnly), y (b, juce::Image::BitmapData::readOnly);
            int changed = 0, seen = 0;
            for (int j = 2; j < x.height; j += 4)
                for (int i = 2; i < x.width; i += 4)
                    ++seen, changed += x.getPixelColour (i, j) != y.getPixelColour (i, j) ? 1 : 0;
            return seen > 0 && changed * 100 > seen * 6;
        }
        static juce::Image picture (juce::Component& window) { return window.createComponentSnapshot (window.getLocalBounds(), true, 1.0f).convertedToFormat (juce::Image::ARGB); }

        // the plugin's targets (as Song::targetValue reads them) whose value differs
        static std::vector<lynx::AutomationTarget> changedTargets (const lynx::Song& a, const lynx::Song& b)
        {
            using namespace lynx;
            std::vector<AutomationTarget> out;
            const auto look = [&] (AutomationTarget t) {
                if (a.targetValue (t) != b.targetValue (t))
                    out.push_back (t);
            };
            for (const auto kind : { AutomationTargetKind::channelVolume, AutomationTargetKind::channelPan })
                look ({ kind, 0 });
            for (int p = 0; p < 8; ++p)
                look ({ AutomationTargetKind::channelAdjust, 0, 0, p });
            look ({ AutomationTargetKind::channelParam, 0, 0, channelPitchParam });
            for (int p = 0; p < 4096 && ! (a.channels[0] == b.channels[0]); ++p)
                look ({ AutomationTargetKind::channelParam, 0, 0, p });
            for (int p = 0; p < maxEffectParams; ++p)
                look ({ AutomationTargetKind::effectParam, 1, 0, p });
            for (const auto kind : { AutomationTargetKind::effectMix, AutomationTargetKind::effectEnabled })
                look ({ kind, 1, 0, 0 });
            return out;
        }

        // does automation move it? (an effect's hidden parameters it doesn't: RackRenderer.cpp, planSlot)
        static bool automationMoves (const lynx::Song& song, const lynx::AutomationTarget& t)
        {
            using namespace lynx;
            if (t.kind != AutomationTargetKind::effectParam || t.index >= (int) song.mixer.size() || t.slot >= (int) song.mixer[(std::size_t) t.index].effects.size())
                return true;
            const auto& fx = song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot];
            return fx.kind == EffectKind::plugin || fx.kind == EffectKind::patcher || t.param < (int) effectInfo (fx.kind).params.size();
        }

        // the entries of the menu that a right click there opens ("" = none), as the screen reader hears them; submenus by their name
        static void entriesOf (juce::Component& c, juce::StringArray& out)
        {
            for (auto* child : c.getChildren())
            {
                if (auto* h = child->getAccessibilityHandler(); h != nullptr && h->getRole() == juce::AccessibilityRole::menuItem)
                    out.add (h->getTitle());
                entriesOf (*child, out);
            }
        }
        static juce::String rightMenu (juce::Component& page, juce::Point<int> at)
        {
            juce::Point<int> local;
            auto* c = under (page, at, local);
            if (c == nullptr)
                return {};
            const juce::Component::SafePointer<juce::Component> safe (c);
            const auto e = Xm190Kit::event (*c, local, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier));
            c->mouseDown (e);
            juce::StringArray entries;
            const auto read = [&entries] {
                if (auto* menu = juce::Component::getCurrentlyModalComponent())
                    entriesOf (*menu, entries);
            };
            read(); // (at once: one in some 500 was gone again after the wait)
            if (safe != nullptr)
                c->mouseUp (e);
            if (entries.isEmpty())
                read();
            Xm190Kit::settle (2);
            if (entries.isEmpty())
                read(); // (one that opens a moment later)
            leaveNothing();
            return entries.joinIntoString (" | ").replaceCharacters ("\t\n\r", "   ");
        }

        // one plugin: `make` gives a new one each time (a page is reached by its clicks from the start)
        static void sweep (const juce::String& what, const std::function<Made()>& make, juce::String& rows, juce::String& silent, juce::String* menus = nullptr)
        {
            using namespace lynx;
            struct Page
            {
                std::vector<juce::Point<int>> way; // (the places clicked from the window as it opens)
                juce::Image look;
            };
            std::vector<Page> pages (1);
            int reported = 0, unreported = 0, switches = 0, silentSwitches = 0, spots = 0;
            juce::StringArray named;
            const AutomationTarget nothing { AutomationTargetKind::tempo, 0 }; // (put there before each move)
            for (std::size_t n = 0; n < pages.size(); ++n)
            {
                Made made;
                juce::Image look; // (the page as it is now; the moves change it a little)
                const auto way = pages[n].way;
                const auto open = [&] {
                    made.page = nullptr; // (the windows before their engine)
                    closeWindows();
                    made.engine = nullptr;
                    made = make();
                    if (made.page == nullptr)
                        return false;
                    ui::onTweak = [engine = made.engine.get()] (const AutomationTarget& t) { engine->noteTweaked (t); };
                    juce::Random::getSystemRandom().setSeed (193);
                    for (const auto& at : way)
                        click (*made.page, at), made.engine->dispatchPendingMessages();
                    look = picture (*made.page);
                    return true;
                };
                if (! open())
                {
                    rows << what << "\t(no window)\n";
                    return;
                }
                if (n == 0)
                    pages[0].look = look;
                const auto where = n == 0 ? juce::String ("first page") : "page " + juce::String ((int) n + 1) + " (click at " + way.back().toString() + ")";
                std::map<juce::String, int> tried;
                std::vector<AutomationTarget> changed; // (by the last move)
                // 1: the plugin changed and a parameter was reported, -1: it changed in silence, 0: nothing changed
                const auto move = [&] (juce::Point<int> at, bool isSwitch) {
                    const Song was = made.engine->getSong();
                    for (const auto dy : { -48, 48 })
                    {
                        juce::Point<int> local;
                        auto* c = under (*made.page, at, local); // (looked up each time: an edit may rebuild the page)
                        if (c == nullptr)
                            break;
                        juce::Random::getSystemRandom().setSeed (193); // (dice buttons: the same pick in every sweep)
                        made.engine->noteTweaked (nothing);
                        const auto spot = nameAt (*c, local);
                        if (isSwitch)
                            click (*made.page, at);
                        else
                            pull191p (*c, local, dy);
                        made.engine->dispatchPendingMessages();
                        if (! samePlugin191p (was, made.engine->getSong()))
                        {
                            changed = changedTargets (was, made.engine->getSong());
                            const auto last = made.engine->getLastTweaked();
                            if (last && ! automationMoves (made.engine->getSong(), *last))
                                named.addIfNotAlreadyThere (what + "\t" + where + "\treported\t" + at.toString() + "\t" + spot + "\tnot moved by automation: "
                                                            + describeAutomationTarget (*made.engine, *last));
                            return last && ! (*last == nothing) ? 1 : -1;
                        }
                        if (isSwitch)
                            break;
                    }
                    return 0;
                };
                const auto width = made.page->getWidth(), height = made.page->getHeight();
                for (int y = 6; y < height; y += 10)
                    for (int x = 6; x < width; x += 10)
                    {
                        juce::Point<int> local;
                        auto* c = under (*made.page, { x, y }, local);
                        if (c == nullptr || ! c->isEnabled() || dynamic_cast<juce::ComboBox*> (c) != nullptr || dynamic_cast<juce::ComboBox*> (c->getParentComponent()) != nullptr
                            || dynamic_cast<juce::ScrollBar*> (c) != nullptr || dynamic_cast<juce::TextEditor*> (c) != nullptr || dynamic_cast<juce::ResizableCornerComponent*> (c) != nullptr)
                            continue;
                        const auto isSwitch = dynamic_cast<juce::Button*> (c) != nullptr;
                        const auto name = nameAt (*c, local);
                        if (isSwitch && name == "?" && what.endsWith ("VFX Sequencer"))
                            continue; // (a random sequence: what is found after it, and "?" itself as a page or a switch, would differ from sweep to sweep)
                        // (a slider, a button or a small component is one control; a drawn page goes by the name under the mouse)
                        const auto single = isSwitch || dynamic_cast<juce::Slider*> (c) != nullptr || c->getWidth() * c->getHeight() < 90 * 90;
                        const auto key = single ? made.page->getLocalArea (c, c->getLocalBounds()).toString() : name.isNotEmpty() ? name : juce::String (x) + "," + juce::String (y);
                        const auto area = made.page->getLocalArea (c, c->getLocalBounds()).toString() + " drawn"; // (a grid of steps or keys: a few silent places tell)
                        if (! single && name.isEmpty() && tried[area] >= 12)
                            continue;
                        if (auto& times = tried[key]; times >= (single ? 2 : 3))
                            continue;
                        else
                            ++times;
                        ++spots;
                        if (menus != nullptr)
                            *menus << what << "\t" << where << "\t" << x << "," << y << "\t" << name << "\t" << rightMenu (*made.page, { x, y }) << "\n";
                        const auto result = move ({ x, y }, isSwitch);
                        leaveNothing();
                        if (result != 0)
                        {
                            tried[key] = 99;
                            const auto before = look;
                            look = picture (*made.page);
                            const auto choice = name.containsIgnoreCase ("preset") || name.startsWithIgnoreCase ("Undo") || name.startsWithIgnoreCase ("Redo") || name.startsWithIgnoreCase ("Setting ");
                            if (result < 0 && changed.empty() && ! choice && looksDifferent (before, look)) // (a tab the plugin remembers)
                            {
                                if ((int) pages.size() < most && way.size() < 2
                                    && std::none_of (pages.begin(), pages.end(), [&] (const Page& p) { return ! looksDifferent (p.look, look); }))
                                {
                                    auto further = way;
                                    further.push_back ({ x, y });
                                    pages.push_back ({ further, look });
                                }
                                named.addIfNotAlreadyThere (what + "\t" + where + "\tpage or view\t" + juce::String (x) + "," + juce::String (y) + "\t" + name + "\t");
                                if (! open())
                                    break;
                                continue;
                            }
                            if (result < 0 && ! single && name.isEmpty())
                                ++tried[area];
                            (result > 0 ? (isSwitch ? switches : reported) : (isSwitch ? silentSwitches : unreported)) += 1;
                            if (result < 0)
                                named.addIfNotAlreadyThere (what + "\t" + where + "\t" + (isSwitch ? "switch" : "knob") + "\t" + juce::String (x) + "," + juce::String (y) + "\t" + name + "\t"
                                                            + (choice ? "a preset, undo or A / B" : changed.empty() ? "no parameter of LYNX's" : changed.size() > 4 ? juce::String ((int) changed.size()) + " parameters"
                                                                                                                         : "parameter: " + describeAutomationTarget (*made.engine, changed.front())));
                            continue;
                        }
                        // nothing in the plugin changed: another page? (it is swept on its own, this one goes on as it was)
                        const auto now = picture (*made.page);
                        if (! looksDifferent (look, now))
                            continue;
                        tried[key] = 99;
                        if ((int) pages.size() < most && way.size() < 2
                            && std::none_of (pages.begin(), pages.end(), [&] (const Page& p) { return ! looksDifferent (p.look, now); }))
                        {
                            auto further = way;
                            further.push_back ({ x, y });
                            pages.push_back ({ further, now });
                        }
                        if (! open())
                            break;
                    }
                ui::onTweak = nullptr;
                made.page = nullptr;
                closeWindows();
            }
            rows << what << "\t" << (int) pages.size() << "\t" << spots << "\t" << reported << "\t" << unreported << "\t" << switches << "\t" << silentSwitches << "\n";
            for (const auto& line : named)
                silent << line << "\n";
        }
    };

    juce::String tweakSweep193d (const juce::File& report, const juce::StringArray& only)
    {
        using namespace lynx;
        const std::unique_ptr<NoFl191p> noFl (juce::SystemStats::getEnvironmentVariable ("LYNX_SWEEP_FL", {}) == "1" ? nullptr : new NoFl191p());
        const auto listOnly = only.contains ("@list");
        juce::StringArray names;
        ui::installSliderContract();
        const auto tweakWas = ui::onTweak;
        const auto wanted = [&only, listOnly] (const juce::String& name) { return listOnly || only.isEmpty() || only.contains (name, true); };
        const auto withMenus = juce::SystemStats::getEnvironmentVariable ("LYNX_SWEEP_MENUS", {}) == "1";
        juce::String menus;
        juce::String rows = "plugin\tpages\tplaces moved\tknobs reported\tknobs silent\tswitches reported\tswitches silent\n", silent;
        const auto write = [&] { report.replaceWithText (rows + "\nplugin\tpage\tkind\tat\tname\twhat it changed\n" + silent);
            if (withMenus)
                juce::File (report.getFullPathName() + ".menus.tsv").replaceWithText (menus, false, false, "\n"); }; // (after each: a crash keeps the rest)
        const auto run = [&] (const juce::String& what, const std::function<Sweep193d::Made()>& make) {
            if (listOnly)
            {
                names.addIfNotAlreadyThere (what.fromFirstOccurrenceOf (" ", false, false));
                return;
            }
            const auto since = juce::Time::getMillisecondCounter();
            report.getSiblingFile (report.getFileNameWithoutExtension() + "-now.txt").replaceWithText (what);
            Sweep193d::sweep (what, make, rows, silent, withMenus ? &menus : nullptr);
            ui::onTweak = nullptr;
            rows = rows.trimEnd() + "\t" + juce::String ((juce::Time::getMillisecondCounter() - since) / 1000) + " s\n";
            write();
        };
        int seen = 0;
        AudioEngine lister (false);
        for (const auto& entry : generators::entries (lister))
        {
            if (entry.kind == InstrumentKind::plugin || ! wanted (entry.label))
                continue;
            const auto channel = entry.make();
            if (! channel || ! hasChannelSettings (channel->instrument) || channel->instrument == InstrumentKind::patcher)
            {
                rows << "generator " << entry.label << "\t(a window of its own: not moved)\n";
                continue;
            }
            ++seen;
            run ("generator " + entry.label, [&channel] {
                Sweep193d::Made m;
                m.engine = std::make_unique<AudioEngine> (false);
                m.engine->setSong (song191p (*channel));
                m.engine->dispatchPendingMessages();
                m.page = makeChannelSettingsPanel (*m.engine, 0);
                if (m.page != nullptr)
                    m.page->setVisible (true);
                m.engine->dispatchPendingMessages();
                return m;
            });
        }
        static const std::set<EffectKind> skipped { EffectKind::plugin, EffectKind::parallel, EffectKind::hardwareInsert, EffectKind::patcher };
        for (int k = 0; k <= (int) lastEffectKind; ++k)
        {
            const auto kind = (EffectKind) k;
            const auto name = juce::String::fromUTF8 (effectInfo (kind).name != nullptr ? effectInfo (kind).name : "?");
            if (skipped.count (kind) != 0 || ! wanted (name))
                continue;
            auto slot = natives::newEffect (kind, flStudioAccess());
            if (! slot)
                continue;
            ++seen;
            if (withMenus && kind == EffectKind::facetEq) // (its window opens with a dynamic band's own panel, side chain set to Free)
            {
                auto& p = slot->params;
                p[(std::size_t) facet::param (0, 0)] = facet::shapeValue (facet::Shape::bell);
                p[(std::size_t) facet::param (0, 1)] = facet::hzValue (1000.0);
                p[(std::size_t) facet::param (0, 2)] = facet::gainValue (6.0);
                p[(std::size_t) facet::rangeParam0] = facet::rangeValue (-15.0);
                p[(std::size_t) facet::thresholdParam0] = facet::thresholdValue (-40.0);
                p[(std::size_t) facet::sideChainParam0] = facet::sideChainValue (false, true);
            }
            run ("effect " + name, [&slot, kind] {
                Sweep193d::Made m;
                ChannelDef synth;
                synth.name = "Synth";
                synth.instrument = InstrumentKind::synth;
                synth.mixerTrack = 1;
                auto song = song191p (synth);
                song.mixer[1].effects.assign (1, *slot);
                m.engine = std::make_unique<AudioEngine> (false);
                m.engine->setSong (std::move (song));
                m.engine->dispatchPendingMessages();
                const bool pro = ProEditorWindows::handles (kind) && ! (kind == EffectKind::ember && slot->params[(std::size_t) mixsuite::ember::voicing] > 0.5f);
                m.page = kind == EffectKind::facetEq ? makeFacetEqEditor (*m.engine, 1, 0, false) : pro ? makeProEditor (*m.engine, 1, 0, false)
                                                                                                        : makeNativeEffectEditor (*m.engine, 1, 0, 1.0f, 0);
                if (m.page != nullptr)
                    m.page->setVisible (true);
                m.engine->dispatchPendingMessages();
                return m;
            });
        }
        if (listOnly)
        {
            report.replaceWithText (names.joinIntoString ("\n") + "\n", false, false, "\n");
            ui::onTweak = tweakWas;
            return "OK";
        }
        rows << "swept\t" << seen << " plugins\n";
        write();
        ui::onTweak = tweakWas;
        return seen > 0 ? "OK" : "ERROR nothing swept";
    }

    // What tells of a move has to tell once: every effect window reports nothing while it opens and paints, its on / off
    // button reports the slot's switch exactly once per click, a preset reports nothing (--tweaksonce193d <report>)
    juce::String tweaksOnce193d (juce::String& log)
    {
        using namespace lynx;
        const NoFl191p noFl;
        ui::installSliderContract();
        const auto tweakWas = ui::onTweak;
        std::vector<AutomationTarget> told;
        ui::onTweak = [&told] (const AutomationTarget& t) { told.push_back (t); };
        juce::StringArray opening, leds, presets, history, noLed;
        int windows = 0, ledsSeen = 0, presetsSeen = 0, historySeen = 0;
        for (int k = 0; k <= (int) lastEffectKind; ++k)
        {
            const auto kind = (EffectKind) k;
            const auto slot = kind == EffectKind::plugin || kind == EffectKind::parallel || kind == EffectKind::hardwareInsert || kind == EffectKind::patcher
                                  ? std::nullopt : natives::newEffect (kind, flStudioAccess());
            if (! slot)
                continue;
            const auto name = juce::String::fromUTF8 (effectInfo (kind).name);
            AudioEngine engine (false);
            ChannelDef synth;
            synth.name = "Synth";
            synth.instrument = InstrumentKind::synth;
            synth.mixerTrack = 1;
            auto song = song191p (synth);
            song.mixer[1].effects.assign (1, *slot);
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            told.clear();
            const bool pro = ProEditorWindows::handles (kind) && ! (kind == EffectKind::ember && slot->params[(std::size_t) mixsuite::ember::voicing] > 0.5f);
            auto page = kind == EffectKind::facetEq ? makeFacetEqEditor (engine, 1, 0, false) : pro ? makeProEditor (engine, 1, 0, false) : makeNativeEffectEditor (engine, 1, 0, 1.0f, 0);
            if (page == nullptr)
                continue;
            ++windows;
            page->setVisible (true);
            for (int i = 0; i < 3; ++i)
                Sweep193d::picture (*page), Xm190Kit::settle (3), engine.dispatchPendingMessages();
            if (! told.empty())
                opening.add (name + " (" + juce::String ((int) told.size()) + ")");
            // the header's places, by the hint under the mouse
            const auto find = [&page] (const juce::String& start) {
                for (int y = 4; y < juce::jmin (60, page->getHeight()); y += 4)
                    for (int x = 4; x < page->getWidth(); x += 4)
                    {
                        juce::Point<int> local;
                        if (auto* c = Sweep193d::under (*page, { x, y }, local); c != nullptr && Sweep193d::nameAt (*c, local).startsWith (start))
                            return juce::Point<int> (x, y);
                    }
                return juce::Point<int> (-1, -1);
            };
            if (const auto at = find ("Effect on/off"); at.x < 0)
                noLed.add (name);
            else
            {
                ++ledsSeen;
                told.clear();
                const auto was = engine.getSong().mixer[1].effects[0].enabled;
                Sweep193d::click (*page, at);
                engine.dispatchPendingMessages();
                Sweep193d::picture (*page);
                const auto turned = engine.getSong().mixer[1].effects[0].enabled != was;
                if (! turned || told.size() != 1 || ! (told[0] == AutomationTarget { AutomationTargetKind::effectEnabled, 1, 0, 0 }))
                    leds.add (name + " (" + (turned ? juce::String() : juce::String ("not turned, ")) + juce::String ((int) told.size()) + ")");
            }
            // undo, redo and the two settings store the whole slot: nothing was tweaked
            told.clear();
            engine.undo(), engine.redo();
            for (const auto* place : { "Undo this plugin's last change", "Redo this plugin's change", "Setting B", "Setting A" })
                if (const auto at = find (place); at.x >= 0)
                    Sweep193d::click (*page, at), engine.dispatchPendingMessages(), ++historySeen;
            Sweep193d::picture (*page);
            if (! told.empty())
                history.add (name + " (" + juce::String ((int) told.size()) + ")");
            if (const auto at = find ("Next preset"); at.x >= 0)
            {
                told.clear();
                const auto was = engine.getSong().mixer[1].effects[0];
                Sweep193d::click (*page, at);
                engine.dispatchPendingMessages();
                presetsSeen += was == engine.getSong().mixer[1].effects[0] ? 0 : 1;
                if (! told.empty())
                    presets.add (name + " (" + juce::String ((int) told.size()) + ")");
            }
            page = nullptr;
            Sweep193d::closeWindows();
        }
        ui::onTweak = tweakWas;
        const auto line = [&log] (bool ok, const juce::String& what, const juce::StringArray& bad) {
            log << (ok ? "ok   " : "FAIL ") << what << (bad.isEmpty() ? juce::String() : ": " + bad.joinIntoString (", ")) << "\n";
        };
        line (windows > 140 && opening.isEmpty(), "opening and painting a window reports nothing (" + juce::String (windows) + " effects)", opening);
        line (ledsSeen > 140 && leds.isEmpty(), "a click on the on / off button reports the slot's switch once (" + juce::String (ledsSeen) + " effects)", leds);
        line (presetsSeen > 20 && presets.isEmpty(), "a preset reports nothing (" + juce::String (presetsSeen) + " effects changed by one)", presets);
        line (historySeen > 300 && history.isEmpty(), "undo, redo, A / B report nothing (" + juce::String (historySeen) + " clicks)", history);
        log << "without an on / off button: " << noLed.joinIntoString (", ") << "\n";
        return log.contains ("FAIL") ? "FAILED" : "OK";
    }

    // What a switch, a list or a slot button brings along by reporting (--tweaksrecord193d <report>): recorded with automation
    // recording on, one undo step for the take, played back with the same value, linked to a controller, and its own undo step
    // kept with "Undo knob tweaks" off. A knob is the reference. Then entries picked in real menus of several kinds.
    struct Device193d final : juce::AudioIODevice
    {
        Device193d() : juce::AudioIODevice ("tweaks193d", "test") {}
        juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
        juce::StringArray getInputChannelNames() override { return {}; }
        juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
        juce::Array<int> getAvailableBufferSizes() override { return { 512 }; }
        int getDefaultBufferSize() override { return 512; }
        juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
        void close() override {}
        bool isOpen() override { return true; }
        void start (juce::AudioIODeviceCallback*) override {}
        void stop() override {}
        bool isPlaying() override { return true; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return 512; }
        double getCurrentSampleRate() override { return 48000.0; }
        int getCurrentBitDepth() override { return 32; }
        juce::BigInteger getActiveOutputChannels() const override { return juce::BigInteger (3); }
        juce::BigInteger getActiveInputChannels() const override { return {}; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }
    };

    static std::unique_ptr<juce::Component> effectPage193d (lynx::AudioEngine& engine, lynx::EffectKind kind)
    {
        using namespace lynx;
        auto page = kind == EffectKind::facetEq ? makeFacetEqEditor (engine, 1, 0, false) : ProEditorWindows::handles (kind) ? makeProEditor (engine, 1, 0, false)
                                                                                                                       : makeNativeEffectEditor (engine, 1, 0, 1.0f, 0);
        if (page != nullptr)
            page->setVisible (true);
        return page;
    }
    static std::optional<lynx::EffectKind> kind193d (const juce::String& name)
    {
        for (int k = 0; k <= (int) lynx::lastEffectKind; ++k)
            if (const auto* n = lynx::effectInfo ((lynx::EffectKind) k).name; n != nullptr && juce::String::fromUTF8 (n) == name)
                return (lynx::EffectKind) k;
        return {};
    }
    // presses at a place; with a menu open, picks the entry reached by `downs` presses of the Down key. True: a menu opened
    static bool pressAndPick193d (juce::Component& page, juce::Point<int> at, int downs, bool right = false)
    {
        juce::Point<int> local;
        auto* c = Sweep193d::under (page, at, local);
        if (c == nullptr)
            return false;
        const juce::Component::SafePointer<juce::Component> safe (c);
        const auto e = Xm190Kit::event (*c, local, juce::ModifierKeys (right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier));
        c->mouseDown (e);
        if (safe != nullptr)
            c->mouseUp (e);
        Xm190Kit::settle (2);
        auto* menu = juce::Component::getCurrentlyModalComponent();
        if (menu == nullptr)
            return false;
        const juce::Component::SafePointer<juce::Component> open (menu);
        for (int k = 0; k < downs && open != nullptr; ++k)
            menu->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
        if (open != nullptr)
            menu->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
        Xm190Kit::settle (30);
        Sweep193d::leaveNothing();
        return true;
    }

    juce::String tweaksRecord193d (juce::String& log)
    {
        using namespace lynx;
        const NoFl191p noFl;
        ui::installSliderContract();
        const auto tweakWas = ui::onTweak;
        const auto undoTweaksWas = flsettings::options().undoKnobTweaks.load();
        bool allOk = true;
        const auto check = [&log, &allOk] (bool ok, const juce::String& what, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isEmpty() ? juce::String() : " (" + detail + ")") << "\n";
            allOk = allOk && ok;
        };
        enum class Way { knob, press, pick };
        struct Case { const char* effect; const char* place; Way way; const char* what; };
        int knobSteps = 0;
        for (const auto& c : { Case { "Utility", "Utility - Gain", Way::knob, "a knob (the reference)" }, Case { "Fruity Phase Inverter", "Fruity Phase Inverter - Invert", Way::press, "a switch" },
                               Case { "Gross Beat", "Effect on/off", Way::press, "the on / off button" }, Case { "Gross Beat", "Time slot 3", Way::press, "a slot button" },
                               Case { "Fruity WaveShaper", "Oversampling", Way::pick, "a list" } })
        {
            const auto label = juce::String (c.what) + ", " + c.effect + ": ";
            const auto kind = kind193d (c.effect);
            const auto slot = kind ? natives::newEffect (*kind, flStudioAccess()) : std::nullopt;
            if (! slot)
            {
                check (false, label + "no such effect");
                continue;
            }
            ChannelDef synth;
            synth.name = "Synth";
            synth.instrument = InstrumentKind::synth;
            synth.mixerTrack = 1;
            auto song = song191p (synth, 120.0);
            song.mixer[1].effects.assign (1, *slot);
            song.mode = PlayMode::song;
            Clip clip;
            clip.length = 32 * ppq;
            song.playlist.push_back (clip);
            AudioEngine engine;
            engine.getDeviceManager().closeAudioDevice(); // (its callback is driven by hand, at the clock's pace)
            Device193d device;
            engine.deviceCallback().audioDeviceAboutToStart (&device);
            engine.setSong (song);
            auto o = engine.getRecordOptions();
            o.recordAutomation = true;
            o.recordNotes = o.recordAudio = o.waitForInput = o.quantiseAutomation = o.punchLoopRegion = false;
            o.countInBars = o.preRollBars = o.postRollBars = 0;
            engine.setRecordOptions (o);
            const auto run = [&engine] (double seconds) {
                std::vector<float> l (512), r (512);
                float* outs[] = { l.data(), r.data() };
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int block = 0; block * 512.0 / 48000.0 < seconds; ++block)
                {
                    engine.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, {});
                    while (juce::Time::getMillisecondCounterHiRes() - t0 < block * 512000.0 / 48000.0)
                        Xm190Kit::settle (1);
                }
            };
            std::vector<AutomationTarget> told;
            ui::onTweak = [&told, &engine] (const AutomationTarget& t) { // (as MainComponent's)
                told.push_back (t);
                engine.noteTweaked (t);
                if (! ui::reportingSwitch())
                    engine.controlTweakedForUndo();
            };
            run (0.3);
            auto page = effectPage193d (engine, *kind);
            // the control: every place with that name until one changes the effect
            const auto move = [&] {
                const Song was = engine.getSong();
                for (int y = 4; page != nullptr && y < page->getHeight(); y += 6)
                    for (int x = 4; x < page->getWidth(); x += 6)
                    {
                        juce::Point<int> local;
                        auto* under = Sweep193d::under (*page, { x, y }, local);
                        if (under == nullptr)
                            continue;
                        const auto name = Sweep193d::nameAt (*under, local);
                        if (! name.contains (c.place))
                            continue;
                        if (c.way == Way::knob)
                            pull191p (*under, local, -30), Sweep193d::leaveNothing();
                        else if (c.way == Way::press)
                            Sweep193d::click (*page, { x, y });
                        else if (! pressAndPick193d (*page, { x, y }, 2))
                            continue;
                        if (! samePlugin191p (was, engine.getSong()))
                            return true;
                    }
                return false;
            };
            engine.setRecording (true);
            engine.startPlayback();
            run (0.6);
            check (engine.getTransport().playing.load() && engine.getTransport().recording.load(), label + "the song is being recorded");
            told.clear();
            const Song before = engine.getSong();
            const auto moved = move();
            const auto changed = Sweep193d::changedTargets (before, engine.getSong());
            check (moved && changed.size() == 1, label + "moved while recording", juce::String ((int) changed.size()) + " parameters");
            if (! moved || changed.size() != 1)
                continue;
            const auto target = changed.front();
            const auto old = before.targetValue (target), value = engine.getSong().targetValue (target);
            const auto same = std::all_of (told.begin(), told.end(), [&] (const AutomationTarget& t) { return t == target; });
            check (same && (c.way == Way::knob ? ! told.empty() : told.size() == 1), label + "reported" + (c.way == Way::knob ? "" : " once"), juce::String ((int) told.size()) + " times");
            run (0.8);
            engine.stop();
            run (0.2);
            engine.setRecording (false);
            run (0.2);

            // the take: one clip of this parameter, every point at the new value
            const Song taken = engine.getSong();
            const Automation* made = nullptr;
            for (const auto& a : taken.automations)
                if (a.target == target)
                    made = &a;
            float off = 0.0f;
            if (made != nullptr)
                for (const auto& pt : made->points)
                    off = std::max (off, std::abs (pt.value - value));
            check (taken.automations.size() == 1 && made != nullptr && made->points.size() > 0 && (c.way == Way::knob || off < 1.0e-4f), label + "recorded",
                   juce::String ((int) taken.automations.size()) + " automations, " + juce::String (made != nullptr ? (int) made->points.size() : 0) + " points, " + juce::String (old, 4) + " -> "
                       + juce::String (value, 4) + ", off by " + juce::String (off, 6));

            // undo: one step takes the whole take away; and how many until the control is back
            engine.undo();
            check (engine.getSong().automations.empty(), label + "one undo takes the take away");
            int steps = 1;
            while (engine.canUndo() && ! samePlugin191p (before, engine.getSong()) && steps < 50)
                engine.undo(), ++steps;
            if (c.way == Way::knob)
                knobSteps = steps;
            check (samePlugin191p (before, engine.getSong()) && steps <= std::max (knobSteps, 2), label + "undone completely", juce::String (steps) + " steps, the knob " + juce::String (knobSteps));

            // played back, with the control put back first: the value comes from the clip; and nothing is reported meanwhile
            auto again = taken;
            again.mixer[1].effects = before.mixer[1].effects;
            page = nullptr;
            engine.setSong (again);
            run (0.2);
            told.clear();
            page = effectPage193d (engine, *kind);
            engine.rewind();
            engine.startPlayback();
            run (1.2);
            const auto shown = engine.getAutomationDisplay().valueOf (target);
            const auto* played = again.automations.empty() ? nullptr : &again.automations[0];
            const auto last = played != nullptr && played->points.size() > 0 ? played->points[played->points.size() - 1].value : -1.0f;
            Sweep193d::picture (*page);
            run (0.2);
            check (shown.has_value() && std::abs (*shown - last) < 1.0e-4f && std::abs (last - value) < 1.0e-4f, label + "played back with the same value",
                   juce::String (shown ? *shown : -1.0f, 4) + ", set " + juce::String (value, 4));
            engine.stop();
            run (0.2);
            // what comes out: with the clip as with the control set by hand, unlike the control as it was
            {
                AudioEngine byClip (false), byHand (false), asItWas (false);
                auto hand = again;
                hand.automations.clear();
                hand.playlist.erase (std::remove_if (hand.playlist.begin(), hand.playlist.end(), [] (const Clip& x) { return x.kind == ClipKind::automation; }), hand.playlist.end());
                asItWas.setSong (hand);
                hand.mixer[1].effects = taken.mixer[1].effects;
                byHand.setSong (hand);
                byClip.setSong (again);
                const auto x = render191p (byClip, 2.0), y = render191p (byHand, 2.0), z = render191p (asItWas, 2.0);
                const auto apart = [] (const std::vector<float>& a, const std::vector<float>& b) {
                    float d = 0.0f;
                    for (std::size_t i = std::min (a.size(), b.size()) * 3 / 4; i < std::min (a.size(), b.size()); ++i)
                        d = std::max (d, std::abs (a[i] - b[i]));
                    return d;
                };
                check (apart (x, y) < 1.0e-4f || apart (x, y) * 100.0f < apart (y, z), label + "sounds as when set by hand",
                       "the last half second, clip against hand " + juce::String (apart (x, y), 5) + ", hand against as it was " + juce::String (apart (y, z), 5));
            }
            check (told.empty(), label + "opening the window and playing the automation report nothing", juce::String ((int) told.size()) + " reports");

            // linked to a controller: it moves the control, and that reports nothing
            auto plain = before;
            engine.setSong (plain);
            run (0.1);
            told.clear();
            engine.setTargetLinks (target, { MidiLink (20, -1, target) }, true);
            const auto turned = old > 0.5f ? 0 : 127;
            engine.injectControllerForTest (20, 0, turned);
            run (0.3);
            const auto linked = engine.getSong().targetValue (target);
            check (std::abs (linked - (turned > 0 ? 1.0f : 0.0f)) < 0.01f, label + "a linked controller moves it", juce::String (old, 3) + " -> " + juce::String (linked, 3));
            check (told.empty(), label + "the controller's move reports nothing from the window", juce::String ((int) told.size()) + " reports");

            // "Undo knob tweaks" off: a knob's move is no undo step, a switch, a list and a slot button keep theirs
            page = nullptr;
            engine.setSong (plain);
            page = effectPage193d (engine, *kind);
            run (0.1);
            flsettings::options().undoKnobTweaks = false;
            const auto movedAgain = move();
            flsettings::options().undoKnobTweaks = true;
            check (movedAgain && engine.canUndo() == (c.way != Way::knob), label + (c.way == Way::knob ? "no undo step" : "its undo step stays") + " with \"Undo knob tweaks\" off");
            page = nullptr;
            Sweep193d::closeWindows();
            ui::onTweak = nullptr;
            engine.deviceCallback().audioDeviceStopped();
        }

        // (round 193d, wip/193d-deadclips) a control that no clip can move (Facet EQ, band 1's own attack) stays the last tweaked one and can
        // be linked from there; only what would make a clip leaves it out: the item for the last tweaked, its menu and a recorded take
        {
            const juce::String label = "Facet EQ, band 1's own attack: ";
            const AutomationTarget attack { AutomationTargetKind::effectParam, 1, 0, facet::bandAttackParam0 }, gain { AutomationTargetKind::effectParam, 1, 0, 0 };
            ChannelDef synth;
            synth.name = "Synth";
            synth.instrument = InstrumentKind::synth;
            synth.mixerTrack = 1;
            auto song = song191p (synth, 120.0);
            song.mixer[1].effects.assign (1, makeEffectSlot (EffectKind::facetEq));
            song.mode = PlayMode::song;
            Clip clip;
            clip.length = 32 * ppq;
            song.playlist.push_back (clip);
            AudioEngine engine;
            engine.getDeviceManager().closeAudioDevice();
            Device193d device;
            engine.deviceCallback().audioDeviceAboutToStart (&device);
            engine.setSong (song);
            auto o = engine.getRecordOptions();
            o.recordAutomation = true;
            o.recordNotes = o.recordAudio = o.waitForInput = o.quantiseAutomation = o.punchLoopRegion = false;
            o.countInBars = o.preRollBars = o.postRollBars = 0;
            engine.setRecordOptions (o);
            const auto run = [&engine] (double seconds) {
                std::vector<float> l (512), r (512);
                float* outs[] = { l.data(), r.data() };
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int block = 0; block * 512.0 / 48000.0 < seconds; ++block)
                {
                    engine.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, {});
                    while (juce::Time::getMillisecondCounterHiRes() - t0 < block * 512000.0 / 48000.0)
                        Xm190Kit::settle (1);
                }
            };
            const auto turn = [&engine] (const AutomationTarget& t, float v) {
                engine.editSong ([&t, v] (Song& s) { s.mixer[1].effects[0].params[(std::size_t) t.param] = v; });
                engine.noteTweaked (t);
            };
            run (0.3);
            engine.setRecording (true);
            engine.startPlayback();
            run (0.6);
            turn (gain, 0.7f);
            turn (attack, 0.6f);
            run (0.8);
            engine.stop();
            run (0.2);
            engine.setRecording (false);
            run (0.2);
            const auto& taken = engine.getSong().automations;
            check (taken.size() == 1 && taken[0].target == gain, label + "a take has the other knob and not this one", juce::String ((int) taken.size()) + " automations");
            const auto last = engine.getLastTweaked();
            check (last && *last == attack, label + "it is the last tweaked one", last ? describeAutomationTarget (engine, *last) : juce::String ("none"));
            const auto item = automateLastTweakedItem (engine, gain);
            check (item.action == nullptr && item.text.contains (describeAutomationTarget (engine, attack)), label + "named, and no clip is offered for it", item.text);
            const auto entries = [&engine] (const AutomationTarget& t) {
                juce::PopupMenu menu;
                addAutomationItem (menu, engine, t, true);
                juce::StringArray names;
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    names.add (it.getItem().text);
                return names;
            };
            const auto has = [] (const juce::StringArray& names, const char* text) { return names.contains (tr (text)); };
            const auto dead = entries (attack), live = entries (gain);
            const char* const links[] = { "Link to controller...", "Override global link...", "Quick link: move a knob on the controller (LYNX)" };
            check (std::all_of (std::begin (links), std::end (links), [&] (const char* l) { return has (dead, l) && has (live, l); }) && ! has (dead, "Create automation clip")
                       && ! has (dead, "Edit events in the pattern") && has (live, "Create automation clip") && has (live, "Edit events in the pattern"),
                   label + "its menu keeps the links and leaves the clip and the events out", dead.joinIntoString (" | "));
            engine.learnMidiController (last ? *last : gain); // (Tools > Last tweaked > Quick link)
            for (int v = 7; v <= 127; v += 10) // (a knob's turn)
                engine.injectControllerForTest (21, 0, v), run (0.05);
            run (0.2);
            const auto now = engine.getSong().targetValue (attack);
            check (std::abs (now - 1.0f) < 0.01f && engine.getSong().midiLinks.size() == 1, label + "linked from there, the controller moves it", juce::String (now, 3));
            engine.deviceCallback().audioDeviceStopped();
        }

        // real menus: at each place that opens one, an entry is picked; a pick that moves one parameter reports that one, once
        int menusSeen = 0, picksSeen = 0;
        const auto menus = [&] (const juce::String& name, bool generator, bool right) {
            int opened = 0, single = 0;
            juce::StringArray silent, twice;
            AudioEngine lister (false);
            std::function<Sweep193d::Made()> make;
            if (generator)
            {
                std::optional<ChannelDef> channel;
                for (const auto& entry : generators::entries (lister))
                    if (entry.label == name)
                        channel = entry.make();
                if (channel)
                    make = [channel] {
                        Sweep193d::Made m;
                        m.engine = std::make_unique<AudioEngine> (false);
                        m.engine->setSong (song191p (*channel));
                        m.engine->dispatchPendingMessages();
                        m.page = makeChannelSettingsPanel (*m.engine, 0);
                        if (m.page != nullptr)
                            m.page->setVisible (true);
                        return m;
                    };
            }
            else if (const auto kind = kind193d (name))
                if (const auto slot = natives::newEffect (*kind, flStudioAccess()))
                    make = [kind, slot] {
                        Sweep193d::Made m;
                        ChannelDef synth;
                        synth.name = "Synth";
                        synth.instrument = InstrumentKind::synth;
                        synth.mixerTrack = 1;
                        auto song = song191p (synth);
                        song.mixer[1].effects.assign (1, *slot);
                        m.engine = std::make_unique<AudioEngine> (false);
                        m.engine->setSong (std::move (song));
                        m.engine->dispatchPendingMessages();
                        m.page = effectPage193d (*m.engine, *kind);
                        return m;
                    };
            auto made = make != nullptr ? make() : Sweep193d::Made();
            if (made.page == nullptr)
            {
                check (false, name + ": no window");
                return;
            }
            std::vector<AutomationTarget> told;
            ui::onTweak = [&told] (const AutomationTarget& t) { told.push_back (t); };
            std::set<juce::String> tried;
            for (int y = 40; y < made.page->getHeight() && opened < 40; y += 12)
                for (int x = 8; x < made.page->getWidth() && opened < 40; x += 12)
                {
                    juce::Point<int> local;
                    auto* under = Sweep193d::under (*made.page, { x, y }, local);
                    if (under == nullptr || dynamic_cast<juce::Button*> (under) != nullptr || dynamic_cast<juce::TextEditor*> (under) != nullptr || dynamic_cast<juce::ComboBox*> (under) != nullptr)
                        continue;
                    const auto hint = Sweep193d::nameAt (*under, local);
                    if (hint.containsIgnoreCase ("preset") || hint.containsIgnoreCase ("soundfont") || hint.containsIgnoreCase ("load") || hint.containsIgnoreCase ("file"))
                        continue; // (these ask for a file or a name)
                    const auto small = under->getWidth() * under->getHeight() < 90 * 90;
                    const auto key = small ? made.page->getLocalArea (under, under->getLocalBounds()).toString() : hint.isNotEmpty() ? hint : juce::String (x / 60) + "," + juce::String (y / 60);
                    if (! tried.insert (key).second)
                        continue;
                    for (const auto downs : { 2, 3 }) // (one of the two is not the entry in force)
                    {
                        const Song was = made.engine->getSong();
                        told.clear();
                        if (! pressAndPick193d (*made.page, { x, y }, downs, right))
                            break;
                        made.engine->dispatchPendingMessages();
                        opened += downs == 2 ? 1 : 0;
                        const auto changed = Sweep193d::changedTargets (was, made.engine->getSong());
                        if (changed.empty())
                            continue;
                        if (changed.size() > 1 || ! Sweep193d::automationMoves (was, changed.front()))
                            break;
                        ++single;
                        const auto what = hint + " = " + describeAutomationTarget (*made.engine, changed.front());
                        // (Facet EQ's display and what one listens to while comparing: no undo step and no report, as before)
                        if (name == "Facet EQ" && (what.endsWith (" - Analyzer") || what.endsWith (" - Listen")))
                            break;
                        if (std::find (told.begin(), told.end(), changed.front()) == told.end())
                            silent.addIfNotAlreadyThere (what);
                        else if (told.size() > 1)
                            twice.addIfNotAlreadyThere (what + " x" + juce::String ((int) told.size()));
                        break;
                    }
                }
            ui::onTweak = nullptr;
            made.page = nullptr;
            Sweep193d::closeWindows();
            menusSeen += opened, picksSeen += single;
            const auto label = "menus of " + name + (right ? " (right click)" : "") + ": " + juce::String (opened) + " opened, " + juce::String (single) + " picks moved one parameter";
            check (silent.isEmpty() && twice.isEmpty(), label, (silent.isEmpty() ? juce::String() : "silent: " + silent.joinIntoString ("; ")) + (twice.isEmpty() ? juce::String() : " more than once: " + twice.joinIntoString ("; ")));
        };
        for (const auto* name : { "Frequency Splitter", "Fruity WaveShaper", "LYNX Tune", "Facet EQ", "Prism Multiband" })
            menus (name, false, false);
        for (const auto* name : { "Facet EQ", "Prism Multiband" })
            menus (name, false, true);
        for (const auto* name : { "Tetra", "Helix", "LYNX Soundfont" })
            menus (name, true, false);
        check (menusSeen > 30 && picksSeen > 15, "enough menus were opened", juce::String (menusSeen) + " menus, " + juce::String (picksSeen) + " picks");
        ui::onTweak = tweakWas;
        flsettings::options().undoKnobTweaks = undoTweaksWas;
        return allOk ? "OK" : "FAILED";
    }
