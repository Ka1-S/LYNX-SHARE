    // Round 192c: a channel window of its own (not docked) opens at the size of its page, whatever window the channel had there
    // before: another instrument on the same channel, another size of the page. Its position is the kept one, and a size the
    // user gave it (the channel's Scaling) stays. --round192cplacetest <report> runs it alone; --selftest runs it too.
    juce::String round192cPlaceCheck (juce::String& log)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        std::function<bool (const juce::Component&)> scaled = [&scaled] (const juce::Component& c) {
            if (c.getProperties().contains ("lynxScaledContent"))
                return true;
            for (auto* child : c.getChildren())
                if (scaled (*child))
                    return true;
            return false;
        };
        const auto window = [&scaled]() -> juce::TopLevelWindow* {
            for (int i = juce::TopLevelWindow::getNumTopLevelWindows(); --i >= 0;)
                if (auto* w = juce::TopLevelWindow::getTopLevelWindow (i); w != nullptr && w->isVisible() && scaled (*w))
                    return w;
            return nullptr;
        };
        closeChannelSettings();
        if (window() != nullptr)
            return log << "FAIL a channel window was open before\n", "ERROR a channel window was open before";
        // `uid`: the channel; a new one has no kept place
        const auto open = [&] (InstrumentKind kind, std::uint64_t uid, int scale, juce::Point<int> to) {
            AudioEngine engine (false);
            Song song;
            song.mixer = Song::defaultMixer (2);
            if (const auto made = natives::makeChannel (kind, flStudioAccess()))
                song.channels.push_back (*made);
            else
            {
                song.channels.emplace_back();
                song.channels[0].instrument = kind;
            }
            song.channels[0].uid = uid;
            song.channels[0].editorScale = scale;
            song.patterns.emplace_back();
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            openChannelSettings (engine, 0);
            juce::Rectangle<int> bounds;
            if (auto* w = window())
            {
                bounds = w->getBounds();
                if (! to.isOrigin())
                    w->setTopLeftPosition (to);
            }
            closeChannelSettings();
            return bounds;
        };
        std::uint64_t fresh = 0x192c000000ull;
        int pairs = 0;
        juce::StringArray bad;
        const juce::Point<int> place (90, 70);
        const InstrumentKind kinds[] { InstrumentKind::kick, InstrumentKind::sytrus, InstrumentKind::boobass, InstrumentKind::threeosc, InstrumentKind::kick };
        for (const auto scale : { 0, editorscale::storedFor (130) })
        {
            const auto channel = ++fresh;
            for (const auto kind : kinds)
            {
                const auto alone = open (kind, ++fresh, scale, {});     // (never opened before)
                const auto again = open (kind, channel, scale, place);  // (where the instrument before it had its window)
                ++pairs;
                const juce::String name (genpresets::engineName (kind));
                log << "     " << name << ", scale " << scale << ": alone " << alone.toString() << ", on the channel " << again.toString() << "\n";
                if (alone.isEmpty() || again.getWidth() != alone.getWidth() || again.getHeight() != alone.getHeight())
                    bad.add (name + " opens at " + juce::String (again.getWidth()) + " x " + juce::String (again.getHeight()) + " for " + juce::String (alone.getWidth()) + " x " + juce::String (alone.getHeight()));
            }
        }
        check ("a channel's own window has its page's size after another instrument's", bad.isEmpty() && pairs == 10, bad.joinIntoString ("; "));
        const auto uid = ++fresh;
        open (InstrumentKind::boobass, uid, 0, place);
        const auto kept = open (InstrumentKind::boobass, uid, 0, {});
        check ("and opens where it was closed", kept.getPosition().getDistanceFrom (place) <= 40, kept.toString()); // (a window manager's frame may move it a little)
        // drawn by hand (the window alone gets another size, as from a window manager, with a strip beside the page), another tab and
        // back: that size again to the pixel. Sized on the other tab, the scale it has there goes along
        {
            AudioEngine engine (false);
            Song song;
            song.mixer = Song::defaultMixer (2);
            if (const auto made = natives::makeChannel (InstrumentKind::boobass, flStudioAccess()))
                song.channels.push_back (*made);
            song.channels.resize (1);
            song.channels[0].instrument = InstrumentKind::boobass;
            song.channels[0].uid = ++fresh;
            song.patterns.emplace_back();
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            openChannelSettings (engine, 0);
            std::function<juce::Component* (juce::Component&)> holder = [&holder] (juce::Component& c) -> juce::Component* {
                if (c.getProperties().contains ("lynxScaledContent"))
                    return c.getChildComponent (0);
                for (auto* child : c.getChildren())
                    if (auto* found = holder (*child))
                        return found;
                return nullptr;
            };
            auto* w = window();
            auto* page = w != nullptr ? holder (*w) : nullptr;
            check ("a window with a page opens", page != nullptr);
            if (page != nullptr)
            {
                const auto size = [w] { return juce::String (w->getWidth()) + " x " + juce::String (w->getHeight()); };
                const auto first = page->getLocalBounds(), other = first.withSize (first.getWidth() - 60, first.getHeight() - 40);
                const auto wide = w->getWidth() + 120, high = w->getHeight() + 40;
                w->setSize (wide, high);
                const auto drawn = size();
                page->setSize (other.getWidth(), other.getHeight());
                const auto there = size();
                page->setSize (first.getWidth(), first.getHeight());
                check ("drawn by hand, another tab and back: the drawn size again", size() == drawn && there != drawn, "drawn " + drawn + ", there " + there + ", back " + size());
                // drawn or moved so that it reaches past the screen's lower edge (under a taskbar, 3x Osc on Windows): it stays there, each time;
                // before, the way back moved it into the screen
                if (const auto* screen = juce::Desktop::getInstance().getDisplays().getDisplayForRect (w->getBounds()); screen != nullptr)
                {
                    const auto at = w->getPosition();
                    w->setTopLeftPosition (at.x, screen->userArea.getBottom() - w->getHeight() + 6);
                    const auto low = w->getBounds();
                    juce::StringArray places;
                    for (int k = 0; k < 3; ++k)
                    {
                        page->setSize (other.getWidth(), other.getHeight());
                        page->setSize (first.getWidth(), first.getHeight());
                        if (std::abs (w->getY() - low.getY()) > 1 || std::abs (w->getX() - low.getX()) > 1 || w->getHeight() != low.getHeight())
                            places.add (w->getBounds().toString());
                    }
                    check ("partly past the screen's edge, another tab and back three times: still there", places.isEmpty() && low.getBottom() > screen->userArea.getBottom(),
                           "at " + low.toString() + (places.isEmpty() ? juce::String() : ", back at " + places.joinIntoString ("; ")));
                    w->setTopLeftPosition (at);
                }
                page->setSize (other.getWidth(), other.getHeight());
                w->setSize (other.getWidth() * 3 / 2, other.getHeight() * 3 / 2);
                page->setSize (first.getWidth(), first.getHeight());
                check ("sized on the other tab: its scale goes along", std::abs (w->getWidth() - first.getWidth() * 3 / 2) <= first.getWidth() / 50 + 2, "page " + first.toString() + ", window " + size());
            }
            closeChannelSettings();
        }
        // a project of the released 0.1.35.1 (Linux), its instruments added there and saved with floating windows: Kick, FL Keys
        // (Scaling 100 %) and 3x Osc (150 %) open; Sytrus closed, with the size a Kick's window has; BooBass closed, on a second
        // screen (x 2600) that is gone. `released`: the size each window had when that app opened this project (1600 x 1000)
        {
            const juce::String text (R"json({"format": "lynx-project", "version": 1, "savedBy": "0.1.35.1", "beatsLaw190gx": true, "warpLaw190ik": true, "clipNotes190lq": true,
"bpm": 130.0, "beatsPerBar": 4, "mixerLevelPdc190hq": true, "info": {"created": 1798322235.178118, "workSeconds": 129.421},
"currentPattern": 0, "channels": [{"name": "Kick", "instrument": "kick", "volume": 0.779999971389771, "pan": 0.0, "muted": false, "mixer": 0,
"uid": "0000010000000001"}, {"name": "BooBass", "instrument": "boobass", "volume": 0.779999971389771, "pan": 0.0, "muted": false,
"sample": "lynxdata:boobass/1", "engineRev": 32, "modelParams": "32767.0000000 32767.0000000 32767.0000000", "mixer": 0,
"uid": "0000010000000015"}, {"name": "Sytrus", "instrument": "sytrus", "volume": 0.779999971389771, "pan": 0.0, "muted": false,
"pluginState": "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",
"engineRev": 32, "mixer": 0, "uid": "0000010000000016"}, {"name": "FL Keys", "instrument": "flkeys", "volume": 0.779999971389771, "pan": 0.0,
"muted": false, "sample": "lynxdata:flkeys/1",
"pluginState": "AQAAAAZSaG9kZXMAAAAAAAAAAAAAAAAAAAAA9AEAAOgDAAAAAAAA6AMAAAAAAAAAAAAAAAAAAAAAAAAAAAAAIE4AAAAAAAA=", "engineRev": 32,
"mixer": 0, "editorScale": 100, "uid": "0000010000000017"}, {"name": "3x Osc", "instrument": "threeosc", "volume": 0.779999971389771,
"pan": 0.0, "muted": false,
"pluginState": "DgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAPT///8AAAAAAAAAAAAAAAAgAAAAAAAAAAAAAADo////AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABkAAAAIE4AACBOAAAwdQAAMgAAACBOAAAAAAAAZAAAACBOAAAAAAAAtoAAAAAAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAGQAAAAgTgAAIE4AADB1AAAyAAAAIE4AAAAAAABkAAAAIE4AAAAAAAC2gAAAAAAAAAAAAAAAAAAAm////wAAAAAAAAAAZAAAACBOAAAgTgAAMHUAADIAAAAgTgAAAAAAAGQAAAAgTgAAAAAAALaAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABkAAAAIE4AACBOAAAwdQAAMgAAACBOAAAAAAAAZAAAACBOAAAAAAAAtoAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAGQAAAAgTgAAIE4AADB1AAAyAAAAIE4AAAAAAABkAAAAIE4AAAAAAAC2gAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAA==",
"engineRev": 32, "mixer": 0, "editorScale": 150, "uid": "0000010000000018"}], "patterns": [{"name": "", "uid": "0000010000000014",
"notes": []}], "sfModBase190he": true, "playlist": [], "clipFadesPerClip": true, "playlistRowHeight": 48, "mixer": [{"name": "Master",
"volume": 0.800000011920929, "pan": 0.0, "muted": false, "solo": false, "monitor": 1}, {"name": "Insert 1", "volume": 0.800000011920929,
"pan": 0.0, "muted": false, "solo": false, "monitor": 1}, {"name": "Insert 2", "volume": 0.800000011920929, "pan": 0.0, "muted": false,
"solo": false, "monitor": 1}], "mode": "pattern", "projectId": "dfabdbe9b48b128f61b81c557eb3ab28", "nextUid": "0000000000000018",
"arrangementUids": ["0000010000000009"], "windowLayout": [0,
"lynx-layout 1\npanel playlist 1 0 0 0.16974 0.00000 0.83026 1.00000 0 0 0 0\npanel channelRack 1 0 0 0.35440 0.04963 0.42756 0.27792 0 0 0 0\npanel pianoRoll 0 0 0 0.19247 0.03970 0.78480 0.44417 0 0 0 0\npanel mixer 0 0 0 0.17543 0.49380 0.81889 0.49628 0 0 0 0\npanel browser 1 0 0 0.00000 0.00000 0.16974 1.00000 0 0 0 0\norder playlist browser mixer pianoRoll channelRack\nfocus channelRack\ndock left\n"],
"windowPlaces": [["ch:1099511627777", 120, 130, 491, 182, true], ["ch:1099511627797", 2600, 300, 445, 255, false], ["ch:1099511627798", 300,
200, 491, 182, false], ["ch:1099511627799", 700, 480, 493, 236, true], ["ch:1099511627800", 200, 330, 859, 660, true]]})json");
            juce::String error;
            const auto song = ProjectFile::fromJson (text, error);
            const auto places = juce::JSON::parse (text)["windowPlaces"];
            check ("the project of 0.1.35.1 reads", song.has_value() && song->channels.size() == 5 && places.size() == 5 && song->channels[3].editorScale == 100 && song->channels[4].editorScale == 150, error);
            constexpr int released[5][2] = { { 491, 182 }, { 445, 255 }, { 1079, 495 }, { 493, 236 }, { 859, 660 } };
            juce::StringArray wrong;
            for (int c = 0; song.has_value() && c < (int) song->channels.size(); ++c)
            {
                AudioEngine engine (false);
                engine.setSong (Song (*song));
                engine.dispatchPendingMessages();
                juce::Rectangle<int> seen[2]; // (without a kept place, and with the project's)
                for (int pass = 0; pass < 2; ++pass)
                {
                    windowplaces::fromVar (pass == 0 ? juce::var() : places);
                    openChannelSettings (engine, c);
                    if (auto* w = window())
                        seen[pass] = w->getBounds();
                    closeChannelSettings();
                }
                const juce::Rectangle<int> kept ((int) places[c][1], (int) places[c][2], (int) places[c][3], (int) places[c][4]);
                const auto name = juce::String (song->channels[(std::size_t) c].name);
                log << "     " << name << ": alone " << seen[0].toString() << ", in the project " << seen[1].toString() << ", kept " << kept.toString() << "\n";
                if (seen[0].isEmpty() || seen[1].getWidth() != seen[0].getWidth() || seen[1].getHeight() != seen[0].getHeight())
                    wrong.add (name + " opens at " + juce::String (seen[1].getWidth()) + " x " + juce::String (seen[1].getHeight()) + " for " + juce::String (seen[0].getWidth()) + " x " + juce::String (seen[0].getHeight()));
                // (a small screen, as a test machine may have, can hold a window smaller)
                if (const auto* main = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay(); main != nullptr && main->userArea.getWidth() >= 1400 && main->userArea.getHeight() >= 900)
                    if (seen[1].getWidth() != released[c][0] || seen[1].getHeight() != released[c][1])
                        wrong.add (name + " is " + juce::String (seen[1].getWidth()) + " x " + juce::String (seen[1].getHeight()) + ", 0.1.35.1 gave it " + juce::String (released[c][0]) + " x " + juce::String (released[c][1]));
                const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (kept.withSize (seen[1].getWidth(), seen[1].getHeight()));
                if (display == nullptr)
                    continue;
                // (its title bar can be reached; and where the screen has room for it, it is where it was)
                if (! display->userArea.expanded (8, 40).contains (seen[1].getPosition()))
                    wrong.add (name + " is off the screen at " + seen[1].getPosition().toString());
                else if (display->userArea.contains (kept.withSize (seen[1].getWidth(), seen[1].getHeight())) && seen[1].getPosition().getDistanceFrom (kept.getPosition()) > 40)
                    wrong.add (name + " is at " + seen[1].getPosition().toString() + " for " + kept.getPosition().toString());
            }
            check ("a project of 0.1.35.1 with floating windows: each opens as large as there, at its page's size and Scaling, where it was, on a screen that is there", wrong.isEmpty(), wrong.joinIntoString ("; "));
            windowplaces::fromVar (juce::var());
        }
        // an effect's window: the slot keeps the place, the effect its size. Another effect in that slot (replaced, moved up or down)
        // opens at its own size where the one before was; the same one comes back with the size the user gave it, from a project too
        {
            const auto placesBefore = windowplaces::all();
            const auto key = windowplaces::slotKey (1, 0);
            const auto shown = [] {
                std::set<juce::TopLevelWindow*> list;
                for (int i = juce::TopLevelWindow::getNumTopLevelWindows(); --i >= 0;)
                    if (auto* w = juce::TopLevelWindow::getTopLevelWindow (i); w != nullptr && w->isVisible())
                        list.insert (w);
                return list;
            };
            const auto openEffect = [&] (EffectKind kind, juce::Rectangle<int> to) {
                AudioEngine engine (false);
                auto song = Song::makeDefault();
                song.mixer.resize (2);
                song.mixer[1].effects.assign (1, makeEffectSlot (kind));
                engine.setSong (std::move (song));
                engine.dispatchPendingMessages();
                const auto before = shown();
                NativeEffectWindows::open (engine, 1, 0);
                juce::Rectangle<int> bounds;
                for (auto* w : shown())
                    if (before.count (w) == 0)
                    {
                        bounds = w->getBounds();
                        if (! to.isEmpty())
                            w->setBounds (to);
                    }
                NativeEffectWindows::closeAll();
                return bounds;
            };
            const EffectKind effects[] { EffectKind::fruityBalance, EffectKind::fruityDelay3, EffectKind::compressor, EffectKind::facetEq, EffectKind::fruityBalance };
            juce::StringArray other;
            std::vector<juce::Rectangle<int>> own;
            for (const auto kind : effects)
            {
                windowplaces::all().erase (key);
                own.push_back (openEffect (kind, {}));
            }
            windowplaces::all().erase (key);
            for (int k = 0; k < (int) std::size (effects); ++k)
            {
                const auto after = openEffect (effects[k], {});
                const auto alone = own[(std::size_t) k];
                const juce::String name = juce::String::fromUTF8 (effectInfo (effects[k]).name);
                log << "     " << name << ": alone " << alone.toString() << ", in the slot of the one before " << after.toString() << "\n";
                if (alone.isEmpty() || after.getWidth() != alone.getWidth() || after.getHeight() != alone.getHeight())
                    other.add (name + " opens at " + juce::String (after.getWidth()) + " x " + juce::String (after.getHeight()) + " for " + juce::String (alone.getWidth()) + " x " + juce::String (alone.getHeight()));
            }
            check ("an effect's window has its own size after another effect in its slot", other.isEmpty(), other.joinIntoString ("; "));
            const juce::Rectangle<int> drawn (150, 120, 640, 260);
            openEffect (EffectKind::fruityDelay3, drawn);
            const auto same = openEffect (EffectKind::fruityDelay3, {});
            check ("the same effect's window keeps the size the user gave it", same.getWidth() == drawn.getWidth() && same.getHeight() == drawn.getHeight(), same.toString());
            const auto saved = windowplaces::toVar();
            windowplaces::fromVar (saved);
            const auto loaded = openEffect (EffectKind::fruityDelay3, {});
            check ("... out of a project too", loaded.getWidth() == drawn.getWidth() && loaded.getHeight() == drawn.getHeight(), loaded.toString());
            // (the extra for drawn sizes off: its usual size where it was, nothing drawn meanwhile is noted; on again, the size noted before)
            {
                const auto was = std::exchange (windowplaces::rememberDrawnSizes, false);
                windowplaces::fromVar (saved);
                const auto off = openEffect (EffectKind::fruityDelay3, { 200, 160, 700, 300 });
                const auto offAgain = openEffect (EffectKind::fruityDelay3, {});
                windowplaces::rememberDrawnSizes = true;
                const auto on = openEffect (EffectKind::fruityDelay3, {});
                windowplaces::rememberDrawnSizes = was;
                const auto usual = own[1];
                check ("\"Remember drawn plugin window sizes\" off: an effect's usual size where it was, and nothing drawn meanwhile is noted",
                       off.getWidth() == usual.getWidth() && off.getHeight() == usual.getHeight() && off.getPosition().getDistanceFrom (loaded.getPosition()) <= 40 && offAgain.getWidth() == usual.getWidth()
                           && offAgain.getHeight() == usual.getHeight() && offAgain.getPosition().getDistanceFrom ({ 200, 160 }) <= 40 && on.getWidth() == drawn.getWidth() && on.getHeight() == drawn.getHeight(),
                       "usual " + usual.toString() + ", off " + off.toString() + ", again " + offAgain.toString() + ", on " + on.toString());
            }
            windowplaces::fromVar (saved);
            const auto replaced = openEffect (EffectKind::fruityBalance, {});
            check ("... and out of a project another effect has its own", replaced.getWidth() == own[0].getWidth() && replaced.getHeight() == own[0].getHeight(), replaced.toString());
            // (a project of 0.1.35.1 does not say whose size it is: as there)
            windowplaces::fromVar (juce::var (juce::Array<juce::var> { juce::var (juce::Array<juce::var> { key, 150, 120, 640, 260, false }) }));
            const auto older = openEffect (EffectKind::fruityDelay3, {});
            check ("... a project of 0.1.35.1 opens it as large as there", older.getWidth() == 640 && older.getHeight() == 260, older.toString());
            windowplaces::all() = placesBefore;
        }
        // LYNX extra "Remember drawn plugin window sizes": on, a window opens at the size it was drawn to; off, at its page's own, at the same place
        {
            const auto was = std::exchange (windowplaces::rememberDrawnSizes, true);
            const auto uid = ++fresh;
            const auto alone = open (InstrumentKind::kick, uid, 0, place);
            auto& kept = windowplaces::all()[windowplaces::channelKey (uid, 0)];
            const juce::Point<int> drawn (alone.getWidth() + 120, alone.getHeight() + 44);
            const auto draw = [&] { kept.bounds.setSize (drawn.x, drawn.y); }; // (as the project has it after its corner was drawn)
            draw();
            const auto on = open (InstrumentKind::kick, uid, 0, {});
            draw();
            windowplaces::rememberDrawnSizes = false;
            const auto listedOff = workflowextras::extraOn ("plugins.drawnSizes") == std::optional<bool> (false);
            const auto off = open (InstrumentKind::kick, uid, 0, {});
            windowplaces::rememberDrawnSizes = was;
            check ("a drawn size comes back with \"Remember drawn plugin window sizes\" on, and the usual one at the same place with it off",
                   listedOff && ! alone.isEmpty() && on.getWidth() == drawn.x && on.getHeight() == drawn.y && off.getWidth() == alone.getWidth() && off.getHeight() == alone.getHeight()
                       && off.getPosition() == on.getPosition(),
                   "usual " + alone.toString() + ", drawn " + juce::String (drawn.x) + " x " + juce::String (drawn.y) + ", on " + on.toString() + ", off " + off.toString());
            check ("that extra is on by default and off in FL-exact", extras::defaultOn ("plugins.drawnSizes") && ! extras::flExactOn ("plugins.drawnSizes"));
        }
        for (auto it = windowplaces::all().begin(); it != windowplaces::all().end();) // (nothing of this in a project saved later)
            it = it->first.startsWith ("ch:") && it->first.substring (3).getLargeIntValue() >= 0x192c000000ll && it->first.substring (3).getLargeIntValue() <= (juce::int64) fresh ? windowplaces::all().erase (it) : std::next (it);
        return result;
    }
