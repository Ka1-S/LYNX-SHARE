// Round 190zp sub-round B (audit C-clipGrid:12.0:be0689): the Arrangement's overview for Live's Session "Overview" strip
// (ui/SessionOverviewStrip.h, shown by PlaylistArea above the clip grid): the Playlist's own miniature (paintOverview) plus
// Live's section lines (the markers, and the Sections lane's starts), the Arrangement's range and its scroll. Included at
// the end of PlaylistComponent.cpp.

void PlaylistComponent::paintSessionOverview (juce::Graphics& g, juce::Rectangle<float> area, double total)
{
    paintOverview (g, area, total);
    const auto& song = engine.getSong();
    const auto scale = area.getWidth() / juce::jmax (1.0, total);
    g.setColour (theme::colour::textSecondary.withAlpha (theme::alpha::half));
    const auto line = [&] (std::int64_t tick) {
        if (tick > 0 && (double) tick < total)
            g.fillRect ((float) (area.getX() + (double) tick * scale), area.getY(), 1.0f, area.getHeight());
    };
    for (const auto& m : song.markers())
        line (m.tick);
    for (const auto& s : song.sections())
        line (s.start);
}

std::array<double, 3> PlaylistComponent::sessionOverviewRange() const
{
    const auto& song = engine.getSong();
    const auto width = (double) juce::jmax (1, gridArea().getWidth());
    const auto length = width / pixelsPerTick;
    const auto total = juce::jmax ((double) song.songLength() + 16.0 * (double) song.barTicks(), length);
    return { total, scrollTicks, length };
}

std::uint64_t PlaylistComponent::sessionOverviewStamp() const
{
    return engine.getSongStamp() * 31u + (std::uint64_t) (std::uint32_t) engine.getSong().currentArrangement;
}

void PlaylistComponent::sessionOverviewScroll (double start, double length)
{
    if (overview.onChange)
        overview.onChange (start, length);
}

void PlaylistComponent::sessionOverviewShowAll()
{
    zoomAll();
}
