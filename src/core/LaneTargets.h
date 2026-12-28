#pragma once

// Round 192c (Discussion 534): the controls the Piano roll's lane chooser lists under the note properties, in FL's order
// (its Target control menu, REA_rodada178a §3): the channel's own Panning, Volume and Pitch, always there; the controls
// with events in the pattern; the controls moved last. Each control once, where it comes first. Pure, no JUCE.

#include <algorithm>
#include <initializer_list>
#include <vector>

#include "core/Song.h"

namespace lynx::lanetargets
{
struct List
{
    std::vector<AutomationTarget> targets; // one section after the other
    int channel = 0, pattern = 0, recent = 0; // how many each section has
    bool operator== (const List& o) const noexcept
    {
        return channel == o.channel && pattern == o.pattern && recent == o.recent && targets == o.targets;
    }
    int find (const AutomationTarget& t) const noexcept
    {
        const auto it = std::find (targets.begin(), targets.end(), t);
        return it == targets.end() ? -1 : (int) (it - targets.begin());
    }
};

// the channel's Panning, Volume or Pitch
inline bool ofChannel (const AutomationTarget& t) noexcept
{
    return t.kind == AutomationTargetKind::channelPan || t.kind == AutomationTargetKind::channelVolume
           || (t.kind == AutomationTargetKind::channelParam && t.param == channelPitchParam);
}

// `kept`: controls a lane shows now; they stay in the list without events too
inline List list (const Song& song, const Pattern& pattern, int channel, const std::vector<AutomationTarget>& recent, const std::vector<AutomationTarget>& kept)
{
    List out;
    const auto add = [&out] (const AutomationTarget& t, int& section) {
        if (t.kind == AutomationTargetKind::none || out.find (t) >= 0)
            return;
        out.targets.push_back (t);
        ++section;
    };
    for (const auto& t : { AutomationTarget { AutomationTargetKind::channelPan, channel, 0, 0 }, AutomationTarget { AutomationTargetKind::channelVolume, channel, 0, 0 },
                           AutomationTarget { AutomationTargetKind::channelParam, channel, 0, channelPitchParam } })
        if (song.targetValue (t) >= 0.0f) // (an audio clip channel or none: what it has)
            add (t, out.channel);
    for (const auto& lane : pattern.events)
        if (! lane.events.empty())
            add (lane.target, out.pattern);
    for (const auto& t : kept)
        add (t, out.pattern);
    for (const auto& t : recent)
        add (t, out.recent);
    return out;
}
} // namespace lynx::lanetargets
