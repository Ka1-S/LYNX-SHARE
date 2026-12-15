#pragma once

// Round 190vj (0.1.34 block C, QUEUE-0.1.34 items 20 and 21; study /mnt/e/lynx-work/ytimport_190uh/STUDY.md §5, the
// owner's 12-02 decision "pode fazer o recomendado"): the "Analyse sample" panel's own logic. LYNX's own, clean-room.
//
// Nothing here detects anything new: the tempo and the key come from the loop analysis (core/LoopAnalysis: the ACID
// beats, the file name, else the audio; a file longer than a loop has its tempo read by the Playlist's "Detect tempo"
// detector, core/TempoDetect, from a stretch of its middle), the loudness from the BS.1770 meter of the Master's loudness meter
// (core/Loudness), the clip's warp from Auto-warp (core/AutoWarp). This file only puts them together for any file,
// also one longer than a loop (a whole beat or song: the detectors read a stretch of its middle), and adds what the panel
// shows around them: the Camelot code and the relative key, the half / double tempo, the length in bars at the project's
// tempo, the pitch-correction hint.
//
// Also here (no JUCE, so the tests can reach it): which files of a Downloads folder count as recent audio downloads, where
// Linux keeps that folder (XDG user-dirs), and which links the panel takes (a direct audio file, an Internet Archive
// item) with the checks a downloaded file must pass. Tests: tests/AnalyseSample190vjTests.inc.

#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "core/KeyDetect.h"
#include "core/KeyFollow.h"
#include "core/LoopAnalysis.h"

namespace lynx
{
struct SampleData;
struct Song;
} // namespace lynx

namespace lynx::sampleanalysis
{
// --- keys ---------------------------------------------------------------------------------------------------------------
// The Camelot wheel's code of a key: "8A" (A minor), "8B" (C major). Minor keys are "A", major "B"; a fifth up is +1.
std::string camelot (const keyfollow::LoopKey& key);
// The relative key: A minor <-> C major (the same notes)
keyfollow::LoopKey relativeKey (const keyfollow::LoopKey& key);
// "A" / "F#": the root's name as pitch-correction plugins list it (sharps)
std::string rootName (const keyfollow::LoopKey& key);

// --- tempo ------------------------------------------------------------------------------------------------------------
// The half and the double of a tempo, kept within what LYNX's tempo control takes (10-522 BPM); 0 stays 0.
double halfTempo (double bpm) noexcept;
double doubleTempo (double bpm) noexcept;
// The file's length in bars at `bpm` with `beatsPerBar` beats a bar (0 when either is unknown)
double barsAt (double seconds, double bpm, int beatsPerBar) noexcept;
// "16 bars", "4.5 bars", "1 bar" (English; the panel translates its own wording around the number)
std::string barsText (double bars);

// --- loudness ---------------------------------------------------------------------------------------------------------
struct Loudness
{
    double integratedLufs = -120.0; // −120: silence (core/Loudness's `silence`)
    double truePeakDb = -120.0, samplePeakDb = -120.0;
    double rangeLu = 0.0;
};
// The whole file through the BS.1770 meter (stereo; a mono file counts on both channels, as a mono clip plays)
Loudness measureLoudness (const SampleData& audio);

// --- the analysis -------------------------------------------------------------------------------------------------------
struct Report
{
    double seconds = 0.0, sampleRate = 0.0;
    bool stereo = false;
    loopanalysis::Result loop; // tempo, key, their confidence and where they came from (core/LoopAnalysis)
    bool excerpt = false;      // a file longer than a loop: the detectors read `excerptSeconds` from `excerptStart`
    double excerptStart = 0.0, excerptSeconds = 0.0;
    Loudness loudness;
    bool valid = false;        // the file could be read
    // (round 190xh) the key shown was detected but the detector is not sure of it (the panel says "unsure"); a sure or
    // named key leaves this false. Loops: only sure keys go to the Browser and the drop paths.
    bool keyUnsure = false;
    // Round 190zk-C (ledger D-keyDetect:4.0:b54724): a detected key's neighbours (relative, fifths, parallel) ranked by the
    // key detector (core/KeyDetect alternatives), the three likeliest; none for a key from the file name.
    std::vector<keydetect::Alternative> keyAlternatives;
    // Round 190zk-C (ledger D-analyseSample:4.0:50b43f): what the panel draws on its waveform to check the result — the
    // beat grid (beat 0 at `gridStart` seconds, a beat every 60 / bpm) and the key per section of a recording of 40 s or
    // more (core/KeyDetect sections; empty for a shorter file).
    double gridStart = 0.0;
    std::vector<keydetect::Section> keySections;
};

// Round 190zk-C: where beat 0 of a grid at `bpm` falls (seconds, 0 ≤ result < 60 / bpm): the phase whose beats meet the
// most onset strength (the onset curve of core/TempoDetect summed on every beat; the bass band counts twice, so a
// swung or busy hi-hat does not pull the grid onto the off-beats). A loop of whole beats starts on beat 0.
double gridPhase (const SampleData& audio, double bpm);

// The stretch of a long file the detectors read: up to loopanalysis::maxSeconds + 5 s from a quarter of the way in (an
// intro is often quieter or freer than the body), the whole file when it is no longer than that.
struct Span
{
    double start = 0.0, seconds = 0.0;
};
Span excerptOf (double totalSeconds) noexcept;

// Everything for `audio` (the whole file as loaded) named `fileName`. Reads the audio: call it on a worker thread.
// Round 190xh: the key is read from the whole file (core/KeyDetect, up to 4 minutes) and always named when the audio
// has pitched content (an unsure key flagged `keyUnsure`); a file up to loopanalysis::maxSeconds that is no loop of
// whole beats gets the "Detect tempo" detector's tempo when it finds a clear pulse. `cancelled` (may be empty) stops
// the analysis early (the result is then not valid).
Report analyse (const SampleData& audio, const std::string& fileName, const std::function<bool()>& cancelled = {});
// The tempo, key and loudness alone (analyse before round 190zk-C: no grid, sections or alternatives)
Report analyseValues (const SampleData& audio, const std::string& fileName, const std::function<bool()>& cancelled = {});

// The cache key of a file (path + size + modification time): the panel opens at once on a file it analysed before
struct CacheEntry
{
    loopanalysis::Stamp stamp;
    Report report;
};
class ReportCache
{
public:
    static ReportCache& shared();
    std::optional<Report> find (const loopanalysis::Stamp& stamp) const;
    void put (const loopanalysis::Stamp& stamp, const Report& report);
    std::size_t size() const;
    static constexpr std::size_t capacity = 256;

private:
    mutable std::mutex lock;
    std::vector<CacheEntry> entries; // newest last
};

// --- using it in the project --------------------------------------------------------------------------------------------
// The tempo the panel offers for "Use in project" (the detected one, halved or doubled by the user): within 10-522 BPM
double projectTempoFor (double bpm) noexcept;

// Fits Playlist clip `clip` to the project's tempo with Auto-warp (the audio editor's and the clip menu's Auto-warp), the
// sample's tempo taken as `bpm` (what the panel shows) so a halved or doubled reading is kept. One edit of `song` (the
// caller wraps it in AudioEngine::editSong). Returns the warp markers placed (0: nothing to lock to).
int warpClipToProject (Song& song, int clip, const SampleData& sample, double bpm);

// The pitch-correction hint's values: "A" and "Minor" / "Major" (English; Auto-Tune, NewTone and most tuners list them so)
struct TuneHint
{
    std::string key, scale;
};
TuneHint tuneHint (const keyfollow::LoopKey& key);

// --- Recent downloads (option A) ------------------------------------------------------------------------------------------
struct FileInfo
{
    std::string path, name; // name: without the folder
    std::int64_t size = 0, modified = 0; // bytes, ms since 1970
};

// A browser's or a downloader's file that is not finished yet (".part", ".crdownload", ".download", ".tmp", ".partial",
// Firefox's and Chrome's names), or a hidden file
bool isUnfinished (const std::string& name);

// The audio files of a Downloads listing, newest first: audio by `isAudioExtension` (core/SampleFiles' list, without the
// dot), finished, not empty, modified within `maxAgeDays` of `nowMs` (0: any age); at most `maxCount`.
std::vector<FileInfo> recentAudio (std::vector<FileInfo> listing, std::int64_t nowMs, int maxAgeDays, std::size_t maxCount,
                                   bool (*isAudioExtension) (const std::string&));

// Linux: the Downloads folder XDG's user-dirs.dirs names ("XDG_DOWNLOAD_DIR=\"$HOME/Downloads\""), with $HOME expanded;
// "" when the file doesn't say (the caller then takes ~/Downloads). `home` without a trailing slash.
std::string xdgDownloadDir (const std::string& userDirsText, const std::string& home);

// --- Links (option B) ---------------------------------------------------------------------------------------------------
enum class LinkKind
{
    none,        // not a web link
    directAudio, // http(s) to a file named .wav / .mp3 / .flac / .ogg / .m4a (also .aif(f), .opus, .wv)
    archiveItem, // an Internet Archive item page (archive.org/details/<id>) or its download folder
    unsupported  // a web link LYNX does not fetch (a page, a streaming site): the user downloads it and LYNX picks it up
};
LinkKind classifyLink (const std::string& url);
// The Internet Archive item's identifier in archive.org/details/<id>[/...] or archive.org/download/<id>[/...] ("" if none)
std::string archiveIdentifier (const std::string& url);
// The direct file of an archive.org/download/<id>/<file> link ("" when the link names only the item)
std::string archiveFileInLink (const std::string& url);

// One file of an Internet Archive item's metadata ("files": name, format, source, size)
struct ArchiveFile
{
    std::string name, format, source;
    std::int64_t size = 0;
};
// The item's audio files in the order the panel offers them: originals first, lossless before lossy, then by name;
// derivatives of an original that is listed (the same name with another extension) are dropped.
std::vector<ArchiveFile> archiveAudioFiles (const std::vector<ArchiveFile>& files);
// https://archive.org/download/<id>/<name> with the name's path parts percent-encoded
std::string archiveDownloadUrl (const std::string& identifier, const std::string& name, const std::string& base = "https://archive.org");

// The file name a download is saved as: the link's last path part, percent-decoded, without characters file systems
// refuse, at most 120 characters; "download.<ext>" when nothing is left. `fallbackExt` without the dot.
std::string fileNameForLink (const std::string& url, const std::string& fallbackExt = "wav");
// What the first bytes of a file say it is: "wav", "aiff", "flac", "ogg", "mp3", "m4a", "wv", "webm" (WebM / Matroska: its
// tracks are looked at by engine/OpusFormat), or "" (not audio: an HTML
// page, an error text...). A downloaded file that isn't audio is not kept.
std::string audioSignature (const unsigned char* bytes, std::size_t count);

// --- tests -------------------------------------------------------------------------------------------------------------
// A drum-and-keys loop for the tests and --round190vjtest (LYNX's own test signal, no file): `bars` of 4/4 at `bpm`, a
// kick on every beat, a noise snare on 2 and 4, closed hats on the eighths, a bass on the chord roots and the chords
// i - iv - v - i of A minor (Am, Dm, Em, Am; one per bar), stereo at `sampleRate`.
void makeTestLoop (SampleData& out, double bpm, int bars, double sampleRate);

// The largest file a link may bring (1 GiB): a link to something else is stopped
constexpr std::int64_t maxDownloadBytes = (std::int64_t) 1 << 30;
} // namespace lynx::sampleanalysis
