// Round 190zp sub-round B (audit C-liveArrangement:4.5:611380; coordinator decision 190zg a-1 option A): Live 12's Link
// Tracks in the Clip-launch layout's Arrangement (core/LinkTracks.h). The header menu's "Link Tracks" / "Unlink Track(s)"
// (Live 12 capture 190zg raw/lv04-link-menu-crop.png: after the take lane items, enabled as Live does), the link mark at the
// top right of a linked header's name box (lv05b-marks.png, lv05-linkmark-x6.png: a 1 px frame with a stub at each side,
// in the name's ink), the shared time selection (lv06-linksel-crop.png) and the linked clip edits (Live's manual: clips
// with the same start and end). Only in Live's look (liveArrangeLook); the Pattern and Simple layouts ignore links.
// Included at the end of PlaylistComponent.cpp.

void PlaylistComponent::addLinkTrackItems (juce::PopupMenu& menu, int track)
{
    if (! liveHeaders())
        return;
    const auto& song = engine.getSong();
    const auto tracks = tracksForMenu (track);
    menu.addSeparator();
    menu.addItem (tr ("Link Tracks"), linktracks::canLink (tracks), false, [this, tracks] {
        engine.editSong ([tracks] (Song& s) { linktracks::link (s, tracks); });
        repaint();
    });
    menu.addItem (tr ("Unlink Track(s)"), linktracks::canUnlink (song, tracks), false, [this, tracks] {
        engine.editSong ([tracks] (Song& s) { linktracks::unlink (s, tracks); });
        repaint();
    });
}

juce::Rectangle<float> PlaylistComponent::liveLinkMarkBox (int track, juce::Rectangle<float> nameArea, int y, int trackHeight) const
{
    if (! liveHeaders() || trackHeight < 10 || nameArea.getWidth() < 40.0f || ! linktracks::isLinked (engine.getSong(), track))
        return {};
    // (lv05-linkmark-x6.png: 11 x 5 px, its right end 3 px inside the name box, centred on the name's line)
    const auto stripHeight = (float) juce::jmin (trackHeight - 2, liveStripHeight);
    return { nameArea.getRight() - 14.0f, (float) y + stripHeight * 0.5f - 2.5f, 11.0f, 5.0f };
}

void PlaylistComponent::paintLiveLinkMark (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour ink)
{
    g.setColour (ink);
    const auto midY = std::round (box.getCentreY()) - 0.5f;
    g.drawRect (juce::Rectangle<float> (box.getX() + 2.0f, box.getY(), 7.0f, 5.0f), 1.0f);
    g.fillRect (juce::Rectangle<float> (box.getX(), midY, 2.0f, 1.0f));
    g.fillRect (juce::Rectangle<float> (box.getRight() - 2.0f, midY, 2.0f, 1.0f));
}

TrackRange PlaylistComponent::linkedRange (TrackRange r) const
{
    if (liveArrangeLook() && r.laneAutomation < 0 && linktracks::anyLinked (engine.getSong()))
        r.tracks = linktracks::withLinkedTracks (engine.getSong(), r.tracks);
    return r;
}

std::vector<int> PlaylistComponent::linkedClipSelection (std::vector<int> indices) const
{
    if (! liveArrangeLook())
        return indices;
    return linktracks::linkedSelection (engine.getSong(), std::move (indices));
}

std::vector<int> PlaylistComponent::linkedGrab (int clip) const
{
    if (! liveArrangeLook())
        return { clip };
    return linktracks::withTwins (engine.getSong(), clip);
}
