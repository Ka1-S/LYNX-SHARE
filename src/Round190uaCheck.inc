    // Round 190ua (issue #370, esiowry; FL 2026 live check 12-02, /mnt/e/lynx-work/slotdrag370_190ua/raw): an effect dragged
    // from a mixer slot onto another insert is copied there (core/SlotCopy.h, ui/SlotCopyDrag.h). FL's way: the slot ▸ menu's
    // "Save preset as..." dragged onto a strip (the first free slot; every layout, the Master and the source's own insert
    // too) or onto a slot of the Effects panel (empty: there; filled: replaced); a full insert: FL's error box. The plugin's
    // state and the slot's name travel, the slot's mix and LED start at their defaults; one undo step named as FL's History.
    // LYNX extra "mixer.slotDragCopy": a slot's name dragged out of the panel copies it exactly. With plugin files
    // (--round190uatest only): a hosted VST3 / CLAP whose running state differs from the saved one, in-process and in a
    // separate process, is copied with its running state. Through the real components, off screen; no window is opened.
    // Included in the app class of Main.cpp; --round190uatest <report> [<shot prefix>] [--plugin <file>]... and --selftest
    // "round190ua".
    juce::String round190uaCheck (juce::String& log, const juce::String& shots = {}, const juce::StringArray& pluginFiles = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        juce::ignoreUnused (shots, pluginFiles);
        log << "the UI part skipped on this platform (the check pumps the message queue)\n";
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
        const auto modalText = [] {
            juce::String text;
            if (auto* modal = juce::Component::getCurrentlyModalComponent())
                text = modal->getName() + " | " + slotdrag::lastMessage();
            return text;
        };
        const auto closeModals = [&settle] {
            for (int k = 0; k < 20; ++k)
                if (auto* modal = juce::Component::getCurrentlyModalComponent())
                    modal->exitModalState (0);
            juce::PopupMenu::dismissAllActiveMenus();
            settle (50);
        };
        const auto shotScale = (float) juce::jlimit (1.0, 3.0, juce::SystemStats::getEnvironmentVariable ("LYNX_SHOT_SCALE", "1").getDoubleValue());
        const auto shotSuffix = juce::SystemStats::getEnvironmentVariable ("LYNX_SHOT_SUFFIX", "");
        const auto shoot = [&] (juce::Component& c, juce::Rectangle<int> area, const juce::String& name) {
            if (shots.isEmpty() || area.isEmpty())
                return;
            const auto picture = c.createComponentSnapshot (area, true, shotScale);
            const juce::File file (shots + "-" + name + shotSuffix + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat().writeImageToStream (picture, stream);
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        // (rollup 0.1.33 batch 5: the Windows --selftest's flaky "the track selected" items. FL's Auto select linked modules
        // (MainComponent's linked-window focus handler) selects the mixer track of a channel / effect window that gets the focus.
        // A plugin or channel window left open by an earlier self-test item got its focus event from Windows during this check's
        // settles and selected its track in this check's mixer: the selection fell back to that track (0 in the reports). The
        // check turns the linking off while it runs; the handler logs in test mode which window moved the selection.)
        const juce::ScopedValueSetter<bool> noLinkedSelect (ChannelRackComponent::autoSelectLinked, false);
        const juce::ScopedValueSetter<bool> noGhost (slotdrag::noGhost(), true);
        const auto extraBefore = slotdragcopy::enabled();
        const auto mixerLayoutBefore = MixerStrips::layout;

        AudioEngine offline (false);
        {
            auto s = Song::makeDefault();
            s.mixer = Song::defaultMixer (5);
            auto delay = makeEffectSlot (EffectKind::delay);
            delay.params[0] = 0.31f;
            delay.mix = 0.42f;
            delay.enabled = false;
            delay.title = "My Delay";
            s.mixer[1].effects.push_back (delay);
            s.mixer[1].name = "Vox";
            s.mixer[1].volume = 0.5f;
            s.mixer[1].pan = -0.3f;
            s.mixer[1].colour = 0xff20c040;
            s.mixer[1].eq.gainDb[0] = 4.0f;
            s.mixer[2].toMaster = false; // (insert 2's routing: a state never brings or takes it)
            auto eq = makeEffectSlot (EffectKind::eq);
            eq.row = 1;
            auto comp = makeEffectSlot (EffectKind::compressor);
            comp.row = 3;
            s.mixer[2].effects.push_back (eq);
            s.mixer[2].effects.push_back (comp);
            for (int row = 0; row < flEffectSlots; ++row) // insert 4: FL's 10 slots full
            {
                auto e = makeEffectSlot (EffectKind::eq);
                e.row = row;
                s.mixer[4].effects.push_back (e);
            }
            offline.setSong (std::move (s));
        }
        MainComponent mainUi (offline, false);
        mainUi.setSize (1600, 900);
        mainUi.setVisible (true); // (not on the desktop: only so that its points find its components, as the drag finds them)
        closeModals();
        mainUi.selectTabForSnapshot (3);
        settle (60);
        auto& mixer = mainUi.getMixerForSnapshot();
        auto& strips = mixer.getStripsForSnapshot();
        auto& panel = mixer.getEffectsForSnapshot();
        strips.setLayout (mixerlayout::Layout::wide);
        settle (40);
        const auto flName = [&offline] {
            const auto label = offline.getHistoryLabel (offline.getHistoryPosition());
            return juce::String (undonames::inLayout (label.action, label.actionArg, layoutstyle::Style::pattern, false));
        };
        const auto effectsOf = [&offline] (int t) { return (int) offline.getSong().mixer[(std::size_t) t].effects.size(); };
        const auto atRow = [&offline] (int t, int row) -> const EffectSlot* {
            const auto& fx = offline.getSong().mixer[(std::size_t) t].effects;
            const auto i = mixerops::effectAtRow (fx, row);
            return i >= 0 ? &fx[(std::size_t) i] : nullptr;
        };
        // a drop at a point of a component in the main window, found as the drag finds it (the Target under the point)
        const auto dropOn = [&] (juce::Component& c, juce::Point<int> p, const slotdrag::Payload& payload) -> slotdrag::Target* {
            juce::Point<int> local;
            auto* root = c.getTopLevelComponent(); // (the main window, or the Mixer's own window when it is detached)
            auto* target = slotdrag::targetIn (*root, root->getLocalPoint (&c, p), local);
            if (target != nullptr)
                target->slotDropped (payload, local);
            settle (40);
            return target;
        };
        const auto stripPoint = [&strips] (int t) { return juce::Point<int> (strips.stripLeft (t) + strips.widthOf (t) / 2, strips.getHeight() / 3); };

        // ---- FL's draggable item in the slot ▸ menu
        mixer.selectTrack (1);
        settle (30);
        {
            auto menu = mixer.slotMenuForSnapshot (0);
            juce::PopupMenu::CustomComponent* item = nullptr;
            bool enabled = false;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().text == tr ("Save preset as..."))
                {
                    item = slotdrag::menuItemComponent (it.getItem());
                    enabled = it.getItem().isEnabled;
                }
            check ("the slot menu's \"Save preset as...\" is a drag source, enabled for a built-in effect (FL raw f07c)", item != nullptr && enabled);
            if (shots.isNotEmpty())
            {
                const auto picture = columnMenuImage (menu);
                const juce::File file (shots + "-slot-menu" + shotSuffix + ".png");
                file.deleteFile();
                juce::FileOutputStream stream (file);
                juce::PNGImageFormat().writeImageToStream (picture, stream);
            }
            if (item != nullptr)
            {
                item->setSize (220, theme::menus::itemHeight());

                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                const juce::MouseEvent e (source, { 60.0f, 10.0f }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          item, item, now, { 20.0f, 10.0f }, now, 1, true);
                item->mouseDrag (e);
                check ("dragging it starts the copy drag (FL: the menu closes, its ghost follows the mouse)", slotdrag::active());
                if (shots.isNotEmpty() && slotdrag::lastGhost().isValid())
                {
                    const juce::File file (shots + "-ghost" + shotSuffix + ".png");
                    file.deleteFile();
                    juce::FileOutputStream stream (file);
                    juce::PNGImageFormat().writeImageToStream (slotdrag::lastGhost(), stream);
                }
                slotdrag::cancel();
                closeModals();
                check ("Escape / cancel ends it", ! slotdrag::active());
            }
        }

        const auto payload = slotdrag::payloadFor (offline, 1, 0, slotcopy::Mode::flPreset);
        check ("the payload names the effect (the hint bar's \"Dragging My Delay\")", payload && payload->name == "My Delay");
        if (! payload)
            return result;

        // ---- onto a strip: the first free slot, FL's History name, the insert selected, the source kept
        {
            auto* target = dropOn (strips, stripPoint (3), *payload);
            const auto* copy = atRow (3, 0);
            juce::String hit;
            {
                auto* root = strips.getTopLevelComponent();
                const auto at = root->getLocalPoint (&strips, stripPoint (3));
                for (auto* c = root->getComponentAt (at); c != nullptr && hit.length() < 300; c = c->getParentComponent())
                    hit << typeid (*c).name() << "<";
                hit << " root " << typeid (*root).name() << (root == &mainUi ? " (main)" : "") << " at " << at.toString() << " strips " << root->getLocalArea (&strips, strips.getLocalBounds()).toString()
                    << " showing " << (int) strips.isShowing() << " visible " << (int) strips.isVisible();
            }
            check ("a drop on strip 3 finds the strips", target == static_cast<slotdrag::Target*> (&strips), hit);
            check ("the copy lands in insert 3's first free slot", copy != nullptr && copy->kind == EffectKind::delay && effectsOf (3) == 1);
            check ("FL's preset: the state and the name travel, the mix and the LED start at their defaults (FL raw f23)",
                   copy != nullptr && copy->params[0] == 0.31f && copy->title == "My Delay" && copy->mix == 1.0f && copy->enabled,
                   copy != nullptr ? juce::String (copy->mix) + " " + juce::String ((int) copy->enabled) : juce::String());
            check ("one undo step, FL's name \"insert effect plugin\" (raw f08h)", flName() == "insert effect plugin", flName());
            check ("the target insert is selected (FL)", strips.getSelectedTrack() == 3, juce::String (strips.getSelectedTrack()));
            const auto& src = offline.getSong().mixer[1].effects;
            check ("the source stays as it was (FL copies)", src.size() == 1u && src[0].mix == 0.42f && ! src[0].enabled);
            const auto historyAfter = offline.getHistoryPosition();
            offline.undo();
            settle (30);
            check ("undo removes the copy in one step", effectsOf (3) == 0 && offline.getHistoryPosition() == historyAfter - 1);
            offline.redo();
            settle (30);
            check ("redo brings it back", effectsOf (3) == 1);
            juce::String error;
            const auto back = ProjectFile::fromJson (ProjectFile::toJson (offline.getSong()), error);
            check ("the copy is saved and read back", back && back->mixer[3].effects.size() == 1u && back->mixer[3].effects[0].title == "My Delay"
                                                          && back->mixer[3].effects[0].params[0] == 0.31f, error);
            if (shots.isNotEmpty())
                shoot (mainUi, mainUi.getLocalArea (&mixer, mixer.getLocalBounds()), "after-strip-drop");
        }

        // ---- onto the Effects panel: an empty slot takes it there, a filled one is replaced
        mixer.selectTrack (2);
        settle (40);
        {
            auto* target = dropOn (panel, panel.slotBoundsForCheck (2).getCentre(), *payload);
            const auto* copy = atRow (2, 2);
            check ("a drop on the panel's slot 3 finds the panel", target == static_cast<slotdrag::Target*> (&panel));
            check ("an empty slot takes the copy there (FL raw f11)", copy != nullptr && copy->kind == EffectKind::delay && effectsOf (2) == 3);
            check ("... named \"insert effect plugin\"", flName() == "insert effect plugin", flName());
            dropOn (panel, panel.slotBoundsForCheck (1).getCentre(), *payload);
            const auto* replaced = atRow (2, 1);
            check ("a filled slot is replaced (FL raw f12)", replaced != nullptr && replaced->kind == EffectKind::delay && effectsOf (2) == 3);
            check ("... named \"replace effect plugin\" (raw f12h)", flName() == "replace effect plugin", flName());
            check ("the compressor further down kept its row", atRow (2, 3) != nullptr && atRow (2, 3)->kind == EffectKind::compressor);
            if (shots.isNotEmpty())
                shoot (panel, panel.getLocalBounds().withHeight (juce::jmin (panel.getHeight(), panel.slotBoundsForCheck (9).getBottom() + 8)), "panel-replace");
        }

        // ---- the source's own strip and the Master
        {
            dropOn (strips, stripPoint (1), *payload);
            check ("onto its own strip: a second copy in its first free slot (FL raw f14)", effectsOf (1) == 2 && atRow (1, 1) != nullptr
                                                                                              && atRow (1, 1)->kind == EffectKind::delay);
            dropOn (strips, stripPoint (0), *payload);
            check ("onto the Master: its first free slot (FL raw f15)", effectsOf (0) == 1 && atRow (0, 0) != nullptr && atRow (0, 0)->kind == EffectKind::delay);
        }

        // ---- a full insert: FL's error box, nothing changes, no undo step
        {
            closeModals();
            const auto history = offline.getHistoryPosition();
            const auto before = offline.getSong().mixer[4];
            dropOn (strips, stripPoint (4), *payload);
            const auto text = modalText();
            if (auto* modal = juce::Component::getCurrentlyModalComponent(); modal != nullptr && shots.isNotEmpty())
                shoot (*modal, modal->getLocalBounds(), "error-box");
            check ("a full insert: FL's \"There are no available effect slots on the mixer track.\" (raw f17e)",
                   text.contains (tr ("There are no available effect slots on the mixer track.")), text);
            closeModals();
            check ("... nothing changes, no History step (FL adds an empty one)", offline.getSong().mixer[4] == before && offline.getHistoryPosition() == history);
            check ("no window left open", juce::Component::getCurrentlyModalComponent() == nullptr);
        }

        // ---- every mixer layout: a drop anywhere on a strip (Extra large's slot names too) copies into it
        {
            juce::String bad;
            for (int l = 0; l < mixerlayout::layoutCount; ++l)
            {
                strips.setLayout ((mixerlayout::Layout) l);
                settle (30);
                const auto before = effectsOf (3);
                const auto list = strips.insertsAreaForSnapshot (3);
                const auto p = ! list.isEmpty() ? list.getCentre() : stripPoint (3);
                dropOn (strips, p, *payload);
                if (effectsOf (3) != before + 1)
                    bad << l << " ";
                offline.undo();
                settle (20);
            }
            check ("all 8 FL mixer layouts take the drop", bad.isEmpty(), bad);
            strips.setLayout (mixerlayout::Layout::extraLarge);
            settle (30);
            if (shots.isNotEmpty())
                shoot (mainUi, mainUi.getLocalArea (&mixer, mixer.getLocalBounds()), "extra-large");
            strips.setLayout (mixerlayout::Layout::wide);
            settle (30);
        }

        // ---- FL's insert menu › File › "Save mixer track state as..." dragged onto another track (live 12-02, raw m04 / m05 /
        // m06): the whole state replaces the target's (effects, level, pan, EQ, name, colour), the routing stays, the
        // target is selected, History "Load mixer state"; undo: one step
        {
            strips.setLayout (mixerlayout::Layout::wide);
            settle (30);
            auto menu = strips.buildMenu (1);
            juce::PopupMenu::CustomComponent* item = nullptr;
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (it.getItem().text.upToFirstOccurrenceOf ("\t", false, false) == tr ("Save mixer track state as..."))
                    item = slotdrag::menuItemComponent (it.getItem());
            check ("the insert menu's File › \"Save mixer track state as...\" is a drag source (FL, the issue's picture)", item != nullptr);
            bool tree = false;
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                tree = tree || (it.getItem().text == tr ("Tree display") && ! it.getItem().isEnabled && it.getItem().isTicked);
            check ("... and File ends with FL's \"Tree display\" (ticked, greyed: LYNX lists the states flat)", tree);
            if (shots.isNotEmpty())
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    if (it.getItem().text == tr ("File") && it.getItem().subMenu != nullptr)
                    {
                        const juce::File file (shots + "-file-menu" + shotSuffix + ".png");
                        file.deleteFile();
                        juce::FileOutputStream stream (file);
                        juce::PNGImageFormat().writeImageToStream (columnMenuImage (*it.getItem().subMenu), stream);
                    }
            const auto whole = slotdrag::trackPayloadFor (offline, 1);
            check ("the track's payload names it (\"Dragging Vox\")", whole && whole->wholeTrack && whole->name == "Vox");
            if (whole)
            {
                const auto before = offline.getSong().mixer[2];
                dropOn (strips, stripPoint (2), *whole);
                const auto to = offline.getSong().mixer[2];   // (copies: an edit replaces the song's mixer)
                const auto from = offline.getSong().mixer[1];
                bool same = to.effects.size() == from.effects.size();
                for (std::size_t k = 0; same && k < to.effects.size(); ++k)
                    same = to.effects[k].kind == from.effects[k].kind && to.effects[k].mix == from.effects[k].mix && to.effects[k].enabled == from.effects[k].enabled
                           && to.effects[k].instance.id != from.effects[k].instance.id;
                check ("dropped on strip 2: its effects replaced by the source's, as they are (FL raw m05z)", same,
                       juce::String ((int) to.effects.size()) + " vs " + juce::String ((int) from.effects.size()) + " (had " + juce::String ((int) before.effects.size()) + ")");
                check ("... its level, pan, EQ, name and colour too (FL raw m04z: \"Main Vox\", green, the fader)",
                       to.volume == 0.5f && to.pan == -0.3f && to.eq.gainDb[0] == 4.0f && to.name == "Vox" && to.colour == 0xff20c040u);
                check ("... its routing stays", ! to.toMaster);
                check ("... History \"load mixer state\" (raw m04z), the track selected", flName() == "load mixer state" && strips.getSelectedTrack() == 2, flName());
                if (shots.isNotEmpty())
                    shoot (mainUi, mainUi.getLocalArea (&mixer, mixer.getLocalBounds()), "after-track-drop");
                offline.undo();
                settle (30);
                check ("undo: the track as it was, in one step", offline.getSong().mixer[2] == before);
                mixer.selectTrack (3);
                settle (30);
                // (rollup 0.1.33: inside the Windows --selftest a message left by an earlier item selected another track again during
                // the settle, so the panel showed track 0 and took the drop. The selection is made again until it holds, logged.)
                for (int k = 0; k < 5 && strips.getSelectedTrack() != 3; ++k)
                {
                    log << "info: the selection moved to " << strips.getSelectedTrack() << " during the settle; track 3 selected again\n";
                    mixer.selectTrack (3);
                    settle (30);
                }
                check ("the Effects panel shows track 3 before the drop", strips.getSelectedTrack() == 3, juce::String (strips.getSelectedTrack()));
                auto* hitPanel = dropOn (panel, panel.slotBoundsForCheck (0).getCentre(), *whole); // (the first slot: always in view)
                check ("dropped on the Effects panel: onto the panel's track (FL raw m07z)", offline.getSong().mixer[3].name == "Vox"
                                                                                                && offline.getSong().mixer[3].effects.size() == offline.getSong().mixer[1].effects.size(),
                       juce::String (hitPanel == static_cast<slotdrag::Target*> (&panel) ? "the panel" : hitPanel == static_cast<slotdrag::Target*> (&strips) ? "the strips" : hitPanel != nullptr ? "another target" : "no target")
                           + ", selected " + juce::String (strips.getSelectedTrack()) + ", slot " + panel.slotBoundsForCheck (0).toString() + ", names "
                           + juce::String::fromUTF8 (offline.getSong().mixer[2].name.c_str()) + " / " + juce::String::fromUTF8 (offline.getSong().mixer[3].name.c_str()));
                offline.undo();
                settle (30);
            }
        }

        // ---- the LYNX extra: a slot's name dragged out of the panel (exact copy); off: the panel's reorder as before
        {
            mixer.selectTrack (1);
            settle (30);
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto name = panel.slotBoundsForCheck (0).getCentre();
            const auto drag = [&] (juce::Point<int> to) {
                const auto now = juce::Time::getCurrentTime();
                const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
                const juce::MouseEvent down (source, name.toFloat(), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &panel, &panel, now, name.toFloat(), now, 1, false);
                const juce::MouseEvent move (source, to.toFloat(), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &panel, &panel, now, name.toFloat(), now, 1, true);
                const juce::MouseEvent up (source, to.toFloat(), juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &panel, &panel, now, name.toFloat(), now, 1, true);
                panel.mouseDown (down);
                panel.mouseDrag (move);
                const auto started = slotdrag::active();
                slotdrag::cancel();
                panel.mouseUp (up);
                settle (30);
                return started;
            };
            slotdragcopy::enabled() = true;
            const auto count = effectsOf (1);
            check ("extra on: the name dragged out of the panel starts the copy drag", drag ({ -40, name.y }) && effectsOf (1) == count);
            slotdragcopy::enabled() = false;
            check ("extra off: no copy drag (FL does nothing there)", ! drag ({ -40, name.y }));
            slotdragcopy::enabled() = extraBefore;
            const auto exact = slotdrag::payloadFor (offline, 1, 0, slotcopy::Mode::exact);
            const auto done = exact ? slotdrag::apply (*exact, 3, -1) : slotcopy::Result {};
            settle (30);
            const auto* copy = done.index >= 0 ? &offline.getSong().mixer[3].effects[(std::size_t) done.index] : nullptr;
            check ("the extra's copy keeps the slot exactly (mix 42 %, LED off)", copy != nullptr && copy->mix == 0.42f && ! copy->enabled,
                   copy != nullptr ? juce::String (copy->mix) : juce::String());
        }
        closeModals();
        strips.setLayout (mixerLayoutBefore);
        slotdragcopy::enabled() = extraBefore;

        // ---- hosted plugins (VST3 / CLAP), in-process and in a separate process: the running state travels
        for (const auto& file : pluginFiles)
            for (const auto mode : { SandboxMode::inProcess, SandboxMode::perPlugin })
            {
                const auto tag = juce::File (file).getFileName() + (mode == SandboxMode::inProcess ? " (in-process)" : " (separate process)");
                setPluginSandboxAlerts (false);
                const auto modeBefore = pluginSandboxMode();
                setPluginSandboxMode (mode);
                {
                    AudioEngine eng (false);
                    eng.getPluginHost().addPluginFile (juce::File (file));
                    std::optional<juce::PluginDescription> type;
                    for (const auto& t : eng.getPluginHost().getKnownPlugins().getTypes())
                        if (! t.isInstrument)
                            type = t;
                    if (! type)
                    {
                        check (tag + ": an effect in the file", false);
                        setPluginSandboxMode (modeBefore);
                        continue;
                    }
                    EffectSlot fx;
                    fx.kind = EffectKind::plugin;
                    fx.plugin.id = type->createIdentifierString().toStdString();
                    fx.plugin.name = type->name.toStdString();
                    fx.mix = 0.5f;
                    auto s = Song::makeDefault();
                    s.mixer = Song::defaultMixer (3);
                    s.mixer[1].effects.push_back (fx);
                    eng.setSong (std::move (s));
                    const auto waitFor = [&] (int t, int slot) {
                        for (int k = 0; k < 600; ++k)
                        {
                            if (dynamic_cast<PluginEffect*> (eng.getEffect (t, slot).get()) != nullptr)
                                return dynamic_cast<PluginEffect*> (eng.getEffect (t, slot).get());
                            settle (25);
                        }
                        return (PluginEffect*) nullptr;
                    };
                    auto* live = waitFor (1, 0);
                    check (tag + ": the plugin runs", live != nullptr);
                    if (live == nullptr)
                    {
                        setPluginSandboxMode (modeBefore);
                        continue;
                    }
                    live->setParameterFromUi (0, 0.8f); // (the running plugin only: the song keeps the state it had)
                    // a few blocks, as the audio thread would play them: the change reaches the plugin's processing
                    // (a plugin in a separate process answers a block late, or with silence while its process is busy: up to
                    // ~3 s of blocks until it gives the level)
                    const auto play = [&eng, &settle] (PluginEffect& fx, int t, int slot, float want = 0.8f) {
                        std::vector<float> l (256, 0.0f), r (256, 0.0f);
                        for (int k = 0; k < 120; ++k)
                        {
                            std::fill (l.begin(), l.end(), 0.0f);
                            std::fill (r.begin(), r.end(), 0.0f);
                            fx.process (l.data(), r.data(), 256, eng.getSong().mixer[(std::size_t) t].effects[(std::size_t) slot].params, 120.0);
                            if (k >= 8 && std::abs (l[255] - want) < 0.01f)
                                break;
                            if (k >= 8)
                                settle (25);
                        }
                        return l[255];
                    };
                    const auto sourceLevel = play (*live, 1, 0);
                    settle (100);
                    // (the levels are played here on the message thread, beside the engine: logged, not a check — the states
                    // below are the contract; a direct call can meet the plugin busy and give silence)
                    log << "     " << tag << ": the source plays " << juce::String (sourceLevel, 3) << " (0.8 set)\n";
                    const auto savedBefore = std::string (eng.getSong().mixer[1].effects[0].plugin.state.str());
                    const auto p = slotdrag::payloadFor (eng, 1, 0, slotcopy::Mode::flPreset);
                    const auto done = p ? slotdrag::apply (*p, 2, -1) : slotcopy::Result {};
                    auto* copy = done.index >= 0 ? waitFor (2, done.index) : nullptr;
                    settle (600);
                    // the copy's running state = the source's (both captured now); in-process the copy also plays it: the test
                    // plugins output their Level as a constant
                    const auto liveSource = eng.liveEffectSlot (1, 0);
                    const auto liveCopy = done.index >= 0 ? eng.liveEffectSlot (2, done.index) : std::nullopt;
                    const auto level = copy != nullptr ? play (*copy, 2, done.index) : -1.0f;
                    check (tag + ": the copy runs with the source's running state", copy != nullptr && liveSource && liveCopy
                                                                                      && ! liveCopy->plugin.state.empty() && liveCopy->plugin.state == liveSource->plugin.state,
                           liveCopy ? juce::String (liveCopy->plugin.state.str()).substring (0, 40) + " / " + juce::String (liveSource->plugin.state.str()).substring (0, 40) : juce::String());
                    log << "     " << tag << ": the copy plays " << juce::String (level, 3) << " (0.8 expected)\n";
                    const auto& copied = eng.getSong().mixer[2].effects;
                    check (tag + ": the copy's saved state is the running one, its mix at 100 % (FL)",
                           copied.size() == 1u && ! copied[0].plugin.state.empty() && copied[0].plugin.state.str() != savedBefore && copied[0].mix == 1.0f);
                    check (tag + ": the source keeps running (not rebuilt)", eng.getEffect (1, 0).get() == live);
                    juce::String error;
                    const auto back = ProjectFile::fromJson (ProjectFile::toJson (eng.getSong()), error);
                    check (tag + ": saved and read back with that state", back && back->mixer[2].effects.size() == 1u
                                                                             && back->mixer[2].effects[0].plugin.state == copied[0].plugin.state, error);
                    // the whole track (File › "Save mixer track state as..." dragged) carries the running state as well
                    if (const auto whole = slotdrag::trackPayloadFor (eng, 1))
                    {
                        live->setParameterFromUi (0, 0.3f); // (the source changed again: the copy's instance has 0.8)
                        const auto now = play (*live, 1, 0, 0.3f);
                        auto* before = eng.getEffect (2, 0).get();
                        slotdrag::apply (*whole, 2, -1);
                        PluginEffect* loaded = nullptr;
                        for (int k = 0; k < 600 && loaded == nullptr; ++k)
                        {
                            auto* fx = dynamic_cast<PluginEffect*> (eng.getEffect (2, 0).get());
                            if (fx != nullptr && fx != before)
                                loaded = fx;
                            else
                                settle (25);
                        }
                        settle (300);
                        const auto level = loaded != nullptr ? play (*loaded, 2, 0, 0.3f) : -1.0f;
                        log << "     " << tag << ": whole track: the source plays " << juce::String (now, 3) << ", the new instance " << juce::String (level, 3) << " (0.3 expected)\n";
                        check (tag + ": a whole track dropped: a new instance", loaded != nullptr);
                        const auto liveLoaded = eng.liveEffectSlot (2, 0);
                        const auto liveNow = eng.liveEffectSlot (1, 0);
                        check (tag + ": a whole track dropped: its plugin with the running state", loaded != nullptr && liveLoaded && liveNow
                                                                                                   && liveLoaded->plugin.state == liveNow->plugin.state
                                                                                                   && eng.getSong().mixer[2].effects.size() == 1u);
                        eng.undo();
                        settle (100);
                    }
                }
                setPluginSandboxMode (modeBefore);
            }
        if (pluginFiles.isEmpty())
            log << "     (no plugin files given: the hosted VST3 / CLAP part runs with --round190uatest ... --plugin <file>)\n";

        layoutstyle::setCurrent (layoutBefore);
        closeModals();
        return result;
#endif
    }
