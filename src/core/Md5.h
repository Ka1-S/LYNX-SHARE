#pragma once

// Round 193c: MD5 (RFC 1321) of data that comes in pieces, for the checksum of the sound every FLAC file carries (juce::MD5
// takes a whole block or stream). Not for anything secret. No JUCE: tests/Convert193cTests.inc.

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace lynx
{
class Md5
{
public:
    void add (const std::uint8_t* p, std::size_t n) noexcept
    {
        total += n;
        while (n > 0)
        {
            const auto take = n < 64 - used ? n : 64 - used;
            std::memcpy (block + used, p, take);
            used += take;
            p += take;
            n -= take;
            if (used == 64)
            {
                run();
                used = 0;
            }
        }
    }
    std::array<std::uint8_t, 16> finish() noexcept
    {
        const auto bits = total * 8;
        const std::uint8_t one = 0x80, zero = 0;
        add (&one, 1);
        while (used != 56)
            add (&zero, 1);
        std::uint8_t length[8];
        for (int i = 0; i < 8; ++i)
            length[i] = (std::uint8_t) (bits >> (8 * i));
        add (length, 8);
        std::array<std::uint8_t, 16> out {};
        for (std::size_t i = 0; i < 16; ++i)
            out[i] = (std::uint8_t) (s[i / 4] >> (8 * (i % 4)));
        return out;
    }

private:
    void run() noexcept
    {
        static const auto k = [] {
            std::array<std::uint32_t, 64> t {};
            for (std::size_t i = 0; i < 64; ++i)
                t[i] = (std::uint32_t) std::floor (std::abs (std::sin ((double) (i + 1))) * 4294967296.0);
            return t;
        }();
        static constexpr int turn[4][4] { { 7, 12, 17, 22 }, { 5, 9, 14, 20 }, { 4, 11, 16, 23 }, { 6, 10, 15, 21 } };
        std::uint32_t w[16];
        for (int i = 0; i < 16; ++i)
            w[i] = (std::uint32_t) block[4 * i] | ((std::uint32_t) block[4 * i + 1] << 8) | ((std::uint32_t) block[4 * i + 2] << 16) | ((std::uint32_t) block[4 * i + 3] << 24);
        auto a = s[0], b = s[1], c = s[2], d = s[3];
        for (int i = 0; i < 64; ++i)
        {
            std::uint32_t f = 0;
            int g = 0;
            if (i < 16) f = (b & c) | (~b & d), g = i;
            else if (i < 32) f = (d & b) | (~d & c), g = (5 * i + 1) % 16;
            else if (i < 48) f = b ^ c ^ d, g = (3 * i + 5) % 16;
            else f = c ^ (b | ~d), g = (7 * i) % 16;
            const auto v = a + f + k[(std::size_t) i] + w[g];
            const auto r = turn[i / 16][i % 4];
            a = d;
            d = c;
            c = b;
            b += (v << r) | (v >> (32 - r));
        }
        s[0] += a;
        s[1] += b;
        s[2] += c;
        s[3] += d;
    }

    std::uint32_t s[4] { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u };
    std::uint8_t block[64] {};
    std::size_t used = 0;
    std::uint64_t total = 0;
};
} // namespace lynx
