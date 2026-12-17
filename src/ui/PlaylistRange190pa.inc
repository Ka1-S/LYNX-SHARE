// Round 190pa (research190oe P14, LYNX extra): a range on chosen tracks (REAPER's razor edit, Live's time selection over
// some tracks). Included by PlaylistComponent.cpp. core/RangeEdit.h does the work on the song; Song::trackRange holds the
// range, so it is saved with the project and undo brings it back with the edit.
//
// Ctrl+Alt+drag in the grid draws it in the Pattern layout (FL 2026's Playlist has no Ctrl+Alt+drag of its own: Ctrl+drag
// selects, Alt turns snap off); in the Clip-launch Arrangement a plain drag on empty space does, as Live's time selection
// (rollup 0.1.31 step 7). Over the rows it crosses: the tracks' clips and automation lanes, or one lane when the drag stays on it. Its
// edges sit on the nearest grid lines. A drag inside it moves what it holds (the clips are cut at its edges), a right-
// click opens its menu, Delete / Ctrl+X / C / V / B (or D) / E act on it, Esc or any other press clears it.
//
// Round 190y0 (issue #426, REAPER 7 user guide 7.2.3 / 7.3 / 18.38): the Simple layout has ranges too (Ctrl+Alt+drag); the
// tool strip's Razor switch (REAPER's razor edit button; Simple always, Pattern with the extra) makes a plain drag draw
// one; Ctrl+drag inside a range lays a copy (REAPER, Live); every command is one undo step with its own name
// (core/UndoNames.h range*). FL's gestures in the Pattern layout are untouched while the extra is off.
//
// Round 190y2 (issue #426, REAPER 7 user guide 7.2.3): Alt+drag of an edge stretches what every range holds (Shift+Alt:
// no snap; Shift alone moves an edge without snap); Shift+drag with the Razor switch (Shift+Ctrl+Alt+drag without it)
// adds a range to the set, on other tracks or at other times; a move, a copy and every command act on all of them.
// Not in the Clip-launch Arrangement: Live's time selection is one span with no edge handles.

rangeedit::Layout PlaylistComponent::rangeLayout() const
{
    if (simpleHeaders)
        return rangeedit::Layout::simple;
    return layoutstyle::current() == layoutstyle::Style::clipLaunch ? rangeedit::Layout::clipLaunch : rangeedit::Layout::pattern;
}

bool PlaylistComponent::rangeEditsOn() const
{
    // (round 190y0, issue #426: the Simple layout too; was the Clip-launch layout and the Pattern layout's extra)
    return rangeedit::editsOn (rangeLayout());
}

void PlaylistComponent::setRazorSwitch (bool on)
{
    // round 190y0 (issue #426): REAPER's razor edit button. On: a drag in the grid draws a range, over clips too
    rangeedit::razorSwitch() = on;
    tools.setRazorOn (on);
    if (on && isShowing())
        ui::postHint ({ tr ("Razor edits: drag over the tracks to draw a range; drag inside it to move it, Ctrl+drag to copy it"), {}, false, false }, 5000);
    repaint();
}

rangeedit::RangeSetClip& PlaylistComponent::rangeClipboard()
{
    static rangeedit::RangeSetClip clip; // (round 190y2: every range of the set)
    return clip;
}

bool& PlaylistComponent::rangeClipboardNewest()
{
    static bool newest = false;
    return newest;
}

int& PlaylistComponent::rangeClipboardTop()
{
    static int top = 0;
    return top;
}

TrackRange PlaylistComponent::rangeAt (juce::Point<int> a, juce::Point<int> b) const
{
    const auto laneA = laneAt (a), laneB = laneAt (b);
    const auto trackA = laneA.track >= 0 ? laneA.track : yToTrack (a.y);
    const auto trackB = laneB.track >= 0 ? laneB.track : yToTrack (b.y);
    const auto oneLane = laneA.track >= 0 && laneB.track == laneA.track && laneB.lane == laneA.lane ? laneAutomation (laneA.track, laneA.lane) : -1;
    const auto grid = gridArea();
    auto tickOf = [&] (int x) { return juce::jmax<std::int64_t> (0, snapLine (xToTick (juce::jlimit (grid.getX(), grid.getRight(), x)))); };
    return linkedRange (rangeedit::fromCorners (tickOf (a.x), tickOf (b.x), trackA, trackB, oneLane)); // (round 190zp-B: Live's links)
}

std::vector<juce::Rectangle<int>> PlaylistComponent::rangeRects (const TrackRange& r) const
{
    std::vector<juce::Rectangle<int>> out;
    if (r.empty())
        return out;
    const auto& song = engine.getSong();
    const auto grid = gridArea();
    const auto x0 = (int) std::floor (tickToX ((double) r.from)), x1 = (int) std::ceil (tickToX ((double) r.to));
    if (x1 <= grid.getX() || x0 >= grid.getRight())
        return out;
    for (const auto t : r.tracks)
    {
        if (t < 0 || t >= numTracks())
            continue;
        juce::Rectangle<int> row;
        if (r.laneAutomation >= 0)
        {
            if (t >= (int) song.playlistTracks.size())
                continue;
            const auto& lanes = song.playlistTracks[(std::size_t) t].lanes;
            for (int i = 0; i < (int) lanes.size(); ++i)
                if (lanes[(std::size_t) i].automation == r.laneAutomation)
                    row = laneRow (t, i);
            if (row.isEmpty()) // (lanes folded or off: the track's row)
                row = { 0, trackToY (t), getWidth(), heightOf (t) };
        }
        else
            row = { 0, trackToY (t), getWidth(), heightOf (t) + laneBlockHeight (t) };
        row = juce::Rectangle<int>::leftTopRightBottom (x0, row.getY(), x1, row.getBottom()).getIntersection (grid);
        if (! row.isEmpty())
            out.push_back (row);
    }
    return out;
}

int PlaylistComponent::rangeEdgeAt (juce::Point<int> p, int* index) const
{
    // round 190y0: within 3 px of a band's left or right edge, on its rows (round 190y2: of any range of the set; its
    // index in the set)
    const auto set = rangeedit::rangesOf (engine.getSong());
    for (int i = 0; i < (int) set.size(); ++i)
        for (const auto& r : rangeRects (set[(std::size_t) i]))
            if (p.y >= r.getY() && p.y < r.getBottom())
            {
                const auto edge = std::abs (p.x - r.getX()) <= 3 ? 1 : std::abs (p.x - r.getRight()) <= 3 ? 2 : 0;
                if (edge != 0)
                {
                    if (index != nullptr)
                        *index = i;
                    return edge;
                }
            }
    return 0;
}

bool PlaylistComponent::rangeHit (juce::Point<int> p) const
{
    for (const auto& range : rangeedit::rangesOf (engine.getSong()))
        for (const auto& r : rangeRects (range))
            if (r.contains (p))
                return true;
    return false;
}

std::int64_t PlaylistComponent::rangeEdgeTick (const juce::MouseEvent& e) const
{
    // (round 190y2: an edge follows the grid; Shift = no snap, REAPER's "Shift ... to ignore snap")
    const auto t = rangeNoSnap ? (std::int64_t) std::llround (xToTick (e.x)) : snapLine (xToTick (e.x));
    return juce::jmax<std::int64_t> (0, t);
}

double PlaylistComponent::rangeStretchRatio (std::int64_t edgeTick) const
{
    const auto set = rangeedit::rangesOf (engine.getSong());
    return rangeedit::stretchFactor (engine.getSong(), set, (std::size_t) juce::jmax (0, rangeGrabbed), rangeGrabRight, edgeTick,
                                     rangeNoSnap ? 1 : juce::jmax<std::int64_t> (1, gridTicks()));
}

void PlaylistComponent::paintTrackRange (juce::Graphics& g)
{
    // a translucent band per track in the accent (REAPER's razor areas), outlined; a move shows where it lands. Live's
    // look (the Clip-launch Arrangement): Live's time selection colour, #b0ddeb (live190cw shot 03a), over the rows,
    // no outline
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (gridArea());
    const auto live = liveArrangeLook();
    const auto colour = live ? juce::Colour (0xffb0ddeb) : theme::colour::accent;
    auto draw = [&g, live, colour] (const std::vector<juce::Rectangle<int>>& rects, float fill, float edge) {
        for (const auto& r : rects)
        {
            if (fill > 0.0f)
            {
                g.setColour (colour.withAlpha (live ? juce::jmin (1.0f, fill * 2.6f) : fill));
                g.fillRect (r);
            }
            if (! live || fill <= 0.0f)
            {
                g.setColour (colour.withAlpha (edge));
                g.drawRect (r, 1);
            }
        }
    };
    const auto set = rangeedit::rangesOf (engine.getSong());
    auto drawSet = [&] (const rangeedit::RangeSet& ranges, float fill, float edge, int skip = -1) {
        for (int i = 0; i < (int) ranges.size(); ++i)
            if (i != skip)
                draw (rangeRects (ranges[(std::size_t) i]), fill, edge);
    };
    if (drag == Drag::range && rangeStretching) // (round 190y2: where the stretched ranges reach, the old spans faint)
    {
        drawSet (set, 0.0f, 0.45f);
        drawSet (rangeDraftSet, 0.22f, 0.9f);
        // REAPER draws the stretched content; LYNX hatches the new spans (the clips change once the drag ends)
        g.setColour (colour.withAlpha (0.35f));
        for (const auto& range : rangeDraftSet)
            for (const auto& r : rangeRects (range))
            {
                const juce::Graphics::ScopedSaveState inside (g);
                g.reduceClipRegion (r);
                for (auto x = r.getX() - r.getHeight(); x < r.getRight(); x += 8)
                    g.drawLine ((float) x, (float) r.getBottom(), (float) (x + r.getHeight()), (float) r.getY(), 1.0f);
            }
    }
    else if (drag == Drag::range)
    {
        // a new range (Shift: added to the set) or an edge of range rangeGrabbed moving
        if (rangeAdding || rangeEdgeFixed >= 0)
            drawSet (set, 0.22f, 0.9f, rangeEdgeFixed >= 0 ? rangeGrabbed : -1);
        draw (rangeRects (rangeDraft), 0.22f, 0.9f);
    }
    else if (drag == Drag::rangeMove)
    {
        drawSet (set, 0.0f, 0.45f);
        drawSet (rangeDraftSet, 0.22f, 0.9f);
    }
    else
        drawSet (set, 0.22f, 0.9f);
}

void PlaylistComponent::setTrackRange (const TrackRange& r)
{
    if (engine.getSong().trackRange == r && engine.getSong().moreRanges.empty())
        return;
    engine.editSong ([r] (Song& s) {
        s.trackRange = r;
        s.moreRanges.clear(); // (round 190y2: one range is a set of one)
    }, false); // (a selection: no undo step of its own)
    repaint();
}

void PlaylistComponent::setRangeSet (const rangeedit::RangeSet& set)
{
    const auto n = rangeedit::normalised (set);
    if (rangeedit::rangesOf (engine.getSong()) == n)
        return;
    engine.editSong ([n] (Song& s) { rangeedit::setRanges (s, n); }, false);
    repaint();
}

void PlaylistComponent::setTrackRangeForSnapshot (const TrackRange& r)
{
    setTrackRange (r);
}

void PlaylistComponent::drawRangeForSnapshot (juce::Point<int> a, juce::Point<int> b)
{
    setTrackRange (rangeAt (a, b));
}

bool PlaylistComponent::rangeMouseDown (const juce::MouseEvent& e)
{
    if (rangeReplaying || ! rangeEditsOn() || e.x < headerWidth || ! gridArea().contains (e.getPosition()))
        return false;
    const auto left = e.mods.isLeftButtonDown() && ! e.mods.isRightButtonDown() && ! e.mods.isMiddleButtonDown();
    const auto clipLaunch = layoutstyle::current() == layoutstyle::Style::clipLaunch;
    rangePlainPress = false;
    // the Pattern layout's extra and the Simple layout: Ctrl+Alt+drag (in Live's Arrangement Ctrl+Alt+drag scrolls the
    // display, Live 12 manual 42.16: the Clip-launch layout leaves it alone)
    rangeCopying = false;
    rangeAdding = false;
    rangeStretching = false;
    rangeNoSnap = false;
    rangeGrabbed = -1;
    rangeDraftSet.clear();
    // (round 190y2: Shift+Ctrl+Alt+drag adds the range to the set, REAPER's Shift+Alt+right drag)
    if (left && ! clipLaunch && flmods::ctrl (e.mods) && e.mods.isAltDown())
    {
        drag = Drag::range;
        rangeAdding = e.mods.isShiftDown();
        rangeDownPos = e.getPosition();
        rangeDraft = {};
        repaint();
        return true;
    }
    const auto& song = engine.getSong();
    const auto set = rangeedit::rangesOf (song);
    rangeEdgeFixed = -1;
    // round 190y0 (issue #426): a drag of an edge moves that edge (REAPER's "Move razor selection edges: Left drag either
    // edge"); the tracks stay. Not in the Clip-launch Arrangement: Live's time selection has no edge handles (Shift+click
    // extends it there, and a press near its edge starts a new one). Round 190y2: Shift = no snap; Alt+drag stretches
    // the content of every range of the set (REAPER's "Stretch razor selection area: Alt left drag either edge",
    // Shift+Alt: no snap)
    if (left && ! clipLaunch && ! flmods::ctrl (e.mods) && ! set.empty())
    {
        int index = -1;
        if (const auto edge = rangeEdgeAt (e.getPosition(), &index); edge != 0 && index >= 0)
        {
            const auto& grabbed = set[(std::size_t) index];
            drag = Drag::range;
            rangeGrabbed = index;
            rangeGrabRight = edge == 2;
            rangeStretching = e.mods.isAltDown();
            rangeNoSnap = e.mods.isShiftDown();
            rangeEdgeFixed = edge == 1 ? grabbed.to : grabbed.from;
            rangeDownPos = e.getPosition();
            rangeDraft = grabbed;
            if (rangeStretching)
            {
                rangeDraftSet = set;
                ui::postHint ({ tr ("Stretch range: drag the edge; what the range holds plays faster or slower (Shift: no snap)"), {}, false, false }, 4000);
            }
            return true;
        }
    }
    if (! set.empty() && ! e.mods.isMiddleButtonDown() && rangeHit (e.getPosition()))
    {
        if (flmods::popup (e.mods))
        {
            makeRangeMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return true;
        }
        // a drag inside moves what it holds; Ctrl+drag lays a copy (round 190y0, issue #426: REAPER's "Drag/copy
        // contents of razor selection: Ctrl left drag", Live's Ctrl+drag of a time selection)
        const auto copyDrag = flmods::ctrl (e.mods) && ! e.mods.isAltDown() && ! e.mods.isShiftDown();
        if (left && (! e.mods.isAnyModifierKeyDown() || copyDrag))
        {
            drag = Drag::rangeMove;
            rangeCopying = copyDrag;
            rangeDownPos = e.getPosition();
            rangeDraft = song.trackRange;
            rangeDraftSet = set; // (round 190y2: every range of the set goes)
            return true;
        }
    }
    // round 190y0 (issue #426): the tool strip's Razor switch (REAPER's razor button, its override set B): a plain left
    // drag in the grid draws a range whatever the tool, over clips and lanes too; a click without a drag stays the
    // tool's click (rangeMouseUp replays the press)
    // (round 190y2: Shift+drag adds the range to the set, REAPER's Shift for "Add to existing razor selection area")
    const auto shiftOnly = e.mods.isShiftDown() && ! flmods::ctrl (e.mods) && ! e.mods.isAltDown();
    if (left && (! e.mods.isAnyModifierKeyDown() || shiftOnly) && e.getNumberOfClicks() == 1 && rangeedit::razorDrawing (rangeLayout()))
    {
        const auto track = laneAt (e.getPosition()).track >= 0 ? laneAt (e.getPosition()).track : yToTrack (e.y);
        if (track >= 0 && track < numTracks() && ! projection.isChild (track))
        {
            rangeAdding = shiftOnly;
            if (! rangeAdding)
                setTrackRange ({});
            drag = Drag::range;
            rangePlainPress = true;
            rangePress.reset();
            rangePress.emplace (e);
            rangeDownPos = e.getPosition();
            rangeDraft = {};
            repaint();
            return true;
        }
    }
    // rollup 0.1.31 step 7 (coordinator, Live-exact): in the Clip-launch Arrangement a plain drag of the Select tool on
    // empty space is Live's time selection, over the tracks it crosses (Live 12 manual 6.6 "Selecting Clips and Time":
    // "click and drag ... in the Arrangement's background"); a click without a drag does what it did (rangeMouseUp
    // replays the press: the Select tool's insert marker, the pencil's clip). Draw Mode keeps its drawing
    const auto pressTool = tools.getTool();
    if (clipLaunch && left && ! e.mods.isAnyModifierKeyDown() && e.getNumberOfClicks() == 1 && ! drawmode::isOn()
        && (pressTool == EditTool::lasso || pressTool == EditTool::pencil))
    {
        bool rightEdge = false;
        const auto track = yToTrack (e.y);
        if (track >= 0 && track < numTracks() && ! projection.isChild (track) && laneAt (e.getPosition()).track < 0
            && clipAt (e.x, e.y, rightEdge) < 0)
        {
            setTrackRange ({});
            setSelection ({}); // (as a press of the Select tool on empty space)
            drag = Drag::range;
            rangePlainPress = true;
            rangePress.reset();
            rangePress.emplace (e);
            rangeDownPos = e.getPosition();
            rangeDraft = {};
            repaint();
            return true;
        }
    }
    if (! song.trackRange.empty())
        setTrackRange ({}); // a press elsewhere clears it (and goes on as usual)
    return false;
}

void PlaylistComponent::rangeMouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::range && rangeEdgeFixed >= 0 && rangeStretching) // (round 190y2: Alt+drag of an edge stretches every range)
    {
        const auto ratio = rangeStretchRatio (rangeEdgeTick (e));
        rangeDraftSet.clear();
        for (const auto& r : rangeedit::rangesOf (engine.getSong()))
            rangeDraftSet.push_back (rangeedit::stretchedSpan (r, ratio, rangeGrabRight));
        ui::postHint ({ tr ("Stretch range  x{0}", { juce::String (ratio, 3) }), {}, false, false }, 1500);
        repaint();
        return;
    }
    if (drag == Drag::range && rangeEdgeFixed >= 0) // (round 190y0: an edge's drag)
    {
        const auto t = rangeEdgeTick (e);
        const auto set = rangeedit::rangesOf (engine.getSong());
        rangeDraft = rangeGrabbed >= 0 && rangeGrabbed < (int) set.size() ? set[(std::size_t) rangeGrabbed] : engine.getSong().trackRange;
        rangeDraft.from = std::min (rangeEdgeFixed, t);
        rangeDraft.to = std::max (rangeEdgeFixed, t);
        repaint();
        return;
    }
    if (drag == Drag::range)
    {
        rangeDraft = rangeAt (rangeDownPos, e.getPosition());
        repaint();
        return;
    }
    const auto set = rangeedit::rangesOf (engine.getSong());
    const auto dt = juce::jmax (-rangeedit::setFrom (set), snapLine (xToTick (e.x)) - snapLine (xToTick (rangeDownPos.x)));
    const auto dtr = juce::jmax (-rangeedit::setTop (set), yToTrack (e.y) - yToTrack (rangeDownPos.y));
    rangeDraftSet = set; // (round 190y2: every range of the set, by the same amount)
    for (auto& r : rangeDraftSet)
    {
        r.from += dt;
        r.to += dt;
        for (auto& t : r.tracks)
            t += dtr;
        if (dtr != 0)
            r.laneAutomation = -1;
    }
    rangeDraft = rangeDraftSet.empty() ? TrackRange {} : rangeDraftSet.front();
    repaint();
}

void PlaylistComponent::rangeMouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::range && rangePlainPress && e.getDistanceFromDragStart() < 3 && rangePress.has_value())
    {
        // (a click, no drag: the press and the release as they were, e.g. Live's insert marker of the Select tool on the
        // clicked lane, round 190mk, or the pencil's clip)
        rangePlainPress = false;
        rangeDraft = {};
        drag = Drag::none;
        const auto press = *rangePress;
        rangePress.reset();
        const juce::ScopedValueSetter<bool> replay (rangeReplaying, true);
        mouseDown (press);
        mouseUp (e);
        repaint();
        return;
    }
    rangePlainPress = false;
    rangePress.reset();
    if (drag == Drag::range && rangeEdgeFixed >= 0 && rangeStretching) // (round 190y2: the stretch, one undo step)
    {
        const auto ratio = rangeStretchRatio (rangeEdgeTick (e));
        const auto right = rangeGrabRight;
        rangeEdgeFixed = -1;
        rangeStretching = false;
        rangeDraft = {};
        rangeDraftSet.clear();
        if (std::abs (ratio - 1.0) > 1.0e-9)
            engine.editSong (undonames::Action::rangeStretch, [ratio, right] (Song& s) {
                rangeedit::setRanges (s, rangeedit::stretchRanges (s, rangeedit::rangesOf (s), ratio, right));
            });
        repaint();
        return;
    }
    if (drag == Drag::range && rangeEdgeFixed >= 0) // (round 190y0: an edge's drag; a selection, no undo step)
    {
        const auto t = rangeEdgeTick (e);
        auto set = rangeedit::rangesOf (engine.getSong());
        if (rangeGrabbed >= 0 && rangeGrabbed < (int) set.size())
        {
            auto& r = set[(std::size_t) rangeGrabbed];
            r.from = std::min (rangeEdgeFixed, t);
            r.to = std::max (rangeEdgeFixed, t);
            if (r.empty())
                set.erase (set.begin() + rangeGrabbed);
        }
        rangeEdgeFixed = -1;
        rangeDraft = {};
        setRangeSet (set);
        repaint();
        return;
    }
    if (drag == Drag::range)
    {
        const auto r = rangeAt (rangeDownPos, e.getPosition());
        if (std::exchange (rangeAdding, false)) // (round 190y2: Shift adds it to the set)
            setRangeSet (rangeedit::addRange (rangeedit::rangesOf (engine.getSong()), r));
        else
            setTrackRange (r);
        if (const auto count = (int) rangeedit::rangesOf (engine.getSong()).size(); count > 1)
            ui::postHint ({ tr ("{0} ranges: a drag inside one moves them all, Ctrl+drag copies them, Alt+drag of an edge stretches them; Delete, Cut, Copy, Paste, Duplicate and Split act on all",
                                { juce::String (count) }),
                            {}, false, false },
                          5000);
        else if (! r.empty())
            ui::postHint ({ r.laneAutomation >= 0 ? tr ("Range on one automation lane: Delete, Ctrl+X / C / V, Ctrl+B duplicates; right-click for more; Esc clears it")
                                                  : tr ("Range on {0} track(s): Delete, Ctrl+X / C / V, Ctrl+B duplicates, Ctrl+E splits; right-click for more; Esc clears it",
                                                        { juce::String ((int) r.tracks.size()) }),
                            {}, false, false },
                          5000);
        rangeDraft = {};
        repaint();
        return;
    }
    const auto set = rangeedit::rangesOf (engine.getSong());
    const auto dt = juce::jmax (-rangeedit::setFrom (set), snapLine (xToTick (e.x)) - snapLine (xToTick (rangeDownPos.x)));
    const auto dtr = juce::jmax (-rangeedit::setTop (set), yToTrack (e.y) - yToTrack (rangeDownPos.y));
    rangeDraft = {};
    rangeDraftSet.clear();
    const auto copying = std::exchange (rangeCopying, false);
    if (dt != 0 || dtr != 0)
    {
        // (round 190y0: Ctrl+drag, one step "Copy range"; round 190y2: every range of the set)
        if (copying)
            engine.editSong (undonames::Action::rangeCopy, [dt, dtr] (Song& s) { rangeedit::setRanges (s, rangeedit::copyRangesTo (s, rangeedit::rangesOf (s), dt, dtr)); });
        else
            engine.editSong (undonames::Action::rangeMove, [dt, dtr] (Song& s) { rangeedit::setRanges (s, rangeedit::moveRanges (s, rangeedit::rangesOf (s), dt, dtr)); });
    }
    repaint();
}

bool PlaylistComponent::rangeKeyPressed (const juce::KeyPress& key)
{
    if (! rangeEditsOn())
        return false;
    const auto mods = key.getModifiers();
    const auto cmd = mods.isCommandDown() && ! mods.isShiftDown() && ! mods.isAltDown();
    const auto code = key.getKeyCode();
    const auto letter = keys::letterOfKeyCode (code);
    if (rangeedit::rangesOf (engine.getSong()).empty())
    {
        // a range copied last: Ctrl+V lays it at the song position (Live's insert marker in the Clip-launch layout)
        if (cmd && letter == 'V' && rangeClipboardNewest() && ! rangeClipboard().empty())
        {
            rangeCommand (RangeCommand::paste);
            return true;
        }
        return false;
    }
    auto run = [this] (RangeCommand c) {
        rangeCommand (c);
        return true;
    };
    if (code == juce::KeyPress::deleteKey && ! mods.isAnyModifierKeyDown())
        return run (RangeCommand::clear);
    if (code == juce::KeyPress::escapeKey && ! mods.isAnyModifierKeyDown())
        return run (RangeCommand::deselect);
    if (! cmd)
        return false;
    switch (letter)
    {
        case 'C': return run (RangeCommand::copy);
        case 'X': return run (RangeCommand::cut);
        case 'V': return run (RangeCommand::paste);
        case 'B':
        case 'D': return run (RangeCommand::duplicate);
        case 'E': return run (RangeCommand::split);
        default: break;
    }
    return false;
}

void PlaylistComponent::rangeCommand (RangeCommand which)
{
    // (round 190y2, issue #426: every command acts on every range of the set, REAPER's "moved/copied together")
    const auto set = rangeedit::rangesOf (engine.getSong());
    const auto has = ! set.empty();
    switch (which)
    {
        case RangeCommand::copy:
        case RangeCommand::cut:
            if (! has)
                return;
            rangeClipboard() = rangeedit::copyRanges (engine.getSong(), set);
            rangeClipboardNewest() = true;
            rangeClipboardTop() = rangeedit::setTop (set);
            if (which == RangeCommand::cut)
                engine.editSong (undonames::Action::rangeCut, [] (Song& s) { rangeedit::clearRanges (s, rangeedit::rangesOf (s)); });
            break;
        case RangeCommand::clear:
            if (has)
                engine.editSong (undonames::Action::rangeDelete, [] (Song& s) { rangeedit::clearRanges (s, rangeedit::rangesOf (s)); });
            break;
        case RangeCommand::paste:
        {
            const auto clip = rangeClipboard();
            if (clip.empty())
                return;
            std::int64_t at = 0;
            int top = 0;
            if (has)
            {
                at = rangeedit::setFrom (set);
                top = rangeedit::setTop (set);
            }
            else if (layoutstyle::current() == layoutstyle::Style::clipLaunch && insertMarkTrack >= 0 && insertMarkTick >= 0)
            {
                at = insertMarkTick;
                top = insertMarkTrack;
            }
            else
            {
                at = juce::jmax<std::int64_t> (0, snapLine ((double) songPositionTick()));
                top = rangeClipboardTop();
            }
            int skipped = 0;
            engine.editSong (undonames::Action::rangePaste, [&] (Song& s) { rangeedit::setRanges (s, rangeedit::pasteRanges (s, at, top, clip, &skipped)); });
            if (skipped > 0)
                ui::postHint ({ tr ("{0} automation lane(s) stay out: a lane belongs to its own track", { juce::String (skipped) }), {}, false, false }, 4000);
            break;
        }
        case RangeCommand::duplicate:
            if (has)
                engine.editSong (undonames::Action::rangeDuplicate, [] (Song& s) { rangeedit::setRanges (s, rangeedit::duplicateRanges (s, rangeedit::rangesOf (s))); });
            break;
        case RangeCommand::split:
            if (has)
            {
                const fadedefaults::SplitScope cutFades (engine.getSong().bpm); // round 190tr (#349)
                engine.editSong (undonames::Action::rangeSplit, [] (Song& s) { rangeedit::splitAtRanges (s, rangeedit::rangesOf (s)); });
            }
            break;
        case RangeCommand::render:
            if (set.size() == 1) // (one range: one render; several are not rendered at once)
                consolidatePlaylistRange (engine, rangeedit::renderClips (engine.getSong(), set.front()), set.front().top(), set.front().from, set.front().to);
            break;
        case RangeCommand::deselect:
            setTrackRange ({});
            break;
    }
    repaint();
}

juce::PopupMenu PlaylistComponent::makeRangeMenu()
{
    const auto& r = engine.getSong().trackRange;
    const auto set = rangeedit::rangesOf (engine.getSong());
    const auto has = ! r.empty();
    const auto several = set.size() > 1; // (round 190y2: a set of ranges)
    const auto lane = r.laneAutomation >= 0 && ! several;
    juce::PopupMenu menu;
    menu.addSectionHeader (several ? tr ("{0} ranges", { juce::String ((int) set.size()) })
                           : lane  ? tr ("Range on one automation lane")
                                   : tr ("Range on {0} track(s)", { juce::String ((int) r.tracks.size()) }));
    auto add = [&] (const juce::String& text, int keyChar, bool enabled, RangeCommand c) {
        juce::PopupMenu::Item item (text);
        if (keyChar != 0)
            item.shortcutKeyDescription = keyChar == juce::KeyPress::deleteKey ? juce::KeyPress (juce::KeyPress::deleteKey).getTextDescription()
                                                                               : juce::KeyPress (keyChar, juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0).getTextDescription();
        item.isEnabled = enabled;
        item.action = [this, c] { rangeCommand (c); };
        menu.addItem (std::move (item));
    };
    add (tr ("Cut range"), 'X', has, RangeCommand::cut);
    add (tr ("Copy range"), 'C', has, RangeCommand::copy);
    add (tr ("Paste range here"), 'V', ! rangeClipboard().empty(), RangeCommand::paste);
    add (tr ("Delete what the range holds"), juce::KeyPress::deleteKey, has, RangeCommand::clear);
    add (tr ("Duplicate range"), 'B', has, RangeCommand::duplicate);
    add (tr ("Split clips at the range's edges"), 'E', has && ! lane, RangeCommand::split);
    menu.addSeparator();
    add (tr ("Render range to an audio clip..."), 0, has && ! lane && ! several, RangeCommand::render);
    menu.addSeparator();
    add (tr ("Clear the range selection"), 0, has, RangeCommand::deselect);
    return menu;
}
