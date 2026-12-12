#pragma once

// Issue #289 (round 190ya, a LYNX extra; FL Studio's Master is stereo): the N-channel Master's layouts, the fold-down to
// stereo, the WAV channel mask of an N-channel export and the 2D VBAP gains of the Surround Panner. JUCE-free.
//
// Layouts (Song::masterChannels), channel k of the Master = index k here:
//   2  Stereo  L R
//   6  5.1     L R C LFE Ls Rs                     (ITU-R BS.775: surrounds at ±110°)
//   8  7.1     L R C LFE Ls Rs Lrs Rrs             (ITU-R BS.2051 system I, 0+7+0: sides ±90°, rears ±135°)
//   12 7.1.4   L R C LFE Ls Rs Lrs Rrs Ltf Rtf Ltr Rtr (a channel bed, BS.2051 system J, 4+7+0; no objects)
// The order is the film / SMPTE one most DAWs and interfaces use (5.1 = the order of the 0.1.33 "Hardware outputs"
// export). Master channel k goes to device output (the Master's first output) + k.
//
// Fold-down (ITU-R BS.775-3, Table 2, the 3/2 → 2/0 downmix):
//   Lo = L + 0.7071 C + 0.7071 Ls
//   Ro = R + 0.7071 C + 0.7071 Rs
// with the LFE left out (BS.775 drops the LFE from a downmix). 7.1 and 7.1.4 extend it the same way: every surround
// and height channel enters its own side at −3 dB (0.7071). No normalisation, as in the standard: a stereo export keeps
// the overs as the stereo export does (32-bit float) or clips them as it does (integer), and the meters show it.
//
// VBAP: Pulkki, "Virtual Sound Source Positioning Using Vector Base Amplitude Panning", JAES 45(6), 1997 — a published
// method in use since 1997 (any patent on it would have lapsed long ago; LYNX implements only the 2D pairwise form of
// the paper over the ear-level ring, with no object metadata or rendering).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>
#include <string>

#include "core/Song.h"

namespace lynx::surround
{
constexpr int maxChannels = 12;
constexpr float minus3dB = 0.70710678f; // ITU-R BS.775: −3 dB

// the layouts the Master offers, in menu order
constexpr std::array<int, 4> layouts { 2, 6, 8, 12 };

inline bool validLayout (int channels) noexcept
{
    return std::find (layouts.begin(), layouts.end(), channels) != layouts.end();
}
// a saved / typed value made safe: anything else is stereo
inline int layoutOf (int channels) noexcept { return validLayout (channels) ? channels : 2; }

// "Stereo", "5.1", "7.1", "7.1.4"
inline const char* layoutName (int channels) noexcept
{
    switch (channels)
    {
        case 6: return "5.1";
        case 8: return "7.1";
        case 12: return "7.1.4";
        default: return "Stereo";
    }
}

// the short name of Master channel k in the layout: "L", "C", "LFE", "Lrs"...
inline const char* channelLabel (int channels, int k) noexcept
{
    static constexpr const char* names[maxChannels] { "L", "R", "C", "LFE", "Ls", "Rs", "Lrs", "Rrs", "Ltf", "Rtf", "Ltr", "Rtr" };
    if (channels <= 2)
        return k == 0 ? "L" : k == 1 ? "R" : "";
    return k >= 0 && k < std::min (channels, maxChannels) ? names[k] : "";
}

inline bool isLfe (int channels, int k) noexcept { return channels >= 6 && k == 3; }

// 0 = left side, 1 = right side, 2 = both (C), −1 = none (LFE)
inline int sideOf (int channels, int k) noexcept
{
    if (channels <= 2)
        return k == 0 ? 0 : k == 1 ? 1 : -1;
    if (k == 2)
        return 2;
    if (k == 3)
        return -1;
    return k & 1; // L Ls Lrs Ltf Ltr are even, their right partners odd
}

// The fold-down's gains of Master channel k into the stereo pair: { into Lo, into Ro } (see the header).
struct FoldGain
{
    float left = 0.0f, right = 0.0f;
};
inline FoldGain foldGain (int channels, int k) noexcept
{
    if (k == 0)
        return { 1.0f, 0.0f };
    if (k == 1)
        return { 0.0f, 1.0f };
    switch (sideOf (channels, k))
    {
        case 0: return { minus3dB, 0.0f };
        case 1: return { 0.0f, minus3dB };
        case 2: return { minus3dB, minus3dB };
        default: return {};
    }
}

// Folds channels 2… of the Master (`extra[c]` = channel c + 2, n samples) into its pair `left` / `right` (in place).
inline void foldInto (int channels, const float* const* extra, float* left, float* right, int n) noexcept
{
    for (int k = 2; k < channels; ++k)
    {
        const auto* x = extra[k - 2];
        const auto g = foldGain (channels, k);
        if (x == nullptr || (g.left == 0.0f && g.right == 0.0f))
            continue;
        if (g.left != 0.0f)
            for (int i = 0; i < n; ++i)
                left[i] += g.left * x[i];
        if (g.right != 0.0f)
            for (int i = 0; i < n; ++i)
                right[i] += g.right * x[i];
    }
}

// --- the N-channel WAV (WAVE_FORMAT_EXTENSIBLE) --------------------------------------------------------------------
// dwChannelMask bits (Microsoft's ksmedia.h SPEAKER_*): a file lists its channels in the order of these bits
namespace speaker
{
constexpr std::uint32_t frontLeft = 0x1, frontRight = 0x2, frontCentre = 0x4, lfe = 0x8, backLeft = 0x10, backRight = 0x20,
                        sideLeft = 0x200, sideRight = 0x400, topFrontLeft = 0x1000, topFrontRight = 0x4000, topBackLeft = 0x8000,
                        topBackRight = 0x20000;
}

// The mask of the layout's file: 5.1 = FL FR FC LFE SL SR (0x60F, Windows' "5.1 surround"); 7.1 = FL FR FC LFE BL BR SL SR
// (0x63F); 7.1.4 = 7.1 + TFL TFR TBL TBR (0x2D63F); stereo = FL FR (3).
inline std::uint32_t channelMask (int channels) noexcept
{
    using namespace speaker;
    switch (channels)
    {
        case 6: return frontLeft | frontRight | frontCentre | lfe | sideLeft | sideRight;
        case 8: return frontLeft | frontRight | frontCentre | lfe | backLeft | backRight | sideLeft | sideRight;
        case 12: return frontLeft | frontRight | frontCentre | lfe | backLeft | backRight | sideLeft | sideRight | topFrontLeft | topFrontRight | topBackLeft | topBackRight;
        default: return frontLeft | frontRight;
    }
}

// The Master channel that goes in the file's channel `fileIndex` (the mask's bit order): the same order except 7.1 /
// 7.1.4, whose rears (Master 7-8, the mask's BL BR) come before the sides (Master 5-6, SL SR).
inline int fileChannelSource (int channels, int fileIndex) noexcept
{
    if ((channels == 8 || channels == 12) && fileIndex >= 4 && fileIndex < 8)
        return fileIndex < 6 ? fileIndex + 2 : fileIndex - 2;
    return fileIndex;
}

// --- the Surround Panner's parameters (EffectKind::surroundPanner, core/SurroundPanner.h) ------------------------------
namespace panner
{
enum Param : int
{
    azimuth, // −180…180° (0.5 = front)
    spread,  // 0…100 %: towards every ring speaker alike
    lfe,     // the LFE send, a gain 0…1 (0 = none)
    level,   // −24…+12 dB (0 dB at 2/3)
    layout,  // < 0.5: 5.1, else 7.1
    sendTo,  // round (v · 1024): 0 = the Master's channels, k = the inserts k, k + 1, … (one per channel, in layout order)
    count
};
constexpr float levelDefault = 24.0f / 36.0f;
inline float azimuthDegrees (float v) noexcept { return std::clamp (v, 0.0f, 1.0f) * 360.0f - 180.0f; }
inline float levelGain (float v) noexcept { return std::pow (10.0f, (std::clamp (v, 0.0f, 1.0f) * 36.0f - 24.0f) / 20.0f); }
inline int layoutChannels (float v) noexcept { return v < 0.5f ? 6 : 8; }
inline int firstInsert (float v) noexcept { return std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * 1024.0f), 0, 1023); }
inline float sendToValue (int insert) noexcept { return (float) std::clamp (insert, 0, 1023) / 1024.0f; }
} // namespace panner

// --- 2D VBAP (the Surround Panner) ----------------------------------------------------------------------------------
// The ear-level speakers of a layout: Master channel and azimuth in degrees (0 = front, positive = right), sorted by
// azimuth around the circle. The LFE and the heights are not on the ring.
struct Ring
{
    int count = 0;
    std::array<int, 8> channel {};
    std::array<float, 8> azimuth {};
};
inline Ring ringOf (int channels) noexcept
{
    Ring r;
    auto add = [&r] (int c, float az) {
        r.channel[(std::size_t) r.count] = c;
        r.azimuth[(std::size_t) r.count] = az;
        ++r.count;
    };
    if (channels >= 8) // Lrs −135, Ls −90, L −30, C 0, R 30, Rs 90, Rrs 135
    {
        add (6, -135.0f), add (4, -90.0f), add (0, -30.0f), add (2, 0.0f);
        add (1, 30.0f), add (5, 90.0f), add (7, 135.0f);
    }
    else if (channels >= 6) // Ls −110, L −30, C 0, R 30, Rs 110
    {
        add (4, -110.0f), add (0, -30.0f), add (2, 0.0f);
        add (1, 30.0f), add (5, 110.0f);
    }
    else
        add (0, -30.0f), add (1, 30.0f);
    return r;
}

// The gains of a source at `azimuth` degrees on the layout's ring (`gains[k]` for Master channel k; the rest 0), as
// Pulkki's 2D VBAP: the pair of adjacent speakers around the source, g = p · L⁻¹, normalised to constant power
// (g1² + g2² = 1). A pair wider than 180° (stereo's back) can't be inverted: there the source crosses the gap with a
// constant-power (sine / cosine) fade between the two. `spread` 0…1 blends towards every ring speaker at the same level
// (1/√M), then the result is normalised to constant power again.
inline void vbapGains (int channels, float azimuth, float spread, std::array<float, maxChannels>& gains) noexcept
{
    gains.fill (0.0f);
    const auto ring = ringOf (channels);
    if (ring.count < 2)
        return;
    constexpr float pi = 3.14159265358979f;
    auto wrap = [] (float a) {
        a = std::fmod (a + 180.0f, 360.0f);
        if (a < 0.0f)
            a += 360.0f;
        return a - 180.0f;
    };
    const auto az = wrap (azimuth);
    // the pair: speaker i and i + 1 (around the circle) whose arc holds the source
    int a = ring.count - 1, b = 0;
    for (int i = 0; i + 1 < ring.count; ++i)
        if (az >= ring.azimuth[(std::size_t) i] && az <= ring.azimuth[(std::size_t) i + 1])
        {
            a = i;
            b = i + 1;
            break;
        }
    const auto azA = ring.azimuth[(std::size_t) a];
    auto azB = ring.azimuth[(std::size_t) b];
    auto src = az;
    if (b == 0) // the arc across ±180: unwrap it
    {
        azB += 360.0f;
        if (src < azA)
            src += 360.0f;
    }
    float ga = 0.0f, gb = 0.0f;
    const auto width = azB - azA;
    if (width >= 179.0f) // too wide to invert: a constant-power fade across the gap
    {
        const auto t = std::clamp ((src - azA) / width, 0.0f, 1.0f);
        ga = std::cos (0.5f * pi * t);
        gb = std::sin (0.5f * pi * t);
    }
    else
    {
        // p = g_a l_a + g_b l_b with unit vectors l = (sin az, cos az): solve the 2×2 system
        const auto rad = pi / 180.0f;
        const auto ax = std::sin (azA * rad), ay = std::cos (azA * rad);
        const auto bx = std::sin (azB * rad), by = std::cos (azB * rad);
        const auto px = std::sin (src * rad), py = std::cos (src * rad);
        const auto det = ax * by - bx * ay;
        ga = (px * by - bx * py) / det;
        gb = (ax * py - px * ay) / det;
        ga = std::max (0.0f, ga);
        gb = std::max (0.0f, gb);
        const auto norm = std::sqrt (ga * ga + gb * gb);
        if (norm > 0.0f)
            ga /= norm, gb /= norm;
    }
    gains[(std::size_t) ring.channel[(std::size_t) a]] = ga;
    gains[(std::size_t) ring.channel[(std::size_t) b]] += gb;

    const auto s = std::clamp (spread, 0.0f, 1.0f);
    if (s > 0.0f)
    {
        const auto even = 1.0f / std::sqrt ((float) ring.count);
        float power = 0.0f;
        for (int i = 0; i < ring.count; ++i)
        {
            auto& g = gains[(std::size_t) ring.channel[(std::size_t) i]];
            g = (1.0f - s) * g + s * even;
            power += g * g;
        }
        if (power > 0.0f)
        {
            const auto k = 1.0f / std::sqrt (power);
            for (auto& g : gains)
                g *= k;
        }
    }
}
} // namespace lynx::surround

namespace lynx
{
// Where insert `track`'s route to the Master lands (MixerTrack::masterChannel): { first Master channel, mode }, or
// { −1, … }: in the Master's own pair, as always (also a stereo route to channels 1-2, which is the same thing, and a
// channel the layout lacks).
inline std::pair<int, OutputMode> masterBedRoute (const MixerTrack& track, int masterChannels) noexcept
{
    const auto k = track.masterChannel;
    if (k < 0 || (k == 0 && track.masterMode == OutputMode::stereo))
        return { -1, OutputMode::stereo };
    const auto last = track.masterMode == OutputMode::stereo ? k + 1 : k;
    if (last >= surround::layoutOf (masterChannels))
        return { -1, OutputMode::stereo };
    return { k, track.masterMode };
}

namespace surround
{
// The colour the 5.1 / 7.1 helper gives Master channel k's insert: the fronts, the centre, the LFE, the surrounds, the rears
// and the heights each their own (0xFFRRGGBB)
inline std::uint32_t bedColour (int channels, int k) noexcept
{
    if (k <= 1)
        return 0xFF4F8EDCu; // L R
    if (k == 2)
        return 0xFF3FB6A8u; // C
    if (isLfe (channels, k))
        return 0xFFD9534Fu; // LFE
    if (k <= 5)
        return 0xFFE0A030u; // Ls Rs
    if (k <= 7)
        return 0xFFB070D0u; // Lrs Rrs
    return 0xFF8AB548u;     // the heights
}

// The 5.1 / 7.1 helper (MixerTrack::masterChannel): `inserts` (in order, at most `channels`) go to the Master's channels
// 1, 2, … alone (their mono sum), named after the speaker and coloured by group; their route to the Master is switched
// on. The Master takes the layout when it has fewer channels; a VCA "<layout> bed" holding them is added when no VCA
// already has exactly these members. Returns how many inserts were set.
inline int setupBed (Song& song, const std::vector<int>& inserts, int channels)
{
    channels = layoutOf (channels);
    if (channels <= 2)
        return 0;
    if (layoutOf (song.masterChannels) < channels)
        song.masterChannels = channels;
    std::vector<int> members;
    auto k = 0;
    for (const auto t : inserts)
    {
        if (k >= channels)
            break;
        if (t <= 0 || t >= (int) song.mixer.size() || std::find (members.begin(), members.end(), t) != members.end())
            continue;
        auto& track = song.mixer[(std::size_t) t];
        track.masterChannel = k;
        track.masterMode = OutputMode::monoSum;
        track.toMaster = true;
        track.name = channelLabel (channels, k);
        track.colour = bedColour (channels, k);
        members.push_back (t);
        ++k;
    }
    if (members.size() > 1)
    {
        auto sorted = members;
        std::sort (sorted.begin(), sorted.end());
        const auto known = std::any_of (song.vcas.begin(), song.vcas.end(), [&sorted] (const Vca& v) { return v.members == sorted; });
        if (! known)
        {
            Vca vca;
            vca.name = std::string (layoutName (channels)) + " bed";
            vca.members = sorted;
            vca.colour = bedColour (channels, 0);
            song.vcas.push_back (std::move (vca));
        }
    }
    return k;
}
} // namespace surround
} // namespace lynx
