#pragma once

#include <atomic>
#include <map>
#include <functional>
#include <memory>
#include <mutex>
#include <set>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>

#include "core/CacheCheck.h"
#include "core/Instruments.h"
#include "core/TimeStretch.h"

namespace lynx
{
// Decodes audio files into SampleData, cached by path (one cache for the whole process).
// Any thread except the audio thread.
class SampleLibrary
{
public:
    SampleLibrary();

    // `path`: the file, or (round 190yw) a name from core/SampleFiles.h samplePlayKey — the file + "|mp3-gapless", its
    // gapless decode, cached apart from the file's own
    std::shared_ptr<const SampleData> load (const juce::String& path);
    // Round 190xe (Live's Sample Reference.als: 2,677 short samples, 2.9 GB decoded): the sample from the memory-mapped disk
    // cache whatever its length (as samples above streamAboveSeconds always are), so a project with thousands of short
    // samples keeps them out of the process's memory. Shares load()'s cache: either one finds what the other loaded.
    std::shared_ptr<const SampleData> loadMapped (const juce::String& path);
    // The sample when something already holds it loaded (nullptr otherwise): never reads the file (round 149: the
    // stream prefetcher looked its clips up with load(), which decoded again every audio clip whose channel plays a
    // time-stretched copy, seconds on every edit of a song with many of them)
    std::shared_ptr<const SampleData> findLoaded (const juce::String& path);
    // The file changed on disk (the audio editor saved over it): the next load() reads it again.
    void forget (const juce::String& path);
    // the same for the process's one cache, without a library (round 190tg: a cache file that failed its check)
    static void forgetShared (const juce::String& path);

    // The sample time-stretched without changing pitch (core/TimeStretch), cached by (path, ratio, method).
    // `map` (round 175a, warp markers): stretched along that warp map instead of at one ratio (its own cache entries).
    std::shared_ptr<const SampleData> loadStretched (const juce::String& path, double ratio, StretchMethod method = StretchMethod::general,
                                                    double semitones = 0.0, // semitones: Beats only (core/TimeStretch)
                                                    const StretchMap& map = {}, const StretchOptions& options = {});

    // A channel's precomputed span (its region after its precomputed effects and Trim, core/SamplePrecompute.h) stretched
    // by `ratio` (core/TimeStretch timeStretchSpan), cached in memory by (path, variantKey, ratio, method): FL stretches
    // that span to TIME, not the whole file (round 180d). Dropped with the file's other unused lengths.
    std::shared_ptr<const SampleData> loadStretchedSpan (const juce::String& path, const std::string& variantKey,
                                                        const std::shared_ptr<const SampleData>& span, double ratio,
                                                        StretchMethod method = StretchMethod::general, double semitones = 0.0,
                                                        const StretchOptions& options = {});

    // Above this, audio goes to a memory-mapped disk cache instead of staying entirely
    // in RAM ("disk streaming"). The cache is reused across sessions.
    static constexpr double streamAboveSeconds = 30.0;
    static juce::File cacheFolder();
    // The decoded copies (*.pcm) above `limitBytes`: the least recently used are deleted down to 3/4 of it (round 167e;
    // done once per session in the background). Returns the bytes left.
    static juce::int64 prunePcmCache (juce::int64 limitBytes);

    // Round 190tg (the caches' integrity check, core/CacheCheck.h): a decoded copy (*.pcm) found again on disk is checked in
    // full in the background once the project has opened (reading it whole at once cost seconds on a hard disk when it
    // was not in the system's memory any more; the open only checks its header and size). A copy that fails is logged and
    // marked, and the next load decodes the file again. `inline` true: checked in full before load() returns (--export,
    // tests: a render that must be exact). The stretched copies (*.str) are always checked before they are used.
    static void setInlineCacheChecks (bool checkInline) noexcept;
    // Waits (at most `timeoutMs`) for the background checks; true when none is left
    static bool waitForCacheChecks (int timeoutMs);
    // What the app does with a sample whose decoded copy failed the background check, once it is decoded again (`fresh`,
    // held until the call returns): AudioEngine swaps it in where it plays and logs it. Called on the checker thread.
    using DamagedHandler = std::function<void (const juce::String& path, const std::string& cacheFile, cachecheck::Verdict why,
                                               std::shared_ptr<const SampleData> fresh)>;
    static void setDamagedHandler (DamagedHandler handler);

    // What the decoded samples of the process hold now (round 190gd: the load log says where a project's megabytes go):
    // samples in RAM (float, both channels) and mapped from the disk cache, and the time-stretched copies kept
    struct MemoryUse
    {
        int samples = 0, mappedSamples = 0, stretched = 0;
        std::int64_t sampleBytes = 0, mappedBytes = 0, stretchedBytes = 0;
        // round 190gn (A2): the stretched copies mapped from the disk cache (locked in RAM: not the process's memory)
        int stretchedMapped = 0;
        std::int64_t stretchedMappedBytes = 0;
        // round 190zo-C: of the mapped samples, those mapped because RAM was over its budget (setRamBudget)
        int budgetMapped = 0;
        std::int64_t budgetMappedBytes = 0;
    };
    static MemoryUse memoryUse();
    // Round 190zo-C: the bytes of the mapped samples (and stretched copies) that are in memory right now (-1: can't
    // tell). Any thread except the audio thread; costs a page-table walk of every mapping (the RAM view, not per frame).
    static std::int64_t residentMappedBytes();

    // Round 190zo-C (ledger E-streaming:2.0:3771c3): a budget for the decoded samples held in RAM (0 = no limit, the
    // default for every engine the app does not set it for: renders, tests). Past it, a sample that only audio clips play
    // (setMappablePaths) is decoded to the memory-mapped disk cache instead of RAM, as samples above streamAboveSeconds
    // always are: the same floats and file metadata (loop, markers, ACID beats), so never a sound change; the stream
    // prefetcher reads ahead of the playhead as for those. Samples other players read (samplers, slicers, effects) stay
    // in RAM whatever the budget: only the audio clip path is known to read mapped samples ahead of the audio thread.
    static void setRamBudget (std::int64_t bytes) noexcept;
    static std::int64_t ramBudget() noexcept;
    // The paths that only audio clips play in the project being opened (AudioEngine::setSong and the imports set it
    // before their samples are read). A path left out of it is read into RAM again if the budget had mapped it.
    static void setMappablePaths (std::set<juce::String> paths);
    // the bytes of the mapped stretched copies that are resident and locked right now (-1: can't tell); the load log
    // shows it next to stretchedMappedBytes: equal = no page of them can fault on the audio thread
    static std::int64_t lockedStretchedBytes();

    // Filter for FileChooser ("*.wav;*.flac;...")
    juce::String wildcard() const;

    // The audio files LYNX loads as samples (core/SampleFiles.h: wav, aif(f), flac, ogg, mp3 and FL's WavPack .wv).
    // Every drop target (Channel Rack, Playlist, Audio editor...) asks this, so they all take what the Browser lists.
    static bool isSampleFile (const juce::File& file);

    // The file's first `seconds` mixed to mono, read straight from the file: nothing is cached or kept (round 190as:
    // the Browser's "Find similar samples" analyses whole folders with it). False when the file can't be read.
    bool readMono (const juce::File& file, double seconds, std::vector<float>& mono, double& sampleRate);

    // Round 190kx (loop analysis, core/LoopAnalysis.h): readMono into `out` (mono, its rate, the WAV's ACID beats as a
    // load reads them) and the whole file's length in seconds (`totalSeconds`, also when only the first `seconds` are
    // read). Nothing is cached or kept. False when the file can't be read.
    bool readForAnalysis (const juce::File& file, double seconds, SampleData& out, double& totalSeconds);

    // Issue #193 (round als190ka): a video file's sound track (a Live set's video clips play their sound as audio
    // clips). The engine cannot decode video itself; the app hands it the system's decoder (ui/VideoMedia), which writes
    // the sound to a WAV in the cache and returns it (a non-existent file: no sound / no decoder). Set once at start-up.
    using VideoSoundDecoder = juce::File (*) (const juce::File& video);
    static void setVideoSoundDecoder (VideoSoundDecoder decoder) noexcept;
    // Round 190ud (issue #375): M4A / AAC samples (core/SampleFiles.h isSystemDecodedExtension). macOS reads them with JUCE's
    // CoreAudioFormat; elsewhere the app hands its decoder (ui/VideoMedia: Media Foundation on Windows, the user's ffmpeg on
    // Linux), which writes them to a checked WAV in the cache and returns it (a non-existent file: it could not, and the
    // user is told why). Set once at start-up.
    using SoundFileDecoder = juce::File (*) (const juce::File& file);
    static void setSoundFileDecoder (SoundFileDecoder decoder) noexcept;
    // tests (round 192b): how many files the message thread itself has opened and read
    static inline std::atomic<int> messageThreadDecodesForTest { 0 };
    // round 190wx (L-1, L-9): the most frames `file` can hold for what `reader` reads (PCM: its bytes; compressed: far
    // more); createReader cuts a header's claimed length to it. Public for the checks.
    static juce::int64 framesFileCanHold (const juce::File& file, const juce::AudioFormatReader& reader);

    // Round 193c (issue #548): a reader for the batch converter (engine/AudioConvert): an MP3 without the encoder's
    // padding, and with every channel of a surround file instead of its stereo downmix.
    std::unique_ptr<juce::AudioFormatReader> openEveryChannel (const juce::File& file) { return createReader (file, true, false); }
    std::unique_ptr<juce::AudioFormatReader> openStereo (const juce::File& file) { return createReader (file, true); }

private:
    // `gaplessMp3` (round 190yw): an MP3 file is decoded with mp3::Timing::gapless (a name from samplePlayKey);
    // `downmix` (round 193c): more than two channels come as their stereo downmix, as everywhere in a project
    std::unique_ptr<juce::AudioFormatReader> createReader (const juce::File& file, bool gaplessMp3 = false, bool downmix = true);
    std::shared_ptr<const SampleData> loadStreamed (const juce::File& file, juce::AudioFormatReader& reader);
    std::shared_ptr<const SampleData> decode (const juce::String& path, bool mapped = false);
    std::shared_ptr<const SampleData> loadVia (const juce::String& path, bool mapped);

    juce::AudioFormatManager formats;
};
// Brings in from disk the range [from, to) (seconds) of a mapped sample. Any thread except the audio thread.
void prefetchSample (const SampleData& data, double fromSeconds, double toSeconds);

// Round 190yh (audit G-audioDecode "an unreadable sample has no import-report line"): why a file that exists could not be
// decoded, in English for the import report: "the file is empty", "not an audio format LYNX reads", or a known audio
// container whose encoding LYNX does not decode or which is damaged. "" when the file is a readable audio file that holds
// no audio (FL keeps such zero-length WAVs inside some projects: they play silence in FL too, nothing is lost).
std::string undecodableReason (const juce::File& file);
} // namespace lynx
