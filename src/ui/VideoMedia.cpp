#include "ui/VideoMedia.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <map>
#include <set>

#include <juce_audio_formats/juce_audio_formats.h>

#include "core/VideoFrameWalk.h"
#include "platform/Paths.h"
#include "ui/I18n.h"
#include "ui/VisualEditors.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h" // (rollup 0.1.32 step 6)

namespace lynx::media
{
namespace
{
// ---------------------------------------------------------------------------------------------------------------
// Round 193c (Q57): FFmpeg that crashes while it reads a film. A static FFmpeg 7.0.2 crashes on every .ts file on Ubuntu 26.04
// (exit 139), and LYNX took what it had read up to the crash for the whole sound, or nothing for no sound, without a word. The
// exit code is looked at now (JUCE fix 724: a crash is 128 + the signal on Linux and macOS; Windows gives the exception's code);
// after a crash the same read runs once more with an empty GCONV_PATH (that FFmpeg then reads the same file), and a failure
// that stays is remembered for the file and said: at the import, in the video window, after an export (ffmpegFailure).
bool ffmpegCrashed (juce::uint32 code) noexcept
{
    return code > 128 || (int) code < 0; // (1 = an error FFmpeg reports itself, as "-i" alone always does)
}

// the same arguments with an empty GCONV_PATH (Linux: glibc's character set modules are what that FFmpeg trips over)
juce::StringArray withEmptyGconv (juce::StringArray args)
{
   #if JUCE_LINUX || JUCE_BSD
    args.insert (0, "GCONV_PATH=");
    args.insert (0, "/usr/bin/env");
   #endif
    return args;
}

bool retryHelps() noexcept
{
   #if JUCE_LINUX || JUCE_BSD
    return juce::File ("/usr/bin/env").existsAsFile();
   #else
    return false;
   #endif
}

std::mutex failLock;
std::map<juce::String, FfmpegFailure> failures; // (by path)
std::atomic<int> failureCount { 0 };

std::function<void (const juce::String&, const FfmpegFailure&)>& failureListener() // (message thread)
{
    static std::function<void (const juce::String&, const FfmpegFailure&)> listener;
    return listener;
}
std::set<std::pair<juce::String, bool>> failuresSaid; // (message thread: once for each file and kind)

void noteFailure (const juce::String& path, bool sound, juce::uint32 code)
{
    FfmpegFailure now;
    {
        const std::scoped_lock lock (failLock);
        auto& f = failures[path];
        (sound ? f.sound : f.picture) = true;
        f.code = (int) code;
        now = f;
    }
    failureCount.fetch_add (1, std::memory_order_release);
    juce::MessageManager::callAsync ([path, sound, now] {
        if (failuresSaid.insert ({ path, sound }).second && failureListener())
            failureListener() (path, now);
    });
}

void clearFailure (const juce::String& path, bool sound)
{
    const std::scoped_lock lock (failLock);
    if (const auto it = failures.find (path); it != failures.end())
    {
        (sound ? it->second.sound : it->second.picture) = false;
        if (! it->second.sound && ! it->second.picture)
            failures.erase (it);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// ffmpeg (the program)
Probe probeWithFfmpeg (const juce::String& path)
{
    Probe p;
    const auto ffmpeg = findFfmpeg();
    if (! ffmpeg.existsAsFile())
        return p;
    juce::uint32 code = 0;
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        juce::ChildProcess process;
        const juce::StringArray args { ffmpeg.getFullPathName(), "-hide_banner", "-nostdin", "-i", path };
        if (! process.start (attempt == 0 ? args : withEmptyGconv (args), juce::ChildProcess::wantStdErr))
            break;
        p.report = process.readAllProcessOutput();
        process.waitForProcessToFinish (2000);
        code = process.isRunning() ? 0 : process.getExitCode();
        if (! ffmpegCrashed (code) || ! retryHelps())
            break;
    }
    if (ffmpegCrashed (code))
    {
        noteFailure (path, false, code);
        p.report = {}; // (what it said before the crash is not the file)
    }
    else
        clearFailure (path, false);
    p.info = video::parseFfmpegReport (p.report.toStdString());
    if (p.info.hasVideo || p.info.hasAudio)
        p.backend = "ffmpeg";
    return p;
}

std::shared_ptr<const video::AudioTrack> decodeTrackOnce (const juce::File& file, const video::Info& info, bool emptyGconv, juce::uint32& code);

std::shared_ptr<const video::AudioTrack> decodeTrackWithFfmpeg (const juce::File& file, const video::Info& info)
{
    juce::uint32 code = 0;
    auto track = decodeTrackOnce (file, info, false, code);
    if (ffmpegCrashed (code) && retryHelps() && ! asideEnding())
        track = decodeTrackOnce (file, info, true, code);
    if (ffmpegCrashed (code))
    {
        noteFailure (file.getFullPathName(), true, code);
        return nullptr; // (the sound up to the crash is not the film's sound)
    }
    if (track != nullptr)
        clearFailure (file.getFullPathName(), true);
    return track;
}

std::shared_ptr<const video::AudioTrack> decodeTrackOnce (const juce::File& file, const video::Info& info, bool emptyGconv, juce::uint32& code)
{
    code = 0;
    const auto ffmpeg = findFfmpeg();
    if (! ffmpeg.existsAsFile())
        return nullptr;
    juce::ChildProcess process;
    const juce::StringArray args { ffmpeg.getFullPathName(), "-nostdin", "-v", "quiet", "-i", file.getFullPathName(), "-vn", "-sn",
                                   "-ac", "2", "-ar", juce::String ((int) trackRate), "-f", "s16le", "-" };
    if (! process.start (emptyGconv ? withEmptyGconv (args) : args, juce::ChildProcess::wantStdOut))
        return nullptr;
    auto track = std::make_shared<video::AudioTrack>();
    track->rate = trackRate;
    if (info.duration > 0.0)
        track->samples.reserve ((std::size_t) (info.duration * trackRate * 2.0) + 4096);
    std::vector<char> buffer ((std::size_t) 1 << 16);
    bool odd = false; // a byte of a sample split between two reads
    char carry = 0;
    while (! asideEnding())
    {
        const auto got = process.readProcessOutput (buffer.data(), (int) buffer.size());
        if (got <= 0)
            break;
        int i = 0;
        if (odd)
        {
            track->samples.push_back ((std::int16_t) ((unsigned char) carry | ((unsigned char) buffer[0] << 8)));
            odd = false;
            i = 1;
        }
        for (; i + 1 < got; i += 2)
            track->samples.push_back ((std::int16_t) ((unsigned char) buffer[(std::size_t) i] | ((unsigned char) buffer[(std::size_t) i + 1] << 8)));
        if (i < got)
        {
            carry = buffer[(std::size_t) i];
            odd = true;
        }
    }
    process.waitForProcessToFinish (2000);
    code = process.isRunning() || asideEnding() ? 0 : process.getExitCode();
    if (track->samples.size() % 2 != 0)
        track->samples.pop_back();
    if (track->samples.empty())
        return nullptr;
    return track;
}

std::mutex probeLock;
std::map<juce::String, Probe> probes;

FileState stateOf (const juce::File& file)
{
    if (! file.existsAsFile())
        return {};
    return { file.getSize(), file.getLastModificationTime().toMilliseconds() };
}

// (round 193c) The files the windows show, see watch()
struct Watch
{
    Watched seen;     // version 0: nothing yet
    FileState last;   // at the last look
    bool looking = false;
    double nextLook = 0.0;
};
std::mutex watchLock;
std::map<juce::String, Watch> watches;
std::atomic<int> watchVersions { 0 };
std::function<void (const juce::String&, bool)>& watchListener() // (message thread; set while LYNX starts)
{
    static std::function<void (const juce::String&, bool)> listener;
    return listener;
}

std::atomic<int> asideRunning { 0 };
std::atomic<bool> asideStops { false };

std::shared_ptr<const video::AudioTrack> decodeTrack (const juce::File& file)
{
    if (! file.existsAsFile())
        return nullptr;
    const auto p = probe (file.getFullPathName());
    if (! p.info.hasAudio)
        return nullptr;
    if (p.backend != "ffmpeg")
        if (auto t = decodeNativeAudio (file, trackRate))
            return t;
    return decodeTrackWithFfmpeg (file, p.info);
}

struct TrackEntry
{
    std::shared_ptr<const video::AudioTrack> track;
    bool pending = false, done = false;
    FileState state;              // the file `track` was read from
    bool outdated = false;        // it is another one by now: `track` is given until the new one is read
    std::function<void()> ready;
};

std::mutex trackLock;
std::map<std::string, TrackEntry> tracks;

AsideQueue& soundQueue()
{
    static AsideQueue queue (juce::Thread::Priority::normal);
    return queue;
}
} // namespace

bool asideEnding() noexcept { return asideStops.load(); }

bool runAside (std::function<void()> job, juce::Thread::Priority priority)
{
    ++asideRunning; // (before the question: finishAside() counts it or it does not start)
    if (! asideEnding() && juce::Thread::launch (priority, [job = std::move (job)]() mutable {
            job();
            job = nullptr; // (what it holds goes before it counts as done)
            --asideRunning;
        }))
        return true;
    --asideRunning;
    return false;
}

bool finishAside (int ms)
{
    asideStops = true;
    for (const auto end = juce::Time::getMillisecondCounterHiRes() + ms; asideRunning > 0 && juce::Time::getMillisecondCounterHiRes() < end;)
        juce::Thread::sleep (5);
    return asideRunning == 0;
}

void AsideQueue::add (std::function<void()> job)
{
    {
        const std::scoped_lock lock (jobs->lock);
        jobs->waiting.push_back (std::move (job));
        if (std::exchange (jobs->running, true))
            return;
    }
    const auto started = runAside ([j = jobs] {
        for (;;)
        {
            std::function<void()> next;
            {
                const std::scoped_lock lock (j->lock);
                if (j->waiting.empty() || asideEnding())
                {
                    j->running = false;
                    return;
                }
                next = std::move (j->waiting.front());
                j->waiting.pop_front();
            }
            next();
        }
    }, priority);
    if (! started)
    {
        const std::scoped_lock lock (jobs->lock);
        jobs->running = false;
    }
}

// ---------------------------------------------------------------------------------------------------------------
Probe probe (const juce::String& path)
{
    const juce::File file (path);
    const auto state = stateOf (file); // (not under the lock: a drive that is gone takes its time)
    {
        std::lock_guard<std::mutex> lock (probeLock);
        if (const auto it = probes.find (path); it != probes.end() && (it->second.state == state || (! state.there() && it->second.info.hasVideo)))
            return it->second;
    }
    if (! state.there())
        return {}; // (not cached: it may appear later)
    Probe p;
    if (auto reader = openNative (file))
    {
        p.info = reader->info();
        p.backend = nativeBackendName();
    }
    if (! p.info.hasVideo)
    {
        // the system could not read the picture: ffmpeg may (a sound-only reading of the system is kept otherwise)
        auto f = probeWithFfmpeg (path);
        if (f.info.hasVideo || ! p.info.hasAudio)
            p = f;
    }
    p.state = state;
    if (p.backend.isNotEmpty() || findFfmpeg().existsAsFile())
    {
        std::lock_guard<std::mutex> lock (probeLock);
        probes[path] = p; // (without any decoder not cached: ffmpeg may be located later)
    }
    return p;
}

namespace
{
// One look at a file (runAside)
void look (const juce::String& path)
{
    const auto file = platform::localFile (path);
    const auto now = stateOf (file);
    bool first = false, settled = false, read = false, differs = false;
    {
        std::lock_guard<std::mutex> lock (watchLock);
        const auto it = watches.find (path);
        if (it == watches.end()) // (clearCaches)
            return;
        auto& w = it->second;
        first = w.seen.version == 0;
        settled = now == w.last;
        w.last = now;
        differs = first || now != w.seen.probe.state;
        read = first || (differs && (now.there() ? settled : ! w.seen.probe.info.hasVideo));
    }
    const auto p = read && now.there() ? probe (file.getFullPathName()) : Probe {};
    // the sound that was read from another file
    std::function<void()> soundReady;
    {
        std::lock_guard<std::mutex> lock (trackLock);
        if (const auto t = tracks.find (path.toStdString()); t != tracks.end() && t->second.done && now.there() && t->second.state != now)
        {
            differs = true;
            if (settled && ! t->second.outdated)
            {
                t->second.outdated = true;
                soundReady = t->second.ready;
            }
        }
    }
    {
        std::lock_guard<std::mutex> lock (watchLock);
        const auto it = watches.find (path);
        if (it == watches.end())
            return;
        auto& w = it->second;
        if (read)
            w.seen = { p, file.getFullPathName(), ! p.state.there(), ++watchVersions };
        w.looking = false;
        w.nextLook = juce::Time::getMillisecondCounterHiRes() + 1000.0;
    }
    const auto later = now.there() && differs && ! settled; // (is it still growing? nobody else may ask)
    if (read || soundReady != nullptr || later)
        juce::MessageManager::callAsync ([path, read, again = ! first, soundReady, later] {
            if (const auto& listener = watchListener(); read && listener)
                listener (path, again);
            if (soundReady)
                soundReady();
            if (later)
                juce::Timer::callAfterDelay (1050, [path] {
                    Watched w;
                    watch (path, w);
                });
        });
}
} // namespace

bool watch (const juce::String& path, Watched& out)
{
    std::lock_guard<std::mutex> lock (watchLock);
    auto& w = watches[path];
    if (w.seen.version == 0)
    {
        // (read already, by an import or by opening it in the player: known at once)
        std::lock_guard<std::mutex> l (probeLock);
        if (const auto it = probes.find (path); it != probes.end())
            w.seen = { it->second, path, false, ++watchVersions };
    }
    if (! w.looking && juce::Time::getMillisecondCounterHiRes() >= w.nextLook)
    {
        w.looking = runAside ([path] { look (path); });
    }
    if (w.seen.version == 0)
        return false;
    out = w.seen;
    return true;
}

void setWatchListener (std::function<void (const juce::String&, bool)> listener) { watchListener() = std::move (listener); }

std::map<std::string, bool> filmsThere (const std::vector<std::string>& films, int ms)
{
    struct Answers
    {
        std::mutex lock;
        std::condition_variable news;
        std::map<std::string, bool> known;
    };
    const auto answers = std::make_shared<Answers>(); // (shared: a look may outlive the question)
    std::map<juce::String, std::vector<std::string>> folders;
    std::size_t asked = 0;
    for (const auto& film : films)
        if (const auto path = utf8text::toJuce (film); juce::File::isAbsolutePath (path))
        {
            folders[juce::File (path).getParentDirectory().getFullPathName()].push_back (film);
            ++asked;
        }
        else
        {
            const std::scoped_lock lock (answers->lock);
            if (answers->known.emplace (film, false).second)
                ++asked;
        }
    for (const auto& folder : folders)
        runAside ([answers, list = folder.second] {
            for (const auto& film : list)
            {
                if (asideEnding())
                    return;
                const auto there = juce::File (utf8text::toJuce (film)).existsAsFile();
                {
                    const std::scoped_lock lock (answers->lock);
                    answers->known[film] = there;
                }
                answers->news.notify_one();
            }
        });
    std::unique_lock<std::mutex> lock (answers->lock);
    answers->news.wait_for (lock, std::chrono::milliseconds (ms), [&] { return answers->known.size() >= asked; });
    return answers->known;
}

void clearCaches()
{
    {
        std::lock_guard<std::mutex> lock (probeLock);
        probes.clear();
    }
    {
        std::lock_guard<std::mutex> lock (watchLock);
        watches.clear();
    }
    std::lock_guard<std::mutex> lock (trackLock);
    tracks.clear();
}

bool canDecodeVideo()
{
    return nativeBackendName().isNotEmpty() || findFfmpeg().existsAsFile();
}

juce::String ffmpegInstallHelp (bool forExport)
{
    juce::String s = forExport ? tr ("To export with video, install ffmpeg (free), then export again:")
                               : tr ("To read this video, install ffmpeg (free), then load the video again:");
    s << "\n";
#if JUCE_WINDOWS
    s << tr ("Windows: open a terminal and type") << "  winget install Gyan.FFmpeg\n";
#elif JUCE_MAC
    s << tr ("macOS: install Homebrew, then type in a terminal") << "  brew install ffmpeg\n";
#else
    s << "Ubuntu, Debian, Mint:  sudo apt install ffmpeg\n";
    s << "Fedora:  sudo dnf install ffmpeg-free  (" << tr ("every codec: ffmpeg from RPM Fusion") << ")\n";
    s << "Arch, Manjaro:  sudo pacman -S ffmpeg\n";
    s << "openSUSE:  sudo zypper install ffmpeg\n";
#endif
    s << tr ("Or download it from ffmpeg.org and choose \"Locate ffmpeg...\".");
    return s;
}

std::optional<FfmpegFailure> ffmpegFailure (const juce::String& path)
{
    const std::scoped_lock lock (failLock);
    if (const auto it = failures.find (path); it != failures.end())
        return it->second;
    return std::nullopt;
}

int ffmpegFailureCount() noexcept { return failureCount.load (std::memory_order_acquire); }

void setFfmpegFailureListener (std::function<void (const juce::String& path, const FfmpegFailure& failure)> listener)
{
    failureListener() = std::move (listener);
}

juce::String ffmpegFailureText (const juce::String& path, const FfmpegFailure& failure)
{
    const auto name = juce::File (path).getFileName();
    const auto code = juce::String (failure.code);
    if (failure.picture)
        return tr ("FFmpeg crashed while reading {0} (exit code {1}): the film cannot be shown or played.", { name, code });
    return tr ("FFmpeg crashed while reading the sound of {0} (exit code {1}): the film plays and exports without its sound.", { name, code });
}

juce::String cannotReadMessage (const juce::String& path)
{
    if (const auto failure = ffmpegFailure (path); failure && failure->picture) // (round 193c, Q57: it crashed)
        return ffmpegFailureText (path, *failure);
    const auto native = nativeBackendName();
    if (! findFfmpeg().existsAsFile())
    {
        if (native.isNotEmpty())
            return tr ("This system cannot read this video file ({0}).", { juce::File (path).getFileExtension().trimCharactersAtStart (".") }) + "\n" + ffmpegInstallHelp();
        return ffmpegInstallHelp();
    }
    return tr ("Neither this system nor ffmpeg could read a video in this file");
}

// ---------------------------------------------------------------------------------------------------------------
namespace
{
// The file's sound as it is now, into `tracks` (not on the message thread: the disk and the decoder take their time)
std::shared_ptr<const video::AudioTrack> readTrack (const std::string& path, const juce::File& file, const FileState& state)
{
    auto track = decodeTrack (file);
    if (asideEnding()) // (perhaps not all of it)
        return nullptr;
    std::lock_guard<std::mutex> lock (trackLock);
    auto& e = tracks[path];
    e.track = track;
    e.state = state;
    e.done = true;
    e.outdated = false;
    return track;
}
} // namespace

std::shared_ptr<const video::AudioTrack> provideTrack (const std::string& path, bool wait, std::function<void()> ready, const std::function<bool()>& cancelled)
{
    if (! wait)
    {
        std::shared_ptr<const video::AudioTrack> track;
        {
            std::lock_guard<std::mutex> lock (trackLock);
            auto& e = tracks[path];
            e.ready = ready;
            if ((! e.done || e.outdated) && ! e.pending)
                // (the look by itself: on a drive that is gone it must not hold up the sounds of other files)
                e.pending = runAside ([path, ready] {
                    const auto file = platform::localFile (path);
                    const auto state = stateOf (file);
                    soundQueue().add ([path, ready, file, state] {
                        readTrack (path, file, state);
                        {
                            std::lock_guard<std::mutex> l (trackLock);
                            tracks[path].pending = false;
                        }
                        if (ready && ! asideEnding())
                            juce::MessageManager::callAsync (ready);
                    });
                });
            if (! e.done)
                return nullptr;
            track = e.track;
        }
        Watched w; // (a file that was missing or half copied then: looked at again)
        watch (lynx::utf8text::toJuce (path), w);
        return track;
    }
    // exporting: the sound of the file as it is now, read unless this very file was read already
    struct Answer
    {
        std::mutex lock;
        std::condition_variable came;
        bool looked = false, done = false;
        std::shared_ptr<const video::AudioTrack> track;
    };
    const auto answer = std::make_shared<Answer>();
    if (! runAside ([answer, path] {
            const auto file = platform::localFile (path);
            const auto state = stateOf (file);
            {
                const std::scoped_lock lock (answer->lock);
                answer->looked = true;
            }
            std::shared_ptr<const video::AudioTrack> track;
            auto known = false;
            {
                std::lock_guard<std::mutex> lock (trackLock);
                if (const auto& e = tracks[path]; e.done && (e.state == state || (! state.there() && e.track != nullptr)))
                {
                    track = e.track;
                    known = true;
                }
            }
            if (! known)
                track = readTrack (path, file, state);
            const std::scoped_lock lock (answer->lock);
            answer->track = track;
            answer->done = true;
            answer->came.notify_all();
        }))
        return nullptr;
    const auto since = juce::Time::getMillisecondCounterHiRes();
    std::unique_lock<std::mutex> lock (answer->lock);
    while (! answer->came.wait_for (lock, std::chrono::milliseconds (50), [&answer] { return answer->done; }))
    {
        const auto looked = answer->looked;
        lock.unlock();
        if (cancelled ? cancelled() : ! looked && juce::Time::getMillisecondCounterHiRes() - since > 30000.0)
            return nullptr;
        lock.lock();
    }
    return answer->track;
}

bool extractAudioToWav (const juce::File& video, const juce::File& wav)
{
    if (! video.existsAsFile())
        return false;
    const auto p = probe (video.getFullPathName());
    if (! p.info.hasAudio)
        return false;
    if (p.backend != "ffmpeg")
        if (auto t = decodeNativeAudio (video, trackRate))
        {
            // (rollup 0.1.32 step 6: round 190rm's checked writer; the old file was deleted before a write that could fail)
            juce::String why;
            const auto ok = safewrite::writeWithHandedStream (wav, [&] (std::unique_ptr<juce::OutputStream>& stream) {
                juce::WavAudioFormat format;
                std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), t->rate, 2, 16, {}, 0));
                if (writer == nullptr)
                    return false;
                stream.release(); // (the writer owns it)
                constexpr int block = 8192;
                juce::AudioBuffer<float> buf (2, block);
                for (std::int64_t f = 0; f < t->frames(); f += block)
                {
                    const auto n = (int) std::min<std::int64_t> (block, t->frames() - f);
                    for (int i = 0; i < n; ++i)
                    {
                        buf.setSample (0, i, t->samples[(std::size_t) ((f + i) * 2)] / 32768.0f);
                        buf.setSample (1, i, t->samples[(std::size_t) ((f + i) * 2 + 1)] / 32768.0f);
                    }
                    if (! writer->writeFromAudioSampleBuffer (buf, 0, n))
                        return false;
                }
                return true;
            }, why);
            return ok && wav.getSize() > 44;
        }
    const auto ffmpeg = findFfmpeg();
    if (! ffmpeg.existsAsFile())
        return false;
    juce::ChildProcess proc;
    // round als190ka: a mono sound track stays mono (ffmpeg's mono → stereo mix puts it 3 dB down on each side; Live and the
    // sample library play a mono file at full level on both)
    juce::StringArray args { ffmpeg.getFullPathName(), "-nostdin", "-v", "quiet", "-y", "-i", video.getFullPathName(), "-vn", "-sn" };
    if (! p.report.contains (" mono,") && ! p.report.contains (", mono"))
        args.addArray (juce::StringArray { "-ac", "2" });
    args.addArray (juce::StringArray { "-c:a", "pcm_s16le", wav.getFullPathName() });
    juce::uint32 code = 0;
    if (proc.start (args, 0) && proc.waitForProcessToFinish (10 * 60 * 1000))
        code = proc.getExitCode();
    if (ffmpegCrashed (code) && retryHelps()) // (round 193c, Q57: once more with an empty GCONV_PATH)
    {
        wav.deleteFile();
        juce::ChildProcess again;
        code = 0;
        if (again.start (withEmptyGconv (args), 0) && again.waitForProcessToFinish (10 * 60 * 1000))
            code = again.getExitCode();
    }
    if (ffmpegCrashed (code))
    {
        noteFailure (video.getFullPathName(), true, code);
        wav.deleteFile(); // (a WAV up to the crash is not the film's sound)
        return false;
    }
    return wav.existsAsFile() && wav.getSize() > 44;
}

// ---------------------------------------------------------------------------------------------------------------
void scaleBgra (const std::uint8_t* src, int srcW, int srcH, int srcStride, std::uint8_t* dst, int w, int h, int dstStride) noexcept
{
    if (srcW <= 0 || srcH <= 0 || w <= 0 || h <= 0)
        return;
    if (srcW == w && srcH == h)
    {
        for (int y = 0; y < h; ++y)
        {
            auto* d = dst + (std::size_t) y * (std::size_t) dstStride;
            std::memcpy (d, src + (std::size_t) y * (std::size_t) srcStride, (std::size_t) w * 4);
            for (int x = 0; x < w; ++x)
                d[x * 4 + 3] = 255;
        }
        return;
    }
    // each target pixel averages the source pixels whose centres fall in it (at least the nearest one)
    std::vector<int> x0 ((std::size_t) w + 1);
    for (int x = 0; x <= w; ++x)
        x0[(std::size_t) x] = (int) ((std::int64_t) x * srcW / w);
    for (int y = 0; y < h; ++y)
    {
        auto ya = (int) ((std::int64_t) y * srcH / h), yb = (int) ((std::int64_t) (y + 1) * srcH / h);
        if (yb <= ya)
            yb = ya + 1;
        yb = std::min (yb, srcH);
        auto* d = dst + (std::size_t) y * (std::size_t) dstStride;
        for (int x = 0; x < w; ++x)
        {
            auto xa = x0[(std::size_t) x], xb = x0[(std::size_t) x + 1];
            if (xb <= xa)
                xb = xa + 1;
            xb = std::min (xb, srcW);
            // (a step of up to 2 source pixels per axis while shrinking a lot: quick, and still smooth enough)
            const auto stepX = std::max (1, (xb - xa) / 2), stepY = std::max (1, (yb - ya) / 2);
            std::uint32_t b = 0, g = 0, r = 0, n = 0;
            for (int sy = ya; sy < yb; sy += stepY)
            {
                const auto* row = src + (std::size_t) sy * (std::size_t) srcStride;
                for (int sx = xa; sx < xb; sx += stepX)
                {
                    const auto* px = row + sx * 4;
                    b += px[0];
                    g += px[1];
                    r += px[2];
                    ++n;
                }
            }
            d[x * 4 + 0] = (std::uint8_t) (b / n);
            d[x * 4 + 1] = (std::uint8_t) (g / n);
            d[x * 4 + 2] = (std::uint8_t) (r / n);
            d[x * 4 + 3] = 255;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
FrameDecoder::FrameDecoder() : juce::Thread ("LYNX video frames") {}

FrameDecoder::~FrameDecoder()
{
    stop();
    stopThread (4000);
}

void FrameDecoder::stop()
{
    signalThreadShouldExit();
    notify();
    std::lock_guard<std::mutex> lock (procLock);
    if (process != nullptr)
        process->kill(); // (our own child process)
}

void LetGoOfDecoder::operator() (FrameDecoder* decoder) const
{
    decoder->stop();
    if (decoder->waitForThreadToExit (200))
        delete decoder;
    else // (else, LYNX is ending: it stays as it is)
        (void) runAside ([decoder] {
            while (! decoder->waitForThreadToExit (500)) {}
            delete decoder;
        });
}

void FrameDecoder::setSource (const juce::String& p, const video::Info& i, int v)
{
    std::lock_guard<std::mutex> lock (want);
    if (p == path && v == version)
        return;
    path = p;
    version = v;
    info = i;
    restart = true;
    notify();
}

void FrameDecoder::setSize (int w, int h)
{
    std::lock_guard<std::mutex> lock (want);
    w = juce::jlimit (16, 3840, w & ~1);
    h = juce::jlimit (16, 2160, h & ~1);
    if (w == width && h == height)
        return;
    width = w;
    height = h;
    restart = true;
    notify();
}

void FrameDecoder::request (double t, bool moving)
{
    std::lock_guard<std::mutex> lock (want);
    if (std::abs (t - wantTime) < 1e-6 && moving == wantMoving)
        return;
    wantTime = t;
    wantMoving = moving;
    notify();
}

juce::Image FrameDecoder::frame (double& time)
{
    std::lock_guard<std::mutex> lock (out);
    time = shownTime;
    return shown;
}

void FrameDecoder::run()
{
    while (! threadShouldExit())
    {
        juce::String p;
        {
            std::lock_guard<std::mutex> lock (want);
            p = path;
            running = version;
        }
        if (p.isEmpty())
        {
            stopProcess();
            wait (100);
            continue;
        }
        const auto pr = probe (p);
        if (pr.backend.isNotEmpty() && pr.backend != "ffmpeg")
            if (auto reader = openNative (juce::File (p)))
            {
                runNative (*reader, p);
                continue;
            }
        runFfmpeg (p);
    }
    stopProcess();
}

// The system's decoder: seek to the wanted frame, decode forward; while playing, keep one frame ahead and skip the
// late ones. Returns when the source changes or the thread stops.
void FrameDecoder::runNative (Reader& reader, const juce::String& p)
{
    video::FrameWalk walk ([&reader] (video::FrameWalk::Frame& f) { return reader.next (f.bgra, f.w, f.h, f.time); });
    const auto readerFps = reader.info().fps;
    const auto frameDur = 1.0 / (readerFps > 1.0 && readerFps < 1000.0 ? readerFps : 30.0);
    int w = 0, h = 0;
    lastShown = -1e9;
    const auto show = [&] {
        const auto& f = walk.held();
        if (std::abs (f.time - lastShown) <= 1e-6)
            return;
        publish (f.bgra.data(), f.w, f.h, w, h, f.time);
        lastShown = f.time;
    };
    while (! threadShouldExit())
    {
        double t;
        bool moving, fresh;
        {
            std::lock_guard<std::mutex> lock (want);
            if (path != p || version != running)
                return;
            t = std::max (0.0, wantTime);
            moving = wantMoving;
            fresh = restart;
            restart = false;
            w = width;
            h = height;
        }
        if (w <= 0 || h <= 0)
        {
            wait (50);
            continue;
        }
        if (fresh)
            lastShown = -1e9; // (a new size: draw the frame again)
        // the held frame covers t: show it (once)
        if (walk.covers (t, moving, frameDur))
        {
            show();
            if (! moving || walk.isLast())
            {
                wait (moving ? 20 : 100);
                continue;
            }
        }
        // a jump back, or far ahead: seek (scrubbing); else decode on from where we are
        if (! walk.holds() || t < walk.held().time - video::FrameWalk::close || t > walk.lastRead() + 2.0)
        {
            reader.seek (t);
            walk.jumped();
        }
        // decode up to the frame of t (one frame ahead at most)
        bool interrupted = false;
        while (! threadShouldExit() && walk.isLater (t, moving, frameDur))
        {
            const auto left = walk.holds() ? walk.held().time : -1e9;
            if (! walk.advance())
                break;
            if (moving && left > lastShown + 1e-6)
                ++dropped; // decoded but never shown (late)
            {
                // the wanted time moved back / the source changed meanwhile: start over
                std::lock_guard<std::mutex> lock (want);
                if (path != p || version != running || restart || wantTime < walk.held().time - 1.0)
                {
                    interrupted = true;
                    break;
                }
                t = std::max (t, wantTime);
            }
        }
        if (interrupted)
            continue;
        if (! walk.holds())
        {
            wait (100); // unreadable here
            continue;
        }
        const auto heldTime = walk.held().time;
        if (heldTime <= t + video::FrameWalk::close || ! moving)
            show(); // (a still before the video's first frame shows the first frame)
        if (moving)
        {
            // until the held frame is due (ahead), or until the next one is (shown)
            const auto due = heldTime > t ? heldTime : heldTime + frameDur;
            wait (juce::jlimit (1, 20, (int) std::ceil ((due - t) * 1000.0)));
        }
        else
            wait (100);
    }
}

// ffmpeg (the program): one process per stretch of playback; a still (stopped transport) is one frame.
void FrameDecoder::runFfmpeg (const juce::String& entry)
{
    double streamStart = -1.0, nextTime = 0.0, eofTime = -1.0, fps = 30.0, runIn = 0.0;
    int w = 0, h = 0;
    bool streaming = false;
    juce::String current;
    std::vector<std::uint8_t> bytes;
    lastShown = -1e9;
    while (! threadShouldExit())
    {
        double t;
        bool moving, fresh;
        juce::String p;
        {
            std::lock_guard<std::mutex> lock (want);
            t = std::max (0.0, wantTime);
            moving = wantMoving;
            fresh = restart;
            restart = false;
            p = version == running ? path : juce::String(); // (the same file read anew: as another one)
            if (fresh)
            {
                w = std::min (width, 1920);
                h = std::min (height, 1080);
                fps = info.fps > 1.0 && info.fps < 240.0 ? info.fps : 30.0;
                runIn = info.start > -1.0 ? std::max (0.0, -info.start) : 0.0;
            }
        }
        if (p != entry)
        {
            stopProcess();
            {
                std::lock_guard<std::mutex> lock (want);
                restart = true; // (the next source's loop starts fresh)
            }
            return;
        }
        if (p.isEmpty() || w <= 0 || h <= 0)
        {
            stopProcess();
            streaming = false;
            wait (100);
            continue;
        }
        const auto frameTime = 1.0 / fps;
        if (fresh)
        {
            eofTime = -1.0;
            lastShown = -1e9;
        }
        bytes.resize ((std::size_t) w * (std::size_t) h * 4);
        if (! moving)
        {
            if (std::abs (t - lastShown) < 0.0005) // (any other place can be another frame: they are not all the same length)
            {
                if (streaming)
                {
                    stopProcess();
                    streaming = false;
                }
                wait (50);
                continue;
            }
            startProcess (p, t, runIn, w, h, fps, false);
            current = p;
            streaming = false;
            if (readFrame (bytes))
                publish (bytes.data(), w, h, w, h, t);
            lastShown = t; // (past the end: the last frame stays)
            stopProcess();
            continue;
        }
        if (! streaming && eofTime >= 0.0 && p == current && t >= eofTime - frameTime)
        {
            wait (50);
            continue;
        }
        if (! streaming || p != current || t < streamStart - 1e-3 || t > nextTime + 1.0)
        {
            startProcess (p, t, runIn, w, h, fps, true);
            current = p;
            streamStart = t;
            nextTime = std::floor (t * fps + 0.001) / fps; // (its first picture is the one showing at t: that one's own start)
            eofTime = -1.0;
            streaming = process != nullptr;
            if (! streaming)
            {
                wait (200);
                continue;
            }
        }
        if (nextTime > t + 0.04)
        {
            wait (juce::jlimit (2, 30, (int) ((nextTime - t - 0.04) * 1000.0)));
            continue;
        }
        if (! readFrame (bytes))
        {
            stopProcess();
            streaming = false;
            eofTime = nextTime;
            continue;
        }
        const auto ft = nextTime;
        // (read ahead, shown when it is due: it used to come up to 40 ms before its sound)
        for (auto due = false; ! due && ! threadShouldExit();)
        {
            {
                std::lock_guard<std::mutex> lock (want);
                due = ! wantMoving || restart || path != entry || wantTime >= ft - 0.004 || wantTime < ft - 0.2;
                t = std::max (0.0, wantTime);
            }
            if (! due)
                wait (juce::jlimit (1, 20, (int) std::ceil ((ft - t) * 1000.0)));
        }
        nextTime += frameTime;
        if (nextTime <= t)
        {
            ++dropped;
            continue; // late: on to the frame of now
        }
        publish (bytes.data(), w, h, w, h, ft);
        lastShown = ft;
    }
}

void FrameDecoder::startProcess (const juce::String& p, double t, double runIn, int w, int h, double fps, bool moving)
{
    stopProcess();
    const auto ffmpeg = findFfmpeg();
    if (! ffmpeg.existsAsFile())
        return;
    // Round 193c (#404): the picture showing at `t` is the last one that started by then, however long its frame is (a phone's
    // frames are not all the same length, a still can last seconds). -ss alone gives the next one: so the reading starts before
    // `t`, -noaccurate_seek keeps the pictures before that, and fps with round=up holds each until the next has started.
    // + 1 ms: Matroska's times are rounded to that. `runIn`: the sound starts before the picture's 0, and -ss counts from there.
    // Playing: from the start of the frame at `t` in the file's even rate (nextTime), so an even film's frames come exactly.
    const auto at = (moving ? std::floor (t * fps + 0.001) / fps : t) + 0.001;
    const auto before = std::min (0.5, at);
    juce::StringArray args { ffmpeg.getFullPathName(), "-nostdin", "-v", "quiet", "-noaccurate_seek", "-ss", juce::String (at - before + runIn, 6), "-i", p, "-an", "-sn" };
    if (! moving)
        args.addArray ({ "-frames:v", "1" });
    args.addArray ({ "-vf", "setpts=PTS-" + juce::String (before, 6) + "/TB,fps=" + (moving ? juce::String (fps, 6) : juce::String ("1000")) + ":start_time=0:round=up,scale=" + juce::String (w) + ":" + juce::String (h) + ":flags=bilinear",
                     "-pix_fmt", "bgra", "-f", "rawvideo", "-" });
    auto proc = std::make_unique<juce::ChildProcess>();
    if (! proc->start (args, juce::ChildProcess::wantStdOut))
        return;
    std::lock_guard<std::mutex> lock (procLock);
    process = std::move (proc);
}

void FrameDecoder::stopProcess()
{
    std::unique_ptr<juce::ChildProcess> old;
    {
        std::lock_guard<std::mutex> lock (procLock);
        old = std::move (process);
    }
    if (old != nullptr && old->isRunning())
        old->kill();
}

bool FrameDecoder::readFrame (std::vector<std::uint8_t>& bytes)
{
    std::size_t got = 0;
    while (got < bytes.size() && ! threadShouldExit())
    {
        juce::ChildProcess* p;
        {
            std::lock_guard<std::mutex> lock (procLock);
            p = process.get();
        }
        if (p == nullptr)
            return false;
        const auto n = p->readProcessOutput (bytes.data() + got, (int) std::min<std::size_t> (bytes.size() - got, (std::size_t) 1 << 20));
        if (n <= 0)
            return false;
        got += (std::size_t) n;
    }
    return got == bytes.size();
}

void FrameDecoder::publish (const std::uint8_t* bgra, int srcW, int srcH, int w, int h, double t)
{
    if (bgra == nullptr || srcW <= 0 || srcH <= 0)
        return;
    // never larger than the source (the window scales up when it draws)
    if (w > srcW || h > srcH)
    {
        w = srcW;
        h = srcH;
    }
    // a buffer neither shown nor still held by a window (the UI keeps the frame it drew)
    juce::Image* free = nullptr;
    for (auto& img : pool)
        if (img.isValid() && img.getWidth() == w && img.getHeight() == h && img.getReferenceCount() == 1)
            free = &img;
    if (free == nullptr)
    {
        auto* slot = &pool[0];
        for (auto& img : pool)
            if (img.isNull() || img.getReferenceCount() == 1)
                slot = &img;
        *slot = juce::Image (juce::Image::ARGB, w, h, false);
        free = slot;
    }
    auto back = *free;
    {
        juce::Image::BitmapData data (back, juce::Image::BitmapData::writeOnly);
        scaleBgra (bgra, srcW, srcH, srcW * 4, data.getLinePointer (0), w, h, data.lineStride);
    }
    {
        std::lock_guard<std::mutex> lock (out);
        shown = back;
        shownTime = t;
    }
    ++frames;
}

// ---------------------------------------------------------------------------------------------------------------
// Compressed audio files as samples (round 190ud, issue #375)
bool extractSoundFileToWav (const juce::File& file, const juce::File& wav, bool& noDecoder)
{
    noDecoder = false;
    if (! file.existsAsFile())
        return false;
    auto writeFloat = [&wav] (const std::vector<float>& data, int channels, double rate) {
        juce::String why;
        return safewrite::writeWithHandedStream (wav, [&] (std::unique_ptr<juce::OutputStream>& stream) {
                   juce::WavAudioFormat format;
                   std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), rate, (unsigned int) channels, 32, {}, 0));
                   if (writer == nullptr)
                       return false;
                   stream.release(); // (the writer owns it)
                   const auto frames = (std::int64_t) (data.size() / (std::size_t) channels);
                   constexpr int block = 8192;
                   juce::AudioBuffer<float> buf (channels, block);
                   for (std::int64_t f = 0; f < frames; f += block)
                   {
                       const auto n = (int) std::min<std::int64_t> (block, frames - f);
                       for (int c = 0; c < channels; ++c)
                       {
                           auto* d = buf.getWritePointer (c);
                           for (int i = 0; i < n; ++i)
                               d[i] = data[(std::size_t) ((f + i) * channels + c)];
                       }
                       if (! writer->writeFromAudioSampleBuffer (buf, 0, n))
                           return false;
                   }
                   return true;
               }, why)
               && wav.getSize() > 44;
    };
    {
        std::vector<float> data;
        int channels = 0;
        double rate = 0.0;
        if (decodeNativeSamples (file, data, channels, rate) && channels > 0 && rate > 0.0 && ! data.empty())
            return writeFloat (data, channels, rate);
    }
    const auto ffmpeg = findFfmpeg();
    if (! ffmpeg.existsAsFile())
    {
        noDecoder = nativeBackendName().isEmpty(); // (Windows / macOS: the system's decoder could not read it)
        return false;
    }
    // 32-bit float at the file's own rate and channels: what ffmpeg's decoder gives (AAC decodes to float), unrounded
    juce::ChildProcess proc;
    const juce::StringArray args { ffmpeg.getFullPathName(), "-nostdin", "-v", "quiet", "-y", "-i", file.getFullPathName(), "-vn", "-sn", "-dn",
                                   "-map", "0:a:0", "-c:a", "pcm_f32le", "-f", "wav", wav.getFullPathName() };
    if (! proc.start (args, 0))
        return false;
    if (! proc.waitForProcessToFinish (10 * 60 * 1000))
    {
        proc.kill(); // (our own child)
        wav.deleteFile();
        return false;
    }
    return proc.getExitCode() == 0 && wav.existsAsFile() && wav.getSize() > 44;
}

juce::String soundFileMessage (const juce::File& file, bool noDecoder)
{
    const auto type = file.getFileExtension().trimCharactersAtStart (".").toUpperCase();
    if (noDecoder)
    {
        juce::String s = tr ("LYNX SHARE reads {0} files on Linux with ffmpeg, which is not installed. Install it (free), then load the file again:",
                             { type });
        s << "\n\n";
        s << "Ubuntu, Debian, Mint:  sudo apt install ffmpeg\n";
        s << "Fedora:  sudo dnf install ffmpeg-free  (" << tr ("every codec: ffmpeg from RPM Fusion") << ")\n";
        s << "Arch, Manjaro:  sudo pacman -S ffmpeg\n";
        s << "openSUSE:  sudo zypper install ffmpeg";
        return s;
    }
    return tr ("{0} could not be read: {1}", { file.getFileName(), tr ("the audio in this file could not be decoded (convert it to WAV, then try again)") });
}

#if ! JUCE_WINDOWS
// (macOS: JUCE's CoreAudioFormat reads M4A / AAC itself, before the sample library asks for this)
bool decodeNativeSamples (const juce::File&, std::vector<float>&, int&, double&) { return false; }
#endif

#if ! JUCE_WINDOWS && ! JUCE_MAC
// Linux: no system decoder (ffmpeg only)
std::unique_ptr<Reader> openNative (const juce::File&) { return nullptr; }
std::shared_ptr<const video::AudioTrack> decodeNativeAudio (const juce::File&, double) { return nullptr; }
juce::String nativeBackendName() { return {}; }
#endif
} // namespace lynx::media
