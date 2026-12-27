    // Round 193b (0.1.36, the small interface issues of 26 December): --round193btest <report> [<shot prefix>] and
    // --selftest "round193b". Included in the app class of Main.cpp after Round190xmCheck.inc (its Xm190Kit).
    //  #560 the Piano roll's play button while playing, in every built-in theme; the other lit icon buttons with it
    //  #562 a window with a system title bar doesn't show its title again inside; the "no title bar" hint in full
    //  #563 "Rename, color and icon of the selected Playlist track" as an action
    //  #564 a right-click on a track's record button opens the audio input's menu
    //  #566 the version in the window's title
    //  #557 one icon for a track and its insert
    //  #559 the marks before In / Out / Send in a track's header
    // The parts that need this round's own headers are left out (and red) where those don't exist: this file also builds on
    // the commit before the changes, for the red run.
    juce::String round193bCheck (juce::String& log, const juce::String& shots = {})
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
            themes::Palette palette = theme::currentPalette();
            int extra = headerwidth::extra;
            bool draggable = headerwidth::draggable;
            bool room = toolbarextras::headerRoom, version = workflowextras::extraOn ("general.titleVersion").value_or (false);
            ~Keep()
            {
                theme::setPalette (palette);
                toolbarextras::headerRoom = room;
                headerwidth::extra = extra;
                headerwidth::draggable = draggable;
                layoutstyle::setCurrent (style);
                workflowextras::setExtra ("general.titleVersion", version);
            }
        } keep;

        const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), right = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
        const auto luminance = [] (juce::Colour c) { return themes::relativeLuminance (c.getARGB()); };
        // the best contrast between a button's glyph and what is right behind it (its fill), over the panel's colour
        const auto glyphContrast = [&luminance] (juce::Component& button, juce::Colour behind) {
            juce::Image im (juce::Image::ARGB, button.getWidth() * 2, button.getHeight() * 2, true);
            {
                juce::Graphics g (im);
                g.fillAll (behind);
                g.addTransform (juce::AffineTransform::scale (2.0f));
                button.paintEntireComponent (g, false);
            }
            // the fill: the commonest colour of the middle
            std::map<juce::uint32, int> counts;
            const auto middle = im.getBounds().reduced (im.getWidth() / 5, im.getHeight() / 5);
            for (int y = middle.getY(); y < middle.getBottom(); ++y)
                for (int x = middle.getX(); x < middle.getRight(); ++x)
                    ++counts[im.getPixelAt (x, y).getARGB()];
            juce::uint32 fill = 0;
            int most = 0;
            for (const auto& [c, n] : counts)
                if (n > most)
                    fill = c, most = n;
            const auto base = luminance (juce::Colour (fill));
            double best = 1.0;
            int marked = 0;
            for (const auto& [c, n] : counts)
            {
                const auto l = luminance (juce::Colour (c));
                const auto ratio = (std::max (l, base) + 0.05) / (std::min (l, base) + 0.05);
                if (n >= 4)
                    best = std::max (best, ratio);
                if (ratio >= 1.5)
                    marked += n;
            }
            return std::pair<double, int> { best, marked };
        };

        AudioEngine offline (false);
        {
            auto song = Song::makeDefault();
            song.mixer.resize (juce::jmax ((std::size_t) 12, song.mixer.size()));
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
        settle (80);

        // ===== #560: the Piano roll's play button while playing =============================================================
        {
            // (the Piano roll follows the transport only while it is on the screen)
            ui.addToDesktop (0);
            ui.setVisible (true);
            ui.showPanelsForSnapshot ({ workspace::Panel::pianoRoll });
            settle (80);
            auto& roll = ui.getPianoRollForSnapshot();
            IconButton* play = nullptr;
            for (auto* c : roll.getChildren())
                if (auto* b = dynamic_cast<IconButton*> (c); b != nullptr && b->getName() == "play")
                    play = b;
            kit.check ("#560 the Piano roll has its play button", play != nullptr && play->getWidth() > 0);
            if (play != nullptr)
            {
                const auto was = play->getIcon();
                auto& playing = offline.getTransport().playing;
                const auto show = [&] (bool on) {
                    playing = on;
                    for (int k = 0; k < 40 && play->getToggleState() != on; ++k)
                        settle (20);
                };
                show (true);
                kit.check ("#560 lit while playing", play->getToggleState());
                kit.check ("#560 ...with the pause sign: a click pauses", play->getIcon() == Icon::pause);
                // the main play button's look is the measure, in every built-in theme and two more accents
                std::vector<themes::Spec> looks = themes::builtInThemes();
                for (const auto accent : { 0xff2f6fedu, 0xffffffffu, 0xff101014u })
                {
                    themes::Spec s;
                    s.name = "accent " + themes::toHex (accent);
                    s.accent = accent;
                    looks.push_back (s);
                }
                juce::StringArray bad, all;
                int shot = 0;
                for (const auto& look : looks)
                {
                    theme::setPalette (themes::paletteFor (look));
                    const auto [ratio, marked] = glyphContrast (*play, colour::bg2);
                    const auto line = juce::String (look.name) + " " + juce::String (ratio, 1) + ":1, " + juce::String (marked) + " px";
                    all.add (line);
                    if (ratio < 3.0 || marked < 20)
                        bad.add (line);
                    if (shot++ < 4 || &look == &looks.back())
                        kit.snap (roll, roll.getLocalBounds().removeFromTop (60).removeFromLeft (520), "560-playing-" + juce::String (shot));
                }
                theme::setPalette (keep.palette);
                kit.check ("#560 its sign stands out from its fill (3:1) in " + juce::String ((int) looks.size()) + " themes", bad.isEmpty(),
                           (bad.isEmpty() ? all : bad).joinIntoString ("; "));
                show (false);
                kit.check ("#560 stopped: the play sign again", ! play->getToggleState() && play->getIcon() == was);
            }
            // the same fault elsewhere: every icon button of the panels, lit
            {
                juce::StringArray faint;
                int seen = 0;
                const auto sweep = [&] (const juce::String& where) {
                    std::vector<juce::Component*> stack { &ui };
                    while (! stack.empty())
                    {
                        auto* c = stack.back();
                        stack.pop_back();
                        for (auto* k : c->getChildren())
                            if (k->isVisible())
                                stack.push_back (k);
                        auto* b = dynamic_cast<IconButton*> (c);
                        if (b == nullptr || ! b->isEnabled() || b->getWidth() < 10 || b->getHeight() < 10)
                            continue;
                        const auto on = b->getToggleState();
                        if (on || ! b->isSwitchForCheck())
                            continue;
                        const auto [offRatio, offMarked] = glyphContrast (*b, colour::bg2);
                        b->setToggleState (true, juce::dontSendNotification);
                        const auto [ratio, marked] = glyphContrast (*b, colour::bg2);
                        b->setToggleState (false, juce::dontSendNotification);
                        ++seen;
                        if (offRatio >= 1.8 && offMarked >= 20 && (ratio < 1.8 || marked < 10))
                            faint.addIfNotAlreadyThere (where + ": " + b->getName() + " " + juce::String (ratio, 2) + ":1");
                    }
                };
                for (const auto panel : { workspace::Panel::pianoRoll, workspace::Panel::playlist, workspace::Panel::mixer, workspace::Panel::channelRack })
                {
                    ui.showPanelsForSnapshot ({ panel });
                    settle (60);
                    sweep ("panel " + juce::String ((int) panel));
                }
                kit.check ("#560 no other icon button loses its sign when lit (" + juce::String (seen) + " looked at)", seen >= 20 && faint.isEmpty(),
                           faint.joinIntoString ("; "));
            }
#if JUCE_WINDOWS
            // Settings opens in front of LYNX's own main window. (round191m's wheel check puts its Settings page on top, so that
            // another program's window doesn't get the wheel; a fault of LYNX's own order has to be seen here)
            showSettings (offline, SettingsPage::general);
            settle (200);
            auto* settings = findToolWindow ("settings");
            auto* main = ui.getWindowHandle();
            auto* own = settings != nullptr ? settings->getWindowHandle() : nullptr;
            kit.check ("Settings opens in front of LYNX's main window", settings != nullptr && settings->isVisible() && main != nullptr && own != nullptr
                                                                             && nativeWindowAbove (own, main) && ! nativeWindowAbove (main, own));
            closeToolWindow ("settings");
            settle (40);
#endif
            ui.setVisible (false);
            ui.removeFromDesktop();
        }

        // ===== #563 / #564 / #557 / #559: the Playlist's track headers =====================================================
        {
            ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
            settle (80);
            auto& pl = ui.getPlaylistForSnapshot();
            toolbarextras::headerRoom = true;
            offline.editSong ([] (Song& s) {
                s.linkTracksToMixer = true;
                if (s.playlistTracks.size() < 4)
                    s.playlistTracks.resize (4);
                const char* names[] = { "Vocals", "Bass", "Pad" };
                for (int t = 0; t < 3; ++t)
                {
                    s.playlistTracks[(std::size_t) t].name = names[t];
                    trackmodes::makeAudioTrack (s, t);
                }
            });
            settle();
            const auto trackOf = [&offline] (int t) { return offline.getSong().playlistTracks[(std::size_t) t]; };
            const auto insertOf = [&offline, &trackOf] (int t) { return offline.getSong().mixer[(std::size_t) juce::jmax (0, trackOf (t).mixerTrack)]; };
            kit.check ("three audio tracks with their inserts", trackOf (0).mixerTrack > 0 && trackOf (1).mixerTrack > 0 && trackOf (2).mixerTrack > 0);

            // ---- #563
            {
                const auto alert = []() { return dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent()); };
                pl.selectTracksForSnapshot ({ 1 });
                const auto known = pl.runActionForCheck ("playlist.renameTrack");
                settle();
                auto* box = alert();
                auto* editor = box != nullptr ? box->getTextEditor ("name") : nullptr;
                kit.check ("#563 the action opens the selected track's name, color and icon window", known && editor != nullptr && editor->getText() == "Bass",
                           editor != nullptr ? editor->getText() : juce::String (known ? "no window" : "no such action"));
                if (editor != nullptr)
                {
                    editor->setText ("Sub", false);
                    box->exitModalState (1);
                    settle (60);
                    kit.check ("#563 ...a new name goes to the track", trackOf (1).name == "Sub", trackOf (1).name);
                }
                Xm190Kit::closeModals();
                pl.selectTracksForSnapshot ({});
                pl.selectForSnapshot ({});
                (void) pl.runActionForCheck ("playlist.renameTrack");
                settle();
                kit.check ("#563 without a selected track: no window", alert() == nullptr);
                Xm190Kit::closeModals();
            }

            // ---- #564
            {
                pl.setTrackHeightsForCheck ({ 0, 1, 2 }, 110);
                settle();
                const auto placeOf = [&pl] (const char* part) {
                    const auto y0 = pl.trackYForSnapshot (0);
                    for (int y = y0; y < y0 + pl.heightOfForCheck (0); y += 2)
                        for (int x = 0; x < pl.headerWidthForSnapshot(); x += 2)
                            if (juce::StringArray::fromTokens (pl.headerPartsAtForCheck (0, { x, y }), ",", {}).contains (part))
                                return juce::Point<int> { x + 2, y + 2 };
                    return juce::Point<int> { -1, -1 };
                };
                // what is open: windows and menus, by their items' names
                const auto opened = [&settle]() -> juce::String {
                    settle (120);
                    juce::StringArray texts;
                    std::function<void (juce::Component*)> read = [&] (juce::Component* c) {
                        if (auto* h = c->getAccessibilityHandler(); h != nullptr && h->getTitle().isNotEmpty())
                            texts.addIfNotAlreadyThere (h->getTitle());
                        for (auto* k : c->getChildren())
                            read (k);
                    };
                    auto* modal = juce::ModalComponentManager::getInstance();
                    for (int k = 0; k < modal->getNumModalComponents(); ++k)
                        read (modal->getModalComponent (k));
                    return texts.joinIntoString (" | ");
                };
                const auto press = [&] (juce::Point<int> at, juce::ModifierKeys mods) {
                    pl.mouseDown (Xm190Kit::event (pl, at, mods));
                    pl.mouseUp (Xm190Kit::event (pl, at, {}));
                    const auto what = opened();
                    Xm190Kit::closeModals();
                    return what;
                };
                const auto arm = placeOf ("arm");
                kit.check ("#564 the track's header has its record button", arm.x >= 0);
                if (arm.x >= 0)
                {
                    mixerinput::showMenu (offline, trackOf (0).mixerTrack, &pl); // the mixer's input slot
                    const auto wanted = opened();
                    Xm190Kit::closeModals();
                    const auto armed = offline.isInsertArmed (trackOf (0).mixerTrack);
                    const auto got = press (arm, right);
                    kit.check ("#564 a right-click on it opens what the mixer's input slot opens", wanted.isNotEmpty() && got == wanted, "\"" + got + "\" / \"" + wanted + "\"");
                    kit.check ("#564 ...and arms nothing", offline.isInsertArmed (trackOf (0).mixerTrack) == armed);
                    juce::ignoreUnused (left);
                }
            }

            // ---- #557: one icon for the pair
            {
                const auto icons = [&] (int t) { return juce::String (trackOf (t).icon) + " / " + juce::String (insertOf (t).icon); };
                offline.editSong ([] (Song& s) { s.playlistTracks[0].icon = 7; });
                settle();
                kit.check ("#557 a track's new icon is its insert's too", icons (0) == "7 / 7", icons (0));
                offline.editSong ([] (Song& s) { s.mixer[(std::size_t) s.playlistTracks[0].mixerTrack].icon = 12; });
                settle();
                kit.check ("#557 an insert's new icon is its track's too", icons (0) == "12 / 12", icons (0));
                offline.editSong ([] (Song& s) { s.playlistTracks[0].name = "Lead vocals"; });
                settle();
                kit.check ("#557 a new name keeps the icon", icons (0) == "12 / 12" && insertOf (0).name == "Lead vocals", icons (0) + " " + insertOf (0).name);
                offline.editSong ([] (Song& s) { s.playlistTracks[0].icon = 0; });
                settle();
                kit.check ("#557 the icon taken off one side: off both", icons (0) == "0 / 0", icons (0));
                offline.editSong ([] (Song& s) { s.playlistTracks[0].icon = 7; s.playlistTracks[1].icon = 21; });
                settle();
                ui.showPanelsForSnapshot ({ workspace::Panel::playlist, workspace::Panel::mixer });
                settle (80);
                kit.snap (ui, {}, "557-playlist-and-mixer");
                ui.showPanelsForSnapshot ({ workspace::Panel::playlist });
                settle (60);
            }

            // ---- #559, three situations: In 1-2 and Out Master; nothing at all; In 3, a bus and a sidechain without the Master.
            // Tracks 1 to 3 in a dark track colour, 4 to 6 in a light one
            {
                offline.editSong ([] (Song& s) {
                    if (s.playlistTracks.size() < 6)
                        s.playlistTracks.resize (6);
                    for (int t = 3; t < 6; ++t)
                        trackmodes::makeAudioTrack (s, t);
                    const char* names[] = { "Vocals", "Room", "Bass", "Vocals 2", "Room 2", "Bass 2" };
                    for (int t = 0; t < 6; ++t)
                    {
                        auto& track = s.playlistTracks[(std::size_t) t];
                        track.name = names[t];
                        track.icon = 0;
                        track.colour = t < 3 ? 0xff1f3a5f : 0xfff2e2a0;
                        auto& m = s.mixer[(std::size_t) track.mixerTrack];
                        m.name = names[t];
                        m.icon = 0;
                        m.colour = track.colour;
                        m.inputChannel = t % 3 == 0 ? 0 : t % 3 == 2 ? 2 : -1;
                        m.inputStereo = t % 3 == 0;
                        m.toMaster = t % 3 == 0;
                        m.sends.clear();
                        if (t % 3 == 2)
                        {
                            MixerSend bus, duck;
                            bus.target = s.playlistTracks[0].mixerTrack;
                            bus.level = 0.8f;
                            duck.target = s.playlistTracks[1].mixerTrack;
                            duck.level = 0.0f;
                            m.sends = { bus, duck };
                        }
                    }
                });
                headerwidth::draggable = true; // (the I/O column needs a wider header, as in the report's picture)
                headerwidth::extra = 200;
                pl.trackHeaderLayoutChanged();
                pl.selectTracksForSnapshot ({});
                pl.setTrackHeightsForCheck ({ 0, 1, 2, 3, 4, 5 }, 78);
                settle (80);
                const auto header = [&] {
                    return juce::Rectangle<int> (0, pl.trackYForSnapshot (0), pl.headerWidthForSnapshot(), pl.trackYForSnapshot (6) - pl.trackYForSnapshot (0));
                };
                // the marks' column (the first 18 px of the I/O column): how much of it has the hue of `c` (bright: a dark track colour of the same hue is none)
                const auto marked = [&] (int track, juce::Colour c) {
                    const auto io = pl.trackIoForCheck (track);
                    if (io.isEmpty())
                        return -1;
                    const auto im = pl.createComponentSnapshot (io.withWidth (18), true, 2.0f);
                    int n = 0;
                    for (int y = 0; y < im.getHeight(); ++y)
                        for (int x = 0; x < im.getWidth(); ++x)
                            if (const auto p = im.getPixelAt (x, y); p.getSaturation() > 0.4f && p.getBrightness() > 0.5f && std::abs (p.getHue() - c.getHue()) < 0.06f)
                                ++n;
                    return n;
                };
                kit.check ("#559 the I/O column shows", ! pl.trackIoForCheck (0).isEmpty() && ! pl.trackIoForCheck (5).isEmpty(), pl.trackIoForCheck (0).toString());
                {
                    juce::String numbers;
                    bool inputs = true, outputs = true;
                    for (int t = 0; t < 6; ++t)
                    {
                        const auto blue = marked (t, colour::info), accent = marked (t, colour::accent);
                        numbers << (t > 0 ? ", " : "") << "track " << t + 1 << " in " << blue << " out " << accent;
                        inputs = inputs && (t % 3 == 1 ? blue == 0 : blue >= 12);
                        outputs = outputs && (t % 3 == 1 ? accent == 0 : accent >= 12);
                    }
                    kit.check ("#559 a chosen input is marked in the cables' blue, none isn't", inputs, numbers);
                    kit.check ("#559 a route out is marked in the accent, none isn't", outputs, numbers);
                }
                // the best contrast of anything in `area` with its commonest colour (what it sits on)
                const auto contrastIn = [&] (juce::Component& c, juce::Rectangle<int> area) {
                    const auto im = c.createComponentSnapshot (area, true, 3.0f);
                    std::map<juce::uint32, int> counts;
                    for (int y = 0; y < im.getHeight(); ++y)
                        for (int x = 0; x < im.getWidth(); ++x)
                            ++counts[im.getPixelAt (x, y).getARGB()];
                    juce::uint32 under = 0;
                    int most = 0;
                    for (const auto& [colourOf, n] : counts)
                        if (n > most)
                            under = colourOf, most = n;
                    float best = 1.0f;
                    for (const auto& [colourOf, n] : counts)
                        if (n >= 9) // (a pixel of the screen, or more)
                            best = juce::jmax (best, theme::contrast (juce::Colour (colourOf), juce::Colour (under)));
                    return best;
                };
                // every In / Out / Send mark and the arm and input buttons, on the dark and the light track colour
                const auto marksRead = [&] (const juce::String& theme) {
                    juce::String low;
                    for (int t = 0; t < 6; ++t)
                    {
                        const auto io = pl.trackIoForCheck (t);
                        for (int row = 0; row < (t % 3 == 2 ? 4 : 2); ++row)
                            if (const auto c = contrastIn (pl, { io.getX() + 4, io.getY() + row * 13, 7, 13 }); c < 2.95f)
                                low << "track " << t + 1 << " mark " << row + 1 << " " << juce::String (c, 2) << "; ";
                    }
                    kit.check ("#559 " + theme + ": every mark stands out 3:1", low.isEmpty(), low);
                    low.clear();
                    for (int t = 0; t < 6; ++t)
                        for (const auto& [box, what] : { std::pair { pl.trackInputForCheck (t), "input" }, std::pair { pl.trackArmForCheck (t), "arm" } })
                            if (const auto c = box.isEmpty() ? 0.0f : contrastIn (pl, box); c < 2.95f)
                                low << "track " << t + 1 << " " << what << " " << juce::String (c, 2) << "; ";
                    kit.check (theme + ": the arm and input buttons beside S and M stand out 3:1 on any track colour", low.isEmpty(), low);
                };
                // the cables beside the Playlist, the third track selected (an input, a bus, a sidechain)
                const auto cablesWere = routecables::on;
                workflowextras::setExtra ("playlist.routingCables", true);
                ui.applyRoutingCables();
                pl.selectTrack (2);
                settle (80);
                auto& cables = ui.routingCablesForCheck();
                kit.check ("#559 the cables show", cables.isVisible() && ! cables.layout().cables.empty(), juce::String ((int) cables.layout().cables.size()));
                const auto looks = [&] (const juce::String& theme) {
                    marksRead (theme);
                    if (theme == "light")
                        if (const auto c = contrastIn (cables, cables.getLocalBounds()); c < 2.95f)
                            kit.check ("#559 light: the cables stand out 3:1", false, juce::String (c, 2));
                    kit.snap (pl, header(), "559-" + theme);
                    kit.snap (pl, {}, "559-whole-" + theme);
                    const auto area = ui.getLocalArea (&cables, cables.getLocalBounds()).withWidth (cables.getWidth() + pl.headerWidthForSnapshot()).withHeight (header().getBottom() + 60);
                    kit.snap (ui, area, "559-cables-" + theme);
                };
                looks ("dark");
                theme::setPalette (themes::paletteFor (themes::builtInThemes()[6])); // (Light)
                looks ("light");
                theme::setPalette (keep.palette);
                workflowextras::setExtra ("playlist.routingCables", cablesWere);
                ui.applyRoutingCables();
                settle (40);
                // the header alone, no track selected (the picture for the issue)
                pl.selectTracksForSnapshot ({});
                settle (40);
                kit.snap (pl, header(), "559-answer");
            }
        }

        // ===== #566: the version in the title ==============================================================================
        {
            juce::DocumentWindow window ("LYNX SHARE", juce::Colours::black, 0, false);
            window.setContentNonOwned (&ui, false);
            const auto version = getApplicationVersion();
            const auto title = [&] (const juce::String& project, bool on) {
                workflowextras::setExtra ("general.titleVersion", on);
                ui.setProjectNameForSnapshot (project);
                offline.markSaved();
                settle();
                ui.setProjectNameForSnapshot (project);
                return window.getName();
            };
            kit.check ("#566 off: the title as it was", title ("My song", false).startsWith ("LYNX SHARE - My song"), window.getName());
            kit.check ("#566 on: the version, then the project", title ("My song", true).startsWith ("LYNX SHARE " + version + " - My song"), window.getName());
            const auto untitled = title ({}, true);
            kit.check ("#566 on, a project without a name", untitled.startsWith ("LYNX SHARE " + version) && ! untitled.contains (version + " -"), untitled);
            kit.check ("#566 the switch is in Settings", workflowextras::extraOn ("general.titleVersion").has_value());
            kit.check ("#566 the first window's title is made again when the setting changes",
                       (workflowextras::setExtra ("general.titleVersion", false), settle(), ! window.getName().contains (version)), window.getName());
            window.clearContentComponent();
        }

        // ===== Customize › Pinned actions: the explanation whole in every language and font (ru, de; on Windows nl, pl, pt-BR) =
        {
            const auto langWas = i18n::current();
            juce::StringArray cut;
            for (const auto& l : i18n::languages())
            {
                i18n::apply (l.id);
                toolbarlayout::Layout layout;
                layout.pins.push_back ({ "panel.mixer", "Mixer", false });
                toolbar::CustomizePanel::Host host;
                host.layout = [&layout] { return layout; };
                host.setLayout = [&layout] (const toolbarlayout::Layout& changed) { layout = changed; };
                toolbar::CustomizePanel panel (host, 1);
                // with letters up to 40 % wider than here: Windows' font is wider than Linux', and this has to hold for any
                panel.setTopLeftPosition (0, 0);
                for (const auto stretch : { 1.0f, 1.15f, 1.4f })
                    if (const auto note = panel.pinNoteForCheck (stretch); ! note.whole || note.bottom > note.next || note.lines < 1 || note.lines > 4)
                        cut.add (juce::String (l.id) + " x" + juce::String (stretch, 2) + ": " + juce::String (note.lines) + " lines, end " + juce::String (note.bottom) + ", next row "
                                 + juce::String (note.next) + (note.whole ? "" : ", letters missing"));
                panel.pinNoteForCheck (1.0f);
                if (const juce::String id (l.id); id == "ru" || id == "de" || id == "fr" || id == "tr" || id == "nl" || id == "pl" || id == "pt-BR")
                    kit.snap (panel, {}, "customize-pins-" + id);
            }
            i18n::apply (langWas);
            kit.check ("Customize's explanation of the pinned actions is whole in every language", cut.isEmpty(), cut.joinIntoString ("; "));
        }

        // ===== #562: a window with a system title bar has its name there only ==============================================
        {
            const auto shown = [] {
                std::vector<juce::Component*> list;
                auto& desktop = juce::Desktop::getInstance();
                for (int k = 0; k < desktop.getNumComponents(); ++k)
                    if (auto* c = desktop.getComponent (k); c != nullptr && c->isVisible())
                        list.push_back (c);
                return list;
            };
            // a label of the window with the window's own name (or the reverse), near its top
            const auto titleInside = [] (juce::TopLevelWindow& w) -> juce::String {
                std::function<juce::String (juce::Component*)> find = [&] (juce::Component* c) -> juce::String {
                    if (auto* l = dynamic_cast<juce::Label*> (c); l != nullptr && l->isVisible() && l->getWidth() > 0 && l->getText().trim().isNotEmpty()
                                                                  && w.getLocalPoint (l, juce::Point<int>()).y < 80
                                                                  && (l->getText().trim() == w.getName() || l->getText().startsWith (w.getName() + " ") || l->getText().startsWith (w.getName() + ":")))
                        return l->getText();
                    for (auto* k : c->getChildren())
                        if (k->isVisible())
                            if (const auto t = find (k); t.isNotEmpty())
                                return t;
                    return {};
                };
                return find (&w);
            };
            juce::StringArray doubles, looked;
            const auto look = [&] (const juce::String& name, const std::function<void()>& open) {
                const auto before = shown();
                open();
                settle (120);
                bool any = false;
                for (auto* c : shown())
                    if (std::find (before.begin(), before.end(), c) == before.end())
                        if (auto* w = dynamic_cast<juce::DocumentWindow*> (c); w != nullptr && w->isUsingNativeTitleBar())
                        {
                            any = true;
                            if (const auto t = titleInside (*w); t.isNotEmpty())
                                doubles.add (name + ": \"" + w->getName() + "\" and \"" + t + "\"");
                            kit.snap (*w, {}, "562-" + name);
                        }
                if (any)
                    looked.add (name);
                Xm190Kit::closeModals();
                for (auto* c : shown())
                    if (std::find (before.begin(), before.end(), c) == before.end())
                        if (auto* w = dynamic_cast<juce::DocumentWindow*> (c))
                            w->closeButtonPressed();
                settle (60);
            };
            offline.editSong ([] (Song& s) {
                if (s.channels.empty())
                    s.channels.emplace_back();
                s.channels[0].name = "Kick";
                Note n;
                n.length = ppq;
                if (s.patterns.empty())
                    s.patterns.emplace_back();
                s.patterns[0].notes = { n };
            });
            look ("audio-check", [&] { showAudioCheck (offline); });
            look ("strum", [&] { showNoteTool (offline, NoteTool::strum, { 0 }, ticksPerStep); });
            look ("quantize", [&] { showNoteTool (offline, NoteTool::quantize, { 0 }, ticksPerStep); });
            look ("project-files", [&] { showProjectFilesWindow ({ {}, "My song", {} }, {}); });
            look ("missing-files", [&] {
                MissingFilesInfo info;
                MissingFile f;
                f.path = "/music/kick.wav";
                f.usedBy = { "Kick" };
                info.files = { f };
                info.projectName = "My song";
                showMissingFilesDialog (std::move (info), {});
            });
            look ("other-apps", [&] { showOtherAppsExportDialog (offline, juce::File::getSpecialLocation (juce::File::tempDirectory), "My song"); });
            ChannelRackComponent rack (offline);
            rack.setSize (700, 300);
            look ("euclidean", [&] { rack.showEuclideanFill (0); });
            // those of the menus
            const auto menuItem = [&ui] (const juce::String& start) -> std::function<void()> {
                const auto names = ui.getMenuNamesForSnapshot();
                std::function<std::function<void()> (const juce::PopupMenu&)> find = [&] (const juce::PopupMenu& m) -> std::function<void()> {
                    for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
                    {
                        if (it.getItem().subMenu != nullptr)
                        {
                            if (auto a = find (*it.getItem().subMenu))
                                return a;
                        }
                        else if (it.getItem().action && it.getItem().text.startsWith (start))
                            return it.getItem().action;
                    }
                    return {};
                };
                for (int i = 0; i < names.size(); ++i)
                    if (auto a = find (ui.menuForCheck (i, names[i])))
                        return a;
                return [] {};
            };
            ui.setVisible (true);
            for (const auto* item : { "Undo history", "Versions", "Reference match" })
                look (juce::String (item).toLowerCase().replaceCharacter (' ', '-'), menuItem (tr (item)));
 #if JUCE_LINUX
            // (JUCE writes the hint only where the display knows its name, which a window manager brings: the self-test's bare display
            // has none, and whether something had asked for it before was chance. This read makes the name)
            {
                juce::Component any;
                any.setSize (10, 10);
                any.addToDesktop (0);
                windowhints::motifItemsForTest (any);
            }
 #endif
            kit.check ("#562 windows with a system title bar don't show their name again inside", looked.size() >= 8 && doubles.isEmpty(),
                       juce::String (looked.size()) + " looked at (" + looked.joinIntoString (", ") + ")" + (doubles.isEmpty() ? juce::String() : "; " + doubles.joinIntoString ("; ")));

            // a dialog that draws its own title: none from the system (the hint in full, for Smithay and wlroots), its own shown
            const auto rename = [&] {
                ui.runActionForSnapshot ("pattern.rename"); // (the window of the report)
                settle (120);
                return dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
            };
            int height = 0;
            if (auto* box = rename())
            {
                height = box->getHeight();
                kit.check ("#562 the rename window has no system title bar", ! box->isUsingNativeTitleBar());
 #if JUCE_LINUX
                const auto items = windowhints::motifItemsForTest (*box);
                kit.check ("#562 ...and says so with all five of _MOTIF_WM_HINTS' items", items == 5, juce::String (items));
 #endif
                kit.snap (*box, {}, "562-rename-own-title");
                // the parts in the order they were added: the name, the colours, the hint about them, the picker
                juce::StringArray order;
                auto inOrder = box->getTextEditor ("name") != nullptr && box->getNumCustomComponents() >= 3;
                auto last = inOrder ? box->getLocalPoint (box->getTextEditor ("name"), juce::Point<int>()).y : 0;
                order.add (juce::String (last));
                for (int i = 0; i < box->getNumCustomComponents(); ++i)
                {
                    const auto y = box->getLocalPoint (box->getCustomComponent (i), juce::Point<int>()).y;
                    inOrder = inOrder && y > last;
                    last = y;
                    order.add (juce::String (y));
                }
                kit.check ("the rename window's parts stand in the order they were added", inOrder, "y " + order.joinIntoString (", "));
            }
            else
                kit.check ("#562 the rename window opens", false);
            // the other windows with parts of their own, looked at for the same order
            {
                const auto part = [&] (std::unique_ptr<juce::AlertWindow> w, const char* name) { kit.snap (*w, {}, juce::String ("parts-") + name); };
                part (makeRecordChoiceDialog(), "record");
                part (makeSamplePitchDialog (7.25f, true, true), "pitch");
                part (makeMidiImportDialog(), "midi-import");
                part (makeGradientColourDialog (juce::Colours::red, juce::Colours::blue, 8), "gradient");
                part (makeNameAndColourDialog (tr ("Rename track"), "Bass", 0xff3f8fd0, 3), "name-colour-icon");
            }
            Xm190Kit::closeModals();
            settle (60);
 #if __has_include("core/WindowTitle.h")
            // COSMIC: the system's title bar, no title inside
            kit.check ("#562 COSMIC's compositor by its name, no other", windowhints::wantsSystemBar ("Smithay X WM") && ! windowhints::wantsSystemBar ("KWin")
                                                                             && ! windowhints::wantsSystemBar ("wlroots wm") && ! windowhints::wantsSystemBar ({}));
            windowhints::systemBarForTest = 1;
            if (auto* box = rename())
            {
                kit.check ("#562 under COSMIC the rename window takes the system's title bar", box->isUsingNativeTitleBar());
                kit.check ("#562 ...and has no title row of its own", box->getHeight() == height - (ui::dialog::titleRowHeight + 1 - ui::dialog::underBarTop),
                           juce::String (box->getHeight()) + " / " + juce::String (height) + " px");
                kit.snap (*box, {}, "562-rename-system-bar");
            }
            Xm190Kit::closeModals();
            settle (60);
            {
                // JUCE's own message boxes too ("Save layout as"): the text without the name
                const auto boxHeight = [] (int bar) {
                    windowhints::systemBarForTest = bar;
                    juce::AlertWindow w ("Save layout as", "Name of the layout:", juce::MessageBoxIconType::NoIcon);
                    w.addTextEditor ("name", "My layout");
                    w.addButton ("OK", 1);
                    return std::pair<bool, int> { w.isUsingNativeTitleBar(), w.getHeight() };
                };
                const auto own = boxHeight (0), system = boxHeight (1);
                kit.check ("#562 a plain message box: the system's title bar, no title line of its own", ! own.first && system.first && system.second < own.second - 20,
                           juce::String (system.second) + " / " + juce::String (own.second) + " px");
            }
            windowhints::systemBarForTest = -1;
 #else
            kit.check ("#562 under COSMIC: one title", false, "no rule for it");
            juce::ignoreUnused (height);
 #endif
            ui.setVisible (false);
        }

        Xm190Kit::closeModals();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return kit.result;
#endif
    }

    // #562 under a real window manager: --round193bframetest <report> <shot prefix> forced|plain. "forced": it puts its frame on
    // every window, also one that asked for none (tests/round/193b.sh runs fvwm3 that way); "plain": it does as asked (openbox)
    juce::String round193bFrameCheck (juce::String& log, const juce::String& shots, bool forced)
    {
        Xm190Kit kit { log, shots };
#if ! JUCE_LINUX
        juce::ignoreUnused (forced);
        return kit.result;
#else
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        AudioEngine offline (false);
        offline.setSong (Song::makeDefault());
        MainComponent ui (offline, false);
        ui.setSize (1100, 700);
        Xm190Kit::settle (80);
        const auto screen = [&shots] (const juce::String& name) {
            juce::ChildProcess p;
            if (shots.isNotEmpty() && p.start (juce::StringArray { "import", "-window", "root", shots + "-" + name + ".png" }))
                p.waitForProcessToFinish (20000);
        };
        const auto modal = [] { return dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent()); };
        // the first dialog of the session, then the next one
        for (int round = 1; round <= 2; ++round)
        {
            const auto which = juce::String (round == 1 ? "the first dialog" : "the next dialog");
            ui.runActionForSnapshot ("pattern.rename");
            auto* box = modal();
            for (int k = 0; k < 50 && box == nullptr; ++k)
            {
                Xm190Kit::settle (2);
                box = modal();
            }
            kit.check ("#562 " + which + " opens", box != nullptr && box->isShowing());
            if (box == nullptr)
                return kit.result;
            const auto atOnce = box->getHeight(); // (as shown: nothing of it is painted yet the first time)
            Xm190Kit::settle (1300);
            const auto frame = windowhints::seenForTest (*box).frame; // (left, top, right, bottom)
            const auto bar = frame.getY() >= 12 && frame.getY() > frame.getHeight();
            kit.check ("#562 " + which + (forced ? ": the window manager gave it a title bar" : ": the window manager gave it none"), bar == forced, frame.toString());
            auto* field = box->getTextEditor ("name");
            const auto fieldY = field != nullptr ? box->getLocalPoint (field, juce::Point<int>()).y : -1;
            kit.check ("#562 " + which + (forced ? ": no title of its own under that one" : ": its own title shows"), field != nullptr && (fieldY < 60) == forced,
                       "the first field at y " + juce::String (fieldY));
            kit.check ("#562 " + which + ": laid out once, nothing jumps", box->getHeight() == atOnce, juce::String (atOnce) + " -> " + juce::String (box->getHeight()));
            screen ("562-screen-" + juce::String (round));
            Xm190Kit::closeModals();
            Xm190Kit::settle (60);
        }
        // one of JUCE's own message boxes
        {
            auto* box = new juce::AlertWindow ("Save layout as", "Name of the layout:", juce::MessageBoxIconType::NoIcon);
            box->addTextEditor ("name", "My layout");
            box->addButton ("OK", 1);
            box->enterModalState (true, nullptr, true);
            Xm190Kit::settle (1300);
            const auto y = box->getLocalPoint (box->getTextEditor ("name"), juce::Point<int>()).y;
            kit.check (juce::String ("#562 a plain message box: ") + (forced ? "no title line under the title bar" : "its own title line"), (y < 80) == forced, "its field at y " + juce::String (y));
            screen ("562-screen-plain-box");
            Xm190Kit::closeModals();
            Xm190Kit::settle (60);
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        return kit.result;
#endif
    }
