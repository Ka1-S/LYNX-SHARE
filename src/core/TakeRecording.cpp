#include "core/TakeRecording.h"
#include "core/Utf8Path.h"

#include "core/Comping.h"
#include "core/NoteEdit.h"
#include "core/PlaylistOps.h"
#include "core/FadeDefaults.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <complex>
#include <cstring>
#include <limits>
#include <sstream>
#include "core/SafeNumbers.h"

#if defined(_WIN32)
 #include <io.h>
#else
 #include <unistd.h>
#endif

namespace lynx::takes
{
std::string setupKey (const std::string& type, const std::string& output, const std::string& input, double sampleRate, int block)
{
    std::ostringstream s;
    s << type << '|' << output << '|' << input << '|' << (long long) std::llround (sampleRate) << '|' << block;
    return s.str();
}

// --- placement ------------------------------------------------------------------------------------------------------

namespace
{
// A part whose audio starts at unwrapped tick `uFrom` (>= exact) and ends at `uTo`, placed at song tick `sFrom`
// (fractional): the clip starts on the next whole tick and skips the audio before it.
bool makePart (const Placement& p, double uFrom, double uTo, double sFrom, Part& out)
{
    const auto clipStart = std::max<std::int64_t> (0, (std::int64_t) std::ceil (sFrom - 1.0e-7));
    const auto skipTicks = (uFrom - p.exactStart) + ((double) clipStart - sFrom);
    const auto sTo = sFrom + (uTo - uFrom);
    const auto clipEnd = (std::int64_t) std::floor (sTo + 1.0e-7);

    if (clipEnd <= clipStart || skipTicks < -1.0e-6)
        return false;

    out.start = clipStart;
    out.length = clipEnd - clipStart;
    out.offset = (std::int64_t) std::llround (skipTicks);
    out.offsetFraction = (float) (skipTicks - (double) out.offset);
    return true;
}
} // namespace

Placement place (double firstTick, double takeTicks, double ticksPerSample, int latency)
{
    Placement p;
    if (! (takeTicks > 0.0) || ! (ticksPerSample > 0.0))
        return p;

    p.exactStart = firstTick - (double) latency * ticksPerSample;
    p.ticks = takeTicks;
    p.latencyTicks = (double) latency * ticksPerSample;
    Part part;
    if (makePart (p, p.exactStart, p.exactStart + takeTicks, p.exactStart, part))
    {
        p.start = part.start;
        p.length = part.length;
        p.offset = part.offset;
        p.offsetFraction = part.offsetFraction;
    }
    return p;
}

Unplaced whyUnplaced (const std::vector<Part>& played, const std::vector<PunchRange>& ranges)
{
    if (played.empty())
        return Unplaced::tooShort;
    if (ranges.empty())
        return Unplaced::unknown;
    auto from = ranges.front().in, to = ranges.front().out;
    for (const auto& r : ranges)
        from = std::min (from, r.in), to = std::max (to, r.out);
    if (std::all_of (played.begin(), played.end(), [&] (const Part& p) { return p.start + p.length <= from; }))
        return Unplaced::before;
    if (std::all_of (played.begin(), played.end(), [&] (const Part& p) { return p.start >= to; }))
        return Unplaced::after;
    return Unplaced::outside;
}

std::vector<Part> punch (const Placement& p, const std::vector<PunchRange>& ranges)
{
    if (! p.valid())
        return {};
    if (ranges.empty())
        return { { p.start, p.length, p.offset, p.offsetFraction } };

    std::vector<Part> out;
    for (const auto& r : ranges)
    {
        const auto from = std::max (p.start, r.in), to = std::min (p.start + p.length, r.out);
        if (to > from)
            out.push_back ({ from, to - from, p.offset + (from - p.start), p.offsetFraction });
    }
    return out;
}


std::vector<Part> loopPasses (const Placement& p, std::int64_t loopStart, std::int64_t loopEnd, std::int64_t minimum, std::vector<double> wraps)
{
    if (loopEnd <= loopStart || ! (p.ticks > 0.0))
        return punch (p, {});

    // The file's tick axis: its first sample is at exactStart, the transport position of take tick w is
    // exactStart + latencyTicks + w. The transport jumped to loopStart at each wrap: what was heard from the wrap's
    // sample + the latency on is the song from loopStart on.
    const auto firstTick = p.exactStart + p.latencyTicks;
    if (wraps.empty()) // an exact loop: the first wrap where the transport reaches loopEnd, then every L
        for (auto w = (double) loopEnd - firstTick; w < p.ticks; w += (double) (loopEnd - loopStart))
            if (w > 0.0)
                wraps.push_back (w);

    std::vector<Part> out;
    Part part;
    const auto end = p.exactStart + p.ticks;
    // first pass: from the take's start (the pre-roll before the loop left out)
    {
        auto from = p.exactStart, songFrom = p.exactStart;
        if (songFrom < (double) loopStart)
            from += (double) loopStart - songFrom, songFrom = (double) loopStart;
        const auto to = std::min (end, wraps.empty() ? end : firstTick + wraps.front());
        if (to > from && makePart (p, from, to, songFrom, part))
            out.push_back (part);
    }
    for (std::size_t k = 0; k < wraps.size(); ++k)
    {
        const auto from = firstTick + wraps[k];
        const auto to = std::min (end, k + 1 < wraps.size() ? firstTick + wraps[k + 1] : end);
        if (to > from && makePart (p, from, to, (double) loopStart, part))
            out.push_back (part);
    }

    if (out.size() > 1 && minimum > 0)
        out.erase (std::remove_if (out.begin(), out.end(), [minimum] (const Part& x) { return x.length < minimum; }), out.end());
    return out;
}

std::vector<Part> movedLoopPasses (const Placement& p, const std::vector<double>& wraps, const std::vector<double>& landed, std::int64_t minimum)
{
    std::vector<Part> out;
    if (! (p.ticks > 0.0))
        return out;
    const auto firstTick = p.exactStart + p.latencyTicks, end = p.exactStart + p.ticks; // (loopPasses' tick axis)
    const auto count = std::min (wraps.size(), landed.size());
    auto from = p.exactStart, songFrom = p.exactStart;
    for (std::size_t k = 0; k <= count; ++k)
    {
        const auto to = std::min (end, k < count ? firstTick + wraps[k] : end);
        Part part;
        if (to > from && makePart (p, from, to, songFrom, part))
            out.push_back (part);
        if (k < count)
            from = std::max (from, to), songFrom = landed[k];
    }
    if (out.size() > 1 && minimum > 0)
        out.erase (std::remove_if (out.begin(), out.end(), [minimum] (const Part& x) { return x.length < minimum; }), out.end());
    return out;
}

std::vector<Part> within (const std::vector<Part>& parts, const PunchRange& range)
{
    std::vector<Part> out;
    for (const auto& p : parts)
    {
        const auto from = std::max (p.start, range.in), to = std::min (p.start + p.length, range.out);
        if (to > from)
            out.push_back ({ from, to - from, p.offset + (from - p.start), p.offsetFraction });
    }
    return out;
}

int playbackInsert (const Song& song, int recordedOn, RecordSource point)
{
    const auto inserts = (int) song.mixer.size();
    if (recordedOn == 0 && inserts > 0) // (round 190to: a take of the Master plays through the Master, where it goes)
        return 0;
    if (recordedOn <= 0 || recordedOn >= inserts)
        return -1;
    if (point == RecordSource::externalInput)
        return recordedOn;
    // a Playlist audio track linked to the insert (FL looks in the current arrangement: LYNX's tracks are shared by all)
    if (std::any_of (song.playlistTracks.begin(), song.playlistTracks.end(),
                     [recordedOn] (const PlaylistTrack& pt) { return pt.mode == PlaylistTrackMode::audio && pt.mixerTrack == recordedOn; }))
        return recordedOn;
    // LYNX's "Link Playlist tracks to mixer tracks" (round 190gz): the insert's own track takes the take and becomes its
    // audio track, so the clip plays through the insert as on any linked audio track
    if (autolink::pairedTakeTrack (song, recordedOn) >= 0)
        return recordedOn;
    const auto& mt = song.mixer[(std::size_t) recordedOn];
    if (mt.toMaster)
        return 0;
    auto lowest = -1;
    for (const auto& send : mt.sends)
        if (send.target > 0 && send.target < inserts && send.target != recordedOn && (lowest < 0 || send.target < lowest))
            lowest = send.target;
    return lowest > 0 ? lowest : 0;
}

bool armedRecordsNothing (const Song& song, int track)
{
    const auto inserts = (int) song.mixer.size();
    if (track < 0 || track >= inserts)
        return false;
    const auto& mt = song.mixer[(std::size_t) track];
    if (mt.inputChannel >= 0)
        return false;
    if (mt.recordSource == RecordSource::externalInput)
        return true;
    if (track == 0) // (the Master: whatever plays reaches it)
        return false;
    if (std::any_of (song.channels.begin(), song.channels.end(), [track] (const ChannelDef& c) { return c.mixerTrack == track; }))
        return false;
    for (int src = 1; src < inserts; ++src)
    {
        if (src == track)
            continue;
        if (song.routes (src, track))
            return false;
        for (const auto& fx : song.mixer[(std::size_t) src].effects)
            for (int o = 0; o < maxSlotSends; ++o)
                if (slotSendTarget (fx, o) == track)
                    return false;
        for (const auto& tap : fruitySendsOf (song, src))
            if (tap.target == track)
                return false;
    }
    return true;
}

namespace
{
bool trackFreeAt (const Song& song, int track, std::int64_t start, std::int64_t end)
{
    return std::none_of (song.playlist.begin(), song.playlist.end(), [&] (const Clip& c) { return c.track == track && c.start < end && c.end() > start; });
}

struct TakeTrackChoice
{
    int track = 0;
    int parent = -1;        // a sub-track of this linked audio track (FL: "sub-tracks to this parent")
    bool insertNew = false; // a new track goes in at `track` (the tracks from there on move down)
};

// FL 2026 (FLEngine FUN_012aa4d0 picks the take's Playlist track, FUN_00e50990 the free one; REA round 190ev, and the
// online manual's "Recording audio" page, round 190ir):
//   - the audio track linked to the recording insert, when the take does not overlap anything there;
//   - else one of its sub-tracks (the grouped tracks right under it) where the take fits, or a new sub-track at the end
//     of that group ("Subsequent recordings, made on the same Mixer Input, will appear as sub-tracks to this parent");
//   - with no linked audio track, "the first Playlist Track where it won't overlap with existing content" (from the top).
// LYNX kept the last rule as "a new track after the last one used", so every take, wherever it was recorded, went to
// yet another track (Discord report 2026-11-15: "it keeps making new tracks").
TakeTrackChoice chooseTakeTrack (const Song& song, int insert, std::int64_t start, std::int64_t end)
{
    const auto count = (int) song.playlistTracks.size();
    if (insert > 0)
        for (int t = 0; t < count; ++t)
        {
            const auto& pt = song.playlistTracks[(std::size_t) t];
            if (pt.mode != PlaylistTrackMode::audio || pt.mixerTrack != insert)
                continue;
            if (trackFreeAt (song, t, start, end))
                return { t, -1, false };
            auto u = t + 1;
            for (; u < count && song.playlistTracks[(std::size_t) u].grouped; ++u)
                if (trackFreeAt (song, u, start, end) && song.playlistTracks[(std::size_t) u].mode == PlaylistTrackMode::unassigned)
                    return { u, t, false };
            // a new sub-track under the group (past the last track: nothing below has to move)
            return { u, t, u < count };
        }
    // LYNX's "Link Playlist tracks to mixer tracks" (round 190gz): insert N's take goes to Track N when it is still empty
    if (const auto paired = insert > 0 ? autolink::pairedTakeTrack (song, insert) : -1; paired >= 0)
        return { paired, -1, false };
    // (a track linked to another insert or a channel, or a member of a group, is not used for this take)
    for (int t = 0;; ++t)
    {
        if (t < count && (song.playlistTracks[(std::size_t) t].mode != PlaylistTrackMode::unassigned || song.playlistTracks[(std::size_t) t].grouped))
            continue;
        if (trackFreeAt (song, t, start, end))
            return { t, -1, false };
    }
}
} // namespace

int takeTrack (const Song& song, int insert, std::int64_t start, std::int64_t end)
{
    return chooseTakeTrack (song, insert, start, end).track;
}

void linkTakeTrack (Song& song, int track, int insert)
{
    if (track < 0 || insert <= 0 || insert >= (int) song.mixer.size())
        return;
    if ((int) song.playlistTracks.size() <= track)
        song.playlistTracks.resize ((std::size_t) track + 1);
    auto& pt = song.playlistTracks[(std::size_t) track];
    if (pt.mode != PlaylistTrackMode::unassigned)
        return;
    pt.mode = PlaylistTrackMode::audio;
    pt.mixerTrack = insert;
    if (pt.name.empty())
    {
        const auto& name = song.mixer[(std::size_t) insert].name;
        pt.name = name.empty() ? "Insert " + std::to_string (insert) : name;
    }
}

namespace
{
// A loop pass lands on the first track from `from` on with no clip in the pass's range (FL 26, REA round 177c §2.1: runs R10
// to R12). A named track or a member of a group counts as free; a track linked to an insert or a channel, and a comp group
// (LYNX's own, it must keep what it plays) do not.
int firstFreeTrack (const Song& song, int from, std::int64_t start, std::int64_t end)
{
    for (auto t = from;; ++t)
    {
        if (t < (int) song.playlistTracks.size())
        {
            const auto& pt = song.playlistTracks[(std::size_t) t];
            const auto g = comp::groupOf (song, t);
            if (pt.mode != PlaylistTrackMode::unassigned || comp::isComp (song, g.comp))
                continue;
        }
        if (std::none_of (song.playlist.begin(), song.playlist.end(), [t, start, end] (const Clip& c) { return c.track == t && c.start < end && c.end() > start; }))
            return t;
    }
}
} // namespace

void placeTakeClips (Song& song, const std::vector<TakeFile>& files, const std::vector<Part>& parts, TakeOptions options)
{
    if (parts.empty())
        return;
    // loop passes: parts that overlap each other in song time
    auto lanes = false;
    for (std::size_t a = 0; a < parts.size() && ! lanes; ++a)
        for (std::size_t b = a + 1; b < parts.size(); ++b)
            if (parts[a].start < parts[b].start + parts[b].length && parts[b].start < parts[a].start + parts[a].length)
                lanes = true;

    for (const auto& f : files)
    {
        ChannelDef c;
        c.name = f.name;
        c.instrument = InstrumentKind::audioClip;
        c.sampler.declickMode = audioClipDeclickMode; // FL's AudioTrack.fst
        c.samplePath = f.path;
        c.mixerTrack = f.insert >= 0 && f.insert < (int) song.mixer.size() ? f.insert : song.claimFreeInsert();
        song.channels.push_back (c);
        const auto channel = (int) song.channels.size() - 1;
        // the recording insert's audio track holds the take; the track is linked only to an insert the clip plays
        // through (a take that plays through Master or a bus leaves its track as it was, as FL)
        const auto recorded = f.recordedOn >= 0 ? f.recordedOn : c.mixerTrack;
        const auto insert = recorded;
        const auto linkTo = recorded == c.mixerTrack ? recorded : -1;

        const auto add = [&] (const Part& part, int track, bool muted) {
            Clip clip;
            clip.kind = ClipKind::audio;
            clip.channel = channel;
            clip.track = track;
            clip.start = part.start;
            clip.length = part.length;
            clip.offset = part.offset;
            clip.offsetFraction = part.offsetFraction;
            clip.muted = muted;
            fadedefaults::onRecorded (clip, song.bpm); // round 190tr (#349, off by default)
            song.playlist.push_back (clip);
        };

        // FL: every loop-recorded pass has its own track, even a lone one or passes that don't overlap, and is muted when
        // Blend is off (runs R1, R2, R3, R5, R11, R12 in REA round 177c)
        const auto flPasses = ! options.lastPassPlays && (lanes || options.loopRecord);
        const auto passMuted = flPasses && ! options.blend;

        if (! lanes && ! flPasses)
        {
            // punch parts: one track for all of them (they don't overlap)
            std::int64_t from = parts.front().start, to = 0;
            for (const auto& part : parts)
                from = std::min (from, part.start), to = std::max (to, part.start + part.length);
            const auto choice = chooseTakeTrack (song, insert, from, to);
            const auto track = choice.track;
            if (choice.parent >= 0)
            {
                // a sub-track of the insert's audio track: in its group, named after it (FL shows it under its parent)
                if (choice.insertNew)
                    noteedit::insertTrack (song, track);
                if ((int) song.playlistTracks.size() <= track)
                    song.playlistTracks.resize ((std::size_t) track + 1);
                auto& pt = song.playlistTracks[(std::size_t) track];
                pt.grouped = true;
                if (pt.name.empty())
                    pt.name = song.playlistTracks[(std::size_t) choice.parent].name;
            }
            for (const auto& part : parts)
                add (part, track, false);
            if (choice.parent < 0)
                linkTakeTrack (song, track, linkTo);
            continue;
        }

        if (options.lastPassPlays)
        {
            // the last pass on top, playing; the earlier ones below it, muted, newest first
            int top = -1, previous = -1;
            auto contiguous = true;
            for (auto k = (int) parts.size() - 1; k >= 0; --k)
            {
                const auto& part = parts[(std::size_t) k];
                const auto track = k + 1 == (int) parts.size() ? takeTrack (song, insert, part.start, part.start + part.length)
                                                               : takeTrack (song, -1, part.start, part.start + part.length);
                add (part, track, k + 1 != (int) parts.size());
                if (top < 0)
                {
                    top = track;
                    linkTakeTrack (song, track, linkTo);
                }
                else
                    contiguous = contiguous && track == previous + 1;
                previous = track;
            }
            // fold the lanes under the take's track (Playlist track groups)
            if (contiguous && previous > top)
            {
                if ((int) song.playlistTracks.size() <= previous)
                    song.playlistTracks.resize ((std::size_t) previous + 1);
                song.playlistTracks[(std::size_t) top].grouped = false;
                song.playlistTracks[(std::size_t) top].collapsed = true;
                for (auto t = top + 1; t <= previous; ++t)
                {
                    auto& pt = song.playlistTracks[(std::size_t) t];
                    pt.grouped = true;
                    if (pt.name.empty())
                        pt.name = song.playlistTracks[(std::size_t) top].name + " (take " + std::to_string ((int) parts.size() - (t - top)) + ")";
                }
            }
            continue;
        }

        // one track per pass, in order, each on the next track free in its own range. The first keeps what it was (the header
        // of a new group, or a member of the group it landed in); the others join it, open ("Group loop recorded takes"),
        // and take its name and colour ("Auto name playlist tracks": FL's FUN_012e60f0 sets both, also an empty name, so
        // FL shows "Track N" then; the insert's name is not used)
        auto previous = -1;
        std::string firstName;
        std::uint32_t firstColour = 0;
        for (std::size_t k = 0; k < parts.size(); ++k)
        {
            const auto& part = parts[k];
            const auto track = firstFreeTrack (song, previous + 1, part.start, part.start + part.length);
            if ((int) song.playlistTracks.size() <= track)
                song.playlistTracks.resize ((std::size_t) track + 1);
            add (part, track, passMuted);
            auto& pt = song.playlistTracks[(std::size_t) track];
            pt.collapsed = false;
            if (k == 0)
                firstName = pt.name, firstColour = pt.colour;
            else
            {
                if (options.groupPasses)
                    pt.grouped = true;
                if (options.namePasses)
                    pt.name = firstName, pt.colour = firstColour;
            }
            previous = track;
        }
    }
}

int compTrackOf (const Song& song, int track)
{
    if (track <= 0 || track >= (int) song.playlistTracks.size() || ! song.playlistTracks[(std::size_t) track].grouped)
        return -1;
    const auto g = comp::groupOf (song, track);
    if (! g.valid())
        return -1;
    if (comp::isComp (song, g.comp))
        return g.comp;
    // round 163's group: the header plays, what is under it is muted. Any other group is not a comp yet.
    auto headerPlays = false, lanesMuted = true, lanesHaveAudio = false;
    for (const auto& c : song.playlist)
    {
        if (c.kind != ClipKind::audio || c.track < g.comp || c.track > g.last)
            continue;
        if (c.track == g.comp)
            headerPlays = headerPlays || ! c.muted;
        else
        {
            lanesHaveAudio = true;
            lanesMuted = lanesMuted && c.muted;
        }
    }
    return headerPlays && lanesHaveAudio && lanesMuted ? g.comp : -1;
}

bool promoteTake (Song& song, int clipIndex, int compTrack, std::int64_t from, std::int64_t to)
{
    // round 177c: a swipe of that clip (equal-power crossfades at the switch points, core/Comping.h)
    if (clipIndex < 0 || clipIndex >= (int) song.playlist.size() || compTrack < 0
        || compTrackOf (song, song.playlist[(std::size_t) clipIndex].track) != compTrack)
        return false;
    return comp::swipeClip (song, clipIndex, from, to);
}

// --- latency ping ---------------------------------------------------------------------------------------------------

namespace
{
// a short raised-cosine pulse: its peak (index 2) is the click's time
constexpr std::array<float, 5> clickShape { 0.25f, 0.75f, 1.0f, 0.75f, 0.25f };
constexpr int clickPeak = 2;
} // namespace

void LatencyPing::start (int numClicks, int clickPeriod, float clickLevel, double noiseSeconds, double sampleRate, float noiseAt,
                         double maxLagSeconds)
{
    running.store (false);
    // (round 190zn) the noise that follows clicks that did not come back, its input kept here (no allocation later)
    noisePhase.store (false);
    noiseDone = false;
    noiseFrom = -1;
    noiseLevel = std::clamp (noiseAt, 0.001f, 0.5f);
    const auto rate = sampleRate > 0.0 ? sampleRate : 48000.0;
    noiseLength = noiseSeconds > 0.0 ? (std::int64_t) (std::min (noiseSeconds, 10.0) * rate) : 0;
    noiseLag = noiseLength > 0 ? std::max<std::int64_t> (1024, (std::int64_t) (std::clamp (maxLagSeconds, 0.05, 2.0) * rate)) : 0;
    noiseRec.assign ((std::size_t) (noiseLength > 0 ? noiseLength + noiseLag : 0), 0.0f);
    clicks = std::clamp (numClicks, 1, maxClicks);
    period = std::max (256, clickPeriod);
    level = std::clamp (clickLevel, 0.01f, 1.0f);
    position = 0;
    sent = 0;
    lastClick = -1;
    best = 0.0f;
    bestAt = -1;
    found = 0;
    noiseSum = 0.0;
    noiseCount = 0;
    running.store (true, std::memory_order_release);
}

void LatencyPing::process (const float* in, float* const* outs, int numOuts, int n) noexcept
{
    if (! running.load (std::memory_order_acquire))
        return;

    for (int i = 0; i < n; ++i)
    {
        const auto at = position + i;
        // (round 190zn) the noise, once the clicks did not come back: played, and the input kept until the longest lag
        if (noiseFrom >= 0)
        {
            const auto k = at - noiseFrom;
            if (k >= (std::int64_t) noiseRec.size())
            {
                noiseDone = true;
                noisePhase.store (false, std::memory_order_release);
                running.store (false, std::memory_order_release);
                position = at;
                return;
            }
            noiseRec[(std::size_t) k] = in != nullptr ? in[i] : 0.0f;
            if (k < noiseLength)
                for (int c = 0; c < numOuts; ++c)
                    if (outs[c] != nullptr)
                        outs[c][i] += noiseLevel * noiseSign (k);
            continue;
        }
        const auto x = in != nullptr ? std::abs (in[i]) : 0.0f;

        // the first period: the input's noise floor
        if (at < period)
        {
            noiseSum += (double) x * x;
            ++noiseCount;
        }

        // listening for the last click: its loudest sample
        if (lastClick >= 0 && x > best)
        {
            best = x;
            bestAt = at;
        }

        if (at > 0 && at % period == 0)
        {
            // the window of the previous click closes
            if (lastClick >= 0)
            {
                const auto noise = noiseCount > 0 ? (float) std::sqrt (noiseSum / (double) noiseCount) : 0.0f;
                if (best > std::max (0.002f, 8.0f * noise) && found < maxClicks)
                {
                    delays[(std::size_t) found] = (int) (bestAt - (lastClick + clickPeak));
                    peaks[(std::size_t) found] = best;
                    ++found;
                }
                lastClick = -1;
                best = 0.0f;
                bestAt = -1;
            }

            if (sent < clicks)
            {
                lastClick = at;
                ++sent;
            }
            else if (noiseLength > 0 && found < std::max (3, (sent * 3) / 4))
            {
                // (round 190zn) too few clicks came back: the noise, from the next sample
                noiseFrom = at + 1;
                noisePhase.store (true, std::memory_order_release);
            }
            else
            {
                running.store (false, std::memory_order_release);
                position = at;
                return;
            }
        }

        // the click itself (it may continue into the next block)
        if (lastClick >= 0 && at - lastClick < (std::int64_t) clickShape.size())
            for (int c = 0; c < numOuts; ++c)
                if (outs[c] != nullptr)
                    outs[c][i] += level * clickShape[(std::size_t) (at - lastClick)];
    }
    position += n;
}

LatencyPing::Result LatencyPing::result() const
{
    Result r;
    r.sent = sent;
    r.found = found;
    r.noise = noiseCount > 0 ? (float) std::sqrt (noiseSum / (double) noiseCount) : 0.0f;
    if (noiseDone) // (round 190zn) the clicks did not come back: the noise's correlation
    {
        r.method = Method::noise;
        std::vector<float> reference ((std::size_t) noiseLength);
        for (std::int64_t k = 0; k < noiseLength; ++k)
            reference[(std::size_t) k] = noiseSign (k);
        float margin = 0.0f, gain = 0.0f;
        const auto lag = correlationLag (noiseRec.data(), (std::int64_t) noiseRec.size(), reference.data(), noiseLength, noiseLag, margin, gain);
        r.samples = std::max (0, lag);
        r.marginDb = margin;
        r.peak = std::abs (gain) / noiseLevel;
        // (an 8 dB margin: with nothing coming back, the two largest of the lags' correlations lie within ~1 dB)
        if (lag < 0 || margin < 8.0f)
            r.problem = "no signal";
        r.ok = r.problem.empty();
        return r;
    }
    if (found == 0)
    {
        r.problem = "no signal";
        return r;
    }
    std::vector<int> d (delays.begin(), delays.begin() + found);
    std::sort (d.begin(), d.end());
    r.samples = d[d.size() / 2];
    r.spread = d.back() - d.front();
    std::vector<float> pk (peaks.begin(), peaks.begin() + found);
    std::sort (pk.begin(), pk.end());
    r.peak = pk[pk.size() / 2];
    if (found < std::max (3, (sent * 3) / 4))
        r.problem = "clicks missing";
    else if (r.spread > 4)
        r.problem = "unstable";
    else if (r.samples < 0)
        r.problem = "no signal";
    r.ok = r.problem.empty();
    return r;
}

namespace
{
// in-place radix-2 FFT (size a power of two); the inverse is scaled by 1/n
void fft (std::vector<std::complex<double>>& a, bool inverse)
{
    const auto n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        auto bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }
    std::vector<std::complex<double>> twiddle (n / 2);
    const auto pi = 3.14159265358979323846;
    for (std::size_t k = 0; k < n / 2; ++k)
        twiddle[k] = std::polar (1.0, (inverse ? 2.0 : -2.0) * pi * (double) k / (double) n);
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        const auto step = n / len;
        for (std::size_t i = 0; i < n; i += len)
            for (std::size_t j = 0; j < len / 2; ++j)
            {
                const auto u = a[i + j];
                const auto v = a[i + j + len / 2] * twiddle[j * step];
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
            }
    }
    if (inverse)
        for (auto& x : a)
            x /= (double) n;
}
} // namespace

int correlationLag (const float* recorded, std::int64_t recordedLength, const float* reference, std::int64_t referenceLength,
                    std::int64_t maxLag, float& marginDb, float& gain)
{
    marginDb = 0.0f;
    gain = 0.0f;
    maxLag = std::min (maxLag, recordedLength - referenceLength + 1);
    if (recordedLength <= 0 || referenceLength <= 0 || maxLag <= 0)
        return -1;
    // c[L] = sum over k of recorded[k + L] * reference[k] = IFFT (R * conj (S)) (no wrap: L + k < recordedLength <= n)
    std::size_t n = 1;
    while ((std::int64_t) n < recordedLength)
        n <<= 1;
    std::vector<std::complex<double>> r (n), s (n);
    double energy = 0.0;
    for (std::int64_t k = 0; k < recordedLength; ++k)
        r[(std::size_t) k] = recorded[k];
    for (std::int64_t k = 0; k < referenceLength; ++k)
    {
        s[(std::size_t) k] = reference[k];
        energy += (double) reference[k] * reference[k];
    }
    fft (r, false);
    fft (s, false);
    for (std::size_t k = 0; k < n; ++k)
        r[k] *= std::conj (s[k]);
    fft (r, true);
    std::int64_t best = 0;
    for (std::int64_t L = 1; L < maxLag; ++L)
        if (std::abs (r[(std::size_t) L].real()) > std::abs (r[(std::size_t) best].real()))
            best = L;
    double second = 0.0;
    for (std::int64_t L = 0; L < maxLag; ++L)
        if (std::abs (L - best) > 8)
            second = std::max (second, std::abs (r[(std::size_t) L].real()));
    const auto peak = std::abs (r[(std::size_t) best].real());
    if (! (peak > 0.0) || ! std::isfinite (peak))
        return -1;
    marginDb = second > 0.0 ? (float) (20.0 * std::log10 (peak / second)) : 200.0f;
    gain = energy > 0.0 ? (float) (r[(std::size_t) best].real() / energy) : 0.0f;
    return (int) best;
}

// --- take stream ----------------------------------------------------------------------------------------------------

TakeStream::TakeStream (int channels, int capacityFrames)
    : numChannels (std::clamp (channels, 1, 2))
{
    std::uint64_t c = 1;
    while (c < (std::uint64_t) std::max (1024, capacityFrames))
        c <<= 1;
    capacity = c;
    mask = c - 1;
    ring.assign ((std::size_t) (capacity * (std::uint64_t) numChannels), 0.0f);
}

void TakeStream::push (const float* const* data, int n) noexcept
{
    if (n <= 0)
        return;

    const auto w = writeIndex.load (std::memory_order_relaxed);
    const auto r = readIndex.load (std::memory_order_acquire);
    auto space = (std::int64_t) (capacity - (w - r));

    // frames lost earlier go in as a gap right here, before anything newer
    if (pendingGap > 0)
    {
        const auto gw = gapWrite.load (std::memory_order_relaxed);
        if (gw - gapRead.load (std::memory_order_acquire) < maxGaps && space > 0)
        {
            gaps[(std::size_t) (gw % maxGaps)] = { w, pendingGap };
            gapWrite.store (gw + 1, std::memory_order_release);
            pendingGap = 0;
        }
        else
            space = 0; // keep the order: these frames are lost too
    }

    const auto count = (int) std::min<std::int64_t> (n, std::max<std::int64_t> (0, space));
    // (round 190pz: in at most two pieces, the ring's end and its start, instead of a masked index per sample)
    const auto at = (std::size_t) (w & mask);
    const auto first = std::min<std::size_t> ((std::size_t) count, (std::size_t) capacity - at);
    for (int c = 0; c < numChannels; ++c)
    {
        auto* dest = ring.data() + (std::size_t) c * capacity;
        const auto* src = data != nullptr ? data[c] : nullptr;
        if (src != nullptr)
        {
            std::copy (src, src + first, dest + at);
            std::copy (src + first, src + count, dest);
        }
        else
        {
            std::fill (dest + at, dest + at + first, 0.0f);
            std::fill (dest, dest + ((std::size_t) count - first), 0.0f);
        }
    }
    writeIndex.store (w + (std::uint64_t) count, std::memory_order_release);

    if (count < n)
    {
        pendingGap += n - count;
        lost.fetch_add (n - count, std::memory_order_relaxed);
    }
    pushed.fetch_add (n, std::memory_order_release);
}

void TakeStream::pushSilence (int n) noexcept
{
    push (nullptr, n);
}

void TakeStream::finish() noexcept
{
    finishedPending.store (pendingGap, std::memory_order_release);
    pendingGap = 0;
}

bool TakeStream::empty() const noexcept
{
    return writeIndex.load (std::memory_order_acquire) == readIndex.load (std::memory_order_relaxed) && zerosLeft == 0
           && gapRead.load (std::memory_order_relaxed) == gapWrite.load (std::memory_order_acquire)
           && finishedPending.load (std::memory_order_acquire) == 0;
}

int TakeStream::pull (float* const* out, int maxFrames) noexcept
{
    int done = 0;
    while (done < maxFrames)
    {
        if (zerosLeft > 0)
        {
            const auto k = (int) std::min<std::int64_t> (zerosLeft, maxFrames - done);
            for (int c = 0; c < numChannels; ++c)
                std::fill (out[c] + done, out[c] + done + k, 0.0f);
            zerosLeft -= k;
            done += k;
            continue;
        }

        const auto r = readIndex.load (std::memory_order_relaxed);
        const auto w = writeIndex.load (std::memory_order_acquire);
        auto limit = w;
        const auto gr = gapRead.load (std::memory_order_relaxed);
        if (gr != gapWrite.load (std::memory_order_acquire))
        {
            const auto& g = gaps[(std::size_t) (gr % maxGaps)];
            if (g.at == r)
            {
                zerosLeft = g.frames;
                gapRead.store (gr + 1, std::memory_order_release);
                continue;
            }
            limit = std::min (limit, g.at);
        }

        const auto available = (int) std::min<std::uint64_t> (limit - r, (std::uint64_t) (maxFrames - done));
        if (available <= 0)
        {
            // the audio thread let go of this take: what it lost at the very end
            if (r == w && gr == gapWrite.load (std::memory_order_acquire))
                if (const auto rest = finishedPending.exchange (0, std::memory_order_acq_rel); rest > 0)
                {
                    zerosLeft = rest;
                    continue;
                }
            break;
        }
        const auto at = (std::size_t) (r & mask);
        const auto first = std::min<std::size_t> ((std::size_t) available, (std::size_t) capacity - at);
        for (int c = 0; c < numChannels; ++c)
        {
            const auto* src = ring.data() + (std::size_t) c * capacity;
            std::copy (src + at, src + at + first, out[c] + done);
            std::copy (src, src + ((std::size_t) available - first), out[c] + done + first);
        }
        readIndex.store (r + (std::uint64_t) available, std::memory_order_release);
        done += available;
    }
    return done;
}

// --- WAV file -------------------------------------------------------------------------------------------------------

namespace
{
void put16 (unsigned char* p, std::uint32_t v) { p[0] = (unsigned char) v; p[1] = (unsigned char) (v >> 8); }
void put32 (unsigned char* p, std::uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        p[i] = (unsigned char) (v >> (8 * i));
}
std::uint32_t get32 (const unsigned char* p) { return (std::uint32_t) p[0] | (std::uint32_t) p[1] << 8 | (std::uint32_t) p[2] << 16 | (std::uint32_t) p[3] << 24; }
std::uint16_t get16 (const unsigned char* p) { return (std::uint16_t) (p[0] | p[1] << 8); }

void syncToDisk (std::FILE* f)
{
    std::fflush (f);
#if defined(_WIN32)
    _commit (_fileno (f));
#else
    fsync (fileno (f));
#endif
}

std::int64_t fileSize (std::FILE* f)
{
#if defined(_WIN32)
    _fseeki64 (f, 0, SEEK_END);
    return _ftelli64 (f);
#else
    fseeko (f, 0, SEEK_END);
    return (std::int64_t) ftello (f);
#endif
}

void seekTo (std::FILE* f, std::int64_t at)
{
#if defined(_WIN32)
    _fseeki64 (f, at, SEEK_SET);
#else
    fseeko (f, (off_t) at, SEEK_SET);
#endif
}

std::FILE* openFile (const std::string& path, const char* mode) { return upath::openFile (path, mode); } // (UTF-8 path; _wfopen on Windows)

constexpr int headerSize = 44;
} // namespace

WavTakeWriter::~WavTakeWriter()
{
    close();
}

bool WavTakeWriter::open (const std::string& path, double sampleRate, int channels, SampleFormat f, double syncSeconds, double durableSeconds,
                          double durablePhase)
{
    close();
    numChannels = std::clamp (channels, 1, 2);
    format = f;
    rate = sampleRate > 0.0 ? sampleRate : 48000.0;
    written = sinceSync = 0;
    syncFrames = std::max<std::int64_t> (1024, (std::int64_t) (syncSeconds * rate));
    durableFrames = std::max (syncFrames, (std::int64_t) (durableSeconds * rate));
    sinceDurable = (std::int64_t) (std::clamp (durablePhase, 0.0, 1.0) * (double) (durableFrames - 1));
    systemError = {};
    name = path;
    broken = false;
    writeblock::clearLastError(); // (round 191s: the code read below is this open's)
    file = openFile (path, "wb");
    if (file == nullptr)
    {
        systemError = writeblock::lastError();
        problem = "could not create the file";
        return false;
    }
    std::setvbuf (file, nullptr, _IOFBF, 1 << 16);
    if (! writeHeader())
    {
        problem = "could not write the file";
        std::fclose (file);
        file = nullptr;
        return false;
    }
    return true;
}

bool WavTakeWriter::changeFormat (SampleFormat newFormat)
{
    if (file == nullptr)
        return false;
    if (newFormat == format)
        return true;
    if (written != 0)
        return false;
    format = newFormat;
    return writeHeader();
}

bool WavTakeWriter::writeHeader()
{
    const auto bytes = bytesPerSample (format);
    const auto data = (std::uint64_t) written * (std::uint64_t) (bytes * numChannels);
    const auto data32 = (std::uint32_t) std::min<std::uint64_t> (data, 0xFFFFFFFFull - headerSize);
    unsigned char h[headerSize] {};
    std::memcpy (h, "RIFF", 4);
    put32 (h + 4, data32 + headerSize - 8);
    std::memcpy (h + 8, "WAVEfmt ", 8);
    put32 (h + 16, 16);
    put16 (h + 20, format == SampleFormat::float32 ? 3 : 1);
    put16 (h + 22, (std::uint32_t) numChannels);
    put32 (h + 24, (std::uint32_t) std::llround (rate));
    put32 (h + 28, (std::uint32_t) std::llround (rate) * (std::uint32_t) (bytes * numChannels));
    put16 (h + 32, (std::uint32_t) (bytes * numChannels));
    put16 (h + 34, (std::uint32_t) (bytes * 8));
    std::memcpy (h + 36, "data", 4);
    put32 (h + 40, data32);
    seekTo (file, 0);
    const auto ok = std::fwrite (h, 1, headerSize, file) == (std::size_t) headerSize;
    seekTo (file, headerSize + (std::int64_t) data);
    return ok;
}

bool WavTakeWriter::write (const float* const* data, int n)
{
    if (file == nullptr || n <= 0)
        return file != nullptr;
    const auto bytes = bytesPerSample (format);
    buffer.resize ((std::size_t) n * (std::size_t) (bytes * numChannels));
    auto* p = buffer.data();
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < numChannels; ++c)
        {
            auto x = data[c] != nullptr ? data[c][i] : 0.0f;
            if (format == SampleFormat::float32)
            {
                std::uint32_t u;
                std::memcpy (&u, &x, 4);
                put32 (p, u);
                p += 4;
            }
            else if (format == SampleFormat::pcm16)
            {
                if (! (x == x))
                    x = 0.0f;
                const auto v = (std::int32_t) std::lrint (std::clamp ((double) x, -1.0, 1.0) * 32767.0);
                p[0] = (unsigned char) v;
                p[1] = (unsigned char) (v >> 8);
                p += 2;
            }
            else
            {
                if (! (x == x))
                    x = 0.0f;
                const auto v = (std::int32_t) std::lrint (std::clamp ((double) x, -1.0, 1.0) * 8388607.0);
                p[0] = (unsigned char) v;
                p[1] = (unsigned char) (v >> 8);
                p[2] = (unsigned char) (v >> 16);
                p += 3;
            }
        }
    if (std::fwrite (buffer.data(), 1, buffer.size(), file) != buffer.size())
    {
        if (! systemError.failed())
            systemError = { errno, false }; // (round 191s; fwrite sets errno)
        problem = "the disk is full or the file could not be written";
        broken = true;
        return false;
    }
    written += n;
    sinceSync += n;
    sinceDurable += n;
    if (sinceDurable >= durableFrames) // (round 190pz: durable on the disk every durableSeconds, with a fresh header)
    {
        sinceDurable = sinceSync = 0;
        if (! writeHeader())
        {
            broken = true;
            return false;
        }
        syncToDisk (file);
    }
    else if (sinceSync >= syncFrames) // (a crash of LYNX: the system has it)
    {
        sinceSync = 0;
        if (! writeHeader())
        {
            broken = true;
            return false;
        }
        broken = std::fflush (file) != 0 || broken;
    }
    return true;
}

bool WavTakeWriter::close()
{
    if (file == nullptr)
        return true;
    auto ok = writeHeader();
    ok = std::fflush (file) == 0 && ok;
    syncToDisk (file);
    ok = std::fclose (file) == 0 && ok;
    file = nullptr;
    if (broken || ! ok) // (round 192e: the header counted samples that never reached the full disk; its bytes are there already, no room needed)
        repairWav (name, &written);
    return ok;
}

void WavTakeWriter::abandon()
{
    if (file != nullptr)
        std::fclose (file);
    file = nullptr;
}

namespace
{
struct WavLayout
{
    int format = 0, channels = 0, bits = 0;
    double rate = 0.0;
    std::int64_t dataAt = -1;
    std::uint32_t dataSize = 0, riffSize = 0;
    std::int64_t dataSizeAt = -1;
};

bool parseLayout (std::FILE* f, WavLayout& w)
{
    unsigned char h[12];
    seekTo (f, 0);
    if (std::fread (h, 1, 12, f) != 12 || std::memcmp (h, "RIFF", 4) != 0 || std::memcmp (h + 8, "WAVE", 4) != 0)
        return false;
    w.riffSize = get32 (h + 4);
    std::int64_t at = 12;
    for (int guard = 0; guard < 64; ++guard)
    {
        unsigned char c[8];
        seekTo (f, at);
        if (std::fread (c, 1, 8, f) != 8)
            return false;
        const auto size = get32 (c + 4);
        if (std::memcmp (c, "fmt ", 4) == 0)
        {
            unsigned char fmt[16];
            if (size < 16 || std::fread (fmt, 1, 16, f) != 16)
                return false;
            w.format = get16 (fmt);
            w.channels = get16 (fmt + 2);
            w.rate = (double) get32 (fmt + 4);
            w.bits = get16 (fmt + 14);
            if (w.format == 0xFFFE && size >= 40) // extensible: the sub-format's first two bytes
            {
                unsigned char ext[24];
                if (std::fread (ext, 1, 24, f) == 24)
                    w.format = get16 (ext + 8);
            }
        }
        else if (std::memcmp (c, "data", 4) == 0)
        {
            w.dataSizeAt = at + 4;
            w.dataAt = at + 8;
            w.dataSize = size;
            return w.channels > 0 && w.bits > 0;
        }
        at += 8 + (std::int64_t) size + (size & 1);
    }
    return false;
}
} // namespace

bool repairWav (const std::string& path, std::int64_t* frames, bool* changed)
{
    if (changed != nullptr)
        *changed = false;
    auto* f = openFile (path, "r+b");
    if (f == nullptr)
        return false;
    WavLayout w;
    if (! parseLayout (f, w))
    {
        std::fclose (f);
        return false;
    }
    const auto size = fileSize (f);
    const auto align = (std::int64_t) w.channels * (w.bits / 8);
    auto data = std::max<std::int64_t> (0, size - w.dataAt);
    data = std::min<std::int64_t> (data, 0xFFFFFFFFll - w.dataAt);
    if (align > 0)
        data -= data % align;
    auto ok = true;
    if ((std::int64_t) w.dataSize != data || (std::int64_t) w.riffSize != data + w.dataAt - 8)
    {
        unsigned char b[4];
        put32 (b, (std::uint32_t) data);
        seekTo (f, w.dataSizeAt);
        ok = std::fwrite (b, 1, 4, f) == 4;
        put32 (b, (std::uint32_t) (data + w.dataAt - 8));
        seekTo (f, 4);
        ok = std::fwrite (b, 1, 4, f) == 4 && ok;
        if (changed != nullptr)
            *changed = true;
    }
    if (frames != nullptr)
        *frames = align > 0 ? data / align : 0;
    ok = std::fclose (f) == 0 && ok;
    return ok;
}

bool readWav (const std::string& path, std::vector<std::vector<float>>& channels, double* sampleRate)
{
    auto* f = openFile (path, "rb");
    if (f == nullptr)
        return false;
    WavLayout w;
    if (! parseLayout (f, w) || ! (w.format == 1 || w.format == 3) || ! (w.bits == 16 || w.bits == 24 || w.bits == 32))
    {
        std::fclose (f);
        return false;
    }
    const auto bytes = w.bits / 8;
    const auto frames = (std::int64_t) w.dataSize / (bytes * w.channels);
    std::vector<unsigned char> raw ((std::size_t) (frames * bytes * w.channels));
    seekTo (f, w.dataAt);
    const auto got = std::fread (raw.data(), 1, raw.size(), f);
    std::fclose (f);
    if (got != raw.size())
        return false;
    channels.assign ((std::size_t) w.channels, std::vector<float> ((std::size_t) frames));
    const auto* p = raw.data();
    for (std::int64_t i = 0; i < frames; ++i)
        for (int c = 0; c < w.channels; ++c)
        {
            float x = 0.0f;
            if (w.format == 3 && bytes == 4)
            {
                const auto u = get32 (p);
                std::memcpy (&x, &u, 4);
            }
            else if (bytes == 3)
            {
                auto v = (std::int32_t) ((std::uint32_t) p[0] | (std::uint32_t) p[1] << 8 | (std::uint32_t) p[2] << 16);
                if (v & 0x800000)
                    v -= 0x1000000;
                x = (float) v / 8388607.0f;
            }
            else if (bytes == 2)
                x = (float) (std::int16_t) get16 (p) / 32767.0f;
            else
                x = (float) ((double) (std::int32_t) get32 (p) / 2147483647.0);
            channels[(std::size_t) c][(std::size_t) i] = x;
            p += bytes;
        }
    if (sampleRate != nullptr)
        *sampleRate = w.rate;
    return true;
}

// --- journal, names -----------------------------------------------------------------------------------------------

std::string journalText (const Journal& j)
{
    std::ostringstream s;
    s.precision (17);
    s << "lynxrec=1\nwav=" << j.wav << "\nfirstTick=" << j.firstTick << "\nticksPerSample=" << j.ticksPerSample << "\nsampleRate=" << j.sampleRate
      << "\nlatency=" << j.latency << "\ninsert=" << std::max (0, j.insert) << "\nplaysThrough=" << j.insert << "\nplaylistTrack=" << j.playlistTrack
      << "\nproject=" << j.project << "\n";
    return s.str();
}

bool parseJournal (const std::string& text, Journal& j)
{
    std::istringstream in (text);
    std::string line;
    bool any = false, through = false;
    while (std::getline (in, line))
    {
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        const auto eq = line.find ('=');
        if (eq == std::string::npos)
            continue;
        const auto key = line.substr (0, eq), v = line.substr (eq + 1);
        // (round 190xd: the whole numbers without std::stoi; a damaged one still rejects the journal, below)
        struct Damaged {};
        const auto whole = [] (const std::string& text) {
            if (const auto n = safenum::readInt (text))
                return *n;
            throw Damaged {};
        };
        try
        {
            if (key == "lynxrec")
                any = true;
            else if (key == "wav")
                j.wav = v;
            else if (key == "firstTick")
                j.firstTick = std::stod (v);
            else if (key == "ticksPerSample")
                j.ticksPerSample = std::stod (v);
            else if (key == "sampleRate")
                j.sampleRate = std::stod (v);
            else if (key == "latency")
                j.latency = whole (v);
            else if (key == "insert" && ! through) // (older journals: 0 = a new insert)
                j.insert = whole (v) > 0 ? whole (v) : -1;
            else if (key == "playsThrough")
                j.insert = whole (v), through = true;
            else if (key == "playlistTrack")
                j.playlistTrack = whole (v);
            else if (key == "project")
                j.project = v;
        }
        catch (...)
        {
            return false;
        }
    }
    return any && ! j.wav.empty() && j.ticksPerSample > 0.0;
}

std::string takeName (const std::string& trackName, int take)
{
    std::string name;
    for (const auto ch : trackName)
    {
        const auto c = (unsigned char) ch;
        name.push_back (c < 32 || std::strchr ("<>:\"/\\|?*", ch) != nullptr ? '_' : ch);
    }
    while (! name.empty() && (name.back() == ' ' || name.back() == '.'))
        name.pop_back();
    while (! name.empty() && name.front() == ' ')
        name.erase (name.begin());
    if (name.empty())
        name = "Audio";
    return name + "_Take" + std::to_string (std::max (1, take));
}

double minutesLeft (std::int64_t bytesFree, double sampleRate, int channels, SampleFormat format) noexcept
{
    const auto perSecond = sampleRate * std::max (1, channels) * bytesPerSample (format);
    return perSecond > 0.0 ? (double) std::max<std::int64_t> (0, bytesFree) / perSecond / 60.0 : 0.0;
}
} // namespace lynx::takes
