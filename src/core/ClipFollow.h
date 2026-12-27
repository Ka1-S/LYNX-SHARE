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

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <unordered_map>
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

// channelNow (round 190zq, item 2): the number each channel of `before` has in `now` (−1 = gone), when channels were put in,
// removed or moved between the two (RackState::channelFrom, by identity); null = the same numbers. Before, a channel put in
// before others renumbered every later audio clip's channel, none matched, and every clip in progress started again.
inline Match match (const std::vector<Clip>& before, const std::vector<Clip>& now, const std::vector<int>* channelNow = nullptr,
                    bool keepMovedClips = false, const std::vector<std::pair<std::uint64_t, std::int64_t>>* behindBefore = nullptr)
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
    const auto keyOf = [] (const Clip& c) {
        auto h = (std::uint64_t) (std::uint32_t) c.channel * 0x9E3779B97F4A7C15ull;
        h ^= (std::uint64_t) (std::uint32_t) c.track + 0x632BE59BD9B4E019ull + (h << 6) + (h >> 2);
        h ^= (std::uint64_t) c.start + 0x8CB92BA72F3D8DD7ull + (h << 6) + (h >> 2);
        h ^= (std::uint64_t) c.offset + 0x2545F4914F6CDD1Dull + (h << 6) + (h >> 2);
        return h;
    };
    const auto same = [] (const Clip& a, const Clip& b) {
        return a.kind == ClipKind::audio && b.kind == ClipKind::audio && a.channel == b.channel && a.track == b.track && a.start == b.start
               && a.offset == b.offset && a.offsetFraction == b.offsetFraction;
    };
    // The audio the voice reads stays what it was; only where the clip sits (track / start) may differ. Everything that
    // changes how the file is read (length, offsets, pitch, stretch, reverse) or its level/fades must match, so a move
    // that also changes one of those still ends the old voice and starts the changed sound at the new place.
    const auto sameAudio = [&channelOf] (const Clip& a, const Clip& b) {
        return a.kind == ClipKind::audio && b.kind == ClipKind::audio && b.channel == channelOf (a) && a.length == b.length
               && a.offset == b.offset && a.offsetFraction == b.offsetFraction && a.pitch == b.pitch && a.reversed == b.reversed
               && a.stretch == b.stretch && a.gain == b.gain && a.pan == b.pan && a.muted == b.muted && a.fadeIn == b.fadeIn
               && a.fadeOut == b.fadeOut && a.fadeInTension == b.fadeInTension && a.fadeOutTension == b.fadeOutTension
               && a.linearFades == b.linearFades && a.flFadeFlags == b.flFadeFlags && a.fadeCurve == b.fadeCurve
               && a.envelope == b.envelope && a.followKey == b.followKey && a.keyShift == b.keyShift;
    };
    std::unordered_multimap<std::uint64_t, std::int32_t> byKey;
    byKey.reserve (now.size());
    for (std::size_t n = 0; n < now.size(); ++n)
        if (now[n].kind == ClipKind::audio)
            byKey.emplace (keyOf (now[n]), (std::int32_t) n);
    std::vector<char> used (now.size(), 0);
    // two passes: the clips whose length stayed first, then the ones made shorter or longer
    for (const auto exact : { true, false })
        for (std::size_t o = 0; o < before.size(); ++o)
        {
            const auto& c = before[o];
            if (c.kind != ClipKind::audio || m.to[o] >= 0)
                continue;
            auto mapped = c; // (its channel as numbered in `now`)
            mapped.channel = channelOf (c);
            const auto range = byKey.equal_range (keyOf (mapped));
            std::int32_t best = -1;
            for (auto it = range.first; it != range.second; ++it)
            {
                const auto n = it->second;
                if (used[(std::size_t) n] || ! same (mapped, now[(std::size_t) n]) || (exact && now[(std::size_t) n].length != c.length))
                    continue;
                if (best < 0 || std::abs ((std::int64_t) n - (std::int64_t) o) < std::abs ((std::int64_t) best - (std::int64_t) o))
                    best = n;
            }
            if (best < 0)
                continue;
            used[(std::size_t) best] = 1;
            m.to[o] = best;
        }
    // Clips keep their uid through a move (Clip::uid). A uid that is unique among the audio clips on both sides names
    // the same clip; two clips that merely look alike on other tracks stay distinct. (Only when some clip was not found at
    // its place: most edits move none, and a big song's tables would be built for nothing.)
    auto someLost = false;
    for (std::size_t o = 0; o < before.size() && ! someLost; ++o)
        someLost = before[o].kind == ClipKind::audio && m.to[o] < 0;
    std::unordered_map<std::uint64_t, int> beforeUids, afterUids, afterAt;
    if (someLost)
    {
        for (const auto& c : before)
            if (c.kind == ClipKind::audio && c.uid != 0)
                ++beforeUids[c.uid];
        for (std::size_t n = 0; n < now.size(); ++n)
            if (now[n].kind == ClipKind::audio && now[n].uid != 0)
            {
                ++afterUids[now[n].uid];
                afterAt[now[n].uid] = (int) n;
            }
    }
    const auto uniqueUid = [&] (const Clip& c) {
        return c.kind == ClipKind::audio && c.uid != 0 && beforeUids[c.uid] == 1 && afterUids[c.uid] == 1;
    };
    if (keepMovedClips) // a drag: let the clip keep its voice while the pointer moves it
        for (std::size_t o = 0; o < before.size(); ++o)
        {
            const auto& c = before[o];
            if (m.to[o] >= 0 || ! uniqueUid (c))
                continue;
            const auto n = afterAt[c.uid];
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
        if (m.to[o] >= 0 || ! uniqueUid (c))
            continue;
        const auto n = afterAt[c.uid];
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
    if (someLost)
        for (std::size_t o = 0; o < before.size(); ++o)
            if (m.to[o] == gone && uniqueUid (before[o]))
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
