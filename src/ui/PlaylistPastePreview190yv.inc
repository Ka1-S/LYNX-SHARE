// Round 190yv (190vp owner question B-Q2, FLM 5.0's paste preview; core/PastePreview.h): the Simple layout's Ctrl+V
// shows a ghost of the copied clips under the mouse first. Included at the end of PlaylistComponent.cpp.

const std::vector<Clip>& PlaylistComponent::pastePreviewSource() const
{
    if (pasteIncoming)
        return pasteIncoming->fragment.playlist.vec();
    return clipboard;
}

bool PlaylistComponent::startPastePreview()
{
    if (! pastepreview::enabled || ! simpleHeaders || liveStyle)
        return false;
    pasteIncoming = windowclip::incoming (crossclipboard::Kind::clips);
    const auto& source = pastePreviewSource();
    if (source.empty())
    {
        pasteIncoming.reset();
        return false;
    }
    pasteFirst = source.front().start;
    for (const auto& c : source)
        pasteFirst = juce::jmin (pasteFirst, c.start);
    // the ghost starts under the mouse when it is over the timeline, else at the playhead (where Simple pastes at once)
    const auto mouse = getMouseXYRelative();
    pasteAt = gridArea().contains (mouse) ? snap (xToTick (mouse.x), true) : snap ((double) songPositionTick(), true);
    pasteAt = juce::jmax<std::int64_t> (0, pasteAt);
    pastePreviewOn = true;
    grabKeyboardFocus();
    ui::postHint ({ tr ("Click where the copied clips go. Enter pastes them here, Esc cancels.") }, 4000);
    repaint (gridArea());
    return true;
}

void PlaylistComponent::endPastePreview (bool drop)
{
    if (! pastePreviewOn)
        return;
    pastePreviewOn = false;
    pasteIncoming.reset();
    repaint (gridArea());
    if (drop)
        pasteClips (pasteAt); // (one "paste" step; the clips keep their tracks and spacing)
}

bool PlaylistComponent::pastePreviewMouseDown (const juce::MouseEvent& e)
{
    if (! pastePreviewOn)
        return false;
    if (e.mods.isLeftButtonDown() && gridArea().contains (e.getPosition()))
    {
        pasteAt = juce::jmax<std::int64_t> (0, snap (xToTick (e.x), ! e.mods.isAltDown()));
        endPastePreview (true);
    }
    else
        endPastePreview (false); // (a right-click, or a press on the ruler or the headers: no paste)
    return true;
}

void PlaylistComponent::pastePreviewMouseMove (juce::Point<int> p, bool snapped)
{
    if (! pastePreviewOn || ! gridArea().contains (p))
        return;
    const auto at = juce::jmax<std::int64_t> (0, snap (xToTick (p.x), snapped));
    if (at == pasteAt)
        return;
    repaint (pastePreviewBounds().expanded (2));
    pasteAt = at;
    repaint (pastePreviewBounds().expanded (2));
}

bool PlaylistComponent::pastePreviewKey (const juce::KeyPress& key)
{
    if (! pastePreviewOn)
        return false;
    if (key == juce::KeyPress::escapeKey)
    {
        endPastePreview (false);
        return true;
    }
    if (key == juce::KeyPress::returnKey)
    {
        endPastePreview (true);
        return true;
    }
    return false; // (other keys keep working: Space plays, the view moves)
}

// the ghost's clips on screen (empty when a track is folded away)
juce::Rectangle<int> PlaylistComponent::pastePreviewBounds() const
{
    juce::Rectangle<int> all;
    if (! pastePreviewOn)
        return all;
    for (const auto& c : pastePreviewSource())
    {
        const auto start = pastepreview::landing (c.start, pasteFirst, pasteAt);
        const auto x0 = (int) std::floor (tickToX ((double) start)), x1 = (int) std::ceil (tickToX ((double) (start + c.length)));
        const auto h = heightOf (c.track);
        if (h <= 0)
            continue;
        const juce::Rectangle<int> r (x0, trackToY (c.track), juce::jmax (2, x1 - x0), h);
        all = all.isEmpty() ? r : all.getUnion (r);
    }
    return all.getIntersection (gridArea());
}

void PlaylistComponent::paintPastePreview (juce::Graphics& g)
{
    if (! pastePreviewOn)
        return;
    // BandLab's drop ghost of the Simple layout (paintDropGhost, capture190ji §1e): a region inset in the row, white at ~18 %
    // with a 1.5 px grey dashed outline
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (gridArea());
    const float dashes[] { 4.0f, 3.0f };
    for (const auto& c : pastePreviewSource())
    {
        const auto h = heightOf (c.track);
        if (c.track >= numTracks() || h <= 0)
            continue;
        const auto start = pastepreview::landing (c.start, pasteFirst, pasteAt);
        const auto x0 = (float) tickToX ((double) start), x1 = (float) tickToX ((double) (start + c.length));
        const auto r = juce::Rectangle<float> (std::round (x0) + 0.5f, (float) trackToY (c.track) + 3.5f, juce::jmax (8.0f, std::round (x1) - std::round (x0) - 1.0f),
                                               (float) h - 7.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillRoundedRectangle (r, 3.0f);
        juce::Path outline, dashed;
        outline.addRoundedRectangle (r, 3.0f);
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (juce::Colour (0xff7c7c7c));
        g.fillPath (dashed);
    }
}
