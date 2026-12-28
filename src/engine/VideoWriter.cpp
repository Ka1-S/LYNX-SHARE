#include "engine/VideoWriter.h"

#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <tuple>

#include <juce_audio_formats/juce_audio_formats.h>

#include "core/Song.h"
#include "core/VideoExport.h"
#include "engine/SafeText.h"
#include "platform/Paths.h"
#include "ui/I18n.h"

namespace lynx::videowriter
{
namespace
{
std::atomic<bool> stopping { false };
std::atomic<bool> cancelling { false }; // (round 193c, Q61: the user's Cancel)
std::atomic<int> writing { 0 };
std::atomic<int> askingDisk { 0 }; // (a network drive that is gone may never answer)
std::mutex runningLock;
std::vector<juce::ChildProcess*> running; // (stopAll ends them: reading from an ffmpeg that waits for such a drive never returns)

// ffmpeg with these arguments; its log. `code` = its exit code (-1: it did not start, or LYNX is going)
juce::String run (const juce::StringArray& args, int& code)
{
    code = -1;
    if (stopping || cancelling)
        return {};
    juce::ChildProcess p;
    if (! p.start (args, juce::ChildProcess::wantStdErr | juce::ChildProcess::wantStdOut))
        // (round 190zc-W, 763da0: translated, with the next step)
        return tr ("ffmpeg did not start. Check that it is installed, or choose Locate ffmpeg... in the Video player again.");
    {
        const std::scoped_lock lock (runningLock);
        running.push_back (&p);
    }
    const juce::ScopeGuard notRunning { [&p] {
        const std::scoped_lock lock (runningLock);
        std::erase (running, &p);
    } };
    // (read as it runs: a full pipe would stall ffmpeg)
    juce::MemoryOutputStream log;
    char buffer[4096];
    while (p.isRunning())
    {
        if (stopping || cancelling)
        {
            p.kill();
            p.waitForProcessToFinish (2000);
            return {};
        }
        if (const auto n = p.readProcessOutput (buffer, sizeof (buffer)); n > 0)
            log.write (buffer, (size_t) n);
        else
            juce::Thread::sleep (20);
    }
    for (int n; (n = p.readProcessOutput (buffer, sizeof (buffer))) > 0;)
        log.write (buffer, (size_t) n);
    code = (int) p.getExitCode();
    return log.toString();
}

double lengthOf (const Mix& mix)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    if (std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (mix.file)); r != nullptr && r->sampleRate > 0)
        return (double) r->lengthInSamples / r->sampleRate;
    return mix.seconds > 0.0 ? mix.seconds : infoOf (mix.file).duration;
}

juce::String seconds (double v) { return juce::String (v, 6); }

juce::StringArray program() { return { findFfmpeg().getFullPathName(), "-hide_banner", "-nostdin", "-y" }; }

juce::StringArray soundCodec() { return { "-c:a", "aac", "-b:a", "320k" }; }

// the parts of one video: all of one size, rate and kind of colours, so they can be joined as they are
struct PartWriter
{
    juce::File folder;
    vtime::Rate rate;
    int width = 0, height = 0;
    juce::String codec { "libx264" }, matrix;
    std::map<juce::String, video::Info> files;
    std::map<std::tuple<std::string, std::int64_t, std::int64_t>, juce::String> made; // (the same part again: "Play" twice)
    juce::String log;

    double fps() const { return rate.fps(); }
    juce::String rateText() const { return juce::String (rate.num) + "/" + juce::String (rate.den); }

    juce::StringArray encoder() const
    {
        return codec == "libx264" ? juce::StringArray { "-c:v", codec, "-crf", "16", "-preset", "medium" } : juce::StringArray { "-c:v", codec, "-q:v", "2" };
    }

    // what every part ends with, so that the joined file's one description is true for all of them
    juce::String ending() const
    {
        return "setsar=1,format=yuv420p,setparams=range=tv:color_primaries=" + matrix + ":color_trc=" + matrix + ":colorspace=" + matrix;
    }
    // the scaler's names for the colours (a file that does not tell them: by its size, as players do)
    static juce::String scalerName (const juce::String& name, int height)
    {
        if (name.isEmpty())
            return height >= 720 ? "bt709" : "bt601";
        return name == "bt709" || name == "smpte240m" || name == "fcc" ? name : name.startsWith ("bt2020") ? juce::String ("bt2020") : juce::String ("bt601");
    }

    bool encode (const videoexport::Shot& shot, const juce::File& to)
    {
        auto a = program();
        juce::String filter;
        if (shot.path.empty())
        {
            a.addArray ({ "-f", "lavfi", "-i", "color=c=black:s=" + juce::String (width) + "x" + juce::String (height) + ":r=" + rateText() });
            filter = ending();
        }
        else
        {
            const auto& info = files[utf8text::toJuce (shot.path)];
            // ffmpeg starts a little earlier and the frames before `from` are left out here: a picture that stands for a
            // while (a slow or uneven frame rate) is still the right one at the first frame
            const auto early = juce::jlimit (2.0, 30.0, info.fps > 0.0 ? 2.0 / info.fps : 2.0);
            const auto skip = (std::int64_t) std::min (std::floor (shot.from * fps() + 1e-6), std::ceil (early * fps()));
            // (a sound that starts a little before 0, as .mkv files have it, is what ffmpeg counts from: the picture would come late)
            const auto runIn = info.start < 0.0 && info.start > -1.0 ? std::max (0.0, -info.start - 0.0005) : 0.0;
            const auto start = std::max (0.0, shot.from - (double) skip / fps()) + runIn;
            if (start > 0.0)
                a.addArray ({ "-ss", seconds (start) });
            a.addArray ({ "-i", utf8text::toJuce (shot.path) });
            const auto size = videoexport::fit (juce::roundToInt (info.width * info.pixelAspect), info.height, width, height);
            filter << "fps=" << rateText() << ":start_time=0,tpad=stop=-1:stop_mode=clone,trim=start_frame=" << skip << ",setpts=PTS-STARTPTS,scale=" << size.width << ":"
                   << size.height << ":in_color_matrix=" << scalerName (info.matrix, info.height)
                   << ":out_color_matrix=" << scalerName (matrix, height) << ":out_range=tv,pad=" << width << ":" << height << ":" << size.x << ":" << size.y << ":black," << ending();
        }
        a.addArray ({ "-map", "0:v:0", "-vf", filter, "-frames:v", juce::String (shot.frames), "-an" });
        a.addArray ({ "-r", rateText() }); // (the filters lose it, and ffmpeg would take the file's own rate)
        a.addArray (encoder());
        a.add (to.getFullPathName());
        int code = 0;
        log = run (a, code);
        return code == 0 && to.existsAsFile();
    }

    // the part's file name in `folder` (empty: it failed, `log` says how)
    juce::String make (const videoexport::Shot& shot)
    {
        const auto key = std::make_tuple (shot.path, (std::int64_t) std::llround (shot.from * 1e6), shot.frames);
        if (const auto there = made.find (key); there != made.end())
            return there->second;
        const auto name = juce::String ((int) made.size()) + ".mp4";
        const auto to = folder.getChildFile (name);
        if (! encode (shot, to))
            return {};
        if (! shot.path.empty() && log.contains ("Output file is empty")) // the clip goes on after its file's last picture
        {
            auto black = shot;
            black.path.clear();
            if (! encode (black, to))
                return {};
        }
        return made[key] = name;
    }
};

juce::String failed (const juce::String& log)
{
    return tr ("FFmpeg could not write the video (check the folder and the free disk space):") + "\n" + log.trim().getLastCharacters (600);
}

juce::String writeParts (const std::vector<videoexport::Shot>& shots, const vtime::Rate& rate, const Mix& mix, double audio, double total, const juce::File& to)
{
    PartWriter w;
    w.rate = rate;
    for (const auto& s : shots)
    {
        const auto path = utf8text::toJuce (s.path);
        if (path.isEmpty() || w.files.count (path) != 0)
            continue;
        const auto info = infoOf (juce::File (path));
        if (! info.hasVideo)
            return stopping ? juce::String() : tr ("Could not read {0}", { path });
        w.files[path] = info;
        if (w.width == 0) // the first clip's size (even: the encoder's rule), the others are fitted into it
        {
            w.width = juce::jmax (2, juce::roundToInt (info.width * info.pixelAspect) / 2 * 2);
            w.height = juce::jmax (2, info.height / 2 * 2);
            w.matrix = info.height >= 720 ? "bt709" : "smpte170m";
        }
    }
    if (w.width == 0)
        return tr ("The project has no video clip");

    w.folder = to.getSiblingFile (to.getFileNameWithoutExtension() + "-parts").getNonexistentSibling();
    if (const auto made = w.folder.createDirectory(); made.failed())
        return failed (made.getErrorMessage());
    const juce::ScopeGuard cleanUp { [&w] { w.folder.deleteRecursively(); } };

    juce::String list ("ffconcat version 1.0\n");
    const auto makeAll = [&] {
        w.made.clear();
        list = "ffconcat version 1.0\n";
        for (const auto& s : shots)
        {
            const auto name = w.make (s);
            if (name.isEmpty())
                return false;
            list << "file " << name << "\nduration " << juce::String ((double) s.frames / rate.fps(), 9) << "\n";
        }
        return true;
    };
    if (! makeAll())
    {
        if (stopping)
            return {};
        if (! w.made.empty()) // (a later part: a full disk, a damaged file)
            return failed (w.log);
        w.codec = "mpeg4"; // (this ffmpeg has no H.264 encoder: MPEG-4 Part 2)
        if (! makeAll())
            return stopping ? juce::String() : failed (w.log);
    }
    const auto listFile = w.folder.getChildFile ("list.txt");
    if (! listFile.replaceWithText (list, false, false, "\n"))
        return failed (listFile.getFullPathName());
    auto a = program();
    a.addArray ({ "-f", "concat", "-i", listFile.getFullPathName(), "-i", mix.file.getFullPathName(), "-map", "0:v:0", "-map", "1:a:0", "-c:v", "copy" });
    if (total > audio)
        a.addArray ({ "-af", "apad" });
    a.addArray (soundCodec());
    a.addArray ({ "-t", seconds (total), to.getFullPathName() });
    int code = 0;
    const auto log = run (a, code);
    return code == 0 && to.existsAsFile() ? juce::String() : failed (log);
}

juce::String writeTo (const Song& song, const exportopts::Options& o, const Mix& mix, const juce::File& to)
{
    if (! findFfmpeg().existsAsFile())
        return tr ("Needs FFmpeg");
    const auto audio = lengthOf (mix);
    if (audio <= 0.0)
        return tr ("Could not read {0}", { mix.file.getFullPathName() });
    const auto played = videoexport::sections (song, o, mix.delay);
    const auto total = videoexport::length (song, o, played, audio);
    const auto parts = videoexport::picture (song.videoTracks, played, total);
    auto any = false;
    for (const auto& p : parts)
        if (const auto file = utf8text::toJuce (p.path); file.isNotEmpty())
        {
            any = true;
            ++askingDisk;
            const auto there = juce::File (file).existsAsFile();
            --askingDisk;
            if (stopping)
                return {};
            if (! there)
                return tr ("Could not read {0}", { file });
        }
    if (! any)
        return tr ("The project has no video clip");

    if (! mix.section && videoexport::copies (parts, song.video.rate.fps()))
    {
        // the picture as it is (no re-encode, no quality loss)
        auto a = program();
        a.addArray ({ "-i", utf8text::toJuce (parts.front().path), "-i", mix.file.getFullPathName(), "-map", "0:v:0", "-map", "1:a:0", "-c:v", "copy" });
        if (total > audio) // (issue #579: the picture goes on after the music, in silence)
            a.addArray ({ "-af", "apad" });
        a.addArray (soundCodec());
        a.addArray ({ "-t", seconds (total), to.getFullPathName() });
        int code = 0;
        run (a, code);
        if (code == 0 && to.existsAsFile())
            return {};
        to.deleteFile(); // (a picture this kind of file can't hold: it is encoded)
    }
    return writeParts (videoexport::shots (parts, total, song.video.rate.fps()), song.video.rate, mix, audio, total, to);
}
} // namespace

video::Info infoOf (const juce::File& file)
{
    int code = 0;
    return video::parseFfmpegReport (run ({ findFfmpeg().getFullPathName(), "-hide_banner", "-nostdin", "-i", file.getFullPathName() }, code).toStdString());
}

juce::String write (const Song& song, const exportopts::Options& o, const Mix& mix, const juce::File& out, bool* stopped)
{
    ++writing;
    const auto to = out.getSiblingFile (out.getFileNameWithoutExtension() + "-unfinished" + out.getFileExtension()).getNonexistentSibling();
    auto error = writeTo (song, o, mix, to);
    if (error.isEmpty() && ! stopping && ! cancelling && ! to.replaceFileIn (out)) // (the older file goes only when the new one takes its place)
        error = tr ("Could not write {0}", { out.getFullPathName() });
    to.deleteFile();
    if (stopped != nullptr)
        *stopped = stopping || cancelling;
    --writing;
    return error;
}

void cancel()
{
    cancelling = true;
    const std::scoped_lock lock (runningLock);
    for (auto* p : running)
        p->kill();
}

bool cancelled() noexcept { return cancelling; }
void resetCancel() noexcept { cancelling = false; }

bool stopAll()
{
    stopping = true;
    {
        const std::scoped_lock lock (runningLock);
        for (auto* p : running)
            p->kill();
    }
    for (int i = 0; i < 500 && writing > (i < 30 ? 0 : askingDisk.load()); ++i)
        juce::Thread::sleep (10);
    return writing == 0;
}
} // namespace lynx::videowriter
