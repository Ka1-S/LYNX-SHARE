#include "core/History.h"

#include <algorithm>

namespace lynx
{
namespace
{
bool sameNote (const Note& a, const Note& b) noexcept
{
    return a.start == b.start && a.length == b.length && a.channel == b.channel && a.key == b.key && a.velocity == b.velocity
           && a.pan == b.pan && a.finePitch == b.finePitch && a.muted == b.muted && a.slide == b.slide && a.porta == b.porta && a.held == b.held
           && a.release == b.release && a.modX == b.modX && a.modY == b.modY && a.colour == b.colour && a.group == b.group && a.repeat == b.repeat
           && a.chance == b.chance && a.velocityRange == b.velocityRange && a.chanceGroup == b.chanceGroup && a.chanceOne == b.chanceOne
           && a.curves == b.curves && a.ratchets == b.ratchets && a.ratchetVelocity == b.ratchetVelocity && a.condition == b.condition
           && a.cycle == b.cycle && a.cycleMask == b.cycleMask;
}

bool sameNotes (const std::vector<Note>& a, const std::vector<Note>& b) noexcept
{
    return a.size() == b.size() && std::equal (a.begin(), a.end(), b.begin(), sameNote);
}

bool sameChannelLevels (const ChannelDef& a, const ChannelDef& b) noexcept
{
    return a.volume == b.volume && a.pan == b.pan;
}

bool sameChannel (const ChannelDef& a, const ChannelDef& b) noexcept
{
    return a.name == b.name && a.instrument == b.instrument && sameChannelLevels (a, b) && a.muted == b.muted && a.samplePath == b.samplePath
           && a.zones == b.zones && a.mixerTrack == b.mixerTrack && a.plugin == b.plugin && a.controllerState == b.controllerState
           && a.modelParams == b.modelParams && a.pluginState == b.pluginState && a.sampler == b.sampler && a.synth == b.synth
           && a.swingMix == b.swingMix && a.arp == b.arp && a.cutGroup == b.cutGroup && a.cutBy == b.cutBy && a.cutOthersOnly == b.cutOthersOnly && a.cutAtNoteEnd == b.cutAtNoteEnd && a.colour == b.colour && a.soloLock == b.soloLock;
}

bool sameSlot (const EffectSlot& a, const EffectSlot& b) noexcept
{
    return a.kind == b.kind && a.enabled == b.enabled && a.params == b.params && a.mix == b.mix && a.plugin == b.plugin
           && a.sidechain == b.sidechain && a.sidechain2 == b.sidechain2 && a.sendTracks == b.sendTracks && a.branches.size() == b.branches.size() && a.state == b.state
           && a.presetName == b.presetName && a.abOther == b.abOther && a.abShowingB == b.abShowingB && a.lockState == b.lockState;
}

bool sameEffects (const MixerTrack& a, const MixerTrack& b) noexcept
{
    return a.effectsOn == b.effectsOn && a.effects.size() == b.effects.size() && std::equal (a.effects.begin(), a.effects.end(), b.effects.begin(), sameSlot);
}

bool sameRouting (const MixerTrack& a, const MixerTrack& b) noexcept
{
    return a.sends == b.sends && a.toMaster == b.toMaster && a.masterLevel == b.masterLevel;
}

bool sameLatency (const MixerTrack& a, const MixerTrack& b) noexcept
{
    return a.latencyMs == b.latencyMs && a.latencyBypass == b.latencyBypass && a.compensateMasterLatency == b.compensateMasterLatency;
}

bool sameTrack (const MixerTrack& a, const MixerTrack& b) noexcept
{
    return a.name == b.name && a.volume == b.volume && a.pan == b.pan && a.muted == b.muted && a.solo == b.solo && a.soloSources == b.soloSources && a.lockState == b.lockState && sameEffects (a, b)
           && sameRouting (a, b) && a.stereo == b.stereo && a.colour == b.colour && a.invertPhase == b.invertPhase
           && a.swapChannels == b.swapChannels && a.eq == b.eq
           && a.inputChannel == b.inputChannel && a.inputStereo == b.inputStereo && a.monitor == b.monitor && a.recordSafe == b.recordSafe && a.recordTo == b.recordTo
           && a.recordSource == b.recordSource && a.recordDryToo == b.recordDryToo
           && a.outputChannel == b.outputChannel && a.outputMode == b.outputMode && sameLatency (a, b);
}

bool sameClip (const Clip& a, const Clip& b) noexcept
{
    return a.pattern == b.pattern && a.track == b.track && a.start == b.start && a.length == b.length && a.offset == b.offset
           && a.kind == b.kind && a.channel == b.channel && a.automation == b.automation && a.fadeIn == b.fadeIn && a.fadeOut == b.fadeOut
           && a.gain == b.gain && a.pan == b.pan && a.muted == b.muted && a.offsetFraction == b.offsetFraction
           && a.pitch == b.pitch && a.reversed == b.reversed && a.stretch == b.stretch;
}

bool sameClips (const std::vector<Clip>& a, const std::vector<Clip>& b) noexcept
{
    return a.size() == b.size() && std::equal (a.begin(), a.end(), b.begin(), sameClip);
}

bool samePoints (const Automation& a, const Automation& b) noexcept
{
    if (a.points.size() != b.points.size() || a.name != b.name || ! (a.target == b.target))
        return false;

    for (std::size_t i = 0; i < a.points.size(); ++i)
        if (a.points[i].tick != b.points[i].tick || a.points[i].value != b.points[i].value || a.points[i].tension != b.points[i].tension
            || a.points[i].mode != b.points[i].mode)
            return false;

    return true;
}

using undonames::Action;

ChangeLabel label (const char* text, std::string arg = {}, Action action = Action::edit, std::string actionArg = {})
{
    return { text, std::move (arg), action, std::move (actionArg) };
}

// round 190td (item 72): what an edit of a pattern's notes did, for FL's and Live's names. A step that changes only
// starts / keys is a move, only lengths a resize (also a start moved with its end kept: the left edge), only velocities
// a velocity edit, only the mute flag a mute; the other note properties alone are FL's "note properties edit".
Action noteAction (const std::vector<Note>& a, const std::vector<Note>& b)
{
    if (b.size() > a.size()) return Action::noteAdd;
    if (b.size() < a.size()) return Action::noteDelete;
    bool place = false, key = false, length = false, velocity = false, mute = false, other = false;
    const auto sorted = [] (std::vector<Note> v) {
        std::stable_sort (v.begin(), v.end(), [] (const Note& x, const Note& y) { return x.start != y.start ? x.start < y.start : x.key < y.key; });
        return v;
    };
    const auto compare = [&] (const std::vector<Note>& x, const std::vector<Note>& y) {
        place = key = length = velocity = mute = other = false;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            auto n = x[i];
            const auto& m = y[i];
            if (sameNote (n, m)) continue;
            const auto sameEnd = n.start + n.length == m.start + m.length;
            if (n.start != m.start && n.length != m.length && sameEnd) { length = true; n.start = m.start; n.length = m.length; }
            if (n.start != m.start) { place = true; n.start = m.start; }
            if (n.key != m.key) { key = true; n.key = m.key; }
            if (n.length != m.length) { length = true; n.length = m.length; }
            if (n.velocity != m.velocity) { velocity = true; n.velocity = m.velocity; }
            if (n.muted != m.muted) { mute = true; n.muted = m.muted; }
            if (! sameNote (n, m)) other = true;
        }
    };
    compare (a, b);
    if (place || key) // (an editor may keep its notes sorted: a move can reorder them)
    {
        const auto x = sorted (a), y = sorted (b);
        bool p0 = place, k0 = key, l0 = length, v0 = velocity, m0 = mute, o0 = other;
        compare (x, y);
        const auto before = (int) p0 + (int) k0 + (int) l0 + (int) v0 + (int) m0 + (int) o0;
        const auto after = (int) place + (int) key + (int) length + (int) velocity + (int) mute + (int) other;
        if (after == 0 || after > before) { place = p0; key = k0; length = l0; velocity = v0; mute = m0; other = o0; }
    }
    if (place || key) return Action::noteMove;
    if (length && ! velocity && ! mute && ! other) return Action::noteResize;
    if (velocity && ! length && ! mute && ! other) return Action::noteVelocity;
    if (mute && ! length && ! velocity && ! other) return Action::noteMute;
    if (other || velocity) return Action::noteProperties;
    return length ? Action::noteResize : Action::noteEdit;
}

// The same for the Playlist's clips.
Action clipAction (const std::vector<Clip>& a, const std::vector<Clip>& b)
{
    if (b.size() > a.size())
    {
        // a slice cuts one clip in two: one more clip, and an old one got shorter
        if (b.size() == a.size() + 1)
            for (std::size_t i = 0; i < a.size(); ++i)
                if (a[i].start == b[i].start && a[i].track == b[i].track && b[i].length < a[i].length && a[i].pattern == b[i].pattern)
                    return Action::clipSlice;
        return Action::clipAdd;
    }
    if (b.size() < a.size()) return Action::clipDelete;
    bool place = false, size = false, mute = false, fade = false, other = false;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        auto c = a[i];
        const auto& d = b[i];
        if (sameClip (c, d)) continue;
        if (c.start != d.start && c.length != d.length && c.start + c.length == d.start + d.length) // the left edge
        {
            size = true;
            c.start = d.start; c.length = d.length; c.offset = d.offset; c.offsetFraction = d.offsetFraction;
        }
        if (c.start != d.start || c.track != d.track) { place = true; c.start = d.start; c.track = d.track; }
        if (c.length != d.length) { size = true; c.length = d.length; c.offset = d.offset; c.offsetFraction = d.offsetFraction; }
        if (c.muted != d.muted) { mute = true; c.muted = d.muted; }
        if (c.fadeIn != d.fadeIn || c.fadeOut != d.fadeOut) { fade = true; c.fadeIn = d.fadeIn; c.fadeOut = d.fadeOut; }
        if (! sameClip (c, d)) other = true;
    }
    if (place) return Action::clipMove;
    if (size && ! mute && ! fade && ! other) return Action::clipResize;
    if (mute && ! size && ! fade && ! other) return Action::clipMute;
    if (fade && ! size && ! mute && ! other) return Action::clipFade;
    return size ? Action::clipResize : Action::clipEdit;
}

// A channel removed: FL names one by its name ("delete channel Grv Kick 27", capture 190td F5), several "delete channels"
ChangeLabel deletedChannel (const Song& before, const Song& after)
{
    if (before.channels.size() == after.channels.size() + 1)
        for (std::size_t i = 0; i < before.channels.size(); ++i)
            if (i == after.channels.size() || ! sameChannel (before.channels[i], after.channels[i]))
                return label (TR_NOOP ("Delete channel"), {}, Action::channelDeleteOne, before.channels[i].name);
    return label (TR_NOOP ("Delete channel"), {}, Action::channelDelete);
}

// The same for an automation clip's points.
Action pointAction (const Automation& a, const Automation& b)
{
    if (b.points.size() > a.points.size()) return Action::pointAdd;
    if (b.points.size() < a.points.size()) return Action::pointDelete;
    bool move = false, tension = false, mode = false;
    for (std::size_t i = 0; i < a.points.size(); ++i)
    {
        move = move || a.points[i].tick != b.points[i].tick || a.points[i].value != b.points[i].value;
        tension = tension || a.points[i].tension != b.points[i].tension;
        mode = mode || a.points[i].mode != b.points[i].mode;
    }
    if (move) return Action::pointMove;
    if (mode) return Action::pointCurve;
    if (tension) return Action::pointTension;
    return Action::automationEdit;
}
} // namespace

ChangeLabel describeChange (const Song& before, const Song& after)
{
    // patterns and notes
    if (after.patterns.size() == before.patterns.size() + 1 && after.blocks.size() > before.blocks.size()) // (issue #127: the Slice tool on a block)
        return label (TR_NOOP ("Slice pattern"), {}, Action::patternSlice);
    if (before.patterns.size() != after.patterns.size())
    {
        if (after.patterns.size() < before.patterns.size())
            return label (TR_NOOP ("Delete pattern"), {}, Action::patternDelete);
        // a clone: the new pattern has another one's notes
        const auto& added = after.patterns.back();
        const auto clone = after.patterns.size() == before.patterns.size() + 1 && ! added.notes.empty()
                           && std::any_of (before.patterns.begin(), before.patterns.end(), [&added] (const Pattern& p) { return sameNotes (p.notes, added.notes); });
        return label (TR_NOOP ("Add pattern"), {}, clone ? Action::patternClone : Action::patternAdd);
    }

    // round 190rw (Q1): channels added, deleted or moved are named before the notes they renumber (a clone, a delete or a
    // move of a channel with notes read "Edit notes: Pattern 1")
    if (before.channels.size() != after.channels.size())
        return after.channels.size() > before.channels.size() ? label (TR_NOOP ("Add channel"), {}, Action::channelAdd)
                                                              : deletedChannel (before, after);
    {
        bool reordered = false, allIds = true;
        for (std::size_t c = 0; c < after.channels.size(); ++c)
        {
            allIds = allIds && before.channels[c].uid != 0 && after.channels[c].uid != 0;
            reordered = reordered || before.channels[c].uid != after.channels[c].uid;
        }
        if (allIds && reordered
            && std::is_permutation (before.channels.begin(), before.channels.end(), after.channels.begin(), after.channels.end(),
                                    [] (const ChannelDef& a, const ChannelDef& b) { return a.uid == b.uid; }))
            return label (TR_NOOP ("Move channels"), {}, Action::channelMove);
    }

    for (std::size_t p = 0; p < after.patterns.size(); ++p)
    {
        const auto& a = before.patterns[p];
        const auto& b = after.patterns[p];

        if (! sameNotes (a.notes, b.notes))
        {
            const auto action = noteAction (a.notes, b.notes);
            if (b.notes.size() > a.notes.size())
                return label (TR_NOOP ("Add notes: {0}"), b.name, action);
            if (b.notes.size() < a.notes.size())
                return label (TR_NOOP ("Delete notes: {0}"), b.name, action);
            return label (TR_NOOP ("Edit notes: {0}"), b.name, action);
        }

        if (a.name != b.name || a.colour != b.colour)
            return label (TR_NOOP ("Rename pattern: {0}"), b.name, Action::patternName);
        if (a.lengthTicks != b.lengthTicks || a.draftLength != b.draftLength) // (round 190uf: a draft length made the pattern's own)
            return label (TR_NOOP ("Pattern length: {0}"), b.name, Action::patternLength);
        if (a.loopOn != b.loopOn || a.loopMode != b.loopMode || a.channelLoops != b.channelLoops)
            return label (TR_NOOP ("Channel looping: {0}"), b.name, Action::patternLoop);
        if (a.markers != b.markers)
            return label (TR_NOOP ("Pattern markers: {0}"), b.name, Action::patternMarkers);

        const auto sameEvents = a.events.size() == b.events.size()
                                && std::equal (a.events.begin(), a.events.end(), b.events.begin(), [] (const PatternEvents& x, const PatternEvents& y) {
                                       return x.target == y.target && x.events.size() == y.events.size()
                                              && std::equal (x.events.begin(), x.events.end(), y.events.begin(),
                                                             [] (const PatternEvent& e, const PatternEvent& f) { return e.tick == f.tick && e.value == f.value; });
                                   });
        if (! sameEvents)
            return label (TR_NOOP ("Edit events: {0}"), b.name, Action::eventEdit);
    }

    // channels
    if (before.channels.size() != after.channels.size())
        return after.channels.size() > before.channels.size() ? label (TR_NOOP ("Add channel"), {}, Action::channelAdd)
                                                              : deletedChannel (before, after);
    // round 190rx: inserts put in or taken out before the last one renumber the inserts the channels play into; the step
    // is named for the inserts (Mixer › Insert multiple... was "Channel: Hat")
    if (before.mixer.size() != after.mixer.size())
        return after.mixer.size() > before.mixer.size() ? label (TR_NOOP ("Add insert"), {}, Action::insertAdd)
                                                        : label (TR_NOOP ("Remove insert"), {}, Action::insertRemove);

    for (std::size_t c = 0; c < after.channels.size(); ++c)
    {
        const auto& a = before.channels[c];
        const auto& b = after.channels[c];

        if (sameChannel (a, b))
            continue;

        if (a.name != b.name && std::any_of (before.channels.begin(), before.channels.end(), [&b] (const ChannelDef& o) { return o.name == b.name; }))
            return label (TR_NOOP ("Move channels"), {}, Action::channelMove);

        auto onlyMute = a;
        onlyMute.muted = b.muted;
        if (sameChannel (onlyMute, b))
            return label (TR_NOOP ("Mute: {0}"), b.name, Action::channelMute);

        auto onlyLevels = a;
        onlyLevels.volume = b.volume;
        onlyLevels.pan = b.pan;
        if (sameChannel (onlyLevels, b))
            return label (TR_NOOP ("Channel level: {0}"), b.name, a.volume == b.volume ? Action::channelPan : Action::channelVolume);

        auto onlyName = a; // (FL: "name/color/icon channel(s)")
        onlyName.name = b.name;
        onlyName.colour = b.colour;
        if (sameChannel (onlyName, b))
            return label (TR_NOOP ("Channel: {0}"), b.name, Action::channelName);
        auto onlySample = a; // (FL: "load channel sample")
        onlySample.samplePath = b.samplePath;
        onlySample.zones = b.zones;
        onlySample.name = b.name;
        onlySample.sampler = b.sampler;
        if (sameChannel (onlySample, b) && a.samplePath != b.samplePath)
            return label (TR_NOOP ("Channel: {0}"), b.name, Action::channelSample);
        if (a.instrument != b.instrument || a.plugin != b.plugin)
            return label (TR_NOOP ("Channel: {0}"), b.name, Action::channelReplace);
        auto onlyRoute = a; // (FL: "knob tweak (Target mixer track)", capture 190td F5)
        onlyRoute.mixerTrack = b.mixerTrack;
        if (sameChannel (onlyRoute, b))
            return label (TR_NOOP ("Channel: {0}"), b.name, Action::channelRoute);

        return label (TR_NOOP ("Channel: {0}"), b.name, Action::channelEdit);
    }

    // mixer
    if (before.mixer.size() != after.mixer.size())
        return after.mixer.size() > before.mixer.size() ? label (TR_NOOP ("Add insert"), {}, Action::insertAdd)
                                                        : label (TR_NOOP ("Remove insert"), {}, Action::insertRemove);

    for (std::size_t t = 0; t < after.mixer.size(); ++t)
    {
        const auto& a = before.mixer[t];
        const auto& b = after.mixer[t];

        if (sameTrack (a, b))
            continue;

        if (a.name != b.name && std::any_of (before.mixer.begin(), before.mixer.end(), [&b] (const MixerTrack& o) { return o.name == b.name; }))
            return label (TR_NOOP ("Move inserts"), {}, Action::insertMove);
        if (a.effectsOn != b.effectsOn) // round 190to (item 96): the insert's effects switch
            return label (TR_NOOP ("Effects: {0}"), b.name, Action::effectsSwitch);
        if (! sameEffects (a, b))
        {
            auto action = Action::effectTweak;
            if (b.effects.size() > a.effects.size()) action = Action::effectAdd;
            else if (b.effects.size() < a.effects.size()) action = Action::effectRemove;
            else
            {
                std::size_t changed = 0;
                bool plugins = false;
                for (std::size_t e = 0; e < a.effects.size(); ++e)
                    if (! sameSlot (a.effects[e], b.effects[e]))
                    {
                        ++changed;
                        plugins = plugins || a.effects[e].kind != b.effects[e].kind || a.effects[e].plugin != b.effects[e].plugin;
                    }
                const auto moved = changed >= 2 && plugins
                                   && std::is_permutation (a.effects.begin(), a.effects.end(), b.effects.begin(), b.effects.end(), sameSlot);
                if (moved) action = Action::effectMove;
                else if (plugins) action = Action::effectReplace;
            }
            return label (TR_NOOP ("Effects: {0}"), b.name, action, b.name);
        }
        if (! sameRouting (a, b))
            return label (TR_NOOP ("Routing: {0}"), b.name, Action::insertRouting);
        if (a.volume != b.volume || a.pan != b.pan)
            return label (TR_NOOP ("Mixer level: {0}"), b.name, a.volume != b.volume ? Action::insertVolume : Action::insertPan, b.name);
        if (! sameLatency (a, b))
            return label (TR_NOOP ("Track latency: {0}"), b.name, Action::insertLatency);
        if (a.name != b.name || a.colour != b.colour)
            return label (TR_NOOP ("Mixer: {0}"), b.name, Action::insertName);
        if (a.muted != b.muted || a.solo != b.solo)
            return label (TR_NOOP ("Mixer: {0}"), b.name, Action::insertMute, b.name);
        return label (TR_NOOP ("Mixer: {0}"), b.name, Action::insertEdit, b.name);
    }

    // FL's legacy Pattern Blocks (round 170f)
    if (before.patternBlocksOn != after.patternBlocksOn)
        return label (TR_NOOP ("Pattern blocks"), {}, Action::blocksEdit);
    if (before.blocks != after.blocks)
    {
        if (after.blocks.empty() && after.playlist.size() > before.playlist.size())
            return label (TR_NOOP ("Turn pattern blocks into clips"), {}, Action::blocksEdit);
        if (after.blocks.size() == before.blocks.size()
            && std::equal (before.blocks.begin(), before.blocks.end(), after.blocks.begin(),
                           [] (const PatternBlock& a, const PatternBlock& b) { return a.pattern == b.pattern && a.start == b.start; }))
            return label (TR_NOOP ("Mute pattern blocks"), {}, Action::blocksEdit);
        if (after.blocks.size() > before.blocks.size())
            return label (TR_NOOP ("Paint pattern blocks"), {}, Action::blocksEdit);
        if (after.blocks.size() < before.blocks.size())
            return label (TR_NOOP ("Erase pattern blocks"), {}, Action::blocksEdit);
        return label (TR_NOOP ("Edit pattern blocks"), {}, Action::blocksEdit);
    }

    // playlist
    if (! sameClips (before.playlist, after.playlist))
    {
        // round 190td: tracks moved take their clips along (FL: "move playlist track(s)")
        if (before.playlistTracks.size() == after.playlistTracks.size() && before.playlist.size() == after.playlist.size())
        {
            const auto sameTrack = [] (const PlaylistTrack& x, const PlaylistTrack& y) { return x.name == y.name && x.colour == y.colour; };
            std::size_t moved = 0;
            for (std::size_t i = 0; i < after.playlistTracks.size(); ++i)
                moved += sameTrack (before.playlistTracks[i], after.playlistTracks[i]) ? 0 : 1;
            if (moved >= 2
                && std::is_permutation (before.playlistTracks.begin(), before.playlistTracks.end(), after.playlistTracks.begin(), after.playlistTracks.end(), sameTrack))
                return label (TR_NOOP ("Edit clips"), {}, Action::trackMove); // (LYNX's name as before)
        }
        // "Comp these takes" adds clips and a track in one step: it's named for what it does (round 177c)
        const auto comps = [] (const Song& song) {
            return std::count_if (song.playlistTracks.begin(), song.playlistTracks.end(), [] (const PlaylistTrack& t) { return t.compTrack; });
        };
        if (comps (after) > comps (before))
            return label (TR_NOOP ("Comp takes"), {}, Action::compEdit);
        if (comps (after) < comps (before) && after.playlistTracks.size() < before.playlistTracks.size())
            return label (TR_NOOP ("Flatten comp"), {}, Action::compEdit);
        // a swipe changes only the comp tracks' clips
        if (comps (after) > 0 && comps (after) == comps (before) && after.playlistTracks.size() == before.playlistTracks.size())
        {
            const auto onComp = [] (const Song& song, bool comp) {
                std::vector<Clip> out;
                for (const auto& c : song.playlist)
                    if (c.track >= 0 && c.track < (int) song.playlistTracks.size() && song.playlistTracks[(std::size_t) c.track].compTrack == comp)
                        out.push_back (c);
                return out;
            };
            if (sameClips (onComp (before, false), onComp (after, false)) && ! sameClips (onComp (before, true), onComp (after, true)))
                return label (TR_NOOP ("Swipe to comp"), {}, Action::compEdit);
        }
        const auto action = clipAction (before.playlist, after.playlist);
        if (after.playlist.size() > before.playlist.size())
            return label (TR_NOOP ("Add clips"), {}, action);
        if (after.playlist.size() < before.playlist.size())
            return label (TR_NOOP ("Delete clips"), {}, action);
        return label (TR_NOOP ("Edit clips"), {}, action);
    }

    if (before.automations.size() != after.automations.size()
        || ! std::equal (before.automations.begin(), before.automations.end(), after.automations.begin(), samePoints))
    {
        auto action = Action::automationEdit;
        if (before.automations.size() == after.automations.size())
            for (std::size_t i = 0; i < after.automations.size(); ++i)
                if (! samePoints (before.automations[i], after.automations[i]))
                {
                    action = pointAction (before.automations[i], after.automations[i]);
                    break;
                }
        return label (TR_NOOP ("Automation"), {}, action);
    }

    if (before.bpm != after.bpm)
        return label (TR_NOOP ("Tempo"), {}, Action::tempo);
    if (before.swing != after.swing || before.swingEighths != after.swingEighths) // (issue #479)
        return label (TR_NOOP ("Swing"), {}, Action::swing);
    if (before.beatsPerBar != after.beatsPerBar || before.beatUnit != after.beatUnit)
        return label (TR_NOOP ("Time signature"), {}, Action::timeSignature);
    if (before.info != after.info)
        return label (TR_NOOP ("Project info"), {}, Action::projectInfo);
    if (before.masterPitch != after.masterPitch)
        return label (TR_NOOP ("Master pitch"), {}, Action::masterPitch);
    if (before.loopStart != after.loopStart || before.loopEnd != after.loopEnd)
        return label (TR_NOOP ("Time selection"), {}, Action::timeSelection);
    if (before.markers() != after.markers())
    {
        const auto& m0 = before.markers();
        const auto& m1 = after.markers();
        auto action = Action::markerEdit;
        if (m1.size() > m0.size()) action = Action::markerAdd;
        else if (m1.size() < m0.size()) action = Action::markerDelete;
        else
            for (std::size_t i = 0; i < m0.size(); ++i)
                if (m0[i].tick != m1[i].tick)
                    action = Action::markerMove;
        return label (TR_NOOP ("Markers"), {}, action);
    }
    if (before.arrangements.size() != after.arrangements.size() || before.currentArrangement != after.currentArrangement)
        return label (TR_NOOP ("Arrangements"), {},
                      after.arrangements.size() > before.arrangements.size()   ? Action::arrangementAdd
                      : after.arrangements.size() < before.arrangements.size() ? Action::arrangementDelete
                                                                               : Action::arrangementEdit);
    if (before.playlistTracks.size() != after.playlistTracks.size())
        return label (TR_NOOP ("Playlist tracks"), {},
                      after.playlistTracks.size() > before.playlistTracks.size() ? Action::trackInsert : Action::trackDelete);

    for (std::size_t i = 0; i < after.playlistTracks.size(); ++i)
        if (before.playlistTracks[i].name != after.playlistTracks[i].name || before.playlistTracks[i].muted != after.playlistTracks[i].muted
            || before.playlistTracks[i].colour != after.playlistTracks[i].colour || before.playlistTracks[i].grouped != after.playlistTracks[i].grouped
            || before.playlistTracks[i].collapsed != after.playlistTracks[i].collapsed || before.playlistTracks[i].nest != after.playlistTracks[i].nest
            || before.playlistTracks[i].compTrack != after.playlistTracks[i].compTrack
            || before.playlistTracks[i].takeLane != after.playlistTracks[i].takeLane
            || before.playlistTracks[i].lockedToContent != after.playlistTracks[i].lockedToContent
            || before.playlistTracks[i].soloLock != after.playlistTracks[i].soloLock)
        {
            const auto& x = before.playlistTracks[i];
            const auto& y = after.playlistTracks[i];
            auto action = Action::trackEdit;
            if (x.name != y.name || x.colour != y.colour) action = Action::trackName;
            else if (x.muted != y.muted || x.soloLock != y.soloLock) action = Action::trackMuteSolo;
            return label (TR_NOOP ("Playlist tracks"), {}, action);
        }

    for (std::size_t i = 0; i < after.playlistTracks.size(); ++i)
        if (before.playlistTracks[i].height != after.playlistTracks[i].height || before.playlistTracks[i].lockedHeight != after.playlistTracks[i].lockedHeight)
            return label (TR_NOOP ("Track height"), {}, Action::trackHeight);

    if (before.mode != after.mode)
        return label (TR_NOOP ("Pattern / song mode"), {}, Action::songMode);
    if (before.currentPattern != after.currentPattern)
        return label (TR_NOOP ("Select pattern"), {}, Action::patternSelect);

    return label (TR_NOOP ("Edit"), {}, Action::edit);
}

std::string describeChangeText (const Song& before, const Song& after)
{
    const auto l = describeChange (before, after);
    std::string text = l.text;

    if (const auto at = text.find ("{0}"); at != std::string::npos)
        text.replace (at, 3, l.arg);

    return text;
}
} // namespace lynx
