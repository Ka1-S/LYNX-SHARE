#pragma once

#include <optional>

// LYNX's video decoding (round 174d, docs/analise/REA_rodada174d.md §3), shared by the Video Player (round 165g) and
// the video tracks. The decoders, tried in order:
//   1. the operating system's own (built in, nothing to install): Windows Media Foundation (ui/VideoMediaWindows.cpp),
//      macOS AVFoundation (ui/VideoMediaMac.mm);
//   2. the ffmpeg the user installed (the program, found as for the video export: ui/VisualEditors findFfmpeg), for
//      Linux and for the formats the system cannot read (DNxHR, MXF …).
// Threads: frames are decoded on a FrameDecoder's own thread, the sound tracks on a pool thread; the audio thread never
// waits for any of it, and a decoder that falls behind drops frames instead of stalling.

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/VideoPlayer.h"

namespace lynx::media
{
// --- the native decoders -----------------------------------------------------------------------------------------
// One open file, decoded on one thread at a time.
class Reader
{
public:
    virtual ~Reader() = default;
    virtual video::Info info() const = 0;
    // the next frame read is the one at or before `seconds` (or a key frame before it: next() then skips forward)
    virtual bool seek (double seconds) = 0;
    // decodes the next frame: BGRA, rows top-down, w × h (its own size, which may change), and its time in seconds
    virtual bool next (std::vector<std::uint8_t>& bgra, int& w, int& h, double& time) = 0;
};

// The system's decoder for a file (nullptr: none on this system, or it cannot read the file)
std::unique_ptr<Reader> openNative (const juce::File& file);
// The system's decoding of the file's sound track: interleaved stereo int16 at `rate` (nullptr: none / no sound)
std::shared_ptr<const video::AudioTrack> decodeNativeAudio (const juce::File& file, double rate);
// "Media Foundation", "AVFoundation", or empty when this system has none
juce::String nativeBackendName();

// --- work that may wait for a disk (round 193c) --------------------------------------------------------------------------
// A look at a file on a network drive that is gone can take a minute, or never end. So it runs on a thread of its own that
// owns, or shares, all it touches, and nobody waits for it: no window that closes, no project, no LYNX that ends.
// False: LYNX is ending (or the system gives no thread), nothing was started
bool runAside (std::function<void()> job, juce::Thread::Priority priority = juce::Thread::Priority::normal);
// LYNX ends: nothing new starts, longer jobs stop where they can. False: something still hangs after `ms`. The process must
// then end without the static objects' destructors, since the job may wake up in between (crashguard::exitNow)
bool finishAside (int ms);
bool asideEnding() noexcept;
// Jobs that run one after another, in the order they came
class AsideQueue
{
public:
    explicit AsideQueue (juce::Thread::Priority p) : priority (p) {}
    void add (std::function<void()> job);

private:
    struct Jobs
    {
        std::mutex lock;
        std::deque<std::function<void()>> waiting;
        bool running = false;
    };
    std::shared_ptr<Jobs> jobs = std::make_shared<Jobs>();
    juce::Thread::Priority priority;
};

// --- what a file holds ---------------------------------------------------------------------------------------------
// The file something was read from (round 193c): another size or time = another file by now, or one still being copied
struct FileState
{
    juce::int64 size = -1, changed = 0; // (-1: there was none)
    bool there() const noexcept { return size >= 0; }
    bool operator== (const FileState&) const = default;
};
struct Probe
{
    juce::String report;  // ffmpeg's report (empty when the system's decoder read the file)
    video::Info info;
    juce::String backend; // the decoder that reads it: nativeBackendName(), "ffmpeg", or empty (none)
    FileState state;      // the file as it was before it was read
};
Probe probe (const juce::String& path); // cached for the file as it is; may wait for the disk and up to 2 s for ffmpeg
// For the windows that show a video (round 193c; the probe has been off the message thread since 190zc-W, C-videoTracks 4a5a54):
// what is known of a clip's file, without a disk access here, so it may be asked at every frame and a network drive that is
// gone stalls nothing. Asking starts a look on a thread, at most one a second for a path: false until the first one is through.
// A film that was missing, unreadable or half copied is read again once its size and time stay the same between two looks: it
// has another `version` then. One that was readable and is missing now stays as it was.
struct Watched
{
    Probe probe;
    juce::String file; // where it is here (platform::localFile)
    bool missing = false;
    int version = 0;
};
bool watch (const juce::String& path, Watched& out);
// Which of these films are there, for a question asked once (a project opens). Each folder is asked on a thread aside, all of
// them for `ms` together: a film whose disk has not answered by then is not in the result.
std::map<std::string, bool> filmsThere (const std::vector<std::string>& films, int ms);
// Called (message thread) when a look had news; `again`: something else was known before
void setWatchListener (std::function<void (const juce::String& path, bool again)> listener);
// Forgets the probes and decoded sound tracks (after locating ffmpeg)
void clearCaches();
// Whether any decoder can be used at all on this machine (the system's, or ffmpeg)
bool canDecodeVideo();

// How to install ffmpeg on this system (Windows / macOS / the Linux distributions), several lines, translated
juce::String ffmpegInstallHelp (bool forExport = false); // (forExport: the first line asks to export again)
// The message for a file that no decoder could read (no ffmpeg / ffmpeg could not read it / the system could not)
juce::String cannotReadMessage (const juce::String& path);

// Round 193c (Q57): what FFmpeg could not read of a film because it crashed (also when tried again with an empty GCONV_PATH),
// with its exit code (a crash on Linux / macOS: 128 + the signal, 139 for a segmentation fault)
struct FfmpegFailure
{
    int code = 0;
    bool sound = false, picture = false;
};
std::optional<FfmpegFailure> ffmpegFailure (const juce::String& path);
// a count that moves with every failure noted (an export compares it before and after)
int ffmpegFailureCount() noexcept;
// the sentence for the user: what of the film is lost, and FFmpeg's exit code
juce::String ffmpegFailureText (const juce::String& path, const FfmpegFailure& failure);
// called on the message thread once for each file and kind of failure (set while LYNX starts): a notice says it there
void setFfmpegFailureListener (std::function<void (const juce::String& path, const FfmpegFailure& failure)> listener);

// --- the sound tracks (for the Video Player's instrument and the video tracks) --------------------------------------
constexpr double trackRate = 48000.0;
// The track of `path` (UTF-8): decoded once in the background (`wait` = now, for an export); `ready` runs on the
// message thread when a background decode finishes, and when the file is another one by now (round 193c: ask again then)
// `wait`: the file as it is now is looked at (not on the message thread); `cancelled` (asked every 50 ms) ends the waiting.
// Without `cancelled`, a disk that does not answer within 30 s counts as a missing file.
std::shared_ptr<const video::AudioTrack> provideTrack (const std::string& path, bool wait, std::function<void()> ready = {}, const std::function<bool()>& cancelled = {});
// Writes the file's sound track to a 16-bit stereo WAV (blocking; any thread). False: no sound / no decoder.
bool extractAudioToWav (const juce::File& video, const juce::File& wav);

// --- compressed audio files as samples (round 190ud, issue #375: M4A / AAC) ----------------------------------------
// The audio files the sample library has no reader of its own for (core/SampleFiles.h isSystemDecodedExtension: M4A and
// AAC — MPEG-4 / ADTS AAC, ALAC). macOS reads them with JUCE's CoreAudioFormat before this is asked; Windows decodes them
// with Media Foundation; Linux with the ffmpeg the user installed (LYNX bundles no AAC decoder: patents / licensing).
// The system's decoding of an audio file: interleaved float at the file's own rate and channel count (Windows: Media
// Foundation; false elsewhere or when it cannot read it). Any thread.
bool decodeNativeSamples (const juce::File& file, std::vector<float>& interleaved, int& channels, double& rate);
// Writes the file's sound to `wav` as 32-bit float at its own rate and channel count (what the decoder gives, unrounded),
// through the system's decoder, else ffmpeg (blocking; any thread). False: no decoder (`noDecoder` true: Linux without
// ffmpeg) or the file could not be read.
bool extractSoundFileToWav (const juce::File& file, const juce::File& wav, bool& noDecoder);
// The message when a compressed sound file can't be loaded: no decoder here (how to install ffmpeg) or it could not be
// read. Translated, several lines.
juce::String soundFileMessage (const juce::File& file, bool noDecoder);

// --- the frames ------------------------------------------------------------------------------------------------------
// Decodes the frame the transport is at, at the shown size, on its own thread. The system decoder seeks to the frame
// (scrubbing) and decodes ahead while playing (late frames are skipped); with ffmpeg one process per stretch of
// playback and one per still frame.
class FrameDecoder final : public juce::Thread
{
public:
    FrameDecoder();
    ~FrameDecoder() override;

    void setSource (const juce::String& path, const video::Info& info, int version = 0); // (another version: the same path read anew)
    void setSize (int w, int h);                // the shown size in pixels (≤ 3840 × 2160)
    void request (double seconds, bool moving); // the time to show and whether it moves
    juce::Image frame (double& time);           // the latest frame (UI thread) and its time
    int frameCount() const noexcept { return frames.load(); }
    int droppedCount() const noexcept { return dropped.load(); }

    void run() override;
    void stop(); // asks the thread to end (and its ffmpeg), without waiting

private:
    void runNative (Reader& reader, const juce::String& p);
    void runFfmpeg (const juce::String& entry);
    void startProcess (const juce::String& p, double t, double runIn, int w, int h, double fps, bool moving);
    void stopProcess();
    bool readFrame (std::vector<std::uint8_t>& bytes);
    void publish (const std::uint8_t* bgra, int srcW, int srcH, int w, int h, double t);

    std::mutex want, out, procLock;
    juce::String path;
    video::Info info;
    int width = 0, height = 0;
    double wantTime = 0.0;
    bool wantMoving = false, restart = false;
    int version = 0, running = 0; // (`running`: the decoder thread's own)
    std::unique_ptr<juce::ChildProcess> process;
    juce::Image shown;
    std::array<juce::Image, 3> pool;
    double shownTime = -1.0, lastShown = -1e9;
    std::atomic<int> frames { 0 }, dropped { 0 };
};

// A window's decoder: when the window closes and the decoder hangs on a drive that is gone, it is let go of and deletes itself
// once it wakes up
struct LetGoOfDecoder
{
    void operator() (FrameDecoder* decoder) const;
};
using DecoderPtr = std::unique_ptr<FrameDecoder, LetGoOfDecoder>;

// Scales BGRA rows (area average when shrinking, nearest when growing); dst is w × h × 4
void scaleBgra (const std::uint8_t* src, int srcW, int srcH, int srcStride, std::uint8_t* dst, int w, int h, int dstStride) noexcept;
} // namespace lynx::media
