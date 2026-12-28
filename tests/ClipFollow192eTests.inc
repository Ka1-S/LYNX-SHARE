// Round 192e (issue #493, PR #585): an Undo of Split at silence while a middle piece sounds. The voice goes on as the whole
// clip's (core/ClipFollow.h, Match::carried) and takes the clip's end and fades (Instrument::reshapeClipKey); here with
// another snapshot published before the renderer's next block, so the renderer takes two steps at once. The engine's own
// row of this (TempoStretch190unTest.cpp) is red only when both publishes fall between the same two blocks; this one
// publishes both itself, every time.

namespace clipfollow192e
{
using namespace lynx;
using namespace clipfollow192d;
} // namespace clipfollow192e

TEST (clipfollow192e_undo_of_split_at_silence_with_two_steps_in_one_block_keeps_the_clips_fade_out)
{
    using namespace clipfollow192e;
    for (const auto steps : { 1, 2 })
    {
        Rig rig (0);
        auto whole = rig.song;
        auto& clip = whole.playlist.edit()[0]; // (6 beats: 3 s, a fade-out over its last beat)
        clip.length = 6 * ppq;
        clip.fadeOut = ppq;
        // Split at silence: [0, 1), [2, 4.6), [4.6, 6) beats; the first piece keeps its place in the list, the others are appended
        auto split = whole;
        {
            auto b = whole.playlist[0], c = whole.playlist[0];
            b.start = b.offset = 2 * ppq;
            b.length = (std::int64_t) (2.6 * ppq);
            b.fadeOut = 0;
            b.uid = 3001;
            c.start = c.offset = (std::int64_t) (4.6 * ppq);
            c.length = (std::int64_t) (1.4 * ppq);
            c.uid = 3002;
            split.playlist.edit()[0].length = ppq;
            split.playlist.edit()[0].fadeOut = 0;
            split.playlist.edit().push_back (b);
            split.playlist.edit().push_back (c);
        }
        auto coloured = whole;
        coloured.channels.edit()[1].colour ^= 0x00010101u;

        Publisher publisher (rig.factories);
        const auto* current = publisher.publish (whole);
        RackRenderer renderer;
        renderer.prepare (rate, 2048);
        std::vector<float> l (block), r (block), out;
        int k = 0;
        const auto play = [&] (int blocks) {
            for (int i = 0; i < blocks; ++i, ++k)
            {
                renderer.process (current, true, k * block * rig.tps, block, l.data(), r.data());
                out.insert (out.end(), l.begin(), l.end());
            }
        };
        play (100);                               // (to beat 2.3: in the middle piece's time)
        current = publisher.publish (split);      // Split at silence
        play (60);                                // (to beat 3.7)
        current = publisher.publish (whole);      // Undo
        if (steps == 2)
            current = publisher.publish (coloured); // and another edit, before the renderer's next block
        play (150);                               // (past the clip's end at 3 s)
        const auto at = [] (double seconds) { return (std::size_t) (seconds * rate); };
        auto level = 0.0f, early = 0.0f, late = 0.0f;
        for (auto i = at (1.0); i < at (1.1); ++i)
            level = std::max (level, std::abs (out[i]));
        // (after the middle piece's end at 2.3 s and before the fade from 2.5 s: a voice that ended with its piece is silent
        // here; inside the fade it is neither as loud as before nor silent, 192d)
        for (auto i = at (2.35); i < at (2.45); ++i)
            early = std::max (early, std::abs (out[i]));
        for (auto i = at (2.8); i < at (2.9); ++i) // (0.2 to 0.1 s before its end: inside the fade)
            late = std::max (late, std::abs (out[i]));
        const auto right = early > 0.9f * level && late > 0.1f * level && late < 0.6f * level;
        if (! right)
            std::printf ("  %d step(s) in one block: %.2fx between the piece's end and the fade, %.2fx inside the fade\n", steps,
                         early / std::max (1.0e-6f, level), late / std::max (1.0e-6f, level));
        CHECK (level > 0.05f);
        CHECK (right);
    }
}
