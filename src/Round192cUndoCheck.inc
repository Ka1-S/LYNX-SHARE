    // Round 192c (0.1.36), a fault of 0.1.35.1: 3x Osc, FL Keys, Harmor and Sytrus have no parameter table, and their page
    // did not read the channel's state again: after Ctrl+Z the project was back at the value before, the open page's knob was
    // not. Here a page that stays open has to show, after every step, what a page opened at that moment shows: undo, redo, a
    // preset loaded elsewhere, a turned knob whose undo comes after an automation clip's. All instruments for undo and redo;
    // the four with everything, on every page of theirs. --round192cundotest <report> runs it alone; --selftest runs it too.
    static juce::Component* knobPage192cu (juce::Component& c)
    {
        if (dynamic_cast<lynx::demo::ParamSource*> (&c) != nullptr)
            return &c;
        for (auto* child : c.getChildren())
            if (auto* found = knobPage192cu (*child))
                return found;
        return nullptr;
    }

    // The sound that goes with it: a note played live through the channel, its page open; a knob that is heard turned, then
    // undone and redone. Three levels tell it (a phase that starts at random makes no two notes the same to the sample)
    juce::String undoSound192c (const lynx::ChannelDef& channel, juce::String& told)
    {
        using namespace lynx;
        AutoLiveDevice device;
        AudioEngine engine (true, -1, false, true);
        Song song;
        song.mixer = Song::defaultMixer (2);
        song.channels.push_back (channel);
        song.patterns.emplace_back();
        engine.setSong (std::move (song));
        auto& callback = engine.deviceCallback();
        callback.audioDeviceAboutToStart (&device);
        std::vector<float> l (512), r (512);
        float* outs[] = { l.data(), r.data() };
        juce::AudioIODeviceCallbackContext context;
        const auto play = [&] (int blocks) {
            double sum = 0.0;
            for (int k = 0; k < blocks; ++k)
            {
                callback.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                engine.dispatchPendingMessages();
                for (const auto v : l)
                    sum += (double) v * v;
            }
            return std::sqrt (sum / (512.0 * blocks));
        };
        const auto level = [&] {
            for (int k = 0; k < 40 && play (8) > 1.0e-6; ++k) {} // (what sounded before fades)
            engine.sendLiveNote (0, 60, 0.78f, true);
            const auto now = play (48);
            engine.sendLiveNote (0, 60, 0.0f, false);
            play (4);
            return now;
        };
        juce::String result;
        {
            auto frame = makeChannelFrame (engine, 0, 0);
            frame->setVisible (true);
            auto* page = knobPage192cu (*frame);
            const auto before = level();
            juce::Slider* heard = nullptr;
            double turned = 0.0;
            int tried = 0;
            if (page != nullptr && before > 1.0e-5)
                for (auto* child : page->getChildren())
                    if (auto* k = dynamic_cast<juce::Slider*> (child); k != nullptr && k->isVisible() && k->getName().isNotEmpty() && heard == nullptr && tried < 24)
                    {
                        ++tried;
                        const auto was = k->getValue();
                        k->setValue (was - k->getMinimum() < 0.5 * (k->getMaximum() - k->getMinimum()) ? k->getMaximum() : k->getMinimum(), juce::sendNotificationSync);
                        if (k->getValue() == was)
                            continue;
                        turned = level();
                        if (turned < 0.6 * before || turned > 1.6 * before)
                            heard = k;
                        else
                            engine.undo(), engine.dispatchPendingMessages();
                    }
            if (heard == nullptr)
                result = "no knob is heard (" + juce::String (before, 5) + ", " + juce::String (tried) + " tried)";
            else
            {
                engine.undo();
                const auto undone = level();
                engine.redo();
                const auto redone = level();
                const auto apart = std::abs (turned - before);
                told << heard->getName() << ": " << juce::String (before, 4) << ", turned " << juce::String (turned, 4) << ", undone " << juce::String (undone, 4) << ", redone " << juce::String (redone, 4);
                if (std::abs (undone - before) > 0.2 * apart || std::abs (redone - turned) > 0.2 * apart)
                    result = "the sound does not follow (" + told + ")";
            }
        }
        callback.audioDeviceStopped();
        return result;
    }

    juce::String round192cUndoCheck (juce::String& log)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::StringArray bad;
        int pages = 0, turned = 0, values = 0, four = 0;
        AudioEngine lister (false);
        for (const auto& entry : generators::entries (lister))
        {
            if (entry.kind == InstrumentKind::plugin)
                continue;
            const auto channel = entry.make();
            if (! channel || ! hasChannelSettings (channel->instrument) || channel->instrument == InstrumentKind::patcher)
                continue;
            const auto kind = channel->instrument;
            AudioEngine engine (false);
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels.push_back (*channel);
            song.patterns.emplace_back();
            engine.setSong (std::move (song));
            const auto dispatch = [&engine] {
                engine.dispatchPendingMessages();
               #if JUCE_MAC
                lynx::macpump::deliverQueued();
               #else
                for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #endif
                engine.dispatchPendingMessages();
            };
            dispatch();
            auto frame = makeChannelFrame (engine, 0, 0);
            frame->setVisible (true);
            auto* page = knobPage192cu (*frame);
            if (page == nullptr)
                continue;
            const auto knobsOf = [] (juce::Component& p) {
                std::vector<juce::Slider*> found;
                for (auto* child : p.getChildren())
                    if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getName().isNotEmpty())
                        found.push_back (slider);
                return found;
            };
            const auto knobs = knobsOf (*page);
            if (knobs.empty())
                continue;
            ++pages;
            // the open page against one opened now: every knob of it, hidden ones too (switches read them)
            const auto same = [&] (const juce::String& when) {
                dispatch();
                auto fresh = makeChannelFrame (engine, 0, 0);
                auto* other = knobPage192cu (*fresh);
                const auto now = other != nullptr ? knobsOf (*other) : std::vector<juce::Slider*>();
                juce::StringArray off;
                if (now.size() != knobs.size())
                    off.add (juce::String ((int) now.size()) + " knobs on a new page, " + juce::String ((int) knobs.size()) + " on the open one");
                else
                    for (std::size_t i = 0; i < knobs.size(); ++i)
                        if (++values; std::abs (knobs[i]->getValue() - now[i]->getValue()) > 1.0e-4 * (knobs[i]->getMaximum() - knobs[i]->getMinimum()))
                            off.add (knobs[i]->getName() + " " + juce::String (knobs[i]->getValue()) + " for " + juce::String (now[i]->getValue()));
                if (! off.isEmpty())
                {
                    bad.add (juce::String (entry.label) + ", " + when + ": " + off.joinIntoString (", ", 0, 4) + (off.size() > 4 ? " and " + juce::String (off.size() - 4) + " more" : juce::String()));
                    log << "     " << bad[bad.size() - 1] << "\n";
                }
            };
            const auto turn = [&] (juce::Slider& k) {
                const auto low = k.getMinimum(), high = k.getMaximum(), before = k.getValue();
                k.setValue (before - low < 0.5 * (high - low) ? high : low, juce::sendNotificationSync);
                ++turned;
                dispatch();
                return k.getValue() != before;
            };
            const auto state = [&] { return std::make_pair (std::vector<std::uint8_t> (engine.getSong().channels[0].pluginState), engine.getSong().channels[0].modelParams); };
            const bool noTable = modelparams::tableOf (kind) == nullptr;
            const bool own = kind == InstrumentKind::threeosc || kind == InstrumentKind::flkeys || kind == InstrumentKind::harmor || kind == InstrumentKind::sytrus;
            four += own ? 1 : 0;
            same ("opened");
            // a knob turned, undone and redone: three of them, the four instruments' every seventh and at least eight
            const auto step = juce::jmax (std::size_t { 1 }, juce::jmin (own ? std::size_t { 7 } : knobs.size(), knobs.size() / (own ? 8 : 3)));
            for (std::size_t i = 0; i < knobs.size(); i += step)
            {
                const auto name = knobs[i]->getName();
                const auto was = knobs[i]->getValue();
                const auto stateWas = state();
                if (! turn (*knobs[i]) || state() == stateWas)
                    continue; // (a control that the page keeps to itself, or one that only follows another)
                const auto set = knobs[i]->getValue();
                const auto stateSet = state();
                engine.undo();
                same ("undo of " + name);
                if (own && std::abs (knobs[i]->getValue() - was) > 1.0e-4 * (knobs[i]->getMaximum() - knobs[i]->getMinimum()))
                    bad.add (juce::String (entry.label) + ": " + name + " shows " + juce::String (knobs[i]->getValue()) + " after undo, " + juce::String (was) + " before the turn");
                engine.redo();
                same ("redo of " + name);
                if (own && (knobs[i]->getValue() != set || state() != stateSet))
                    bad.add (juce::String (entry.label) + ": " + name + " shows " + juce::String (knobs[i]->getValue()) + " after redo, " + juce::String (set) + " was set");
            }
            if (! own)
            {
                log << "     " << entry.label << (noTable ? " (no parameter table)" : "") << ": " << (int) knobs.size() << " knobs\n";
                continue;
            }
            // a preset loaded elsewhere (the Browser, another window): the state as it is now, changed knobs and all, put on a
            // channel that is back at its start; then undone and redone
            const auto preset = engine.getSong().channels[0];
            engine.editSong ([&] (Song& s) { s.channels[0] = *channel; });
            same ("the first state loaded");
            engine.editSong ([&] (Song& s) { s.channels[0] = preset, s.channels[0].name = "Preset 192c"; });
            same ("a preset loaded");
            if (state() != std::make_pair (std::vector<std::uint8_t> (preset.pluginState), preset.modelParams))
                bad.add (juce::String (entry.label) + ": looking at a preset changed it");
            engine.undo();
            same ("undo of a preset");
            engine.redo();
            same ("redo of a preset");
            // (these four's knobs have no automation of their own: the channel's volume has the clip here.) A knob turned, an
            // automation clip added, played and undone: the knob stays turned; the next undo takes it back
            const auto before = knobs.front()->getValue();
            turn (*knobs.front());
            const auto set = knobs.front()->getValue();
            engine.editSong ([] (Song& s) {
                Automation a;
                a.target = { AutomationTargetKind::channelVolume, 0, 0, 0 };
                a.points.clear();
                for (const std::int64_t tick : { std::int64_t { 0 }, std::int64_t { 96000 } })
                {
                    AutomationPoint point;
                    point.tick = tick, point.value = tick == 0 ? 0.2f : 0.9f;
                    a.points.push_back (point);
                }
                s.automations.push_back (a);
                Clip clip;
                clip.kind = ClipKind::automation;
                clip.automation = (int) s.automations.size() - 1;
                clip.start = 0, clip.length = 96000;
                s.playlist.push_back (clip);
                s.mode = PlayMode::song;
            });
            same ("an automation clip added");
            engine.play();
            for (int i = 0; i < 20; ++i, juce::Thread::sleep (5))
                dispatch();
            same ("the automation playing");
            engine.stop();
            engine.undo();
            same ("undo of the automation");
            if (knobs.front()->getValue() != set)
                bad.add (juce::String (entry.label) + ": undo of the automation took " + knobs.front()->getName() + " with it");
            engine.undo();
            same ("undo of the knob after it");
            if (knobs.front()->getValue() != before)
                bad.add (juce::String (entry.label) + ": " + knobs.front()->getName() + " stays at " + juce::String (knobs.front()->getValue()) + " after both undos");
            juce::String heard;
            if (const auto silent = undoSound192c (*channel, heard); silent.isNotEmpty())
                bad.add (juce::String (entry.label) + ": " + silent);
            log << "     " << entry.label << " heard, " << heard << "\n";
            // what a following page costs: one changed state read again (told)
            const auto start = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 20; ++i)
            {
                if (i % 2 == 0) engine.redo(); else engine.undo();
                engine.dispatchPendingMessages();
            }
            log << "     " << entry.label << ": " << (int) knobs.size() << " knobs; an undo with its page open takes " << juce::String ((juce::Time::getMillisecondCounterHiRes() - start) / 20.0, 2) << " ms";
            const auto& k = *knobs.front();
            const auto startTurn = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 40; ++i)
            {
                knobs.front()->setValue (i % 2 == 0 ? k.getMinimum() : k.getMaximum(), juce::sendNotificationSync);
                engine.dispatchPendingMessages();
            }
            log << ", a step of a turned knob " << juce::String ((juce::Time::getMillisecondCounterHiRes() - startTurn) / 40.0, 2) << " ms\n";
        }
        const bool ok = bad.isEmpty() && pages >= 30 && four == 4 && turned >= 100;
        log << (ok ? "ok   " : "FAIL ") << pages << " pages (" << four << " of 3x Osc, FL Keys, Harmor, Sytrus), " << turned << " turns, " << values
            << " values as a page opened at that moment shows them [" << bad.joinIntoString ("; ") << "]\n";
        return ok ? "OK" : "ERROR an open page does not follow: " + juce::StringArray (bad.begin(), juce::jmin (6, bad.size())).joinIntoString ("; ");
    }
