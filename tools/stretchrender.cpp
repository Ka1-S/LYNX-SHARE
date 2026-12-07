// stretchrender (round 190wi, audit 0.1.35 Wave 0, protocol E.md §5): one audio file through one of LYNX's warp modes
// at a stretch ratio (and a transposition where the mode bakes one), offline, as core/TimeStretch renders a sampler's
// or an audio clip's stretch. The LYNX side of scripts/audit/audit-stretch.py (LSD, onset smearing, pitch error, ViSQOL).
//
//   stretchrender --list
//   stretchrender <in.wav> <out.wav> --mode <general|transients|mono|beats|tones|texture|complex|complexpro>
//                 --ratio <output length / input length> [--pitch <semitones>] [--law classic|measured]
//                 [--beatslaw classic|measured|pitchaware] [--preserve 0-6] [--grain <ms>] [--flux <0-100>]
//                 [--sourcebeats <beats>]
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
    int preserve = -1;
    std::string law, beatsLaw;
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
    const auto t0 = std::chrono::steady_clock::now();
    const auto result = timeStretch (*input, ratio, mode->method, pitch, options);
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
      << ",\"frames_out\":" << result->left.size() << ",\"length_error_frames\":" << ((double) result->left.size() - expected) << ",\"ms\":" << ms << "}\n";
    std::printf ("stretchrender: %s x%.4f %+.2f st: %zu -> %zu frames (%.1f ms) -> %s\n", mode->name, ratio, pitch, input->left.size(), result->left.size(), ms,
                 out.c_str());
    return 0;
}
