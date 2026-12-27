    // Round 193d (after PR #549): which knobs of LYNX's own plugins report no last tweaked parameter (Tools > Last tweaked,
    // "Automation for last tweaked parameter", automation recording). Every plugin is made by the add path (NoFl191pCheck.inc's
    // entries), and on every page of its window each control is moved with the mouse: a press, a pull up (down when that
    // changed nothing) and the release. A move that changes the plugin has to report a parameter.
    //   --tweaksweep193d <report.tsv> [name,name...]: a line per plugin, then a line per control that changed it in silence
    // Pages are found by clicking: a click that changes no parameter but a good part of the window opens another page.
    // What a silent control changed: a parameter LYNX has (it only has to be reported), several (a preset), or none (LYNX keeps
    // the value in the plugin's state, where nothing can automate it yet).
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

        // one plugin: `make` gives a new one each time (a page is reached by its clicks from the start)
        static void sweep (const juce::String& what, const std::function<Made()>& make, juce::String& rows, juce::String& silent)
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
                        made.engine->noteTweaked (nothing);
                        if (isSwitch)
                            click (*made.page, at);
                        else
                            pull191p (*c, local, dy);
                        made.engine->dispatchPendingMessages();
                        if (! samePlugin191p (was, made.engine->getSong()))
                        {
                            changed = changedTargets (was, made.engine->getSong());
                            const auto last = made.engine->getLastTweaked();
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
        juce::String rows = "plugin\tpages\tplaces moved\tknobs reported\tknobs silent\tswitches reported\tswitches silent\n", silent;
        const auto write = [&] { report.replaceWithText (rows + "\nplugin\tpage\tkind\tat\tname\twhat it changed\n" + silent); }; // (after each: a crash keeps the rest)
        const auto run = [&] (const juce::String& what, const std::function<Sweep193d::Made()>& make) {
            if (listOnly)
            {
                names.addIfNotAlreadyThere (what.fromFirstOccurrenceOf (" ", false, false));
                return;
            }
            const auto since = juce::Time::getMillisecondCounter();
            report.getSiblingFile (report.getFileNameWithoutExtension() + "-now.txt").replaceWithText (what);
            Sweep193d::sweep (what, make, rows, silent);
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
            const auto slot = natives::newEffect (kind, flStudioAccess());
            if (! slot)
                continue;
            ++seen;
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
