// Round 190yw (0.1.35 audit batches B11 formats / B10 recording-I/O / B9 release): issue #510 (the pattern events of FL's
// own effects: "events edited in piano roll don't port over"), the .als clip envelopes on device parameters, and the
// MIDI / DAWproject leftovers of round 190yh.
#include "core/FlpExport.h"
#include "core/FlmExport.h"
#include "core/FlmFormat.h"
#include "core/FlmImport.h"
#include "core/FlpImport.h"

namespace formats190yw
{
const lynx::PatternEvents* laneOf (const lynx::Song& song, const lynx::AutomationTarget& target)
{
    for (const auto& p : song.patterns)
        for (const auto& lane : p.events)
            if (lane.target == target)
                return &lane;
    return nullptr;
}
} // namespace formats190yw

TEST (formats190yw_fl_effect_raw_ranges_measured)
{
    // FL 2026's own DLLs (ProcessParam REC_FromMIDI 0 / 2^30, read back): a few of the 24 effects' ranges
    using namespace lynx;
    auto range = [] (const char* plugin, int k) {
        return flRawRange (flp::ControlId { 0x70400000u + (std::uint32_t) (flp::ControlId::pluginParamBase + k) }, plugin);
    };
    CHECK (range ("Fruity Compressor", 0) == (std::pair { -600, 0 }));
    CHECK (range ("Fruity Compressor", 1) == (std::pair { 4, 300 }));
    CHECK (! range ("Fruity Compressor", 6)); // (no seventh control)
    CHECK (range ("Fruity Soft Clipper", 0) == (std::pair { 1, 127 }));
    CHECK (range ("Fruity Blood Overdrive", 3) == (std::pair { 0, 1 }));
    CHECK (range ("Fruity Send", 1) == (std::pair { 0, 320 }));
    CHECK (range ("Vintage Phaser", 0) == (std::pair { 125, 2048000 }));
    CHECK (range ("Fruity Squeeze", 2) == (std::pair { 1, 32768 }));
    CHECK (range ("Distructor", 49 + 37) == (std::pair { 0, 10000 }));
    CHECK (! range ("Distructor", 6));
    CHECK (range ("Multiband Delay", 394) == (std::pair { 1000, 100000 }));
    CHECK (! range ("Multiband Delay", 0));
    CHECK (range ("Fruity Multiband Compressor", 27) == (std::pair { 0, 65536 }));
    // a channel's plugin parameter of the same name is not an effect's
    CHECK (! flRawRange (flp::ControlId { (std::uint32_t) (flp::ControlId::pluginParamBase + 1) }, "Fruity Compressor"));
}

TEST (formats190yw_flp_effect_pattern_events_round_trip)
{
    // issue #510: a native effect's knob edited in FL's Piano roll (pattern events, 0xDF) stayed at the slot's value in
    // LYNX ("Pattern events: value scale not known (<plugin>)"); LYNX's .flp export wrote such events on 0…65536, which
    // FL reads as its own raw integer (out of range). Both now use the plugin's own range.
    using namespace lynx;
    const std::pair<EffectKind, const char*> kinds[] = {
        { EffectKind::fruityCompressor, "Fruity Compressor" },   { EffectKind::fruitySoftClipper, "Fruity Soft Clipper" },
        { EffectKind::fruityBloodOverdrive, "Fruity Blood Overdrive" }, { EffectKind::fruityPhaser, "Fruity Phaser" },
        { EffectKind::stereoEnhancer, "Fruity Stereo Enhancer" }, { EffectKind::transientProcessor, "Transient Processor" },
    };
    for (const auto& [kind, plugin] : kinds)
    {
        auto song = Song::makeDefault();
        song.mixer.resize (std::max<std::size_t> (song.mixer.size(), 3));
        song.mixer[2].effects = { makeEffectSlot (kind) };
        const AutomationTarget target { AutomationTargetKind::effectParam, 2, 0, 1 };
        PatternEvents lane;
        lane.target = target;
        lane.events = { { 0, 0.25f }, { ppq, 0.75f } };
        song.patterns[0].events.push_back (lane);

        flpexport::Options options;
        flpexport::Report report;
        const auto project = flp::parseProject (flpexport::exportFlp (song, options, report));
        const auto range = flRawRange (flp::ControlId { 0x70000000u + (2u << 22) + (std::uint32_t) (flp::ControlId::pluginParamBase + 1) }, plugin);
        CHECK (range.has_value());
        if (! range)
            continue;
        std::vector<std::int32_t> raws;
        for (const auto& p : project.patterns)
            for (const auto& e : p.controlEvents)
                if (e.id.isMixer() && e.id.track() == 2 && e.id.slot() == 0 && e.id.param() == flp::ControlId::pluginParamBase + 1)
                    raws.push_back (e.value);
        CHECK (raws.size() == 2);
        // the slot's FL value v (the map of LYNX's parameter onto FL's control: these effects take it as it is)
        for (const auto raw : raws)
            CHECK (raw >= range->first && raw <= range->second);

        FlpImportReport ir;
        FlpImportOptions io;
        io.report = &ir;
        io.fileExists = [] (const std::string&) { return true; };
        const auto back = importFlp (project, io);
        CHECK (ir.notReproduced.count (std::string ("Pattern events: value scale not known (") + plugin + ")") == 0);
        const auto* again = formats190yw::laneOf (back, target);
        CHECK (again != nullptr && again->events.size() == 2);
        if (again != nullptr && again->events.size() == 2)
        {
            const auto step = 1.0f / (float) (range->second - range->first);
            CHECK (std::abs (again->events[0].value - 0.25f) <= step && std::abs (again->events[1].value - 0.75f) <= step);
        }
    }
}

TEST (formats190yw_flp_demo_effect_pattern_events_reach_the_effects)
{
    // FL's demos and the user projects of the corpus: none keeps a "value scale not known" line for the effects measured
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    const char* const fixed[] = { "Fruity Compressor", "Fruity Soft Clipper", "Fruity Blood Overdrive", "Fruity Send",
                                  "Fruity Formula Controller", "Fruity X-Y-Z Controller", "EQUO", "Fruity Chorus", "Hyper Chorus",
                                  "Vintage Chorus", "Fruity Stereo Shaper", "Fruity Stereo Enhancer", "Transient Processor",
                                  "Spreader", "Fruity Delay Bank", "Fruity Multiband Compressor", "Fruity Fast Dist",
                                  "Fruity Flangus", "Fruity Flanger", "Fruity Phaser", "Fruity Squeeze", "Pitch Shifter",
                                  "Vintage Phaser" };
    int songs = 0, kept = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator (realFlpDir))
    {
        if (entry.path().extension() != ".flp")
            continue;
        FlpImportReport report;
        FlpImportOptions options;
        options.report = &report;
        try
        {
            std::ifstream in (entry.path(), std::ios::binary);
            const std::vector<std::uint8_t> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
            importFlp (flp::parseProject (bytes), options);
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
    }
    std::printf ("  %d FL projects imported, %d effect lanes without a scale\n", songs, kept);
}

TEST (formats190yw_midi_export_writes_volume_pan_and_their_automation_as_controllers)
{
    // audit G-midiExport f96c3d: a .mid had no CC / pitch bend of the song's automation. FL's MIDI import sets a
    // channel's 0…12800 volume / pan to CC × 100 (REA_rodada167i §1.6): the export writes that law turned round
    using namespace lynx;
    auto song = Song::makeDefault();
    song.mode = PlayMode::pattern;
    song.patterns.resize (1);
    song.currentPattern = 0;
    song.patterns[0].notes.clear();
    song.channels[0].volume = ChannelDef {}.volume;
    song.channels[0].pan = 0.0f;
    Note plain;
    plain.channel = 0;
    song.patterns[0].notes.push_back (plain);
    // FL's defaults: nothing written
    CHECK (exportopts::midiExportControllers (song).count (0) == 0);
    // a level of its own: CC 7 / 10 at the start (10000 / 12800 → 100; half volume → 64; pan hard right → 127)
    song.channels[0].volume = 0.5f;
    song.channels[0].pan = 1.0f;
    {
        const auto c = exportopts::midiExportControllers (song);
        CHECK (c.count (0) == 1);
        if (c.count (0) == 1)
            CHECK (c.at (0) == (std::vector<exportopts::MidiControllerEvent> { { 0, 7, 64, 0 }, { 0, 10, 127, 0 } }));
    }
    // pattern events on the volume: the start value, then each change (one CC per value)
    PatternEvents lane;
    lane.target = { AutomationTargetKind::channelVolume, 0 };
    lane.events = { { 0, 0.25f }, { ppq, 0.25f }, { 2 * ppq, 1.0f } };
    song.patterns[0].events.push_back (lane);
    {
        const auto c = exportopts::midiExportControllers (song);
        CHECK (c.count (0) == 1);
        if (c.count (0) == 1)
            CHECK (c.at (0) == (std::vector<exportopts::MidiControllerEvent> { { 0, 7, 64, 0 }, { 0, 10, 127, 0 }, { 0, 7, 32, 0 }, { 2 * ppq, 7, 127, 0 } }));
    }
    // song mode: an automation clip of the pan, sampled every 1/32 note; nothing listed as left out any more
    song.mode = PlayMode::song;
    song.patterns[0].events.clear();
    song.playlist.clear();
    Clip pc;
    pc.kind = ClipKind::pattern;
    pc.pattern = 0;
    pc.start = 0;
    pc.length = 4 * ppq;
    song.playlist.push_back (pc);
    Automation a;
    a.target = { AutomationTargetKind::channelPan, 0 };
    a.points = { { 0, 0.0f }, { 4 * ppq, 1.0f } };
    song.automations.push_back (a);
    Clip ac;
    ac.kind = ClipKind::automation;
    ac.automation = (int) song.automations.size() - 1;
    ac.start = 0;
    ac.length = 4 * ppq;
    ac.track = 1;
    song.playlist.push_back (ac);
    const auto c = exportopts::midiExportControllers (song);
    int pans = 0, last = -1;
    bool rising = true;
    if (c.count (0) == 1)
        for (const auto& e : c.at (0))
            if (e.cc == 10 && e.tick > 0)
            {
                ++pans;
                rising = rising && e.value > last;
                last = e.value;
            }
    CHECK (pans >= 16 && rising && last >= 124);
    for (const auto& l : exportopts::midiExportLosses (song))
        CHECK (l.text.rfind ("Automation clips", 0) != 0);
}

// audit G-alsExport b27041 (clip envelopes): a LYNX rack on a track's insert goes back as Live's Audio Effect Rack, but
// the automation of its macros (the slot's parameters 0…15; Patience's Session clips move 228 macros) was dropped with
// "Automation not exported". Round 190yw writes it on the rack's MacroControls.<k>, 0..1 → Live's 0…127.
TEST (formats190yw_als_rack_macro_automation_goes_back_on_the_macro)
{
    using namespace als190xe;
    const auto envelope = "<AutomationEnvelope Id=\"0\"><EnvelopeTarget>" + v ("PointeeId", "700") + "</EnvelopeTarget><Automation><Events>" + fe (-63072000.0, 0.5012) +
                          fe (4.0, 1.0) + "</Events></Automation></AutomationEnvelope>";
    auto song = load (deviceSet (utility (0.5012, 700), envelope));
    CHECK (song.has_value());
    if (! song)
        return;
    int insert = -1;
    for (std::size_t m = 0; m < song->mixer.size(); ++m)
        for (const auto& fx : song->mixer[m].effects)
            if (fx.kind == lynx::EffectKind::utility)
                insert = (int) m;
    CHECK (insert > 0);
    if (insert <= 0)
        return;
    auto& fx = song->mixer[(std::size_t) insert].effects;
    fx.push_back (lynx::rack::makeRackSlot (lynx::RackDoc::Kind::audioEffect));
    if (const auto* r = lynx::rack::rackOf (fx.back().patcher); r != nullptr && r->chains.empty())
        lynx::rack::addChain (fx.back().patcher);
    lynx::Automation a;
    a.target = { lynx::AutomationTargetKind::effectParam, insert, (int) fx.size() - 1, 2 };
    a.points = { { 0, 0.0f }, { 4 * lynx::ppq, 1.0f } };
    song->automations.push_back (a);
    lynx::Clip clip;
    clip.kind = lynx::ClipKind::automation;
    clip.automation = (int) song->automations.size() - 1;
    clip.start = 0;
    clip.length = 4 * lynx::ppq;
    clip.track = 5;
    song->playlist.push_back (clip);
    const auto out = lynx::exportAls (*song);
    for (const auto& n : out.notes)
        CHECK (n.find ("Automation not exported") == std::string::npos);
    lynx::xml::Document doc;
    CHECK (doc.parse (out.xml));
    std::string macro;
    for (const auto& t : doc.root().path ("LiveSet/Tracks").children())
        for (const auto& d : t.path ("DeviceChain/DeviceChain/Devices").children ("AudioEffectGroupDevice"))
            macro = d.path ("MacroControls.2/AutomationTarget").attr ("Id");
    CHECK (! macro.empty());
    bool found = false;
    for (const auto& t : doc.root().path ("LiveSet/Tracks").children())
        for (const auto& e : t.path ("AutomationEnvelopes/Envelopes").children ("AutomationEnvelope"))
            if (! macro.empty() && e.value ("EnvelopeTarget/PointeeId") == macro)
            {
                const auto events = e.path ("Automation/Events").children();
                found = events.size() >= 2 && std::abs (std::stod (events.back().attr ("Value")) - 127.0) < 0.01;
            }
    CHECK (found);
    // read again: the macro's automation comes back on the rack's parameter 2
    const auto back = als190ug::load (out.xml);
    bool lane = false;
    if (back)
        for (const auto& au : back->automations)
            lane = lane || (au.target.kind == lynx::AutomationTargetKind::effectParam && au.target.param == 2 && ! au.points.empty());
    CHECK (lane);
}

// audit G-flm f7b2b9 (Knock Me Out 41 → 32 tracks on the .flm round trip): an insert nothing plays into (an empty FLM
// track as the .flm import makes it) goes out as an FLM audio track without clips, its effects kept; a rack's stage insert
// ("(rack part N)", not routed to the Master) does not
TEST (formats190yw_flm_export_keeps_empty_tracks)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    while (song.mixer.size() < 6)
        song.mixer.push_back ({});
    for (auto& c : song.channels)
        c.mixerTrack = 1;
    song.mixer[3].name = "Audio 32";
    song.mixer[3].effects.push_back (makeEffectSlot (EffectKind::pocketTapeDelay)); // (FL Studio Mobile's own Tape Delay)
    song.mixer[4].name = "Effect 16";
    song.mixer[5].name = "chords (rack part 1)";
    song.mixer[5].toMaster = false;
    song.mixer[5].effects.push_back (makeEffectSlot (EffectKind::delay));
    const auto out = exportFlm (song, {});
    CHECK (out.ok);
    const auto p = flm::parse (out.bytes);
    CHECK (p.has_value());
    if (! p)
        return;
    std::set<std::string> names;
    for (const auto& c : p->channels)
        names.insert (c.name);
    CHECK (names.count ("Audio 32") == 1 && names.count ("Effect 16") == 1 && names.count ("chords (rack part 1)") == 0);
    for (const auto& l : out.lost)
        CHECK (l.text.find ("nothing plays into") == std::string::npos || l.detail.find ("Audio 32") == std::string::npos);
    // read again: the tracks come back as inserts of their own, "Audio 32" with its delay
    const auto back = importFlm (out.bytes);
    CHECK (back.has_value());
    if (back)
    {
        bool audio = false, effect = false;
        for (const auto& m : back->mixer)
        {
            audio = audio || (m.name == "Audio 32" && m.effects.size() == 1);
            effect = effect || m.name == "Effect 16";
        }
        CHECK (audio && effect);
    }
}
