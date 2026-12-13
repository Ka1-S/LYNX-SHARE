// Round 190yb (Discord): "a piano-roll key of the typing keyboard sometimes stays stuck, it takes several clicks to let
// it go". A key played while the song plays goes to the part rendered ahead (round 190gq) when its channel is there; the
// channel then joins the live part. Its note-off, wherever the partition is by then, must stop the note.

TEST (typing190yb_live_note_off_after_the_channel_moves_to_the_live_part)
{
    using namespace lynx;
    for (const int gap : { 8, 16, 24, 40, 80, 160 }) // device blocks (64 samples: 1.45 ms) between the key's down and up
    {
        auto song = ra190gq::makeSong (8);
        for (auto& c : song.channels)
            c.volume = 0.0f;
        song.channels[4].volume = 0.6f; // (straight to the Master: no reverb tail)
        for (auto& p : song.patterns)
            p.notes.clear();
        ra190gq::AheadRig rig (song, 0, { 3 });
        ra190gq::Callback cb (song, 64, 0.0);
        std::vector<float> l, r;
        const auto push = [&rig] (bool on) {
            NoteEvent e;
            e.type = on ? NoteEvent::Type::on : NoteEvent::Type::off;
            e.channel = 4; // rendered ahead
            e.key = 60;
            e.velocity = 0.9f;
            rig.live.push (e);
        };
        cb.beforeBlock = [&] (int k) {
            if (k == 100)
                push (true);
            if (k == 100 + gap)
                push (false);
        };
        double heard = 0.0, tail = 0.0;
        cb.run (1400, l, r, [&] (double start, int n, double tps, float* a, float* b, int k) {
            rig.block (cb, start, n, tps, a, b);
            if (k > 100 && k < 1000)
                heard += ra190gq::energy (a, n);
            if (k >= 1200) // ~1.2 s after the key's up
                tail += ra190gq::energy (a, n) + ra190gq::energy (b, n);
        });
        CHECK (heard > 0.0);
        CHECK (tail < 1.0e-12);
        if (heard <= 0.0)
            std::printf ("  key held %d blocks: not heard\n", gap);
        if (tail >= 1.0e-12)
            std::printf ("  key held %d blocks: still sounding (%g)\n", gap, tail);
    }
}

TEST (typing190yb_full_live_queue_keeps_the_note_offs)
{
    // the cause found: a full queue to the audio thread dropped the key's note-off (its note-on had gone in)
    using namespace lynx;
    LiveEventQueue queue;
    LiveBacklog backlog;
    auto note = [] (bool on, int key) {
        NoteEvent e;
        e.type = on ? NoteEvent::Type::on : NoteEvent::Type::off;
        e.channel = 0;
        e.key = key;
        return e;
    };
    for (int k = 0; k < 255; ++k) // the audio thread stalls: the queue fills up (255 = its room)
        backlog.push (queue, note (true, k % 128));
    CHECK (backlog.size() == 0);
    backlog.push (queue, note (false, 60)); // the key's up
    backlog.push (queue, note (true, 61));  // a later key: waits behind the note-off (order)
    backlog.push (queue, note (false, 61));
    CHECK (backlog.size() == 3);
    NoteEvent out;
    for (int k = 0; k < 255; ++k) // the audio thread drains
        CHECK (queue.pop (out));
    CHECK (! queue.pop (out));
    backlog.flush (queue); // (the engine's timer)
    CHECK (backlog.size() == 0);
    std::vector<std::pair<bool, int>> got;
    while (queue.pop (out))
        got.push_back ({ out.type == NoteEvent::Type::on, out.key });
    CHECK ((got == std::vector<std::pair<bool, int>> { { false, 60 }, { true, 61 }, { false, 61 } }));
    // a note-on that finds the queue full with nothing waiting is dropped, as before (its note-off then stops nothing)
    for (int k = 0; k < 255; ++k)
        backlog.push (queue, note (true, 1));
    backlog.push (queue, note (true, 2));
    CHECK (backlog.size() == 0);
}
