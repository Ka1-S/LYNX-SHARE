#include "core/VideoExport.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "core/MarkerPlan.h"
#include "core/PatternBlocks.h"
#include "core/Song.h"

namespace lynx::videoexport
{
namespace
{
constexpr double tiny = 1e-6;

struct Shown
{
    const VideoClip* clip = nullptr;
    double from = 0.0;
};

// what is seen at `seconds`: the uppermost track that is on and has a clip there
Shown shownAt (const std::vector<VideoTrack>& tracks, double seconds)
{
    for (const auto& t : tracks)
        if (const auto s = videotrack::showing (t, seconds); s && s->clip >= 0 && s->clip < (int) t.clips.size())
            return { &t.clips[(std::size_t) s->clip], s->fileSeconds };
    return {};
}

double shownEnd (const std::vector<VideoTrack>& tracks) noexcept
{
    auto end = 0.0;
    for (const auto& t : tracks)
        if (! t.muted)
            for (const auto& c : t.clips)
                end = std::max (end, c.end());
    return end;
}

// the mix ends where the user set it, not where the song ends
bool endIsSet (const Song& song, const exportopts::Options& o)
{
    return o.range != exportopts::Range::song || markers::rangeMarkerEnd (song) >= 0;
}

void add (std::vector<Part>& out, Part p)
{
    if (p.length <= tiny)
        return;
    if (! out.empty())
    {
        auto& last = out.back();
        // (a clip that was split and not moved is one picture)
        if (last.path == p.path && (p.path.empty() || std::abs (last.from + last.length - p.from) < 1e-4))
        {
            last.length += p.length;
            return;
        }
    }
    out.push_back (std::move (p));
}
} // namespace

std::vector<std::pair<std::int64_t, std::int64_t>> spans (const Song& song, const exportopts::Options& o)
{
    if (o.range == exportopts::Range::pattern)
        return {};
    if (o.range == exportopts::Range::selection && exportopts::hasSelection (song))
        return { { song.loopStart, song.loopEnd } };
    if (o.range == exportopts::Range::song)
        if (auto s = exportopts::exportSpans (song);
            s.size() > 1 || (s.size() == 1 && s.front().first > 0) || markers::rangeMarkerStart (song) >= 0 || markers::rangeMarkerEnd (song) >= 0)
            return s;
    std::int64_t end = 0;
    for (const auto& c : song.playlist)
        end = std::max (end, c.end());
    return { { 0, std::max (end, patternblocks::end (song)) } };
}

std::vector<Section> sections (const Song& song, const exportopts::Options& o, double delay)
{
    const auto pieces = spans (song, o);
    if (pieces.empty())
        return {};
    // where the mix has them: the times of the song that is rendered (its tempo changes went along with their clips)
    std::int64_t music = 0, pass = 0;
    const auto rendered = exportopts::makeRenderSong (song, o, 0, music, pass);
    std::vector<Section> out;
    const auto passes = std::clamp (o.loops, 1, 16);
    // only videos: there is no music to follow (its render is the current pattern), so each time plays the videos whole
    if (pieces.size() == 1 && pieces.front().second <= 0)
    {
        const auto whole = shownEnd (song.videoTracks);
        for (int k = 0; k < passes; ++k)
            out.push_back ({ 0.0, whole, std::max (0.0, delay) + whole * k });
        return out;
    }
    for (int k = 0; k < passes; ++k)
    {
        auto tick = pass * k;
        for (const auto& [from, to] : pieces)
        {
            const auto length = std::max<std::int64_t> (0, to - from);
            const auto at = rendered.secondsForTicks (tick);
            out.push_back ({ song.secondsForTicks (from), rendered.secondsForTicks (tick + length) - at, at + std::max (0.0, delay) });
            tick += length;
        }
    }
    return out;
}

double length (const Song& song, const exportopts::Options& o, const std::vector<Section>& played, double audio)
{
    if (played.empty() || endIsSet (song, o))
        return audio;
    const auto& last = played.back();
    return std::max (audio, last.at + shownEnd (song.videoTracks) - last.song);
}

std::vector<Part> picture (const std::vector<VideoTrack>& tracks, const std::vector<Section>& played, double total)
{
    std::vector<Part> out;
    auto at = 0.0;
    for (std::size_t i = 0; i < played.size() && at < total; ++i)
    {
        const auto& s = played[i];
        const auto end = std::min (total, i + 1 < played.size() ? played[i + 1].at : total);
        if (s.at > at)
        {
            add (out, { {}, 0.0, at, std::min (total, s.at) - at, 0.0 });
            at = std::min (total, s.at);
        }
        if (end <= at)
            continue;
        // every moment where the picture may change
        const auto first = s.song + (at - s.at), last = s.song + (end - s.at);
        std::vector<double> cuts { first, last };
        for (const auto& t : tracks)
            if (! t.muted)
                for (const auto& c : t.clips)
                    for (const auto x : { c.start, c.end() })
                        if (x > first && x < last)
                            cuts.push_back (x);
        std::sort (cuts.begin(), cuts.end());
        for (std::size_t k = 0; k + 1 < cuts.size(); ++k)
        {
            const auto a = cuts[k], b = cuts[k + 1];
            if (b - a <= tiny)
                continue;
            const auto middle = (a + b) * 0.5;
            const auto shown = shownAt (tracks, middle);
            Part p { {}, 0.0, s.at + (a - s.song), b - a, 0.0 };
            if (shown.clip != nullptr)
            {
                p.path = shown.clip->path;
                p.from = std::max (0.0, shown.from - (middle - a));
                p.duration = shown.clip->duration;
            }
            add (out, std::move (p));
        }
        at = end;
    }
    if (at < total)
        add (out, { {}, 0.0, at, total - at, 0.0 });
    return out;
}

bool copies (const std::vector<Part>& parts, double fps)
{
    const auto frame = 1.0 / std::max (1.0, fps);
    if (parts.empty() || parts.front().path.empty() || parts.front().at >= frame * 0.5 || parts.front().from >= frame * 0.5)
        return false;
    const auto& p = parts.front();
    // black after it: as before, the picture simply ends with its file (a clip cut shorter than its file does not end there)
    return parts.size() == 1 || (parts.size() == 2 && parts[1].path.empty() && p.duration > 0.0 && p.from + p.length >= p.duration - frame);
}

std::vector<Shot> shots (const std::vector<Part>& parts, double total, double fps)
{
    std::vector<Shot> out;
    fps = std::max (1.0, fps);
    const auto all = std::max<std::int64_t> (1, (std::int64_t) std::ceil (total * fps - 1e-6));
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        const auto& p = parts[i];
        const auto first = std::min (all, (std::int64_t) std::llround (p.at * fps));
        const auto next = i + 1 < parts.size() ? std::min (all, (std::int64_t) std::llround (parts[i + 1].at * fps)) : all;
        if (next <= first)
            continue; // (shorter than a frame)
        out.push_back ({ p.path, p.path.empty() ? 0.0 : std::max (0.0, p.from + (double) first / fps - p.at), next - first });
    }
    return out;
}

Fit fit (int w, int h, int W, int H) noexcept
{
    if (w <= 0 || h <= 0)
        return { W, H, 0, 0 };
    const auto scale = std::min ((double) W / w, (double) H / h);
    const auto even = [scale] (int size, int limit) {
        const auto n = 2 * (int) std::llround (size * scale * 0.5);
        return n >= limit - 2 ? limit : std::max (2, n);
    };
    Fit f;
    f.width = even (w, W);
    f.height = even (h, H);
    f.x = (W - f.width) / 4 * 2;
    f.y = (H - f.height) / 4 * 2;
    return f;
}

bool showsVideo (const Song& song, const exportopts::Options& o)
{
    const auto pieces = spans (song, o);
    for (std::size_t i = 0; i < pieces.size(); ++i)
    {
        const auto from = song.secondsForTicks (pieces[i].first), to = song.secondsForTicks (pieces[i].second);
        const auto open = i + 1 == pieces.size() && ! endIsSet (song, o); // (goes on to the last clip)
        for (const auto& t : song.videoTracks)
            if (! t.muted)
                for (const auto& c : t.clips)
                    if (c.length > 0.0 && c.end() > from + tiny && (open || c.start < to - tiny))
                        return true;
    }
    return false;
}

bool hasMusic (const Song& song, const exportopts::Options& o)
{
    const auto sounds = [&song] (int pattern) { return pattern >= 0 && pattern < (int) song.patterns.size() && ! song.patterns[(std::size_t) pattern].notes.empty(); };
    // Pattern Blocks play as clips (makeRenderSong); a song with no clip at all is rendered as its current pattern
    std::optional<Song> expanded;
    if (patternblocks::active (song))
        patternblocks::expandSong (expanded.emplace (song));
    const auto& s = expanded ? *expanded : song;
    if (s.playlist.empty() && o.range == exportopts::Range::song)
        return sounds (s.currentPattern);
    for (const auto& [from, to] : spans (song, o))
        for (const auto& c : s.playlist)
            if (! c.muted && ! song.isTrackMuted (c.track) && c.end() > from && c.start < to && (c.kind == ClipKind::audio || (c.kind == ClipKind::pattern && sounds (c.pattern))))
                return true;
    return false;
}
} // namespace lynx::videoexport
