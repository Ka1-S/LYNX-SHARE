#include "core/NativeKeys.h"

#include <algorithm>
#include <cmath>

#include "core/OggVorbis.h"

namespace lynx::nativekeys
{
namespace mda
{
// the mda ePiano's samples as published (MIT; third_party/mda-epiano/README.md)
#include "../../third_party/mda-epiano/mdaEPianoData.h"
} // namespace mda
namespace vcsl
{
struct UprightPart
{
    int root, layer, offset, size;
};
#include "../../third_party/vcsl-upright/upright.inc"
} // namespace vcsl
} // namespace lynx::nativekeys

namespace lynx::nativekeys
{
namespace
{
constexpr double fs = 44100.0, twoPi = 6.283185307179586476925;
double hz (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }

std::int16_t q16 (double v)
{
    return (std::int16_t) std::clamp (std::lround (v * 32767.0), -32767L, 32767L);
}

// a key's organ tone: `attack` samples, then `loop` samples holding a whole number of cycles of every partial
std::vector<std::int16_t> organTone (int note, int& loopStart)
{
    // drawbars 16' 5⅓' 8' 4' 2⅔' 2' 1⅗' 1⅓' 1' (footage ratios) at a full jazz-like registration
    static constexpr double ratio[9] { 0.5, 1.5, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 8.0 };
    static constexpr double level[9] { 0.55, 0.35, 1.0, 0.6, 0.3, 0.35, 0.12, 0.12, 0.22 };
    const auto f = hz (note);
    // the loop: an even number k of cycles of the key (so the 16' and 5⅓' fit too), about 6000 samples long
    auto k = std::max (2, (int) std::lround (6000.0 * f / fs / 2.0) * 2);
    const auto loop = (int) std::lround (k * fs / f);
    const auto exact = k * fs / loop; // (the key, a few cents at most from the note)
    constexpr int attack = 2205;      // 50 ms
    loopStart = attack;
    const auto n = attack + loop;
    std::vector<double> y ((std::size_t) n);
    std::uint32_t seed = 0x5eed1234u + (std::uint32_t) note;
    double peak = 1e-9;
    for (int i = 0; i < n; ++i)
    {
        const auto t = i / fs;
        double s = 0.0;
        for (int p = 0; p < 9; ++p)
            if (ratio[p] * exact < 16000.0)
                s += level[p] * std::sin (twoPi * ratio[p] * exact * t);
        // the key click: a short decaying noise burst as the contacts close, and the partials coming in over 4 ms
        if (i < attack)
        {
            seed = seed * 1664525u + 1013904223u;
            const auto noise = (double) (std::int32_t) seed / 2147483648.0;
            s = s * std::min (1.0, t / 0.004) + 0.35 * noise * std::exp (-t / 0.003);
        }
        y[(std::size_t) i] = s;
        peak = std::max (peak, std::abs (s));
    }
    const auto gain = 0.7 / peak;
    std::vector<std::int16_t> out ((std::size_t) n);
    for (int i = 0; i < n; ++i)
        out[(std::size_t) i] = q16 (y[(std::size_t) i] * gain);
    return out;
}
} // namespace

bool hasOwn (const std::string& w)
{
    return w == "Rhodes" || w == "Grand Piano" || w == "Roto Organ";
}

bool build (const std::string& w, flkeys::FlKeysTable& t, std::vector<flkeys::FileSamples>& files)
{
    t = {};
    files.clear();
    t.raw = false, t.resample = true, t.sampleRate = 44100.0f, t.velocityFactor = 1.0f, t.releaseHighNotes = false;
    if (w == "Rhodes")
    {
        // mdaEPiano.cpp (the release's constructor and noteOn): one table of 32 kHz samples cut into 11 keygroups × 3
        // velocity layers (above 48 and above 80), each part's start, end and loop length; a voice starts at level 3; every
        // note releases with the same law (FL Keys' "release high notes")
        struct Part { int pos, end, loop; };
        static constexpr Part parts[33] {
            { 0, 8476, 4400 }, { 8477, 16248, 4903 }, { 16249, 34565, 6398 }, { 34566, 41384, 3938 }, { 41385, 45760, 1633 },
            { 45761, 65211, 5245 }, { 65212, 72897, 2937 }, { 72898, 78626, 2203 }, { 78627, 100387, 6368 }, { 100388, 116297, 10452 },
            { 116298, 127661, 5217 }, { 127662, 144113, 3099 }, { 144114, 152863, 4284 }, { 152864, 173107, 3916 }, { 173108, 192734, 2937 },
            { 192735, 204598, 4732 }, { 204599, 218995, 4733 }, { 218996, 233801, 2285 }, { 233802, 248011, 4098 }, { 248012, 265287, 4099 },
            { 265288, 282255, 3609 }, { 282256, 293776, 2446 }, { 293777, 312566, 6278 }, { 312567, 330200, 2283 }, { 330201, 348889, 2689 },
            { 348890, 365675, 4370 }, { 365676, 383661, 5225 }, { 383662, 393372, 2811 }, { 383662, 393372, 2811 }, { 393373, 406045, 4522 },
            { 406046, 414486, 2306 }, { 406046, 414486, 2306 }, { 414487, 422408, 2169 },
        };
        static constexpr int roots[11][2] { { 36, 39 }, { 43, 45 }, { 48, 51 }, { 55, 57 }, { 60, 63 }, { 67, 69 },
                                            { 72, 75 }, { 79, 81 }, { 84, 87 }, { 91, 93 }, { 96, 999 } };
        t.raw = true, t.sampleRate = 32000.0f, t.velocityFactor = 3.0f, t.releaseHighNotes = true;
        t.thresholds = { 0, 48, 80 };
        for (int k = 0; k < 33; ++k)
        {
            flkeys::WtKeygroup g;
            g.root = roots[k / 3][0], g.high = roots[k / 3][1];
            g.pos = parts[k].pos, g.end = parts[k].end, g.loop = parts[k].loop;
            g.posSet = g.endSet = g.loopSet = true;
            t.keygroups.push_back (g);
        }
        flkeys::FileSamples s;
        s.samples.assign (std::begin (mda::epianoData), std::end (mda::epianoData));
        files.push_back (std::move (s));
        t.files.push_back ({});
        return true;
    }
    if (w == "Grand Piano")
    {
        // VCSL's upright: 13 notes (C and G), a soft and a loud layer (above 80), no loop: a voice ends with its sample
        t.velocityFactor = (float) pianoLevel;
        t.thresholds = { 0, 80 };
        const int count = (int) (sizeof (vcsl::uprightParts) / sizeof (vcsl::uprightParts[0]));
        for (int i = 0; i < count; ++i)
        {
            const auto& p = vcsl::uprightParts[i];
            oggvorbis::Decoded d;
            if (! oggvorbis::decode (vcsl::uprightOgg + p.offset, (std::size_t) p.size, d) || d.data.empty())
                return false;
            flkeys::WtKeygroup g;
            const auto next = i + 2 < count ? vcsl::uprightParts[i + 2].root : 999;
            g.root = p.root, g.high = next >= 999 ? 999 : (p.root + next) / 2, g.canLoop = false, g.file = (int) files.size();
            t.keygroups.push_back (g);
            flkeys::FileSamples s;
            s.samples.reserve (d.data[0].size());
            for (const auto v : d.data[0])
                s.samples.push_back ((std::int16_t) std::clamp (std::lround ((double) v * 32767.0), -32767L, 32767L));
            files.push_back (std::move (s));
            t.files.push_back ({});
        }
        return true;
    }
    if (w == "Roto Organ")
    {
        t.velocityFactor = (float) organLevel;
        t.thresholds = { 0 };
        for (int root = 24; root <= 108; root += 6)
        {
            flkeys::WtKeygroup k;
            k.root = root, k.high = root >= 108 ? 127 : root + 2, k.canLoop = true, k.file = (int) files.size();
            t.keygroups.push_back (k);
            flkeys::FileSamples s;
            int loopStart = 0;
            s.samples = organTone (root, loopStart);
            flkeys::WtFile info;
            info.loopStart = loopStart, info.loopEnd = (int) s.samples.size() - 1;
            files.push_back (std::move (s));
            t.files.push_back (info);
        }
        return true;
    }
    return false;
}
} // namespace lynx::nativekeys
