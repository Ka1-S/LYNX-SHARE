// The Simple dock's Drum Machine tab (round 190lr, DS-39; included by ui/SimpleDock.cpp). BandLab's drum machine dock
// (reference /mnt/e/lynx-work/bandlab190p/shots/09-drum-machine-dock.png): a top row with Length, Swing, the page's own
// ▶ and the patterns A–H with "Add A"; a ruler of beats ("1.1 1.2 …", a bar's first beat in the track colour); the step
// grid, one row per kit sound with its icon and the typing key that plays it; a step at the default velocity in the
// track colour, a softer one darker. The model is core/SimpleSteps.h (a view of the Drums track: nothing new saved).
// Motion: only while the song (or the page's ▶) plays and the page shows, on the main window's 30 Hz tick, and only the
// two columns whose state changed repaint.

class SimpleDock::StepsPage final : public juce::Component,
                                    public juce::SettableTooltipClient,
                                    public demo::CellSource,
                                    public juce::FileDragAndDropTarget,
                                    public juce::DragAndDropTarget
{
public:
    // Round 190yl (audit C-simpleDrumMachine cc092d / K-layoutSimple ed4a73): samples dropped on the grid (from the system
    // or the Browser) become kit sounds of this Drums track, one row each: the Simple layout's way to fill an empty kit
    // (the empty grid says so; the Channel rack it named is hidden in Simple)
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return simplesteps::kitRows (engine.getSong(), track).size() < 64 && track >= 0
               && std::any_of (files.begin(), files.end(), [] (const juce::String& f) { return SampleLibrary::isSampleFile (juce::File (f)); });
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { setDropping (true); }
    void fileDragExit (const juce::StringArray&) override { setDropping (false); }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        setDropping (false);
        std::vector<juce::File> samples;
        for (const auto& f : files)
            if (SampleLibrary::isSampleFile (juce::File (f)))
                samples.emplace_back (f);
        addSounds (samples);
    }
    bool isInterestedInDragSource (const SourceDetails& d) override
    {
        return track >= 0 && BrowserComponent::isBrowserDrag (d) && SampleLibrary::isSampleFile (BrowserComponent::draggedFile (d));
    }
    void itemDragEnter (const SourceDetails&) override { setDropping (true); }
    void itemDragExit (const SourceDetails&) override { setDropping (false); }
    void itemDropped (const SourceDetails& d) override
    {
        setDropping (false);
        addSounds ({ BrowserComponent::draggedFile (d) });
    }
    // the files as new sounds of the kit (one undo step); the number of sounds added
    int addSounds (const std::vector<juce::File>& files)
    {
        if (track < 0 || files.empty() || ! simplesteps::isDrumsTrack (engine.getSong(), track))
            return 0;
        int added = 0;
        engine.editSong (undonames::Action::channelAdd, [this, &files, &added] (Song& s) {
            const auto insert = simpletracks::insertOf (s, track);
            if (insert <= 0)
                return;
            int group = -1;
            std::uint32_t colour = 0;
            for (const auto ch : simplesteps::kitRows (s, track)) // (the kit's own filter group and colour)
                group = s.channels[(std::size_t) ch].group, colour = s.channels[(std::size_t) ch].colour;
            for (const auto& file : files)
            {
                ChannelDef c;
                c.name = file.getFileNameWithoutExtension().toStdString();
                c.instrument = InstrumentKind::sampler;
                c.samplePath = file.getFullPathName().toStdString();
                c.mixerTrack = insert;
                c.group = group;
                if (colour != 0)
                    c.colour = colour;
                s.channels.push_back (std::move (c));
                ++added;
            }
        });
        update();
        return added;
    }
    void setDropping (bool on)
    {
        if (dropping != on)
        {
            dropping = on;
            repaint();
        }
    }
    bool dropping = false;

    explicit StepsPage (AudioEngine& e) : engine (e)
    {
        setComponentID ("simple.dock.drumMachine"); // (round 190np: --demo finds it, and its cells, by this ID)
        // round 190yv (029115): a click gives the grid the keys (arrows move a cursor over the steps, Space turns the step
        // under it over); until an arrow is pressed Space still plays the song, as on the dock's knobs (round 190fc)
        setWantsKeyboardFocus (true);
        getProperties().set ("lynxClickKeepsKeys", true);
        setRepaintsOnMouseActivity (false);
    }

    void show (int newTrack)
    {
        if (newTrack != track)
        {
            letter = 0;
            stopPreview();
            seenCurrentPattern = -2; // round 190yv (60303e): a track just shown opens on the clicked clip's letter
            cursorRow = cursorStep = 0;
            cursorShown = false;
        }
        track = newTrack;
        hideMessage();
        update();
    }

    void update()
    {
        const auto& song = engine.getSong();
        followCurrentPattern();
        rows = simplesteps::kitRows (song, track);
        pattern = simplesteps::letterPattern (song, track, letter);
        if (pattern < 0 && letter != 0)
        {
            letter = 0;
            pattern = simplesteps::letterPattern (song, track, 0);
        }
        steps = pattern >= 0 ? simplesteps::stepCount (song, pattern) : 16;
        cursorRow = juce::jlimit (0, juce::jmax (0, (int) rows.size() - 1), cursorRow); // (round 190yv, 029115)
        cursorStep = juce::jlimit (0, juce::jmax (0, steps - 1), cursorStep);
        resized();
        repaint();
    }

    // Round 190yv (audit C-simpleDrumMachine 60303e): a click on one of the track's pattern clips makes its pattern the
    // song's current one (PlaylistComponent); the page then shows that clip's letter, so the letter edited is the clicked
    // clip's. Not while the song plays: the page shows the letter under the playhead then (BandLab, capture C b), so the
    // letter edited is always the one playing and "Editing A, playing B" never arises here.
    void followCurrentPattern()
    {
        const auto& song = engine.getSong();
        const auto current = song.currentPattern;
        if (current == seenCurrentPattern || songPlaying || previewing)
            return;
        seenCurrentPattern = current;
        if (const auto l = simplesteps::letterOf (song, track, current); l >= 0)
            letter = l;
    }

    // Round 190rb (crash report 00d9f624, 0.1.31.1 Linux: a step's tooltip read song.channels[rows[...]]): the song can
    // change under the page (a project opened, a sound deleted, an undo) a moment before update() runs, and `rows` /
    // `pattern` then name channels and patterns the song no longer has. Each event and paint reads them again first in
    // that case (the layout follows on the next message); true when they were still good.
    bool revalidate()
    {
        const auto& song = engine.getSong();
        const auto good = pattern < (int) song.patterns.size()
                          && std::all_of (rows.begin(), rows.end(), [&song] (int ch) { return ch >= 0 && ch < (int) song.channels.size(); });
        if (good)
            return true;
        rows = simplesteps::kitRows (song, track);
        pattern = simplesteps::letterPattern (song, track, letter);
        if (pattern < 0 && letter != 0)
            pattern = simplesteps::letterPattern (song, track, letter = 0);
        steps = pattern >= 0 ? simplesteps::stepCount (song, pattern) : 16;
        paintRow = velocityRow = velocityStep = -1;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<StepsPage> (this)] {
            if (safe != nullptr)
                safe->update();
        });
        return false;
    }
    void hoverForCheck (juce::Point<int> p) { mouseMove (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, juce::Time::getCurrentTime(), p.toFloat(), juce::Time::getCurrentTime(), 0, false)); }
    juce::Rectangle<int> cellForCheck (int row, int step) const { return cellBounds (row, step); }

    // the main window's 30 Hz tick, only while the page shows (SimpleDock::tickInputMeter)
    void watchPlayback()
    {
        const auto& transport = engine.getTransport();
        const auto playing = transport.playing.load (std::memory_order_relaxed);
        if (previewing && ! playing && juce::Time::getMillisecondCounter() - previewStarted > 500) // (the transport may start a block later)
            stopPreview();
        const auto pos = transport.positionTicks.load (std::memory_order_relaxed);
        // BandLab (capture C b): while the song plays, the dock shows the pattern under the playhead and its ▶, letters and
        // Add are greyed out
        const auto song = playing && ! previewing;
        if (song != songPlaying)
        {
            songPlaying = song;
            repaint (topArea);
        }
        if (! song && isShowing() && engine.getSong().currentPattern != seenCurrentPattern) // round 190yv (60303e): a clicked clip
        {
            const auto before = letter;
            followCurrentPattern();
            if (letter != before)
                update();
        }
        if (song && isShowing())
        {
            const auto& s = engine.getSong();
            for (const auto& c : s.playlist)
                if (c.kind == ClipKind::pattern && c.track == track && ! c.muted && pos >= (double) c.start && pos < (double) c.end())
                {
                    if (const auto l = simplesteps::letterOf (s, track, c.pattern); l >= 0 && l != letter)
                    {
                        letter = l;
                        update();
                    }
                    break;
                }
        }
        const auto step = isShowing() ? simplesteps::playingStep (engine.getSong(), track, pattern, pos, playing) : -1;
        setPlayingStep (step);
    }

    // tests and the shot route
    int rowCountForCheck() const noexcept { return (int) rows.size(); }
    int stepCountForCheck() const noexcept { return steps; }
    int letterForCheck() const noexcept { return letter; }
    int patternForCheck() const noexcept { return pattern; }
    int playingStepForCheck() const noexcept { return shownStep; }
    bool previewingForCheck() const noexcept { return previewing; }
    void clickStepForCheck (int row, int step) { toggle (row, step); }
    void pickLetterForCheck (int l) { pickLetter (l); }
    juce::PopupMenu rowMenuForCheck (int row) { return rowMenu (row); } // (round 190vt)
    // round 190yv (tests): a pattern letter's menu, the grid's keys, the cursor (row, step; -1, -1 while hidden), the kit
    juce::PopupMenu letterMenuForCheck (int l) { return letterMenu (l); }
    bool keyForCheck (const juce::KeyPress& key) { return keyPressed (key); }
    juce::Point<int> cursorForCheck() const noexcept { return cursorShown ? juce::Point<int> (cursorRow, cursorStep) : juce::Point<int> (-1, -1); }
    juce::String kitNameForCheck() const { return kitName(); }
    void stepKitForCheck (int delta) { stepKit (delta); }
    int kitCountForCheck() const { return (int) kits().size(); }
    juce::PopupMenu kitMenuForCheck() { return kitMenu(); }

    // Round 190vt (QW-S2, FL Studio Mobile 4.9's Drums sequencer): a right-click on a row's head — Rotate left / right moves
    // the row's steps one step inside the letter's pattern, wrapping at its length (one undo step); greyed while the song
    // plays, as the page's other edits.
    // Round 190yv (audit C-simpleDrumMachine 23729a): the same menu on a right-click of an empty step (a right-click on a
    // lit step still clears it, a right-drag clears along the row: FL's and BandLab's grid), with the Channel rack's
    // fills (core/RackOps.h fillEverySteps) and Clear row; each one undo step ("step seq edit")
    juce::PopupMenu rowMenu (int row)
    {
        juce::PopupMenu menu;
        const auto ok = ! songPlaying && pattern >= 0 && row >= 0 && row < (int) rows.size();
        const auto rotate = [this, row] (int delta) {
            if (songPlaying || pattern < 0 || row < 0 || row >= (int) rows.size())
                return;
            engine.editSong ([p = pattern, ch = rows[(std::size_t) row], delta, n = steps] (Song& s) {
                if (p >= 0 && p < (int) s.patterns.size())
                    rotateSteps (s.patterns[(std::size_t) p], ch, delta, n);
            });
            repaint();
        };
        menu.addItem (tr ("Rotate left"), ok, false, [rotate] { rotate (-1); });
        menu.addItem (tr ("Rotate right"), ok, false, [rotate] { rotate (1); });
        // round 190yv (23729a): fill every 2nd / 4th step of the row (lit steps stay), clear the row
        const auto fill = [this, row] (int every) {
            if (songPlaying || pattern < 0 || row < 0 || row >= (int) rows.size())
                return;
            engine.editSong (undonames::Action::stepEdit, [p = pattern, ch = rows[(std::size_t) row], every, n = steps] (Song& s) {
                if (p >= 0 && p < (int) s.patterns.size())
                    fillEverySteps (s.patterns[(std::size_t) p], ch, every, n);
            });
            repaint();
        };
        bool rowHasNotes = false;
        if (ok)
            for (const auto& n : engine.getSong().patterns[(std::size_t) pattern].notes)
                rowHasNotes = rowHasNotes || n.channel == rows[(std::size_t) row];
        menu.addSeparator();
        menu.addItem (tr ("Fill each 2 steps"), ok, false, [fill] { fill (2); });
        menu.addItem (tr ("Fill each 4 steps"), ok, false, [fill] { fill (4); });
        menu.addItem (tr ("Clear row"), ok && rowHasNotes, false, [this, row] {
            if (songPlaying || pattern < 0 || row < 0 || row >= (int) rows.size())
                return;
            engine.editSong (undonames::Action::stepEdit, [p = pattern, ch = rows[(std::size_t) row]] (Song& s) {
                if (p < 0 || p >= (int) s.patterns.size())
                    return;
                auto& notes = s.patterns[(std::size_t) p].notes;
                notes.erase (std::remove_if (notes.begin(), notes.end(), [ch] (const Note& n) { return n.channel == ch; }), notes.end());
            });
            repaint();
        });
        return menu;
    }

    // Round 190yv (audit C-simpleDrumMachine 23729a): a right-click on a pattern letter — Copy pattern / Paste pattern /
    // Clear pattern / Duplicate to the next letter. The copy keeps the steps by row (row 0 = the bottom row), so it pastes
    // onto another Drums track's rows too; a paste replaces the letter's steps and length. Each edit is one undo step and
    // shows the letter it changed. Letters are greyed while the song plays (BandLab, capture C b): no menu then.
    juce::PopupMenu letterMenu (int l)
    {
        juce::PopupMenu m;
        if (l < 0 || l >= simplesteps::letterCount)
            return m;
        const auto& song = engine.getSong();
        const auto p = simplesteps::letterPattern (song, track, l);
        const auto hasNotes = p >= 0 && ! song.patterns[(std::size_t) p].notes.empty();
        const auto ok = ! songPlaying && track >= 0;
        m.addItem (tr ("Copy pattern"), ok && hasNotes, false, [this, l] { copyLetter (l); });
        m.addItem (tr ("Paste pattern"), ok && patternClipboard().has, false, [this, l] { pasteLetter (l); });
        m.addItem (tr ("Clear pattern"), ok && hasNotes, false, [this, l] { clearLetter (l); });
        if (l + 1 < simplesteps::letterCount)
            m.addItem (tr ("Duplicate to {0}", { letterText (l + 1) }), ok && hasNotes, false, [this, l] { duplicateLetter (l); });
        return m;
    }
    void addClipForCheck() { addClip(); }
    int messagesShownForCheck() const // visible bubbles on the page
    {
        int n = 0;
        for (auto* c : getChildren())
            n += dynamic_cast<juce::BubbleMessageComponent*> (c) != nullptr && c->isVisible() ? 1 : 0;
        return n;
    }
    void setLengthForCheck (int bars) { setLength (bars); }
    void setSwingForCheck (float v) { setSwing (v); }
    void previewForCheck() { togglePreview(); }
    void playingStepForSnapshot (int step) { setPlayingStep (step); }
    void velocityForCheck (int row, int step, float v) { setVelocity (row, step, v); }
    void velocityToolForSnapshot (bool on) { velocityTool = on; repaint(); }
    juce::PopupMenu lengthMenuForSnapshot() const { return lengthMenu(); }
    juce::Rectangle<int> gridBoundsForSnapshot() const { return gridArea; }
    // round 190np (--demo): a step's cell (row 0 = the bottom row, as drawn), for ui.find / ui.click with "cell"
    juce::Rectangle<int> demoCellBounds (int row, int column) const override
    {
        return row >= 0 && row < (int) rows.size() && column >= 0 && column < steps ? cellBounds (row, column) : juce::Rectangle<int>();
    }
    // a typing key (BandLab's row keys): plays the row and lights its header; −1 when the key is not one of them
    int channelForKey (int keyCode)
    {
        const auto row = simplesteps::rowForKey (keyCode);
        return row >= 0 && row < (int) rows.size() ? rows[(std::size_t) row] : -1;
    }

    void paint (juce::Graphics& g) override
    {
        revalidate();
        const auto& song = engine.getSong();
        const auto colourOfTrack = trackColour();
        // ---- the top row
        if (g.clipRegionIntersects (topArea))
        {
            g.setFont (font (type::body, true));
            g.setColour (colour::textPrimary);
            // round 190yv (b3735c / ed4a73): BandLab's kit picker, "Instrument ‹ 808 ›" (bandlab190p shots/09-drum-machine-dock.png,
            // bandlab182d shots/03-drum-machine-dock.jpg): the name in a capsule with the arrows inside it
            if (! kitBox.isEmpty())
            {
                if (! kitLabel.isEmpty())
                    g.drawText (tr ("Instrument"), kitLabel, juce::Justification::centredRight, false);
                fillRoundRect (g, kitBox.toFloat(), radius::md, hover == Part::kitName ? colour::bg5 : colour::bg4);
                for (const auto part : { Part::kitPrevious, Part::kitNext })
                {
                    const auto r = kitArea (part).toFloat();
                    if (hover == part)
                        fillRoundRect (g, r.reduced (2.0f), radius::sm, colour::bg5);
                    ui::simplelook::drawGlyph (g, part == Part::kitPrevious ? ui::simplelook::Glyph::chevronLeft : ui::simplelook::Glyph::chevronRight,
                                               r.withSizeKeepingCentre (5.0f, 9.0f), hover == part ? colour::textPrimary : colour::textSecondary, 1.5f);
                }
                g.setColour (colour::textPrimary);
                g.drawText (kitName(), kitArea (Part::kitName).reduced (2, 0), juce::Justification::centred, true);
            }
            g.drawText (tr ("Length"), lengthLabel, juce::Justification::centredRight, false);
            // BandLab's Edit: the pointer (click steps on / off) | V (drag a step up / down: its velocity)
            g.drawText (tr ("Edit"), editLabel, juce::Justification::centredRight, false);
            fillRoundRect (g, editBox.toFloat(), editBox.getHeight() * 0.5f, colour::bg4);
            for (int k = 0; k < 2; ++k)
            {
                const auto seg = editBox.withWidth (editBox.getWidth() / 2).translated (k * editBox.getWidth() / 2, 0).reduced (2);
                if ((k == 1) == velocityTool)
                    fillRoundRect (g, seg.toFloat(), seg.getHeight() * 0.5f, colour::bg6);
                g.setColour ((k == 1) == velocityTool ? colour::textPrimary : colour::textSecondary);
                if (k == 0)
                {
                    juce::Path arrow; // (a pointer)
                    const auto c = seg.getCentre().toFloat();
                    arrow.startNewSubPath (c.x - 4.0f, c.y - 6.0f);
                    arrow.lineTo (c.x + 5.0f, c.y + 1.0f);
                    arrow.lineTo (c.x + 0.5f, c.y + 1.5f);
                    arrow.lineTo (c.x - 1.5f, c.y + 6.0f);
                    arrow.closeSubPath();
                    g.strokePath (arrow, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                else
                    g.drawText ("V", seg, juce::Justification::centred, false);
            }
            g.drawText (tr ("Swing"), swingLabel, juce::Justification::centredRight, false);
            g.drawText (tr ("Patterns"), patternsLabel, juce::Justification::centredRight, false);
            // Length: "2 bars ▾"
            fillRoundRect (g, lengthBox.toFloat(), radius::md, hover == Part::length ? colour::bg5 : colour::bg4);
            g.setColour (colour::textPrimary);
            const auto bars = pattern >= 0 ? simplesteps::lengthBars (song, pattern) : 1;
            g.drawText (barsText (bars), lengthBox.reduced (10, 0).withTrimmedRight (14), juce::Justification::centredLeft, false);
            {
                juce::Path down; // (BandLab's ▾)
                const auto cx = (float) lengthBox.getRight() - 14.0f, cy = (float) lengthBox.getCentreY();
                down.startNewSubPath (cx - 4.0f, cy - 2.0f);
                down.lineTo (cx, cy + 2.0f);
                down.lineTo (cx + 4.0f, cy - 2.0f);
                g.setColour (colour::textSecondary);
                g.strokePath (down, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            // Swing: a slim bar in the track colour with a round thumb, and "60%"
            const auto swing = juce::jlimit (0.0f, 1.0f, song.swing);
            const auto bar = swingBar.toFloat();
            fillRoundRect (g, bar.withSizeKeepingCentre (bar.getWidth(), 3.0f), 1.5f, colour::bg5);
            fillRoundRect (g, bar.withSizeKeepingCentre (bar.getWidth(), 3.0f).withWidth (bar.getWidth() * swing), 1.5f, colourOfTrack);
            g.setColour (colour::textPrimary);
            g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ bar.getX() + bar.getWidth() * swing, bar.getCentreY() }));
            g.setFont (font (type::body, true));
            g.drawText (juce::String (juce::roundToInt (swing * 100.0f)) + "%", swingValue, juce::Justification::centredLeft, false);
            // the page's own ▶ (■ while it plays the pattern)
            const auto play = playButton.toFloat();
            const auto ink = songPlaying ? colour::textDisabled : colour::textPrimary; // (greyed while the song plays)
            g.setColour (hover == Part::play && ! songPlaying ? colour::bg5 : colour::bg4);
            g.fillEllipse (play);
            if (previewing)
                g.setColour (ink), g.fillRect (juce::Rectangle<float> (12.0f, 12.0f).withCentre (play.getCentre())); // (BandLab's ■ 12 x 12)
            else
            {
                juce::Path tri; // (BandLab's ▶ 10 x 12)
                const auto c = play.getCentre();
                tri.addTriangle (c.x - 4.0f, c.y - 6.0f, c.x - 4.0f, c.y + 6.0f, c.x + 6.0f, c.y);
                g.setColour (ink);
                g.fillPath (tri);
            }
            // A … H: the shown one white with dark ink (BandLab), the others on the control colour
            const auto with = simplesteps::lettersWithPattern (song, track);
            for (int l = 0; l < simplesteps::letterCount; ++l)
            {
                const auto r = letterBox (l).toFloat();
                const auto shown = l == letter;
                const auto over = hover == Part::letter && hoverIndex == l && ! songPlaying;
                fillRoundRect (g, r, radius::md, shown ? (songPlaying ? colour::textDisabled : over ? colour::textSecondary.brighter (0.4f) : colour::textPrimary)
                                                       : over ? colour::bg5 : colour::bg4);
                g.setColour (shown ? colour::bg0 : songPlaying ? colour::textDisabled : (with & (1u << l)) != 0 ? colour::textPrimary : colour::textSecondary);
                g.setFont (font (type::small, true));
                g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + l)), r.toNearestInt(), juce::Justification::centred, false);
            }
            fillRoundRect (g, addButton.toFloat(), radius::md, hover == Part::add && ! songPlaying ? colour::bg5 : colour::bg4);
            g.setColour (songPlaying ? colour::textDisabled : colour::textPrimary);
            g.setFont (font (type::small, true));
            g.drawText (tr ("Add {0}", { juce::String::charToString ((juce::juce_wchar) ('A' + letter)) }), addButton, juce::Justification::centred, false);
        }
        // ---- the ruler: "1.1 1.2 …" at each beat, a bar's first beat in the track colour
        const auto stepsPerBeat = (int) (song.meter().beat() / ticksPerStep);
        const auto beatsPerBar = juce::jmax (1, (int) (song.barTicks() / juce::jmax<std::int64_t> (1, song.meter().beat())));
        if (g.clipRegionIntersects (rulerArea))
        {
            g.setFont (font (type::caption, true));
            for (int s = 0; s < steps; s += juce::jmax (1, stepsPerBeat))
            {
                const auto beat = s / juce::jmax (1, stepsPerBeat);
                const auto x = cellX (s);
                const auto first = beat % beatsPerBar == 0;
                g.setColour (first ? ui::simplelook::readableOn (colourOfTrack, colour::bg1, 4.5f) : colour::textSecondary);
                g.drawText (juce::String (beat / beatsPerBar + 1) + "." + juce::String (beat % beatsPerBar + 1),
                            juce::Rectangle<int> (x + 2, rulerArea.getY(), 60, rulerArea.getHeight()), juce::Justification::centredLeft, false);
            }
        }
        // ---- the rows: the icon and key, then the steps
        const auto& pat = pattern >= 0 ? song.patterns[(std::size_t) pattern] : emptyPattern;
        for (int row = 0; row < (int) rows.size(); ++row)
        {
            const auto y = rowY (row);
            const auto head = juce::Rectangle<int> (gridArea.getX(), y, headWidth, rowHeight);
            const auto ch = rows[(std::size_t) row];
            if (g.clipRegionIntersects (head))
            {
                const auto lit = row == litRow;
                const auto ink = lit ? colourOfTrack : colour::textSecondary;
                ui::drawTrackIcon (g, iconFor (song.channels[(std::size_t) ch]), juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ (float) head.getX() + 12.0f, (float) head.getCentreY() }), ink);
                // round 190np (coordinator review): the sound's name (elided when long; the tooltip has it whole), and
                // BandLab's typing key as a small badge at the right of the column (it was the key alone: "J E I F O A")
                auto label = head.withTrimmedLeft (26).withTrimmedRight (4);
                if (const auto key = simplesteps::rowKey (row); key != 0)
                {
                    const auto badge = label.removeFromRight (keyBadgeWidth).withSizeKeepingCentre (keyBadgeWidth, juce::jmin (16, rowHeight));
                    g.setColour (colour::bg4);
                    g.fillRoundedRectangle (badge.toFloat(), radius::sm);
                    g.setColour (lit ? colourOfTrack : colour::textDisabled);
                    g.setFont (font (type::caption, true));
                    g.drawText (juce::String::charToString ((juce::juce_wchar) key), badge, juce::Justification::centred, false);
                    label.removeFromRight (4);
                }
                g.setColour (lit ? colourOfTrack : colour::textSecondary);
                g.setFont (font (type::small, true));
                g.drawText (rowName (ch), label, juce::Justification::centredLeft, true);
            }
            for (int s = 0; s < steps; ++s)
            {
                const auto cell = cellBounds (row, s);
                if (! g.clipRegionIntersects (cell))
                    continue;
                const auto beat = s / juce::jmax (1, stepsPerBeat);
                const auto ground = beat % 2 == 0 ? colour::bg3 : colour::bg2; // (BandLab: every other beat a shade darker)
                const auto velocity = stepVelocity (pat, ch, s);
                const auto hovered = hover == Part::cell && hoverIndex == row * maxSteps + s;
                // BandLab (capture bl-drum-preview-playing.png): the steps the playhead is on turn white; an empty cell under
                // the pointer takes a tint of the track colour (bl-drum-hover-cell-off.png)
                if (velocity >= 0.0f && s == shownStep)
                {
                    g.setColour (juce::Colours::white);
                    g.fillRect (cell);
                    continue;
                }
                auto fill = velocity < 0.0f ? ground : ground.interpolatedWith (colourOfTrack, simplesteps::shade (velocity));
                if (velocity < 0.0f && hovered)
                    fill = ground.interpolatedWith (colourOfTrack, 0.18f);
                g.setColour (fill);
                g.fillRect (cell);
                if (velocity >= 0.0f)
                {
                    g.setColour (colourOfTrack.brighter (hovered ? 0.6f : 0.3f));
                    g.drawRect (cell, 1);
                }
            }
        }
        // round 190yv (029115): the keyboard's cursor on its step, in the focus ring's colour (ui/DialogFrame.h keyring)
        if (cursorShown && hasKeyboardFocus (false) && cursorRow < (int) rows.size() && cursorStep < steps)
        {
            g.setColour (colour::accentHover);
            g.drawRect (cursorArea(), 2);
        }
        if (rows.empty() && g.clipRegionIntersects (gridArea))
        {
            g.setColour (colour::textSecondary);
            g.setFont (font (type::small));
            // round 190yl (cc092d / ed4a73): the Simple layout's own way, not the Channel rack it hides
            g.drawFittedText (tr ("This drum track has no sounds. Drag samples here from the Browser or your files: each becomes a row."), gridArea,
                              juce::Justification::centred, 2);
        }
        if (dropping) // (round 190yl: where the drop lands)
        {
            g.setColour (colour::accent.withAlpha (0.10f));
            g.fillRect (gridArea);
            g.setColour (colour::accent);
            g.drawRect (gridArea, 2);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 6);
        topArea = r.removeFromTop (30);
        auto top = topArea;
        // round 190yv (b3735c): the kit picker first, as BandLab's "Instrument ‹ 808 ›" left of Edit; it narrows with the
        // dock (the label goes first) and leaves when there is no room for it
        {
            constexpr int leftNeed = 34 + 8 + 76 + 20 + 52 + 8 + 92 + 20 + 46 + 10 + 110 + 8 + 44;
            constexpr int rightNeed = 58 + 6 + simplesteps::letterCount * 32 + 4 + 6 + 64 + 8 + 28;
            const auto labelWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font (type::body, true), tr ("Instrument"))) + 2;
            const auto spare = top.getWidth() - leftNeed - rightNeed - 16 - 20;
            const auto withLabel = juce::jmin (160, spare - labelWidth - 8);
            kitLabel = kitBox = {};
            if (withLabel >= 96)
            {
                kitLabel = top.removeFromLeft (labelWidth);
                top.removeFromLeft (8);
                kitBox = top.removeFromLeft (withLabel).withSizeKeepingCentre (withLabel, 28);
                top.removeFromLeft (20);
            }
            else if (spare >= 96)
            {
                kitBox = top.removeFromLeft (juce::jmin (160, spare)).withSizeKeepingCentre (juce::jmin (160, spare), 28);
                top.removeFromLeft (20);
            }
        }
        // left: Edit, Length and Swing (BandLab: Edit, Length, Swing in the middle of the row, the kit picker left of them)
        editLabel = top.removeFromLeft (34);
        top.removeFromLeft (8);
        editBox = top.removeFromLeft (76).withSizeKeepingCentre (76, 28);
        top.removeFromLeft (20);
        lengthLabel = top.removeFromLeft (52);
        top.removeFromLeft (8);
        lengthBox = top.removeFromLeft (92).withSizeKeepingCentre (92, 28);
        top.removeFromLeft (20);
        swingLabel = top.removeFromLeft (46);
        top.removeFromLeft (10);
        swingBar = top.removeFromLeft (110).withSizeKeepingCentre (110, 14);
        top.removeFromLeft (8);
        swingValue = top.removeFromLeft (44);
        // right: ▶, Patterns, A … H, Add A
        addButton = top.removeFromRight (58).withSizeKeepingCentre (58, 28);
        top.removeFromRight (6);
        lettersArea = top.removeFromRight (simplesteps::letterCount * 32 + 4).withSizeKeepingCentre (simplesteps::letterCount * 32 + 4, 28);
        top.removeFromRight (6);
        patternsLabel = top.removeFromRight (64);
        top.removeFromRight (8);
        playButton = top.removeFromRight (28).withSizeKeepingCentre (28, 28);
        r.removeFromTop (8);
        // round 190np: the row-name column fits the longest sound name (icon, name, key badge), up to a sixth of the width
        {
            const auto nameFont = font (type::small, true);
            int widest = 0;
            for (const auto ch : rows)
                widest = juce::jmax (widest, juce::roundToInt (juce::GlyphArrangement::getStringWidth (nameFont, rowName (ch))));
            headWidth = juce::jlimit (minHeadWidth, juce::jmax (minHeadWidth, r.getWidth() / 6), 26 + widest + 6 + keyBadgeWidth + 8);
        }
        rulerArea = r.removeFromTop (16).withTrimmedLeft (headWidth);
        r.removeFromTop (2);
        gridArea = r;
        const auto count = juce::jmax (1, (int) rows.size());
        rowHeight = juce::jlimit (10, 24, (gridArea.getHeight() + gap) / count - gap);
        rulerArea = rulerArea.withRight (gridArea.getRight());
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        revalidate();
        setHover (e.getPosition());
        // round 190np: the row-name column's tooltip: the whole name and its typing key
        const auto p = e.getPosition();
        if (const auto row = rowAt (p.y); row >= 0 && p.x >= gridArea.getX() && p.x < gridArea.getX() + headWidth)
        {
            const auto key = simplesteps::rowKey (row);
            setTooltip (rowName (rows[(std::size_t) row]) + (key != 0 ? " (" + tr ("key {0}", { juce::String::charToString ((juce::juce_wchar) key) }) + ")" : juce::String()));
        }
    }
    void mouseExit (const juce::MouseEvent&) override { setHover ({ -1, -1 }); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        revalidate();
        const auto p = e.getPosition();
        paintRow = -1;
        menuRow = menuStep = -1;
        setCursorShown (false); // round 190yv (029115): the mouse took over; an arrow brings the cursor back
        if (kitArea (Part::kitPrevious).contains (p) || kitArea (Part::kitNext).contains (p)) // round 190yv (b3735c)
            return stepKit (kitArea (Part::kitNext).contains (p) ? 1 : -1);
        if (kitBox.contains (p))
        {
            kitMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (kitBox)));
            return;
        }
        if (lengthBox.contains (p))
        {
            lengthMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (lengthBox)),
                                        [safe = juce::Component::SafePointer<StepsPage> (this)] (int id) {
                                            if (safe != nullptr && id > 0)
                                                safe->setLength (id);
                                        });
            return;
        }
        if (swingBar.expanded (6, 8).contains (p))
        {
            draggingSwing = true;
            engine.beginUndoGesture();
            setSwing (swingAt (p.x));
            return;
        }
        if (editBox.contains (p))
        {
            velocityTool = p.x >= editBox.getCentreX();
            repaint (topArea);
            return;
        }
        if (playButton.contains (p))
            return songPlaying ? void() : togglePreview();
        for (int l = 0; l < simplesteps::letterCount; ++l)
            if (letterBox (l).contains (p))
            {
                if (songPlaying)
                    return;
                if (e.mods.isPopupMenu()) // round 190yv (23729a): the letter's own menu
                    return letterMenu (l).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (letterBox (l))));
                return pickLetter (l);
            }
        if (addButton.contains (p))
            return songPlaying ? void() : addClip();
        if (const auto row = rowAt (p.y); row >= 0 && p.x < gridArea.getX() + headWidth && p.x >= gridArea.getX())
        {
            if (e.mods.isPopupMenu()) // round 190vt (QW-S2): FL Studio Mobile 4.9's row menu
                return rowMenu (row).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return audition (row);
        }
        const auto [row, step] = cellAt (p);
        if (row < 0 || pattern < 0)
            return;
        cursorRow = row, cursorStep = step; // (round 190yv: the arrows go on from the clicked step)
        // FL's and BandLab's grid: a click turns the step over; a drag paints that state along the row; right-click clears
        const auto& pat = engine.getSong().patterns[(std::size_t) pattern];
        if (e.mods.isPopupMenu() && stepVelocity (pat, rows[(std::size_t) row], step) < 0.0f)
            menuRow = row, menuStep = step; // round 190yv (23729a): released here without a drag, the row's menu opens
        if (velocityTool && ! e.mods.isPopupMenu()) // (BandLab's V: a vertical drag on a step sets its velocity)
        {
            if (stepVelocity (pat, rows[(std::size_t) row], step) >= 0.0f)
            {
                velocityRow = row, velocityStep = step;
                velocityStart = stepVelocity (pat, rows[(std::size_t) row], step);
                engine.beginUndoGesture();
            }
            return;
        }
        paintOn = ! e.mods.isPopupMenu() && stepVelocity (pat, rows[(std::size_t) row], step) < 0.0f;
        paintRow = row;
        lastPainted = -1;
        engine.beginUndoGesture();
        paintStep (step);
        if (paintOn)
            audition (row);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        revalidate();
        if (draggingSwing)
            return setSwing (swingAt (e.x));
        if (velocityRow >= 0)
            return setVelocity (velocityRow, velocityStep, juce::jlimit (0.05f, 1.0f, velocityStart - (float) e.getDistanceFromDragStartY() / 100.0f));
        if (paintRow < 0)
            return;
        const auto [row, step] = cellAt ({ e.x, rowY (paintRow) + rowHeight / 2 });
        juce::ignoreUnused (row);
        if (step >= 0 && step != menuStep)
            menuRow = menuStep = -1; // (round 190yv: a right-drag clears along the row, no menu)
        if (step >= 0)
            paintStep (step);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (draggingSwing || paintRow >= 0 || velocityRow >= 0)
            engine.endUndoGesture();
        velocityRow = velocityStep = -1;
        draggingSwing = false;
        paintRow = -1;
        if (menuRow >= 0 && menuRow < (int) rows.size()) // round 190yv (23729a): a right-click on an empty step
            rowMenu (menuRow).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        menuRow = menuStep = -1;
    }

    // Round 190yv (audit C-simpleDrumMachine 029115): the grid's keys while it has the keyboard (a click on the page gives
    // it). The arrows show the cursor and move it over the steps (Up = the row above; it stops at the edges), Space or
    // Enter turns the step under it over (one undo step; a step turned on plays its sound, as a click does), Esc hides it.
    // Without the cursor shown Space / Enter / Esc and every other key go on to the main window (Space plays the song,
    // the row letters play their sounds).
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key.getModifiers().isAnyModifierKeyDown())
            return false;
        revalidate();
        if (rows.empty() || pattern < 0)
            return false;
        cursorRow = juce::jlimit (0, (int) rows.size() - 1, cursorRow);
        cursorStep = juce::jlimit (0, juce::jmax (0, steps - 1), cursorStep);
        const auto code = key.getKeyCode();
        const auto rowDelta = code == juce::KeyPress::upKey ? 1 : code == juce::KeyPress::downKey ? -1 : 0;
        const auto stepDelta = code == juce::KeyPress::rightKey ? 1 : code == juce::KeyPress::leftKey ? -1 : 0;
        if (rowDelta != 0 || stepDelta != 0)
        {
            repaint (cursorArea().expanded (1));
            if (cursorShown)
            {
                cursorRow = juce::jlimit (0, (int) rows.size() - 1, cursorRow + rowDelta);
                cursorStep = juce::jlimit (0, juce::jmax (0, steps - 1), cursorStep + stepDelta);
            }
            cursorShown = true;
            repaint (cursorArea().expanded (1));
            return true;
        }
        if (! cursorShown)
            return false;
        if (code == juce::KeyPress::spaceKey || code == juce::KeyPress::returnKey)
        {
            const auto turnsOn = stepVelocity (engine.getSong().patterns[(std::size_t) pattern], rows[(std::size_t) cursorRow], cursorStep) < 0.0f;
            {
                const AudioEngine::NamedEdit named (engine, undonames::Action::stepEdit);
                toggle (cursorRow, cursorStep);
            }
            if (turnsOn)
                audition (cursorRow);
            return true;
        }
        if (code == juce::KeyPress::escapeKey)
        {
            setCursorShown (false);
            return true;
        }
        return false;
    }
    void focusLost (FocusChangeType) override { repaint (cursorArea().expanded (1)); } // (the cursor shows only with the keys)
    void focusGained (FocusChangeType) override { repaint (cursorArea().expanded (1)); }

    // a row's sound was played (its key, a click on its header): the header lights for a moment
    void lightRow (int row)
    {
        if (! ui::motion::enabled()) // round 190yv (029115): the flash is motion: Settings › Animations off, none
            return;
        litRow = row;
        litAt = juce::Time::getMillisecondCounter();
        repaint (gridArea.withWidth (headWidth));
    }

private:
    enum class Part { none, length, swing, play, letter, add, cell, kitPrevious, kitNext, kitName }; // (round 190yv: the kit parts)
    static constexpr int minHeadWidth = 96, keyBadgeWidth = 16, gap = 2, maxSteps = 1024;
    int headWidth = minHeadWidth; // (round 190np: follows the names, resized())
    juce::String rowName (int channel) const
    {
        const auto& song = engine.getSong();
        return channel >= 0 && channel < (int) song.channels.size() ? lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) : juce::String();
    }

    AudioEngine& engine;
    int track = -1, letter = 0, pattern = -1, steps = 16, rowHeight = 20;
    std::vector<int> rows;
    juce::Rectangle<int> topArea, editLabel, editBox, lengthLabel, lengthBox, swingLabel, swingBar, swingValue, playButton, patternsLabel, lettersArea, addButton,
        rulerArea, gridArea, kitLabel, kitBox;
    // round 190yv (029115): the keyboard's cursor (row 0 = the bottom row), shown from the first arrow until a click / Esc
    int cursorRow = 0, cursorStep = 0;
    bool cursorShown = false;
    // round 190yv (23729a): an empty step right-clicked; its row's menu opens on the release unless the mouse dragged
    int menuRow = -1, menuStep = -1;
    // round 190yv (60303e): the song's current pattern the page last followed (-2: none yet)
    int seenCurrentPattern = -2;
    // round 190yv (b3735c): the kit last picked here and its track (session only: the project keeps the rows' sounds)
    juce::String pickedKit;
    int pickedKitTrack = -1, pickedKitIndex = -1;
    Part hover = Part::none;
    int hoverIndex = -1;
    int shownStep = -1;
    bool previewing = false, draggingSwing = false, paintOn = true, songPlaying = false, velocityTool = false;
    int velocityRow = -1, velocityStep = -1;
    float velocityStart = 0.78f;
public:
    juce::String lastMessage; // (the last bubble's text, for the checks)
private:
    std::unique_ptr<juce::BubbleMessageComponent> bubble; // "Make a beat first..." (round 190nr: one, owned)
    int paintRow = -1, lastPainted = -1, litRow = -1;
    juce::uint32 litAt = 0, previewStarted = 0;
    const Pattern emptyPattern {};

    juce::Colour trackColour() const
    {
        const auto& song = engine.getSong();
        const auto own = track >= 0 && track < (int) song.playlistTracks.size() ? song.playlistTracks[(std::size_t) track].colour : 0u;
        return juce::Colour (own != 0 ? own : simpletracks::defaultColour (simpletracks::Kind::drums)).withAlpha (1.0f);
    }

    static juce::String barsText (int bars) { return bars == 1 ? tr ("1 bar") : tr ("{0} bars", { juce::String (bars) }); }

    static trackicons::Icon iconFor (const ChannelDef& c)
    {
        using I = trackicons::Icon;
        if (c.icon > 0)
            if (const auto own = trackicons::iconFor (c.icon); own != I::none && own != I::tag)
                return own;
        const auto name = lynx::utf8text::toJuce (c.name).toLowerCase();
        switch (c.instrument)
        {
            case InstrumentKind::kick: return I::kick;
            case InstrumentKind::snare: return I::snare;
            case InstrumentKind::hat: return I::hiHat;
            case InstrumentKind::clap: return I::clap;
            default: break;
        }
        return name.contains ("kick") || name.contains ("808") ? I::kick
               : name.contains ("snare") || name.contains ("rim") ? I::snare
               : name.contains ("hat") ? I::hiHat
               : name.contains ("clap") || name.contains ("snap") ? I::clap
               : name.contains ("crash") || name.contains ("ride") || name.contains ("cymbal") ? I::cymbal
               : name.contains ("shaker") ? I::shaker
               : name.contains ("tamb") ? I::tambourine
               : name.contains ("cowbell") ? I::cowbell
                                           : I::percussion;
    }

    // the step's velocity (the loudest note starting there), −1 for an empty step
    static float stepVelocity (const Pattern& p, int channel, int step)
    {
        const auto tick = (std::int64_t) step * ticksPerStep;
        auto v = -1.0f;
        for (const auto& n : p.notes)
        {
            if (n.start > tick)
                break;
            if (n.start == tick && n.channel == channel && ! n.muted)
                v = juce::jmax (v, n.velocity);
        }
        return v;
    }

    int rowY (int row) const { return gridArea.getY() + ((int) rows.size() - 1 - row) * (rowHeight + gap); } // (row 0 at the bottom)
    int rowAt (int y) const
    {
        for (int row = 0; row < (int) rows.size(); ++row)
            if (y >= rowY (row) && y < rowY (row) + rowHeight)
                return row;
        return -1;
    }
    int cellX (int step) const
    {
        const auto left = gridArea.getX() + headWidth;
        return left + (int) ((std::int64_t) step * (gridArea.getRight() - left + gap) / juce::jmax (1, steps));
    }
    juce::Rectangle<int> cellBounds (int row, int step) const
    {
        const auto x = cellX (step);
        return { x, rowY (row), juce::jmax (1, cellX (step + 1) - x - gap), rowHeight };
    }
    std::pair<int, int> cellAt (juce::Point<int> p) const
    {
        const auto row = rowAt (p.y);
        if (row < 0 || p.x < gridArea.getX() + headWidth || p.x >= gridArea.getRight())
            return { -1, -1 };
        for (int s = 0; s < steps; ++s)
            if (p.x >= cellX (s) && p.x < cellX (s + 1))
                return { row, s };
        return { -1, -1 };
    }
    juce::Rectangle<int> letterBox (int l) const { return { lettersArea.getX() + l * 32 + 2, lettersArea.getY(), 28, lettersArea.getHeight() }; }
    float swingAt (int x) const { return juce::jlimit (0.0f, 1.0f, (float) (x - swingBar.getX()) / (float) juce::jmax (1, swingBar.getWidth())); }

    // ---- round 190yv (029115): the keyboard's cursor
    juce::Rectangle<int> cursorArea() const
    {
        return cursorRow >= 0 && cursorRow < (int) rows.size() && cursorStep >= 0 && cursorStep < steps ? cellBounds (cursorRow, cursorStep).expanded (2)
                                                                                                       : juce::Rectangle<int>();
    }
    void setCursorShown (bool on)
    {
        if (cursorShown == on)
            return;
        cursorShown = on;
        repaint (cursorArea().expanded (1));
    }

    // ---- round 190yv (23729a): a pattern letter's Copy / Paste / Clear / Duplicate
    struct PatternCopy
    {
        bool has = false;
        std::int64_t length = 0;
        bool draft = false;
        std::vector<Note> notes; // (`channel` = the row, 0 = the bottom row)
    };
    static PatternCopy& patternClipboard()
    {
        static PatternCopy copy;
        return copy;
    }
    static juce::String letterText (int l) { return juce::String::charToString ((juce::juce_wchar) ('A' + l)); }

    void copyLetter (int l)
    {
        const auto& song = engine.getSong();
        const auto p = simplesteps::letterPattern (song, track, l);
        if (p < 0)
            return;
        const auto& pat = song.patterns[(std::size_t) p];
        PatternCopy copy;
        copy.has = true;
        copy.length = pat.lengthTicks;
        copy.draft = pat.draftLength;
        for (auto n : pat.notes)
            if (const auto it = std::find (rows.begin(), rows.end(), n.channel); it != rows.end())
            {
                n.channel = (int) (it - rows.begin());
                copy.notes.push_back (n);
            }
        patternClipboard() = std::move (copy);
    }
    void pasteLetter (int l)
    {
        if (! patternClipboard().has || track < 0 || songPlaying)
            return;
        engine.editSong (undonames::Action::stepEdit, [t = track, l, target = rows, copy = patternClipboard()] (Song& s) {
            const auto p = simplesteps::ensureLetter (s, t, l);
            if (p < 0)
                return;
            std::vector<Note> notes;
            for (auto n : copy.notes)
                if (n.channel >= 0 && n.channel < (int) target.size())
                {
                    n.channel = target[(std::size_t) n.channel];
                    notes.push_back (n);
                }
            auto& pat = s.patterns[(std::size_t) p];
            pat.notes = std::move (notes);
            pat.lengthTicks = copy.length;
            pat.draftLength = copy.draft;
            pat.sortNotes();
        });
        pickLetter (l);
    }
    void clearLetter (int l)
    {
        if (track < 0 || songPlaying)
            return;
        engine.editSong (undonames::Action::stepEdit, [t = track, l] (Song& s) {
            if (const auto p = simplesteps::letterPattern (s, t, l); p >= 0)
                s.patterns[(std::size_t) p].notes = std::vector<Note>();
        });
        pickLetter (l);
    }
    void duplicateLetter (int l)
    {
        if (track < 0 || songPlaying || l + 1 >= simplesteps::letterCount)
            return;
        engine.editSong (undonames::Action::patternClone, [t = track, l] (Song& s) {
            const auto from = simplesteps::letterPattern (s, t, l);
            const auto to = from >= 0 ? simplesteps::ensureLetter (s, t, l + 1) : -1;
            if (to < 0 || to == from)
                return;
            const auto source = s.patterns[(std::size_t) from]; // (a copy: ensureLetter may have moved the list)
            auto& target = s.patterns[(std::size_t) to];
            target.notes = source.notes;
            target.lengthTicks = source.lengthTicks;
            target.draftLength = source.draftLength;
        });
        pickLetter (l + 1);
    }

    // ---- round 190yv (audit C-simpleDrumMachine b3735c, K-layoutSimple ed4a73): BandLab's "Instrument ‹ 808 ›". The kits:
    // LYNX's own (Loop Starter's genre kits, core/LoopStarter.h: with FL Studio installed its genre kits and installed
    // one-shot packs, else LYNX's built-in drums), then the user's Sampler kits (Documents/LYNX/Sampler kits, the Pads
    // tab's "Save the pads as a kit..."). A pick swaps the rows' sounds in one undo step and keeps every step: a row takes
    // the kit's sound of the same name ("Kick"), the other rows the kit's remaining sounds in order; rows past the kit's
    // sounds keep theirs. The project keeps only the rows' sounds (no file change); the name shown is the last kit picked
    // here, else "Custom" (BandLab's word for a kit of its own, Sampler kits capture).
    juce::Rectangle<int> kitArea (Part part) const
    {
        if (kitBox.isEmpty())
            return {};
        auto r = kitBox;
        const auto previous = r.removeFromLeft (24);
        const auto next = r.removeFromRight (24);
        return part == Part::kitPrevious ? previous : part == Part::kitNext ? next : r;
    }
    struct Kit
    {
        juce::String name;
        std::string genre; // a LYNX kit: Loop Starter's genre id
        juce::File file;   // a Sampler kit of the user's
    };
    struct KitSound
    {
        std::string name;
        InstrumentKind instrument = InstrumentKind::sampler;
        std::string samplePath;
    };
    std::vector<Kit> kits() const
    {
        std::vector<Kit> out;
        const auto& sources = loopstarterui::sources(); // (read once; a Drums track was made from it already)
        if (sources.config != nullptr)
            for (const auto* g : sources.config->listed())
                out.push_back ({ utf8 (g->label), g->id, {} });
        auto files = PadsPage::kitsFolder().findChildFiles (juce::File::findFiles, false, "*.lynxkit");
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
        for (const auto& f : files)
            out.push_back ({ f.getFileNameWithoutExtension(), {}, f });
        return out;
    }
    std::vector<KitSound> kitSounds (const Kit& kit) const
    {
        std::vector<KitSound> out;
        if (! kit.genre.empty())
        {
            // (a fixed seed: a kit is the same sounds each time it is picked)
            for (const auto& c : loopstarter::kitChannels (loopstarter::generate (loopstarterui::sources(), kit.genre, 190)))
                out.push_back ({ c.name, c.instrument, c.samplePath });
            return out;
        }
        const auto json = lynx::safejson::parse (kit.file.loadFileAsString()); // (the Pads tab's own reader's checks)
        if ((int) json.getProperty ("lynxSamplerKit", 0) != 1)
            return out;
        std::vector<std::pair<int, KitSound>> pads;
        if (const auto* list = json.getProperty ("pads", {}).getArray())
            for (const auto& v : *list)
            {
                const juce::File f (v.getProperty ("file", "").toString());
                if (! f.existsAsFile() || ! SampleLibrary::isSampleFile (f))
                    continue;
                pads.push_back ({ (int) v.getProperty ("pad", 0),
                                  { v.getProperty ("name", f.getFileNameWithoutExtension()).toString().toStdString(), InstrumentKind::sampler, f.getFullPathName().toStdString() } });
            }
        std::stable_sort (pads.begin(), pads.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
        for (auto& p : pads)
            out.push_back (std::move (p.second));
        return out;
    }
    juce::String kitName() const { return pickedKitTrack == track && pickedKit.isNotEmpty() ? pickedKit : tr ("Custom"); }
    void applyKit (const Kit& kit, int index)
    {
        if (track < 0 || rows.empty())
            return;
        const auto sounds = kitSounds (kit);
        if (sounds.empty())
            return;
        std::vector<int> pick (rows.size(), -1);
        std::vector<bool> used (sounds.size(), false);
        for (std::size_t r = 0; r < rows.size(); ++r)
            for (std::size_t i = 0; i < sounds.size(); ++i)
                if (! used[i] && rowName (rows[r]).equalsIgnoreCase (utf8 (sounds[i].name)))
                {
                    pick[r] = (int) i;
                    used[i] = true;
                    break;
                }
        std::size_t next = 0;
        for (auto& p : pick)
            if (p < 0)
            {
                while (next < sounds.size() && used[next])
                    ++next;
                if (next < sounds.size())
                    p = (int) next, used[next] = true;
            }
        engine.editSong (undonames::Action::channelSample, [rowsNow = rows, pick, sounds] (Song& s) {
            for (std::size_t r = 0; r < rowsNow.size(); ++r)
                if (pick[r] >= 0 && rowsNow[r] >= 0 && rowsNow[r] < (int) s.channels.size())
                {
                    auto& c = s.channels[(std::size_t) rowsNow[r]];
                    const auto& sound = sounds[(std::size_t) pick[r]];
                    c.name = sound.name;
                    c.instrument = sound.instrument;
                    if (sound.instrument == InstrumentKind::sampler)
                        c.samplePath = sound.samplePath;
                    else
                        c.samplePath.clear();
                }
        });
        pickedKit = kit.name;
        pickedKitTrack = track;
        pickedKitIndex = index;
        update();
    }
    void stepKit (int delta)
    {
        const auto list = kits();
        if (list.empty() || track < 0)
            return;
        const auto count = (int) list.size();
        auto i = pickedKitTrack == track ? pickedKitIndex : -1;
        if (i >= count || (i >= 0 && list[(std::size_t) i].name != pickedKit)) // (the list changed: find the kit by its name)
        {
            i = -1;
            for (int k = 0; k < count && i < 0; ++k)
                if (list[(std::size_t) k].name == pickedKit)
                    i = k;
        }
        i = i < 0 ? (delta > 0 ? 0 : count - 1) : ((i + delta) % count + count) % count;
        applyKit (list[(std::size_t) i], i);
    }
    juce::PopupMenu kitMenu()
    {
        juce::PopupMenu m;
        const auto list = kits();
        const auto ok = track >= 0 && ! rows.empty();
        bool mine = false;
        for (int i = 0; i < (int) list.size(); ++i)
        {
            const auto& kit = list[(std::size_t) i];
            if (kit.genre.empty() && ! mine)
            {
                m.addSectionHeader (tr ("My kits"));
                mine = true;
            }
            m.addItem (kit.name, ok, pickedKitTrack == track && kit.name == pickedKit, [this, kit, i] { applyKit (kit, i); });
        }
        return m;
    }

    juce::PopupMenu lengthMenu() const
    {
        juce::PopupMenu m;
        const auto bars = pattern >= 0 ? simplesteps::lengthBars (engine.getSong(), pattern) : 1;
        for (auto b : simplesteps::lengthChoices)
            m.addItem (b, barsText (b), pattern >= 0, b == bars);
        return m;
    }

    void setHover (juce::Point<int> p)
    {
        auto part = Part::none;
        int index = -1;
        if (kitBox.contains (p)) // round 190yv (b3735c)
            part = kitArea (Part::kitPrevious).contains (p) ? Part::kitPrevious : kitArea (Part::kitNext).contains (p) ? Part::kitNext : Part::kitName;
        else if (lengthBox.contains (p))
            part = Part::length;
        else if (playButton.contains (p))
            part = Part::play;
        else if (addButton.contains (p))
            part = Part::add;
        else
        {
            for (int l = 0; l < simplesteps::letterCount && part == Part::none; ++l)
                if (letterBox (l).contains (p))
                    part = Part::letter, index = l;
            if (part == Part::none)
                if (const auto [row, step] = cellAt (p); row >= 0)
                    part = Part::cell, index = row * maxSteps + step;
        }
        if (part == hover && index == hoverIndex)
            return;
        const auto area = [this] (Part pt, int i) -> juce::Rectangle<int> {
            switch (pt)
            {
                case Part::length: return lengthBox;
                case Part::play: return playButton;
                case Part::add: return addButton;
                case Part::letter: return letterBox (i);
                case Part::cell: return cellBounds (i / maxSteps, i % maxSteps).expanded (1);
                case Part::kitPrevious:
                case Part::kitNext:
                case Part::kitName: return kitBox; // (round 190yv)
                default: return {};
            }
        };
        repaint (area (hover, hoverIndex));
        hover = part;
        hoverIndex = index;
        repaint (area (hover, hoverIndex));
        if (part == Part::kitPrevious || part == Part::kitNext) // round 190yv (b3735c)
            setTooltip (part == Part::kitNext ? tr ("Next kit") : tr ("Previous kit"));
        else if (part == Part::kitName)
            setTooltip (tr ("Pick a drum kit: the steps stay, each row takes the new kit's sound"));
        else if (part == Part::play)
            setTooltip (previewing ? tr ("Stop the pattern") : tr ("Play this pattern on its own"));
        else if (part == Part::add)
            setTooltip (tr ("Put this pattern on the track at the song position"));
        else if (part == Part::cell && index / maxSteps < (int) rows.size())
            setTooltip (rowName (rows[(std::size_t) (index / maxSteps)]));
        else
            setTooltip ({});
    }

    void setPlayingStep (int step)
    {
        if (litRow >= 0 && juce::Time::getMillisecondCounter() - litAt > 150)
        {
            litRow = -1;
            repaint (gridArea.withWidth (headWidth));
        }
        if (step == shownStep)
            return;
        const auto column = [this] (int s) { return s < 0 ? juce::Rectangle<int>() : juce::Rectangle<int> (cellX (s), gridArea.getY(), cellX (s + 1) - cellX (s), gridArea.getHeight()); };
        repaint (column (shownStep));
        shownStep = step;
        repaint (column (shownStep));
    }

    void hideMessage()
    {
        if (bubble != nullptr)
            bubble->setVisible (false);
    }

    void toggle (int row, int step)
    {
        if (row < 0 || row >= (int) rows.size() || pattern < 0 || step < 0 || step >= steps)
            return;
        hideMessage();
        engine.editSong ([p = pattern, ch = rows[(std::size_t) row], step] (Song& s) {
            if (p < (int) s.patterns.size())
                s.patterns[(std::size_t) p].toggleStep (ch, step);
        });
        repaint (cellBounds (row, step).expanded (1));
    }

    void paintStep (int step)
    {
        if (step == lastPainted || paintRow < 0 || pattern < 0)
            return;
        hideMessage();
        lastPainted = step;
        const auto ch = rows[(std::size_t) paintRow];
        const auto& pat = engine.getSong().patterns[(std::size_t) pattern];
        if ((stepVelocity (pat, ch, step) >= 0.0f) != paintOn)
            toggle (paintRow, step);
    }

    void setVelocity (int row, int step, float v)
    {
        if (pattern < 0 || row < 0 || row >= (int) rows.size())
            return;
        engine.editSong ([p = pattern, ch = rows[(std::size_t) row], tick = (std::int64_t) step * ticksPerStep, v] (Song& s) {
            if (p < (int) s.patterns.size())
                for (auto& n : s.patterns[(std::size_t) p].notes)
                    if (n.channel == ch && n.start == tick)
                        n.velocity = v;
        });
        repaint (cellBounds (row, step).expanded (1));
    }

    void audition (int row)
    {
        if (row < 0 || row >= (int) rows.size())
            return;
        const auto ch = rows[(std::size_t) row];
        engine.sendLiveNote (ch, 60, 0.78f, true, false);
        engine.sendLiveNote (ch, 60, 0.0f, false, false);
        lightRow (row);
    }

    void pickLetter (int l)
    {
        if (l < 0 || l >= simplesteps::letterCount)
            return;
        if (simplesteps::letterPattern (engine.getSong(), track, l) < 0)
            engine.editSong ([t = track, l] (Song& s) { simplesteps::ensureLetter (s, t, l); });
        letter = l;
        hideMessage();
        const auto wasPreviewing = previewing;
        update();
        // (the preview goes on with the new letter.) Round 190yv (60303e): the picked letter is the song's current pattern
        // too (not undoable, as a clip click makes it), so a later click on a clip of another letter shows that letter
        if (pattern >= 0 && (wasPreviewing || (! songPlaying && engine.getSong().currentPattern != pattern)))
        {
            seenCurrentPattern = pattern;
            engine.editSong ([p = pattern] (Song& s) { s.currentPattern = p; }, false);
        }
    }

    void addClip()
    {
        // BandLab (capture C e): an empty pattern is not put on the track: "Make a beat first before exporting it to a track."
        if (pattern < 0 || engine.getSong().patterns[(std::size_t) pattern].notes.empty())
        {
            // round 190nr: one bubble, kept (a new click shows it again instead of stacking another), and gone as soon as
            // the pattern gets a step (the 0.1.30 shot route showed it over the grid after the beat was made)
            if (bubble == nullptr)
            {
                bubble = std::make_unique<juce::BubbleMessageComponent> (300);
                addChildComponent (*bubble);
            }
            bubble->showAt (addButton, juce::AttributedString (tr ("Make a beat first before exporting it to a track.")), 2500, true, false);
            lastMessage = tr ("Make a beat first before exporting it to a track.");
            return;
        }
        const auto at = (std::int64_t) juce::jmax (0.0, engine.getTransport().positionTicks.load (std::memory_order_relaxed));
        engine.editSong ([t = track, l = letter, at] (Song& s) {
            simplesteps::ensureLetter (s, t, l);
            simplesteps::addLetterClip (s, t, l, at);
        });
    }

    void setLength (int bars)
    {
        if (pattern < 0)
            return;
        engine.editSong ([p = pattern, bars] (Song& s) { simplesteps::setLengthBars (s, p, bars); });
        update();
    }

    void setSwing (float v)
    {
        if (std::abs (engine.getSong().swing - v) < 1.0e-4f)
            return;
        engine.editSong ([v] (Song& s) { s.swing = v; });
        repaint (topArea);
    }

    void togglePreview()
    {
        if (previewing)
            return stopPreview (true);
        if (pattern < 0)
            return;
        if (engine.getTransport().playing.load (std::memory_order_relaxed))
            engine.stop();
        engine.editSong ([p = pattern] (Song& s) {
            s.mode = PlayMode::pattern;
            s.currentPattern = p;
        }, false);
        previewing = true;
        previewStarted = juce::Time::getMillisecondCounter();
        engine.play();
        repaint (playButton);
    }

    void stopPreview (bool stopTransport = false)
    {
        if (! previewing)
            return;
        previewing = false;
        if (stopTransport)
            engine.stop();
        engine.editSong ([] (Song& s) { s.mode = PlayMode::song; }, false); // (the Simple workflow plays the song)
        repaint (playButton);
    }
};
