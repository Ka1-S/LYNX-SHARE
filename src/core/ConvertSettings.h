#pragma once

// Round 193c (issue #548): the choices of Tools › Convert audio files..., LYNX's own batch converter: many audio files
// in, one format out, without a project. No JUCE here; the reading, the sound and the writing are engine/AudioConvert.*,
// the window ui/ConvertWindow.*.

#include <string>

#include "core/ExportOptions.h"

namespace lynx::convert
{
// What happens when the new file's name is taken. There is no "replace": a conversion never overwrites a file.
enum class Taken : int
{
    number, // "Kick 01 (2).flac"
    skip    // the file is left out, and the list says so
};

enum class Level : int
{
    off,
    peak,    // the loudest peak goes to levelDb (dBFS)
    loudness // the integrated loudness goes to levelDb (LUFS), at most as far as the true peak stays under -1 dBTP
};

struct Settings
{
    // the format and its quality, as the Export window's: format, mp3Kbps / mp3Vbr, oggKbps, flacLevel, aacKbps, dither.
    // Its bit depths and sample rate are not read: `bits` and `rate` below say them, 0 = as each source file.
    // Dither is on here (it only touches files that lose bits or whose sound is changed).
    exportopts::Options out = [] {
        exportopts::Options o;
        o.dither = exportopts::DitherMode::tpdf;
        return o;
    }();
    int bits = 0;     // WAV 16 / 24 / 32 (float), FLAC and AIFF 16 / 24; 0 = as the source
    int rate = 0;     // Hz; 0 = as the source
    int channels = 0; // 0 = as the source, 1 = mono, 2 = stereo

    bool besideSource = true; // the new file next to its source; false = into `folder`
    std::string folder;
    bool keepFolders = true;  // with `folder`: the added folder's subfolders are made there too
    bool subfolders = true;   // an added folder brings its subfolders' files
    std::string name = "$name";
    Taken taken = Taken::number;

    Level level = Level::off;
    double levelDb = -1.0;
    double trimDb = 0.0;  // < 0: silence at both ends below this peak level is left out; 0 = off
    double fadeMs = 0.0;  // a fade in and a fade out this long; 0 = off
    bool details = true;  // tags, markers and loops go along where the new format can hold them

    bool operator== (const Settings&) const = default;
};
} // namespace lynx::convert
