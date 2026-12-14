// Round 190zb (0.1.35 formats part 3, sub-round c): Edison undo modes, plugin fast scan, export options, gapless MP3
// extra, Decent Sampler / EXS24 readers, binary .agr, missing-file candidates. The pure parts.
#include "core/AudioEdit.h"
#include "core/AudioEditTools.h"
#include "core/UndoKeys.h"

TEST (formats190zbc_edison_large_sample_undo_threshold)
{
    using namespace lynx::audioedit;
    // FL Edison 0x87b640: over 16 MiB of sample data the undo copy is skipped when the option is off
    Document small, big;
    small.audio = silence (2, 44100.0, 1000);
    CHECK (! tooLargeForUndo (small));
    big.audio = silence (2, 44100.0, (std::int64_t) (largeUndoBytes / 8) + 1); // stereo float: 8 bytes a frame
    CHECK (tooLargeForUndo (big));
    Document edge;
    edge.audio = silence (2, 44100.0, (std::int64_t) (largeUndoBytes / 8));
    CHECK (! tooLargeForUndo (edge)); // (exactly 16 MiB: not over)
    CHECK (! tooLargeForUndo (Document {}));
}

TEST (formats190zbc_edison_undo_mix_envelope_mixes_a_history_state)
{
    using namespace lynx::audioedit;
    History h;
    Document d;
    d.audio = silence (1, 100.0, 4);
    h.reset (d, "Open");
    for (auto& v : d.audio.channels[0])
        v = 1.0f;
    h.commit (d, "Amp");
    CHECK (h.size() == 2);
    CHECK (h.state (0).audio.channels[0][0] == 0.0f);
    CHECK (h.state (1).audio.channels[0][0] == 1.0f);
    CHECK (h.state (99).audio.channels[0][0] == 1.0f); // (clamped)
    // Undo mix (envelope) with a flat 0.25 envelope: 0.25 * the old state (0) + 0.75 * now (1)
    const auto old = h.state (0).audio;
    pasteMixEnvelope (d, 0, old, Envelope::flat (0.25));
    CHECK (d.audio.frames() == 4);
    for (auto v : d.audio.channels[0])
        CHECK (std::abs (v - 0.75f) < 1.0e-6f);
    // a longer state lengthens the audio (FL: the target grows to the source's length)
    Document shorter;
    shorter.audio = silence (1, 100.0, 2);
    Audio longer = silence (1, 100.0, 6);
    pasteMixEnvelope (shorter, 0, longer, Envelope::flat (1.0));
    CHECK (shorter.audio.frames() == 6);
}

TEST (formats190zbc_edison_undo_keys_follow_the_app_mode)
{
    using namespace lynx::undokeys;
    // FL Edison's own model (alternate mode off): Undo toggles, Undo backwards steps back
    CHECK (undoKey (false, true, false) == Step::undo);
    CHECK (undoKey (false, true, true) == Step::redo);
    CHECK (backwardsKey (false, true, true) == Step::undo);
    // LYNX's default (FL 2026's alternate mode): Ctrl+Z steps back
    CHECK (undoKey (true, true, true) == Step::undo);
    CHECK (sessionAlternateMode() == alternateModeDefault);
}
