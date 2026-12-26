    // Round 193b, part "pins" (0.1.36; on top of round 192e): --round193bpinstest <report> [<shot prefix>] and --selftest
    // "round193bPins". Included in the app class of Main.cpp after Round190xmCheck.inc (its Xm190Kit).
    //  #561 a pinned action shows every shortcut it has where the row has room, its tooltip always
    //  #553 (second wish) a note of the user's own, the last line of that tooltip, set where the pin is renamed
    //  #274 (second wish) FL's half circle on the clip's bottom edge and the number in its title bar, both at once
    // It also builds on the commit before the changes, for the red run (the parts asked for by name below).
    juce::String round193bPinsCheck (juce::String& log, const juce::String& shots = {})
    {
        Xm190Kit kit { log, shots };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        return kit.result;
#else
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        Xm190Kit::closeModals();
        const auto styleWas = layoutstyle::current();
        const auto pinsWas = toolbarextras::pinnedActions;
        toolbarextras::pinnedActions = true;
        const auto shownKeys = [] (auto& bar, int chip) -> juce::String {
            if constexpr (requires { bar.keysShownForCheck (chip); })
                return bar.keysShownForCheck (chip);
            else
                return "(not known)";
        };
        const auto noteOf = [] (const auto& pin) -> juce::String {
            if constexpr (requires { pin.info; })
                return lynx::utf8text::toJuce (pin.info);
            else
                return "(no such text)";
        };
        const auto savePng = [&shots] (const juce::Image& im, const juce::String& name) {
            const juce::File file (shots + "-" + name + ".png");
            file.deleteFile();
            if (shots.isNotEmpty())
                if (auto out = file.createOutputStream())
                    juce::PNGImageFormat().writeImageToStream (im, *out);
        };
        const auto tipPicture = [&savePng] (const juce::String& tip, const juce::String& name) {
            const auto size = ui::quickTipSize (tip);
            for (const auto scale : { 1.0f, 1.5f })
            {
                juce::Image im (juce::Image::ARGB, juce::roundToInt ((float) size.getWidth() * scale), juce::roundToInt ((float) size.getHeight() * scale), true);
                juce::Graphics g (im);
                g.addTransform (juce::AffineTransform::scale (scale));
                ui::paintQuickTip (g, size.toFloat(), tip);
                savePng (im, name + (scale > 1.2f ? "@150" : ""));
            }
            return size;
        };

        {
            AudioEngine offline (false);
            offline.setSong (Song::makeDefault());
            MainComponent ui (offline, false);
            ui.setSize (1600, 900);
            ui.setLayoutStyle (layoutstyle::Style::pattern);
            Xm190Kit::settle (60);
            Xm190Kit::closeModals();
            const auto layoutWas = ui.getToolbarLayoutForSnapshot();
            const auto& map = ui.getKeyMapForSnapshot();
            auto& bar = ui.pinnedBarForSnapshot();
            const auto put = [&ui] (std::vector<toolbarlayout::Pin> pins) {
                auto layout = ui.getToolbarLayoutForSnapshot();
                layout.pinKeys = true;
                layout.pins = std::move (pins);
                ui.setToolbarLayoutForSnapshot (layout);
                Xm190Kit::settle (40);
                ui.refreshPinStatesForSnapshot();
            };
            const auto keysOf = [&map] (const char* id) {
                juce::StringArray keys;
                for (const auto& c : map.chordsFor (id))
                    keys.add (juce::String (keys::displayString (c)));
                return keys;
            };
            const auto tipOf = [&bar] (int chip) {
                juce::Rectangle<int> target;
                return bar.quickTipAt (bar.chipBounds (chip).getCentre(), target);
            };

            // ===== #561 ==================================================================================================
            const auto redo = keysOf ("edit.redo"), zoom = keysOf ("audioEditor.zoomIn");
            kit.check ("#561 the check's actions have two and four shortcuts", redo.size() == 2 && zoom.size() == 4, redo.joinIntoString (", ") + " / " + zoom.joinIntoString (", "));
            put ({ { "edit.redo", "Redo", true }, { "panel.mixer", "Mixer", true }, { "audioEditor.zoomIn", "Zoom in", true } });
            const auto all = shownKeys (bar, 0) + " | " + shownKeys (bar, 1) + " | " + shownKeys (bar, 2);
            kit.check ("#561 with room, a pin shows every shortcut of its action",
                       shownKeys (bar, 0) == redo.joinIntoString ("   ") && shownKeys (bar, 2) == zoom.joinIntoString ("   ") && bar.keyRoomForCheck (0) && bar.keyRoomForCheck (2), all);
            kit.snap (ui, bar.getBounds().getIntersection (ui.getLocalBounds()), "561-room");
            kit.snap (ui, {}, "561-window");
            auto keyTip = tipOf (0);
            kit.check ("#561 its tooltip lists them all, each a key of its own", juce::StringArray::fromTokens (keyTip.fromFirstOccurrenceOf ("\t", false, false), "\t", {}) == redo,
                       keyTip.replace ("\t", " | "));
            tipPicture (tipOf (2), "561-tip");
            // too narrow for all: the first, with a sign that there are more; every pin stays in the row
            const auto width = bar.getWidth();
            auto needed = 0;
            for (int chip = 0; chip < 3; ++chip)
                needed = juce::jmax (needed, bar.chipBounds (chip).getRight());
            bar.setSize (needed - 20, bar.getHeight());
            const auto narrow = shownKeys (bar, 0) + " | " + shownKeys (bar, 1) + " | " + shownKeys (bar, 2);
            kit.check ("#561 narrower: the first shortcut and \"...\", no pin leaves the row",
                       bar.firstHidden() < 0 && shownKeys (bar, 0).startsWith (redo[0]) && shownKeys (bar, 0).endsWith (juce::String::fromUTF8 ("\xe2\x80\xa6")) && ! shownKeys (bar, 0).contains (redo[1])
                           && bar.keyRoomForCheck (0),
                       narrow + ", first cut " + juce::String (bar.firstHidden()));
            kit.check ("#561 ...and one shortcut has no such sign", shownKeys (bar, 1) == keysOf ("panel.mixer").joinIntoString ("   "), narrow);
            keyTip = tipOf (2);
            kit.check ("#561 ...the tooltip still has the whole list", juce::StringArray::fromTokens (keyTip.fromFirstOccurrenceOf ("\t", false, false), "\t", {}) == zoom,
                       keyTip.replace ("\t", " | "));
            kit.snap (bar, {}, "561-narrow");
            bar.setSize (width, bar.getHeight());

            // ===== #553 ==================================================================================================
            const juce::String note ("Bounce the vocal first, then run this. Needs the Mixer's insert 3 selected; undo with Ctrl+Z.");
            {
                ui.customizeHostForSnapshot().renamePin (0);
                Xm190Kit::settle (60);
                auto* box = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
                std::function<juce::TextEditor* (juce::Component*)> find = [&find] (juce::Component* c) -> juce::TextEditor* {
                    if (auto* e = dynamic_cast<juce::TextEditor*> (c); e != nullptr && e->getComponentID() == "pin.info")
                        return e;
                    for (auto* k : c->getChildren())
                        if (auto* e = find (k))
                            return e;
                    return nullptr;
                };
                auto* info = box != nullptr ? find (box) : nullptr;
                kit.check ("#553 the window that renames a pin has a field for its note", box != nullptr && box->getTextEditor ("name") != nullptr && info != nullptr);
                kit.check ("#553 its title names both", box != nullptr && box->getName() == tr ("Name and info of the pinned action"), box != nullptr ? box->getName() : juce::String());
                if (info != nullptr)
                {
                    info->setText (note, false);
                    kit.snap (*box, {}, "553-window");
                    box->exitModalState (1);
                    Xm190Kit::settle (60);
                }
                Xm190Kit::closeModals();
                const auto& pins = ui.getToolbarLayoutForSnapshot().pins;
                kit.check ("#553 it is kept with the pin, whose name stays", pins.size() == 3 && noteOf (pins[0]) == note && pins[0].name == "Redo", noteOf (pins[0]));
                ui.refreshPinStatesForSnapshot();
                const auto tip = tipOf (0);
                kit.check ("#553 the last line of the tooltip, after the name and the shortcuts", tip.startsWith ("Redo") && tip.endsWith (note) && tip.contains (redo[1]),
                           tip.replace ("\t", " | ").replace ("\x0b", " // "));
                const auto plain = tipPicture (tipOf (1), "553-tip-without"), with = tipPicture (tip, "553-tip-with");
                kit.check ("#553 a long note gets lines of its own", with.getHeight() >= plain.getHeight() + 2 * 12 && with.getWidth() < 420, with.toString() + " / " + plain.toString());
                kit.check ("#553 a pin without a note has none", ! tipOf (1).contains ("\x0b"));
            }
            ui.setToolbarLayoutForSnapshot (layoutWas);
            Xm190Kit::settle (30);
        }

        // #553: the wording fits its button in Customize and its window's title row in every language
        {
            const auto langWas = i18n::current();
            juce::StringArray cut;
            int looked = 0;
            for (const auto& l : i18n::languages())
            {
                i18n::apply (l.id);
                toolbarlayout::Layout layout;
                layout.pins.push_back ({ "panel.mixer", "Mixer", false });
                toolbar::CustomizePanel::Host host;
                host.layout = [&layout] { return layout; };
                host.setLayout = [&layout] (const toolbarlayout::Layout& changed) { layout = changed; };
                host.renamePin = [] (int) {};
                toolbar::CustomizePanel panel (host, 1);
                const auto wanted = tr ("Name and info...");
                std::function<juce::TextButton*(juce::Component&)> find = [&] (juce::Component& c) -> juce::TextButton* {
                    if (auto* b = dynamic_cast<juce::TextButton*> (&c); b != nullptr && b->getButtonText() == wanted)
                        return b;
                    for (auto* k : c.getChildren())
                        if (auto* b = find (*k))
                            return b;
                    return nullptr;
                };
                auto* b = find (panel);
                const auto room = b != nullptr ? b->getWidth() - 16 : 0;
                const auto needs = b != nullptr ? juce::GlyphArrangement::getStringWidth (lookAndFeel.getTextButtonFont (*b, b->getHeight()), wanted) : 0.0f;
                looked += b != nullptr ? 1 : 0;
                if (b == nullptr || needs > (float) room)
                    cut.add (juce::String (l.id) + ": " + juce::String (needs, 1) + " px in " + juce::String (room));
                const juce::String id (l.id);
                if (id == "en" || id == "es" || id == "ru")
                    kit.snap (panel, {}, "553-customize-" + id);
            }
            i18n::apply (langWas);
            kit.check ("#553 \"Name and info...\" fits its button in Customize in every language (" + juce::String (looked) + ")", looked >= 15 && cut.isEmpty(), cut.joinIntoString ("; "));
        }

        // ===== #274: at the bottom as in FL, and in the title bar ==========================================================
        {
            const auto inTitleWas = cliphandle::gainInTitle();
            workflowextras::setExtra ("playlist.clipGainInTitle", true);
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            ChannelDef audio;
            audio.name = "808";
            song.channels.push_back (audio);
            Clip c;
            c.kind = ClipKind::audio;
            c.channel = (int) song.channels.size() - 1;
            c.track = 1;
            c.start = song.barTicks();
            c.length = 4 * song.barTicks();
            song.playlist.push_back (c);
            offline.setSong (std::move (song));
            PlaylistComponent pl (offline);
            pl.setBounds (0, 0, 1400, 700);
            pl.setVisible (true);
            pl.setViewForSnapshot (160.0, 0, 0);
            const auto clip = (int) offline.getSong().playlist.size() - 1;
            const auto gain = [&offline, clip] { return offline.getSong().playlist[(std::size_t) clip].gain; };
            const auto handle = pl.gainHandleForSnapshot (clip), number = pl.gainReadoutForCheck (clip);
            const auto box = pl.clipBoundsForSnapshot (clip).toFloat();
            kit.check ("#274 the half circle is at the bottom, in the clip's middle as in FL, with the number in the title bar on",
                       ! handle.isEmpty() && ! number.isEmpty() && std::abs (handle.getCentreX() - box.getCentreX()) < 1.0f && box.getBottom() - handle.getBottom() < 2.0f
                           && number.getY() - box.getY() < 3.0f,
                       handle.toString() + " / " + number.toString() + " in " + box.toString());
            const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            for (const auto& [name, at] : { std::pair<const char*, juce::Point<int>> { "half circle", handle.getCentre().toInt() }, { "number", number.getCentre().toInt() } })
            {
                const auto before = gain();
                pl.mouseDown (Xm190Kit::event (pl, at, left));
                pl.mouseDrag (Xm190Kit::event (pl, at.translated (0, -40), left));
                pl.mouseUp (Xm190Kit::event (pl, at.translated (0, -40), left));
                Xm190Kit::settle (20);
                kit.check (juce::String ("#274 a drag on the ") + name + " changes the gain", gain() > before, juce::String (before, 3) + " -> " + juce::String (gain(), 3));
            }
            pl.hoverFadeForSnapshot (clip, 0);
            kit.snap (pl, {}, "274-both");
            // a short clip and a low one: the two never touch, whatever the clip's size (where one has no room it isn't there)
            juce::StringArray touching;
            int both = 0, oneOnly = 0, none = 0;
            const auto bar = offline.getSong().barTicks();
            for (const int height : { 20, 24, 28, 32, 40, 56, 90 })
            {
                pl.setTrackHeightsForCheck ({ 1 }, height);
                for (const int sixteenths : { 1, 2, 3, 4, 6, 8, 10, 12, 16, 32 })
                {
                    offline.editSong ([clip, bar, sixteenths] (Song& s2) { s2.playlist[(std::size_t) clip].length = bar * sixteenths / 16; });
                    Xm190Kit::settle (2);
                    const auto h = pl.gainHandleForSnapshot (clip), n = pl.gainReadoutForCheck (clip);
                    ++(h.isEmpty() && n.isEmpty() ? none : h.isEmpty() || n.isEmpty() ? oneOnly : both);
                    if (! h.isEmpty() && ! n.isEmpty() && h.expanded (2.0f).intersects (n))
                        touching.add (juce::String (height) + " px high, " + juce::String (sixteenths) + "/16: " + h.toString() + " / " + n.toString());
                    const auto name = height == 56 && sixteenths == 12  ? "short"
                                      : height == 56 && sixteenths == 4 ? "very-short"
                                      : height == 32 && sixteenths == 32 ? "low"
                                      : height == 32 && sixteenths == 12 ? "low-and-short"
                                      : height == 24 && sixteenths == 32 ? "lowest"
                                                                        : nullptr;
                    if (name != nullptr)
                    {
                        pl.hoverFadeForSnapshot (clip, 0);
                        kit.snap (pl, pl.clipBoundsForSnapshot (clip).expanded (24, 14).getIntersection (pl.getLocalBounds()), juce::String ("274-") + name);
                    }
                }
            }
            kit.check ("#274 at 70 clip sizes the half circle and the number never touch", touching.isEmpty() && both >= 10,
                       touching.isEmpty() ? juce::String (both) + " with both, " + juce::String (oneOnly) + " with one, " + juce::String (none) + " without" : touching.joinIntoString ("; "));
            workflowextras::setExtra ("playlist.clipGainInTitle", inTitleWas);
        }

        toolbarextras::pinnedActions = pinsWas;
        layoutstyle::setCurrent (styleWas);
        Xm190Kit::closeModals();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return kit.result;
#endif
    }
