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
// clip (a pattern clip, a colour, a level) changes nothing. Offline renders never edit while playing: unchanged.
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
    std::vector<std::int32_t> to; // [previous index] the clip's index now, −1 = gone (or not an audio clip)
    bool moved = false;           // some audio clip's index or length changed, or one is gone
};

// One snapshot's step from the snapshot it was built from (`from`, its serial). The steps chain back (`before`) so a
// renderer that skipped snapshots (two edits published between its blocks, as an edit and the Playlist's sort after
// it) applies every step since the one it played. At most maxDepth steps are kept.
struct Step
{
    static constexpr int maxDepth = 16;
    std::uint64_t from = 0;
    Match match;
    std::shared_ptr<const Step> before;
    int depth = 1;
};

// channelNow (round 190zq, item 2): the number each channel of `before` has in `now` (−1 = gone), when channels were put in,
// removed or moved between the two (RackState::channelFrom, by identity); null = the same numbers. Before, a channel put in
// before others renumbered every later audio clip's channel, none matched, and every clip in progress started again.
inline Match match (const std::vector<Clip>& before, const std::vector<Clip>& now, const std::vector<int>* channelNow = nullptr)
{
    Match m;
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
    for (std::size_t o = 0; o < before.size() && ! m.moved; ++o)
        if (before[o].kind == ClipKind::audio)
            m.moved = m.to[o] != (std::int32_t) o || now[(std::size_t) m.to[o]].length != before[o].length;
    for (std::size_t n = 0; n < now.size() && ! m.moved; ++n) // (an audio clip added under the play head)
        m.moved = now[n].kind == ClipKind::audio && ! used[n];
    return m;
}
} // namespace lynx::clipfollow
