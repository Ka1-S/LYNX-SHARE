#pragma once

// Issue #579 (round 193c): the picture of an exported mix. The export plays sections of the song one after another (the
// whole song, a selection, what the Start and skip markers leave, all of it several times, silence before it), so the video
// under it is made from the same sections: what the video window shows at each of their moments, cut and placed where the mix
// has them. Upper video track first, muted tracks out, black where there is no clip. No JUCE here; engine/VideoWriter turns
// the result into a file, tests/VideoExport193cTests.inc.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/ExportOptions.h"
#include "core/VideoTrack.h"

namespace lynx::videoexport
{
// A stretch of the song the file plays: from song second `song` on, `length` seconds long, heard `at` seconds into the file
struct Section
{
    double song = 0.0, length = 0.0, at = 0.0;
};

// The sections an export with these options plays, in the file's order. `delay`: what the file has before the music (the
// silence at the start, a latency that is not trimmed), seconds. Empty for a single pattern, which has no place in the song.
std::vector<Section> sections (const Song& song, const exportopts::Options& o, double delay);
// The same as spans of ticks, one pass (exportopts::makeRenderSong's own rules)
std::vector<std::pair<std::int64_t, std::int64_t>> spans (const Song& song, const exportopts::Options& o);

// How long the video is: as long as the mix (`audio` seconds) and, when the whole song is exported, on to the end of the last
// clip that is shown. A selection or an =END marker ends it where it ends the mix.
double length (const Song& song, const exportopts::Options& o, const std::vector<Section>& played, double audio);

// A part of the video: `path` from its second `from` on, or black (no path)
struct Part
{
    std::string path;
    double from = 0.0, at = 0.0, length = 0.0;
    double duration = 0.0; // the file's own length as the clip knows it (0 = unknown)
};
// The parts from 0 to `total` with nothing left out; the last section goes on to `total` (the mix's tail)
std::vector<Part> picture (const std::vector<VideoTrack>& tracks, const std::vector<Section>& played, double total);

// Whether the picture is one file from its start: it is copied as it is then, without encoding it again
bool copies (const std::vector<Part>& parts, double fps);

// The parts on the video's frame grid: `frames` frames, the first one showing the file's second `from`
struct Shot
{
    std::string path;
    double from = 0.0;
    std::int64_t frames = 0;
};
std::vector<Shot> shots (const std::vector<Part>& parts, double total, double fps);

// A picture of `w` x `h` inside `W` x `H`: its size there and where it goes (the rest is black). Sizes are even; a picture
// that only misses by its odd line or by rounding fills the frame.
struct Fit
{
    int width = 0, height = 0, x = 0, y = 0;
};
Fit fit (int w, int h, int W, int H) noexcept;

// For the Export window: whether a video clip is shown anywhere in what these options export, and whether anything there
// makes a sound (a clip that is not muted; an automation clip makes none)
bool showsVideo (const Song& song, const exportopts::Options& o);
bool hasMusic (const Song& song, const exportopts::Options& o);
} // namespace lynx::videoexport
