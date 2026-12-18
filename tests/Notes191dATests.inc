// Round 191d sub-round A (NOTES-SWEEP C35): the Plugin performance monitor's per-track sums (core/PluginMonitor.h trackSums)

TEST (notes191d_monitor_track_sums)
{
    using namespace lynx;
    using namespace lynx::perfmon;
    auto song = Song::makeDefault();
    CHECK (song.channels.size() >= 3);
    song.channels[0].mixerTrack = 2;
    song.channels[1].mixerTrack = 0;
    song.channels[2].mixerTrack = 2;
    auto row = [] (int channel, int track, int slot, double current) {
        Row r;
        r.source.channel = channel;
        r.source.track = track;
        r.source.slot = slot;
        r.current = current;
        return r;
    };
    // two instruments routed to Insert 2 plus one of its slots; one routed to the Master plus a Master slot; an idle slot
    const std::vector<Row> rows { row (0, -1, -1, 3.0), row (2, -1, -1, 1.5), row (-1, 2, 4, 2.0), row (1, -1, -1, 0.5), row (-1, 0, 0, 1.0),
                                  row (-1, 5, 0, 0.0) };
    const auto sums = trackSums (rows, song);
    CHECK (sums.size() == 2);
    CHECK (sums.size() == 2 && sums[0].track == 2 && std::abs (sums[0].current - 6.5) < 1e-9 && sums[0].sources == 3);
    CHECK (sums.size() == 2 && sums[1].track == 0 && std::abs (sums[1].current - 1.5) < 1e-9 && sums[1].sources == 2);
    // a channel index past the song's channels counts nowhere
    CHECK (trackSums ({ row (9999, -1, -1, 5.0) }, song).empty());
}
