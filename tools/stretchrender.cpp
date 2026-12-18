// stretchrender (round 190wi, audit 0.1.35 Wave 0, protocol E.md §5): one audio file through one of LYNX's warp modes
// at a stretch ratio (and a transposition where the mode bakes one), offline, as core/TimeStretch renders a sampler's
// or an audio clip's stretch. The LYNX side of scripts/audit/audit-stretch.py (LSD, onset smearing, pitch error, ViSQOL).
//
//   stretchrender --list
//   stretchrender <in.wav> <out.wav> --mode <general|transients|mono|beats|tones|texture|complex|complexpro>
//                 --ratio <output length / input length> [--pitch <semitones>] [--law classic|measured]
//                 [--beatslaw classic|measured|pitchaware] [--preserve 0-6] [--grain <ms>] [--flux <0-100>]
//                 [--sourcebeats <beats>] [--formants <0-100>] [--envelope <8-256>] [--transients] [--rev <channel engine revision>]
//                 [--realtime] [--map <in s>:<out s>,<in s>:<out s>,...] [--beatsloop 0-2] [--beatsenv 0-100]
// Round 190zq-C: --formants / --envelope = Complex Pro's Formants / Envelope; --transients = Complex / Complex Pro's Transients
// switch; --rev = the channel's engine revision, passed through stretchOptionsOf as the app does; --realtime = a
// transposition (--pitch) the way a keep-pitch sampler plays it (the modes that do not bake one: General, Drums, Vocal, Tones,
// Complex): the offline stretch at --ratio, then the voice's real-time pitch shifter (VoicePitchShifter), block by block
// (128 frames) as Instruments.cpp's readShifted feeds it: primed with primeLength (factor) frames, then each block takes the
// source frames owed (128 / factor). The source is read `factor` times faster through a 32-point Kaiser-windowed sinc
// (the app reads it with the channel's interpolation; the export's default is 32-point sinc).
// Round 191a-A: --map = a warp map (input seconds : output seconds, at least 3 points) rendered by timeStretchMapped, as a
// clip with warp markers (--ratio is then ignored; the output's length is the map's); --beatsloop / --beatsenv = Beats'
// Transient Loop Mode (0 off, 1 forward, 2 back and forth) and Transient Envelope.
// Output: 32-bit float WAV at the input's rate (stereo when the input is), and "<out>.json" with mode, ratio, pitch,
// law, frames in / out, the render's wall time (ms) and the length error (output frames vs ratio × input frames).
// Build: CMake target `stretchrender` (LYNX_BUILD_TOOLS).

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#include "WavReader.h"
#include "core/TimeStretch.h"

namespace
{
using namespace lynx;

struct Mode
{
    const char* name;
    StretchMethod method;
    bool pro;
};
constexpr Mode modes[] = {
    { "general", StretchMethod::general, false }, { "transients", StretchMethod::transients, false }, { "mono", StretchMethod::mono, false },
    { "beats", StretchMethod::beats, false },     { "tones", StretchMethod::tones, false },           { "texture", StretchMethod::texture, false },
    { "complex", StretchMethod::complex, false }, { "complexpro", StretchMethod::complex, true },
};

void writeWav (const std::string& path, const SampleData& s)
{
    const auto stereo = ! s.right.empty();
    const auto ch = stereo ? 2u : 1u;
    const auto frames = (std::uint32_t) s.left.size();
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (std::uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (std::uint16_t v) { f.write ((const char*) &v, 2); };
    const auto bytes = frames * 4u * ch;
    f.write ("RIFF", 4);
    u32 (36 + bytes);
    f.write ("WAVEfmt ", 8);
    u32 (16);
    u16 (3);
    u16 ((std::uint16_t) ch);
    u32 ((std::uint32_t) s.sampleRate);
    u32 ((std::uint32_t) s.sampleRate * 4u * ch);
    u16 ((std::uint16_t) (4u * ch));
    u16 (32);
    f.write ("data", 4);
    u32 (bytes);
    for (std::uint32_t i = 0; i < frames; ++i)
    {
        f.write ((const char*) &s.left[i], 4);
        if (stereo)
            f.write ((const char*) &s.right[i], 4);
    }
}

// --realtime: `stretched` transposed by `semitones` through the voice pitch shifter, as a sampler voice plays it
std::shared_ptr<SampleData> realtimeShift (const SampleData& stretched, double semitones, StretchMethod method)
{
    const auto factor = std::clamp (std::exp2 (semitones / 12.0), VoicePitchShifter::minFactor, VoicePitchShifter::maxFactor);
    const auto frames = (long) stretched.left.size();
    const auto stereo = ! stretched.right.empty();
    const auto& L = stretched.left;
    const auto& R = stereo ? stretched.right : stretched.left;
    // the source read `factor` times faster: 32-point Kaiser-windowed sinc, cut-off lowered above unity
    constexpr int taps = 32, half = taps / 2;
    const auto cut = std::min (1.0, 1.0 / factor);
    const auto i0 = [] (double v) {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 30; ++k)
        {
            term *= (v / (2.0 * k)) * (v / (2.0 * k));
            sum += term;
        }
        return sum;
    };
    std::vector<double> table (4097); // Kaiser (beta 8) over |x| = 0..1, linearly interpolated
    for (std::size_t i = 0; i < table.size(); ++i)
    {
        const auto x = (double) i / 4096.0;
        table[i] = i0 (8.0 * std::sqrt (std::max (0.0, 1.0 - x * x))) / i0 (8.0);
    }
    const auto kaiser = [&table] (double x) {
        const auto u = std::min (1.0, std::abs (x)) * 4096.0;
        const auto i = std::min ((std::size_t) u, (std::size_t) 4095);
        return table[i] + (table[i + 1] - table[i]) * (u - (double) i);
    };
    double pos = 0.0;
    const auto read = [&] (float& l, float& r) {
        const auto base = (long) std::floor (pos);
        const auto frac = pos - (double) base;
        double sl = 0.0, sr = 0.0, norm = 0.0;
        for (int k = -half + 1; k <= half; ++k)
        {
            const auto x = (double) k - frac;
            const auto arg = 3.141592653589793 * x * cut;
            const auto w = (std::abs (x) < 1e-12 ? 1.0 : std::sin (arg) / arg) * kaiser (x / (double) half);
            norm += w;
            const auto at = base + k;
            if (at >= 0 && at < frames)
            {
                sl += w * L[(std::size_t) at];
                sr += w * R[(std::size_t) at];
            }
        }
        l = (float) (norm != 0.0 ? sl / norm : 0.0);
        r = (float) (norm != 0.0 ? sr / norm : 0.0);
        pos += factor;
    };
    VoicePitchShifter shifter;
    shifter.allocate (stretched.sampleRate, method);
    const auto prime = shifter.primeLength (factor);
    std::vector<float> pl ((std::size_t) prime), pr ((std::size_t) prime);
    for (int i = 0; i < prime; ++i)
        read (pl[(std::size_t) i], pr[(std::size_t) i]);
    shifter.start (pl.data(), pr.data(), prime);
    constexpr int block = 128;
    std::vector<float> inL (block * 4 + 2), inR (block * 4 + 2), outL (block), outR (block);
    auto out = std::make_shared<SampleData>();
    out->sampleRate = stretched.sampleRate;
    out->left.reserve ((std::size_t) frames);
    if (stereo)
        out->right.reserve ((std::size_t) frames);
    double owed = 0.0;
    for (long done = 0; done < frames; done += block)
    {
        owed += block / factor;
        const auto n = std::clamp ((int) owed, 0, (int) inL.size());
        owed -= n;
        for (int i = 0; i < n; ++i)
            read (inL[(std::size_t) i], inR[(std::size_t) i]);
        shifter.process (inL.data(), inR.data(), n, outL.data(), outR.data(), block);
        for (int i = 0; i < block && done + i < frames; ++i)
        {
            out->left.push_back (outL[(std::size_t) i]);
            if (stereo)
                out->right.push_back (outR[(std::size_t) i]);
        }
    }
    return out;
}

int usage()
{
    std::fprintf (stderr, "usage: stretchrender --list\n"
                          "       stretchrender <in.wav> <out.wav> --mode <name> --ratio <r> [--pitch <st>] [--law classic|measured]\n"
                          "                     [--beatslaw classic|measured|pitchaware] [--preserve 0-6] [--grain <ms>] [--flux <0-100>] [--sourcebeats <b>]\n");
    return 2;
}
} // namespace

int main (int argc, char** argv)
{
    std::string in, out, modeName = "general";
    double ratio = 1.0, pitch = 0.0, grain = -1.0, flux = -1.0, sourceBeats = 0.0;
    int preserve = -1, rev = 0;
    double formants = -1.0, envelope = -1.0;
    bool transients = false, realtime = false;
    std::string law, beatsLaw, mapText;
    int beatsLoop = -1;
    double beatsEnv = -1.0;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&] { return i + 1 < argc ? std::string (argv[++i]) : std::string(); };
        if (a == "--list")
        {
            for (const auto& m : modes)
                std::printf ("%s\t%d%s\n", m.name, (int) m.method, m.pro ? "\t(Complex Pro: complex + formants, warpLaw measured)" : "");
            return 0;
        }
        if (a == "--mode")
            modeName = next();
        else if (a == "--ratio")
            ratio = std::atof (next().c_str());
        else if (a == "--pitch")
            pitch = std::atof (next().c_str());
        else if (a == "--law")
            law = next();
        else if (a == "--beatslaw")
            beatsLaw = next();
        else if (a == "--preserve")
            preserve = std::atoi (next().c_str());
        else if (a == "--grain")
            grain = std::atof (next().c_str());
        else if (a == "--flux")
            flux = std::atof (next().c_str());
        else if (a == "--sourcebeats")
            sourceBeats = std::atof (next().c_str());
        else if (a == "--formants")
            formants = std::atof (next().c_str());
        else if (a == "--envelope")
            envelope = std::atof (next().c_str());
        else if (a == "--transients")
            transients = true;
        else if (a == "--rev")
            rev = std::atoi (next().c_str());
        else if (a == "--realtime")
            realtime = true;
        else if (a == "--map")
            mapText = next();
        else if (a == "--beatsloop")
            beatsLoop = std::atoi (next().c_str());
        else if (a == "--beatsenv")
            beatsEnv = std::atof (next().c_str());
        else if (a == "-h" || a == "--help")
            return usage();
        else if (in.empty())
            in = a;
        else
            out = a;
    }
    if (in.empty() || out.empty() || ratio <= 0.0)
        return usage();
    const Mode* mode = nullptr;
    for (const auto& m : modes)
        if (modeName == m.name)
            mode = &m;
    if (mode == nullptr)
    {
        std::fprintf (stderr, "stretchrender: no mode '%s' (stretchrender --list)\n", modeName.c_str());
        return 2;
    }
    const auto input = tools::readWav (in);
    if (input == nullptr || input->left.empty())
    {
        std::fprintf (stderr, "stretchrender: cannot read %s\n", in.c_str());
        return 3;
    }
    StretchOptions options;
    options.sourceBeats = sourceBeats;
    options.modes.complexPro = mode->pro;
    if (law == "classic")
        options.modes.warpLaw = WarpModeSettings::warpLawClassic;
    else if (law == "measured")
        options.modes.warpLaw = WarpModeSettings::warpLawMeasured;
    if (beatsLaw == "classic")
        options.modes.beatsLaw = WarpModeSettings::beatsLawClassic;
    else if (beatsLaw == "measured")
        options.modes.beatsLaw = WarpModeSettings::beatsLawMeasured;
    else if (beatsLaw == "pitchaware")
        options.modes.beatsLaw = WarpModeSettings::beatsLawPitchAware;
    if (preserve >= 0)
        options.modes.beatsPreserve = (std::uint8_t) std::clamp (preserve, 0, 6);
    if (grain > 0.0)
    {
        options.modes.tonesGrain = (float) grain;
        options.modes.textureGrain = (float) grain;
    }
    if (flux >= 0.0)
        options.modes.textureFlux = (float) flux;
    if (formants >= 0.0)
        options.modes.proFormants = (float) formants;
    if (envelope > 0.0)
        options.modes.proEnvelope = (float) envelope;
    options.modes.complexTransients = transients;
    if (beatsLoop >= 0)
        options.modes.beatsLoop = (std::uint8_t) std::clamp (beatsLoop, 0, 2);
    if (beatsEnv >= 0.0)
        options.modes.beatsEnvelope = (float) std::clamp (beatsEnv, 0.0, 100.0);
    StretchMap map;
    for (std::size_t from = 0; ! mapText.empty() && from < mapText.size();)
    {
        const auto comma = std::min (mapText.find (',', from), mapText.size());
        const auto item = mapText.substr (from, comma - from);
        const auto colon = item.find (':');
        if (colon != std::string::npos)
            map.emplace_back (std::atof (item.substr (0, colon).c_str()) * input->sampleRate, std::atof (item.substr (colon + 1).c_str()) * input->sampleRate);
        from = comma + 1;
    }
    if (! mapText.empty() && (map.size() < 3 || realtime))
    {
        std::fprintf (stderr, "stretchrender: --map needs at least 3 points (and no --realtime)\n");
        return 2;
    }
    if (map.size() >= 3)
        ratio = (map.back().second - map.front().second) / std::max (1e-9, map.back().first - map.front().first);
    {
        // (the channel's revision as the app passes it: core/TimeStretch stretchOptionsOf)
        SamplerSettings sampler;
        sampler.warpModes = options.modes;
        const auto o = stretchOptionsOf (sampler, rev);
        options.flSliceMode = o.flSliceMode;
        options.engineRev = o.engineRev;
    }
    if (realtime && stretchBakesPitch (mode->method, options.modes))
    {
        std::fprintf (stderr, "stretchrender: --realtime is for the modes that do not bake a transposition\n");
        return 2;
    }
    const auto t0 = std::chrono::steady_clock::now();
    auto result = map.size() >= 3 ? timeStretchMapped (*input, map, mode->method, pitch, options)
                                  : timeStretch (*input, ratio, mode->method, realtime ? 0.0 : pitch, options);
    if (realtime && result != nullptr && pitch != 0.0)
        result = realtimeShift (*result, pitch, mode->method);
    const auto ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    if (result == nullptr || result->left.empty())
    {
        std::fprintf (stderr, "stretchrender: the stretch returned nothing\n");
        return 4;
    }
    writeWav (out, *result);
    const auto expected = ratio * (double) input->left.size();
    std::ofstream j (out.substr (0, out.find_last_of ('.')) + ".json");
    j << "{\"mode\":\"" << mode->name << "\",\"method\":" << (int) mode->method << ",\"ratio\":" << ratio << ",\"pitch\":" << pitch
      << ",\"warp_law\":" << (int) options.modes.warpLaw << ",\"beats_law\":" << (int) options.modes.beatsLaw << ",\"bakes_pitch\":"
      << (stretchBakesPitch (mode->method, options.modes) ? "true" : "false") << ",\"rate\":" << input->sampleRate << ",\"frames_in\":" << input->left.size()
      << ",\"frames_out\":" << result->left.size() << ",\"rev\":" << rev << ",\"realtime\":" << (realtime ? "true" : "false") << ",\"length_error_frames\":" << ((double) result->left.size() - expected) << ",\"ms\":" << ms << "}\n";
    std::printf ("stretchrender: %s x%.4f %+.2f st: %zu -> %zu frames (%.1f ms) -> %s\n", mode->name, ratio, pitch, input->left.size(), result->left.size(), ms,
                 out.c_str());
    return 0;
}
