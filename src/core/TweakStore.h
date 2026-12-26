#pragma once

// Tools > Last tweaked's two parameters (round 193d, PR #549), kept with the identity of what they belong to instead of its
// number alone: a channel, mixer track, effect slot, VCA or modulator that was moved is found at its new place, one that was
// deleted (or whose plugin was replaced by another) gives nothing, and undo, which brings the same instance back, brings
// its parameter back. FL Studio rewrites its two entries when tracks move and empties them on a new project (REA_rodada193d).

#include "core/Song.h"

#include <array>
#include <optional>
#include <string>

namespace lynx::tweaks
{
// What a target's index and slot point at
struct Place
{
    AutomationTarget target;
    std::uint64_t owner = 0;  // the channel's, mixer track's, VCA's or modulator's InstanceTag; 0 = a control of the project
    std::uint64_t second = 0; // the effect slot's, or the destination track's of a send
    int kind = -1;            // a plugin parameter: the instrument / effect it is a parameter of
    std::string plugin;       // ... and the hosted plugin's id
};

namespace detail
{
enum class Owner { project, channel, track, slot, send, vca, modulator };

inline Owner ownerOf (AutomationTargetKind kind) noexcept
{
    using K = AutomationTargetKind;
    switch (kind)
    {
        case K::channelVolume: case K::channelPan: case K::channelParam: case K::channelAdjust: return Owner::channel;
        case K::mixerVolume: case K::mixerPan: case K::mixerStereo: case K::mixerEq: return Owner::track;
        case K::effectParam: case K::effectMix: case K::effectEnabled: return Owner::slot;
        case K::mixerSend: return Owner::send;
        case K::vcaLevel: return Owner::vca;
        case K::modulatorMacro: return Owner::modulator;
        case K::none: case K::tempo: case K::crossfader: case K::masterPitch: case K::swing: break;
    }
    return Owner::project;
}

template <typename List>
bool has (const List& list, int index) noexcept { return index >= 0 && index < (int) list.size(); }

// The place of the item with this tag; `was` first (nothing moved, the usual case)
template <typename List>
int find (const List& list, int was, std::uint64_t id) noexcept
{
    if (has (list, was) && list[(std::size_t) was].instance.id == id)
        return was;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].instance.id == id)
            return (int) i;
    return -1;
}
} // namespace detail

// `target` with the identity of its place; nothing when it points outside the song
inline std::optional<Place> remember (const Song& song, const AutomationTarget& target)
{
    using detail::Owner, detail::has;
    Place p { target, 0, 0, -1, {} };
    const auto i = (std::size_t) std::max (0, target.index), s = (std::size_t) std::max (0, target.slot);
    switch (detail::ownerOf (target.kind))
    {
        case Owner::project:
            return target.kind == AutomationTargetKind::none ? std::nullopt : std::optional<Place> (p);
        case Owner::channel:
            if (! has (song.channels, target.index))
                return std::nullopt;
            p.owner = song.channels[i].instance.id;
            if (target.kind == AutomationTargetKind::channelParam)
                p.kind = (int) song.channels[i].instrument, p.plugin = song.channels[i].plugin.id;
            return p;
        case Owner::track:
            if (! has (song.mixer, target.index))
                return std::nullopt;
            p.owner = song.mixer[i].instance.id;
            return p;
        case Owner::slot:
            if (! has (song.mixer, target.index) || ! has (song.mixer[i].effects, target.slot))
                return std::nullopt;
            p.owner = song.mixer[i].instance.id;
            p.second = song.mixer[i].effects[s].instance.id;
            if (target.kind == AutomationTargetKind::effectParam)
                p.kind = (int) song.mixer[i].effects[s].kind, p.plugin = song.mixer[i].effects[s].plugin.id;
            return p;
        case Owner::send:
            if (! has (song.mixer, target.index) || ! has (song.mixer, target.slot))
                return std::nullopt;
            p.owner = song.mixer[i].instance.id;
            p.second = song.mixer[s].instance.id;
            return p;
        case Owner::vca:
            if (! has (song.vcas, target.index))
                return std::nullopt;
            p.owner = song.vcas[i].instance.id;
            return p;
        case Owner::modulator:
            if (! has (song.modulators, target.index))
                return std::nullopt;
            p.owner = song.modulators[i].instance.id;
            return p;
    }
    return std::nullopt;
}

// Where that parameter is now; nothing when what it belonged to is gone
inline std::optional<AutomationTarget> resolve (const Song& song, const Place& p)
{
    using detail::Owner, detail::find;
    auto t = p.target;
    const auto found = [&t] (int index) { t.index = index; return index >= 0 ? std::optional<AutomationTarget> (t) : std::nullopt; };
    switch (detail::ownerOf (t.kind))
    {
        case Owner::project:
            return t.kind == AutomationTargetKind::none ? std::nullopt : std::optional<AutomationTarget> (t);
        case Owner::channel:
        {
            const auto c = find (song.channels, t.index, p.owner);
            if (c >= 0 && p.kind >= 0 && ((int) song.channels[(std::size_t) c].instrument != p.kind || song.channels[(std::size_t) c].plugin.id != p.plugin))
                return std::nullopt; // (another instrument in the channel: the number is another parameter's)
            return found (c);
        }
        case Owner::track:
            return found (find (song.mixer, t.index, p.owner));
        case Owner::slot:
        {
            const auto place = [&] (int track) -> std::optional<AutomationTarget> {
                const auto& effects = song.mixer[(std::size_t) track].effects;
                const auto s = find (effects, t.slot, p.second);
                if (s < 0)
                    return std::nullopt;
                if (p.kind >= 0 && ((int) effects[(std::size_t) s].kind != p.kind || effects[(std::size_t) s].plugin.id != p.plugin))
                    return AutomationTarget {}; // (the slot is there with another effect)
                t.index = track, t.slot = s;
                return t;
            };
            const auto home = find (song.mixer, t.index, p.owner); // (usually still on its track)
            std::optional<AutomationTarget> at = home >= 0 ? place (home) : std::nullopt;
            for (int track = 0; ! at && track < (int) song.mixer.size(); ++track) // (moved to another track)
                at = track == home ? std::nullopt : place (track);
            return at && at->kind != AutomationTargetKind::none ? at : std::nullopt;
        }
        case Owner::send:
            t.slot = find (song.mixer, t.slot, p.second);
            return t.slot >= 0 ? found (find (song.mixer, t.index, p.owner)) : std::nullopt;
        case Owner::vca:
            return found (find (song.vcas, t.index, p.owner));
        case Owner::modulator:
            return found (find (song.modulators, t.index, p.owner));
    }
    return std::nullopt;
}

// The last two, the newest first
class Store
{
public:
    void note (const Song& song, const AutomationTarget& target)
    {
        auto place = remember (song, target);
        if (! place)
            return;
        if (const auto last = get (song, 0); last && *last == target)
            places[0] = std::move (place); // (the same control again)
        else
            places[1] = std::exchange (places[0], std::move (place));
    }
    std::optional<AutomationTarget> get (const Song& song, int which) const
    {
        return which >= 0 && which < (int) places.size() && places[(std::size_t) which] ? resolve (song, *places[(std::size_t) which]) : std::nullopt;
    }
    void clear() { places = {}; }

private:
    std::array<std::optional<Place>, 2> places;
};
} // namespace lynx::tweaks
