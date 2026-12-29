#pragma once

// Cakewalk Next project (.cnp) reader, round 192f (issue #545). A LYNX-own import, clean-room: written from two Next
// 1.1 projects (file layout only; no Cakewalk code or documentation). The file is a row of blocks: a little-endian u64
// length (counting itself), four letters stored backwards, a u16 version, the content; a block's base class is a block at
// the start of its content. Texts are a u32 length (with the closing zero, 0 = empty) and UTF-8. Times are a `time`
// block: a kind byte, then 2 = f64 seconds or 3 = i64 millionths of a tick (960 ticks a beat, as LYNX's).
// What is read (core/CnpImport.h makes the song of it):
//  - the program and version (docu > docc), the song name, tempo, meter and sample rate (proj > prat);
//  - every track in its order (tkbs = the master and buses, autk = audio, mdtk = MIDI, tkgp = folder): id, folder id,
//    colour, name; the output's fader, pan and mute (the track's mixs > proc > opin > ppin parameters 0, 1 and 2);
//  - audio clips (aclp): file (in the project's Audio folder), name, the stretch of the file they play (start and
//    length in seconds), their place on the timeline (ticks), fades (seconds), the tempo flag and their own tempo (a clip
//    longer on the timeline than the part of its file it plays loops it);
//  - MIDI clips (mclp): the same place, and their notes (mdcl: note on / note off pairs, times in the clip's own ticks).
// A block or field that does not read is skipped (the import report says what); nothing is read outside the file.
// JUCE-free (tests: tests/Cnp192fTests.inc).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace lynx::cnp
{
struct Note
{
    double tick = 0.0;   // in the clip's own time (ticks; its first shown tick is Clip::sourceTick)
    double length = 0.0; // ticks
    int key = 60, velocity = 100, channel = 0; // channel 0..15
};

struct Clip
{
    bool midi = false;
    std::string id, name, file; // file: the audio file's name (no folder: it lies in the project's Audio folder)
    double sourceStart = 0.0, sourceLength = 0.0; // audio: seconds into the file; MIDI: ticks into the clip's notes
    double start = 0.0, end = 0.0;                // the timeline, ticks
    double fadeIn = 0.0, fadeOut = 0.0;           // seconds (audio)
    bool followsTempo = false; // the clip's flag byte: an audio clip stretched to the song's tempo (from its own `tempo`)
    double tempo = 0.0; // the clip's own tempo (BPM; 0 = not read)
    std::vector<Note> notes;
};

enum class TrackKind
{
    bus,    // tkbs: the master (the first one) and buses
    audio,  // autk
    midi,   // mdtk
    folder, // tkgp
};

struct Track
{
    TrackKind kind = TrackKind::audio;
    std::string id, parent, name;
    std::uint32_t colour = 0; // 0xAARRGGBB (0: not read)
    bool mixerRead = false;
    double volume = 0.0;  // the fader's own value (0..1; 0.79587 = untouched)
    double pan = 0.5;     // 0 = left, 0.5 = middle, 1 = right
    bool muted = false;
    int sends = 0;        // outputs to buses besides the main one (not converted)
    int automations = 0;  // automation curves with points (not converted)
    int plugins = 0;      // plug-ins and Next's own effects on the track (not converted)
    std::vector<Clip> clips;
    int clipsUnread = 0;
};

struct Project
{
    std::string program, version, name;
    double bpm = 120.0;
    int numerator = 4, denominator = 4;
    double sampleRate = 0.0;
    bool tempoRead = false;
    std::vector<Track> tracks;
};

// Whether these bytes start like a Cakewalk Next project
bool looksLikeCnp (const std::uint8_t* data, std::size_t size) noexcept;

// The project, or nullopt + `error` (English) when the file is not a readable Next project.
std::optional<Project> read (const std::uint8_t* data, std::size_t size, std::string* error = nullptr);
} // namespace lynx::cnp
