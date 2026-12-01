    // Round 190tj (issue #358): the Notes window. Included in the app class of Main.cpp; --notes190tjtest <report> and
    // --selftest "notes190tj". Through the real MainComponent: View › Notes docks it beside the Playlist; each mode follows
    // its selection (Playlist track, Mixer insert, the marker at the playhead, Playlist clip); typing reaches the project
    // (one undo step) and the text follows undo; "Notes..." in the track, insert, marker and clip menus; Float / Dock;
    // closed, its check of the selection stops. Then the .lynx round trip of every kind, the keys an older LYNX skips, the
    // copy for 0.1.32 dropping them with one line, and .flp keeping the project notes as FL's Comments. No modal is opened.
    juce::String notes190tjCheck (juce::String& log)
    {
        using namespace lynx;
        using itemnotes::Kind;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        struct Keep
        {
            layoutstyle::Style was = layoutstyle::current();
            int mode = NotesPanel::lastMode;
            bool floating = NotesPanel::lastFloating;
            ~Keep()
            {
                layoutstyle::setCurrent (was);
                NotesPanel::lastMode = mode;
                NotesPanel::lastFloating = floating;
            }
        } keep;
        NotesPanel::lastFloating = false;
        NotesPanel::lastMode = (int) Kind::track;

        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1600, 900);
        ui.setVisible (true);
        ui.setLayoutStyle (layoutstyle::Style::pattern);
        const auto settle = [&] {
            for (int k = 0; k < 3; ++k)
                offline.dispatchPendingMessages();
        };
        auto song = Song::makeDefault();
        const auto bar = song.meter().bar();
        song.info.title = "Notes check";
        song.info.comments = "Lyrics line one\nLyrics line two";
        if (song.playlistTracks.size() < 4)
            song.playlistTracks.resize (4);
        song.playlistTracks[0].name = "Drums";
        song.playlistTracks[1].name = "Bass";
        while (song.mixer.size() < 4)
            song.mixer.push_back ({});
        song.mixer[2].name = "Vocal";
        for (int i = 0; i < 4; ++i) // (the fourth makes the song 8 bars long: the playhead may go past the Chorus marker)
        {
            Clip c;
            c.kind = ClipKind::pattern;
            c.pattern = 0;
            c.track = i;
            c.start = i < 3 ? i * bar : 6 * bar;
            c.length = i < 3 ? bar : 2 * bar;
            song.playlist.push_back (c);
        }
        Marker verse;
        verse.tick = 0;
        verse.name = "Verse";
        song.addMarker (verse);
        Marker chorus;
        chorus.tick = 4 * bar;
        chorus.name = "Chorus";
        song.addMarker (chorus);
        offline.setSong (song);
        settle();

        auto& playlist = ui.getPlaylistForSnapshot();
        const auto typeInto = [&] (NotesPanel& p, const juce::String& text) {
            p.typeForSnapshot (text); // (as typed)
            p.commit();
            settle();
        };

        // ---- View › Notes: docked beside the Playlist, Track mode
        check ("closed at first", ! ui.isNotesShowing() && ui.getNotesPanel() == nullptr);
        ui.runActionForSnapshot ("view.notes");
        settle();
        auto* panel = ui.getNotesPanel();
        check ("view.notes opens the Notes window, docked", ui.isNotesShowing() && panel != nullptr && findToolWindow ("notes") == nullptr);
        if (panel == nullptr)
            return result;
        check ("its view.notes action has no key by default (FL has no Notes window)", keys::findAction ("view.notes") != nullptr && keys::findAction ("view.notes")->defaults.empty());
        check ("Track mode first", panel->getMode() == Kind::track);

        // ---- Track: follows the Playlist's selected track
        playlist.selectTrack (1);
        panel->followForSnapshot();
        check ("Track: the selected track is the target", panel->getTarget() == itemnotes::Target { Kind::track, 1 }, panel->targetLabelForSnapshot());
        check ("Track: its name is shown", panel->targetLabelForSnapshot().contains ("Bass"), panel->targetLabelForSnapshot());
        const auto undoBefore = offline.getHistoryPosition();
        typeInto (*panel, "Keep the sub mono");
        check ("typing reaches the track", offline.getSong().playlistTracks[1].notes == "Keep the sub mono");
        check ("one undo step", offline.getHistoryPosition() == undoBefore + 1,
               juce::String (undoBefore) + " -> " + juce::String (offline.getHistoryPosition()));
        playlist.selectTrack (0);
        panel->followForSnapshot();
        check ("another track: its own (empty) notes", panel->getTarget().index == 0 && panel->textForSnapshot().isEmpty());
        playlist.selectTrack (1);
        panel->followForSnapshot();
        check ("back: the text again", panel->textForSnapshot() == "Keep the sub mono");
        offline.undo();
        settle();
        panel->followForSnapshot();
        check ("undo takes the text away, the window follows", offline.getSong().playlistTracks[1].notes.empty() && panel->textForSnapshot().isEmpty());
        offline.redo();
        settle();
        panel->followForSnapshot();
        check ("redo brings it back", panel->textForSnapshot() == "Keep the sub mono");

        // ---- Mixer insert
        panel->setMode (Kind::insert);
        ui.getMixerForSnapshot().selectTrack (2);
        panel->followForSnapshot();
        check ("Mixer insert: the selected insert", panel->getTarget() == itemnotes::Target { Kind::insert, 2 } && panel->targetLabelForSnapshot().contains ("Vocal"),
               panel->targetLabelForSnapshot());
        typeInto (*panel, "Sidechain from the kick");
        check ("typing reaches the insert", offline.getSong().mixer[2].notes == "Sidechain from the kick");

        // ---- Marker: the one at or before the playhead
        panel->setMode (Kind::marker);
        offline.getTransport().positionTicks.store ((double) (5 * bar));
        panel->followForSnapshot();
        check ("Marker: the playhead in bar 6 is the Chorus's", panel->getTarget().index == 1 && panel->targetLabelForSnapshot().contains ("Chorus"),
               panel->targetLabelForSnapshot());
        typeInto (*panel, "Lift: the pad an octave up");
        check ("typing reaches the marker", offline.getSong().markers()[1].notes == "Lift: the pad an octave up");
        offline.getTransport().positionTicks.store ((double) bar);
        panel->followForSnapshot();
        check ("the playhead in bar 2: the Verse", panel->getTarget().index == 0 && panel->textForSnapshot().isEmpty());

        // ---- Clip: the selected Playlist clip
        panel->setMode (Kind::clip);
        playlist.selectForSnapshot ({});
        panel->followForSnapshot();
        check ("Clip: nothing selected, nothing to edit", panel->getTarget().index < 0 && panel->editorForSnapshot().isReadOnly());
        playlist.selectForSnapshot ({ 2 });
        panel->followForSnapshot();
        check ("Clip: the selected clip", panel->getTarget() == itemnotes::Target { Kind::clip, 2 } && ! panel->editorForSnapshot().isReadOnly());
        typeInto (*panel, "Try a fill here");
        check ("typing reaches the clip", itemnotes::clipNote (offline.getSong(), offline.getSong().playlist[2]) == "Try a fill here");
        playlist.selectForSnapshot ({ 0, 2 });
        panel->followForSnapshot();
        check ("two selected: the first, and the count", panel->getTarget().index == 0 && panel->targetLabelForSnapshot().contains ("2"),
               panel->targetLabelForSnapshot());

        // ---- "Notes..." in the menus (LYNX's item after FL's): the window on that item
        const auto lastItem = [] (const juce::PopupMenu& menu) {
            juce::String last;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (! it.getItem().isSeparator && ! it.getItem().isSectionHeader)
                    last = it.getItem().text;
            return last;
        };
        check ("the track menu ends with Notes...", lastItem (playlist.getTrackMenuForSnapshot (0)) == tr ("Notes..."), lastItem (playlist.getTrackMenuForSnapshot (0)));
        check ("the marker menu ends with Notes...", lastItem (playlist.markerMenuForSnapshot (0)) == tr ("Notes..."));
        check ("the clip menu ends with Notes...", lastItem (playlist.getClipMenuForSnapshot (1)) == tr ("Notes..."));
        check ("the Mixer insert menu ends with Notes...", lastItem (ui.getMixerForSnapshot().getStripsForSnapshot().buildMenu (3)) == tr ("Notes..."));
        playlist.selectTrack (1);
        NotesPanel::openFor (Kind::track, 3);
        settle();
        panel = ui.getNotesPanel();
        check ("Notes... on track 4: that track, in Track mode", panel != nullptr && panel->getTarget() == itemnotes::Target { Kind::track, 3 });
        if (panel == nullptr)
            return result;
        panel->followForSnapshot();
        check ("it stays on that track while the selection does not change", panel->getTarget().index == 3);
        playlist.selectTrack (0);
        panel->followForSnapshot();
        check ("a new selection takes over", panel->getTarget().index == 0);
        NotesPanel::openFor (Kind::insert, 3);
        check ("Notes... on insert 3", panel->getTarget() == itemnotes::Target { Kind::insert, 3 });

        // ---- Project: the same text as Lyrics and Project info's Comments
        panel->setMode (Kind::project);
        check ("Project: the Comments", panel->textForSnapshot() == "Lyrics line one\nLyrics line two");
        check ("Project: its hint names Lyrics and Project info", panel->hintForSnapshot().contains (tr ("Lyrics")) && panel->hintForSnapshot().contains ("Comments"),
               panel->hintForSnapshot());
        typeInto (*panel, "Lyrics line one\nLyrics line two\nMix at -14 LUFS");
        check ("typing reaches the Comments", offline.getSong().info.comments == "Lyrics line one\nLyrics line two\nMix at -14 LUFS");
        check ("the mode is remembered (ui-options)", NotesPanel::lastMode == (int) Kind::project);

        // ---- Float and Dock; closed, nothing runs
        ui.showNotes (true);
        settle();
        auto* floating = ui.getNotesPanel();
        check ("Float: its own window", floating != nullptr && findToolWindow ("notes") != nullptr && NotesPanel::lastFloating);
        // (a window on the desktop: there its check of the selection runs; the docked one here is in a window that is not)
        check ("shown: it follows the selection", floating != nullptr && floating->followingForSnapshot());
        ui.showNotes (false);
        settle();
        check ("Dock: back beside the Playlist", findToolWindow ("notes") == nullptr && ui.isNotesShowing() && ! NotesPanel::lastFloating);
        auto* docked = ui.getNotesPanelForSnapshot();
        panel = docked;
        panel->setMode (Kind::track);
        playlist.selectTrack (0);
        panel->followForSnapshot();
        panel->typeForSnapshot ("Typed just before closing");
        ui.runActionForSnapshot ("view.notes");
        settle();
        check ("closing keeps what was typed", offline.getSong().playlistTracks[0].notes == "Typed just before closing");
        check ("closed: its check of the selection stops", ! ui.isNotesShowing() && ! docked->followingForSnapshot());

        // ---- Lyrics: renamed, the same text
        ui.showLyrics (false);
        settle();
        if (auto* lyrics = ui.getLyricsPanelForSnapshot())
            check ("Lyrics shows the same text as Notes › Project", lyrics->textForSnapshot() == "Lyrics line one\nLyrics line two\nMix at -14 LUFS");
        check ("Lyrics took the side dock (one place)", ui.isLyricsShowing() && ! ui.isNotesShowing());
        ui.hideLyrics();
        {
            const auto names = ui.getMenuNamesForSnapshot();
            const auto viewMenu = ui.getMenuForSnapshot (juce::jmax (0, names.indexOf (tr ("View"))));
            bool lyricsItem = false, notesItem = false, oldName = false;
            for (juce::PopupMenu::MenuItemIterator it (viewMenu, true); it.next();)
            {
                lyricsItem = lyricsItem || it.getItem().text == tr ("Lyrics");
                notesItem = notesItem || it.getItem().text.startsWith (trc ("@notes window: Notes"));
                oldName = oldName || it.getItem().text == "Lyrics and notes";
            }
            check ("View has Lyrics and Notes (no \"Lyrics and notes\")", lyricsItem && notesItem && ! oldName);
        }

        // ---- the project file: every kind round trips; the markers stay readable by an older LYNX
        offline.editSong ([bar] (Song& s) {
            // a copy of the noted clip (shares the text), then its own; a second arrangement with a noted clip
            auto copy = std::as_const (s.playlist)[2];
            copy.start += 8 * bar;
            s.playlist.push_back (copy);
            itemnotes::setClipNote (s, (int) s.playlist.size() - 1, "The copy's own");
        });
        const auto& now = offline.getSong();
        const auto json = ProjectFile::toJson (now);
        juce::String error;
        const auto back = ProjectFile::fromJson (json, error);
        check ("the project reads back", back.has_value(), error);
        if (back.has_value())
        {
            check ("track notes round trip", back->playlistTracks[1].notes == "Keep the sub mono" && back->playlistTracks[0].notes == "Typed just before closing");
            check ("insert notes round trip", back->mixer[2].notes == "Sidechain from the kick");
            check ("marker notes round trip", back->markers().size() == 2 && back->markers()[1].notes == "Lift: the pad an octave up");
            int found = 0;
            for (const auto& c : back->playlist)
            {
                const auto& t = itemnotes::clipNote (*back, c);
                found += t == "Try a fill here" ? 1 : t == "The copy's own" ? 10 : 0;
            }
            check ("clip notes round trip (the copy keeps its own)", found == 11, juce::String (found));
            check ("project notes round trip", back->info.comments == now.info.comments);
            check ("saved again: the same text", ProjectFile::toJson (*back) == json);
        }
        const auto root = juce::JSON::parse (json);
        bool markersAsBefore = true;
        if (auto* arrangements = root["arrangements"].getArray())
            for (const auto& a : *arrangements)
                if (auto* markers = a["markers"].getArray())
                    for (const auto& m : *markers)
                        markersAsBefore = markersAsBefore && m.isArray() && (m.size() == 4 || m.size() == 5);
        check ("markers keep their 4 / 5 values (0.1.32 reads them); the notes are apart", markersAsBefore && json.contains ("\"markerNotes\""));
        check ("the new keys", json.contains ("\"playlistTrackNotes\"") && json.contains ("\"playlistClipNotes\"") && json.contains ("\"notes\": \"Sidechain from the kick\""));
        {
            Song plain = Song::makeDefault();
            const auto plainJson = ProjectFile::toJson (plain);
            check ("a project without notes writes none of the keys",
                   ! plainJson.contains ("playlistTrackNotes") && ! plainJson.contains ("playlistClipNotes") && ! plainJson.contains ("markerNotes") && ! plainJson.contains ("\"notes\": \""));
        }

        // ---- the copy for 0.1.32 drops them with one line; the project notes stay
        {
            auto copy = juce::JSON::parse (json);
            std::vector<olderlynx::Loss> lost;
            olderlynx::itemNotesFor0132 (copy, lost);
            const auto text = juce::JSON::toString (copy);
            check ("0.1.32 copy: the per-item notes are gone",
                   ! text.contains ("playlistTrackNotes") && ! text.contains ("playlistClipNotes") && ! text.contains ("markerNotes") && ! text.contains ("Sidechain from the kick"));
            // (2 tracks, 1 insert, 1 marker, 2 clips)
            check ("0.1.32 copy: one line, counting 6 notes", lost.size() == 1 && lost[0].detail == "6" && ! lost[0].sound,
                   lost.empty() ? juce::String ("none") : juce::String (lost[0].detail));
            check ("0.1.32 copy: the project notes stay", text.contains ("Mix at -14 LUFS"));
            std::vector<olderlynx::Loss> none;
            auto plain = juce::JSON::parse (ProjectFile::toJson (Song::makeDefault()));
            olderlynx::itemNotesFor0132 (plain, none);
            check ("0.1.32 copy of a project without notes: no line", none.empty());
        }

        // ---- .flp: the project notes are FL's Comments, both ways
        {
            flpexport::Options options;
            flpexport::Report report;
            const auto project = flp::parseProject (flpexport::exportFlp (now, options, report));
            check (".flp export writes the project notes as FL's Comments", juce::String::fromUTF8 (project.comments.c_str()).replace ("\r", "\n") == juce::String::fromUTF8 (now.info.comments.c_str()),
                   juce::String::fromUTF8 (project.comments.c_str()).substring (0, 60));
            const auto imported = importFlp (project);
            check (".flp import reads them back as the project notes", imported.info.comments == now.info.comments);
        }
        return result;
    }

    // --notes190tjshot <prefix> (round 190tj): the Notes window docked in each mode, its mode menu, floating, the Lyrics
    // panel renamed and the View menu; with LYNX_SHOT_SCALE=1.5 / LYNX_SHOT_SUFFIX=@150 the same at 150 %.
    void runNotes190tjShot (const juce::String& prefix)
    {
        using namespace lynx;
        using itemnotes::Kind;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1600, 900);
        const auto note = [] (const juce::String& what) { std::fprintf (stderr, "notes190tjshot: %s\n", what.toRawUTF8()); };
        const auto shoot = [&prefix, &note] (juce::Component& c, const char* name) {
            note (name);
            savePng (shot::snapshot (c), prefix + "-" + name + ".png");
        };
        const auto settle = [&] {
            for (int k = 0; k < 3; ++k)
                offline.dispatchPendingMessages();
        };
        {
            auto song = makeShowcaseSong (0);
            song.info.title = "Night Drive";
            song.info.comments = "[Intro]\n[5] [Verse 1]\n[5] Headlights on the empty road\n\nMix: vocal up 1 dB in the chorus.";
            const auto bar = song.meter().bar();
            if (song.playlistTracks.size() > 2)
                song.playlistTracks[2].notes = "Bass: keep the sub mono under 120 Hz.\nSidechain from the kick (insert 1), 4 ms attack.\n\nTODO: try the Reese patch in the drop.";
            Marker chorus;
            chorus.tick = 12 * bar;
            chorus.name = "Chorus";
            chorus.notes = "Lift: the pad an octave up, open the filter over 4 bars.";
            song.addMarker (chorus);
            offline.setSong (std::move (song));
        }
        settle();
        ui.selectTabForSnapshot (2);
        ui.showDesktopForSnapshot (false);
        settle();
        auto* panel = ui.getNotesPanelForSnapshot();
        if (panel == nullptr)
            return;
        auto& playlist = ui.getPlaylistForSnapshot();
        panel->setMode (Kind::track);
        playlist.selectTrack (2);
        panel->followForSnapshot();
        settle();
        shoot (ui, "track-desktop");
        shoot (*panel, "track-panel");
        saveMenus (juce::StringArray { trc ("@notes window: Notes") }, std::vector<juce::PopupMenu> { panel->modeMenuForSnapshot() }, prefix + "-mode-menu.png");
        panel->setMode (Kind::project);
        shoot (*panel, "project-panel");
        panel->setMode (Kind::marker);
        offline.getTransport().positionTicks.store ((double) (13 * offline.getSong().meter().bar()));
        panel->followForSnapshot();
        shoot (*panel, "marker-panel");
        panel->setMode (Kind::clip);
        playlist.selectForSnapshot ({});
        panel->followForSnapshot();
        shoot (*panel, "clip-empty-panel");
        panel->setMode (Kind::insert);
        ui.getMixerForSnapshot().selectTrack (1);
        panel->followForSnapshot();
        shoot (*panel, "insert-panel");
        saveMenus (juce::StringArray { "Track" }, std::vector<juce::PopupMenu> { playlist.getTrackMenuForSnapshot (2) }, prefix + "-track-menu.png");
        {
            const auto names = ui.getMenuNamesForSnapshot();
            const auto view = names.indexOf (tr ("View"));
            saveMenus (juce::StringArray { tr ("View") }, std::vector<juce::PopupMenu> { ui.getMenuForSnapshot (juce::jmax (0, view)) }, prefix + "-menu-view.png");
        }
        ui.showNotes (true);
        settle();
        if (auto* window = findToolWindow ("notes"))
        {
            note ("floating");
            savePng (shot::snapshot (*window), prefix + "-floating.png");
            window->setVisible (false);
        }
        ui.hideNotes();
        ui.showNotes (false);
        ui.hideNotes();
        offline.editSong ([] (Song& s) { s.info.comments.clear(); }); // (the empty Lyrics panel: its hint names the shared text)
        ui.showLyrics (false);
        settle();
        if (auto* lyrics = ui.getLyricsPanelForSnapshot())
        {
            lyrics->refresh();
            shoot (*lyrics, "lyrics-empty-panel");
        }
        ui.hideLyrics();
    }
