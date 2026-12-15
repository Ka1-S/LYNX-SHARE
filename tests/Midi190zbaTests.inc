// Round 190zb (sub-round a): MIDI learn detection, Value Scaling, the velocity mapping curve, metronome accents and
// subdivisions, Capture MIDI's dot, step edit length keys (the pure parts).
#include "core/CaptureCue.h"
#include "core/MetronomeVoice.h"
#include "core/MidiLearnDetect.h"
#include "core/Preferences.h"
#include "core/StepEdit.h"
#include "core/VelocityMap.h"

TEST (midi190zba_relative_codings_decode_steps)
{
    using namespace lynx::midilearn;
    CHECK (relativeSteps (Encoding::twosComplement, 1) == 1);
    CHECK (relativeSteps (Encoding::twosComplement, 127) == -1);
    CHECK (relativeSteps (Encoding::twosComplement, 65) == -63);
    CHECK (relativeSteps (Encoding::binaryOffset, 65) == 1);
    CHECK (relativeSteps (Encoding::binaryOffset, 63) == -1);
    CHECK (relativeSteps (Encoding::signBit, 3) == 3);
    CHECK (relativeSteps (Encoding::signBit, 65) == -1);
    CHECK (relativeSteps (Encoding::absolute, 100) == 0);
    // a step is 1/128 of the range, kept inside Min / Max in either order
    CHECK (std::abs (applyRelative (Encoding::twosComplement, 2, 0.5f, 0.0f, 1.0f) - (0.5f + 2.0f / 128.0f)) < 1.0e-6f);
    CHECK (applyRelative (Encoding::twosComplement, 127, 0.0f, 0.0f, 1.0f) == 0.0f);
    CHECK (applyRelative (Encoding::binaryOffset, 127, 0.7f, 0.8f, 0.2f) == 0.8f);
    CHECK (fourteenBitValue (127, 127) == 1.0f);
    CHECK (fourteenBitValue (0, 0) == 0.0f);
    CHECK (std::abs (fourteenBitValue (64, 0) - 8192.0f / 16383.0f) < 1.0e-6f);
    CHECK (encodingFrom (9) == Encoding::absolute);
}

TEST (midi190zba_detector_tells_absolute_14bit_and_endless_apart)
{
    using namespace lynx::midilearn;
    {
        Detector d (7); // a knob turned: positions, never the same twice in a row
        for (int v = 40; v < 48; ++v)
            d.feed (7, v, v * 10.0);
        CHECK (d.result() == Encoding::absolute);
    }
    {
        Detector d (7); // a slow knob near 0 never repeats either (not taken for an encoder)
        for (int v = 1; v < 8; ++v)
            d.feed (7, v, v * 10.0);
        CHECK (d.result() == Encoding::absolute);
    }
    {
        Detector d (1); // CC 1 then CC 33 within 5 ms, twice: a 14-bit pair
        d.feed (1, 64, 0.0);
        d.feed (33, 10, 1.0);
        CHECK (d.result() != Encoding::fourteenBit);
        d.feed (1, 64, 20.0);
        d.feed (33, 20, 21.0);
        CHECK (d.result() == Encoding::fourteenBit);
    }
    {
        Detector d (40); // above 31: no fine part exists
        for (int i = 0; i < 4; ++i)
        {
            d.feed (40, 50 + i, i * 10.0);
            d.feed (72, 3, i * 10.0 + 1.0);
        }
        CHECK (d.result() == Encoding::absolute);
    }
    {
        Detector d (16); // an encoder sending 1 / 127
        for (const auto v : { 1, 1, 1, 127, 127 })
            d.feed (16, v, 0.0);
        CHECK (d.result() == Encoding::twosComplement);
    }
    {
        Detector d (16); // 65 up / 63 down
        for (const auto v : { 65, 65, 63, 63 })
            d.feed (16, v, 0.0);
        CHECK (d.result() == Encoding::binaryOffset);
    }
    {
        Detector d (16); // 1 up / 65 down
        for (const auto v : { 1, 1, 65, 65 })
            d.feed (16, v, 0.0);
        CHECK (d.result() == Encoding::signBit);
    }
}

TEST (midi190zba_value_scaling_converges_at_the_end)
{
    using namespace lynx::prefs;
    PickupState s;
    // the first message only tells where the knob is
    CHECK (! valueScalingUpdate (s, 0.8f, 0.2f).has_value());
    // knob at 0.2, parameter at 0.8: turning up moves the parameter up by a quarter of the knob's move
    const auto a = valueScalingUpdate (s, 0.8f, 0.4f);
    CHECK (a.has_value() && std::abs (*a - (0.8f + 0.2f * 0.2f / 0.8f)) < 1.0e-5f);
    // all the way up: both at the top, then the knob drives it directly
    const auto b = valueScalingUpdate (s, *a, 1.0f);
    CHECK (b.has_value() && std::abs (*b - 1.0f) < 1.0e-5f);
    const auto c = valueScalingUpdate (s, *b, 0.5f);
    CHECK (c.has_value() && std::abs (*c - 0.5f) < 1.0e-5f);
    // turning down from out of step: the parameter goes down faster, both reach 0 together
    PickupState d;
    valueScalingUpdate (d, 0.2f, 0.8f);
    const auto e = valueScalingUpdate (d, 0.2f, 0.4f);
    CHECK (e.has_value() && std::abs (*e - (0.2f - 0.4f * 0.2f / 0.8f)) < 1.0e-5f);
    // the knob landing on the parameter catches it at once
    PickupState f;
    const auto g = valueScalingUpdate (f, 0.5f, 0.5f);
    CHECK (g.has_value() && *g == 0.5f);
}

TEST (midi190zba_prefs_keep_the_new_settings_only_when_set)
{
    using namespace lynx::prefs;
    MidiPrefs plain;
    const auto text = plain.toText();
    CHECK (text.find ("valueScaling") == std::string::npos && text.find ("learnDetect") == std::string::npos && text.find ("velmap") == std::string::npos);
    MidiPrefs p;
    p.valueScaling = true;
    p.learnDetect = true;
    p.velocityMap = { { 0.0f, 0.0f, 0.0f }, { 0.5f, 0.8f, 0.3f }, { 1.0f, 1.0f, -0.25f } };
    GlobalLink g;
    g.cc = 7;
    g.kind = 1; // (a target kind the reader keeps: kind 0 = none is dropped on load)
    g.encoding = 1;
    p.globalLinks.push_back (g);
    GlobalLink h;
    h.cc = 9;
    h.kind = 1;
    p.globalLinks.push_back (h);
    const auto back = MidiPrefs::fromText (p.toText());
    CHECK (back.valueScaling && back.learnDetect);
    CHECK (back.velocityMap.size() == 3 && std::abs (back.velocityMap[1][1] - 0.8f) < 1.0e-5f && std::abs (back.velocityMap[2][2] + 0.25f) < 1.0e-5f);
    CHECK (back.globalLinks.size() == 2 && back.globalLinks[0].encoding == 1 && back.globalLinks[1].encoding == 0);
}

TEST (midi190zba_velocity_map_is_fl_straight_by_default)
{
    using namespace lynx::velmap;
    const auto line = straight();
    CHECK (isStraight (line) && toPrefs (line).empty());
    CHECK (isStraight (fromPrefs ({})));
    for (int v = 1; v < 128; ++v)
        CHECK (std::abs (table (line)[(std::size_t) v] - std::max (1.0f / 127.0f, (float) v / 127.0f)) < 1.0e-6f);
    CHECK (table (line)[0] == 0.0f);
    // a point in the middle lifts the soft notes; the first and last stay at x 0 and 1
    auto p = line;
    const auto at = addPoint (p, 0.5f, 0.8f);
    CHECK (at == 1 && p.size() == 3);
    CHECK (std::abs (evaluate (p, 0.5f) - 0.8f) < 1.0e-6f);
    CHECK (std::abs (evaluate (p, 0.25f) - 0.4f) < 1.0e-6f);
    movePoint (p, 0, 0.3f, 0.2f);
    CHECK (p[0].x == 0.0f && p[0].y == 0.2f);
    movePoint (p, 1, 1.5f, 0.5f); // kept between its neighbours
    CHECK (p[1].x == 1.0f);
    CHECK (! removePoint (p, 0) && ! removePoint (p, 2) && removePoint (p, 1) && p.size() == 2);
    // a bent segment leaves the straight line but keeps its ends
    auto bent = straight();
    setTension (bent, 1, 0.6f);
    CHECK (std::abs (evaluate (bent, 0.5f) - 0.5f) > 0.02f);
    CHECK (evaluate (bent, 0.0f) == 0.0f && std::abs (evaluate (bent, 1.0f) - 1.0f) < 1.0e-6f);
    // a mapped velocity never turns a note-on into a note-off
    auto floor = straight();
    movePoint (floor, 1, 1.0f, 0.0f);
    CHECK (table (floor)[64] > 0.0f);
}

TEST (midi190zba_metronome_fl_rule_unchanged_and_extras_click_between)
{
    using namespace lynx::metronome;
    const Span base { 0, 4 * 960, 960 };
    // FL's rule (no subdivisions, no accents): the same clicks as beatAt
    for (double t = -3840.0; t < 8000.0; t += 37.0)
    {
        const auto b = beatAt (t, nullptr, 0, base);
        const auto c = clickAt (t, nullptr, 0, base, 1, 0);
        CHECK (c.start == b.start && (c.kind == ClickKind::accent) == b.downbeat && c.kind != ClickKind::subdivision);
    }
    // sixteenths: three soft clicks between the beats
    CHECK (clickAt (240.0, nullptr, 0, base, 4, 0).kind == ClickKind::subdivision);
    CHECK (clickAt (240.0, nullptr, 0, base, 4, 0).start == 240);
    CHECK (clickAt (959.0, nullptr, 0, base, 4, 0).start == 720);
    CHECK (clickAt (960.0, nullptr, 0, base, 4, 0).kind == ClickKind::beat);
    // triplets of a quarter: 320 ticks apart
    CHECK (clickAt (330.0, nullptr, 0, base, 3, 0).start == 320);
    // accents on beats 1 and 3 (bits 0 and 2): beat 2 plain
    CHECK (clickAt (0.0, nullptr, 0, base, 1, 0b101).kind == ClickKind::accent);
    CHECK (clickAt (960.0, nullptr, 0, base, 1, 0b101).kind == ClickKind::beat);
    CHECK (clickAt (1920.0, nullptr, 0, base, 1, 0b101).kind == ClickKind::accent);
    // an accent row without the first beat leaves it plain
    CHECK (clickAt (0.0, nullptr, 0, base, 1, 0b10).kind == ClickKind::beat);
    // a subdivision click is half the beat's level
    Voice v;
    Sample s;
    s.left = s.right = { 1.0f, 1.0f };
    v.setOutputRate (44100.0);
    v.trigger (&s, false, subdivisionScale);
    float l = 0.0f, r = 0.0f;
    v.next (1.0f, l, r);
    CHECK (std::abs (l - beatGain * 0.5f) < 1.0e-6f);
}

TEST (midi190zba_capture_dot_and_step_length_keys)
{
    using namespace lynx;
    CHECK (! capturecue::ready (-1.0, -1.0, 1000.0));
    CHECK (capturecue::ready (900.0, -1.0, 1000.0));
    CHECK (! capturecue::ready (900.0, 900.0, 1000.0)); // (captured)
    CHECK (! capturecue::ready (900.0, -1.0, 900.0 + capturecue::keepMs + 1.0));
    // the length keys act only with the extra on; digit 5 = a 16th = FL's step, 0 gives the snap back
    stepedit::lengthKeysOn = false;
    stepedit::lengthOverride = 0;
    CHECK (! stepedit::lengthKey (3));
    CHECK (stepedit::stepLength (480, 240) == 480);
    stepedit::lengthKeysOn = true;
    CHECK (stepedit::lengthOfDigit (5) == ticksPerStep && stepedit::lengthOfDigit (1) == 4 * ppq && stepedit::lengthOfDigit (8) == -1);
    CHECK (stepedit::lengthKey (3) && stepedit::stepLength (480, 240) == ppq);
    CHECK (stepedit::lengthKey (0) && stepedit::stepLength (480, 240) == 480);
    CHECK (! stepedit::lengthKey (9));
    CHECK (std::string (stepedit::lengthNameOfDigit (6)) == "1/32");
    stepedit::lengthKeysOn = false;
    stepedit::lengthOverride = 0;
}
