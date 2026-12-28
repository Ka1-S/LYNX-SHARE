#pragma once

// Issue #493 (round 190xm): a Playlist audio clip's voice follows the edits of its clip while the song plays.
//
// An audio clip's voice is keyed by the clip's index in the Playlist (core/Scheduler.h audioClipKey): its "off" at the
// clip's end, and every later look-up (a launched clip cutting the track, the Playlist mutes), find it by that key.
// Before this round an edit while playing left the voices as they were:
// - a clip deleted, or Split (Split at silence appends its pieces, the Playlist then sorts its clips by start) shifted
//   the indices of the clips after it away from their voices' keys: their "off"s missed them and each played on to
//   its file's end under the clips that came next (the same stem twice, louder, until its file ended);
// - a clip cut short behind the play head (Split while its first piece is over) kept playing (its end had passed,
//   no "off" came);
// - an Undo of that cut left the stem silent from where the piece under the play head ended until the next Play (the
//   whole clip had started long before: nothing started it again).
//
// Now each snapshot (RackState::build, RackState::clipStep) matches its Playlist's audio clips with the previous
// snapshot's: the same clip is the one on the same channel and track, starting at the same tick with the same offset
// (its length may change: a cut, a trim, an Undo of a cut). The renderer, at the first block of the new snapshot,
// gives each voice the key of its clip's new index (Instrument::moveClipKeys; a gone clip's voice ends there, with
// its declick); then (followClipsAt) each clip in progress that plays and whose voice does not sound starts there,
// mid-way, as a start of playback starts it, and the voice of a clip now over ends. An edit that changes no audio
// clip (a pattern clip, a colour, a level) gives no voice another key; the clips in progress are looked at all the
// same: a channel built again took its voices with it. Offline renders never edit while playing: unchanged.
//
// LYNX_CLIP_FOLLOW=0 switches it off (A/B; the tests compare both).

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/Scheduler.h"
#include "core/Song.h"

namespace lynx::clipfollow
{
inline std::atomic<bool>& enabled() noexcept
{
    static std::atomic<bool> on { [] {
        const auto* v = std::getenv ("LYNX_CLIP_FOLLOW");
        return v == nullptr || std::strcmp (v, "0") != 0;
    }() };
    return on;
}

struct Match
{
    std::vector<std::int32_t> to; // [previous index] the clip's index now, `gone` (or not an audio clip), `elsewhere`
    bool moved = false;           // some audio clip's index or length changed, or one is gone
    // A drag moves its clips on every mouse move. While the button is down an existing clip keeps its voice (found by its
    // uid) instead of ending and starting it again at every step; after the release the normal match runs once more and
    // puts the voice at the clip's final place. Without this each step started a voice under the one still fading out:
    // a 30-step drag of a sounding stem reached 1.37 times one voice for 10 ms at a time.
    bool held = false;
    // The clips (by uid) whose sounding voice still reads from where a drag took them up, and the start they had there.
    // Carried from snapshot to snapshot while the drag goes on; the first one after it ends those voices, and
    // followClipsAt starts them at the clip's place. Empty = none.
    std::vector<std::pair<std::uint64_t, std::int64_t>> behind;
    // Round 192e: the clips (index now) whose voice a gone piece of theirs handed on (an Undo of Split at silence): that
    // voice still has the piece's end and fades; the renderer gives it the clip's (Instrument::reshapeClipKey). Empty = none.
    std::vector<std::int32_t> carried;
};

// One snapshot's step from the snapshot it was built from (`from`, its serial). The steps chain back (`before`) so a
// renderer that skipped snapshots (two edits published between its blocks, as an edit and the Playlist's sort after
// it) applies every step since the one it played. The last maxDepth steps are always there (recent, below).
struct Step
{
    static constexpr int maxDepth = 16;
    std::uint64_t from = 0;
    Match match;
    std::shared_ptr<const Step> before;
    int depth = 1;
};

// The chain a new step goes on: `last` itself, or, once it is twice as long as a renderer looks back, a copy of its newest
// maxDepth steps (the older ones are let go). Cut off whole instead, each sixteenth step stood alone: a renderer that had
// skipped the snapshot before it found no way back and applied nothing.
inline std::shared_ptr<const Step> recent (const std::shared_ptr<const Step>& last)
{
    if (last == nullptr || last->depth < 2 * Step::maxDepth)
        return last;
    std::vector<const Step*> newest;
    for (const auto* s = last.get(); s != nullptr && (int) newest.size() < Step::maxDepth; s = s->before.get())
        newest.push_back (s);
    std::shared_ptr<const Step> chain;
    for (auto s = newest.rbegin(); s != newest.rend(); ++s)
    {
        auto copy = std::make_shared<Step>();
        copy->from = (*s)->from;
        copy->match = (*s)->match;
        copy->before = chain;
        copy->depth = chain != nullptr ? chain->depth + 1 : 1;
        chain = std::move (copy);
    }
    return chain;
}

// Round 192e (#493): `b` reads the same file at the same time as `a` (the same start − offset), and nothing but where each
// starts and ends differs: its length, its fades and crossfades there, its uid. A piece of `a` that Split at silence left
// (core/StripSilence.h), or `a` again after an Undo of that. A voice of one plays exactly what the other would there.
inline bool sameBetweenEdges (const Clip& a, const Clip& b) noexcept
{
    if (a.kind != ClipKind::audio || b.kind != ClipKind::audio || a.reversed || b.start - b.offset != a.start - a.offset)
        return false;
    auto same = b;
    same.start = a.start;
    same.offset = a.offset;
    same.length = a.length;
    same.fadeIn = a.fadeIn;
    same.fadeOut = a.fadeOut;
    same.fadeInTension = a.fadeInTension;
    same.fadeOutTension = a.fadeOutTension;
    same.crossfadeIn = a.crossfadeIn;
    same.crossfadeOut = a.crossfadeOut;
    same.uid = a.uid;
    return same == a;
}

// The clip of `playlist` that holds tick `at` and plays on what Playlist clip `index` plays there (sameBetweenEdges), with no
// fade or crossfade where it starts; else −1. A voice that sounds `index`, cut short behind the song position, goes on as
// that clip's: the same samples at the same time, not a second voice of the same place started while the first one's end
// still sounds (1.16 times one voice after Split at silence in a project without clip ids). Fades that Split at silence
// would add at the cut (none by default) leave it to end and start again, as before.
// `from`: the first clip looked at (of two clips the same stacked and both split, the second one's voice takes the next
// piece when the first piece already has the first one's). `schedule`: the snapshot's index of the Playlist by time; with
// it only the clips near `at` are looked at (round 192e: at an edit, every voice still sounding of a clip that ended
// looked through all 1,501 clips of a song, a tenth more for that block than in 0.1.35.1).
inline int alignedContinuation (const std::vector<Clip>& playlist, std::size_t index, double at, std::size_t from = 0,
                                const ScheduleIndex* schedule = nullptr) noexcept
{
    if (index >= playlist.size())
        return -1;
    const auto fits = [&playlist, index, at] (std::size_t j) {
        const auto& b = playlist[j];
        return j != index && (double) b.start <= at && at < (double) b.end() && b.fadeIn <= 0 && b.crossfadeIn <= 0
               && sameBetweenEdges (playlist[index], b);
    };
    if (schedule != nullptr && schedule->bucketTicks > 0 && schedule->clipCount == playlist.size() && schedule->bucketFirst.size() >= 2
        && std::isfinite (at))
    {
        // (the bucket of `at` holds, in Playlist order, every clip that meets it: all that can hold `at`)
        const auto buckets = (std::int64_t) schedule->bucketFirst.size() - 1;
        const auto b = (std::size_t) std::clamp<std::int64_t> ((std::int64_t) std::floor (at / (double) schedule->bucketTicks), 0, buckets - 1);
        for (auto k = schedule->bucketFirst[b]; k < schedule->bucketFirst[b + 1]; ++k)
            if (const auto j = (std::size_t) schedule->bucketClips[k]; j >= from && j < playlist.size() && fits (j))
                return (int) j;
        return -1;
    }
    for (std::size_t j = from; j < playlist.size(); ++j)
        if (fits (j))
            return (int) j;
    return -1;
}

// channelNow (round 190zq, item 2): the number each channel of `before` has in `now` (−1 = gone), when channels were put in,
// removed or moved between the two (RackState::channelFrom, by identity); null = the same numbers. Before, a channel put in
// before others renumbered every later audio clip's channel, none matched, and every clip in progress started again.
// pitchedChannels: which channels of `now` have a clip with a pitch of its own (null = none).
inline Match match (const std::vector<Clip>& before, const std::vector<Clip>& now, const std::vector<int>* channelNow = nullptr,
                    bool keepMovedClips = false, const std::vector<std::pair<std::uint64_t, std::int64_t>>* behindBefore = nullptr,
                    const std::vector<char>* pitchedChannels = nullptr)
{
    Match m;
    // (the start its voice was started from, when a drag took it up; null = this drag never moved it)
    std::unordered_map<std::uint64_t, std::int64_t> takenUp;
    if (behindBefore != nullptr)
        takenUp.insert (behindBefore->begin(), behindBefore->end());
    const auto takenUpAt = [&takenUp] (const Clip& c) -> const std::int64_t* {
        const auto it = takenUp.empty() || c.uid == 0 ? takenUp.end() : takenUp.find (c.uid);
        return it != takenUp.end() ? &it->second : nullptr;
    };
    const auto channelOf = [channelNow] (const Clip& c) {
        return channelNow != nullptr && c.channel >= 0 && (std::size_t) c.channel < channelNow->size() ? (*channelNow)[(std::size_t) c.channel] : c.channel;
    };
    m.to.assign (before.size(), -1);
    const auto keyOf = [] (const Clip& c, int channel) {
        auto h = (std::uint64_t) (std::uint32_t) channel * 0x9E3779B97F4A7C15ull;
        h ^= (std::uint64_t) (std::uint32_t) c.track + 0x632BE59BD9B4E019ull + (h << 6) + (h >> 2);
        h ^= (std::uint64_t) c.start + 0x8CB92BA72F3D8DD7ull + (h << 6) + (h >> 2);
        h ^= (std::uint64_t) c.offset + 0x2545F4914F6CDD1Dull + (h << 6) + (h >> 2);
        return h;
    };
    const auto same = [] (const Clip& a, int channel, const Clip& b) { // (both audio clips; `channel`: a's, as numbered in `now`)
        return a.start == b.start && channel == b.channel && a.track == b.track
               && a.offset == b.offset && a.offsetFraction == b.offsetFraction;
    };
    // The audio the voice reads stays what it was; only where the clip sits (track / start) may differ. Everything that
    // changes how the file is read (length, offsets, pitch, stretch, reverse) or its level/fades must match, so a move
    // that also changes one of those still ends the old voice and starts the changed sound at the new place.
    const auto samePlayed = [] (const Clip& a, const Clip& b) { // (what a voice takes from its clip when it starts)
        return a.pitch == b.pitch && a.reversed == b.reversed && a.stretch == b.stretch && a.gain == b.gain && a.pan == b.pan
               && a.fadeIn == b.fadeIn && a.fadeOut == b.fadeOut && a.fadeInTension == b.fadeInTension && a.fadeOutTension == b.fadeOutTension
               && a.linearFades == b.linearFades && a.flFadeFlags == b.flFadeFlags && a.fadeCurve == b.fadeCurve
               && a.envelope == b.envelope && a.followKey == b.followKey && a.keyShift == b.keyShift;
    };
    const auto sameAudio = [&channelOf, &samePlayed] (const Clip& a, const Clip& b) {
        return a.kind == ClipKind::audio && b.kind == ClipKind::audio && b.channel == channelOf (a) && a.length == b.length
               && a.offset == b.offset && a.offsetFraction == b.offsetFraction && a.muted == b.muted && samePlayed (a, b);
    };
    std::vector<char> used (now.size(), 0);
    // Most clips are where they were in the list, or a place or two further: both lists are walked side by side first, and the table
    // below is built only for what that leaves (an edit of one clip in a song of 1,500 paid for all of them).
    auto left = 0;
    {
        std::vector<std::int32_t> audio; // (the audio clips of `now`: a long run of pattern clips is walked past once)
        audio.reserve (now.size());
        for (std::size_t n = 0; n < now.size(); ++n)
            if (now[n].kind == ClipKind::audio)
                audio.push_back ((std::int32_t) n);
        std::size_t next = 0;
        for (std::size_t o = 0; o < before.size(); ++o)
        {
            if (before[o].kind != ClipKind::audio)
                continue;
            const auto channel = channelOf (before[o]);
            for (auto k = next; k < std::min (next + 3, audio.size()); ++k)
            {
                const auto n = (std::size_t) audio[k];
                if (now[n].uid != before[o].uid || ! same (before[o], channel, now[n]) || now[n].length != before[o].length)
                    continue;
                used[n] = 1;
                m.to[o] = (std::int32_t) n;
                next = k + 1;
                break;
            }
            left += m.to[o] < 0 ? 1 : 0;
        }
    }
    // two passes over the rest: the clips whose length stayed first, then the ones made shorter or longer
    if (left > 0)
    {
        std::unordered_multimap<std::uint64_t, std::int32_t> byKey;
        for (std::size_t n = 0; n < now.size(); ++n)
            if (now[n].kind == ClipKind::audio && ! used[n])
                byKey.emplace (keyOf (now[n], now[n].channel), (std::int32_t) n);
        for (const auto exact : { true, false })
            for (std::size_t o = 0; o < before.size(); ++o)
            {
                const auto& c = before[o];
                if (c.kind != ClipKind::audio || m.to[o] >= 0)
                    continue;
                const auto channel = channelOf (c); // (as numbered in `now`)
                const auto range = byKey.equal_range (keyOf (c, channel));
                std::int32_t best = -1;
                for (auto it = range.first; it != range.second; ++it)
                {
                    const auto n = it->second;
                    if (used[(std::size_t) n] || ! same (c, channel, now[(std::size_t) n]) || (exact && now[(std::size_t) n].length != c.length))
                        continue;
                    if (best < 0 || std::abs ((std::int64_t) n - (std::int64_t) o) < std::abs ((std::int64_t) best - (std::int64_t) o))
                        best = n;
                }
                if (best < 0)
                    continue;
                used[(std::size_t) best] = 1;
                m.to[o] = best;
                --left;
            }
    }
    // A clip that stays but is pitched differently: its voice took the pitch when it started, so it ends and the clip goes on
    // from here with the new one. On a channel with a pitched clip so does any other change of what is played: until 0.1.35
    // each edit built such a channel again (no Playlist to compare with: it looked newly pitched every time), and the change
    // was heard at once.
    const auto sameFades = [] (const Clip& a, const Clip& b) { // (an automatic crossfade too, and where the fade at the end begins)
        return a.effectiveFadeIn() == b.effectiveFadeIn() && a.effectiveFadeOut() == b.effectiveFadeOut()
               && (a.length == b.length || b.effectiveFadeOut() == 0);
    };
    for (std::size_t o = 0; o < before.size(); ++o)
        if (const auto n = m.to[o]; n >= 0)
        {
            const auto& a = before[o];
            const auto& b = now[(std::size_t) n];
            if (a.pitch != b.pitch
                || (pitchedChannels != nullptr && b.channel >= 0 && (std::size_t) b.channel < pitchedChannels->size()
                    && (*pitchedChannels)[(std::size_t) b.channel] != 0 && ! (samePlayed (a, b) && sameFades (a, b))))
            {
                m.to[o] = elsewhere;
                m.moved = true;
            }
        }
    // Clips keep their uid through a move (Clip::uid). A uid that is unique among the audio clips on both sides names
    // the same clip; two clips that merely look alike on other tracks stay distinct. (Counted only for the clips not found at
    // their place: most edits move none or a few.)
    const auto someLost = left > 0;
    struct Lost
    {
        std::uint64_t uid = 0;
        int before = 0, after = 0;
        std::int32_t at = -1; // its index in `now`
    };
    std::vector<Lost> lost; // (by uid)
    const auto lostOf = [&lost] (std::uint64_t uid) -> Lost* {
        const auto it = std::lower_bound (lost.begin(), lost.end(), uid, [] (const Lost& l, std::uint64_t u) { return l.uid < u; });
        return it != lost.end() && it->uid == uid ? &*it : nullptr;
    };
    if (someLost)
    {
        for (std::size_t o = 0; o < before.size(); ++o)
            if (before[o].kind == ClipKind::audio && m.to[o] == gone && before[o].uid != 0)
                lost.push_back ({ before[o].uid });
        std::sort (lost.begin(), lost.end(), [] (const Lost& a, const Lost& b) { return a.uid < b.uid; });
        lost.erase (std::unique (lost.begin(), lost.end(), [] (const Lost& a, const Lost& b) { return a.uid == b.uid; }), lost.end());
        if (! lost.empty())
        {
            for (const auto& c : before)
                if (c.kind == ClipKind::audio)
                    if (auto* l = lostOf (c.uid))
                        ++l->before;
            for (std::size_t n = 0; n < now.size(); ++n)
                if (now[n].kind == ClipKind::audio)
                    if (auto* l = lostOf (now[n].uid))
                    {
                        ++l->after;
                        l->at = (std::int32_t) n;
                    }
        }
    }
    // (the same clip's index in `now`; −1 = not there, or not one clip on both sides)
    const auto uniqueAt = [&lostOf] (const Clip& c) -> std::int32_t {
        const auto* l = c.kind == ClipKind::audio && c.uid != 0 ? lostOf (c.uid) : nullptr;
        return l != nullptr && l->before == 1 && l->after == 1 ? l->at : -1;
    };
    if (keepMovedClips) // a drag: let the clip keep its voice while the pointer moves it
        for (std::size_t o = 0; o < before.size(); ++o)
        {
            const auto& c = before[o];
            if (m.to[o] != gone)
                continue;
            const auto n = uniqueAt (c);
            if (n < 0 || used[(std::size_t) n] || ! sameAudio (c, now[(std::size_t) n]))
                continue;
            if (now[(std::size_t) n].track == c.track && now[(std::size_t) n].start == c.start)
                continue; // (already the positional match's, if it could be)
            used[(std::size_t) n] = 1;
            m.to[o] = n;
            m.held = true;
        }
    // Moving a clip only to another track keeps the same sample position: its voice simply goes on. A horizontal move
    // changes the position in the file and is left to end-and-resume once (moved=false here; the follow-up publish on
    // the release takes care of it).
    for (std::size_t o = 0; o < before.size(); ++o)
    {
        const auto& c = before[o];
        if (m.to[o] != gone)
            continue;
        const auto n = uniqueAt (c);
        if (n < 0 || used[(std::size_t) n] || ! sameAudio (c, now[(std::size_t) n]))
            continue;
        const auto& b = now[(std::size_t) n];
        if (b.start != c.start || b.track == c.track)
            continue;
        used[(std::size_t) n] = 1;
        m.to[o] = n;
        m.moved = true; // (its index may be the same: the new track may be muted, or the old one was)
    }
    if (behindBefore != nullptr || m.held)
        for (std::size_t o = 0; o < before.size(); ++o)
            // (once a drag moved it, it stays in the list until the release, also back at its old start: dragged past the play
            // head its first voice ended, and the one started under it on the way back reads from the place it had there)
            if (const auto n = m.to[o]; n >= 0 && before[o].uid != 0
                && (takenUpAt (before[o]) != nullptr || before[o].start != now[(std::size_t) n].start))
            {
                const auto* start = takenUpAt (before[o]);
                if (keepMovedClips)
                    m.behind.push_back ({ before[o].uid, start != nullptr ? *start : before[o].start });
                else // the drag is over: this voice ends, the clip goes on from its own place
                {
                    m.to[o] = elsewhere;
                    m.moved = true;
                }
            }
    // Round 192e (192d's reading): a clip gone into a clip of `now` that plays all of it on, the same file at the same time
    // (an Undo of Split at silence brings the whole clip back while the voice plays one of its pieces): the voice goes on as
    // that clip's instead of ending under a new one started at the same place. Found by channel and file time (start −
    // offset), so a split into many pieces is followed wherever the song position is. Not when the clip there kept its own
    // voice (one of the same clip twice on one spot was deleted: the other sounds on alone). The voice still has the end
    // and fades of the piece it began as: `carried` names the clip, and the renderer gives the voice the clip's own.
    {
        using Key = std::pair<std::int64_t, std::int64_t>; // (channel, start − offset)
        std::vector<std::pair<Key, std::size_t>> goneAt;
        for (std::size_t o = 0; o < before.size(); ++o) // (channels by their numbers in `now`, as the place match: −1 = gone)
            if (m.to[o] == gone && before[o].kind == ClipKind::audio && channelOf (before[o]) >= 0)
                goneAt.push_back ({ { channelOf (before[o]), before[o].start - before[o].offset }, o });
        if (! goneAt.empty())
        {
            std::sort (goneAt.begin(), goneAt.end());
            std::vector<char> kept (now.size(), 0);
            for (std::size_t k = 0; k < before.size(); ++k)
                if (const auto n = m.to[k]; n >= 0 && before[k].start == now[(std::size_t) n].start && before[k].length == now[(std::size_t) n].length)
                    kept[(std::size_t) n] = 1;
            std::vector<std::pair<std::int64_t, std::int64_t>> given; // (the stretches of time b took over, for the clip b)
            for (std::size_t n = 0; n < now.size(); ++n)
            {
                const auto& b = now[n];
                if (b.kind != ClipKind::audio || kept[n])
                    continue;
                given.clear();
                const Key key { b.channel, b.start - b.offset };
                for (auto it = std::lower_bound (goneAt.begin(), goneAt.end(), std::pair<Key, std::size_t> { key, 0 });
                     it != goneAt.end() && it->first == key; ++it)
                {
                    const auto o = it->second;
                    auto a = before[o];
                    a.channel = channelOf (a);
                    if (m.to[o] == gone && b.start <= a.start && a.end() <= b.end() && (a.start > b.start || b.fadeIn <= 0)
                        && sameBetweenEdges (a, b))
                    {
                        // (one piece for each stretch of time: of two clips the same stacked and both split, each clip
                        // back takes the pieces of one; an overlapping piece stays for the next clip like it, 192d's case)
                        const auto overlaps = std::any_of (given.begin(), given.end(), [&a] (const std::pair<std::int64_t, std::int64_t>& g) {
                            return a.start < g.second && g.first < a.end();
                        });
                        if (overlaps)
                            continue;
                        if (given.empty())
                            m.carried.push_back ((std::int32_t) n);
                        given.push_back ({ a.start, a.end() });
                        m.to[o] = (std::int32_t) n;
                        m.moved = true;
                        if (a.start == b.start && a.length == b.length)
                        {
                            // (a guard: one voice of the same clip goes on as b's, not one of each of two the same; no
                            // user edit that comes here is known, the stretches above already keep it to one)
                            kept[n] = 1;
                            break;
                        }
                    }
                }
            }
        }
    }
    if (someLost)
        for (std::size_t o = 0; o < before.size(); ++o)
            if (m.to[o] == gone && uniqueAt (before[o]) >= 0)
                m.to[o] = elsewhere;
    for (std::size_t o = 0; o < before.size() && ! m.moved; ++o)
        if (before[o].kind == ClipKind::audio)
            m.moved = m.to[o] != (std::int32_t) o || now[(std::size_t) m.to[o]].length != before[o].length;
    for (std::size_t n = 0; n < now.size() && ! m.moved; ++n) // (an audio clip added under the play head)
        m.moved = now[n].kind == ClipKind::audio && ! used[n];
    if (m.held)
        m.moved = true; // (the voice follows its clip's new index / the clips under the play head are looked at again)
    return m;
}
} // namespace lynx::clipfollow
