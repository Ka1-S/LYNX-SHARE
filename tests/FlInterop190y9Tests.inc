// Round 190y9 (0.1.35, FL interop part 2).
//   - Fruity Squeeze, Vintage Phaser, Pitch Shifter and LuxeVerb get .flp writers, the exact inverse of the import's
//     readers, in the layout FL 2026 saves (version word, size; LuxeVerb version 9 as FL's Default preset); FL's own
//     Default presets are written back byte for byte, every FL preset of the four comes back with the same controls;
//   - their automation goes out on FL's parameter (Squeeze: FL's value over Steps' 1…32768; Vintage Phaser: VST indices
//     22 / 23 on the core's slots the other way round) and comes back on the same LYNX parameter;
//   - BooBass's three knobs are FL's parameters 0 / 1 / 2: a LYNX clip on them goes out linked and comes back;
//   - Blood Overdrive's knob texts are FL's (raw / 10000 with four decimals, Post gain one less);
//   - MIDI and DAWproject exports write the Channel rack's loops out as notes (channelloops::expandSong), as .flp / .als.
#include <filesystem>
#include <fstream>

#include "core/ChannelLoops.h"
#include "core/DawProject.h"
#include "core/ExportOptions.h"
#include "core/FlEffects.h"
#include "core/FlpExport.h"
#include "core/FlpImport.h"
#include "core/FlStateWrite.h"
#include "core/FruityBasicFx.h"
#include "core/LuxeVerb.h"
#include "core/PitchShifterFl.h"
#include "core/VintagePhaser.h"
#include "flp/Flp.h"

namespace c190y9
{
// the 0xD5 states (FL's plugin state) of an .fst / .flp file, in order
std::vector<std::vector<std::uint8_t>> pluginStates (const std::string& path)
{
    std::vector<std::vector<std::uint8_t>> out;
    std::ifstream in (path, std::ios::binary);
    const std::vector<std::uint8_t> b ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    if (b.size() < 22 || std::memcmp (b.data(), "FLhd", 4) != 0)
        return out;
    std::uint32_t header = 0;
    std::memcpy (&header, b.data() + 4, 4);
    std::size_t p = 8 + header + 8;
    while (p < b.size())
    {
        const auto e = b[p++];
        if (e < 64) { p += 1; continue; }
        if (e < 128) { p += 2; continue; }
        if (e < 192) { p += 4; continue; }
        std::size_t n = 0;
        for (int shift = 0; p < b.size(); shift += 7)
        {
            const auto c = b[p++];
            n |= (std::size_t) (c & 0x7f) << shift;
            if (! (c & 0x80))
                break;
        }
        if (p + n > b.size())
            break;
        if (e == 213)
            out.emplace_back (b.begin() + (std::ptrdiff_t) p, b.begin() + (std::ptrdiff_t) (p + n));
        p += n;
    }
    return out;
}

const char* presetFolder()
{
    static std::string folder = [] {
        std::string root = "/mnt/c/Program Files/Image-Line/FL Studio 2026";
        if (const char* env = std::getenv ("LYNX_FL_INSTALL"))
            root = env;
        return root + "/Data/Patches/Plugin presets/Effects/";
    }();
    return folder.c_str();
}

const lynx::EffectKind kinds[] { lynx::EffectKind::squeeze, lynx::EffectKind::vintagePhaser, lynx::EffectKind::flPitchShifter,
                                 lynx::EffectKind::luxeVerb };
} // namespace c190y9

TEST (flinterop190y9_layouts_match_fl_2026)
{
    using namespace lynx;
    struct Expect { EffectKind kind; const char* plugin; std::size_t size; int version; };
    const Expect expect[] { { EffectKind::squeeze, "Fruity Squeeze", 52, 0 },
                            { EffectKind::vintagePhaser, "Vintage Phaser", 149, 3 },
                            { EffectKind::flPitchShifter, "Pitch Shifter", 75, 7 },
                            { EffectKind::luxeVerb, "LuxeVerb", 211, 9 } };
    for (const auto& e : expect)
    {
        auto slot = makeEffectSlot (e.kind);
        const auto w = flpexport::freshNativeState (slot);
        CHECK (w && w->first == e.plugin && w->second.size() == e.size);
        if (! w || w->second.size() < 4)
            continue;
        int v = -1;
        std::memcpy (&v, w->second.data(), 4);
        CHECK (v == e.version);
        flpexport::Options options;
        CHECK (flpexport::effectExportable (slot, options));
        CHECK (std::find (flpexport::freshNativeKinds().begin(), flpexport::freshNativeKinds().end(), e.kind) != flpexport::freshNativeKinds().end());
    }
    // LuxeVerb with LYNX's own Space engine on: FL's LuxeVerb can't hold it, the insert is rendered
    auto lux = makeEffectSlot (EffectKind::luxeVerb);
    lux.params[(std::size_t) luxeVerbSpaceFirst] = 1.0f;
    CHECK (! flpexport::freshNativeState (lux).has_value());
}

// FL's own presets (the installation's Data folder): every preset of the four plugins comes back with the same controls,
// and with FL's bytes but for the editor-only ones FL's Default has otherwise (LuxeVerb's display switches, the Pitch
// Shifter's spectrum speed) and for values the reader takes the same way: some of Image-Line's presets hold values
// outside a control's range (Vintage Phaser: Manual freq. 0 below 125, Mix 3000 above 100…; LuxeVerb: feed-forward
// amount 1 = 1719 above 1000), which the reader clamps as the controls do, and LuxeVerb's two feed-forward sync bytes are
// 0xB3 0x42 in every version-9 preset (flags: non-zero = on; LYNX writes 1). Each Default.fst comes back so too.
TEST (flinterop190y9_fl_presets_write_back)
{
    using namespace lynx;
    namespace fs = std::filesystem;
    if (! fs::is_directory (c190y9::presetFolder()))
    {
        std::printf ("  (no FL presets here: skipped)\n");
        return;
    }
    struct Plugin { const char* folder; const char* name; };
    const Plugin plugins[] { { "Fruity Squeeze", "Fruity Squeeze" }, { "Vintage Phaser", "Vintage Phaser" },
                             { "Pitch Shifter", "Pitch Shifter" }, { "LuxeVerb", "LuxeVerb" } };
    int presets = 0, sameBytes = 0;
    for (const auto& pl : plugins)
    {
        const auto folder = std::string (c190y9::presetFolder()) + pl.folder;
        if (! fs::is_directory (folder))
            continue;
        for (const auto& f : fs::recursive_directory_iterator (folder))
        {
            if (f.path().extension() != ".fst")
                continue;
            for (const auto& state : c190y9::pluginStates (f.path().string()))
            {
                const auto slot = effectFromFl (pl.name, state, 120.0);
                CHECK (slot.has_value());
                if (! slot)
                    continue;
                const auto w = flpexport::freshNativeState (*slot);
                CHECK (w.has_value() && w->first == pl.name);
                if (! w)
                    continue;
                ++presets;
                // the same controls back from the written state
                const auto again = effectFromFl (pl.name, w->second, 120.0);
                CHECK (again && again->params == slot->params);
                // the bytes: FL's own where FL wrote the same version; editor-only bytes may differ from FL's Default
                auto mine = w->second, fl = state;
                const auto isDefault = f.path().filename() == "Default.fst";
                CHECK (! isDefault || mine.size() == fl.size());
                if (mine.size() == fl.size())
                {
                    if (std::string (pl.name) == "LuxeVerb")
                        for (const std::size_t at : { 4, 5, 6, 7, 10, 11, 12 }) // (side-chain input, display switches)
                            mine[at] = fl[at] = 0;
                    if (std::string (pl.name) == "Pitch Shifter")
                        for (std::size_t at = 69; at < 75; ++at) // (spectrum speed, display bytes)
                            mine[at] = fl[at] = 0;
                    // a field that differs is fine when the reader takes FL's value and LYNX's the same way
                    const std::size_t base = std::string (pl.name) == "LuxeVerb" ? 13 : 4;
                    std::string at;
                    bool same = true, outOfRange = false;
                    for (std::size_t i = 0; i < mine.size(); ++i)
                    {
                        if (mine[i] == fl[i])
                            continue;
                        const auto field = i < base ? i : base + 4 * ((i - base) / 4);
                        const auto end = std::min (field + (i < base ? 1 : 4), mine.size());
                        auto patched = state;
                        for (auto j = field; j < end; ++j)
                            patched[j] = w->second[j];
                        const auto a = effectFromFl (pl.name, patched, 120.0);
                        if (a && a->params == slot->params)
                            outOfRange = true;
                        else
                        {
                            same = false;
                            at += " @" + std::to_string (i) + " " + std::to_string (mine[i]) + "/" + std::to_string (fl[i]);
                        }
                        i = end - 1;
                    }
                    if (same && ! outOfRange)
                        ++sameBytes;
                    if (! same)
                        std::printf ("  %s: bytes differ (mine/FL's):%s\n", f.path().filename().string().c_str(), at.c_str());
                    CHECK (same);
                }
            }
        }
    }
    std::printf ("  FL presets written back: %d (%d of FL's own version byte for byte but the editor bytes)\n", presets, sameBytes);
    CHECK (presets >= 100);
}

// The automation of each goes out on FL's parameter and comes back on the same LYNX parameter (LYNX -> .flp -> LYNX), the
// value through FL's range: Squeeze's Steps (FL 1…32768), Vintage Phaser's VST 22 / 23 (Noise / Mono input swapped)
TEST (flinterop190y9_automation_round_trip)
{
    using namespace lynx;
    // the maps themselves
    {
        const auto steps = effectParamFromFl ("Fruity Squeeze", 2);
        CHECK (steps && steps->param == 2 && std::abs (steps->convert (0.0f) - 1.0f / 32768.0f) < 1.0e-7f && steps->convert (1.0f) == 1.0f);
        const auto gain = effectParamFromFl ("Fruity Squeeze", 0);
        CHECK (gain && gain->param == 0 && gain->convert (0.3f) == 0.3f);
        CHECK (! effectParamFromFl ("Fruity Squeeze", 12));
        const auto v22 = effectParamFromFl ("Vintage Phaser", 22), v23 = effectParamFromFl ("Vintage Phaser", 23), v21 = effectParamFromFl ("Vintage Phaser", 21);
        CHECK (v22 && v22->param == 23 && v23 && v23->param == 22 && v21 && v21->param == 21);
        CHECK (! effectParamFromFl ("Vintage Phaser", 36));
    }
    struct Ride { EffectKind kind; int param; int flParam; };
    const Ride rides[] { { EffectKind::squeeze, 0, 0 }, { EffectKind::squeeze, 2, 2 }, { EffectKind::vintagePhaser, 21, 21 },
                         { EffectKind::vintagePhaser, 22, 23 }, { EffectKind::vintagePhaser, 23, 22 }, { EffectKind::flPitchShifter, 3, 3 },
                         { EffectKind::luxeVerb, 32, 32 }, { EffectKind::luxeVerb, 0, 0 } };
    for (const auto& r : rides)
    {
        auto s = Song::makeDefault();
        s.channels.clear();
        s.patterns[0].notes.clear();
        s.playlist.clear();
        s.automations.clear();
        s.mixer = Song::defaultMixer (2);
        auto slot = makeEffectSlot (r.kind);
        slot.params[0] = 0.6f; // (edited: no FL origin either way)
        s.mixer[1].effects.push_back (slot);
        const auto a = prefx::appendAutomationClip (s, { AutomationTargetKind::effectParam, 1, 0, r.param }, "ride", 0.25f, false, 0);
        s.automations[(std::size_t) a].points[1].value = 0.75f;
        flpexport::Options options;
        flpexport::Report report;
        const auto project = flp::parseProject (flpexport::exportFlp (s, options, report));
        CHECK (report.rendered.empty() && report.dropped.empty());
        for (const auto& d : report.dropped)
            std::printf ("  %s: dropped: %s\n", effectInfo (r.kind).name, d.c_str());
        // the clip names FL's parameter
        bool linked = false;
        for (const auto& l : project.automationLinks)
            linked = linked || (l.target.isMixer() && l.target.track() == 1 && l.target.slot() == 0 && l.target.param() == flp::ControlId::pluginParamBase + r.flParam);
        CHECK (linked);
        FlpImportOptions io;
        io.fileExists = [] (const std::string&) { return true; };
        const auto back = importFlp (project, io);
        bool clip = false;
        for (const auto& b : back.automations)
            if (b.target.kind == AutomationTargetKind::effectParam && b.target.index == 1 && b.target.slot == 0 && b.target.param == r.param && b.points.size() >= 2)
                clip = std::abs (b.points.front().value - 0.25f) < 0.01f && std::abs (b.points.back().value - 0.75f) < 0.01f;
        if (! clip)
            std::printf ("  %s param %d: the clip did not come back\n", effectInfo (r.kind).name, r.param);
        CHECK (clip);
    }
}

// BooBass: a LYNX clip on a knob (Bass / Mid / Treble = LYNX's channel parameters 0 / 1 / 2) goes out on FL's plugin
// parameter 0 / 1 / 2 and comes back on the same knob; a clip on anything else is still left out
TEST (flinterop190y9_boobass_knob_automation)
{
    using namespace lynx;
    for (int knob = 0; knob < 3; ++knob)
    {
        auto s = Song::makeDefault();
        s.channels.clear();
        s.playlist.clear();
        s.automations.clear();
        ChannelDef bass;
        bass.name = "Bass";
        bass.instrument = InstrumentKind::boobass;
        bass.modelParams = { 20000.0f, 50000.0f, 10000.0f };
        s.channels.push_back (bass);
        const auto a = prefx::appendAutomationClip (s, { AutomationTargetKind::channelParam, 0, 0, knob }, "knob ride", 0.25f, false, 0);
        s.automations[(std::size_t) a].points[1].value = 0.75f;
        flpexport::Options options;
        flpexport::Report report;
        const auto project = flp::parseProject (flpexport::exportFlp (s, options, report));
        CHECK (report.dropped.empty());
        for (const auto& d : report.dropped)
            std::printf ("  dropped: %s\n", d.c_str());
        bool linked = false;
        for (const auto& l : project.automationLinks)
            linked = linked || (l.target.isChannel() && l.target.channel() == 0 && l.target.param() == flp::ControlId::pluginParamBase + knob);
        CHECK (linked);
        FlpImportOptions io;
        const auto back = importFlp (project, io);
        bool clip = false;
        for (const auto& b : back.automations)
            if (b.target.kind == AutomationTargetKind::channelParam && b.target.index == 0 && b.target.param == knob && b.points.size() >= 2)
                clip = std::abs (b.points.front().value - 0.25f) < 0.01f && std::abs (b.points.back().value - 0.75f) < 0.01f;
        CHECK (clip);
    }
}

// FL's hint text for Blood Overdrive's knobs (FL 2026, round 190y5 raw/b_blood: "Pre band: 0.8813", "Post gain: -0.6932")
TEST (flinterop190y9_blood_overdrive_texts_are_fl_s)
{
    using namespace lynx;
    CHECK (flbasic::bloodOverdriveParamText (5, 0.3068f) == "-0.6932");
    CHECK (flbasic::bloodOverdriveParamText (5, 1.0f) == "0.0000");
    CHECK (flbasic::bloodOverdriveParamText (5, 0.0f) == "-1.0000");
    CHECK (flbasic::bloodOverdriveParamText (0, 0.8813f) == "0.8813");
    CHECK (flbasic::bloodOverdriveParamText (1, 0.2544f) == "0.2544");
    CHECK (flbasic::bloodOverdriveParamText (2, 0.0331f) == "0.0331");
    CHECK (flbasic::bloodOverdriveParamText (4, 0.7164f) == "0.7164");
    CHECK (flbasic::bloodOverdriveParamText (3, 1.0f) == "On");
    CHECK (formatEffectParam (EffectKind::fruityBloodOverdrive, 5, 0.3068f, 120.0, makeEffectSlot (EffectKind::fruityBloodOverdrive).params) == "-0.6932");
}

namespace c190y9
{
// a one-bar pattern: channel 0 hits steps 0 and 1 and loops every 4 steps (plays at 0, 1, 4, 5, 8, 9, 12, 13), channel 1
// hits step 0 and does not loop
lynx::Song loopingSong (bool songMode)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.channels.resize (2);
    s.channels[0].name = "Kick";
    s.channels[1].name = "Hat";
    s.playlist.clear();
    s.automations.clear();
    auto& p = s.patterns[0];
    p.notes.clear();
    p.lengthTicks = 16 * ticksPerStep;
    for (const auto [channel, step] : { std::pair { 0, 0 }, std::pair { 0, 1 }, std::pair { 1, 0 } })
    {
        Note n;
        n.channel = channel;
        n.start = step * ticksPerStep;
        n.length = ticksPerStep;
        n.key = 60;
        n.velocity = 0.8f;
        p.notes.push_back (n);
    }
    p.sortNotes();
    p.loopOn = true;
    p.loopMode = RackLoopMode::advanced;
    channelloops::setSetting (p, 0, 4);
    s.currentPattern = 0;
    s.mode = songMode ? PlayMode::song : PlayMode::pattern;
    if (songMode)
    {
        Clip c;
        c.pattern = 0;
        c.track = 0;
        c.start = 4 * ppq; // (bar 2)
        c.length = 4 * ppq;
        s.playlist.push_back (c);
    }
    return s;
}

std::vector<std::int64_t> startsOf (const std::vector<lynx::Note>& notes, int channel)
{
    std::vector<std::int64_t> out;
    for (const auto& n : notes)
        if (n.channel == channel)
            out.push_back (n.start);
    std::sort (out.begin(), out.end());
    return out;
}
} // namespace c190y9

TEST (flinterop190y9_midi_export_writes_rack_loops_out)
{
    using namespace lynx;
    constexpr std::int64_t st = ticksPerStep;
    for (const bool songMode : { false, true })
    {
        const auto s = c190y9::loopingSong (songMode);
        const auto notes = exportopts::midiExportNotes (s);
        const std::int64_t at = songMode ? 4 * ppq : 0;
        CHECK ((c190y9::startsOf (notes, 0) == std::vector<std::int64_t> { at, at + st, at + 4 * st, at + 5 * st, at + 8 * st, at + 9 * st, at + 12 * st, at + 13 * st }));
        CHECK ((c190y9::startsOf (notes, 1) == std::vector<std::int64_t> { at }));
        // looping off: the notes as they are
        auto off = s;
        off.patterns[0].loopOn = false;
        CHECK (c190y9::startsOf (exportopts::midiExportNotes (off), 0).size() == 2);
    }
    // the song itself is untouched
    const auto s = c190y9::loopingSong (true);
    exportopts::midiExportNotes (s);
    CHECK (s.patterns[0].notes.size() == 3 && s.patterns[0].loopOn);
}

TEST (flinterop190y9_dawproject_export_writes_rack_loops_out)
{
    using namespace lynx;
    const auto count = [] (const std::string& xml, const std::string& what) {
        int n = 0;
        for (auto at = xml.find (what); at != std::string::npos; at = xml.find (what, at + 1))
            ++n;
        return n;
    };
    const auto s = c190y9::loopingSong (true);
    const auto looped = exportDawProject (s);
    auto off = s;
    off.patterns[0].loopOn = false;
    const auto plain = exportDawProject (off);
    // 8 + 1 notes with the loop written out, 2 + 1 without
    CHECK (count (plain.projectXml, "<Note ") == 3);
    CHECK (count (looped.projectXml, "<Note ") == 9);
    CHECK (std::any_of (looped.notes.begin(), looped.notes.end(), [] (const std::string& n) { return n.rfind ("Channel rack loops", 0) == 0; }));
    CHECK (std::none_of (plain.notes.begin(), plain.notes.end(), [] (const std::string& n) { return n.rfind ("Channel rack loops", 0) == 0; }));
    // and back: the notes where they play
    const auto back = importDawProject (looped.bytes);
    CHECK (back.has_value());
    if (back)
    {
        std::size_t notes = 0;
        for (const auto& p : back->patterns)
            notes += p.notes.size();
        CHECK (notes == 9);
    }
}

// Round 190y9 evidence (not a check): LYNX_190Y9_WRITE_FLP=<folder> writes the files FL 2026 opens and renders: per new
// writer a 3x Osc chord (struck every beat) into insert 1, the effect there with settings away from its defaults and a
// clip riding one knob 0.25 -> 0.75; "all_new.flp" the four on inserts 1..4 (the GUI check), "boobass_ride.flp" a
// BooBass LYNX made with its Bass knob ridden 0.25 -> 0.75, "shift_probe2.flp" the wheel probe (pattern, audio and
// automation clips, shortened at both ends on tracks 1..3 and whole on tracks 5..7). Each file's settings go to <name>.txt.
TEST (flinterop190y9_write_corpus)
{
    using namespace lynx;
    const auto* dir = std::getenv ("LYNX_190Y9_WRITE_FLP");
    if (dir == nullptr)
        return;
    namespace fs = std::filesystem;
    fs::create_directories (dir);
    auto base = [] (int inserts) {
        auto s = Song::makeDefault();
        s.bpm = 120.0;
        s.mode = PlayMode::song;
        s.channels.clear();
        s.playlist.clear();
        s.automations.clear();
        s.mixer = Song::defaultMixer (inserts + 1);
        ChannelDef osc;
        osc.name = "Source";
        osc.instrument = InstrumentKind::threeosc;
        osc.mixerTrack = 1;
        s.channels.push_back (osc);
        auto& p = s.patterns[0];
        p.notes.clear();
        for (int beat = 0; beat < 16; ++beat)
            for (const auto key : { 48, 55, 60, 64 })
            {
                Note n;
                n.start = beat * ppq;
                n.length = ppq / 2;
                n.channel = 0;
                n.key = key;
                n.velocity = 0.8f;
                p.notes.push_back (n);
            }
        p.sortNotes();
        Clip c;
        c.pattern = 0;
        c.track = 0;
        c.start = 0;
        c.length = ppq * 16;
        s.playlist.push_back (c);
        s.loopStart = 0;
        s.loopEnd = ppq * 16;
        return s;
    };
    auto hex = [] (const std::vector<std::uint8_t>& d) {
        std::string out;
        char b[4];
        for (const auto x : d)
        {
            std::snprintf (b, sizeof b, "%02x", x);
            out += b;
        }
        return out;
    };
    auto write = [&] (const Song& s, const std::string& name, const std::string& notes) {
        flpexport::Options options;
        flpexport::Report report;
        const auto bytes = flpexport::exportFlp (s, options, report);
        std::ofstream ((fs::path (dir) / (name + ".flp")).string(), std::ios::binary).write ((const char*) bytes.data(), (std::streamsize) bytes.size());
        std::ofstream txt ((fs::path (dir) / (name + ".txt")).string());
        txt << notes;
        for (const auto& r : report.rendered)
            txt << "rendered: " << r << "\n";
        for (const auto& r : report.dropped)
            txt << "dropped: " << r << "\n";
        CHECK (report.rendered.empty() && report.dropped.empty());
    };
    // each effect: a few settings away from FL's new instance, and the knob the clip rides (a level, so the ride shows in
    // the rendered levels)
    struct Setting { EffectKind kind; std::vector<std::pair<int, float>> values; int ride; };
    const Setting settings[] {
        { EffectKind::squeeze, { { 0, 0.85f }, { 1, 0.8f }, { 2, 0.3f }, { 3, 1.0f }, { 4, 0.0f }, { 5, 0.6f }, { 6, 0.55f } }, 0 },
        { EffectKind::vintagePhaser, { { 2, 0.75f }, { 6, 0.3f }, { 21, 0.7f } }, 21 },
        { EffectKind::flPitchShifter, { { 0, 0.5f + 7.0f / 24.0f }, { 3, 0.6f } }, 3 },
        { EffectKind::luxeVerb, { { 4, 0.45f }, { 9, 0.6f }, { 33, 0.6f }, { 7, 0.4f } }, 32 },
    };
    auto all = base (4);
    std::string allNotes;
    int insert = 0;
    for (const auto& st : settings)
    {
        auto slot = makeEffectSlot (st.kind);
        for (const auto& [k, v] : st.values)
            slot.params[(std::size_t) k] = v;
        if (const auto w = flpexport::freshNativeState (slot)) // (FL's own values: read back once)
            if (const auto q = effectFromFl (w->first, w->second, 120.0))
                slot.params = q->params;
        const auto w = flpexport::freshNativeState (slot);
        CHECK (w.has_value());
        if (! w)
            continue;
        const auto& plugin = w->first;
        std::string notes = plugin + "\n";
        const auto shown = std::min (effectInfo (slot.kind).params.size(), slot.params.size());
        for (std::size_t k = 0; k < shown; ++k)
            notes += "  " + std::to_string (k) + " " + std::string (effectInfo (slot.kind).params[k].name) + " = "
                     + formatEffectParam (slot.kind, (int) k, slot.params[k], 120.0, slot.params) + "\n";
        notes += "  state " + hex (w->second) + "\n";
        notes += "  automation: " + std::string (effectInfo (slot.kind).params[(std::size_t) st.ride].name) + " 0.25 -> 0.75\n";
        auto one = base (2);
        one.mixer[1].effects.push_back (slot);
        const auto a = prefx::appendAutomationClip (one, { AutomationTargetKind::effectParam, 1, 0, st.ride }, plugin + " ride", 0.25f, false, 0);
        one.automations[(std::size_t) a].points[1].value = 0.75f;
        auto name = plugin;
        std::replace (name.begin(), name.end(), ' ', '_');
        write (one, "fx_" + name, notes);
        ++insert;
        all.mixer[(std::size_t) insert].effects.push_back (slot);
        all.mixer[(std::size_t) insert].name = plugin;
        const auto b = prefx::appendAutomationClip (all, { AutomationTargetKind::effectParam, insert, 0, st.ride }, plugin + " ride", 0.25f, false, 0);
        all.automations[(std::size_t) b].points[1].value = 0.75f;
        allNotes += "insert " + std::to_string (insert) + ": " + notes;
    }
    write (all, "all_new", allNotes);
    write (base (2), "dry", "the source alone (no effect)\n");
    {
        auto bass = base (1);
        bass.channels[0].instrument = InstrumentKind::boobass;
        bass.channels[0].name = "BooBass";
        bass.channels[0].modelParams = { 32767.0f, 32767.0f, 32767.0f };
        for (auto& n : bass.patterns[0].notes)
            n.key -= 24;
        const auto a = prefx::appendAutomationClip (bass, { AutomationTargetKind::channelParam, 0, 0, 0 }, "BooBass Bass ride", 0.25f, false, 0);
        bass.automations[(std::size_t) a].points[1].value = 0.75f;
        write (bass, "boobass_ride", "BooBass (LYNX-made), knobs 32767; its Bass knob (FL parameter 0) ridden 0.25 -> 0.75 (-9 -> -3 dB)\n");
        auto still = bass;
        still.automations.clear();
        still.playlist.erase (std::remove_if (still.playlist.begin(), still.playlist.end(), [] (const Clip& c) { return c.kind == ClipKind::automation; }),
                              still.playlist.end());
        write (still, "boobass_still", "BooBass (LYNX-made), knobs 32767, no automation\n");
    }
    // the wheel probe: a pattern clip (notes at beats 1, 2, 2.5 and 4 of a 4-beat pattern), an audio clip of FL's DL
    // Breaker loop and an automation ramp; on tracks 1..3 each starts at bar 3 shortened by a beat at both ends (content
    // offset one beat, two beats long), on tracks 5..7 the same clips whole
    {
        auto probe = base (2);
        auto& notes = probe.patterns[0].notes;
        notes.clear();
        for (const auto at : { 0, ppq, ppq + ppq / 2, ppq * 3 })
        {
            Note n;
            n.start = at;
            n.length = ppq / 4;
            n.channel = 0;
            n.key = 60;
            n.velocity = 0.8f;
            notes.push_back (n);
        }
        probe.patterns[0].sortNotes();
        probe.playlist.clear();
        ChannelDef loop;
        loop.name = "Loop";
        loop.instrument = InstrumentKind::audioClip;
        loop.samplePath = "C:\\Program Files\\Image-Line\\FL Studio 2026\\Data\\Patches\\Packs\\Loops\\DL Breaker.wav";
        loop.mixerTrack = 2;
        probe.channels.push_back (loop);
        for (const bool shortened : { true, false })
        {
            const int row = shortened ? 0 : 4;
            const std::int64_t start = 8 * ppq, offset = shortened ? ppq : 0, length = shortened ? 2 * ppq : 4 * ppq;
            Clip pc;
            pc.pattern = 0;
            pc.track = row;
            pc.start = start;
            pc.offset = offset;
            pc.length = length;
            probe.playlist.push_back (pc);
            Clip ac;
            ac.kind = ClipKind::audio;
            ac.channel = 1;
            ac.track = row + 1;
            ac.start = start;
            ac.offset = offset;
            ac.length = length;
            probe.playlist.push_back (ac);
            const auto r = prefx::appendAutomationClip (probe, { AutomationTargetKind::mixerVolume, 1, 0, 0 }, shortened ? "Ramp short" : "Ramp", 0.0f, false, 0);
            probe.automations[(std::size_t) r].points[1].value = 1.0f;
            for (auto& c : probe.playlist)
                if (c.kind == ClipKind::automation && c.automation == r)
                {
                    c.track = row + 2;
                    c.start = start;
                    c.offset = offset;
                    c.length = length;
                }
        }
        write (probe, "shift_probe2", "wheel probe: tracks 1-3 pattern / audio / automation clips at bar 3, content offset 1 beat, 2 beats long; "
                                      "tracks 5-7 the same clips whole (4 beats)\n");
    }
}
