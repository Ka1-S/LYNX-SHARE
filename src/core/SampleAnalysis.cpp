#include "core/SampleAnalysis.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

#include "core/AutoWarp.h"
#include "core/ClipWarp.h"
#include "core/AudioFeatures.h"
#include "core/Instruments.h"
#include "core/KeyDetect.h"
#include "core/Loudness.h"
#include "core/Song.h"
#include "core/TempoDetect.h"
#include "core/ValueMath.h"
#include "core/WarpEdit.h"

namespace lynx::sampleanalysis
{
// --- keys ---------------------------------------------------------------------------------------------------------------
std::string camelot (const keyfollow::LoopKey& key)
{
    // the wheel steps by fifths: C major 8B, G major 9B…; a minor key sits beside its relative major (A minor 8A)
    const auto fifths = (((key.root % 12) + 12) % 12) * 7 % 12; // C 0, G 1, D 2, A 3…
    const auto number = (fifths + (key.minor ? 4 : 7)) % 12 + 1;
    return std::to_string (number) + (key.minor ? "A" : "B");
}

keyfollow::LoopKey relativeKey (const keyfollow::LoopKey& key)
{
    const auto root = ((key.root % 12) + 12) % 12;
    return key.minor ? keyfollow::LoopKey { (root + 3) % 12, false } : keyfollow::LoopKey { (root + 9) % 12, true };
}

std::string rootName (const keyfollow::LoopKey& key)
{
    static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((key.root % 12) + 12) % 12];
}

TuneHint tuneHint (const keyfollow::LoopKey& key) { return { rootName (key), key.minor ? "Minor" : "Major" }; }

// --- tempo ------------------------------------------------------------------------------------------------------------
double projectTempoFor (double bpm) noexcept { return bpm > 0.0 ? std::clamp (bpm, minTempo, maxTempo) : 0.0; }
// (the tempo control's own ÷2 / ×2, core/ValueMath)
double halfTempo (double bpm) noexcept { return bpm > 0.0 ? controls::halfTempo (bpm) : 0.0; }
double doubleTempo (double bpm) noexcept { return bpm > 0.0 ? controls::doubleTempo (bpm) : 0.0; }

double barsAt (double seconds, double bpm, int beatsPerBar) noexcept
{
    if (! (seconds > 0.0) || ! (bpm > 0.0) || beatsPerBar <= 0)
        return 0.0;
    return seconds * bpm / 60.0 / (double) beatsPerBar;
}

std::string barsText (double bars)
{
    if (! (bars > 0.0))
        return {};
    // whole within 2 % of a beat in 4/4 (0.005 bar): "16 bars"; else one decimal
    char buf[32];
    if (std::abs (bars - std::round (bars)) < 0.005)
    {
        const auto n = (long long) std::llround (bars);
        std::snprintf (buf, sizeof (buf), n == 1 ? "%lld bar" : "%lld bars", n);
    }
    else
        std::snprintf (buf, sizeof (buf), "%.1f bars", bars);
    return buf;
}

// --- loudness ---------------------------------------------------------------------------------------------------------
Loudness measureLoudness (const SampleData& audio)
{
    Loudness out;
    const auto frames = audio.frames();
    if (frames == 0 || ! (audio.sampleRate > 0.0))
        return out;
    loudness::Meter meter;
    meter.prepare (audio.sampleRate);
    const auto* l = audio.leftData();
    const auto* r = audio.rightData(); // (mono: the same channel)
    constexpr std::size_t block = 4096;
    for (std::size_t at = 0; at < frames; at += block)
    {
        const auto n = (int) std::min (block, frames - at);
        meter.process (l + at, r + at, n);
    }
    meter.flushTruePeak();
    out.integratedLufs = meter.integratedLoudness();
    out.truePeakDb = meter.truePeakDb();
    out.samplePeakDb = meter.samplePeakDb();
    out.rangeLu = meter.loudnessRange();
    return out;
}

// --- the analysis -------------------------------------------------------------------------------------------------------
Span excerptOf (double totalSeconds) noexcept
{
    const auto length = loopanalysis::maxSeconds + 5.0; // (over maxSeconds: the detectors read it as a stretch, not a loop)
    if (! (totalSeconds > loopanalysis::maxSeconds))
        return { 0.0, std::max (0.0, totalSeconds) };
    if (totalSeconds <= length)
        return { 0.0, totalSeconds };
    const auto start = std::min (totalSeconds * 0.25, totalSeconds - length);
    return { start, length };
}

double gridPhase (const SampleData& audio, double bpm)
{
    const auto frames = audio.frames();
    if (! (bpm > 0.0) || ! (audio.sampleRate > 0.0) || frames < 1024)
        return 0.0;
    const auto beat = 60.0 / bpm;
    const auto hop = (double) std::max<long long> (16, std::llround (0.005 * audio.sampleRate)) / audio.sampleRate;
    // the whole band's onset curve and the bass band's (a 2-pole low-pass at 150 Hz, run twice), each scaled to its peak
    const auto* l = audio.leftData();
    const auto* r = audio.isStereo() ? audio.rightData() : nullptr;
    const auto whole = tempodetect::onsetCurve (l, r, frames, audio.sampleRate, hop);
    std::vector<float> low (frames);
    {
        const auto w = 2.0 * 3.141592653589793 * 150.0 / audio.sampleRate;
        const auto a = w / (1.0 + w);
        double y1 = 0.0, y2 = 0.0, y3 = 0.0, y4 = 0.0;
        for (std::size_t i = 0; i < frames; ++i)
        {
            const auto x = r != nullptr ? 0.5 * ((double) l[i] + (double) r[i]) : (double) l[i];
            y1 += a * (x - y1);
            y2 += a * (y1 - y2);
            y3 += a * (y2 - y3);
            y4 += a * (y3 - y4);
            low[i] = (float) y4;
        }
    }
    const auto bass = tempodetect::onsetCurve (low.data(), nullptr, frames, audio.sampleRate, hop);
    const auto n = std::min (whole.size(), bass.size());
    if (n < 8)
        return 0.0;
    const auto peakOf = [n] (const std::vector<float>& c) {
        float m = 0.0f;
        for (std::size_t i = 0; i < n; ++i)
            m = std::max (m, c[i]);
        return m > 0.0f ? 1.0f / m : 0.0f;
    };
    const auto kw = peakOf (whole), kb = peakOf (bass);
    std::vector<double> c (n);
    for (std::size_t i = 0; i < n; ++i)
        c[i] = (double) whole[i] * kw + 2.0 * (double) bass[i] * kb;
    const auto at = [&c, n, hop] (double t) {
        const auto x = t / hop;
        const auto i = (std::size_t) x;
        if (i + 1 >= n)
            return 0.0;
        const auto f = x - (double) i;
        return c[i] * (1.0 - f) + c[i + 1] * f;
    };
    const auto total = (double) frames / audio.sampleRate;
    auto best = 0.0, bestScore = -1.0;
    for (auto phase = 0.0; phase < beat; phase += hop)
    {
        double score = 0.0;
        for (auto t = phase; t < total; t += beat)
            score += at (t);
        if (score > bestScore + 1.0e-9)
        {
            bestScore = score;
            best = phase;
        }
    }
    return best;
}

Report analyse (const SampleData& audio, const std::string& fileName, const std::function<bool()>& cancelled)
{
    auto out = analyseValues (audio, fileName, cancelled);
    if (! out.valid || (cancelled && cancelled()))
        return out;
    // round 190zk-C: what the panel draws to check the result (the beat grid, the key per section) and the key's
    // neighbours. The detectors read the whole file (the key: its first 4 minutes, as above).
    const features::Mono all { audio.leftData(), audio.isStereo() ? audio.rightData() : nullptr, audio.frames(), audio.sampleRate };
    const auto& res = out.loop;
    if (res.bpm > 0.0)
        out.gridStart = res.wholeBeats || res.tempoSource == loopanalysis::TempoSource::acid ? 0.0 : gridPhase (audio, res.bpm);
    if (res.key && res.keySource != loopanalysis::KeySource::name)
    {
        const auto k = keydetect::detect (all, {}, cancelled);
        out.keyAlternatives = keydetect::alternatives (k, *res.key, 3);
    }
    if (out.seconds >= 40.0 && ! (cancelled && cancelled()))
        out.keySections = keydetect::sections (all, 20.0, {}, cancelled);
    out.valid = ! (cancelled && cancelled());
    return out;
}

Report analyseValues (const SampleData& audio, const std::string& fileName, const std::function<bool()>& cancelled)
{
    Report out;
    const auto frames = audio.frames();
    if (frames == 0 || ! (audio.sampleRate > 0.0))
        return out;
    out.valid = true;
    out.sampleRate = audio.sampleRate;
    out.stereo = audio.isStereo();
    out.seconds = (double) frames / audio.sampleRate;
    out.loudness = measureLoudness (audio);

    // the detectors read mono (as the Browser's worker hands them: core/LoopAnalysis)
    const auto span = excerptOf (out.seconds);
    const auto from = std::min (frames, (std::size_t) std::llround (span.start * audio.sampleRate));
    const auto count = std::min (frames - from, (std::size_t) std::llround (span.seconds * audio.sampleRate));
    SampleData mono;
    mono.sampleRate = audio.sampleRate;
    mono.acidBeats = audio.acidBeats;
    mono.left.resize (count);
    const auto* l = audio.leftData() + from;
    const auto* r = audio.rightData() + from;
    for (std::size_t i = 0; i < count; ++i)
        mono.left[i] = 0.5f * (l[i] + r[i]);

    // the key of the whole file (up to 4 minutes, from its start: a key is heard over the whole piece), sure or not
    const auto wholeKey = [&] (loopanalysis::Result& res) {
        if (res.key)
            return;
        const features::Mono all { audio.leftData(), audio.isStereo() ? audio.rightData() : nullptr, frames, audio.sampleRate };
        if (const auto k = keydetect::detect (all, {}, cancelled); k.key)
        {
            res.key = k.key;
            res.keyConfidence = k.confidence;
            res.keySource = loopanalysis::KeySource::detected;
            out.keyUnsure = ! k.sure;
        }
    };
    if (out.seconds <= loopanalysis::maxSeconds)
    {
        out.loop = loopanalysis::analyse (mono, fileName);
        // no loop of whole beats (an excerpt, a take): the "Detect tempo" detector's tempo when its pulse is clear
        if (out.loop.bpm <= 0.0 && out.seconds >= 8.0 && ! (cancelled && cancelled()))
        {
            tempodetect::Options o;
            o.snapToLength = false;
            o.cancelled = cancelled;
            if (const auto t = tempodetect::detect (mono.left.data(), nullptr, mono.left.size(), mono.sampleRate, o); t.bpm > 0.0 && t.confidence >= 0.35)
            {
                out.loop.bpm = t.bpm;
                out.loop.tempoConfidence = t.confidence;
                out.loop.tempoSource = loopanalysis::TempoSource::detected;
                out.loop.beats = out.seconds * t.bpm / 60.0;
                out.loop.wholeBeats = false;
            }
        }
        if (! (cancelled && cancelled()))
            wholeKey (out.loop);
        out.valid = ! (cancelled && cancelled());
        return out;
    }

    // a whole beat or song: the name first (as for a loop: a tempo or a key written in it wins), then the stretch's
    // audio; the ACID beats of a long file count too (they cover the whole file)
    out.excerpt = true;
    out.excerptStart = span.start;
    out.excerptSeconds = (double) count / audio.sampleRate;
    auto& res = out.loop;
    res.seconds = out.seconds;
    if (audio.acidBeats > 0.0f)
    {
        res.bpm = (double) audio.acidBeats * 60.0 / out.seconds;
        res.tempoConfidence = 1.0;
        res.tempoSource = loopanalysis::TempoSource::acid;
    }
    else if (const auto named = autowarp::bpmInName (fileName); named > 0.0)
    {
        res.bpm = named;
        res.tempoConfidence = 1.0;
        res.tempoSource = loopanalysis::TempoSource::name;
    }
    else
    {
        // (the loop detector's confidence is made for loops read around; a stretch of a song is read by the Playlist's
        // "Detect tempo" detector, core/TempoDetect, as its dialog reads any clip: its estimate whenever it finds a pulse)
        tempodetect::Options o;
        o.snapToLength = false; // (the stretch's length means nothing)
        o.cancelled = cancelled;
        const auto t = tempodetect::detect (mono.left.data(), nullptr, mono.left.size(), mono.sampleRate, o);
        if (t.bpm > 0.0)
        {
            res.bpm = t.bpm;
            res.tempoConfidence = t.confidence;
            res.tempoSource = loopanalysis::TempoSource::detected;
        }
    }
    if (res.bpm > 0.0)
        res.beats = res.seconds * res.bpm / 60.0;
    if (const auto k = keyfollow::keyInName (fileName))
    {
        res.key = k;
        res.keyConfidence = 1.0f;
        res.keySource = loopanalysis::KeySource::name;
    }
    else if (! (cancelled && cancelled()))
        wholeKey (res);
    out.valid = ! (cancelled && cancelled());
    return out;
}

ReportCache& ReportCache::shared()
{
    static ReportCache cache;
    return cache;
}

std::optional<Report> ReportCache::find (const loopanalysis::Stamp& stamp) const
{
    const std::lock_guard<std::mutex> hold (lock);
    for (const auto& e : entries)
        if (e.stamp == stamp)
            return e.report;
    return std::nullopt;
}

void ReportCache::put (const loopanalysis::Stamp& stamp, const Report& report)
{
    const std::lock_guard<std::mutex> hold (lock);
    entries.erase (std::remove_if (entries.begin(), entries.end(), [&] (const CacheEntry& e) { return e.stamp.path == stamp.path; }), entries.end());
    entries.push_back ({ stamp, report });
    if (entries.size() > capacity)
        entries.erase (entries.begin(), entries.begin() + (std::ptrdiff_t) (entries.size() - capacity));
}

std::size_t ReportCache::size() const
{
    const std::lock_guard<std::mutex> hold (lock);
    return entries.size();
}

// --- using it in the project --------------------------------------------------------------------------------------------
int warpClipToProject (Song& song, int clip, const SampleData& sample, double bpm)
{
    // clipwarp::autoWarp with the panel's tempo as the known one (the clip menu's Auto-warp reads the file name)
    const auto seconds = clipwarp::fileSeconds (sample);
    if (! (seconds > 0.0) || clip < 0 || clip >= (int) song.playlist.size())
        return 0;
    autowarp::Options o;
    o.songBpm = song.bpm;
    o.beatsPerBar = std::max (1, song.beatsPerBar);
    o.knownBpm = bpm > 0.0 ? bpm : 0.0;
    const auto result = autowarp::analyse (sample, o);
    if (result.markers.size() < 2)
        return 0;
    const auto channel = warpedit::channelForClipEdit (song, clip);
    if (channel < 0 || channel >= (int) song.channels.size())
        return 0;
    auto& sampler = song.channels[(std::size_t) channel].sampler;
    warpedit::ensureMarkers (sampler, seconds, song.bpm);
    sampler.warp = result.markers;
    sampler.keepPitch = true;
    warpedit::syncLength (sampler, seconds);
    return (int) result.markers.size();
}

// --- Recent downloads ---------------------------------------------------------------------------------------------------
namespace
{
std::string lower (std::string s)
{
    for (auto& c : s)
        c = (char) std::tolower ((unsigned char) c);
    return s;
}

bool endsWith (const std::string& s, const std::string& tail)
{
    return s.size() >= tail.size() && s.compare (s.size() - tail.size(), tail.size(), tail) == 0;
}

std::string extensionOf (const std::string& name)
{
    const auto dot = name.find_last_of ('.');
    return dot == std::string::npos || dot == 0 ? std::string() : name.substr (dot + 1);
}
} // namespace

bool isUnfinished (const std::string& name)
{
    if (name.empty() || name.front() == '.' || name.front() == '~')
        return true;
    const auto n = lower (name);
    for (const char* tail : { ".part", ".crdownload", ".download", ".tmp", ".partial", ".opdownload", ".!ut", ".aria2" })
        if (endsWith (n, tail))
            return true;
    return n.find (".part-frag") != std::string::npos; // (a downloader's fragments)
}

std::vector<FileInfo> recentAudio (std::vector<FileInfo> listing, std::int64_t nowMs, int maxAgeDays, std::size_t maxCount,
                                   bool (*isAudioExtension) (const std::string&))
{
    const auto oldest = maxAgeDays > 0 ? nowMs - (std::int64_t) maxAgeDays * 86400000 : std::numeric_limits<std::int64_t>::min();
    listing.erase (std::remove_if (listing.begin(), listing.end(),
                                   [&] (const FileInfo& f) {
                                       const auto ext = extensionOf (f.name);
                                       return isUnfinished (f.name) || ext.empty() || isAudioExtension == nullptr || ! isAudioExtension (ext)
                                              || f.size <= 0 || f.modified < oldest;
                                   }),
                   listing.end());
    std::stable_sort (listing.begin(), listing.end(), [] (const FileInfo& a, const FileInfo& b) {
        return a.modified != b.modified ? a.modified > b.modified : a.name < b.name;
    });
    if (listing.size() > maxCount)
        listing.resize (maxCount);
    return listing;
}

std::string xdgDownloadDir (const std::string& text, const std::string& home)
{
    std::size_t at = 0;
    std::string found;
    while (at < text.size())
    {
        auto end = text.find ('\n', at);
        if (end == std::string::npos)
            end = text.size();
        auto line = text.substr (at, end - at);
        at = end + 1;
        while (! line.empty() && (line.front() == ' ' || line.front() == '\t'))
            line.erase (line.begin());
        if (line.rfind ("XDG_DOWNLOAD_DIR", 0) != 0)
            continue;
        const auto eq = line.find ('=');
        if (eq == std::string::npos)
            continue;
        auto value = line.substr (eq + 1);
        while (! value.empty() && (value.back() == '\r' || value.back() == ' ' || value.back() == '\t'))
            value.pop_back();
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
            value = value.substr (1, value.size() - 2);
        if (value.rfind ("$HOME", 0) == 0)
            value = home + value.substr (5);
        else if (value.rfind ("${HOME}", 0) == 0)
            value = home + value.substr (7);
        // (user-dirs.dirs allows only "$HOME/..." or an absolute path; "$HOME/" alone means the home folder: no Downloads)
        if (value.empty() || value.front() != '/' || value == home || value == home + "/")
            continue;
        while (value.size() > 1 && value.back() == '/')
            value.pop_back();
        found = value;
    }
    return found;
}

// --- Links ----------------------------------------------------------------------------------------------------------------
namespace
{
struct UrlParts
{
    std::string scheme, host, path; // host lower case, path without the query / fragment
};

UrlParts split (const std::string& url)
{
    UrlParts p;
    auto s = url;
    while (! s.empty() && std::isspace ((unsigned char) s.front()))
        s.erase (s.begin());
    while (! s.empty() && std::isspace ((unsigned char) s.back()))
        s.pop_back();
    const auto colon = s.find ("://");
    if (colon == std::string::npos)
        return p;
    p.scheme = lower (s.substr (0, colon));
    auto rest = s.substr (colon + 3);
    const auto slash = rest.find_first_of ("/?#");
    auto host = slash == std::string::npos ? rest : rest.substr (0, slash);
    if (const auto atSign = host.find ('@'); atSign != std::string::npos)
        host = host.substr (atSign + 1);
    if (const auto port = host.find (':'); port != std::string::npos)
        host = host.substr (0, port);
    p.host = lower (host);
    if (slash != std::string::npos && rest[slash] == '/')
    {
        auto path = rest.substr (slash);
        if (const auto q = path.find_first_of ("?#"); q != std::string::npos)
            path = path.substr (0, q);
        p.path = path;
    }
    return p;
}

int hexValue (char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string percentDecode (const std::string& s)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] == '%' && i + 2 < s.size() && hexValue (s[i + 1]) >= 0 && hexValue (s[i + 2]) >= 0)
        {
            out += (char) (hexValue (s[i + 1]) * 16 + hexValue (s[i + 2]));
            i += 2;
        }
        else if (s[i] == '+')
            out += ' ';
        else
            out += s[i];
    }
    return out;
}

bool isArchiveHost (const std::string& host) { return host == "archive.org" || host == "www.archive.org"; }

const char* const linkAudioExtensions[] { "wav", "mp3", "flac", "ogg", "oga", "m4a", "aif", "aiff", "opus", "wv", "weba", "mka" };

// the parts of a path after "/<word>/" ("/details/abc/x.mp3" -> {"abc", "x.mp3"})
std::vector<std::string> partsAfter (const std::string& path, const std::string& word)
{
    std::vector<std::string> out;
    const auto lead = "/" + word + "/";
    if (path.rfind (lead, 0) != 0)
        return out;
    std::size_t at = lead.size();
    while (at < path.size())
    {
        auto end = path.find ('/', at);
        if (end == std::string::npos)
            end = path.size();
        if (end > at)
            out.push_back (path.substr (at, end - at));
        at = end + 1;
    }
    return out;
}
} // namespace

LinkKind classifyLink (const std::string& url)
{
    const auto p = split (url);
    if ((p.scheme != "http" && p.scheme != "https") || p.host.empty())
        return LinkKind::none;
    if (isArchiveHost (p.host) && ! archiveIdentifier (url).empty())
        return archiveFileInLink (url).empty() ? LinkKind::archiveItem : LinkKind::directAudio;
    const auto ext = lower (extensionOf (percentDecode (p.path.substr (p.path.find_last_of ('/') == std::string::npos ? 0 : p.path.find_last_of ('/') + 1))));
    for (const auto* known : linkAudioExtensions)
        if (ext == known)
            return LinkKind::directAudio;
    return LinkKind::unsupported;
}

std::string archiveIdentifier (const std::string& url)
{
    const auto p = split (url);
    if (! isArchiveHost (p.host))
        return {};
    for (const char* word : { "details", "download" })
        if (const auto parts = partsAfter (p.path, word); ! parts.empty())
        {
            const auto id = percentDecode (parts.front());
            // (identifiers are letters, digits, '.', '-' and '_')
            const auto ok = ! id.empty() && std::all_of (id.begin(), id.end(), [] (char c) {
                return std::isalnum ((unsigned char) c) || c == '.' || c == '-' || c == '_';
            });
            return ok ? id : std::string();
        }
    return {};
}

std::string archiveFileInLink (const std::string& url)
{
    const auto p = split (url);
    if (! isArchiveHost (p.host))
        return {};
    const auto parts = partsAfter (p.path, "download");
    if (parts.size() < 2)
        return {};
    std::string name;
    for (std::size_t i = 1; i < parts.size(); ++i)
        name += (i > 1 ? "/" : "") + percentDecode (parts[i]);
    const auto ext = lower (extensionOf (name));
    for (const auto* known : linkAudioExtensions)
        if (ext == known)
            return name;
    return {};
}

std::vector<ArchiveFile> archiveAudioFiles (const std::vector<ArchiveFile>& files)
{
    auto rank = [] (const std::string& name) {
        const auto ext = lower (extensionOf (name));
        if (ext == "flac" || ext == "wav" || ext == "aif" || ext == "aiff") return 0;
        if (ext == "mp3") return 1;
        if (ext == "ogg" || ext == "oga" || ext == "opus" || ext == "weba" || ext == "m4a") return 2;
        return -1;
    };
    auto stem = [] (const std::string& name) {
        const auto dot = name.find_last_of ('.');
        return dot == std::string::npos ? name : name.substr (0, dot);
    };
    std::vector<ArchiveFile> out;
    for (const auto& f : files)
        if (rank (f.name) >= 0 && f.name.find ("../") == std::string::npos && (f.name.empty() || f.name.front() != '/'))
            out.push_back (f);
    // a derivative ("source": "derivative") of an original that is also listed is the same music: keep the original
    std::vector<std::string> originals;
    for (const auto& f : out)
        if (f.source != "derivative")
            originals.push_back (stem (f.name));
    out.erase (std::remove_if (out.begin(), out.end(),
                               [&] (const ArchiveFile& f) {
                                   return f.source == "derivative" && std::find (originals.begin(), originals.end(), stem (f.name)) != originals.end();
                               }),
               out.end());
    std::stable_sort (out.begin(), out.end(), [&] (const ArchiveFile& a, const ArchiveFile& b) {
        const auto oa = a.source == "derivative" ? 1 : 0, ob = b.source == "derivative" ? 1 : 0;
        if (oa != ob) return oa < ob;
        if (rank (a.name) != rank (b.name)) return rank (a.name) < rank (b.name);
        return a.name < b.name;
    });
    return out;
}

std::string archiveDownloadUrl (const std::string& identifier, const std::string& name, const std::string& base)
{
    std::string encoded;
    for (const auto c : name)
    {
        const auto u = (unsigned char) c;
        if (std::isalnum (u) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/')
            encoded += c;
        else
        {
            char buf[4];
            std::snprintf (buf, sizeof (buf), "%%%02X", u);
            encoded += buf;
        }
    }
    return base + "/download/" + identifier + "/" + encoded;
}

std::string fileNameForLink (const std::string& url, const std::string& fallbackExt)
{
    const auto p = split (url);
    auto name = percentDecode (p.path.substr (p.path.find_last_of ('/') == std::string::npos ? 0 : p.path.find_last_of ('/') + 1));
    std::string clean;
    for (const auto c : name)
    {
        const auto u = (unsigned char) c;
        if (u < 32 || std::strchr ("<>:\"/\\|?*", c) != nullptr)
            clean += '_';
        else
            clean += c;
    }
    while (! clean.empty() && (clean.front() == '.' || clean.front() == ' '))
        clean.erase (clean.begin());
    while (! clean.empty() && (clean.back() == '.' || clean.back() == ' '))
        clean.pop_back();
    if (clean.size() > 120)
    {
        const auto ext = extensionOf (clean);
        auto cut = clean.substr (0, 120 - (ext.empty() ? 0 : ext.size() + 1));
        // (not in the middle of a UTF-8 character)
        while (! cut.empty() && ((unsigned char) cut.back() & 0xC0) == 0x80)
            cut.pop_back();
        if (! cut.empty() && ((unsigned char) cut.back() & 0x80) != 0)
            cut.pop_back();
        clean = cut + (ext.empty() ? "" : "." + ext);
    }
    if (clean.empty() || extensionOf (clean).empty())
        clean = (clean.empty() ? std::string ("download") : clean) + "." + fallbackExt;
    return clean;
}

std::string audioSignature (const unsigned char* b, std::size_t n)
{
    auto at = [b, n] (std::size_t offset, const char* text) {
        const auto len = std::strlen (text);
        return offset + len <= n && std::memcmp (b + offset, text, len) == 0;
    };
    if ((at (0, "RIFF") || at (0, "RF64") || at (0, "BW64")) && at (8, "WAVE"))
        return "wav";
    if (at (0, "FORM") && (at (8, "AIFF") || at (8, "AIFC")))
        return "aiff";
    if (at (0, "fLaC"))
        return "flac";
    if (at (0, "OggS"))
        return "ogg";
    if (at (0, "wvpk"))
        return "wv";
    if (n >= 4 && b[0] == 0x1A && b[1] == 0x45 && b[2] == 0xDF && b[3] == 0xA3) // EBML: WebM / Matroska (round 190xc)
        return "webm";
    if (at (4, "ftyp"))
        return "m4a";
    if (at (0, "ID3"))
        return "mp3";
    if (n >= 2 && b[0] == 0xFF && (b[1] & 0xE0) == 0xE0 && (b[1] & 0x06) != 0) // an MPEG audio frame (layer bits set)
        return "mp3";
    if (n >= 2 && b[0] == 0xFF && (b[1] & 0xF6) == 0xF0) // an ADTS AAC frame (layer bits 00)
        return "aac";
    return {};
}

// --- tests -------------------------------------------------------------------------------------------------------------
void makeTestLoop (SampleData& out, double bpm, int bars, double sampleRate)
{
    constexpr double pi = 3.14159265358979323846;
    const auto beat = 60.0 / bpm;
    const auto frames = (std::size_t) std::llround (bars * 4 * beat * sampleRate);
    out = SampleData {};
    out.sampleRate = sampleRate;
    out.left.assign (frames, 0.0f);
    std::uint32_t noise = 0x12345678u;
    auto random = [&noise] {
        noise = noise * 1664525u + 1013904223u;
        return (float) ((double) (noise >> 8) / 8388608.0 - 1.0);
    };
    auto hz = [] (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); };
    // the chords (MIDI keys) and their bass roots, one per bar: Am, Dm, Em, Am
    const int chords[4][3] = { { 69, 72, 76 }, { 62, 65, 69 }, { 64, 67, 71 }, { 69, 72, 76 } };
    const int bassRoots[4] = { 45, 38, 40, 45 };
    for (std::size_t i = 0; i < frames; ++i)
    {
        const auto t = (double) i / sampleRate;
        const auto beatPos = t / beat;
        const auto b = (int) beatPos;
        const auto inBeat = (beatPos - b) * beat; // seconds since the beat
        const auto bar = (b / 4) % 4;
        double x = 0.0;
        // kick: a falling sine, every beat
        x += 0.8 * std::sin (2.0 * pi * (50.0 * inBeat + 60.0 * (1.0 - std::exp (-inBeat * 30.0)) / 30.0)) * std::exp (-inBeat * 12.0);
        // snare on 2 and 4: noise burst
        if (b % 2 == 1)
            x += 0.35 * random() * std::exp (-inBeat * 25.0);
        // hats on the eighths
        const auto inEighth = std::fmod (t, beat * 0.5);
        x += 0.08 * random() * std::exp (-inEighth * 120.0);
        // bass: the root, two harmonics
        const auto bf = hz (bassRoots[bar]);
        x += 0.25 * (std::sin (2.0 * pi * bf * t) + 0.4 * std::sin (4.0 * pi * bf * t)) * (0.6 + 0.4 * std::exp (-inBeat * 4.0));
        // the chord: three notes with a few harmonics, on every beat
        for (const auto key : chords[bar])
        {
            const auto f = hz (key);
            x += 0.08 * (std::sin (2.0 * pi * f * t) + 0.5 * std::sin (4.0 * pi * f * t) + 0.25 * std::sin (6.0 * pi * f * t))
                 * (0.5 + 0.5 * std::exp (-inBeat * 3.0));
        }
        out.left[i] = (float) (0.5 * x);
    }
    out.right = out.left;
}
} // namespace lynx::sampleanalysis
