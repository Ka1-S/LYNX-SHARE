#pragma once

#include <array>
#include <cctype>
#include <string>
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
// (".opus", ".weba", ".mka": Ogg Opus and WebM / Matroska audio, LYNX's own reader on every OS, engine/OpusFormat; round
// 190xc. A ".webm" / ".mkv" with no video track counts as a sample too: SampleLibrary::isSampleFile looks inside)
inline constexpr std::array<std::string_view, 14> sampleFileExtensions { "wav", "aif", "aiff", "flac", "ogg", "mp3", "wv", "speech", "ncw", "m4a", "aac", "opus", "weba", "mka" };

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

// The same list as a file chooser's wildcard ("*.wav;*.aif;..."), so every "load a sample" dialog offers what the Browser lists
// (round 190vh, issue #375 follow-up: the Browser and several lists kept their own copies without m4a / aac)
inline std::string sampleFileWildcard()
{
    std::string out;
    for (const auto known : sampleFileExtensions)
    {
        if (! out.empty())
            out += ';';
        out += "*.";
        out += known;
    }
    return out;
}

// The same list as the ";"-separated form juce::File::hasFileExtension takes ("wav;aif;...")
inline std::string sampleFileExtensionList()
{
    std::string out;
    for (const auto known : sampleFileExtensions)
    {
        if (! out.empty())
            out += ';';
        out += known;
    }
    return out;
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

// --- Round 190yw (audit G-audioDecode:6.0 "MP3 plays 2257 samples late vs gapless decoders") -------------------------
// An MP3 sample decodes with FL Studio's timing (core/Mp3Decoder.h Timing::flStudio: the Xing/Info frame as a frame of
// silence and the encoder's delay kept), so FL projects sound where they did in FL. A channel with ChannelDef::mp3Gapless
// (a LYNX extra; saved only when set) plays the gapless decode instead (Timing::gapless: the LAME/Lavc header's delay and
// padding removed, as LAME's decoder, mpg123, ffmpeg, Live and REAPER play it). The sample library tells the two apart by
// the name it is asked for: the file's path, or the path with gaplessMp3Suffix ("C:\x\a.mp3|mp3-gapless"; '|' is in no
// Windows file name), so each decode has its own cache entry, stretched copies and disk-cache file.
inline constexpr std::string_view gaplessMp3Suffix = "|mp3-gapless";

// `path` ends in .mp3 / .mp2 / .mpga (any case): the files the MP3 reader (engine/Mp3Format) takes by extension
inline bool isMp3Path (std::string_view path)
{
    const auto dot = path.find_last_of ('.');
    if (dot == std::string_view::npos || path.find_first_of ("/\\", dot) != std::string_view::npos)
        return false;
    auto ext = path.substr (dot + 1);
    auto is = [ext] (std::string_view known) {
        if (known.size() != ext.size())
            return false;
        for (std::size_t i = 0; i < known.size(); ++i)
            if (std::tolower ((unsigned char) ext[i]) != known[i])
                return false;
        return true;
    };
    return is ("mp3") || is ("mp2") || is ("mpga");
}

// the name a sample is loaded by: `path` itself, or (an MP3 played gapless) path + gaplessMp3Suffix
inline std::string samplePlayKey (const std::string& path, bool mp3Gapless)
{
    return mp3Gapless && ! path.empty() && isMp3Path (path) ? path + std::string (gaplessMp3Suffix) : path;
}

// a name from samplePlayKey asks for the gapless decode
inline bool isGaplessMp3Key (std::string_view key)
{
    return key.size() > gaplessMp3Suffix.size() && key.substr (key.size() - gaplessMp3Suffix.size()) == gaplessMp3Suffix;
}

// the file of a name from samplePlayKey (the name itself when it has no suffix)
inline std::string_view samplePathOfKey (std::string_view key)
{
    return isGaplessMp3Key (key) ? key.substr (0, key.size() - gaplessMp3Suffix.size()) : key;
}
} // namespace lynx
