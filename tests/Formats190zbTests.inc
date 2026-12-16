// Round 190zb (0.1.35, formats / recording / I-O / release part 3): issue #510 for FL's generators — the pattern events
// (0xDF) and song-start values (0xD8) of Sytrus, MiniSynth, Toxic Biohazard, GMS, Ogun and DirectWave parameters are
// read on the DLLs' own raw ranges (core/FlGeneratorRanges.h) instead of being dropped with "value scale not known", and
// LYNX's .flp export writes them back on the same ranges; GMS' parameter numbers are translated (engine revision 19).
#include "core/FlGeneratorRanges.h"
#include "core/FlpExport.h"
#include "core/FlpImport.h"
#include "core/NativeEngines.h"

namespace formats190zb
{
std::optional<std::pair<int, int>> channelRange (const char* plugin, int k)
{
    return lynx::flRawRange (flp::ControlId { (3u << 16) | (std::uint32_t) (flp::ControlId::pluginParamBase + k) }, plugin);
}

std::vector<std::uint8_t> readFile (const std::filesystem::path& path)
{
    std::ifstream in (path, std::ios::binary);
    return std::vector<std::uint8_t> ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
}
} // namespace formats190zb

TEST (formats190zb_fl_generator_raw_ranges_measured)
{
    // FL 2026's own generator DLLs (ProcessParam REC_FromMIDI at the scale's ends, read back): a few of each
    using formats190zb::channelRange;
    CHECK (channelRange ("Sytrus", 0) == (std::pair { 0, 160 }));       // (the main page, round 190pr's, unchanged)
    CHECK (channelRange ("Sytrus", 18) == (std::pair { 0, 512 }));
    CHECK (channelRange ("Sytrus", 225) == (std::pair { -256, 256 }));  // Operator 5 - Volume
    CHECK (channelRange ("Sytrus", 328) == (std::pair { 0, 256 }));     // Filter 1 - Cutoff frequency
    CHECK (channelRange ("Sytrus", 476) == (std::pair { 0, 256 }));     // Filter 3 - Cutoff frequency
    CHECK (channelRange ("Sytrus", 27) == (std::pair { 512, 65536 }));  // Operator 1 - Panning - LFO speed
    CHECK (channelRange ("Sytrus", 11) == (std::pair { 1, 9 }));        // Main - Unison order
    CHECK (! channelRange ("Sytrus", 597));
    CHECK (channelRange ("MiniSynth", 11) == (std::pair { 0, 256 }));   // FLT Vel = LYNX's "Filter velocity"
    CHECK (! channelRange ("MiniSynth", 43));                           // (FL's MIDI CC 0)
    CHECK (channelRange ("Toxic Biohazard", 15) == (std::pair { 0, 256 })); // Flt Cutoff = LYNX's "Cutoff"
    CHECK (channelRange ("Toxic Biohazard", 293) == (std::pair { 0, 256 }));
    CHECK (! channelRange ("Toxic Biohazard", 295)); // (FL's MIDI CC 1; LYNX's 295 is another control)
    CHECK (channelRange ("GMS", 32) == (std::pair { 0, 256 }));         // Filter Cutoff
    CHECK (channelRange ("GMS", 65) == (std::pair { 0, 256 }));         // SYNTH: Modulation
    CHECK (! channelRange ("GMS", 23));                                 // (CHN: Note Length: no LYNX control)
    CHECK (! channelRange ("GMS", 45));                                 // (the LFO page: the selected LFO's)
    CHECK (channelRange ("Ogun", 17) == (std::pair { 0, 256 }));        // Filter frequency
    CHECK (channelRange ("Ogun", 30) == (std::pair { 0, 3 }));          // (LYNX's table: the same raw integers)
    CHECK (! channelRange ("Ogun", 49));                                // (FL's articulators: LYNX's 49 is the filter type)
    CHECK (channelRange ("DirectWave", 32) == (std::pair { 0, 100 }));  // 01: Amp Env Att
    CHECK (! channelRange ("FLEX", 21));                                // (FLEX plays as a LYNX stand-in)
    // an effect slot's parameter of a generator's name is not the generator's
    CHECK (! lynx::flRawRange (flp::ControlId { 0x70400000u + (std::uint32_t) (flp::ControlId::pluginParamBase + 225) }, "Sytrus"));
}

TEST (formats190zb_gms_parameter_numbers_translate_both_ways)
{
    using namespace lynx::flgen;
    int mapped = 0;
    for (int k = 0; k < 200; ++k)
        if (const auto i = gmsFromFl (k); i >= 0)
        {
            ++mapped;
            CHECK (gmsToFl (i) == k);
            CHECK (lynx::findEngineParam (lynx::gmsEngineParams(), i) != nullptr); // (a control LYNX's GMS has)
        }
    CHECK (mapped == 35);
    CHECK (gmsFromFl (32) == 12); // Filter Cutoff -> "Cutoff"
    CHECK (gmsFromFl (65) == 50); // SYNTH: Modulation -> "Modulation"
    CHECK (gmsFromFl (27) == 7);  // CHN: Amp Release -> "Release"
    CHECK (gmsFromFl (36) == 15); // Filter Type -> "Filter type"
    CHECK (gmsToFl (3) == -1 && gmsToFl (117) == -1);
}

TEST (formats190zb_flp_demo_generator_events_reach_the_channels)
{
    // FL's demos: no "value scale not known" line for the measured generators any more; SeamlessR's "Bass Antics" keeps
    // its 1137 events of Sytrus' operator 5 volume as a lane, and LYNX's .flp export writes them back as FL's raw values
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    const char* const fixed[] = { "Sytrus", "MiniSynth", "Toxic Biohazard", "GMS", "Ogun", "DirectWave" };
    int songs = 0, kept = 0;
    bool sawBassAntics = false;
    for (const auto& entry : std::filesystem::recursive_directory_iterator (realFlpDir))
    {
        if (entry.path().extension() != ".flp")
            continue;
        FlpImportReport report;
        FlpImportOptions options;
        options.report = &report;
        flp::Project parsed;
        Song song;
        try
        {
            parsed = flp::parseProject (formats190zb::readFile (entry.path()));
            song = importFlp (parsed, options);
        }
        catch (...)
        {
            continue;
        }
        ++songs;
        for (const auto* f : fixed)
        {
            const auto missing = report.notReproduced.count (std::string ("Pattern events: value scale not known (") + f + ")");
            CHECK (missing == 0);
            kept += (int) missing;
        }
        if (entry.path().filename().string().find ("Bass Antics") == std::string::npos)
            continue;
        sawBassAntics = true;
        // the source's raw values of Sytrus' parameter 225, per pattern, in order
        std::map<int, std::vector<std::int32_t>> source;
        int sytrusChannel = -1;
        for (const auto& c : parsed.channels)
            if (c.pluginName == "Sytrus")
                for (const auto& p : parsed.patterns)
                    for (const auto& e : p.controlEvents)
                        if (e.id.isChannel() && e.id.channel() == c.index && e.id.param() == flp::ControlId::pluginParamBase + 225)
                        {
                            source[p.index].push_back (e.value);
                            sytrusChannel = c.index;
                        }
        CHECK (sytrusChannel >= 0 && ! source.empty());
        int lanes = 0;
        for (const auto& p : song.patterns)
            for (const auto& lane : p.events)
                lanes += lane.target.kind == AutomationTargetKind::channelParam && lane.target.param == 225 ? 1 : 0;
        CHECK (lanes > 0);
        flpexport::Options eo;
        flpexport::Report er;
        const auto back = flp::parseProject (flpexport::exportFlp (song, eo, er));
        std::vector<std::int32_t> before, after;
        for (const auto& [index, values] : source)
            before.insert (before.end(), values.begin(), values.end());
        for (const auto& p : back.patterns)
            for (const auto& e : p.controlEvents)
                if (e.id.isChannel() && e.id.param() == flp::ControlId::pluginParamBase + 225)
                    for (const auto& c : back.channels)
                        if (c.index == e.id.channel() && c.pluginName == "Sytrus")
                            after.push_back (e.value);
        std::sort (before.begin(), before.end());
        std::sort (after.begin(), after.end());
        CHECK (after.size() == before.size());
        CHECK (after == before); // (the same raw integers: FL's range, 512 steps of 1)
    }
    std::printf ("  %d FL projects imported, %d generator lanes without a scale, Bass Antics %s\n", songs, kept, sawBassAntics ? "checked" : "not found");
}

TEST (formats190zb_package_lists_fl_installed_engine_data)
{
    // G-packages: a GMS reading FL's Synth Waves is named for the pack / collect dialogs (never packed); a Sampler is not
    using namespace lynx;
    auto song = Song::makeDefault();
    const auto before = natives::flDataUsed (song).size();
    ChannelDef gms;
    gms.name = "Pad";
    gms.instrument = InstrumentKind::gms;
    gms.samplePath = "C:\\Program Files\\Image-Line\\FL Studio 2026\\Plugins\\Fruity\\Generators\\GMS\\Synth Waves";
    song.channels.push_back (gms);
    ChannelDef sampler;
    sampler.name = "Kick";
    sampler.instrument = InstrumentKind::sampler;
    sampler.samplePath = "/x/kick.wav";
    song.channels.push_back (sampler);
    const auto lines = natives::flDataUsed (song);
    CHECK (lines.size() == before + 1);
    CHECK (! lines.empty() && lines.back() == "Pad: " + gms.samplePath);
}

TEST (formats190zb_flp_export_writes_controller_links)
{
    // G-flpExport 1624f3: Future House's sidechain (an Envelope Controller channel linked to 5 targets) went out as 5
    // "a live controller link" drops; LYNX's .flp export now writes them as FL's controller links, which import again
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    for (const auto& entry : std::filesystem::recursive_directory_iterator (realFlpDir))
    {
        if (entry.path().filename().string() != "Asher Postman - Future House.flp")
            continue;
        FlpImportOptions options;
        options.fileExists = [] (const std::string&) { return true; };
        const auto song = importFlp (flp::parseProject (formats190zb::readFile (entry.path())), options);
        // (round 190zk: since round 190zh's slot on / off target, the project's two Control Surface buttons on insert 2's
        // slots are live links too; the export leaves a Control Surface's links out, as written above: 5 from the Envelope
        // Controller, 2 Control Surface ones)
        int live = 0, surface = 0;
        for (const auto& a : song.automations)
            if (a.isLive())
                (a.source.channel >= 0 ? live : surface) += 1;
        CHECK (live == 5 && surface == 2);
        flpexport::Options eo;
        flpexport::Report er;
        const auto out = flp::parseProject (flpexport::exportFlp (song, eo, er));
        CHECK (out.controllerLinks.size() == 5);
        for (const auto& d : er.dropped)
            CHECK (d.find ("a live controller link") == std::string::npos || d.find ("Control Surface") != std::string::npos);
        const auto back = importFlp (out, options);
        int again = 0;
        for (const auto& a : back.automations)
            if (a.isLive())
            {
                ++again;
                CHECK (a.source.channel >= 0 && back.channels[(std::size_t) a.source.channel].instrument == InstrumentKind::controller);
            }
        CHECK (again == 5);
        return;
    }
}
