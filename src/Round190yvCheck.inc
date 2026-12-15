    // Round 190yv (audit 0.1.35 batches B7 + B8 part 2; issues #503 / #501; 190yl's leftovers): the Mixer's visual spacers
    // (the strip menu, the gap, saved only when set, gone in a 0.1.33 copy, one undo step, the extra's switch); the hover
    // read-out's glide; the Light and High contrast themes' contrast; BooBass's parameter table; the Simple layout's paste
    // preview (Enter drops where the ghost is, Esc cancels, the Pattern layout pastes at once); the Clip-launch
    // Arrangement's "Drop Files and Devices Here". Included in the app class of Main.cpp; --round190yvtest <report> [<shot
    // prefix>] and --selftest "round190yv". Opens no menu on screen and leaves no modal behind. Shots (with a prefix):
    // <prefix>-<name>.png and @150.png.
    juce::String yvShots;
    void yvSnap (juce::Component& c, juce::Rectangle<int> area, const juce::String& name)
    {
        if (yvShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (area.isEmpty() ? c.getLocalBounds() : area, true, scale);
            const juce::File file (yvShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190yvCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        yvShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
               #if JUCE_LINUX || JUCE_WINDOWS // (juce::detail's pump is declared for these two only)
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #endif
                juce::Thread::sleep (2);
            }
        };
        const auto findItem = [] (const juce::PopupMenu& menu, const juce::String& text) -> const juce::PopupMenu::Item* {
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().text == text)
                    return &it.getItem();
            return nullptr;
        };
        const auto before = layoutstyle::current();

        // ---- #503: visual spacers between Mixer strips (Pattern layout)
        {
            layoutstyle::setCurrent (layoutstyle::Style::pattern);
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 900);
            auto& strips = main->getMixerForSnapshot().getStripsForSnapshot();
            settle (50);
            check ("503m a project without mixer spacers saves no spacer key", ! ProjectFile::toJson (engine.getSong(), false).contains ("spacerAfter"));
            check ("503m no band without a spacer", strips.spacerBandsForCheck() == 0);
            const auto menu = strips.buildMenu (1);
            const auto* spacing = findItem (menu, tr ("Visual spacer"));
            check ("503m the strip menu has Visual spacer", spacing != nullptr && spacing->subMenu != nullptr);
            bool ran = false;
            if (spacing != nullptr && spacing->subMenu != nullptr)
                if (const auto* right = findItem (*spacing->subMenu, tr ("Insert spacer right")); right != nullptr && right->isEnabled && right->action)
                    right->action(), ran = true;
            settle (50);
            strips.resized();
            check ("503m Insert spacer right sets insert 1's spacer", ran && engine.getSong().mixer.size() > 1 && engine.getSong().mixer[1].spacerAfter);
            check ("503m one band is laid out", strips.spacerBandsForCheck() == 1, juce::String (strips.spacerBandsForCheck()));
            if (yvShots.isNotEmpty())
            {
                strips.repaint();
                yvSnap (strips, strips.getLocalBounds().withWidth (juce::jmin (strips.getWidth(), 700)), "503-mixer-spacer");
            }
            const auto json = ProjectFile::toJson (engine.getSong(), false);
            juce::String error;
            const auto back = ProjectFile::fromJson (json, error);
            check ("503m saved and read back", json.contains ("spacerAfter") && back.has_value() && back->mixer.size() > 1 && back->mixer[1].spacerAfter
                                                   && ! back->mixer[2].spacerAfter, error);
            const auto old = olderlynx::forRelease (engine.getSong(), "0.1.33");
            check ("503m a 0.1.33 copy has no spacer key", old.ok && ! old.json.contains ("spacerAfter"), old.error);
            engine.undo();
            engine.dispatchPendingMessages(); // (the strips lay out from the engine's change message: settle pumps none on macOS)
            settle (50);
            strips.resized();
            check ("503m one undo step takes it away", ! engine.getSong().mixer[1].spacerAfter && strips.spacerBandsForCheck() == 0);
            spacers::mixer::enabled = false;
            engine.editSong ([] (Song& s) { s.mixer[1].spacerAfter = true; });
            engine.dispatchPendingMessages();
            settle (50);
            strips.resized();
            check ("503m the extra off: no band (the spacer stays in the project)", strips.spacerBandsForCheck() == 0 && engine.getSong().mixer[1].spacerAfter);
            spacers::mixer::enabled = true;

            // ---- helpers' rows: Notes text menu (283d6c), Plugin monitor copy (d4d7bf), the menu keys (4d044a)
            main->runActionForSnapshot ("view.notes");
            settle (50);
            if (auto* notes = main->getNotesPanel())
            {
                notes->typeForSnapshot ("abc");
                const auto menu = notes->textMenuForSnapshot();
                const auto* cut = findItem (menu, tr ("Cut"));
                const auto* all = findItem (menu, tr ("Select all"));
                check ("283d6c the Notes text menu: Cut off with no selection, Select all on, no JUCE 'Select All'",
                       cut != nullptr && ! cut->isEnabled && all != nullptr && all->isEnabled && findItem (menu, "Select All") == nullptr);
                main->runActionForSnapshot ("view.notes");
                settle (30);
            }
            else
                check ("283d6c the Notes window", false);
            if (auto monitor = makePluginMonitorPanel (engine))
            {
                monitor->setSize (840, 380);
                const auto text = pluginMonitorTextForCheck (*monitor);
                check ("d4d7bf the Plugin monitor copies its table with the header line", text.startsWith (tr ("Plugin") + "\t" + tr ("Where") + "\t" + tr ("Now") + "\t" + tr ("Average") + "\t" + tr ("Peak") + "\t" + tr ("Longest") + "\t" + tr ("Spikes")),
                       text.upToFirstOccurrenceOf ("\n", false, false));
            }
            check ("4d044a Shift+F10 is the menu key, F10 and Ctrl+Shift+F10 are not",
                   ui::isMenuKey (juce::KeyPress (juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0))
                       && ! ui::isMenuKey (juce::KeyPress (juce::KeyPress::F10Key))
                       && ! ui::isMenuKey (juce::KeyPress (juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier | juce::ModifierKeys::ctrlModifier, 0)));
            check ("4d044a the Playlist with no clip selected opens no menu from the keys", ! main->getPlaylistForSnapshot().openContextMenuFromKeyboard());
            main.reset();
            settle (30);
        }

        // ---- #501: the hover read-out glides to its new place and lands there
        {
            juce::Component host;
            host.setSize (600, 300);
            host.setOpaque (true);
            host.addToDesktop (juce::ComponentPeer::windowIsTemporary); // (the read-out shows only over a control on screen)
            host.setVisible (true);
            ui::hideValueTip();
            ui::showHoverValueTip (host, { 100, 150, 40, 40 }, "0.0 dB");
            ui::stepValueTipForCheck (200.0);
            const auto first = ui::valueTipBoundsForCheck();
            ui::showHoverValueTip (host, { 400, 150, 40, 40 }, "-3.0 dB");
            const auto target = ui::valueTipBoundsForCheck();
            for (int i = 0; i < 40; ++i)
                ui::stepValueTipForCheck (16.0);
            const auto landed = ui::valueTipBoundsForCheck();
            if (! host.isShowing())
                log << "501: no window can show here: the read-out's glide is not checked\n";
            else
                check ("501 the read-out lands on the new control", ui::valueTipShown() && std::abs (landed.getCentreX() - (400 + 20)) <= 2,
                       first.toString() + " -> " + target.toString() + " -> " + landed.toString());
            ui::hideValueTip();
            host.removeFromDesktop();
        }

        // ---- D1: the Light and High contrast themes read
        {
            const auto& presets = themes::builtInThemes();
            const auto find = [&] (const char* name) -> const themes::Spec* {
                for (const auto& t : presets)
                    if (t.name == name)
                        return &t;
                return nullptr;
            };
            const auto* light = find ("Light");
            const auto* high = find ("High contrast");
            check ("D1 the built-in themes have Light and High contrast", light != nullptr && high != nullptr);
            if (light != nullptr)
            {
                const auto p = themes::paletteFor (*light);
                check ("D1 Light: text on the panels >= 4.5:1", themes::contrastRatio (p.textPrimary, p.bg3) >= 4.5, juce::String (themes::contrastRatio (p.textPrimary, p.bg3), 2));
            }
            if (high != nullptr)
            {
                const auto p = themes::paletteFor (*high);
                check ("D1 High contrast: secondary text >= 7:1", themes::contrastRatio (p.textSecondary, p.bg3) >= 7.0, juce::String (themes::contrastRatio (p.textSecondary, p.bg3), 2));
                check ("D1 High contrast: borders >= 3:1", themes::contrastRatio (p.border, p.bg2) >= 3.0, juce::String (themes::contrastRatio (p.border, p.bg2), 2));
            }
        }

        // ---- 361b53: an FL Studio theme file (Key=Value, Windows COLORREF 0x00BBGGRR) as a LYNX theme; a sample written here
        {
            themes::Spec spec;
            const std::string sample = "\xEF\xBB\xBFHue=0\r\nSaturation=0\r\nLightness=0\r\nHighlight=4494075\r\n"; // (0x4492FB -> #FB9244)
            const auto ok = themes::parseFlTheme (sample, "Sample", spec);
            check ("361b53 an .flstheme sample reads: Highlight is the accent", ok && spec.accent == 0xffFB9244u && spec.name == "Sample",
                   juce::String::toHexString ((int) spec.accent));
            themes::Spec none;
            check ("361b53 a .lynxtheme's JSON is no FL theme", ! themes::parseFlTheme ("{ \"name\": \"x\" }", "x", none));
        }

        // ---- BooBass: its three knobs in the parameter tables (FL's parameter menu, automation)
        {
            const auto* table = modelparams::tableOf (InstrumentKind::boobass);
            check ("boobass the parameter table has Bass, Mid and Treble", table != nullptr && table->params->size() == 3
                                                                             && (*table->params)[0].name == "Bass" && (*table->params)[2].name == "Treble");
            if (table != nullptr && ! table->params->empty())
            {
                ChannelDef channel;
                channel.instrument = InstrumentKind::boobass;
                const auto index = (*table->params)[1].index;
                const auto initial = modelparams::rawValue (channel, index);
                check ("boobass an unset knob reads its middle", initial.has_value() && std::abs (*initial - 32767.0f) < 1.0f);
                check ("boobass a knob is written and read back", modelparams::setRawValue (channel, index, 1000.0f) && modelparams::rawValue (channel, index) == 1000.0f
                                                                      && channel.modelParams.size() == 3);
            }
        }

        // ---- B-Q2: the Simple layout's paste preview
        {
            layoutstyle::setCurrent (layoutstyle::Style::simple);
            AudioEngine engine { false };
            auto song = Song::makeDefault();
            Clip clip;
            clip.kind = ClipKind::pattern;
            clip.pattern = 0;
            clip.track = 0;
            clip.start = 0;
            clip.length = song.barTicks();
            song.playlist = { clip };
            engine.setSong (song);
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 900);
            main->setLayoutStyle (layoutstyle::Style::simple);
            settle (80);
            auto& playlist = main->getPlaylistForSnapshot();
            playlist.selectClipsForSnapshot ({ 0 });
            playlist.runActionForCheck ("playlist.copy");
            const auto count = engine.getSong().playlist.size();
            playlist.runActionForCheck ("playlist.paste");
            check ("bq2 Ctrl+V in Simple shows the ghost and pastes nothing yet", playlist.pastePreviewShownForCheck() && engine.getSong().playlist.size() == count);
            const auto bar = engine.getSong().barTicks();
            const auto x = (int) std::round (playlist.xOfTickForSnapshot ((double) (4 * bar)));
            playlist.pastePreviewMoveForCheck ({ x + 2, playlist.trackYForSnapshot (0) + 10 });
            if (yvShots.isNotEmpty())
            {
                playlist.repaint();
                yvSnap (playlist, playlist.getLocalBounds().withHeight (juce::jmin (playlist.getHeight(), 360)), "bq2-paste-ghost");
            }
            const auto at = playlist.pastePreviewAtForCheck();
            check ("bq2 the ghost follows the mouse on the grid", at > 0, juce::String (at));
            playlist.pastePreviewKeyForCheck (juce::KeyPress (juce::KeyPress::returnKey));
            settle (30);
            const auto& after = engine.getSong().playlist;
            check ("bq2 Enter drops the clips where the ghost is", ! playlist.pastePreviewShownForCheck() && after.size() == count + 1
                                                                   && std::any_of (after.begin(), after.end(), [at] (const Clip& c) { return c.start == at; }));
            playlist.runActionForCheck ("playlist.paste");
            playlist.pastePreviewKeyForCheck (juce::KeyPress (juce::KeyPress::escapeKey));
            check ("bq2 Esc cancels", ! playlist.pastePreviewShownForCheck() && engine.getSong().playlist.size() == count + 1);
            pastepreview::enabled = false;
            playlist.runActionForCheck ("playlist.paste");
            check ("bq2 the extra off: Ctrl+V pastes at once", ! playlist.pastePreviewShownForCheck() && engine.getSong().playlist.size() == count + 2);
            pastepreview::enabled = true;
            main->setLayoutStyle (layoutstyle::Style::pattern);
            settle (50);
            const auto patternCount = engine.getSong().playlist.size();
            main->getPlaylistForSnapshot().runActionForCheck ("playlist.paste");
            check ("bq2 the Pattern layout keeps FL's paste at once", ! main->getPlaylistForSnapshot().pastePreviewShownForCheck()
                                                                      && engine.getSong().playlist.size() == patternCount + 1);
            main.reset();
            settle (30);
        }

        // ---- 83dd16: the Clip-launch Arrangement names its empty area below the last track
        {
            layoutstyle::setCurrent (layoutstyle::Style::clipLaunch);
            AudioEngine engine { false };
            auto empty = Song::makeDefault();
            empty.playlist.clear();
            engine.setSong (empty);
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 2400);
            main->setLayoutStyle (layoutstyle::Style::clipLaunch);
            settle (80);
            auto& playlist = main->getPlaylistForSnapshot();
            const auto area = playlist.liveDropTextAreaForCheck();
            if (! theme::livelook::active())
                log << "83dd16: Live's look is off here: the drop text is not checked\n";
            else
                check ("83dd16 the empty area below the last track has the drop text", ! area.isEmpty() && area.getY() > playlist.trackYForSnapshot (0), area.toString());
            if (yvShots.isNotEmpty() && ! area.isEmpty())
                yvSnap (playlist, area.withTrimmedTop (-80).getIntersection (playlist.getLocalBounds()), "83dd16-drop-text");
            // d7af48: a song whose clips are only in the Arrangement gets the Session's first-step card
            if (auto* grid = main->getClipGridForSnapshot())
            {
                const auto none = clipGridFillHintForCheck (*grid);
                engine.editSong ([] (Song& s) {
                    Clip c;
                    c.kind = ClipKind::pattern;
                    c.pattern = 0;
                    c.track = 0;
                    c.start = 0;
                    c.length = s.barTicks();
                    s.playlist.push_back (c);
                });
                settle (60);
                refreshClipGrid (*grid);
                const auto step = clipGridFillHintForCheck (*grid);
                check ("d7af48 clips only in the Arrangement: the grid's card tells the first step", none.isEmpty() && step.isNotEmpty(), none + " -> " + step);
                clipGridFillHintEnabled() = false;
                refreshClipGrid (*grid);
                check ("d7af48 hints off: no card", clipGridFillHintForCheck (*grid).isEmpty());
                clipGridFillHintEnabled() = true;
                if (yvShots.isNotEmpty())
                {
                    refreshClipGrid (*grid);
                    yvSnap (*grid, {}, "d7af48-grid-card");
                }
            }
            else
                check ("d7af48 the Clip-launch grid", false);
            // 611380: Live's W, "Optimize Arrangement Width" (a toggle)
            check ("611380 W is Live's Optimize Arrangement Width in Clip-launch only",
                   livekeys::commandFor ({ 'W', keys::none }, layoutstyle::Style::clipLaunch) == livekeys::Command::optimizeWidth
                       && livekeys::commandFor ({ 'W', keys::shift }, layoutstyle::Style::clipLaunch) == livekeys::Command::optimizeWidth
                       && livekeys::commandFor ({ 'W', keys::none }, layoutstyle::Style::pattern) == livekeys::Command::none);
            playlist.setScrollTickForSnapshot ((double) (64 * ppq)); // (a view that is not the whole song yet)
            const auto zoomed = playlist.optimizeArrangementWidth();
            const auto back = playlist.optimizeArrangementWidth();
            check ("611380 W zooms, W again goes back", zoomed && ! back);
            main->setLayoutStyle (layoutstyle::Style::pattern);
            settle (30);
            check ("83dd16 the Pattern layout has none", main->getPlaylistForSnapshot().liveDropTextAreaForCheck().isEmpty());
            main.reset();
            settle (30);
        }

        // ---- #513: the New-track chooser's Guitar | Bass pair keeps a gap (they touched), at every window and UI scale
        {
            layoutstyle::setCurrent (layoutstyle::Style::simple);
            AudioEngine engine { false };
            engine.setSong (Song::makeDefault());
            auto main = std::make_unique<MainComponent> (engine, false);
            main->setSize (1600, 900);
            main->setLayoutStyle (layoutstyle::Style::simple); // (the Simple layout's own parts are made here)
            settle (30);
            juce::Component* chooser = nullptr;
            if (auto* simple = main->getSimpleWorkflowForSnapshot())
                chooser = simple->chooserForSnapshot();
            std::vector<juce::TextButton*> pair;
            const std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* b = dynamic_cast<juce::TextButton*> (child); b != nullptr && b->getRadioGroupId() == 1184)
                        pair.push_back (b);
                    find (*child);
                }
            };
            if (chooser != nullptr)
                find (*chooser);
            check ("#513 the chooser has the Guitar | Bass pair", pair.size() == 2,
                   main->getSimpleWorkflowForSnapshot() == nullptr ? "no Simple workflow" : chooser == nullptr ? "no chooser" : juce::String ((int) pair.size()) + " buttons");
            if (pair.size() == 2)
            {
                const auto font = theme::font (theme::type::body);
                juce::String worst;
                int sizes = 0;
                // the windows of common screens (and the smallest LYNX window) at 100 / 125 / 150 / 175 / 200 %
                for (const auto screen : { juce::Point<int> (1280, 720), juce::Point<int> (1366, 768), juce::Point<int> (1440, 900),
                                           juce::Point<int> (1512, 982), juce::Point<int> (1920, 1080), juce::Point<int> (2560, 1440),
                                           juce::Point<int> (3024, 1964), juce::Point<int> (3840, 2160) })
                    for (const auto scale : { 1.0, 1.25, 1.5, 1.75, 2.0 })
                    {
                        const auto w = (int) (screen.x / scale), h = (int) (screen.y / scale) - 60;
                        if (w < 640 || h < 400)
                            continue;
                        chooser->setSize (w, h);
                        ++sizes;
                        const auto a = chooser->getLocalArea (pair[0]->getParentComponent(), pair[0]->getBounds());
                        const auto b = chooser->getLocalArea (pair[1]->getParentComponent(), pair[1]->getBounds());
                        const auto& left = a.getX() <= b.getX() ? a : b;
                        const auto& right = a.getX() <= b.getX() ? b : a;
                        const auto tile = chooser->getLocalArea (pair[0]->getParentComponent()->getParentComponent(), pair[0]->getParentComponent()->getBounds());
                        const auto fits = [&] (juce::TextButton& t, juce::Rectangle<int> r) {
                            return (float) r.getWidth() >= juce::GlyphArrangement::getStringWidth (font, t.getButtonText()) + 12.0f;
                        };
                        const auto gap = right.getX() - left.getRight();
                        if (gap < 8 || ! tile.contains (left) || ! tile.contains (right) || ! fits (*pair[0], a) || ! fits (*pair[1], b))
                            worst << w << "x" << h << " (" << juce::String (scale, 2) << "): gap " << gap << " " << left.toString() << " | " << right.toString() << "; ";
                    }
                check ("#513 Guitar and Bass keep an 8 px gap, inside their tile, each wide enough for its text (" + juce::String (sizes) + " window sizes)",
                       worst.isEmpty() && sizes > 10, worst);
                chooser->setSize (760, 520);
                yvSnap (*chooser, {}, "513-new-track");
            }
            main.reset();
            settle (30);
        }

        layoutstyle::setCurrent (before);
        return result;
    }
