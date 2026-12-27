#pragma once

// The Akai Fire's messages (issue #380, round 193a). Akai has published none; what stands here follows SEGGER's description,
// "Decoding the Akai Fire MIDI implementation", parts 1 to 3 (Paul Curtis, 2019, https://blog.segger.com/decoding-the-akai-fire-part-1/
// and -2, -3); the code is LYNX's own. Not tried on a device.
//
// Its author reports that some messages he tried crashed the device. LYNX sends it the lights' controllers and the two messages
// built here, and no question of any kind.
//
// The pads: notes 36h (top left) to 75h (bottom right), 16 to a row. Their colours, any number of pads in one message:
//     F0 47 7F 43 65 <length> { <pad 00…3F> <red> <green> <blue> }… F7      (levels 00…7F)
// The display, 128 x 64 dots in 8 bands of 8:
//     F0 47 7F 43 0E <length> <first band> <last band> <first column> <last column> <dots>… F7
// <length> counts the bytes after it, in two bytes of 7 bits, the high one first. No JUCE.

#include <algorithm>
#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace lynx::fire
{
constexpr int padRows = 4, padColumns = 16, pads = padRows * padColumns, firstPadNote = 0x36;
constexpr int displayWidth = 128, displayHeight = 64;

// A colour as LYNX has it (8 bits a part).
struct Colour
{
    std::uint8_t red = 0, green = 0, blue = 0;
    bool operator== (const Colour&) const = default;
};

namespace detail
{
inline std::vector<std::uint8_t> message (std::uint8_t command, const std::vector<std::uint8_t>& data)
{
    std::vector<std::uint8_t> out { 0xF0, 0x47, 0x7F, 0x43, command, (std::uint8_t) ((data.size() >> 7) & 0x7F), (std::uint8_t) (data.size() & 0x7F) };
    out.insert (out.end(), data.begin(), data.end());
    out.push_back (0xF7);
    return out;
}
} // namespace detail

// Colours for these pads (0…63, from the top left; others are left out). Empty: nothing to send.
inline std::vector<std::uint8_t> padsMessage (const std::vector<std::pair<int, Colour>>& changes)
{
    std::vector<std::uint8_t> data;
    data.reserve (changes.size() * 4);
    for (const auto& [pad, c] : changes)
        if (pad >= 0 && pad < pads)
            data.insert (data.end(), { (std::uint8_t) pad, (std::uint8_t) (c.red >> 1), (std::uint8_t) (c.green >> 1), (std::uint8_t) (c.blue >> 1) });
    return data.empty() ? data : detail::message (0x65, data);
}

// The display's dots, row by row from the top left.
using Picture = std::bitset<(std::size_t) (displayWidth * displayHeight)>;

// The whole display. The bands follow each other as one strip of 1024 columns; a column's dots go from the lowest to the highest,
// seven to a byte, the first in the byte's highest bit.
inline std::vector<std::uint8_t> displayMessage (const Picture& picture)
{
    constexpr int bands = displayHeight / 8, bits = displayWidth * displayHeight;
    std::vector<std::uint8_t> data { 0, (std::uint8_t) (bands - 1), 0, (std::uint8_t) (displayWidth - 1) };
    const auto head = data.size();
    data.resize (head + (std::size_t) ((bits + 6) / 7), 0);
    for (int bit = 0; bit < bits; ++bit)
    {
        const auto column = bit / 8, x = column % displayWidth, y = column / displayWidth * 8 + 7 - bit % 8;
        if (picture.test ((std::size_t) (y * displayWidth + x)))
            data[head + (std::size_t) (bit / 7)] |= (std::uint8_t) (0x40 >> (bit % 7));
    }
    return detail::message (0x0E, data);
}

// What the pads show and what the device has been told. LYNX sets colours as often as it likes; next() gives at most one message
// per `interval` with all that changed, and none while the device is still busy with the last one: the newest colours go out then.
class PadLights
{
public:
    static constexpr double interval = 30.0; // milliseconds (LYNX looks 30 times a second; a tick that comes a little early counts)

    void set (int pad, Colour c) noexcept
    {
        if (pad >= 0 && pad < pads)
            wanted[(std::size_t) pad] = c;
    }
    void clear() noexcept { wanted.fill ({}); }
    // The device was opened (again): what it shows is not known.
    void forget() noexcept { known.reset(); last = -1.0e9; }

    std::vector<std::uint8_t> next (double nowMs, bool deviceBusy)
    {
        if (deviceBusy || nowMs - last < interval)
            return {};
        std::vector<std::pair<int, Colour>> changes;
        for (std::size_t i = 0; i < wanted.size(); ++i)
            if (! known.test (i) || ! (told[i] == wanted[i]))
                changes.push_back ({ (int) i, wanted[i] });
        if (changes.empty())
            return {};
        told = wanted;
        known.set();
        last = nowMs;
        return padsMessage (changes);
    }

private:
    std::array<Colour, (std::size_t) pads> wanted {}, told {};
    std::bitset<(std::size_t) pads> known;
    double last = -1.0e9;
};
} // namespace lynx::fire
