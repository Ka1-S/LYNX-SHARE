#pragma once

// Round 190zb_c (audit G-audioDecode:6.0:bc876b): the LYNX extra "Gapless MP3 (trim encoder delay)". Round 190yw built
// the gapless decode (core/Mp3Decoder.h Timing::gapless) and the channel flag (ChannelDef::mp3Gapless, core/SampleFiles.h
// samplePlayKey); this sets the flag on the MP3 samples added in LYNX while the extra is on. Off by default: FL Studio
// plays an MP3 with its encoder delay and Xing frame (2257 samples later at 44.1 kHz), and a project made with the extra
// on plays its MP3s earlier than FL would. Projects opened from disk (.lynx, .flp, .als) are never touched: the one hook
// is AudioEngine::editSong, the funnel of every edit made in LYNX (Browser drops, rack / Playlist drops, Replace, the
// sampler's Open...).
//
// How "added" is told: the MP3 sample paths in the song before the edit; a channel whose sample after the edit is an MP3
// path that was not among them got it in this edit. Moving, cloning or reordering channels adds no new path, so nothing
// existing changes timing. No JUCE.

#include <set>
#include <string>

#include "core/SampleFiles.h"
#include "core/Song.h"

namespace lynx::gaplessmp3
{
inline bool newSamples = false; // the extra (ui-options.txt "mp3GaplessNew", written only when on)

// The MP3 sample paths of the song (empty when the extra is off: nothing to compare, nothing done)
inline std::set<std::string> snapshot (const Song& song, bool on = newSamples)
{
    std::set<std::string> paths;
    if (! on)
        return paths;
    for (const auto& c : song.channels)
        if (! c.samplePath.empty() && isMp3Path (c.samplePath))
            paths.insert (c.samplePath);
    return paths;
}

// After the edit: the channels that now hold an MP3 path that was not in `before` play it gapless. Returns how many.
inline int follow (Song& song, const std::set<std::string>& before, bool on = newSamples)
{
    if (! on)
        return 0;
    int flagged = 0;
    for (auto& c : song.channels)
        if (! c.mp3Gapless && ! c.samplePath.empty() && isMp3Path (c.samplePath) && before.count (c.samplePath) == 0)
        {
            c.mp3Gapless = true;
            ++flagged;
        }
    return flagged;
}
} // namespace lynx::gaplessmp3
