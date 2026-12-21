    // Round 190xm, part "dev" (see Round190xmCheck.inc). Included in the app class of Main.cpp.
    // #474: Settings › MIDI lists the raw MIDI ports when ALSA's sequencer is missing (a stand-in port list), and a port
    // can be added by hand (the "Raw MIDI port" field), refused when it is not one, and removed again.
    // #472: FPC's envelope editor edits: the enable switch, the ATT wheel, a point dragged, a point added with a right
    // click and deleted with Alt + right click, a point's menu, undo; each edit is in the channel's kit.
    void round190xmDev (Xm190Kit& kit)
    {
        using namespace lynx;
        std::function<juce::Component* (juce::Component&, const juce::String&)> findId = [&findId] (juce::Component& c, const juce::String& id) -> juce::Component* {
            if (c.getComponentID() == id)
                return &c;
            for (auto* child : c.getChildren())
                if (auto* found = findId (*child, id))
                    return found;
            return nullptr;
        };
        std::function<bool (juce::Component&, const juce::String&)> showsText = [&showsText] (juce::Component& c, const juce::String& text) {
            if (auto* l = dynamic_cast<juce::Label*> (&c); l != nullptr && l->isVisible() && l->getText().contains (text))
                return true;
            if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->isVisible() && b->getButtonText().contains (text))
                return true;
            for (auto* child : c.getChildren())
                if (child->isVisible() && showsText (*child, text))
                    return true;
            return false;
        };

        // ---- #474: raw MIDI ports in Settings › MIDI
        {
            struct Restore
            {
                ~Restore() { AudioEngine::standInRawMidi ({}, {}); }
            } restore;
            AudioEngine::standInRawMidi ([] { return std::vector<std::pair<rawmidi::Address, std::string>> { { { 1, 0, -1 }, "Armbian USB MIDI" } }; },
                                         [] { return false; });
            AudioEngine engine (false);
            const auto ports = engine.getRawMidiPorts();
            kit.check ("474 no sequencer: the raw port is listed", ports.size() == 1 && ports[0].name == "Armbian USB MIDI (raw hw:1,0)",
                       juce::String ((int) ports.size()));
            kit.check ("474 the raw port is among the input devices", engine.getMidiInputNames().contains ("Armbian USB MIDI (raw hw:1,0)"));
            auto page = makeMidiPage (engine, {}, false);
            page->setSize (760, 1100);
            Xm190Kit::settle (60);
            kit.check ("474 Settings > MIDI shows the raw port's row", showsText (*page, "Armbian USB MIDI (raw hw:1,0)"));
            auto* field = dynamic_cast<juce::TextEditor*> (findId (*page, "midi.raw.field"));
            auto* add = dynamic_cast<juce::Button*> (findId (*page, "midi.raw.add"));
            kit.check ("474 the Raw MIDI port field and its Add button", field != nullptr && add != nullptr && field->isVisible() && add->isVisible() && ! field->getBounds().isEmpty());
            if (field != nullptr && add != nullptr)
            {
                field->setText ("hw:x,0", false);
                add->onClick();
                Xm190Kit::settle (40);
                kit.check ("474 a text that is not a port is refused with a message", engine.getMidiPrefs().rawInputs.empty() && showsText (*page, "Not a raw MIDI port"));
                field->setText ("/dev/snd/midiC2D0", false);
                add->onClick();
                Xm190Kit::settle (40);
                const auto& saved = engine.getMidiPrefs().rawInputs;
                kit.check ("474 a port typed by hand is kept (as hw:2,0)", saved.size() == 1 && saved[0] == "hw:2,0", juce::String ((int) saved.size()));
                kit.check ("474 the hand-added port is listed, absent", showsText (*page, "Raw MIDI (hw:2,0)") && showsText (*page, "not connected"));
                kit.snap (*page, page->getLocalBounds().withHeight (640), "474-midi-raw");
                auto* remove = dynamic_cast<juce::Button*> (findId (*page, "midi.raw.remove.0"));
                kit.check ("474 the hand-added port has a Remove button", remove != nullptr);
                if (remove != nullptr)
                {
                    remove->onClick();
                    Xm190Kit::settle (60);
                    kit.check ("474 Remove takes it out of the list and the settings", engine.getMidiPrefs().rawInputs.empty() && ! showsText (*page, "Raw MIDI (hw:2,0)"));
                }
            }
            // with the sequencer there, only the hand-added ports are listed (unless "Always list raw MIDI ports")
            AudioEngine::standInRawMidi ([] { return std::vector<std::pair<rawmidi::Address, std::string>> { { { 1, 0, -1 }, "Armbian USB MIDI" } }; },
                                         [] { return true; });
            auto p = engine.getMidiPrefs();
            kit.check ("474 with the sequencer the raw ports are not listed by themselves", engine.getRawMidiPorts().empty());
            p.rawAlways = true;
            engine.setMidiPrefs (p, false);
            kit.check ("474 Always list raw MIDI ports lists them", engine.getRawMidiPorts().size() == 1);
            Xm190Kit::closeModals();
        }

        // ---- #472: FPC's envelope editor
        {
            AudioEngine engine (false);
            engine.editSongStructural ([] (Song& s) {
                ChannelDef c;
                c.name = "FPC";
                c.instrument = InstrumentKind::fpc;
                setFpcKit (c, fpc::emptyKit(), {});
                s.channels = { c };
            });
            engine.dispatchPendingMessages();
            const auto volumeEnv = [&engine] {
                const auto k = fpc::read (engine.getSong().channels[0].pluginState);
                return k && ! k->pads.empty() && ! k->pads[0].envelopes.empty() ? k->pads[0].envelopes[0] : fpc::Envelope();
            };
            const auto before = engine.getSong().channels[0].pluginState;
            auto editor = makeChannelSettingsPanel (engine, 0);
            editor->setSize (editor->getWidth(), editor->getHeight());
            Xm190Kit::settle (40);
            auto* graph = findId (*editor, "fpc.env.graph");
            auto* enable = findId (*editor, "fpc.env.enable");
            auto* att = dynamic_cast<juce::Slider*> (findId (*editor, "fpc.env.att"));
            kit.check ("472 the envelope editor's graph, switch and ATT / DEC / SUS / REL wheels",
                       graph != nullptr && enable != nullptr && att != nullptr && findId (*editor, "fpc.env.dec") != nullptr
                           && findId (*editor, "fpc.env.sus") != nullptr && findId (*editor, "fpc.env.rel") != nullptr);
            kit.check ("472 opening the editor changes nothing", engine.getSong().channels[0].pluginState == before);
            if (graph != nullptr && enable != nullptr && att != nullptr)
            {
                const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                const auto right = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
                enable->mouseDown (Xm190Kit::event (*enable, enable->getLocalBounds().getCentre(), left));
                enable->mouseUp (Xm190Kit::event (*enable, enable->getLocalBounds().getCentre(), {}));
                kit.check ("472 the switch turns the volume envelope on (FL writes -1)", volumeEnv().tail[1] == -1);
                att->setValue (64.0, juce::sendNotificationSync);
                kit.check ("472 the ATT wheel sets the attack scale", volumeEnv().tail[5] == 64, juce::String (volumeEnv().tail[5]));

                // the graph: FL's zoom, 3.75 px margins (as EnvGraph draws it)
                const auto scaleUi = 1.25f, unit = 57.0f * scaleUi, margin = 3.0f * scaleUi;
                const auto h = (float) graph->getHeight();
                const auto at = [&] (double t, double level) {
                    return juce::Point<float> (margin + (float) t * unit, h - margin - (float) level * (h - 2.0f * margin)).roundToInt();
                };
                const auto drag = [&] (juce::Point<int> from, juce::Point<int> to, juce::ModifierKeys mods) {
                    auto source = juce::Desktop::getInstance().getMainMouseSource();
                    const auto now = juce::Time::getCurrentTime();
                    graph->mouseDown (Xm190Kit::event (*graph, from, mods));
                    graph->mouseDrag (juce::MouseEvent (source, to.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, graph, graph, now, from.toFloat(), now, 1, true));
                    graph->mouseUp (Xm190Kit::event (*graph, to, {}));
                };
                // point 1 (0.75, 1.0) dragged right and down
                const auto p1 = at (0.75, 1.0);
                drag (p1, p1 + juce::Point<int> (36, 32), left);
                auto e = volumeEnv();
                kit.check ("472 a dragged point moves (its time and level)", e.points.size() == 4 && e.points[1].time > 1.0 && e.points[1].value < 0.9 && e.points[1].value > 0.5,
                           juce::String (e.points[1].time, 3) + " / " + juce::String (e.points[1].value, 3));
                kit.check ("472 Slide: the later points move with it", e.points[2].time == 1.5 && e.points[3].time == 0.25);
                engine.undo();
                engine.dispatchPendingMessages();
                Xm190Kit::settle (30);
                e = volumeEnv();
                kit.check ("472 undo puts the point back (the drag is one step)", e.points.size() == 4 && e.points[1].time == 0.75 && e.points[1].value == 1.0 && e.tail[5] == 64);

                // a right click on empty space adds a point there; Alt + right click deletes it
                const auto empty = at (3.0, 0.5);
                graph->mouseDown (Xm190Kit::event (*graph, empty, right));
                graph->mouseUp (Xm190Kit::event (*graph, empty, {}));
                e = volumeEnv();
                kit.check ("472 a right click adds a point", e.points.size() == 5 && std::abs (e.points[1].time + e.points[2].time + e.points[3].time + e.points[4].time - 3.0) < 0.05,
                           juce::String ((int) e.points.size()));
                graph->mouseDown (Xm190Kit::event (*graph, empty, right.withFlags (juce::ModifierKeys::altModifier)));
                graph->mouseUp (Xm190Kit::event (*graph, empty, {}));
                kit.check ("472 Alt + right click deletes it", volumeEnv().points.size() == 4);
                // a right click on a point opens FL's point menu
                const auto p2 = at (2.25, 0.5);
                graph->mouseDown (Xm190Kit::event (*graph, p2, right));
                Xm190Kit::settle (60);
                kit.snap (*editor, {}, "472-fpc-envelope");
                // (the menu's window needs a showing editor: the graph notes the menu it built — FL's PointMenu: 22 entries and headers,
                // with round 191s's Type in value...)
                const auto items = (int) graph->getProperties().getWithDefault ("lynxPointMenuItems", 0);
                kit.check ("472 a right click on a point opens its menu", items == 22 && volumeEnv().points.size() == 4, juce::String (items));
                Xm190Kit::closeModals();

                // the edited kit is what the channel plays: FPC's pads with the envelope on
                kit.check ("472 the channel keeps the edited kit",
                           engine.getSong().channels[0].pluginState != before && volumeEnv().tail[1] == -1 && volumeEnv().tail[5] == 64);
            }
            editor = nullptr;
            Xm190Kit::closeModals();
        }
    }
