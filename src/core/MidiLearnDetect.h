#pragma once

// Round 190zb (audit F-midiLearn:3.0:7fed7d): what kind of data a learned controller sends, and how a link reads it.
//
// FL Studio (REA, docs/analise/REA_rodada190zb_a.md): the Remote control settings' Auto detect only names the kind an
// event already carries ("Absolute controller", "Endless controller" with "Increment +n" / "Decrement n", "Switch";
// FLEngine 0xf78b70 reads the kind and the step from the event record). A plain MIDI controller's record is absolute: the
// endless kind comes from a device script (its event "isIncrement"). FL has no 14-bit controller pairs for a generic
// controller (no such string or handler: the only LSB / MSB names are audio sample formats). So both are LYNX extras
// (Settings › LYNX extras › "MIDI learn detects 14-bit and endless controllers", off by default):
//   - 14-bit: controller n (0...31) sends the coarse part and controller n + 32 the fine part right after it (the MIDI
//     specification's pairs); the link reads (coarse · 128 + fine) / 16383.
//   - endless (relative) encoders: a turn sends a step, not a position. The three common codings are detected; each step
//     moves the control by 1/128 of its range (FL's step for an increment event, [H 0xfd82b0] in REA_rodada190bt §9).
// No JUCE: tests/Midi190zbaTests.inc.

#include <algorithm>
#include <array>
#include <cstdint>

namespace lynx::midilearn
{
enum class Encoding : std::uint8_t
{
    absolute = 0,
    fourteenBit = 1,    // CC n (coarse) + CC n + 32 (fine)
    twosComplement = 2, // 1...63 up, 127...65 down (127 = -1)
    binaryOffset = 3,   // 65...127 up, 63...0 down (64 = no move)
    signBit = 4         // 1...63 up, 65...127 down (65 = -1)
};
constexpr int encodingCount = 5;

constexpr Encoding encodingFrom (int v) noexcept
{
    return v > 0 && v < encodingCount ? (Encoding) v : Encoding::absolute;
}
constexpr bool isRelative (Encoding e) noexcept
{
    return e == Encoding::twosComplement || e == Encoding::binaryOffset || e == Encoding::signBit;
}
// The menu and list names (English keys; the UI translates them).
constexpr const char* encodingName (Encoding e) noexcept
{
    switch (e)
    {
        case Encoding::fourteenBit: return "14-bit (CC + CC 32 higher)";
        case Encoding::twosComplement: return "Endless (1 up, 127 down)";
        case Encoding::binaryOffset: return "Endless (65 up, 63 down)";
        case Encoding::signBit: return "Endless (1 up, 65 down)";
        case Encoding::absolute: break;
    }
    return "Absolute";
}

// The steps a relative value means (positive: up). 0 for an absolute coding.
constexpr int relativeSteps (Encoding e, int value) noexcept
{
    value = std::clamp (value, 0, 127);
    switch (e)
    {
        case Encoding::twosComplement: return value < 64 ? value : value - 128;
        case Encoding::binaryOffset: return value - 64;
        case Encoding::signBit: return value < 64 ? value : -(value - 64);
        default: return 0;
    }
}
constexpr float relativeStep = 1.0f / 128.0f;

// A relative step applied to a control at `current` (0...1), kept inside the link's range (Min / Max in either order).
constexpr float applyRelative (Encoding e, int value, float current, float min, float max) noexcept
{
    const auto lo = std::min (min, max), hi = std::max (min, max);
    return std::clamp (current + (float) relativeSteps (e, value) * relativeStep, lo, hi);
}

// The 14-bit position of a coarse / fine pair (0...1).
constexpr float fourteenBitValue (int coarse, int fine) noexcept
{
    return (float) (std::clamp (coarse, 0, 127) * 128 + std::clamp (fine, 0, 127)) / 16383.0f;
}

// Watches one learned controller for a short while after MIDI learn linked it (the messages of its number and, below
// 32, of the number 32 higher) and says what it sends. Absolute until the evidence is clear:
//   - 14-bit: twice the higher number came within 5 ms after the learned one;
//   - endless: at least three values, one of them a repeat of the value before it (a knob that sends positions never
//     repeats one; an encoder turned on sends the same step again and again), every value a small step of one coding.
class Detector
{
public:
    explicit Detector (int learnedNumber = -1) noexcept : number (learnedNumber) {}

    // A controller message of the same device and channel (`ms`: when it came, in milliseconds).
    void feed (int cc, int value, double ms) noexcept
    {
        if (cc == number)
        {
            lastCoarseMs = ms;
            if (count < (int) values.size())
                values[(std::size_t) count++] = std::clamp (value, 0, 127);
            else
            {
                std::rotate (values.begin(), values.begin() + 1, values.end());
                values.back() = std::clamp (value, 0, 127);
            }
        }
        else if (number >= 0 && number < 32 && cc == number + 32 && lastCoarseMs >= 0.0 && ms - lastCoarseMs <= 5.0)
            ++pairs;
    }

    Encoding result() const noexcept
    {
        if (pairs >= 2)
            return Encoding::fourteenBit;
        if (count < 3)
            return Encoding::absolute;
        auto repeats = 0;
        for (int i = 1; i < count; ++i)
            if (values[(std::size_t) i] == values[(std::size_t) (i - 1)])
                ++repeats;
        if (repeats == 0)
            return Encoding::absolute;
        const auto all = [this] (auto&& ok) {
            for (int i = 0; i < count; ++i)
                if (! ok (values[(std::size_t) i]))
                    return false;
            return true;
        };
        const auto any = [this] (auto&& ok) {
            for (int i = 0; i < count; ++i)
                if (ok (values[(std::size_t) i]))
                    return true;
            return false;
        };
        const auto smallUp = [] (int v) { return v >= 1 && v <= 15; };
        const auto twosDown = [] (int v) { return v >= 113 && v <= 127; };
        const auto offsetUp = [] (int v) { return v >= 65 && v <= 79; };
        const auto offsetDown = [] (int v) { return v >= 49 && v <= 63; };
        if (all ([&] (int v) { return smallUp (v) || twosDown (v); }))
            return Encoding::twosComplement;
        if (all ([&] (int v) { return smallUp (v) || offsetUp (v); }) && any (smallUp))
            return Encoding::signBit;
        if (all ([&] (int v) { return offsetUp (v) || offsetDown (v); }))
            return Encoding::binaryOffset;
        return Encoding::absolute;
    }

    int learned() const noexcept { return number; }

private:
    int number = -1;
    std::array<int, 8> values {};
    int count = 0, pairs = 0;
    double lastCoarseMs = -1.0;
};

// How long after MIDI learn the detector listens (ms).
constexpr double detectWindowMs = 2000.0;
} // namespace lynx::midilearn
