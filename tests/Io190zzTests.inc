// Round 190zz (0.1.35 B10 controllers / MIDI / hardware + B11 hosting, lead): SysEx to the hardware MIDI ports
// (ledger F-midiOutPort 747c2e) and the other lead rows' pure logic.

#include "core/MidiSync.h"

TEST (io190zz_sysex_pieces_join_whole_and_cut_ones_stay_out)
{
    using namespace lynx::midisync;
    const std::vector<std::uint8_t> dump { 0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7 }; // (11 bytes)
    CHECK (sysexSendable (dump.data(), (int) dump.size()));
    CHECK (! sysexSendable (dump.data(), 5));                                  // (no F7)
    const std::uint8_t bad[] { 0xF0, 0x41, 0x90, 0xF7 };                       // (a status byte inside)
    CHECK (! sysexSendable (bad, 4));
    CHECK (sysexPieceCount (11) == 4 && sysexPieceCount (3) == 1 && sysexPieceCount (4) == 2 && sysexPieceCount (0) == 0);

    // every size from the shortest (F0 F7) to 40 bytes: the pieces join into the same bytes, the last piece completes
    for (int size = 2; size <= 40; ++size)
    {
        std::vector<std::uint8_t> m ((std::size_t) size, 0x11);
        m.front() = 0xF0;
        m.back() = 0xF7;
        SysexJoiner joiner;
        auto completes = 0;
        for (int k = 0; k < sysexPieceCount (size); ++k)
        {
            std::array<std::uint8_t, 3> piece {};
            const auto n = sysexPiece (m.data(), size, k, piece);
            CHECK (isSysexPiece (piece.data(), n));
            const auto r = joiner.feed (piece.data(), n);
            if (r == SysexJoiner::Result::complete)
                ++completes;
            CHECK (r == (k + 1 == sysexPieceCount (size) ? SysexJoiner::Result::complete : SysexJoiner::Result::piece));
        }
        CHECK (completes == 1 && joiner.message() == m);
    }

    // a channel message is not a piece; one that interrupts a SysEx cuts it (nothing of it is sent)
    SysexJoiner joiner;
    const std::uint8_t note[3] { 0x90, 60, 100 };
    CHECK (joiner.feed (note, 3) == SysexJoiner::Result::notSysex);
    std::array<std::uint8_t, 3> piece {};
    sysexPiece (dump.data(), 11, 0, piece);
    CHECK (joiner.feed (piece.data(), 3) == SysexJoiner::Result::piece);
    CHECK (joiner.feed (note, 3) == SysexJoiner::Result::notSysex && joiner.cutCount() == 1);
    // its later pieces alone are stray: dropped
    sysexPiece (dump.data(), 11, 3, piece);
    CHECK (joiner.feed (piece.data(), 2) == SysexJoiner::Result::dropped);
    // a new F0 before the old one's F7: the old one is cut, the new one goes on
    sysexPiece (dump.data(), 11, 0, piece);
    CHECK (joiner.feed (piece.data(), 3) == SysexJoiner::Result::piece);
    CHECK (joiner.feed (piece.data(), 3) == SysexJoiner::Result::piece && joiner.cutCount() == 2);
    for (int k = 1; k < 4; ++k)
    {
        const auto n = sysexPiece (dump.data(), 11, k, piece);
        CHECK (joiner.feed (piece.data(), n) == (k == 3 ? SysexJoiner::Result::complete : SysexJoiner::Result::piece));
    }
    CHECK (joiner.message() == dump);
    // over the byte limit: dropped, not sent cut
    SysexJoiner big;
    const std::uint8_t start[3] { 0xF0, 1, 2 }, data[3] { 3, 4, 5 };
    auto r = big.feed (start, 3);
    for (std::size_t k = 0; k < SysexJoiner::maxBytes / 3 + 2 && r == SysexJoiner::Result::piece; ++k)
        r = big.feed (data, 3);
    CHECK (r == SysexJoiner::Result::dropped);
}

#include "core/GamepadMap.h"

TEST (io190zz_linux_joystick_xpad_layout_reads_as_xinput)
{
    using namespace lynx::gamepad;
    Joydev j;
    // nothing pressed, triggers not moved yet (they read 0 then, not half pressed)
    auto s = fromJoydev (j);
    CHECK (s.connected && s.buttons == 0 && s.leftTrigger == 0 && s.rightTrigger == 0);
    // A, Start, the right stick's click; Guide has no XInput bit
    j.buttons[0] = j.buttons[7] = j.buttons[10] = j.buttons[8] = true;
    s = fromJoydev (j);
    CHECK (pressed (s, Button::a) && pressed (s, Button::start) && pressed (s, Button::rightThumb));
    CHECK (s.buttons == (std::uint16_t) (mask (Button::a) | mask (Button::start) | mask (Button::rightThumb)));
    // the D-pad as axes 6 / 7: up-left
    j = {};
    j.axes[6] = -32767;
    j.axes[7] = -32767;
    s = fromJoydev (j);
    CHECK (pressed (s, Button::up) && pressed (s, Button::left) && ! pressed (s, Button::down) && ! pressed (s, Button::right));
    // sticks: joydev's Y grows downwards, XInput's upwards (and -32768 does not wrap)
    j = {};
    j.axes[0] = 1000;
    j.axes[1] = -32768;
    j.axes[4] = 20000;
    s = fromJoydev (j);
    CHECK (s.leftX == 1000 && s.leftY == 32767 && s.rightY == -20000);
    // triggers once moved: -32767 released (0) .. 32767 fully pressed (255)
    j.triggersSeen[0] = j.triggersSeen[1] = true;
    j.axes[2] = -32767;
    j.axes[5] = 32767;
    s = fromJoydev (j);
    CHECK (s.leftTrigger == 0 && s.rightTrigger == 255);
    CHECK (axis (s, Axis::rightTrigger) > 0.99f && axis (s, Axis::leftTrigger) == 0.0f);
}

// Round 190zz (ledger F-midiSync a92e05): MIDI Time Code in. LYNX's own MTC generator (round 165f) feeds the receiver: the
// position it reads follows the sender's within a quarter frame at 24, 25, 29.97 drop and 30 fps; a full-frame message sets
// the position at once; the quarter frames stopping means not running.
TEST (io190zz_mtc_in_follows_lynx_own_mtc_out)
{
    using namespace lynx::midisync;
    for (const auto type : { SyncType::mtc24, SyncType::mtc25, SyncType::mtc2997Drop, SyncType::mtc30 })
    {
        Generator g;
        g.setType (type);
        Receiver r;
        constexpr double rate = 48000.0, start = 61.5; // (past a minute: 29.97's dropped labels count)
        constexpr int n = 256;
        double worst = 0.0;
        auto sent = 0;
        for (int b = 0; b < 400; ++b) // (about 2.1 s)
        {
            Block block;
            block.ticksPerSample = 960.0 * 2.0 / rate; // (any tempo: MTC follows seconds)
            block.startTicks = b * n * block.ticksPerSample; // (where the last block ended: else the generator sees a jump)
            block.sampleRate = rate;
            block.numSamples = n;
            block.playing = true;
            BlockMessages out;
            const auto blockSeconds = start + b * (double) n / rate;
            g.process (block, blockSeconds, out);
            for (int i = 0; i < out.count; ++i)
            {
                const auto& m = out.items[(std::size_t) i];
                const auto at = blockSeconds + m.sample / rate;
                CHECK (r.feed (m.bytes.data(), m.size, at));
                ++sent;
                if (r.mtcRunning (at) && b > 20)
                    worst = std::max (worst, std::abs (r.mtcSecondsAt (at) - at));
            }
        }
        const auto frame = 1.0 / mtcRate (type).fps;
        CHECK (sent > 100 && r.mtcKnown());
        CHECK (worst < frame * 0.3);
        // the quarter frames stop: not running a quarter of a second later
        CHECK (! r.mtcRunning (start + 400.0 * n / rate + 0.3));
    }
    // a full-frame message (25 fps, 01:02:03:04) locates at once
    Receiver r;
    const std::uint8_t full[10] { 0xf0, 0x7f, 0x7f, 0x01, 0x01, (std::uint8_t) ((1 << 5) | 1), 2, 3, 4, 0xf7 };
    CHECK (r.feed (full, 10, 5.0));
    CHECK (r.mtcLocated() == 1 && std::abs (r.mtcSecondsAt (5.0) - (3723.0 + 4.0 / 25.0)) < 1.0e-9);
    CHECK (! r.mtcRunning (5.0)); // (a locate is not a running clock)
    // another SysEx is not the clock's
    const std::uint8_t other[6] { 0xf0, 0x43, 0x10, 0x4c, 0x00, 0xf7 };
    CHECK (! r.feed (other, 6, 5.1));
}
