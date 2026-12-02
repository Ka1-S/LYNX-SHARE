#pragma once

#include <array>
#include <cctype>
#include <string_view>

namespace lynx
{
// The audio files LYNX loads as samples, by extension: wav, aif(f), flac, ogg, mp3, FL's WavPack (.wv, FL's own
// sample packs) and FL's speech files (.speech: spoken by LYNX's speech synthesizer, core/Speech.h, like FL's sample
// loader speaks them; round 168b). Every drop target (Channel Rack, Playlist, Newtone...) and the Browser ask this through
// SampleLibrary::isSampleFile, so they all take what the Browser lists (round 165q: the Channel Rack ignored the .wv
// pack samples dropped from the Browser).
// (".ncw": Kontakt's lossless compressed WAV, engine/NcwFormat.h; round 190ii, issue #149)
// (".m4a" / ".aac": AAC in MPEG-4 or ADTS, and Apple Lossless in .m4a; round 190ud, issue #375. LYNX has no decoder of its
// own for them: macOS reads them with the system's Core Audio, Windows with Media Foundation, Linux with the ffmpeg the
// user installed; ui/VideoMedia isCompressedSoundFile, engine/SampleLibrary)
inline constexpr std::array<std::string_view, 11> sampleFileExtensions { "wav", "aif", "aiff", "flac", "ogg", "mp3", "wv", "speech", "ncw", "m4a", "aac" };

// `extension` (with or without its dot, any case) is one the system's decoder reads for the sample library (M4A / AAC)
inline bool isSystemDecodedExtension (std::string_view extension)
{
    if (! extension.empty() && extension.front() == '.')
        extension.remove_prefix (1);
    auto is = [extension] (std::string_view known) {
        if (known.size() != extension.size())
            return false;
        for (std::size_t i = 0; i < known.size(); ++i)
            if (std::tolower ((unsigned char) extension[i]) != known[i])
                return false;
        return true;
    };
    return is ("m4a") || is ("aac");
}

// `extension` with or without its leading dot, in any case ("WAV", ".wv").
inline bool isSampleExtension (std::string_view extension)
{
    if (! extension.empty() && extension.front() == '.')
        extension.remove_prefix (1);

    for (const auto known : sampleFileExtensions)
    {
        if (known.size() != extension.size())
            continue;
        bool same = true;
        for (std::size_t i = 0; i < known.size() && same; ++i)
            same = std::tolower ((unsigned char) extension[i]) == known[i];
        if (same)
            return true;
    }
    return false;
}
} // namespace lynx
