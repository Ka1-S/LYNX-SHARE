    // Round 190vq: #411 FL's Piano roll Chopper window (FL's names, Group notes, the live preview, one undo step on Accept);
    // #407 Clone keeps the other patterns' names (a LYNX extra, on); #412 the "Live / Reaper style" shortcut set over the
    // user's own keys. Through the real tool panel and key map. Included in the app class of Main.cpp; --round190vqtest
    // <report> [--round190vqshot <prefix>] and --selftest "round190vq". Opens no modal window.
    juce::String round190vqCheck (juce::String& log, const juce::String& shotPrefix = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // ---- #411: the Chopper (Alt+U) on one note of a beat
        {
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.currentPattern = 0;
            auto& pattern = song.patterns[0];
            pattern.notes.clear();
            Note n;
            n.start = ppq;
            n.length = ppq;
            n.key = 60;
            n.channel = 0;
            pattern.notes.push_back (n);
            offline.setSong (song);
            offline.setSelectedChannel (0);

            check ("411 Alt+U is the Piano roll's Chop... (the Chopper)",
                   keys::KeyMap (oskeys::Platform::flReference()).find ({ 'U', keys::alt }, keys::Context::pianoRoll, false) == "pianoRoll.chop");

            auto panel = makeNoteToolPanel (offline, NoteTool::chop, { 0 }, ppq / 4);
            juce::StringArray labels;
            std::vector<juce::ToggleButton*> toggles;
            juce::TextButton* acceptButton = nullptr;
            for (auto* child : panel->getChildren())
            {
                if (auto* l = dynamic_cast<juce::Label*> (child))
                    labels.add (l->getText());
                if (auto* t = dynamic_cast<juce::ToggleButton*> (child))
                    toggles.push_back (t);
                else if (auto* b = dynamic_cast<juce::TextButton*> (child); b != nullptr && b->getButtonText() == tr ("Accept"))
                    acceptButton = b;
            }
            check ("411 FL's names: Pattern, Time mul, Absolute pattern, Group notes",
                   labels.contains (tr ("Pattern")) && labels.contains (tr ("Time mul")) && labels.contains (tr ("Absolute pattern")) && labels.contains (tr ("Group notes")),
                   labels.joinIntoString ("|"));
            check ("411 FL's defaults: Absolute pattern on, Group notes off", toggles.size() == 2 && toggles[0]->getToggleState() && ! toggles[1]->getToggleState());
            check ("411 one note is \"1 note.\" (batch 6 review: it read \"1 notes.\")",
                   labels.contains (tr ("1 note. Changes are heard and seen right away; Accept keeps them as one undo step.")), labels.joinIntoString ("|"));

            // the live preview: the pattern shows the chopped notes while the window is open, nothing in the history
            const auto& shown = offline.getSong().patterns[0].notes;
            check ("411 live preview: four 1/16 pieces while the window is open", shown.size() == 4 && shown[1].start - shown[0].start == ppq / 4,
                   juce::String ((int) shown.size()));
            check ("411 the preview is no undo step", ! offline.canUndo());

            // the shots in the window's own state, as it opens (FL's defaults: Absolute pattern on, Group notes off); the Group
            // notes part below turns that switch on (batch 6 review: the first shots were taken after it, with it ticked)
            if (shotPrefix.isNotEmpty())
                for (const auto scale : { 1.0f, 1.5f })
                {
                    const auto image = panel->createComponentSnapshot (panel->getLocalBounds(), true, scale);
                    juce::File file (shotPrefix + (scale > 1.0f ? "-chopper@150.png" : "-chopper.png"));
                    file.deleteFile();
                    if (auto out = file.createOutputStream())
                        juce::PNGImageFormat().writeImageToStream (image, *out);
                }

            if (toggles.size() == 2)
            {
                toggles[1]->setToggleState (true, juce::dontSendNotification);
                if (toggles[1]->onClick)
                    toggles[1]->onClick();
            }
            const auto& grouped = offline.getSong().patterns[0].notes;
            check ("411 Group notes: the pieces share one new group",
                   grouped.size() == 4 && grouped[0].group > 0 && std::all_of (grouped.begin(), grouped.end(), [&] (const Note& x) { return x.group == grouped[0].group; }));

            if (acceptButton != nullptr && acceptButton->onClick)
                acceptButton->onClick();
            check ("411 Accept keeps the chopped notes", offline.getSong().patterns[0].notes.size() == 4);
            check ("411 Accept is one undo step", offline.canUndo());
            offline.undo();
            check ("411 one Undo brings the note back", offline.getSong().patterns[0].notes.size() == 1 && ! offline.canUndo(),
                   juce::String ((int) offline.getSong().patterns[0].notes.size()));
            panel.reset();
        }

        // ---- #407: Clone from the Patterns menu keeps the other names (the extra, on by default)
        {
            Song s;
            s.patterns.resize (4);
            for (int i = 0; i < 4; ++i)
                s.patterns[(std::size_t) i].name = "Pattern " + std::to_string (i + 1);
            auto fl = s;
            clonePattern (fl, 2, false);
            clonePattern (s, 2, patternclone::keepNames());
            check ("407 the extra is on by default", patternclone::keepNames() && extras::defaultOn ("patterns.cloneKeepsNames"));
            check ("407 Clone of Pattern 3 leaves Pattern 4's name", s.patterns[3].name == "Pattern 3 #2" && s.patterns[4].name == "Pattern 4",
                   juce::String (s.patterns[3].name) + ", " + juce::String (s.patterns[4].name));
            check ("407 off: FL's renumbering", fl.patterns[3].name == "Pattern 4" && fl.patterns[4].name == "Pattern 5");
        }

        // ---- #412: the shortcut set
        {
            keys::KeyMap map (oskeys::Platform::flReference());
            map.setChords ("playlist.deselect", { keys::Chord { keys::f7, keys::shift } }); // (a key of the user's own)
            map.setShortcutSet (keys::ShortcutSet::liveReaper);
            check ("412 Live / Reaper style: Ctrl+D duplicates in the Piano roll and the Playlist",
                   map.find ({ 'D', keys::ctrl }, keys::Context::pianoRoll, false) == "pianoRoll.duplicate"
                       && map.find ({ 'D', keys::ctrl }, keys::Context::playlist, false) == "playlist.duplicate");
            check ("412 FL's Deselect moves to Ctrl+Shift+A; the user's own key stays",
                   map.find ({ 'A', (std::uint8_t) (keys::ctrl | keys::shift) }, keys::Context::pianoRoll, false) == "pianoRoll.deselect"
                       && map.chordsFor ("playlist.deselect") == std::vector<keys::Chord> { keys::Chord { keys::f7, keys::shift } });
            check ("412 the names", juce::String (keys::shortcutSetName (keys::ShortcutSet::fl)) == "FL Studio"
                                        && juce::String (keys::shortcutSetName (keys::ShortcutSet::liveReaper)) == "Live / Reaper style");
        }
        return result;
    }
