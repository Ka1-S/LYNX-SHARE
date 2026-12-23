    // Round 191p (issue #544: "3x Osc UI not showing"): a new native plugin on a computer without FL Studio. Each generator
    // is made by the entry the Add menu, the Browser, the plugin picker and the quick add share (generators::entries), each
    // effect by natives::newEffect, with no installation found; its page must have its controls. Nothing here fills a state
    // in: the plugin's window gets what the add path made, as the user's does. Included in the app class.
    //   --selftest: the pages, a new 3x Osc's sound, and a project saved with a 3x Osc without a state
    //   --nofl191p <report.tsv> [name,name... [most]]: the same pages, and per plugin whether it sounds / passes audio and whether
    //   one of its controls (up to `most`, default 1) changes the sound. Run for every release

    // FL Studio is not found while this lives (as in round 190wt's text-fit gate)
    struct NoFl191p
    {
        static void set (const juce::String& value)
        {
           #if JUCE_WINDOWS
            _putenv_s ("LYNX_NO_FL", value.toRawUTF8());
           #else
            if (value.isEmpty())
                unsetenv ("LYNX_NO_FL");
            else
                setenv ("LYNX_NO_FL", value.toRawUTF8(), 1);
           #endif
            lynx::refreshFlStudioAccess();
        }
        const juce::String before = juce::SystemStats::getEnvironmentVariable ("LYNX_NO_FL", {});
        NoFl191p() { set ("1"); }
        ~NoFl191p() { set (before); }
    };

    struct Controls191p
    {
        std::vector<juce::Slider*> sliders;
        int buttons = 0, combos = 0, others = 0; // others: the page's own components (a pad grid, a wave display)
        std::vector<std::pair<juce::Component*, juce::Point<int>>> painted; // knobs a page draws itself: one point on each
    };
    static void controls191p (juce::Component& c, Controls191p& out)
    {
        if (auto* source = dynamic_cast<lynx::modring::TargetSource*> (&c))
        {
            std::vector<lynx::AutomationTarget> seen;
            for (int y = 4; y < c.getHeight(); y += 8)
                for (int x = 4; x < c.getWidth(); x += 8)
                    if (const auto target = source->modTargetAt ({ x, y }); target && std::find (seen.begin(), seen.end(), *target) == seen.end())
                    {
                        seen.push_back (*target);
                        out.painted.push_back ({ &c, { x, y } });
                    }
        }
        for (auto* child : c.getChildren())
        {
            if (! child->isVisible())
                continue;
            if (auto* slider = dynamic_cast<juce::Slider*> (child))
                out.sliders.push_back (slider);
            else if (dynamic_cast<juce::Button*> (child) != nullptr)
                ++out.buttons;
            else if (dynamic_cast<juce::ComboBox*> (child) != nullptr)
                ++out.combos;
            else
            {
                out.others += dynamic_cast<juce::Label*> (child) == nullptr ? 1 : 0;
                controls191p (*child, out);
            }
        }
    }

    // the song as an export plays it: in an engine of its own, so that nothing of an earlier render is left in it
    static std::vector<float> render191p (lynx::AudioEngine& edited, double seconds = 1.0)
    {
        lynx::AudioEngine engine (false);
        engine.setSong (lynx::Song (edited.getSong()));
        engine.dispatchPendingMessages();
        std::vector<float> out;
        lynx::AudioEngine::RenderOptions o;
        o.seconds = seconds, o.sampleRate = 44100.0;
        o.capture = [&out] (const float* l, const float* r, int n) {
            out.insert (out.end(), l, l + n);
            out.insert (out.end(), r, r + n);
        };
        engine.renderOffline (o);
        return out;
    }
    static float peak191p (const std::vector<float>& x)
    {
        float p = 0.0f;
        for (const auto v : x)
            p = std::max (p, std::abs (v));
        return p;
    }

    static lynx::Song song191p (const lynx::ChannelDef& channel, double bpm = 140.0)
    {
        lynx::Song song;
        song.bpm = bpm;
        song.mixer = lynx::Song::defaultMixer (2);
        song.channels.push_back (channel);
        song.patterns.emplace_back();
        for (const int key : { 60, 36, 48 }) // (C5, the step sequencer's key; C3, a drum kit's kick; C4, DrumSynth Live's shown key)
        {
            lynx::Note n;
            n.key = key;
            n.start = (key == 60 ? 0 : key == 36 ? 2 : 4) * lynx::ticksPerStep;
            n.length = 2 * lynx::ticksPerStep;
            song.patterns.back().notes.push_back (n);
        }
        return song;
    }

    // a press, a pull of 48 px up (or down) and the release, on a control a page draws itself
    static void pull191p (juce::Component& c, juce::Point<int> at, int dy)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        const juce::Component::SafePointer<juce::Component> safe (&c);
        const auto event = [&] (juce::Point<int> p, bool dragged) {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p.toFloat(), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c,
                                     now, at.toFloat(), now, 1, dragged);
        };
        c.mouseMove (event (at, false));
        if (safe != nullptr)
            c.mouseDown (event (at, false));
        for (int k = 1; k <= 4 && safe != nullptr; ++k)
            c.mouseDrag (event (at.translated (0, dy * k / 4), true));
        if (safe != nullptr)
            c.mouseUp (event (at.translated (0, dy), true));
        juce::PopupMenu::dismissAllActiveMenus();
    }

    // The song's one plugin: what an edit changes
    static bool samePlugin191p (const lynx::Song& a, const lynx::Song& b)
    {
        return a.channels[0] == b.channels[0] && a.mixer[1].effects == b.mixer[1].effects;
    }

    // turns up to `most` of the page's controls (JUCE sliders first, a level / filter / pitch by its name; else the knobs the
    // page draws; else, on a page that draws controls of its own, a pull on each spot of a grid until the plugin changes) and
    // renders again: true when the sound changed. `turned`: the control, "" = none that changes the plugin
    static bool turn191p (lynx::AudioEngine& engine, juce::Component& page, const std::vector<float>& before, juce::String& turned, int most = 1)
    {
        turned = {};
        std::vector<juce::String> done;
        int spot = 0; // (the grid: where the next pull goes on)
        for (int turn = 0; turn < most; ++turn)
        {
            Controls191p now; // (looked up each time: an edit may rebuild the page)
            controls191p (page, now);
            const lynx::Song was = engine.getSong();
            juce::Slider* pick = nullptr;
            double value = 0.0;
            const auto open = [&done] (juce::Slider* s) { return s->isEnabled() && std::find (done.begin(), done.end(), s->getName()) == done.end(); };
            for (const auto* word : { "vol", "level", "gain", "mix", "cutoff", "freq", "pan", "pitch", "coarse", "" })
                for (auto* s : now.sliders)
                    if (pick == nullptr && open (s) && s->getName().containsIgnoreCase (word))
                        pick = s;
            if (pick != nullptr)
            {
                done.push_back (pick->getName());
                turned = pick->getName().isNotEmpty() ? pick->getName() : juce::String ("a slider without a name");
                value = pick->getValue();
                const auto lo = pick->getMinimum(), hi = pick->getMaximum();
                pick->setValue (value - lo < hi - value ? hi : lo, juce::sendNotificationSync);
            }
            else if (turn < (int) now.painted.size())
            {
                const auto [c, at] = now.painted[(std::size_t) turn];
                pull191p (*c, at, -48);
                if (samePlugin191p (was, engine.getSong())) // (it was at its top)
                    pull191p (*c, at, 48);
                turned = "drawn knob " + juce::String (turn + 1);
            }
            else if (now.painted.empty())
            {
                int at = 0;
                turned = {};
                // (the lower rows first: the window's title and preset row are at the top)
                std::vector<juce::Component*> parts { &page };
                for (std::size_t k = 0; k < parts.size(); ++k)
                    for (auto* child : parts[k]->getChildren())
                        if (child->isVisible() && dynamic_cast<juce::Button*> (child) == nullptr && dynamic_cast<juce::ComboBox*> (child) == nullptr)
                            parts.push_back (child);
                for (auto part = parts.rbegin(); part != parts.rend() && turned.isEmpty(); ++part)
                    for (int y = (*part)->getHeight() - 12; y > 40 && turned.isEmpty(); y -= 16)
                        for (int x = 12; x < (*part)->getWidth() && turned.isEmpty(); x += 16)
                        {
                            if (at++ < spot)
                                continue;
                            spot = at;
                            if ((*part)->getComponentAt (juce::Point<int> (x, y)) != *part)
                                continue;
                            pull191p (**part, { x, y }, -48);
                            if (! samePlugin191p (was, engine.getSong()))
                                turned = "at " + juce::String (x) + "," + juce::String (y);
                        }
            }
            engine.dispatchPendingMessages();
            if (samePlugin191p (was, engine.getSong()))
                turned = turned.isEmpty() || turned.endsWithChar (')') ? turned : turned + " (the plugin did not change)";
            else if (render191p (engine) != before)
                return true;
            else if (turn + 1 < most && pick != nullptr) // (back, so that the next one is heard from the same state)
            {
                Controls191p again;
                controls191p (page, again);
                for (auto* s : again.sliders)
                    if (s->getName() == turned)
                        s->setValue (value, juce::sendNotificationSync);
                engine.dispatchPendingMessages();
            }
        }
        return false;
    }

    static juce::String nofl191pCheck (juce::String& log, const juce::File& report = {}, const juce::StringArray& only = {}, int most = 1)
    {
        using namespace lynx;
        const NoFl191p noFl;
        const auto sweep = report != juce::File();
        juce::String result = "OK", rows = "type\tname\tsliders\tdrawn\tbuttons\tlists\tother\tstate bytes\tpeak\tturned\tthe sound changed\n";
        const auto failed = [&] (const juce::String& what) { result = result == "OK" ? "ERROR " + what : result + "; " + what; };
        const auto wanted = [&only] (const juce::String& name) { return only.isEmpty() || only.contains (name, true); };
        int generatorsSeen = 0, effectsSeen = 0;

        AudioEngine lister (false);
        for (const auto& entry : generators::entries (lister))
        {
            if (entry.kind == InstrumentKind::plugin || ! wanted (entry.label))
                continue;
            const auto made = entry.make();
            if (! made)
            {
                failed (entry.label + ": listed, not made");
                continue;
            }
            ++generatorsSeen;
            AudioEngine engine (false);
            engine.setSong (song191p (*made));
            engine.dispatchPendingMessages();
            if (! hasChannelSettings (made->instrument) || made->instrument == InstrumentKind::patcher)
            {
                rows << "generator\t" << entry.label << "\t(a window of its own)\n";
                continue;
            }
            auto page = makeChannelSettingsPanel (engine, 0);
            if (page == nullptr)
            {
                failed (entry.label + ": no page");
                continue;
            }
            page->setVisible (true);
            engine.dispatchPendingMessages();
            Controls191p found;
            controls191p (*page, found);
            // (Layer and Dashboard draw their rows; every page has something to click)
            if (found.sliders.empty() && found.painted.empty() && found.buttons + found.combos + found.others == 0)
                failed (entry.label + ": its page has no controls");
            rows << "generator\t" << entry.label << "\t" << (int) found.sliders.size() << "\t" << (int) found.painted.size() << "\t" << found.buttons << "\t" << found.combos << "\t" << found.others
                 << "\t" << (int) made->pluginState.size();
            if (sweep)
            {
                const auto sound = render191p (engine);
                juce::String turned;
                const auto changed = turn191p (engine, *page, sound, turned, most);
                rows << "\t" << juce::String (peak191p (sound), 4) << "\t" << turned << "\t" << (changed ? "yes" : "no");
            }
            rows << "\n";
        }

        // (their windows are not effect editors: a sample editor, a page, a map)
        static const std::set<EffectKind> ownWindow { EffectKind::newtone, EffectKind::newtime, EffectKind::patcher, EffectKind::htmlNotebook };
        static const std::set<EffectKind> skipped { EffectKind::plugin, EffectKind::parallel, EffectKind::hardwareInsert };
        for (int k = 0; k <= (int) lastEffectKind; ++k)
        {
            const auto kind = (EffectKind) k;
            const auto name = juce::String::fromUTF8 (effectInfo (kind).name != nullptr ? effectInfo (kind).name : "?");
            if (skipped.count (kind) != 0 || ! wanted (name))
                continue;
            const auto slot = natives::newEffect (kind, flStudioAccess());
            if (! slot)
            {
                failed (name + ": not made");
                continue;
            }
            ++effectsSeen;
            ChannelDef synth;
            synth.name = "Synth";
            synth.instrument = InstrumentKind::synth;
            synth.mixerTrack = 1;
            auto song = song191p (synth);
            song.mixer[1].effects.assign (1, *slot);
            AudioEngine engine (false);
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            const bool pro = ProEditorWindows::handles (kind) && ! (kind == EffectKind::ember && slot->params[(std::size_t) mixsuite::ember::voicing] > 0.5f);
            auto editor = kind == EffectKind::facetEq ? makeFacetEqEditor (engine, 1, 0, false) : pro ? makeProEditor (engine, 1, 0, false)
                                                                                                      : makeNativeEffectEditor (engine, 1, 0, 1.0f, 0);
            if (editor == nullptr)
            {
                failed (name + ": no editor");
                continue;
            }
            editor->setVisible (true);
            engine.dispatchPendingMessages();
            Controls191p found;
            controls191p (*editor, found);
            // (an editor that draws everything itself and names no knob: a pull somewhere on it has to change the plugin)
            const auto drawn = found.sliders.empty() && found.painted.empty() && found.buttons + found.combos + found.others == 0;
            if (drawn && ! sweep && ! ownWindow.count (kind))
            {
                juce::String turned;
                turn191p (engine, *editor, {}, turned);
                if (turned.isEmpty())
                    failed (name + ": its window has no controls");
            }
            rows << "effect\t" << name << "\t" << (int) found.sliders.size() << "\t" << (int) found.painted.size() << "\t" << found.buttons << "\t" << found.combos << "\t" << found.others << "\t"
                 << (int) slot->state.size();
            if (sweep)
            {
                const auto sound = render191p (engine);
                juce::String turned;
                const auto changed = turn191p (engine, *editor, sound, turned, most);
                if (drawn && turned.isEmpty() && ! ownWindow.count (kind))
                    failed (name + ": its window has no controls");
                rows << "\t" << juce::String (peak191p (sound), 4) << "\t" << turned << "\t" << (changed ? "yes" : "no");
            }
            rows << "\n";
        }
        if (only.isEmpty() && (generatorsSeen < 60 || effectsSeen < 100))
            failed ("only " + juce::String (generatorsSeen) + " generators and " + juce::String (effectsSeen) + " effects were made");
        log << generatorsSeen << " generators, " << effectsSeen << " effects\n";

        // a new 3x Osc: its 26 controls, a sound, and a control that changes it
        if (only.isEmpty() || wanted ("3x Osc"))
        {
            const auto made = natives::makeChannel (InstrumentKind::threeosc, flStudioAccess());
            if (! made)
                return "ERROR 3x Osc: not made";
            const auto look = [&failed, &log] (const ChannelDef& def, const juce::String& what) {
                AudioEngine engine (false);
                engine.setSong (song191p (def));
                engine.dispatchPendingMessages();
                auto page = makeChannelSettingsPanel (engine, 0);
                page->setVisible (true);
                Controls191p found;
                controls191p (*page, found);
                int controls = 0; // (every parameter's slider, the ones the page draws as buttons included)
                const std::function<void (juce::Component&)> count = [&] (juce::Component& c) {
                    for (auto* child : c.getChildren())
                    {
                        controls += dynamic_cast<juce::Slider*> (child) != nullptr ? 1 : 0;
                        count (*child);
                    }
                };
                count (*page);
                if (controls != threeOscParamCount())
                    failed (what + ": " + juce::String (controls) + " of " + juce::String (threeOscParamCount()) + " controls");
                const auto sound = render191p (engine);
                juce::String turned;
                const auto changed = turn191p (engine, *page, sound, turned, 4); // (osc 2's mix alone changes nothing on two equal sines)
                if (peak191p (sound) < 0.01f || ! changed)
                    failed (what + ": peak " + juce::String (peak191p (sound), 4) + ", no control changes the sound");
                log << what << ": " << controls << " controls, " << (int) found.sliders.size() << " as knobs, peak " << juce::String (peak191p (sound), 4) << ", \"" << turned << "\" " << (changed ? "changes it\n" : "does not change it\n");
                return sound;
            };
            look (*made, "a new 3x Osc");
            // as FL Studio's own new one (its Plugin database entry): three sines, osc 2 and 3 one and two octaves down
            for (int k = 0; k < threeOscParamCount(); ++k)
                if (threeOscParam (made->pluginState, k).value_or (-9999) != (k == 6 ? 64 : k == 9 ? -12 : k == 13 ? 32 : k == 16 ? -24 : 0))
                    failed ("a new 3x Osc: parameter " + juce::String (k) + " is not FL Studio's");
            // Export to FL Studio writes that state as it is, and reads it back
            {
                flpexport::Report exported;
                const auto song = song191p (*made);
                const auto bytes = flpexport::exportFlp (song, {}, exported);
                const auto project = flp::parseProject (bytes, true);
                if (project.channels.empty() || project.channels[0].pluginName != "3x Osc" || project.channels[0].pluginState != made->pluginState.vec())
                    failed ("Export to FL Studio does not write a new 3x Osc's state");
            }
            // a preset 0.1.34 saved from a 3x Osc without a state
            {
                ChannelDef bare;
                bare.instrument = InstrumentKind::threeosc;
                const auto preset = genpresets::fromText (genpresets::toText ("Bare", bare));
                if (! preset || threeOscParam (preset->sound.pluginState, 6) != 0)
                    failed ("a preset saved from a 3x Osc without a state has no controls");
            }

            // the remote control's project edit: a 3x Osc added without a state is a new one, one already there keeps its sound
            {
                ChannelDef bare;
                bare.instrument = InstrumentKind::threeosc;
                auto song = song191p (bare);
                uids::normalize (song);
                auto added = juce::JSON::parse (ProjectFile::toJsonExact (song))["channels"][0].clone();
                added.getDynamicObject()->removeProperty ("uid");
                auto* add = new juce::DynamicObject();
                add->setProperty ("op", "add");
                add->setProperty ("path", "/channels/-");
                add->setProperty ("value", added);
                try
                {
                    const auto edited = remote_document::stage (song, juce::Array<juce::var> { juce::var (add) });
                    if (edited.channels.size() != 2 || edited.channels[1].pluginState != made->pluginState || threeOscParam (edited.channels[0].pluginState, 9) != 0)
                        failed ("a remote project edit that adds a 3x Osc without a state does not give it a new one's");
                }
                catch (const std::exception& e)
                {
                    failed ("a remote project edit that adds a 3x Osc without a state is refused: " + juce::String (e.what()));
                }
            }

            // a project saved by 0.1.34 or older with one: no state in the file. It opens with its controls and sounds as
            // it did: the engine's own start values, one sine
            ChannelDef old;
            old.name = "3x Osc";
            old.instrument = InstrumentKind::threeosc;
            for (const double bpm : { 90.0, 140.0, 174.0 })
                for (const float level : { 0.0f, -0.5f })
                {
                    auto song = song191p (old, bpm);
                    song.channels[0].misc.levels.modX = level, song.channels[0].misc.levels.modY = -level;
                    juce::String error;
                    const auto opened = ProjectFile::fromJson (ProjectFile::toJson (song), error);
                    if (! opened)
                        return "ERROR the old project did not open (" + error + ")";
                    AudioEngine was (false), is (false);
                    was.setSong (song);
                    is.setSong (*opened);
                    was.dispatchPendingMessages();
                    is.dispatchPendingMessages();
                    const auto a = render191p (was, 2.0), b = render191p (is, 2.0);
                    if (peak191p (a) < 0.01f || a != b)
                        failed ("an old project's 3x Osc sounds different at " + juce::String (bpm) + " bpm, Mod X " + juce::String (level) + " (peaks "
                                + juce::String (peak191p (a), 4) + " / " + juce::String (peak191p (b), 4) + ")");
                    if (level == 0.0f && bpm == 140.0)
                        look (opened->channels[0], "an old project's 3x Osc");
                }
        }
        if (sweep && ! report.replaceWithText (rows))
            failed ("the report was not written");
        return result;
    }
