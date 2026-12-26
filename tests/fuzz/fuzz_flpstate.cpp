// libFuzzer: the saved state (event 0xD5) of every FL plug-in LYNX reads, round 190yb. See FuzzCommon.h.
// Input: one byte (the channel type), the plug-in's internal name, a 0 byte, the state. The name picks the reader the
// way an .flp does: the state goes to a channel (a generator) and to a mixer slot (an effect) with that name.
#include "FuzzCommon.h"

#include "core/FlEffects.h"
#include "core/Slicex.h"
#include "flp/Flp.h"

#include <cstring>

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    if (size < 2)
        return 0;
    const auto type = data[0];
    const auto* zero = static_cast<const std::uint8_t*> (std::memchr (data + 1, 0, std::min<std::size_t> (size - 1, 64)));
    if (zero == nullptr)
        return 0;
    const std::string name (reinterpret_cast<const char*> (data + 1), (std::size_t) (zero - data - 1));
    const std::vector<std::uint8_t> state (zero + 1, data + size);

    flp::Project project;
    project.version = "25.2.0.5000";
    project.versionNumber = (type & 0x80) != 0 ? 20'008'000u : 25'002'000u;
    flp::Channel channel;
    channel.type = (type & 7) == 1 ? flp::ChannelType::native : (type & 7) == 2 ? flp::ChannelType::instrument : flp::ChannelType::native;
    channel.name = name;
    channel.pluginName = name;
    channel.pluginState = state;
    channel.mixerTrack = 1;
    project.channels.push_back (channel);
    project.mixer.resize (2);
    for (int i = 0; i < 2; ++i)
        project.mixer[(std::size_t) i].index = i;
    flp::MixerInsert::Slot slot;
    slot.plugin = name;
    slot.state = state;
    project.mixer[1].slots.push_back (slot);
    try
    {
        FlpImportReport report;
        (void) importFlp (project, fuzz::noFiles (&report));
        if (fuzz::isSampler (name))
            (void) importFlp (project, fuzz::samplesExist (&report));
    }
    catch (const std::exception&)
    {
    }
    try
    {
        (void) effectFromFl (name, state, 120.0);
    }
    catch (const std::exception&)
    {
    }
    if (name == "Slicex") // (the channel keeps the bytes; its engine reads them when the project plays)
        (void) slicex::parse (state);
    return 0;
}
