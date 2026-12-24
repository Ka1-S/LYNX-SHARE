#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace lynx
{
// Round 191p: what a late child must still hear of the blocks it missed, or a key would sound on for ever once it
// answers: the keys let go of, each controller's last value (sustain, all notes off...) and the pitch wheels. A key
// pressed meanwhile does not sound late. Audio thread only.
struct MissedMidi
{
    void keep (const std::uint8_t* data, int size) noexcept
    {
        if (size != 3)
            return;
        const auto channel = (std::size_t) (data[0] & 0x0f), what = (std::size_t) (data[0] & 0xf0);
        const auto a = (std::size_t) (data[1] & 0x7f);
        const auto b = (std::uint8_t) (data[2] & 0x7f);
        if (what == 0x80 || (what == 0x90 && b == 0))
            offs[channel][a >> 6] |= std::uint64_t { 1 } << (a & 63);
        else if (what == 0xb0)
            controllers[channel][a] = (std::uint8_t) (b + 1);
        else if (what == 0xe0)
            wheel[channel] = (std::uint16_t) (1 + a + (b << 7));
        else
            return;
        any = true;
    }
    template <typename Event>
    int give (Event* out, int room) noexcept
    {
        if (! any)
            return 0;
        any = false;
        int n = 0;
        const auto put = [&] (std::size_t status, std::size_t a, std::size_t b) {
            if (n >= room)
            {
                any = true; // (the rest with the next block)
                return false;
            }
            out[n].offset = 0;
            out[n].size = 3;
            out[n].bytes[0] = (std::uint8_t) status;
            out[n].bytes[1] = (std::uint8_t) a;
            out[n].bytes[2] = (std::uint8_t) b;
            ++n;
            return true;
        };
        for (std::size_t c = 0; c < 16; ++c)
        {
            for (std::size_t k = 0; k < 128; ++k)
                if ((offs[c][k >> 6] >> (k & 63) & 1) != 0 && put (0x80 | c, k, 0x40))
                    offs[c][k >> 6] &= ~(std::uint64_t { 1 } << (k & 63));
            for (std::size_t k = 0; k < 128; ++k)
                if (controllers[c][k] != 0 && put (0xb0 | c, k, (std::size_t) controllers[c][k] - 1))
                    controllers[c][k] = 0;
            if (wheel[c] != 0 && put (0xe0 | c, (std::size_t) (wheel[c] - 1) & 0x7f, (std::size_t) (wheel[c] - 1) >> 7))
                wheel[c] = 0;
        }
        return n;
    }
    std::array<std::array<std::uint64_t, 2>, 16> offs {};
    std::array<std::array<std::uint8_t, 128>, 16> controllers {};
    std::array<std::uint16_t, 16> wheel {};
    bool any = false;
};
} // namespace lynx
