    // Round 193b2 (0.1.36, the Linux reports of 26 December): --round193b2test <report> [<shot prefix>] and --selftest
    // "round193b2"; --round193b2wintest <report> <shot prefix> drag|rate|focus [plain|release] with real windows and xdotool (Linux).
    // Included in the app class of Main.cpp after Round193bCheck.inc (Round190xmCheck.inc's Xm190Kit).
    //  #570 the tags in the Playlist's corner stay whole while it scrolls and zooms
    //  #571 the up / down cursor on the line between the mixer rows and the tracks
    //  #572 Ctrl+middle-click on a filled Mixer slot: the search, whose pick replaces the effect
    //  #573 Ctrl+L gives the selected empty Playlist tracks their mixer tracks
    //  #574 the mix level's ring has one colour in the Mixer and in the effect's window
    //  the welcome box shows every caption whole in every language
    //  drag: #569 a knob turns while it is dragged; rate: how often it is painted, and its last value; focus: #244 the search keeps the keyboard after a middle click
    // It also builds on the commit before the changes, for the red run.
    juce::String round193b2Check (juce::String& log, const juce::String& shots = {})
    {
        Xm190Kit kit { log, shots };
#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "skipped on this platform (the check pumps the message queue)\n";
        return kit.result;
#else
        using namespace lynx;
        namespace colour = theme::colour;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        Xm190Kit::closeModals();
        struct Keep
        {
            layoutstyle::Style style = layoutstyle::current();
            themes::Spec theme = themeui::current();
            bool rows = workflowextras::extraOn ("playlist.mixerRows").value_or (false), animations = ui::motion::enabled();
            juce::String language = i18n::current();
            ~Keep()
            {
                if (auto* w = findToolWindow ("slotsearch"))
                    delete w;
                NativeEffectWindows::closeAll();
                themeui::apply (theme, false);
                workflowextras::setExtra ("playlist.mixerRows", rows);
                ui::motion::enabled() = animations;
                layoutstyle::setCurrent (style);
                i18n::apply (language);
            }
        } keep;
        themeui::apply (themes::Spec {}, false);

        AudioEngine offline (false);
        {
            auto song = Song::makeDefault();
            song.mixer.resize (juce::jmax ((std::size_t) 12, song.mixer.size()));
            song.playlistTracks.resize (12);
            offline.setSong (std::move (song));
        }
        MainComponent ui (offline, false);
        ui.setSize (1600, 900);
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        const auto settle = [&offline] (int ms = 40) {
            for (int k = 0; k < 4; ++k)
                offline.dispatchPendingMessages();
            Xm190Kit::settle (ms);
        };
        ui.selectTabForSnapshot (2);
        settle (80);
        auto& pl = ui.getPlaylistForSnapshot();

        // ===== #570: the tags in the grid's corner ==========================================================================
        {
            auto* cache = pl.getCachedComponentImage();
            const auto w = pl.getWidth(), h = pl.getHeight();
            // the frame as the window gets it (from the cached picture)
            const auto frame = [&] {
                juce::Image im (juce::Image::RGB, w, h, true, juce::SoftwareImageType());
                juce::Graphics g (im);
                cache->paint (g);
                return im;
            };
            // the place of everything drawn in a tag's colour in the grid's upper part
            const auto top = pl.trackYForSnapshot (0);
            const auto left = pl.headerWidthForSnapshot();
            const auto tagAt = [&] (const juce::Image& im, juce::Colour c) {
                juce::Rectangle<int> box;
                for (int y = top; y < juce::jmin (h, top + 30); ++y)
                    for (int x = left; x < w; ++x)
                        if (const auto p = im.getPixelAt (x, y); std::abs (p.getRed() - c.getRed()) + std::abs (p.getGreen() - c.getGreen()) + std::abs (p.getBlue() - c.getBlue()) < 90)
                            box = box.isEmpty() ? juce::Rectangle<int> (x, y, 1, 1) : box.getUnion ({ x, y, 1, 1 });
                return box;
            };
            const auto save = [&] (const juce::Image& im, const juce::String& name) {
                if (shots.isEmpty())
                    return;
                const juce::File file (shots + "-" + name + ".png");
                file.deleteFile();
                if (auto out = file.createOutputStream())
                    juce::PNGImageFormat().writeImageToStream (im, *out);
            };
            kit.check ("#570 the Playlist has its cached picture", cache != nullptr);
            struct Tag
            {
                const char* name;
                juce::Colour c;
            };
            const Tag tags[] { { "Solo in the Mixer", colour::warning }, { "Performance", colour::info }, { "Ripple", colour::accent } };
            const auto cursor = juce::Point<int> (left + (w - left) / 2, top + 120);
            for (int i = 0; cache != nullptr && i < 3; ++i)
            {
                offline.editSong ([i] (Song& s) {
                    s.playlist.clear();
                    s.mixer[5].solo = i == 0;
                    s.performanceMode = i == 1;
                });
                if (i == 2)
                    pl.runAction ("playlist.ripple");
                settle (500); // (a large edit is painted straight to the window for a moment)
                pl.repaint();
                frame();
                const auto start = tagAt (frame(), tags[i].c);
                const juce::String name (tags[i].name);
                kit.check ("#570 " + name + ": the tag is in the grid's corner", start.getWidth() > 30 && start.getRight() > w - 300, start.toString());
                juce::String moved;
                juce::Image shot;
                int frames = 0;
                const auto look = [&] (const juce::String& what) {
                    const auto im = frame();
                    ++frames;
                    if (const auto at = tagAt (im, tags[i].c); at != start)
                    {
                        if (moved.isEmpty())
                            shot = im;
                        moved << (moved.isEmpty() ? juce::String() : juce::String (", ")) << what << " " << at.toString();
                    }
                };
                juce::MouseWheelDetails wheel;
                wheel.deltaX = 0.0f;
                wheel.isReversed = wheel.isSmooth = wheel.isInertial = false;
                for (int step = 0; step < 6; ++step) // Ctrl+wheel: in, then out
                {
                    wheel.deltaY = step < 3 ? 0.4f : -0.4f;
                    pl.mouseWheelMove (Xm190Kit::event (pl, cursor, juce::ModifierKeys (juce::ModifierKeys::ctrlModifier)), wheel);
                    for (int k = 0; k < 3; ++k)
                    {
                        settle (12);
                        look ("zoom step " + juce::String (step + 1));
                    }
                }
                settle (400);
                look ("zoom over");
                for (int step = 0; step < 4; ++step) // Shift+wheel: sideways
                {
                    wheel.deltaY = -0.4f;
                    pl.mouseWheelMove (Xm190Kit::event (pl, cursor, juce::ModifierKeys (juce::ModifierKeys::shiftModifier)), wheel);
                    for (int k = 0; k < 3; ++k)
                    {
                        settle (12);
                        look ("scroll step " + juce::String (step + 1));
                    }
                }
                settle (300);
                kit.check ("#570 " + name + ": one tag, where it was, in every zoom and scroll frame", start.getWidth() > 30 && moved.isEmpty(),
                           juce::String (frames) + " frames" + (moved.isEmpty() ? juce::String() : "; " + moved.substring (0, 300)));
                save (shot.isValid() ? shot : frame(), "570-" + juce::String (i + 1));
                // every kind of scroll and zoom, each frame against an exact paint
                const auto all = pl.scrollFramesCheck();
                kit.check ("#570 " + name + ": every scroll frame is what an exact paint gives", all.contains ("result=OK"), all.fromLastOccurrenceOf ("frames: ", true, false).upToFirstOccurrenceOf ("\n", false, false));
                offline.editSong ([] (Song& s) { s.mixer[5].solo = s.performanceMode = false; });
                if (i == 2)
                    pl.runAction ("playlist.ripple");
            }
            settle (60);
        }

        // ===== "Darken switched-off tracks" (LYNX): once, in the window's cached picture as in a straight paint =============
        {
            struct Dark
            {
                bool was = PlaylistComponent::darkenMutedTracks;
                ~Dark() { PlaylistComponent::darkenMutedTracks = was; }
            } dark;
            PlaylistComponent::darkenMutedTracks = true;
            const auto lane = [&] (bool cached) { // the mean brightness of the empty lane of track 3, 0 - 765
                juce::Image im (juce::Image::RGB, pl.getWidth(), pl.getHeight(), true, juce::SoftwareImageType());
                juce::Graphics g (im);
                if (cached)
                    pl.getCachedComponentImage()->paint (g);
                else
                    pl.paintEntireComponent (g, true);
                double sum = 0.0;
                int n = 0;
                for (int y = pl.trackYForSnapshot (2) + 6; y < pl.trackYForSnapshot (3) - 6; ++y)
                    for (int x = pl.headerWidthForSnapshot() + 40; x < pl.getWidth() - 200; x += 3, ++n)
                        sum += im.getPixelAt (x, y).getRed() + im.getPixelAt (x, y).getGreen() + im.getPixelAt (x, y).getBlue();
                return n > 0 ? sum / n : 0.0;
            };
            const auto mute = [&] (bool on) {
                offline.editSong ([on] (Song& s) { s.playlist.clear(); s.playlistTracks[2].muted = on; });
                settle (500);
            };
            mute (false);
            pl.repaint();
            const auto on = lane (true);
            mute (true);
            pl.repaint();
            const auto off = lane (true), straight = lane (false);
            mute (false);
            const auto back = lane (true);
            const auto values = "on " + juce::String (on, 1) + ", off " + juce::String (off, 1) + ", off straight " + juce::String (straight, 1) + ", on again " + juce::String (back, 1);
            kit.check ("Darken switched-off tracks: the window shows what a straight paint gives", on > 20.0 && straight < on * 0.7 && std::abs (off - straight) < 2.0, values);
            kit.check ("Darken switched-off tracks: switched on again, the lane is as before", std::abs (back - on) < 1.0, values);
        }

        // ===== #571: the line between the mixer rows and the tracks =========================================================
        {
            workflowextras::setExtra ("playlist.mixerRows", true);
            pl.refreshViewOptions();
            settle (80);
            auto* rows = pl.getMixerRowsForSnapshot();
            kit.check ("#571 the Master row shows", rows != nullptr && rows->isVisible() && rows->getHeight() > 30);
            if (rows != nullptr && rows->getHeight() > 30)
            {
                int line = 0, wrong = 0;
                for (int y = 0; y < rows->getHeight(); ++y)
                {
                    const auto onRow = rows->rowArea (0).translated (0, -rows->contentOffset()).contains (4, y);
                    static_cast<juce::Component*> (rows)->mouseMove (Xm190Kit::event (*rows, { 300, y }, {}));
                    const auto resize = rows->getMouseCursor() == juce::MouseCursor (juce::MouseCursor::UpDownResizeCursor);
                    line += onRow ? 0 : 1;
                    wrong += resize == onRow ? 1 : 0;
                }
                kit.check ("#571 the up / down cursor on the line, the arrow on the row", line >= 4 && wrong == 0,
                           "line " + juce::String (line) + " px, wrong " + juce::String (wrong) + " px of " + juce::String (rows->getHeight()));
            }
            workflowextras::setExtra ("playlist.mixerRows", keep.rows);
            pl.refreshViewOptions();
            settle (40);
        }

        // ===== #572: Ctrl+middle-click on a filled slot =====================================================================
        {
            const auto closeSearch = [] {
                if (auto* w = findToolWindow ("slotsearch"))
                    delete w;
            };
            offline.editSong ([] (Song& s) {
                auto fx = makeEffectSlot (EffectKind::reverb);
                fx.title = "My verb";
                fx.mix = 0.4f;
                fx.enabled = false;
                s.mixer[1].effects = { fx };
            });
            EffectsPanel panel (offline);
            panel.setSize (300, 700);
            panel.setTrack (1);
            settle();
            const auto at = panel.slotBoundsForCheck (0).withTrimmedLeft (40).withTrimmedRight (80).getCentre();
            kit.check ("#572 the slot's hint names it", panel.hintAt (at).text.contains ("Ctrl+middle-click"), panel.hintAt (at).text);
            const auto click = [&] (int extra) {
                const auto e = Xm190Kit::event (panel, at, juce::ModifierKeys (juce::ModifierKeys::middleButtonModifier | extra));
                panel.mouseDown (e);
                panel.mouseUp (e);
                settle();
            };
            closeSearch();
            click (juce::ModifierKeys::ctrlModifier);
            auto* window = findToolWindow ("slotsearch");
            kit.check ("#572 Ctrl+middle-click opens the search", window != nullptr);
            juce::TextEditor* box = nullptr;
            juce::StringArray labels;
            const std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* t = dynamic_cast<juce::TextEditor*> (child); t != nullptr && box == nullptr)
                        box = t;
                    if (auto* l = dynamic_cast<juce::Label*> (child); l != nullptr && l->isVisible())
                        labels.add (l->getText());
                    find (*child);
                }
            };
            if (window != nullptr)
                find (*window);
            kit.check ("#572 the search says which effect goes", labels.joinIntoString (" | ").contains ("My verb"), labels.joinIntoString (" | "));
            kit.check ("#572 ...and that Enter replaces it", labels.joinIntoString (" | ").contains ("Enter replaces"), labels.joinIntoString (" | "));
            if (window != nullptr)
                kit.snap (*window, {}, "572-search");
            {
                juce::StringArray cut; // (the longest line of the window, in every language)
                const auto font = theme::font (theme::type::caption);
                for (const auto& l : i18n::languages())
                {
                    i18n::apply (l.id);
                    const auto line = tr ("Enter replaces it with the highlighted effect, Up/Down move, Esc closes");
                    const auto width = juce::GlyphArrangement::getStringWidth (font, line);
                    if (width > 388.0f || (juce::String (l.id) != "en" && line.startsWith ("Enter replaces")))
                        cut.add (juce::String (l.id) + " " + juce::String (width, 0));
                }
                i18n::apply (keep.language);
                kit.check ("#572 that line is translated and whole in every language", cut.isEmpty(), cut.joinIntoString (", "));
            }
            const auto steps = offline.getHistoryPosition();
            if (box != nullptr && box->getParentComponent() != nullptr)
            {
                box->setText ("limit", true);
                static_cast<juce::Component*> (box)->handleCommandMessage (0x10003001); // (JUCE posts the change; delivered now)
                settle();
                box->getParentComponent()->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
                settle();
            }
            const auto now = offline.getSong().mixer[1].effects;
            kit.check ("#572 the pick takes the effect's place", now.size() == 1 && juce::String (effectInfo (now[0].kind).name).containsIgnoreCase ("limit"),
                       juce::String ((int) now.size()) + " effect(s), " + (now.empty() ? "" : effectInfo (now[0].kind).name));
            kit.check ("#572 ...as Replace does: its mix, switch and name are new", now.size() == 1 && now[0].mix == 1.0f && now[0].enabled && now[0].title.empty());
            kit.check ("#572 one undo step brings the old one back", offline.getHistoryPosition() == steps + 1 && [&] {
                offline.undo();
                settle();
                const auto& back = offline.getSong().mixer[1].effects;
                return back.size() == 1 && back[0].kind == EffectKind::reverb && back[0].title == "My verb" && ! back[0].enabled;
            }());
            closeSearch();
            click (0);
            kit.check ("#572 the plain middle-click still renames, as in FL", findToolWindow ("slotsearch") == nullptr && ui::InlineTypeInHolder::get().box != nullptr);
            ui::InlineTypeInHolder::get().box.reset();
            closeSearch();
            NativeEffectWindows::closeAll();
        }

        // ===== #573: Ctrl+L on empty Playlist tracks ========================================================================
        {
            offline.editSong ([] (Song& s) {
                s.playlist.clear();
                s.playlistTracks.assign (8, {});
                s.playlistTracks[3].name = "Vocals";
                s.linkTracksToMixer = true;
            });
            settle();
            const auto linked = [&] {
                juce::String out;
                for (int t = 0; t < 8; ++t)
                    if (const auto m = autolink::linkedInsertOf (offline.getSong(), t); m >= 0)
                        out << (out.isEmpty() ? "" : " ") << t + 1 << ">" << m;
                return out;
            };
            pl.selectTracksForSnapshot ({ 2, 3 });
            const auto steps = offline.getHistoryPosition();
            pl.runAction ("playlist.linkEmptyTracks");
            settle();
            kit.check ("#573 the selected empty tracks have their mixer tracks", linked() == "3>3 4>4", linked());
            kit.check ("#573 one name for a track and its mixer track", offline.getSong().mixer[4].name == "Vocals", juce::String (offline.getSong().mixer[4].name));
            kit.check ("#573 one undo step", offline.getHistoryPosition() == steps + 1);
            kit.snap (pl, { 0, 0, juce::jmin (700, pl.getWidth()), juce::jmin (520, pl.getHeight()) }, "573-linked");
            offline.undo();
            settle();
            // (round 194t: Alt+Shift+L; Ctrl+L stays FL's Pattern / Song switch in the Playlist)
            kit.check ("#573 Alt+Shift+L is that action in the Playlist", keys::KeyMap (oskeys::Platform::flReference()).find ({ 'L', keys::alt | keys::shift }, keys::Context::playlist, false) == "playlist.linkEmptyTracks");
            kit.check ("#573 Ctrl+L in the Playlist switches Pattern / Song, as in FL", keys::KeyMap (oskeys::Platform::flReference()).find ({ 'L', keys::ctrl }, keys::Context::playlist, false) == "playlist.toggleMode");
            if (const auto* a = keys::findAction ("playlist.toggleMode"))
            {
                const auto langWas = i18n::current();
                i18n::apply ("pt-BR");
                kit.check ("#573 Manage shortcuts names the Playlist's Ctrl+L action apart (pt-BR)", tr (a->description) == juce::String::fromUTF8 ("Modo Pattern / song (Playlist)"), tr (a->description));
                i18n::apply (langWas);
            }
            {
                // Q46b follow-up (round 194t): in English our own "@context: " keys show without the context, from the
                // compiled-in tables (no resources folder is read), and a name from outside that looks like one stays
                const auto langWas = i18n::current();
                i18n::apply ("en");
                kit.check ("Q46b our own key \"@gain: Trim\" shows \"Trim\" in English", tr ("@gain: Trim") == "Trim", tr ("@gain: Trim"));
                const char* outside = "@home: mix"; // (a user's name, not a text to translate: no tr() literal)
                kit.check ("Q46b an outside name \"@home: mix\" shows as written", tr (outside) == juce::String (outside), tr (outside));
                {
                    // (192d's read) every own "@" key through tr() in English: none keeps its "@context: "
                    juce::StringArray kept;
                    const auto own = lynx::contextkey::ownKeysFromTable (i18n::tableText ("pt-BR").toStdString());
                    for (const auto& k : own)
                        if (tr (k.c_str()).startsWith ("@"))
                            kept.add (juce::String::fromUTF8 (k.data(), (int) k.size()));
                    kit.check ("Q46b every own \"@\" key (" + juce::String ((int) own.size()) + ") shows without its context in English",
                               own.size() > 100 && kept.isEmpty(), kept.joinIntoString (" | ").substring (0, 300));
                }
                i18n::apply ("pt-BR");
                kit.check ("Q46b \"@gain: Trim\" is translated in pt-BR", tr ("@gain: Trim") == juce::String::fromUTF8 ("Ganho"), tr ("@gain: Trim"));
                kit.check ("Q46b an outside name stays as written in pt-BR too", tr (outside) == juce::String (outside), tr (outside));
                i18n::apply (langWas);
            }
            offline.editSong ([] (Song& s) { s.linkTracksToMixer = false; });
            pl.runAction ("playlist.linkEmptyTracks");
            settle();
            kit.check ("#573 nothing without \"Link Playlist tracks to mixer tracks\"", linked().isEmpty(), linked());
        }

        // ===== #574: the mix level's ring ===================================================================================
        {
            offline.editSong ([] (Song& s) { s.mixer[1].effects = { makeEffectSlot (EffectKind::reverb) }; });
            settle();
            juce::Component host;
            host.setSize (420, 60);
            EffectsPanel panel (offline);
            panel.setTrack (1);
            host.addAndMakeVisible (panel);
            panel.setBounds (0, 0, 300, 700);
            auto header = makeEffectHeaderControls (offline, 1, 0);
            const auto slot = panel.slotBoundsForCheck (0);
            // the hue most of the coloured pixels of `area` have, in degrees; -1: all grey
            const auto hueIn = [] (juce::Component& c, juce::Rectangle<int> area) {
                const auto im = c.createComponentSnapshot (area, true, 2.0f);
                std::map<int, int> hues;
                for (int y = 0; y < im.getHeight(); ++y)
                    for (int x = 0; x < im.getWidth(); ++x)
                        if (const auto p = im.getPixelAt (x, y); p.getAlpha() > 200 && p.getSaturation() > 0.35f && p.getBrightness() > 0.45f)
                            ++hues[juce::roundToInt (p.getHue() * 36.0f) * 10];
                int best = -1, most = 5;
                for (const auto& [hue, n] : hues)
                    if (n > most)
                        best = hue, most = n;
                return best;
            };
            const auto rings = [&] {
                settle();
                header->setSize (82, 46);
                // the slot's knob is left of its LED; the window's under MIX LEVEL (the right half)
                return std::pair { hueIn (panel, slot.withLeft (slot.getRight() - 44).withTrimmedRight (20)), hueIn (*header, { 32, 0, 40, 34 }) };
            };
            juce::StringArray two;
            for (const auto& theme : themes::builtInThemes())
            {
                themeui::apply (theme, false);
                const auto [inMixer, inWindow] = rings();
                if (inMixer < 0 || inMixer != inWindow)
                    two.add (juce::String (theme.name) + " " + juce::String (inMixer) + "/" + juce::String (inWindow));
                if (shots.isNotEmpty() && theme.name == "LYNX")
                {
                    kit.snap (panel, slot.expanded (4), "574-slot");
                    kit.snap (*header, {}, "574-window");
                }
            }
            kit.check ("#574 one colour in the Mixer and in the window, in every theme of LYNX's", two.isEmpty(), two.joinIntoString (", "));
            themes::Spec fl;
            const auto read = themes::parseFlTheme ("Hue=0\r\nSaturation=0\r\nLightness=-180\r\nHighlight=4494075\r\n", "FL", fl);
            themeui::apply (fl, false);
            const auto [inMixer, inWindow] = rings();
            kit.check ("#574 FL's two colours in a theme of FL Studio's", read && inMixer != inWindow && inWindow >= 20 && inWindow <= 50,
                       juce::String (inMixer) + "/" + juce::String (inWindow));
            const auto again = themeui::fromJson (themeui::toJson (fl));
            kit.check ("#574 ...also after saving it", again && *again == fl);
            themeui::apply (themes::Spec {}, false);
        }

        // ===== the welcome box ==============================================================================================
        {
            juce::StringArray bad;
            int languages = 0, boxes = 0;
            for (const auto& l : i18n::languages())
            {
                i18n::apply (l.id);
                ++languages;
                for (const auto kept : { false, true })
                    for (const auto size : { juce::Point<int> (1408, 880), juce::Point<int> (1280, 720) })
                        for (const auto done : { false, true })
                        {
                            onboardui::WelcomeHost host;
                            host.updatesShown = ! kept;
                            if (kept)
                                host.keep = [] {};
                            if (done)
                                host.scanStatus = [] { return tr ("Plugins: {0} found", { "1892" }); };
                            auto overlay = onboardui::makeWelcomeOverlay (std::move (host));
                            overlay->setSize (size.x, size.y);
                            overlay->setVisible (true);
                            ++boxes;
                            const auto where = juce::String (l.id) + (kept ? " keep " : " ") + juce::String (size.x);
                            textFitLog().clear();
                            checkTextFit (*overlay, where);
                            for (const auto& cut : textFitLog())
                                bad.addIfNotAlreadyThere (cut);
                            textFitLog().clear();
                            auto* card = overlay->findChildWithID ("welcome.card");
                            if (card == nullptr)
                            {
                                bad.add (where + ": no card");
                                continue;
                            }
                            for (auto* a : card->getChildren())
                            {
                                if (! a->isVisible())
                                    continue;
                                if (! card->getLocalBounds().contains (a->getBounds()))
                                    bad.addIfNotAlreadyThere (where + ": " + a->getComponentID() + " " + a->getName() + " outside the box " + a->getBounds().toString());
                                for (auto* b : card->getChildren())
                                    if (a != b && b->isVisible() && a->getBounds().intersects (b->getBounds()))
                                        bad.addIfNotAlreadyThere (where + ": " + a->getBounds().toString() + " over " + b->getBounds().toString());
                                if (a->getComponentID().startsWith ("welcome.choice.")) // the title and the whole description
                                {
                                    juce::AttributedString text;
                                    text.append (a->getDescription(), theme::font (theme::type::body));
                                    juce::TextLayout layout;
                                    layout.createLayout (text, (float) a->getWidth() - 44.0f - juce::jmin (64.0f, (float) a->getHeight() - 16.0f) - 26.0f);
                                    if (layout.getHeight() + theme::font (theme::type::title, true).getHeight() + 4.0f > (float) a->getHeight())
                                        bad.addIfNotAlreadyThere (where + ": " + a->getComponentID() + "'s text is higher than its tile (" + juce::String (a->getHeight()) + ")");
                                }
                            }
                            if (! kept && ! done && size.x == 1408)
                                for (const auto scale : { 1.0f, 1.5f, 2.0f })
                                    if (shots.isNotEmpty() && (scale == 1.0f || juce::String (l.id) == "en" || juce::String (l.id) == "ru" || juce::String (l.id) == "de"))
                                    {
                                        const juce::File file (shots + "-welcome-" + l.id + (scale > 1.0f ? "@" + juce::String (juce::roundToInt (scale * 100.0f)) : juce::String()) + ".png");
                                        file.deleteFile();
                                        if (auto out = file.createOutputStream())
                                            juce::PNGImageFormat().writeImageToStream (card->createComponentSnapshot (card->getLocalBounds(), true, scale), *out);
                                    }
                        }
            }
            i18n::apply (keep.language);
            kit.check ("the welcome box: every caption whole in " + juce::String (languages) + " languages, windows of 1408 x 880 and 1280 x 720", bad.isEmpty(),
                       juce::String (boxes) + " boxes, " + juce::String (bad.size()) + " faults" + (bad.isEmpty() ? juce::String() : ": " + bad.joinIntoString ("; ").substring (0, 2500)));
        }
        Xm190Kit::closeModals();
        return kit.result;
#endif
    }

    // Real windows under a real window manager, the mouse and the keys from xdotool: <part> drag (#569) or focus (#244).
    // `how` (focus): "plain" = as this window manager does it; "release" = the clicked window gets the keyboard when the button
    // comes up, as COSMIC's compositor does since December 2026 (cosmic-comp 4e0995f)
    juce::String round193b2WindowCheck (juce::String& log, const juce::String& shots, const juce::String& part, const juce::String& how)
    {
        Xm190Kit kit { log, shots };
#if ! JUCE_LINUX
        juce::ignoreUnused (part, how);
        return kit.result;
#else
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        // a shell script beside the running app; pumped until it ends (`until`: or until that is true)
        const auto run = [] (const juce::String& script, int maxMs, const std::function<bool()>& until = nullptr) {
            juce::ChildProcess p;
            // (a compositor in a window of another X server gets its mouse there: LYNX_CHECK_INPUT_DISPLAY)
            const auto input = juce::SystemStats::getEnvironmentVariable ("LYNX_CHECK_INPUT_DISPLAY", {});
            if (! p.start (juce::StringArray { "bash", "-c", (input.isNotEmpty() ? "export DISPLAY=" + input + "\n" : juce::String()) + script }))
                return false;
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) maxMs;
            while (p.isRunning() && juce::Time::getMillisecondCounter() < end && ! (until != nullptr && until()))
                Xm190Kit::settle (5);
            if (p.isRunning())
                p.waitForProcessToFinish (3000);
            return true;
        };
        struct Window final : juce::DocumentWindow
        {
            Window (const juce::String& name, juce::Component& content, juce::Point<int> at)
                : juce::DocumentWindow (name, theme::colour::bg1, 0)
            {
                setUsingNativeTitleBar (true);
                setContentNonOwned (&content, true);
                setTopLeftPosition (at);
                setVisible (true);
            }
            void closeButtonPressed() override {}
        };

        // a song of the size where each step of a knob costs a few milliseconds (every edit looks at the whole song)
        const auto bigSong = [] {
            auto song = Song::makeDefault();
            song.mixer.resize (100);
            song.linkTracksToMixer = true;
            while (song.channels.size() < 120)
                song.channels.push_back (song.channels.front());
            song.playlist.clear();
            song.patterns.resize (160);
            for (std::size_t p = 0; p < song.patterns.size(); ++p)
            {
                auto& notes = song.patterns[p].notes;
                notes.clear();
                for (int n = 0; n < 1500; ++n)
                {
                    Note note;
                    note.channel = (int) (p % 120);
                    note.start = n * 12;
                    note.length = 12;
                    notes.push_back (note);
                }
                Clip c;
                c.kind = ClipKind::pattern;
                c.pattern = (int) p;
                c.track = (int) (p % 60);
                c.start = (std::int64_t) (p / 60) * 40000;
                c.length = 18000;
                song.playlist.push_back (c);
            }
            song.mixer[1].effects = { makeEffectSlot (EffectKind::reverb) };
            return song;
        };

        // how it feels, with a real mouse: frames a second of the knob's window and the longest wait for one while the mouse moves
        // 125 and 500 times a second, in a small and in a big song; and the value after a fast drag let go at once is the slow one's
        if (part == "rate")
        {
            struct Counted final : juce::Component
            {
                std::vector<double> frames;
                void paintOverChildren (juce::Graphics&) override { frames.push_back (juce::Time::getMillisecondCounterHiRes()); }
            };
            for (const bool big : { false, true })
            {
                AudioEngine offline (false);
                if (big)
                    offline.setSong (bigSong());
                else
                {
                    auto song = Song::makeDefault();
                    song.mixer[1].effects = { makeEffectSlot (EffectKind::reverb) };
                    offline.setSong (std::move (song));
                }
                Counted header;
                auto controls = makeEffectHeaderControls (offline, 1, 0);
                header.setSize (300, 60);
                header.addAndMakeVisible (*controls);
                controls->setBounds (110, 7, 82, 46);
                Window window ("Effect", header, { 200, 700 });
                Xm190Kit::settle (900);
                const auto at = controls->localAreaToGlobal (juce::Rectangle<int> (36, 1, 34, 34)).getCentre();
                const auto place = "xdotool mousemove " + juce::String (at.getX()) + " " + juce::String (at.getY()) + "\nsleep 0.3\n";
                const juce::String song (big ? "big song" : "small song");
                for (const auto& [rate, pause] : { std::pair { 125, "0.008" }, std::pair { 500, "0.002" } })
                {
                    offline.editSong ([] (Song& s) { s.mixer[1].effects[0].mix = 1.0f; });
                    run (place + "xdotool mousedown 1\n", 5000);
                    header.frames.clear();
                    const auto from = juce::Time::getMillisecondCounterHiRes();
                    run ("a=(); for i in {1.." + juce::String (rate * 3 / 100) + "}; do for k in {1..50}; do a+=(mousemove_relative 0 1 sleep " + pause
                             + "); done; for k in {1..50}; do a+=(mousemove_relative -- 0 -1 sleep " + pause + "); done; done; xdotool \"${a[@]}\"\n",
                         30000);
                    const auto to = juce::Time::getMillisecondCounterHiRes();
                    run ("xdotool mouseup 1\n", 5000);
                    double longest = 0.0, last = from;
                    int n = 0;
                    for (const auto t : header.frames)
                        if (t <= to)
                            longest = juce::jmax (longest, t - last), last = t, ++n;
                    longest = juce::jmax (longest, to - last);
                    log << "rate\t" << song << "\t" << rate << " moves/s\t" << juce::String (n * 1000.0 / (to - from), 1) << " frames/s\tlongest wait " << juce::String (longest, 0) << " ms\n";
                    if (big && rate == 500)
                        kit.check ("#569 a big song, 500 moves a second: painted all along", n * 1000.0 / (to - from) > 10.0 && longest < 500.0,
                                   juce::String (n) + " frames, longest wait " + juce::String (longest, 0) + " ms");
                }
                // 60 px in small steps, slowly and as fast as xdotool goes, the button let go with nothing between
                const auto dragged = [&] (const juce::String& pause) {
                    offline.editSong ([] (Song& s) { s.mixer[1].effects[0].mix = 1.0f; });
                    run (place + "a=(mousedown 1); for i in {1..60}; do a+=(mousemove_relative 0 1" + pause + "); done; xdotool \"${a[@]}\" mouseup 1\n", 20000);
                    Xm190Kit::settle (300);
                    return offline.getSong().mixer[1].effects[0].mix;
                };
                const auto slow = dragged (" sleep 0.02");
                juce::StringArray other;
                for (int k = 0; k < 10; ++k)
                    if (const auto fast = dragged ({}); fast != slow)
                        other.add (juce::String (fast, 4));
                kit.check ("#569 " + song + ": a fast drag let go at once ends where the slow one does, 10 of 10", slow < 0.9f && slow > 0.1f && other.isEmpty(),
                           "slow " + juce::String (slow, 4) + (other.isEmpty() ? juce::String() : ", fast " + other.joinIntoString (" ")));
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
            return kit.result;
        }

        if (part == "drag")
        {
            AudioEngine offline (false);
            offline.setSong (bigSong());
            Xm190Kit::settle (100);
            {
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int k = 0; k < 20; ++k)
                    offline.editSong ([k] (Song& s) { s.mixer[1].effects[0].mix = k % 2 == 0 ? 0.99f : 1.0f; });
                log << "     one step of the knob costs " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 20.0, 2) << " ms\n";
            }
            juce::Component header, slots;
            auto controls = makeEffectHeaderControls (offline, 1, 0);
            header.setSize (300, 60);
            header.addAndMakeVisible (*controls);
            controls->setBounds (110, 7, 82, 46);
            EffectsPanel panel (offline);
            panel.setTrack (1);
            slots.setSize (300, 420);
            slots.addAndMakeVisible (panel);
            panel.setBounds (0, 0, 300, 420);
            Window first ("Effect", header, { 200, 700 }), second ("Slots", slots, { 700, 400 });
            Xm190Kit::settle (900);
            const auto slot = panel.slotBoundsForCheck (0);
            const std::tuple<const char*, juce::Component*, juce::Rectangle<int>> knobs[] {
                { "MIX LEVEL in the effect's window", controls.get(), { 36, 1, 34, 34 } },
                { "the mix knob of the Mixer's slot", &panel, juce::Rectangle<int> (18, 18).withCentre ({ slot.getRight() - 34, slot.getCentreY() }) }
            };
            int index = 0;
            for (const auto& [name, component, area] : knobs)
            {
                ++index;
                offline.editSong ([] (Song& s) { s.mixer[1].effects[0].mix = 1.0f; });
                Xm190Kit::settle (300);
                const auto at = component->localAreaToGlobal (area);
                const auto base = shots + "-569-" + juce::String (index);
                const auto grab = [&] (const juce::String& what) {
                    return "import -window root -crop " + juce::String (at.getWidth() + 60) + "x" + juce::String (at.getHeight() + 40) + "+" + juce::String (at.getX() - 30) + "+"
                           + juce::String (at.getY() - 20) + " +repage '" + base + "-" + what + ".png'\n";
                };
                // down 90 px, then the hand trembles for two seconds, a move about every 2 ms; the picture is taken meanwhile
                // (at rest first, the mouse elsewhere: the ring's colour in the window as it is on the screen, issue #574)
                const auto script = "xdotool mousemove 5 5\nsleep 0.4\n" + grab ("rest") + "xdotool mousemove " + juce::String (at.getCentreX()) + " " + juce::String (at.getCentreY()) + "\nsleep 0.4\n" + grab ("before")
                                    + "a=(mousedown 1); for i in {1..90}; do a+=(mousemove_relative 0 1 sleep 0.002); done\n"
                                      "for i in {1..500}; do a+=(mousemove_relative 0 1 sleep 0.002 mousemove_relative -- 0 -1 sleep 0.002); done\n"
                                      "xdotool \"${a[@]}\" & p=$!\nsleep 1.3\n"
                                    + grab ("middle") + "kill -0 $p && echo still > '" + base + "-still.txt'\nwait $p\n";
                const juce::File still (base + "-still.txt");
                still.deleteFile();
                run (script, 60000);
                const auto inTime = still.existsAsFile();
                const auto held = offline.getSong().mixer[1].effects[0].mix;
                run ("sleep 0.6\n" + grab ("held") + "xdotool mouseup 1\nsleep 0.3\n", 20000);
                Xm190Kit::settle (400);
                const auto differ = [&] (const char* a, const char* b) {
                    const auto x = juce::ImageFileFormat::loadFrom (juce::File (base + "-" + a + ".png")), y = juce::ImageFileFormat::loadFrom (juce::File (base + "-" + b + ".png"));
                    if (! x.isValid() || ! y.isValid() || x.getBounds() != y.getBounds())
                        return -1;
                    int n = 0;
                    for (int j = 0; j < x.getHeight(); ++j)
                        for (int i = 0; i < x.getWidth(); ++i)
                        {
                            const auto p = x.getPixelAt (i, j), q = y.getPixelAt (i, j);
                            n += std::abs (p.getRed() - q.getRed()) + std::abs (p.getGreen() - q.getGreen()) + std::abs (p.getBlue() - q.getBlue()) > 90 ? 1 : 0;
                        }
                    return n;
                };
                const auto rest = juce::ImageFileFormat::loadFrom (juce::File (base + "-rest.png"));
                int blue = 0, warm = 0;
                for (int j = 0; j < rest.getHeight(); ++j)
                    for (int i = 0; i < rest.getWidth(); ++i)
                        if (const auto p = rest.getPixelAt (i, j); p.getSaturation() > 0.35f && p.getBrightness() > 0.45f)
                        {
                            blue += std::abs (p.getHue() - theme::colour::info.getHue()) < 0.04f ? 1 : 0;
                            warm += p.getHue() < 0.17f || p.getHue() > 0.95f ? 1 : 0; // (orange, red)
                        }
                kit.check ("#574 " + juce::String (name) + ": blue at rest", blue > 30 && warm < 5, juce::String (blue) + " px blue, " + juce::String (warm) + " px orange or red");
                const auto turned = differ ("before", "middle"), end = differ ("before", "held"), late = differ ("middle", "held");
                const auto what = "#569 " + juce::String (name);
                kit.check (what + ": the drag reached it", held < 0.8f && inTime && end > 12, "mix " + juce::String (held, 2) + (inTime ? "" : ", the drag was over too soon") + ", " + juce::String (end) + " px");
                // (the picture in the middle of the drag is the one of the hand at rest, but for a point or two of its value)
                kit.check (what + ": turned while dragging", turned > 12 && late >= 0 && late * 4 < end,
                           juce::String (turned) + " px changed in the middle of the drag, " + juce::String (end) + " px held still, " + juce::String (late) + " px between those two");
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
            return kit.result;
        }

        // ----- focus (#244): the Mixer's slots in a window beside the main one, a middle click on an empty slot, then typing
        AudioEngine offline (false);
        offline.setSong (Song::makeDefault());
        juce::Component desk, slots;
        desk.setSize (900, 600);
        EffectsPanel panel (offline);
        panel.setTrack (1);
        slots.setSize (300, 520);
        slots.addAndMakeVisible (panel);
        panel.setBounds (0, 0, 300, 520);
        Window main ("LYNX SHARE check", desk, { 60, 60 });
        setMainWindowForOwnership (&main);
        Window second ("Mixer check", slots, { 1050, 200 });
        Xm190Kit::settle (1500);
        auto* mixer = panel.getPeer();
        kit.check ("#244 the Mixer is a window of its own", mixer != nullptr && mixer != main.getPeer());
        if (mixer != nullptr)
        {
            for (int round = 1; round <= 3; ++round)
            {
                const auto turn = "#244 " + how + ", click " + juce::String (round) + ": ";
                const auto at = panel.localPointToGlobal (panel.slotBoundsForCheck (2 + round).withTrimmedRight (80).getCentre());
                run ("xdotool mousemove " + juce::String (at.x) + " " + juce::String (at.y) + "\nsleep 0.2\nxdotool mousedown 2\n", 5000);
                juce::DocumentWindow* window = nullptr;
                for (int k = 0; k < 200 && window == nullptr; ++k)
                {
                    Xm190Kit::settle (10);
                    window = findToolWindow ("slotsearch");
                }
                kit.check (turn + "the search opens", window != nullptr);
                if (window == nullptr)
                {
                    run ("xdotool mouseup 2\n", 3000);
                    break;
                }
                Xm190Kit::settle (150); // (a click takes about that long)
                run ("xdotool mouseup 2\n", 3000);
                if (how == "release")
                    run ("xdotool windowfocus " + juce::String ((juce::int64) (juce::pointer_sized_int) mixer->getNativeHandle()) + "\n", 3000);
                Xm190Kit::settle (900);
                const auto active = window->getPeer() != nullptr && window->getPeer()->isFocused();
                run ("xdotool type --delay 40 limit\n", 8000);
                Xm190Kit::settle (300);
                juce::TextEditor* box = nullptr;
                const std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                    for (auto* child : c.getChildren())
                    {
                        if (auto* t = dynamic_cast<juce::TextEditor*> (child); t != nullptr && box == nullptr)
                            box = t;
                        find (*child);
                    }
                };
                find (*window);
                kit.check (turn + "the search has the keyboard", active);
                kit.check (turn + "what is typed is in its box", box != nullptr && box->getText() == "limit", box != nullptr ? "\"" + box->getText() + "\"" : juce::String ("no box"));
                if (shots.isNotEmpty() && round == 1)
                    run ("import -window root '" + shots + "-244-" + how + ".png'\n", 20000);
                delete findToolWindow ("slotsearch");
                Xm190Kit::settle (500);
            }
        }
        setMainWindowForOwnership (nullptr);
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return kit.result;
#endif
    }
