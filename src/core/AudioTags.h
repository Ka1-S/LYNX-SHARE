#pragma once

// Round 193c (issue #548): what a sound file carries besides its sound, read from one format and written in another by the
// batch converter: title, artist, album, comment, genre, date and track; markers and regions; the loop of a sample. Read
// from WAV (LIST INFO, cue / adtl, smpl, id3), AIFF (NAME, AUTH, ANNO, MARK, INST, ID3), FLAC and Ogg (Vorbis comments),
// MP3 (ID3v2.2-2.4, ID3v1) and WavPack (APEv2). Cover pictures are left out. Every length is checked against what is
// there; a damaged part ends the reading of that part only. No JUCE: tests/Convert193cTests.inc.

#include <cstdint>
#include <string>
#include <vector>

#include "core/SoundStreams.h"

namespace lynx::audiotags
{
struct Mark
{
    std::int64_t start = 0, end = 0; // frames; end > start: a region
    std::string name;
    bool operator== (const Mark&) const = default;
};

struct Tags
{
    std::string title, artist, album, comment, genre, date, track; // UTF-8
    std::vector<Mark> marks;
    std::int64_t loopStart = 0, loopEnd = 0; // frames, the end not included; loopEnd > loopStart: there is a loop
    int rootKey = -1;                        // the sample's own note (WAV smpl, AIFF INST), -1 = none

    bool anyText() const noexcept { return ! (title.empty() && artist.empty() && album.empty() && comment.empty() && genre.empty() && date.empty() && track.empty()); }
    bool loops() const noexcept { return loopEnd > loopStart; }
    bool any() const noexcept { return anyText() || ! marks.empty() || loops() || rootKey >= 0; }
};

Tags read (const soundstream::Input& file);

// The marks and the loop for a file whose frame `first` became frame 0, at `to` instead of `from` Hz, `frames` long:
// what lies outside is left out, a region or a loop that is cut is shortened (a cut loop goes)
void moveTo (Tags& tags, std::int64_t first, int from, int to, std::int64_t frames);

// WAV: the chunks to append after the sound (exportopts::appendWavChunks)
std::vector<std::uint8_t> wavChunks (const Tags& tags, int sampleRate);
// AIFF: the same (the caller adds their size to the FORM's)
std::vector<std::uint8_t> aiffChunks (const Tags& tags);
// MP3: an ID3v2.3 tag for the start of the file (empty without any text)
std::vector<std::uint8_t> id3 (const Tags& tags);
// FLAC: a VORBIS_COMMENT block's content (without the block's header)
std::vector<std::uint8_t> vorbisComment (const Tags& tags, const std::string& vendor);
} // namespace lynx::audiotags
