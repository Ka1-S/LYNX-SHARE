#pragma once
// Round 190rn: about how many bytes of heap a copy of a Song holds: what one undo step costs. The undo history keeps
// whole copies (AudioEngine::saveUndoStep), so the history is capped by these bytes as well as by its number of steps.
// Round 190sp: the history's copies share the containers an edit left alone (core/CowVector.h); `shared` (the buffers
// of the step before, collectShared) makes those count nothing, so a step costs what it holds on its own. Round 190sz: the
// channel list, the mixer, its tracks' effect slots, the other arrangements' clips and the plugin states too.
// An estimate (the containers that make up nearly all of a big project: notes and their curves, patterns, channels,
// mixer slots, Patcher graphs, clips, automation; a few small ones and the allocator's own overhead are left out).
// Against the bytes a copy really allocates (round 190rn): Patience (Live 12 demo) 7.17 of 7.40 MB, Ookay - Thief 0.72
// of 0.80 MB, Exoplanet 2.49 of 2.54 MB.
#include <cstddef>
#include <unordered_set>
#include <string>
#include <vector>

#include "core/NoteCurves.h"
#include "core/Song.h"

namespace lynx::songbytes
{
inline std::size_t str (const std::string& s) noexcept { return s.size() > 15 ? s.size() + 1 : 0; } // (a copy: past the small-string buffer)
template <typename T>
std::size_t flat (const std::vector<T>& v) noexcept { return v.size() * sizeof (T); } // (a copy holds no spare capacity)
template <typename T>
std::size_t flat (const CowVector<T>& v) noexcept { return v.size() * sizeof (T); }

using Shared = std::unordered_set<const void*>; // (buffers another step holds already: they cost nothing here)
std::size_t effect (const EffectSlot& e, const Shared* shared = nullptr) noexcept;
std::size_t channel (const ChannelDef& c, const Shared* shared = nullptr) noexcept;
template <typename T>
bool isShared (const CowVector<T>& v, const Shared* shared) noexcept { return shared != nullptr && v.identity() != nullptr && shared->contains (v.identity()); }
inline bool isShared (const CowString& v, const Shared* shared) noexcept { return shared != nullptr && v.identity() != nullptr && shared->contains (v.identity()); }
inline std::size_t str (const CowString& s, const Shared* shared) noexcept { return isShared (s, shared) ? 0 : str (s.str()); }
template <typename T>
std::size_t flat (const CowVector<T>& v, const Shared* shared) noexcept { return isShared (v, shared) ? 0 : flat (v); }

inline std::size_t plugin (const PluginRef& p, const Shared* shared = nullptr) noexcept
{
    return str (p.id) + str (p.name) + str (p.state, shared) + str (p.foreign.clapId) + str (p.foreign.name) + str (p.foreign.path)
           + flat (p.foreign.state);
}

inline std::size_t patcher (const PatcherDoc& d, const Shared* shared = nullptr) noexcept
{
    std::size_t n = flat (d.wires) + flat (d.published) + flat (d.outputTracks) + flat (d.fromMidiPorts) + flat (d.toMidiPorts);
    if (! isShared (d.nodes, shared))
    {
        n += flat (d.nodes);
        for (const auto& node : d.nodes)
        {
            n += effect (node.effect, shared) + channel (node.channel, shared) + flat (node.busHeads) + flat (node.paramIns) + flat (node.paramOuts);
            for (const auto& head : node.busHeads)
                if (head.head)
                    n += effect (*head.head, shared);
        }
    }
    for (const auto& p : d.published)
        n += flat (p.curve) + str (p.name);
    return n;
}

inline std::size_t effect (const EffectSlot& e, const Shared* shared) noexcept
{
    std::size_t n = plugin (e.plugin, shared) + plugin (e.substituteFor, shared) + flat (e.state, shared) + flat (e.abOther) + str (e.samplePath) + str (e.presetName)
                    + flat (e.branches) + flat (e.links);
    for (const auto& b : e.branches)
    {
        n += flat (b.chain);
        for (const auto& inner : b.chain)
            n += effect (inner, shared);
    }
    for (const auto& l : e.links)
        n += flat (l.curve);
    if (! e.patcher.nodes.empty())
        n += patcher (e.patcher, shared);
    return n;
}

inline std::size_t channel (const ChannelDef& c, const Shared* shared) noexcept
{
    std::size_t n = str (c.name) + str (c.samplePath) + flat (c.zones) + plugin (c.plugin, shared) + flat (c.controllerState) + flat (c.modelParams)
                    + flat (c.pluginState, shared) + flat (c.polyEdit) + flat (c.standIns) + flat (c.layer.children) + c.keyLabels.size() * 64;
    for (const auto& z : c.zones)
        n += str (z.path);
    if (! c.patcher.nodes.empty())
        n += patcher (c.patcher, shared);
    return n;
}

inline std::size_t notes (const CowVector<Note>& list, const Shared* shared) noexcept
{
    if (isShared (list, shared))
        return 0;
    std::size_t n = flat (list);
    for (const auto& note : list)
        if (const auto* curves = note.curves.get())
        {
            n += sizeof (NoteCurves);
            for (const auto& lane : curves->lanes)
                n += flat (lane);
        }
    return n;
}

inline std::size_t pattern (const Pattern& p, const Shared* shared = nullptr) noexcept
{
    std::size_t n = str (p.name) + notes (p.notes, shared) + notes (p.autoNotes, shared) + flat (p.events) + flat (p.channelLoops) + flat (p.markers);
    for (const auto& lane : p.events)
        n += flat (lane.events);
    return n;
}

inline std::size_t song (const Song& s, const Shared* shared = nullptr) noexcept
{
    std::size_t n = sizeof (Song) + flat (s.patterns) + (isShared (s.playlist, shared) ? 0 : flat (s.playlist)) + flat (s.blocks)
                    + flat (s.arrangements) + flat (s.playlistTracks);
    if (! isShared (s.channels, shared)) // (round 190sz: a shared list holds nothing of its own, nor do its channels)
    {
        n += flat (s.channels);
        for (const auto& c : s.channels)
            n += channel (c, shared);
    }
    for (const auto& p : s.patterns)
        n += pattern (p, shared);
    for (const auto& a : s.arrangements)
        n += str (a.name) + flat (a.clips, shared) + flat (a.markers) + flat (a.blocks) + flat (a.sections) + flat (a.chords);
    if (! isShared (s.mixer, shared))
    {
        n += flat (s.mixer);
        for (const auto& t : s.mixer)
        {
            n += str (t.name) + flat (t.sends) + flat (t.lostSends) + flat (t.standIns);
            if (! isShared (t.effects, shared))
            {
                n += flat (t.effects);
                for (const auto& e : t.effects)
                    n += effect (e, shared);
            }
        }
    }
    if (! isShared (s.automations, shared)) // (round 190sz: the list and each clip's points are shared too)
    {
        n += flat (s.automations);
        for (const auto& a : s.automations)
        {
            n += str (a.name) + flat (a.points, shared) + flat (a.curve) + flat (a.links);
            for (const auto& l : a.links)
                n += flat (l.scale) + str (l.formula);
        }
    }
    if (s.clipGrid)
        n += flat (s.clipGrid->clips);
    for (const auto& t : s.playlistTracks)
        for (const auto& v : t.versions)
            n += flat (v.clips);
    return n;
}

// Round 190sp: the CowVector buffers `s` holds (its patterns' notes, its Patcher graphs' nodes, its playlist), for song()'s
// `shared` when the step after it is counted
inline void collectIdentity (const void* identity, Shared& out)
{
    if (identity != nullptr)
        out.insert (identity);
}

inline void collectShared (const PluginRef& p, Shared& out) { collectIdentity (p.state.identity(), out); }
inline void collectShared (const EffectSlot& e, Shared& out);
inline void collectShared (const PatcherDoc& d, Shared& out);

inline void collectChannel (const ChannelDef& c, Shared& out) // (round 190sz)
{
    collectIdentity (c.pluginState.identity(), out);
    collectShared (c.plugin, out);
    collectShared (c.patcher, out);
}

inline void collectShared (const PatcherDoc& d, Shared& out)
{
    if (d.nodes.identity() == nullptr || ! out.insert (d.nodes.identity()).second)
        return;
    for (const auto& node : d.nodes)
    {
        collectShared (node.effect, out); // (round 190sz: its states too; its own Patcher inside)
        collectChannel (node.channel, out);
        for (const auto& head : node.busHeads)
            if (head.head)
                collectShared (*head.head, out);
    }
}

inline void collectShared (const EffectSlot& e, Shared& out)
{
    collectIdentity (e.state.identity(), out); // (round 190sz)
    collectShared (e.plugin, out);
    collectShared (e.substituteFor, out);
    collectShared (e.patcher, out);
    for (const auto& b : e.branches)
        for (const auto& inner : b.chain)
            collectShared (inner, out);
}

inline void collectShared (const Song& s, Shared& out)
{
    for (const auto& p : s.patterns)
        for (const auto* list : { &p.notes, &p.autoNotes })
            if (list->identity() != nullptr)
                out.insert (list->identity());
    if (s.playlist.identity() != nullptr)
        out.insert (s.playlist.identity());
    // round 190sz: the channel list, the mixer, the effect slot lists, the other arrangements' clips and the plugin
    // states (the inner ones too when a list is shared: the next step's own list may still share them)
    collectIdentity (s.channels.identity(), out);
    for (const auto& c : s.channels)
        collectChannel (c, out);
    collectIdentity (s.mixer.identity(), out);
    for (const auto& t : s.mixer)
    {
        collectIdentity (t.effects.identity(), out);
        for (const auto& e : t.effects)
            collectShared (e, out);
    }
    for (const auto& a : s.arrangements)
        collectIdentity (a.clips.identity(), out);
    collectIdentity (s.automations.identity(), out);
    for (const auto& a : s.automations)
        collectIdentity (a.points.identity(), out);
}

// what `s` holds that `before` (the step before it, or none) does not
inline std::size_t songAfter (const Song& s, const Song* before)
{
    if (before == nullptr)
        return song (s);
    Shared shared;
    collectShared (*before, shared);
    return song (s, &shared);
}
} // namespace lynx::songbytes
