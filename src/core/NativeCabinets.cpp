#include "core/NativeCabinets.h"

#include <array>
#include <cmath>
#include <cstring>
#include <mutex>

namespace lynx::nativecab
{
namespace
{
constexpr double fs = 44100.0, pi = 3.14159265358979323846;

// five speaker families (closed 1×12, open 2×12, 4×12, small combo, a bass-heavy 4×12): the corners of the textbook
// response
struct Family
{
    double hp, hpQ, scoop, scoopDb, presence, presenceDb, notch;
};
constexpr Family families[5] {
    { 95.0, 1.1, 500.0, -3.0, 2400.0, 4.0, 1.7 },  { 80.0, 0.9, 650.0, -2.0, 2000.0, 3.0, 1.9 },
    { 75.0, 1.3, 420.0, -4.0, 2800.0, 5.0, 1.6 },  { 120.0, 0.8, 800.0, -1.5, 1800.0, 3.0, 2.1 },
    { 70.0, 1.4, 350.0, -3.5, 3200.0, 4.5, 1.8 },
};

struct Row
{
    int family, distance, channels;    // distance: the microphone, 0 on the cone … 5 farther
    double lowShelfDb, shelfDb, scale; // the three numbers from rendered audio (see the header)
};
// Hardcore Model A…T, then Distructor's table in its order without the headings (Stereo, Mono, Hardcore Stereo, Hardcore Mono)
constexpr Row rows[75] {
#include "NativeCabinetsTable.inc"
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    // R. Bristow-Johnson, "Cookbook formulae for audio EQ biquad filter coefficients"
    static Biquad make (char kind, double f0, double q, double db)
    {
        const auto A = std::pow (10.0, db / 40.0), w = 2.0 * pi * f0 / fs, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        double b[3], a[3];
        if (kind == 'h')
            b[0] = (1 + c) / 2, b[1] = -(1 + c), b[2] = (1 + c) / 2, a[0] = 1 + al, a[1] = -2 * c, a[2] = 1 - al;
        else if (kind == 'l')
            b[0] = (1 - c) / 2, b[1] = 1 - c, b[2] = (1 - c) / 2, a[0] = 1 + al, a[1] = -2 * c, a[2] = 1 - al;
        else if (kind == 'L') // (low shelf)
        {
            const auto sq = 2.0 * std::sqrt (A) * al;
            b[0] = A * ((A + 1) - (A - 1) * c + sq), b[1] = 2 * A * ((A - 1) - (A + 1) * c), b[2] = A * ((A + 1) - (A - 1) * c - sq);
            a[0] = (A + 1) + (A - 1) * c + sq, a[1] = -2 * ((A - 1) + (A + 1) * c), a[2] = (A + 1) + (A - 1) * c - sq;
        }
        else if (kind == 's') // (high shelf)
        {
            const auto sq = 2.0 * std::sqrt (A) * al;
            b[0] = A * ((A + 1) + (A - 1) * c + sq), b[1] = -2 * A * ((A - 1) + (A + 1) * c), b[2] = A * ((A + 1) + (A - 1) * c - sq);
            a[0] = (A + 1) - (A - 1) * c + sq, a[1] = 2 * ((A - 1) - (A + 1) * c), a[2] = (A + 1) - (A - 1) * c - sq;
        }
        else
            b[0] = 1 + al * A, b[1] = -2 * c, b[2] = 1 - al * A, a[0] = 1 + al / A, a[1] = -2 * c, a[2] = 1 - al / A;
        Biquad f;
        f.b0 = b[0] / a[0], f.b1 = b[1] / a[0], f.b2 = b[2] / a[0], f.a1 = a[1] / a[0], f.a2 = a[2] / a[0];
        return f;
    }
    void run (std::array<double, length>& x) const
    {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (auto& v : x)
        {
            const auto y = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1, x1 = v, y2 = y1, y1 = y;
            v = y;
        }
    }
};

// one microphone; side −1 / +1 = the left / right one of a stereo pair (its notch and reflections a little apart)
std::vector<float> speaker (const Row& r, int side)
{
    const auto& f = families[r.family % 5];
    std::array<double, length> x {};
    x[0] = 1.0;
    const auto notch = f.notch * f.presence * (1.0 + 0.06 * side);
    for (const auto& q : { Biquad::make ('h', f.hp, f.hpQ, 0.0), Biquad::make ('p', f.scoop, 0.9, f.scoopDb), Biquad::make ('p', f.presence, 1.4, f.presenceDb),
                           Biquad::make ('p', notch, 3.0, -8.0), Biquad::make ('L', 250.0, 0.7071, r.lowShelfDb), Biquad::make ('s', 1500.0, 0.7071, r.shelfDb), Biquad::make ('l', 12000.0, 0.5412, 0.0),
                           Biquad::make ('l', 12000.0, 1.3066, 0.0) })
        q.run (x);
    auto y = x;
    if (r.distance > 0)
    {
        const double ms[3] { 1.1 + 2.2 * r.distance, 3.0 + 4.1 * r.distance, 5.5 + 6.3 * r.distance };
        const double g[3] { 0.08 * r.distance, 0.06 * r.distance, 0.045 * r.distance };
        for (int k = 0; k < 3; ++k)
        {
            const auto d = (int) std::lround (ms[k] * (1.0 + 0.11 * side * (k + 1)) * fs / 1000.0);
            if (d > 0 && d < length)
                for (int i = d; i < length; ++i)
                    y[(std::size_t) i] += g[k] * x[(std::size_t) (i - d)];
        }
    }
    constexpr int fade = 512;
    std::vector<float> out ((std::size_t) length);
    for (int i = 0; i < length; ++i)
    {
        auto v = y[(std::size_t) i] * r.scale;
        if (i >= length - fade)
            v *= 0.5 + 0.5 * std::cos (pi * (double) (i - (length - fade)) / (double) (fade - 1));
        out[(std::size_t) i] = (float) v;
    }
    return out;
}

void put32 (std::vector<std::uint8_t>& b, std::uint32_t v)
{
    for (int k = 0; k < 4; ++k)
        b.push_back ((std::uint8_t) (v >> (8 * k)));
}

std::vector<std::uint8_t> floatWav (const std::vector<float>& l, const std::vector<float>* r)
{
    const auto ch = r != nullptr ? 2u : 1u, frames = (std::uint32_t) l.size(), data = frames * ch * 4;
    std::vector<std::uint8_t> b;
    const auto tag = [&b] (const char* t) { b.insert (b.end(), t, t + 4); };
    tag ("RIFF"), put32 (b, 36 + data), tag ("WAVE"), tag ("fmt "), put32 (b, 16);
    b.push_back (3), b.push_back (0), b.push_back ((std::uint8_t) ch), b.push_back (0);
    put32 (b, 44100), put32 (b, 44100 * ch * 4);
    b.push_back ((std::uint8_t) (ch * 4)), b.push_back (0), b.push_back (32), b.push_back (0);
    tag ("data"), put32 (b, data);
    for (std::uint32_t i = 0; i < frames; ++i)
        for (std::uint32_t c = 0; c < ch; ++c)
        {
            const auto v = c == 0 ? l[i] : (*r)[i];
            std::uint8_t x[4];
            std::memcpy (x, &v, 4);
            b.insert (b.end(), x, x + 4);
        }
    return b;
}

// Distructor's table index → row (the headings at 0, 20, 27, 38 have none)
int distructorRow (int impulse)
{
    if (impulse >= 1 && impulse <= 19)
        return 20 + impulse - 1;
    if (impulse >= 21 && impulse <= 26)
        return 39 + impulse - 21;
    if (impulse >= 28 && impulse <= 37)
        return 45 + impulse - 28;
    if (impulse >= 39 && impulse <= 58)
        return 55 + impulse - 39;
    return -1;
}
} // namespace

const std::vector<std::uint8_t>& hardcoreCabinet (int cabinet)
{
    static const std::array<std::vector<std::uint8_t>, 21> files = [] {
        std::array<std::vector<std::uint8_t>, 21> f;
        for (int c = 1; c <= 20; ++c)
        {
            const auto& r = rows[c - 1];
            if (r.channels > 1)
            {
                const auto right = speaker (r, 1);
                f[(std::size_t) c] = floatWav (speaker (r, -1), &right);
            }
            else
                f[(std::size_t) c] = floatWav (speaker (r, 0), nullptr);
        }
        return f;
    }();
    static const std::vector<std::uint8_t> none;
    return cabinet >= 1 && cabinet <= 20 ? files[(std::size_t) cabinet] : none;
}

bool distructorImpulse (int impulse, std::vector<float>& left, std::vector<float>& right)
{
    const auto row = distructorRow (impulse);
    if (row < 0)
        return false;
    const auto& r = rows[row];
    left = speaker (r, r.channels > 1 ? -1 : 0);
    right = r.channels > 1 ? speaker (r, 1) : left;
    return true;
}
} // namespace lynx::nativecab
