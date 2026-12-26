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
        // a project that 0.1.35.1 saved with its channel windows floating: Kick, 3x Osc (Scaling 150 %) and FL Keys (100 %) open;
        // Sytrus with the size a Kick's window had there; BooBass on a second screen (x 2600) that is gone
        {
            const juce::String text (R"json({"format": "lynx-project", "version": 1, "savedBy": "0.1.35.1", "beatsLaw190gx": true, "warpLaw190ik": true, "clipNotes190lq": true,
"bpm": 130.0, "beatsPerBar": 4, "mixerLevelPdc190hq": true, "info": {"created": 1798322235.178118, "workSeconds": 17.101},
"currentPattern": 0, "channels": [{"name": "Kick", "instrument": "kick", "volume": 0.779999971389771, "pan": 0.0, "muted": false, "mixer": 0,
"uid": "0000010000000001"}, {"name": "Sytrus", "instrument": "sytrus", "volume": 0.779999971389771, "pan": 0.0, "muted": false, "mixer": 0,
"uid": "0000010000000002"}, {"name": "3x Osc", "instrument": "threeosc", "volume": 0.779999971389771, "pan": 0.0, "muted": false,
"pluginState": "DgAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABkAAAAIE4AACBOAAAwdQAAMgAAACBOAAAAAAAAZAAAACBOAAAAAAAAtoAAAAAAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAGQAAAAgTgAAIE4AADB1AAAyAAAAIE4AAAAAAABkAAAAIE4AAAAAAAC2gAAAAAAAAAAAAAAAAAAAm////wAAAAAAAAAAZAAAACBOAAAgTgAAMHUAADIAAAAgTgAAAAAAAGQAAAAgTgAAAAAAALaAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABkAAAAIE4AACBOAAAwdQAAMgAAACBOAAAAAAAAZAAAACBOAAAAAAAAtoAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAGQAAAAgTgAAIE4AADB1AAAyAAAAIE4AAAAAAABkAAAAIE4AAAAAAAC2gAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAA==",
"mixer": 0, "editorScale": 150, "uid": "0000010000000003"}, {"name": "BooBass", "instrument": "boobass", "volume": 0.779999971389771,
"pan": 0.0, "muted": false, "mixer": 0, "uid": "0000010000000004"}, {"name": "FL Keys", "instrument": "flkeys", "volume": 0.779999971389771,
"pan": 0.0, "muted": false, "mixer": 0, "editorScale": 100, "uid": "0000010000000005"}], "patterns": [{"name": "", "uid": "0000010000000014",
"notes": []}], "sfModBase190he": true, "playlist": [], "clipFadesPerClip": true, "playlistRowHeight": 48, "mixer": [{"name": "Master",
"volume": 0.800000011920929, "pan": 0.0, "muted": false, "solo": false, "monitor": 1}, {"name": "Insert 1", "volume": 0.800000011920929,
"pan": 0.0, "muted": false, "solo": false, "monitor": 1}, {"name": "Insert 2", "volume": 0.800000011920929, "pan": 0.0, "muted": false,
"solo": false, "monitor": 1}], "mode": "pattern", "projectId": "dfabdbe9b48b128f61b81c557eb3ab28", "nextUid": "0000000000000014",
"arrangementUids": ["0000010000000009"], "windowLayout": [0,
"lynx-layout 1\npanel playlist 1 0 0 0.16974 0.00000 0.83026 1.00000 0 0 0 0\npanel channelRack 1 0 0 0.35440 0.04963 0.42756 0.27792 0 0 0 0\npanel pianoRoll 0 0 0 0.19247 0.03970 0.78480 0.44417 0 0 0 0\npanel mixer 0 0 0 0.17543 0.49380 0.81889 0.49628 0 0 0 0\npanel browser 1 0 0 0.00000 0.00000 0.16974 1.00000 0 0 0 0\norder playlist browser mixer pianoRoll channelRack\nfocus channelRack\ndock left\n"],
"windowPlaces": [["ch:1099511627777", 120, 130, 491, 182, true], ["ch:1099511627778", 300, 200, 491, 182, false], ["ch:1099511627779", 200,
330, 859, 660, true], ["ch:1099511627780", 2600, 300, 445, 255, false], ["ch:1099511627781", 700, 480, 576, 344, true]]})json");
            juce::String error;
            const auto song = ProjectFile::fromJson (text, error);
            const auto places = juce::JSON::parse (text)["windowPlaces"];
            check ("the project of 0.1.35.1 reads", song.has_value() && song->channels.size() == 5 && places.size() == 5 && song->channels[2].editorScale == 150, error);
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
                const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (kept.withSize (seen[1].getWidth(), seen[1].getHeight()));
                if (display == nullptr)
                    continue;
                // (its title bar can be reached; and where the screen has room for it, it is where it was)
                if (! display->userArea.expanded (8, 40).contains (seen[1].getPosition()))
                    wrong.add (name + " is off the screen at " + seen[1].getPosition().toString());
                else if (display->userArea.contains (kept.withSize (seen[1].getWidth(), seen[1].getHeight())) && seen[1].getPosition().getDistanceFrom (kept.getPosition()) > 40)
                    wrong.add (name + " is at " + seen[1].getPosition().toString() + " for " + kept.getPosition().toString());
            }
            check ("a project of 0.1.35.1 with floating windows: each opens at its page's size and Scaling, where it was, on a screen that is there", wrong.isEmpty(), wrong.joinIntoString ("; "));
            windowplaces::fromVar (juce::var());
        }
        for (auto it = windowplaces::all().begin(); it != windowplaces::all().end();) // (nothing of this in a project saved later)
            it = it->first.startsWith ("ch:") && it->first.substring (3).getLargeIntValue() >= 0x192c000000ll && it->first.substring (3).getLargeIntValue() <= (juce::int64) fresh ? windowplaces::all().erase (it) : std::next (it);
        return result;
    }
