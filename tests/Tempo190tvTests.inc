// Round 190tv (0.1.33, QUEUE item 99 / issue #364; FL 2026 live check 12-02, /mnt/e/lynx-work/tempo364_190tv/MEASUREMENTS.md):
// FL's tempo display drag and wheel per digit, FL's number wheel (the Channel rack's target mixer track box), FL's History
// rows in lower case, the mixer's last insert.
#include "core/MixerOps.h"
#include "core/UndoNames.h"
#include "core/ValueMath.h"

TEST (tempo190tv_tempo_drag_per_digit)
{
    using namespace lynx::controls;
    const auto near = [] (double a, double b) { return std::abs (a - b) < 1.0e-6; };
    // whole number: 1 BPM every 4 px, cut toward zero, from the press (FL wa1-wa40, wb1, wb80, wb200)
    CHECK (near (flTempoDrag (128.0, -3, 1.0, false), 128.0) && near (flTempoDrag (128.0, -4, 1.0, false), 127.0));
    CHECK (near (flTempoDrag (128.0, -6, 1.0, false), 127.0) && near (flTempoDrag (128.0, -8, 1.0, false), 126.0));
    CHECK (near (flTempoDrag (128.0, -15, 1.0, false), 125.0) && near (flTempoDrag (128.0, -40, 1.0, false), 118.0));
    CHECK (near (flTempoDrag (88.0, -200, 1.0, false), 38.0) && near (flTempoDrag (11.0, 480, 1.0, false), 131.0));
    // Ctrl: every 16 px, still whole BPMs (FL we16, we31, we32, we47, we48, wd100)
    CHECK (near (flTempoDrag (44.0, -15, 1.0, true), 44.0) && near (flTempoDrag (44.0, -16, 1.0, true), 43.0));
    CHECK (near (flTempoDrag (44.0, -31, 1.0, true), 43.0) && near (flTempoDrag (44.0, -32, 1.0, true), 42.0));
    CHECK (near (flTempoDrag (44.0, -47, 1.0, true), 42.0) && near (flTempoDrag (44.0, -48, 1.0, true), 41.0));
    CHECK (near (flTempoDrag (27.0, -100, 1.0, true), 21.0));
    // decimals: the pressed digit's unit (FL xd*, xc*, z6, z7, z9, z10)
    CHECK (near (flTempoDrag (131.0, -2, 0.01, false), 131.0) && near (flTempoDrag (131.0, -5, 0.01, false), 130.99));
    CHECK (near (flTempoDrag (130.82, -100, 0.01, false), 130.57) && near (flTempoDrag (130.57, -20, 0.01, true), 130.56));
    CHECK (near (flTempoDrag (134.602, -8, 0.1, false), 134.402) && near (flTempoDrag (132.398, -32, 0.1, true), 132.198));
    CHECK (near (flTempoDrag (134.402, -8, 0.001, false), 134.4) && near (flTempoDrag (132.4, -32, 0.001, true), 132.398));
    // no snap: the other digits keep their value (FL y2)
    CHECK (near (flTempoDrag (130.53, -4, 1.0, false), 129.53) && near (flTempoDrag (136.623, 4, 0.1, false), 136.723));
    CHECK (near (flTempoDrag (12.0, -400, 1.0, false), lynx::minTempo) && near (flTempoDrag (500.0, 400, 1.0, false), lynx::maxTempo));
    // the digit cells and the wheel's steps (FL b501-b528, y1-y9, z1-z5, z11, z12)
    CHECK (flTempoUnitAt (-1.0, 5.0) == 1.0 && flTempoUnitAt (0.0, 5.0) == 0.1 && flTempoUnitAt (5.0, 5.0) == 0.01 && flTempoUnitAt (10.0, 5.0) == 0.001);
    CHECK (flTempoUnitAt (30.0, 5.0) == 0.001 && flTempoUnitAt (3.0, 0.0) == 0.001);
    CHECK (flTempoWheelStep (0.1, false) == 0.1 && flTempoWheelStep (0.01, true) == 0.02 && flTempoWheelStep (1.0, true) == 2.0);
}

TEST (tempo190tv_number_wheel)
{
    using namespace lynx::controls;
    CHECK (roundHalfEven (0.5) == 0.0 && roundHalfEven (1.5) == 2.0 && roundHalfEven (2.5) == 2.0 && roundHalfEven (14.5) == 14.0);
    CHECK (roundHalfEven (13.5) == 14.0 && roundHalfEven (2.49) == 2.0 && roundHalfEven (2.51) == 3.0 && roundHalfEven (-0.5) == 0.0);
    // FL q* / h15_* / h16_* / qu* / qc* / hc* (drag down = negative pixels)
    CHECK (digitWheelDrag (16, -4, false, 0, 500) == 16 && digitWheelDrag (16, -6, false, 0, 500) == 15 && digitWheelDrag (16, -13, false, 0, 500) == 14);
    CHECK (digitWheelDrag (16, -30, false, 0, 500) == 12 && digitWheelDrag (16, -62, false, 0, 500) == 8 && digitWheelDrag (16, -69, false, 0, 500) == 7);
    CHECK (digitWheelDrag (16, -104, false, 0, 500) == 3 && digitWheelDrag (16, -111, false, 0, 500) == 2);
    CHECK (digitWheelDrag (15, -4, false, 0, 500) == 14 && digitWheelDrag (15, -36, false, 0, 500) == 10 && digitWheelDrag (16, -36, false, 0, 500) == 12);
    CHECK (digitWheelDrag (0, 21, false, 0, 500) == 3 && digitWheelDrag (0, 35, false, 0, 500) == 4);
    CHECK (digitWheelDrag (16, -16, true, 0, 500) == 16 && digitWheelDrag (16, -30, true, 0, 500) == 15 && digitWheelDrag (16, -56, true, 0, 500) == 14);
    CHECK (digitWheelDrag (14, 60, false, 0, 16) == 16 && digitWheelDrag (16, -176, false, 0, 16) == 0);
    // the wheel in the Pattern layout: 1, Shift 2, Alt the next stop (FL r02-r16)
    CHECK (flDigitWheelValue (5, 3, 0, 500, 16.0, false, false) == 8 && flDigitWheelValue (5, 1, 0, 500, 16.0, true, false) == 7);
    CHECK (flDigitWheelValue (8, 1, 0, 500, 16.0, false, true) == 16 && flDigitWheelValue (15, 1, 0, 500, 16.0, false, true) == 16);
    CHECK (flDigitWheelValue (16, 1, 0, 500, 16.0, false, true) == 16 && flDigitWheelValue (16, -1, 0, 500, 16.0, false, true) == 0);
    CHECK (flDigitWheelValue (20, -1, 0, 500, 16.0, false, true) == 16 && flDigitWheelValue (0, -1, 0, 500, 16.0, false, false) == 0);
    CHECK (flDigitWheelValue (3, 1, 0, 48, std::nullopt, false, true) == 48 && flDigitWheelValue (500, 1, 0, 500, 16.0, true, false) == 500);
}

TEST (tempo190tv_history_rows_and_last_insert)
{
    using namespace lynx;
    using undonames::Action;
    CHECK (undonames::inLayout (Action::tempo, {}, layoutstyle::Style::pattern, true) == "Knob tweak (tempo)");
    CHECK (undonames::inLayout (Action::channelRoute, {}, layoutstyle::Style::pattern, true) == "Knob tweak (target mixer track)");
    CHECK (undonames::inLayout (Action::insertVolume, "KICK", layoutstyle::Style::pattern, true) == "Knob tweak (kick - volume)");
    CHECK (undonames::inLayout (Action::insertVolume, "KICK", layoutstyle::Style::pattern, false) == "knob tweak (KICK - Volume)");
    CHECK (undonames::inLayout (Action::start, {}, layoutstyle::Style::pattern, true) == "Last reset");
    auto s = Song::makeDefault();
    s.mixer = Song::defaultMixer (16);
    CHECK (mixerops::lastInsert (s) == 16);
    const auto c = mixerops::addCurrentTrack (s);
    CHECK (c == 17 && mixerops::lastInsert (s) == 16);
    s.mixer = Song::defaultMixer (0);
    CHECK (mixerops::lastInsert (s) == 0);
}
