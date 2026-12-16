// Round 190zg sub-round A (audit C-clipGrid 572c2e / K-layoutClipLaunch 3124e0: "grid 8 tracks vs arrangement 16"): in
// Live's look a set whose tracks have a mode (Live's new set, an opened .als, a typed FL 2026 song) shows its own tracks in
// the Arrangement, the same tracks as the Session grid's columns (ClipGridComponent::columnMap, round 190ye: up to the last
// track with a mode, a name or a clip), with Live's "Drop Files and Devices Here" in the empty area under them (round
// 190yv; Live 12 capture uxcons2035_190yv raw/v04.png: a new set's Arrangement shows its four tracks and that area). FL's
// free rows under the last clip stay for songs without typed tracks and in the Pattern and Simple layouts. Included at the
// end of PlaylistComponent.cpp; numTracks() asks it first.

int PlaylistComponent::liveTrackRows() const
{
    if (! liveArrangeLook())
        return -1;
    const auto& song = engine.getSong();
    if (std::none_of (song.playlistTracks.begin(), song.playlistTracks.end(), [] (const PlaylistTrack& t) { return t.mode != PlaylistTrackMode::unassigned; }))
        return -1;
    int last = 0;
    for (int t = 0; t < (int) song.playlistTracks.size(); ++t)
        if (const auto& row = song.playlistTracks[(std::size_t) t]; row.mode != PlaylistTrackMode::unassigned || ! row.name.empty())
            last = t + 1;
    for (const auto& c : song.playlist)
        last = juce::jmax (last, c.track + 1);
    if (song.clipGrid)
        for (const auto& c : song.clipGrid->clips)
            last = juce::jmax (last, c.track + 1);
    return juce::jlimit (1, 500, last);
}
