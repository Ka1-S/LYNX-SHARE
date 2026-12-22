    // Round 191ac (0.1.35): issue #542, the Simple layout's "Drop a loop, audio or MIDI file here" lane left copies of its
    // dashed ends across itself while the Playlist scrolled sideways. The Playlist's cached picture (round 174e2) shifts on
    // a scroll and paints only the strip it uncovers; the lane is drawn where the grid is, not where the song is, so the
    // shift carried its ends along and each fresh strip added another. PlaylistComponent::scrollFramesCheck compares every
    // frame of each scroll path with an exact paint of the same view, pixel for pixel, in the three layouts:
    //  1. Simple, an empty project (the lane shown): every frame matches; with the fix off (PlaylistComponent::fix542) the
    //     same frames must differ (the check bites).
    //  2. Simple with "Drop strip under the tracks, always" and a demo song (the lane under its tracks, clips scrolling).
    //  3. Pattern (FL) and Clip-launch, an empty project and the demo song: every frame matches (no lane there).
    // Included in the app class of Main.cpp; --round191actest <report> [<shots folder>] and --selftest "round191ac". The
    // shots folder gets the frame strips (Simple, empty project, after several sideways steps) with the fix off and on.
    juce::String round191acCheck (juce::String& log, const juce::File& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        const auto line = [] (const juce::String& report, const juce::String& key) {
            for (const auto& l : juce::StringArray::fromLines (report))
                if (l.startsWith (key))
                    return l;
            return juce::String();
        };
        if (shots != juce::File())
            shots.createDirectory();
        const auto keepAlways = simpletracks::dropStripAlways;
        const auto keepFix = PlaylistComponent::fix542;
        AudioEngine engine (false);
        enum class Layout { simple, pattern, clipLaunch };
        const auto run = [&] (Layout layout, bool demo, bool always, bool fix, const juce::String& stripName) {
            simpletracks::dropStripAlways = always;
            PlaylistComponent::fix542 = fix;
            auto song = demo ? demos::make (1) : Song::makeDefault();
            if (! demo)
                song.playlist.clear();
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            auto playlist = std::make_unique<PlaylistComponent> (engine);
            playlist->setSimpleHeaders (layout == Layout::simple);
            playlist->setLiveStyle (layout == Layout::clipLaunch);
            playlist->setBounds (0, 0, 1466, 930);
            playlist->setVisible (true);
            const auto strip = stripName.isNotEmpty() && shots != juce::File() ? shots.getChildFile (stripName) : juce::File();
            const juce::String dumpName = juce::String (layout == Layout::simple ? "simple" : layout == Layout::pattern ? "pattern" : "cliplaunch")
                                          + (demo ? "-demo" : "-empty") + (fix ? "" : "-fixoff");
            return playlist->scrollFramesCheck (strip, fix && shots != juce::File() ? shots.getChildFile ("differing") : juce::File(), dumpName);
        };
        const char* names[] { "Simple", "Pattern", "Clip-launch" };
        for (const auto layout : { Layout::simple, Layout::pattern, Layout::clipLaunch })
            for (const auto demo : { false, true })
            {
                const juce::String what = juce::String (names[(int) layout]) + (demo ? ", demo song" : ", empty project");
                const auto always = layout == Layout::simple && demo; // (the lane under the demo's tracks)
                const auto report = run (layout, demo, always, true, layout == Layout::simple && ! demo ? "strip-simple-empty-after.png" : juce::String());
                log << "-- " << what << (always ? " (drop strip always)" : "") << "\n" << report;
                const auto lane = line (report, "drop lane: ");
                if (layout == Layout::simple)
                    check (what + ": the drop lane is shown", lane.isNotEmpty() && ! lane.contains ("none"), lane);
                check (what + ": every scroll frame matches an exact paint", report.contains ("result=OK"), line (report, "frames: "));
            }
        // the check bites: the same frames with the fix off differ (the trails)
        {
            const auto report = run (Layout::simple, false, false, false, "strip-simple-empty-before.png");
            log << "-- Simple, empty project, fix off (LYNX_FIX542=0)\n" << report;
            check ("fix off: the trackpad frames differ (the check sees the trails)", report.contains ("result=FAIL") && ! report.contains ("trackpad steps: 65 frames, 0 differ"),
                   line (report, "trackpad steps: "));
        }
        simpletracks::dropStripAlways = keepAlways;
        PlaylistComponent::fix542 = keepFix;
        return result;
    }
