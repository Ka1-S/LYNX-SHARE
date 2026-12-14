// Round 190yr (0.1.35 GitHub issues, .flp import part): #510 pattern events ("Edit events in piano roll", .flp 0xDF) and
// song-start values (0xD8) on a plugin hosted in Fruity Wrapper — FL writes the float bits of the parameter's 0…1 value
// (core/FlpImport.h flHostedParamValue) — and #502's Levels adjustment Mod X / Mod Y offsets (FL's channel parameters
// 0x13 / 0x14, ±256), which the import binds to channelAdjust modX / modY. Uses tests.cpp's FlpBuilder and testWrapperBlob.

namespace issues190yrflp
{
void record (std::vector<std::uint8_t>& v, std::uint32_t tick, std::uint32_t id, std::int32_t value)
{
    for (auto w : { tick, id, (std::uint32_t) value })
        for (int i = 0; i < 4; ++i)
            v.push_back ((std::uint8_t) (w >> (8 * i)));
}

std::int32_t floatBits (float f)
{
    std::int32_t raw = 0;
    std::memcpy (&raw, &f, sizeof raw);
    return raw;
}

const lynx::PatternEvents* laneOf (const lynx::Song& song, const lynx::AutomationTarget& target)
{
    for (const auto& p : song.patterns)
        for (const auto& lane : p.events)
            if (lane.target == target)
                return &lane;
    return nullptr;
}

bool closeTo (float a, float b, float eps = 1.0e-5f) { return std::abs (a - b) <= eps; }
} // namespace issues190yrflp

TEST (issues190yr_flp_hosted_param_value_is_float_bits)
{
    using lynx::flHostedParamValue;
    using issues190yrflp::floatBits;
    using issues190yrflp::closeTo;
    // FL 2026.1.7's own save (round 190mx, Surge XT VST3 parameter 319): 0x3E967A34 is the state's cutoff on −60…70 st
    CHECK (closeTo (flHostedParamValue ((std::int32_t) 0x3E967A34), 0.29390109f));
    CHECK (closeTo (flHostedParamValue ((std::int32_t) 0x3EF81F82), 63.0f / 130.0f)); // its song-start value: 3 st
    CHECK (flHostedParamValue (floatBits (1.0f)) == 1.0f && flHostedParamValue (0) == 0.0f);
    CHECK (closeTo (flHostedParamValue ((std::int32_t) 0x3D300000), 11.0f / 256.0f)); // (Menagerie's 0xD8 on a wrapped VST2)
    // outside 0…1, NaN, infinity and negative floats are held to the range
    CHECK (flHostedParamValue (floatBits (2.0f)) == 1.0f && flHostedParamValue (floatBits (-0.5f)) == 0.0f);
    CHECK (flHostedParamValue ((std::int32_t) 0x7FC00000) == 0.0f && flHostedParamValue ((std::int32_t) 0x7F800000) == 0.0f);
    // LYNX's older exports wrote 0…65536 (denormal bits, never a 0…1 float of FL's): read on that scale
    CHECK (flHostedParamValue (32768) == 0.5f && flHostedParamValue (65536) == 1.0f && flHostedParamValue (0x7FFFFF) == 1.0f);
}

TEST (issues190yr_flp_pattern_events_on_a_hosted_generator)
{
    // issue #510: events drawn in FL's piano roll on a VST's parameter stayed at the plugin's value in LYNX ("Pattern
    // events: value scale not known (Fruity Wrapper)")
    using namespace lynx;
    using issues190yrflp::record;
    std::vector<std::uint8_t> cid;
    for (int i = 0; i < 16; ++i)
        cid.push_back ((std::uint8_t) (0x20 + i));

    FlpBuilder b;
    b.u8 (0x40); b.u16 (0); // channel 0: a VST3 in Fruity Wrapper
    b.u8 (0x15); b.u8 (2);
    b.ascii (0xC9, "Fruity Wrapper");
    b.data (0xD5, testWrapperBlob (8, "Surge XT", "C:\\VST3\\Surge XT.vst3", cid));
    b.u8 (0x40); b.u16 (1); // channel 1: a sampler, whose plugin parameters keep their old path
    b.u8 (0x15); b.u8 (0);
    b.u8 (0x41); b.u16 (1); // pattern 1: events only
    std::vector<std::uint8_t> events;
    // FL 2026.1.7's own values (round 190mx's flsongrec.flp, Surge XT parameter 319)
    record (events, 6, 0x0000813Fu, (std::int32_t) 0x3EE34701);  // 0.44390109
    record (events, 70, 0x0000813Fu, (std::int32_t) 0x3EF93860); // 0.48675823
    record (events, 73, 0x0000813Fu, (std::int32_t) 0x3E967A34); // 0.29390109
    record (events, 0, 0x00000000u, 6400);                       // the VST channel's volume: FL's 0…12800 as before
    record (events, 0, 0x00018000u, 5);                          // the sampler's plugin parameter: still no scale
    b.data (0xDF, events);
    std::vector<std::uint8_t> init;
    record (init, 0, 0x0000813Fu, (std::int32_t) 0x3EF81F82); // song-start value 63/130
    b.data (0xD8, init);

    const auto project = flp::parseProject (b.bytes);
    CHECK (project.channels.size() == 2 && project.channels[0].pluginName == "Fruity Wrapper");
    FlpImportReport report;
    FlpImportOptions options;
    options.report = &report;
    const auto song = importFlp (project, options);
    CHECK (song.channels.size() >= 2 && song.channels[0].plugin.foreign.format == ForeignPlugin::Format::vst3);

    const AutomationTarget cutoff { AutomationTargetKind::channelParam, 0, 0, 319 };
    const auto* lane = issues190yrflp::laneOf (song, cutoff);
    CHECK (lane != nullptr && lane->events.size() == 3);
    if (lane != nullptr && lane->events.size() == 3)
    {
        CHECK (issues190yrflp::closeTo (lane->events[0].value, 0.44390109f) && issues190yrflp::closeTo (lane->events[1].value, 0.48675823f)
               && issues190yrflp::closeTo (lane->events[2].value, 0.29390109f));
        CHECK (lane->events[0].tick == 6 * ppq / 96 && lane->events[2].tick == 73 * ppq / 96);
    }
    const auto* volume = issues190yrflp::laneOf (song, { AutomationTargetKind::channelVolume, 0 });
    CHECK (volume != nullptr && volume->events.size() == 1 && issues190yrflp::closeTo (volume->events[0].value, 0.5f));
    // FL resets the parameter to its song-start value when the song starts (REA round 146)
    const auto at = song.findInitialValue (cutoff);
    CHECK (at >= 0 && issues190yrflp::closeTo (song.initialValues[(std::size_t) at].value, 63.0f / 130.0f));
    CHECK (report.notReproduced.count ("Pattern events: value scale not known (Fruity Wrapper)") == 0);
    CHECK (report.notReproduced["Pattern events: value scale not known (FL parameter)"] == 1); // (the sampler's)
    CHECK (report.converted["Pattern events"] == 2);
}

// #510's other side: LYNX's .flp export wrote a hosted plugin's values over 0…65536, which FL reads as float bits (almost 0);
// now the float's bits, as FL writes them, and the import reads them back
TEST (issues190yr_flp_export_hosted_param_float_bits)
{
    using namespace lynx;
    Song s;
    s.channels.resize (1);
    s.channels[0].instrument = InstrumentKind::plugin;
    s.channels[0].plugin.foreign.format = ForeignPlugin::Format::vst3;
    s.channels[0].plugin.foreign.name = "Surge XT";
    const AutomationTarget cutoff { AutomationTargetKind::channelParam, 0, 0, 319 };
    s.patterns.resize (1);
    PatternEvents lane;
    lane.target = cutoff;
    lane.events.push_back ({ 0, 0.29390109f });
    lane.events.push_back ({ ppq, 0.75f });
    s.patterns[0].events.push_back (lane);
    flpexport::Options options;
    flpexport::Report report;
    const auto project = flp::parseProject (flpexport::exportFlp (s, options, report));
    bool sawBits = false;
    for (const auto& p : project.patterns)
        for (const auto& e : p.controlEvents)
            if (e.id.param() == flp::ControlId::pluginParamBase + 319)
                sawBits = sawBits || e.value == issues190yrflp::floatBits (0.75f);
    CHECK (sawBits);
}

TEST (issues190yr_flp_pattern_events_on_a_hosted_effect_and_slot_mix)
{
    // issue #510's "effects mix": a VST effect's own parameter and the slot's Mix knob (0x1F01, 0…12800) on insert 1
    using namespace lynx;
    using issues190yrflp::record;
    using issues190yrflp::floatBits;
    FlpBuilder b;
    b.u8 (0x40); b.u16 (0);
    b.u8 (0x15); b.u8 (0);
    b.u8 (0x41); b.u16 (1);
    std::vector<std::uint8_t> events;
    const std::uint32_t slot0 = 0x70000000u + (1u << 22) + (0u << 16);
    record (events, 0, slot0 + 0x8000u + 5u, floatBits (0.0f));
    record (events, 48, slot0 + 0x8000u + 5u, floatBits (0.25f));
    record (events, 96, slot0 + 0x8000u + 5u, floatBits (1.0f));
    record (events, 0, slot0 + 0x1F01u, 0);
    record (events, 96, slot0 + 0x1F01u, 6400);
    record (events, 0, 0x70400000u + 0x1FC0u, 16000); // insert 1's volume, 0…16000
    b.data (0xDF, events);
    std::vector<std::uint8_t> init;
    record (init, 0, slot0 + 0x8000u + 5u, floatBits (0.75f));
    b.data (0xD8, init);
    for (int insert = 0; insert < 4; ++insert)
    {
        b.data (0xEC, std::vector<std::uint8_t> (12, 0));
        if (insert == 1) // slot 0: a VST2 effect in Fruity Wrapper
        {
            b.ascii (0xC9, "Fruity Wrapper");
            std::vector<std::uint8_t> plugin (52, 0);
            plugin[0] = 1; // (its insert, then its slot 0)
            b.data (0xD4, plugin);
            b.data (0xD5, testWrapperBlob (0, "Some Reverb", "C:\\VST\\Some Reverb.dll"));
            b.u8 (0x62); b.u16 (0);
        }
    }

    const auto project = flp::parseProject (b.bytes);
    CHECK (project.mixer.size() == 4 && project.mixer.size() > 1 && project.mixer[1].slots.size() == 1);
    FlpImportReport report;
    FlpImportOptions options;
    options.report = &report;
    const auto song = importFlp (project, options);
    CHECK (song.mixer.size() > 1 && ! song.mixer[1].effects.empty());
    if (song.mixer.size() <= 1 || song.mixer[1].effects.empty())
        return;
    int fx = -1;
    for (int k = 0; k < (int) song.mixer[1].effects.size(); ++k)
        if (song.mixer[1].effects[(std::size_t) k].kind == EffectKind::plugin)
            fx = k;
    CHECK (fx >= 0);

    AutomationTarget param { AutomationTargetKind::effectParam, 1, fx, 5 };
    const auto* lane = issues190yrflp::laneOf (song, param);
    CHECK (lane != nullptr && lane->events.size() == 3);
    if (lane != nullptr && lane->events.size() == 3)
        CHECK (lane->events[0].value == 0.0f && lane->events[1].value == 0.25f && lane->events[2].value == 1.0f);
    const auto* mix = issues190yrflp::laneOf (song, { AutomationTargetKind::effectMix, 1, fx, 0 });
    CHECK (mix != nullptr && mix->events.size() == 2);
    if (mix != nullptr && mix->events.size() == 2)
        CHECK (mix->events[0].value == 0.0f && issues190yrflp::closeTo (mix->events[1].value, 0.5f));
    const auto* volume = issues190yrflp::laneOf (song, { AutomationTargetKind::mixerVolume, 1 });
    CHECK (volume != nullptr && volume->events.size() == 1 && volume->events[0].value == 1.0f);
    const auto at = song.findInitialValue (param);
    CHECK (at >= 0 && song.initialValues[(std::size_t) at].value == 0.75f);
    CHECK (report.notReproduced.count ("Pattern events: value scale not known (Fruity Wrapper)") == 0);
    CHECK (report.converted["Pattern events"] == 3);
}

TEST (issues190yr_flp_level_adjustment_mod_offsets_bind_import_side)
{
    // issue #502: FL's Misc › Levels adjustment Mod X / Mod Y offsets are the channel parameters 0x13 / 0x14 (REC_Chan_OfsFCut
    // / OfsFRes, ±256; REA_rodada190dz §2). The import gives their automation clips, pattern events and song-start values
    // the channelAdjust modX / modY targets on FL's −256…256 (0…1 = −1…1), like the pan / volume offsets 0x10 / 0x11.
    using namespace lynx;
    using issues190yrflp::record;
    FlpBuilder b;
    // the user's file (lol.zip): clips 1…5 link 0x11, 0x14, 0x13, 0x14, 0x10 of channel 0
    std::vector<std::uint8_t> links;
    auto link = [&links] (std::uint32_t clip, std::uint32_t target) {
        for (auto w : { clip << 16, 0u, target, 8u, 0x1D5u })
            for (int i = 0; i < 4; ++i)
                links.push_back ((std::uint8_t) (w >> (8 * i)));
    };
    link (1, 0x13);
    link (2, 0x14);
    link (3, 0x10);
    b.data (0xE3, links);
    std::vector<std::uint8_t> init;
    record (init, 0, 0x14u, 154); // the file's song-start Mod Y offset
    b.data (0xD8, init);
    b.u8 (0x40); b.u16 (0);
    b.u8 (0x15); b.u8 (0); // a sampler
    auto points = [] (std::initializer_list<std::pair<double, double>> pts) {
        std::vector<std::uint8_t> d (21, 0);
        const auto n = (std::uint32_t) pts.size();
        std::memcpy (d.data() + 17, &n, 4);
        for (const auto& [delta, value] : pts)
        {
            std::uint8_t r[24] {};
            std::memcpy (r, &delta, 8);
            std::memcpy (r + 8, &value, 8);
            d.insert (d.end(), r, r + 24);
        }
        d.resize (d.size() + 112, 0);
        return d;
    };
    for (std::uint16_t clip = 1; clip <= 3; ++clip)
    {
        b.u8 (0x40); b.u16 (clip);
        b.u8 (0x15); b.u8 (5);
        b.data (0xEA, points ({ { 0.0, 0.0 }, { 4.0, 1.0 }, { 4.0, 0.5 } }));
    }
    b.u8 (0x41); b.u16 (1);
    std::vector<std::uint8_t> events;
    record (events, 0, 0x13u, -256);
    record (events, 96, 0x13u, 0);
    record (events, 192, 0x13u, 256);
    record (events, 0, 0x14u, 128);
    b.data (0xDF, events);

    const auto project = flp::parseProject (b.bytes);
    const auto song = importFlp (project);
    const AutomationTarget modX { AutomationTargetKind::channelAdjust, 0, 0, leveladjust::modX };
    const AutomationTarget modY { AutomationTargetKind::channelAdjust, 0, 0, leveladjust::modY };
    const AutomationTarget pan { AutomationTargetKind::channelAdjust, 0, 0, leveladjust::pan };
    int clipsX = 0, clipsY = 0, clipsPan = 0;
    for (const auto& a : song.automations)
    {
        clipsX += a.target == modX ? 1 : 0;
        clipsY += a.target == modY ? 1 : 0;
        clipsPan += a.target == pan ? 1 : 0;
    }
    CHECK (clipsX == 1 && clipsY == 1 && clipsPan == 1);
    const auto* x = issues190yrflp::laneOf (song, modX);
    CHECK (x != nullptr && x->events.size() == 3);
    if (x != nullptr && x->events.size() == 3)
        CHECK (x->events[0].value == 0.0f && x->events[1].value == 0.5f && x->events[2].value == 1.0f);
    const auto* y = issues190yrflp::laneOf (song, modY);
    CHECK (y != nullptr && y->events.size() == 1 && y->events[0].value == 0.75f);
    // the song-start value reaches the Misc tab's offset (154 / 256)
    CHECK (song.channels.size() >= 1 && issues190yrflp::closeTo (song.channels[0].misc.levels.modY, 154.0f / 256.0f));
    const auto at = song.findInitialValue (modY);
    CHECK (at >= 0 && issues190yrflp::closeTo (song.initialValues[(std::size_t) at].value, (154.0f + 256.0f) / 512.0f));
}
