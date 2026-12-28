#pragma once

// Issue #579 (round 193c): the project's video as a file, with an exported mix as its sound (core/VideoExport.h says what is
// seen when). It uses the user's own ffmpeg. A picture that is one file from its start is copied, not encoded again; else each
// part is encoded by itself into a folder beside the result, one after another (a project with a hundred clips never has a
// hundred files open), and they are joined with the sound.

#include <juce_core/juce_core.h>

#include "core/ExportOptions.h"
#include "core/VideoPlayer.h"

namespace lynx
{
struct Song;
}

namespace lynx::videowriter
{
struct Mix
{
    juce::File file;
    double seconds = 0.0; // its length, for the formats LYNX has no reader for here (0 = ask ffmpeg)
    double delay = 0.0;   // what it has before the music: silence at the start, a latency that is not trimmed (seconds)
    bool section = false; // one of several files (discussion #404): the picture ends to the frame, so it is always encoded: a
                          // copied one goes on for a few frames, which are the next section's
};

// Writes `out` (blocking, off the message thread). Until it is finished it has another name, and a file already there stays
// when it fails. Empty = done, else the reason for the user; nothing is said when stopAll() ended it (`stopped`).
juce::String write (const Song& song, const exportopts::Options& o, const Mix& mix, const juce::File& out, bool* stopped = nullptr);

// Round 193c (Q61): the user's Cancel of a video being written: it stops, its unfinished file goes, and write() says nothing
// (`stopped` is set). cancelled() stays true until resetCancel(), which an export calls before its first video
void cancel();
bool cancelled() noexcept;
void resetCancel() noexcept;

// LYNX is going: the videos being written stop and their unfinished files go (waits for that, a few seconds at most, and not
// for a drive that is gone). False: one still hangs; the process must end without the static objects' destructors
bool stopAll();

// What ffmpeg says about a file
video::Info infoOf (const juce::File& file);
} // namespace lynx::videowriter
