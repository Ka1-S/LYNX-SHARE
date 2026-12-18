// Round 191i (0.1.35 leftover UI and views rows): FL's Picker panel › Sort › Audio / Automations (C-patterns 6d1565).

#include "core/RackOps.h"

namespace ui191i
{
inline lynx::Automation automationNamed (const char* name, std::uint32_t colour = 0)
{
    lynx::Automation a;
    a.name = name;
    a.colour = colour;
    a.points.push_back ({ 0, 0.5f });
    return a;
}
} // namespace ui191i

TEST (ui191i_sort_audio_clip_channels_in_their_places)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    const auto first = (int) s.channels.size();
    for (const auto* name : { "Vox", "bass", "Amb" })
    {
        ChannelDef c;
        c.name = name;
        c.instrument = InstrumentKind::audioClip;
        c.mixerTrack = name[0] == 'b' ? 2 : name[0] == 'V' ? 1 : 0;
        s.channels.push_back (c);
    }
    ChannelDef synth; // an instrument between: it keeps its row
    synth.name = "AAA synth";
    s.channels.insert (s.channels.begin() + first + 1, synth);
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = first; // (an audio clip's channel: "Vox")
    clip.length = 96;
    s.playlist.push_back (clip);

    sortAudioClipChannels (s, ClipSourceSort::name);
    CHECK (s.channels[(std::size_t) first].name == "Amb");
    CHECK (s.channels[(std::size_t) first + 1].name == "AAA synth"); // (not an audio clip channel: stays)
    CHECK (s.channels[(std::size_t) first + 2].name == "bass");
    CHECK (s.channels[(std::size_t) first + 3].name == "Vox");
    CHECK (s.channels[(std::size_t) s.playlist[0].channel].name == "Vox"); // the clip follows its channel

    sortAudioClipChannels (s, ClipSourceSort::mixerTrack); // 1, 2, then Master (0) last
    CHECK (s.channels[(std::size_t) first].name == "Vox");
    CHECK (s.channels[(std::size_t) first + 2].name == "bass");
    CHECK (s.channels[(std::size_t) first + 3].name == "Amb");
    CHECK (s.channels[(std::size_t) s.playlist[0].channel].name == "Vox");
}

TEST (ui191i_sort_automations_remaps_every_reference)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.automations.clear();
    s.automations.push_back (ui191i::automationNamed ("Filter", 0xff2060ff));
    s.automations.push_back (ui191i::automationNamed ("cutoff", 0xffff2020));
    s.automations.push_back (ui191i::automationNamed ("Amp"));
    s.automations[0].rackSlot = 1;
    s.automations[1].rackSlot = 0;
    Clip clip;
    clip.kind = ClipKind::automation;
    clip.automation = 0; // "Filter"
    clip.length = 96;
    s.playlist.push_back (clip);
    s.trackRange.laneAutomation = 1; // "cutoff"

    sortAutomations (s, ClipSourceSort::name);
    CHECK (s.automations[0].name == "Amp" && s.automations[1].name == "cutoff" && s.automations[2].name == "Filter");
    CHECK (s.playlist[0].automation == 2);  // still "Filter"
    CHECK (s.trackRange.laneAutomation == 1); // still "cutoff"
    // the rack rows keep their places in the new order: Amp takes the first place (rackSlot 0), cutoff the next (1)
    CHECK (s.automations[0].rackSlot == 0 && s.automations[1].rackSlot == 1);

    sortAutomations (s, ClipSourceSort::colour); // red, blue, then the uncoloured
    CHECK (s.automations[0].name == "cutoff" && s.automations[1].name == "Filter" && s.automations[2].name == "Amp");
    CHECK (s.playlist[0].automation == 1);
    CHECK (s.trackRange.laneAutomation == 0);

    // not a permutation: nothing changes
    const auto before = s.automations[0].name;
    permuteAutomations (s, { 0, 0, 1 });
    CHECK (s.automations[0].name == before && s.playlist[0].automation == 1);
}
