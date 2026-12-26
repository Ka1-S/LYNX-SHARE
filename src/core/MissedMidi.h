#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace lynx
{
// Round 191p: what a late child must still hear of the blocks it missed, or a key would sound on for ever once it
// answers: the keys let go of, each controller's last value (sustain, all notes off...) and the pitch wheels. A key
// pressed meanwhile does not sound late. Audio thread only: no lock, no allocation.
// Round 192a: also the last program change and the last channel pressure; and per channel in the order they came last: a
// program takes back what the controllers before it set and not what came after, a registered parameter's number comes before
// its value, a key let go of under the pedal is held by it. The one thing that is given twice is a bank select that came
// again after the program: the program goes to the bank it was sent for. While a plugin is set up (`keys`) a key pressed is
// kept too, unless it was let go of again: a note held for eight bars would be silent for all of them. So is the last
// pressure of each key.
class MissedMidi
{
public:
    void keep (const std::uint8_t* data, int size, bool keys = false) noexcept
    {
        if (size < 2)
            return;
        const auto what = data[0] & 0xf0;
        auto& c = channels[(std::size_t) (data[0] & 0x0f)];
        const auto a = (std::size_t) (data[1] & 0x7f);
        if (what == 0xc0 && size == 2)
        {
            c.bank = { 0, 0 }; // (the banks that wait came before it: they are given before it)
            set (c, program, a);
        }
        else if (what == 0xd0 && size == 2)
            set (c, pressure, a);
        else if (size != 3)
            return;
        else if (const auto b = (std::size_t) (data[2] & 0x7f); what == 0x80 || (what == 0x90 && b == 0))
        {
            set (c, off + a, 0x40);
            c.at[keyPressure + a] = 0;
        }
        else if (what == 0x90 && keys)
            set (c, off + a, pressed | b);
        else if (what == 0xa0 && keys)
            set (c, keyPressure + a, b);
        else if (what == 0xb0)
        {
            if ((a == 0 || a == 32) && c.at[a] != 0 && c.at[a] < c.at[program])
                c.bank[a / 32] = (std::uint8_t) (c.value[a] + 1);
            set (c, a, b);
        }
        else if (what == 0xe0)
            set (c, wheel, a | b << 7);
    }

    // Writes what waits to `out` (offset, size and bytes of each event), at most `room`; the rest comes with the next call.
    template <typename Event>
    int give (Event* out, int room) noexcept
    {
        int n = 0;
        if (last == 0)
            return n;
        const auto put = [&] (std::size_t status, std::size_t a, int b) {
            if (n >= room)
                return false;
            auto& e = out[n++];
            e.offset = 0;
            e.size = b < 0 ? 2 : 3;
            e.bytes[0] = (std::uint8_t) status;
            e.bytes[1] = (std::uint8_t) a;
            e.bytes[2] = (std::uint8_t) std::max (0, b);
            return true;
        };
        for (std::size_t ch = 0; ch < channels.size(); ++ch)
        {
            auto& c = channels[ch];
            std::size_t count = 0;
            for (std::size_t i = 0; i < kinds; ++i)
                if (c.at[i] != 0)
                    order[count++] = { c.at[i], i };
            std::sort (order.begin(), order.begin() + (std::ptrdiff_t) count);
            for (std::size_t k = 0; k < count; ++k)
            {
                const auto i = order[k].second;
                const auto v = (std::size_t) c.value[i];
                if (i == program)
                    for (std::size_t which = 0; which < 2; ++which)
                        if (c.bank[which] != 0)
                        {
                            if (! put (0xb0 | ch, which * 32, c.bank[which] - 1))
                                return n;
                            c.bank[which] = 0;
                        }
                if (! (i == program       ? put (0xc0 | ch, v, -1)
                       : i == pressure    ? put (0xd0 | ch, v, -1)
                       : i == wheel       ? put (0xe0 | ch, v & 0x7f, (int) (v >> 7))
                       : i >= keyPressure ? put (0xa0 | ch, i - keyPressure, (int) v)
                       : i >= off         ? put ((v & pressed ? 0x90 : 0x80) | ch, i - off, (int) (v & 0x7f))
                                          : put (0xb0 | ch, i, (int) v)))
                    return n;
                c.at[i] = 0;
            }
        }
        last = 0;
        return n;
    }

private:
    static constexpr std::size_t off = 128, program = 256, pressure = 257, wheel = 258, keyPressure = 259, kinds = 387; // (below `off`: the controllers)
    static constexpr std::size_t pressed = 0x100;
    struct Channel
    {
        std::array<std::uint32_t, kinds> at {}; // when it came last (1, 2, 3...; 0: not since the last give)
        std::array<std::uint16_t, kinds> value {};
        std::array<std::uint8_t, 2> bank {};    // the bank selects (0, 32) of the program that waits, + 1, if others came after it
    };
    void set (Channel& c, std::size_t i, std::size_t v) noexcept
    {
        c.at[i] = ++last;
        c.value[i] = (std::uint16_t) v;
    }
    std::array<Channel, 16> channels {};
    std::array<std::pair<std::uint32_t, std::size_t>, kinds> order {}; // (give's own, not on the audio thread's stack)
    std::uint32_t last = 0;
};
} // namespace lynx
