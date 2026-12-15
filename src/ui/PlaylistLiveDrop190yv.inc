// Round 190yv (audit C-liveArrangement 83dd16; capture 190yv V2, raw/v04.png): Live's Arrangement names its empty area
// below the last track, as its Session does right of the last track (ClipGridComponent, round 190rs): "Drop Files and
// Devices Here", #b5b5b5, centred in that area over the timeline. A drop there already makes a new track (DROP-FACTS C,
// itemDropped). Included at the end of PlaylistComponent.cpp; cached text, drawn only where the repaint reaches.

juce::Rectangle<int> PlaylistComponent::liveDropTextAreaForCheck() const
{
    if (! liveArrangeLook())
        return {};
    const auto grid = gridArea();
    const auto rows = paintedRows();
    const auto top = trackToY (rows - 1) + heightOf (rows - 1);
    const auto area = grid.withTop (juce::jmax (grid.getY(), top));
    return area.getHeight() >= 24 && area.getWidth() > 160 ? area : juce::Rectangle<int>();
}

void PlaylistComponent::paintLiveDropText (juce::Graphics& g, juce::Rectangle<int> grid)
{
    const auto rows = paintedRows();
    if (rows <= 0)
        return;
    const auto top = trackToY (rows - 1) + heightOf (rows - 1);
    if (top < -100000) // (a pinned last track outside this paint pass, round 190so)
        return;
    const auto area = grid.withTop (juce::jmax (grid.getY(), top));
    if (area.getHeight() < 24 || area.getWidth() <= 160 || (ui::paintCache() && ! g.clipRegionIntersects (area)))
        return;
    g.setColour (theme::livelook::text);
    g.setFont (theme::scaledFont (theme::type::small, false, 1.12f)); // (the Session's own drop text font)
    textcache::drawText (g, tr ("Drop Files and Devices Here"), area, juce::Justification::centred, true);
}

bool PlaylistComponent::optimizeArrangementWidth()
{
    settleViewGlide();
    const auto before = currentView();
    auto target = before;
    const auto length = (double) engine.getSong().songLength();
    if (length >= 1.0)
    {
        target.pixelsPerUnit = juce::jlimit (4.0 / (4 * ppq), maxPixelsPerTick, gridArea().getWidth() / length);
        target.scroll = 0.0;
    }
    const auto zoomedTo = clampedView (target);
    const auto shown = viewStack.toggle (before, zoomedTo);
    showView (shown);
    return viewstack::same (shown, zoomedTo);
}

// Round 190yv (audit K-a11yKeyboard 4d044a; ui/MenuKey.h): Shift+F10 / the Menu key on the Playlist open the first selected
// clip's menu at that clip (the same menu as a right-click on it); nothing selected: no menu (a synthetic right-click would
// erase a clip, so the Playlist refuses those)
// round 190zg-b (K-a11yKeyboard 8571de): the first selected clip's menu for the command palette, as the keys open it
juce::PopupMenu PlaylistComponent::contextMenuForPalette (juce::String& title)
{
    title = {};
    if (selection.empty() || selection.front() < 0 || selection.front() >= (int) engine.getSong().playlist.size())
        return {};
    const auto index = selection.front();
    const auto& c = engine.getSong().playlist[(std::size_t) index];
    auto menu = withRegionLoopItems (buildClipMenu (index, (int) tickToX ((double) c.start + (double) c.length / 2.0)), index);
    applyClipMenuEdits (menu, index);
    title = tr ("Clip");
    return menu;
}

bool PlaylistComponent::openContextMenuFromKeyboard()
{
    if (selection.empty())
        return false;
    return ! openClipMenuForDemo (selection.front()).isEmpty();
}
