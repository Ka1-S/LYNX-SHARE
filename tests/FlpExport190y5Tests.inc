// Round 190y5 (0.1.35, FL interop quality): every FL-native effect LYNX runs as FL's exact engine is exported to .flp as
// FL's own plugin with its settings (core/FlStateWrite.h, flpexport::freshNativeState) and its automation clips linked to
// FL's parameter, instead of being rendered into its insert with the clips left out.
//   - each writer is the inverse of the import's reader: a new slot, and slots with every control at its minimum,
//     maximum and in between, come back from the reader with the same parameters, and writing them again gives the same
//     bytes (FL's layout: version word, size);
//   - a slot holding LYNX-only hidden settings (Low Lifter's bass law) is not written as the FL plugin;
//   - the whole song round trip LYNX -> .flp -> LYNX: one insert per kind, a clip on an automatable parameter of each:
//     nothing rendered or dropped, every plugin by FL's name, every kind, setting and clip back.
#include "core/FlEffects.h"
#include "core/FlpExport.h"
#include "core/FlpImport.h"
#include "core/FlStateWrite.h"
#include "core/LuxeVerb.h"
#include "flp/Flp.h"

namespace c190y5
{
std::size_t named (lynx::EffectKind k)
{
    // (the Stereo Shaper's last, "Difference", is LYNX's own: not in FL's plugin; so is LuxeVerb's Space engine, after
    // FL's 53 values - round 190y9: a LuxeVerb with the Space engine on is rendered, not written as FL's plugin)
    if (k == lynx::EffectKind::luxeVerb)
        return (std::size_t) lynx::luxeVerbParamCount;
    return std::min (lynx::effectInfo (k).params.size(), lynx::EffectParams {}.size()) - (k == lynx::EffectKind::stereoShaper ? 1 : 0);
}

// the parameters as FL's controls hold them: written once and read back (the reader's own quantisation)
std::optional<lynx::EffectSlot> readBack (const std::pair<std::string, std::vector<std::uint8_t>>& w)
{
    return lynx::effectFromFl (w.first, w.second, 120.0);
}

// the first LYNX parameter an FL automation of the plugin lands on (FlEffects' effectParamFromFl), −1 = none
int automatable (const std::string& plugin)
{
    for (int k = 0; k < 64; ++k)
        if (const auto map = lynx::effectParamFromFl (plugin, k))
            return map->param;
    return -1;
}
} // namespace c190y5

TEST (flpexport190y5_every_writer_inverts_the_reader)
{
    using namespace lynx;
    const auto kinds = flpexport::freshNativeKinds();
    CHECK (kinds.size() >= 35);
    std::uint32_t seed = 190;
    auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return (float) ((seed >> 8) & 0xFFFF) / 65535.0f; };
    for (const auto kind : kinds)
    {
        const auto n = c190y5::named (kind);
        for (int pass = 0; pass < 5; ++pass)
        {
            auto slot = makeEffectSlot (kind);
            if (pass > 0)
                for (std::size_t i = 0; i < n; ++i)
                    slot.params[i] = pass == 1 ? 0.0f : pass == 2 ? 1.0f : next();
            const auto w = flpexport::freshNativeState (slot);
            CHECK (w.has_value());
            if (! w)
            {
                std::printf ("  no writer: %s\n", effectInfo (kind).name);
                continue;
            }
            // FL's name for the kind (the preset browser's list)
            const auto names = flPluginsForEffect (kind);
            CHECK (! names.empty() && names.front() == w->first);
            const auto back = c190y5::readBack (*w);
            CHECK (back && back->kind == kind);
            if (! back || back->kind != kind)
            {
                std::printf ("  %s: the reader refuses the written state (%d bytes)\n", w->first.c_str(), (int) w->second.size());
                continue;
            }
            // the read-back parameters write the same bytes (the layout is stable), and sit within one raw step
            const auto again = flpexport::freshNativeState (*back);
            CHECK (again && again->second == w->second);
            // (a stepped control - a switch, a menu, a whole-number knob - comes back on its step: the writer gives the
            // same bytes for the value read back, so the difference is only the step's rounding)
            const auto sameStep = [&] (std::size_t i) {
                auto moved = slot;
                moved.params[i] = back->params[i];
                const auto m = flpexport::freshNativeState (moved);
                return pass >= 3 && m && m->second == w->second;
            };
            for (std::size_t i = 0; i < n; ++i)
                if (std::abs (back->params[i] - slot.params[i]) > (pass < 3 ? 1.0e-6f : 0.02f) && ! sameStep (i))
                {
                    std::printf ("  %s param %d: %.6f -> %.6f\n", w->first.c_str(), (int) i, (double) slot.params[i], (double) back->params[i]);
                    CHECK (false);
                }
            // a new slot is FL's own new instance: the reader gives the new slot's parameters exactly
            if (pass == 0)
                for (std::size_t i = 0; i < n; ++i)
                    CHECK (std::abs (back->params[i] - slot.params[i]) <= 1.0e-6f);
        }
    }
}

TEST (flpexport190y5_layouts_match_fl_2026)
{
    using namespace lynx;
    // size and version word FL 2026 saves for each plugin [DATA: the installation's presets and demo projects]
    struct Expect
    {
        EffectKind kind;
        std::size_t size;
        int version; // −1: no version word
    };
    const Expect expect[] = {
        { EffectKind::fruityBalance, 8, -1 },          { EffectKind::fruityPanOMatic, 24, -1 },
        { EffectKind::fruitySend, 16, -1 },            { EffectKind::fruityBloodOverdrive, 36, 3 },
        { EffectKind::fruityFastLP, 12, 1 },           { EffectKind::fruityFreeFilter, 21, 2 },
        { EffectKind::fruityFilter, 29, 2 },           { EffectKind::flPhaseInverter, 8, 1 },
        { EffectKind::flCenter, 8, 1 },                { EffectKind::flBassBoost, 12, 1 },
        { EffectKind::fl7BandEq, 32, 1 },              { EffectKind::flDelay1, 28, 1 },
        { EffectKind::fruityLimiter, 169, 7 },         { EffectKind::fruityCompressor, 36, 3 },
        { EffectKind::fruitySoftClipper, 8, -1 },      { EffectKind::fruityDelay2, 32, -1 },
        { EffectKind::fruityDelay3, 108, 1 },          { EffectKind::stereoShaper, 36, 0 },
        { EffectKind::stereoEnhancer, 24, -1 },        { EffectKind::transientProcessor, 49, 1 },
        { EffectKind::spreader, 30, 0x10003 },         { EffectKind::fruityFastDist, 20, -1 },
        { EffectKind::fruityFlangus, 32, -1 },         { EffectKind::fruityFlanger, 52, 1 },
        { EffectKind::fruityPhaser, 40, 1 },           { EffectKind::fruityChorus, 52, 1 },
        { EffectKind::hyperChorus, 52, 2 },            { EffectKind::vintageChorus, 72, 1 },
        { EffectKind::reeverb2, 66, 10001 },           { EffectKind::reeverb1, 44, 1 },
        { EffectKind::emphasizer, 29, 2 },             { EffectKind::flFrequencyShifter, 52, 4 },
        { EffectKind::flLowLifter, 82, 6 },            { EffectKind::fruityMultiband, 124, 0 },
        { EffectKind::flEmphasis, 67, 10 },
    };
    for (const auto& e : expect)
    {
        const auto w = flpexport::freshNativeState (makeEffectSlot (e.kind));
        CHECK (w && w->second.size() == e.size);
        if (w && e.version >= 0 && w->second.size() >= 4)
        {
            int v = 0;
            std::memcpy (&v, w->second.data(), 4);
            CHECK (v == e.version);
        }
    }
    // a new Fruity Delay 3 / Stereo Shaper / Low Lifter writes FL's own new instance byte for byte (FL's Default.fst)
    const std::vector<std::uint8_t> lowLifterTail { 1, 0, 3, 0, 0, 0, 3, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0 };
    const auto ll = flpexport::freshNativeState (makeEffectSlot (EffectKind::flLowLifter));
    CHECK (ll && std::equal (lowLifterTail.begin(), lowLifterTail.end(), ll->second.end() - 18));
}

TEST (flpexport190y5_lynx_only_settings_keep_the_render)
{
    using namespace lynx;
    // Low Lifter with the Waves bass law (hidden, only the MaxxBass translators set it): FL's Low Lifter can't hold it
    auto ll = makeEffectSlot (EffectKind::flLowLifter);
    CHECK (flpexport::freshNativeState (ll).has_value());
    ll.params[(std::size_t) lowlifter::bassLaw] = 1.0f;
    CHECK (! flpexport::freshNativeState (ll).has_value());
    flpexport::Options options;
    CHECK (! flpexport::effectExportable (ll, options));
    // the Stereo Shaper's "Difference" (LYNX's own control) on: rendered, off: FL's plugin
    auto shaper = makeEffectSlot (EffectKind::stereoShaper);
    CHECK (flpexport::freshNativeState (shaper).has_value());
    shaper.params[7] = 1.0f;
    CHECK (! flpexport::freshNativeState (shaper).has_value());
    // LYNX's own effects have no FL writer
    CHECK (! flpexport::freshNativeState (makeEffectSlot (EffectKind::facetEq)));
    CHECK (! flpexport::freshNativeState (makeEffectSlot (EffectKind::compressor)));
}

TEST (flpexport190y5_song_round_trip_lynx_flp_lynx)
{
    using namespace lynx;
    const auto kinds = flpexport::freshNativeKinds();
    auto s = Song::makeDefault();
    s.channels.clear(); // (LYNX's own drum and synth channels have no FL equivalent: left out of this check)
    s.patterns[0].notes.clear();
    s.mixer = Song::defaultMixer ((int) kinds.size() + 1);
    s.playlist.clear();
    s.automations.clear();
    s.loopStart = s.loopEnd = 0;
    std::uint32_t seed = 5;
    auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return (float) ((seed >> 8) & 0xFFFF) / 65535.0f; };
    std::vector<EffectSlot> made;
    std::vector<int> autoParam;
    for (int i = 0; i < (int) kinds.size(); ++i)
    {
        auto slot = makeEffectSlot (kinds[(std::size_t) i]);
        // settings away from the defaults (read back once, so they are FL's own values)
        for (std::size_t k = 0; k < c190y5::named (slot.kind); ++k)
            slot.params[k] = next();
        if (const auto w = flpexport::freshNativeState (slot))
            if (const auto q = c190y5::readBack (*w))
                for (std::size_t k = 0; k < c190y5::named (slot.kind); ++k)
                    slot.params[k] = q->params[k];
        // a send must name an insert that exists (FL's Fruity Send)
        if (slot.kind == EffectKind::fruitySend)
            slot.params[3] = flbasic::sendTrackValue (2);
        s.mixer[(std::size_t) i + 1].effects.push_back (slot);
        made.push_back (slot);
        const auto plugin = flPluginsForEffect (slot.kind).front();
        const auto param = c190y5::automatable (plugin);
        autoParam.push_back (param);
        if (param >= 0)
        {
            const AutomationTarget t { AutomationTargetKind::effectParam, i + 1, 0, param };
            const auto a = prefx::appendAutomationClip (s, t, plugin + " ride", 0.25f, false, 0);
            s.automations[(std::size_t) a].points[1].value = 0.75f;
        }
    }
    flpexport::Options options;
    flpexport::Report report;
    CHECK (flpexport::planRenders (s, options).inserts.empty());
    const auto bytes = flpexport::exportFlp (s, options, report);
    CHECK (report.rendered.empty() && report.dropped.empty());
    for (const auto& d : report.dropped)
        std::printf ("  dropped: %s\n", d.c_str());
    const auto project = flp::parseProject (bytes);
    int plugins = 0;
    for (const auto& m : project.mixer)
        for (const auto& slot : m.slots)
            if (m.index >= 1 && m.index <= (int) kinds.size() && slot.index == 0)
            {
                CHECK (slot.plugin == flPluginsForEffect (kinds[(std::size_t) m.index - 1]).front());
                ++plugins;
            }
    CHECK (plugins == (int) kinds.size());
    FlpImportOptions io;
    io.fileExists = [] (const std::string&) { return true; };
    const auto back = importFlp (project, io);
    for (int i = 0; i < (int) kinds.size(); ++i)
    {
        const auto t = (std::size_t) i + 1;
        const bool here = back.mixer.size() > t && ! back.mixer[t].effects.empty();
        CHECK (here);
        if (! here)
            continue;
        const auto& fx = back.mixer[t].effects[0];
        CHECK (fx.kind == made[(std::size_t) i].kind);
        if (fx.kind != made[(std::size_t) i].kind)
        {
            std::printf ("  insert %d: %s came back as %s\n", i + 1, effectInfo (made[(std::size_t) i].kind).name, effectInfo (fx.kind).name);
            continue;
        }
        for (std::size_t k = 0; k < c190y5::named (fx.kind); ++k)
            if (std::abs (fx.params[k] - made[(std::size_t) i].params[k]) > 1.0e-6f)
            {
                std::printf ("  %s param %d: %.6f -> %.6f\n", effectInfo (fx.kind).name, (int) k, (double) made[(std::size_t) i].params[k], (double) fx.params[k]);
                CHECK (false);
            }
        if (autoParam[(std::size_t) i] < 0)
            continue;
        bool clip = false;
        for (const auto& a : back.automations)
            if (a.target.kind == AutomationTargetKind::effectParam && a.target.index == i + 1 && a.target.slot == 0
                && a.target.param == autoParam[(std::size_t) i] && a.points.size() >= 2)
                clip = std::abs (a.points.front().value - 0.25f) < 0.01f && std::abs (a.points.back().value - 0.75f) < 0.01f;
        if (! clip)
            std::printf ("  %s: the clip on param %d did not come back\n", effectInfo (fx.kind).name, autoParam[(std::size_t) i]);
        CHECK (clip);
    }
}

// The survey behind the HANDOFF table: every effect kind with an FL counterpart, made as LYNX makes a new one (natives::newEffect:
// FL's Default preset where the engine has one), and every FL generator LYNX can add (natives::makeChannel): exported to
// .flp as FL's own plugin, or rendered (and why). Written to $LYNX_FLPEXPORT_TABLE when set. Needs FL's Data folder for
// the engines that read it (skipped rows say so).
TEST (flpexport190y5_survey_of_fl_natives)
{
    using namespace lynx;
    const auto fl = natives142::flAccess();
    std::string table = "kind\tFL plugin\tresult\n";
    int real = 0, rendered = 0;
    for (int k = 0; k < 256; ++k)
    {
        const auto kind = (EffectKind) k;
        const auto names = flPluginsForEffect (kind);
        if (names.empty() || kind == EffectKind::plugin || std::string (effectInfo (kind).name).empty())
            continue;
        // (the LYNX effects whose preset box lists an FL plugin's presets are not that plugin: compressor, limiter, reverb,
        // delay, utility; a LYNX-made one is rendered by design)
        const auto slot = natives::newEffect (kind, fl);
        if (! slot)
        {
            table += std::string (effectInfo (kind).name) + "\t" + names.front() + "\tskipped (needs FL's data on this computer)\n";
            continue;
        }
        flpexport::Options options;
        const auto ok = flpexport::effectExportable (*slot, options);
        ok ? ++real : ++rendered;
        const auto w = flpexport::freshNativeState (*slot);
        table += std::string (effectInfo (kind).name) + "\t" + names.front() + "\t"
                 + (ok ? "FL plugin" + (w ? " (" + std::to_string (w->second.size()) + "-byte state)" : std::string()) : std::string ("render")) + "\n";
        // every kind with a writer is exported as its own FL plugin
        if (w)
            CHECK (ok);
    }
    for (const auto& e : natives::instrumentEngines())
    {
        auto c = natives::makeChannel (e.kind, fl);
        if (! c)
        {
            table += std::string (e.name) + "\t(generator)\tskipped (needs FL's data on this computer)\n";
            continue;
        }
        const auto name = flpexport::flGeneratorName (*c);
        const auto freeze = flpexport::needsFreeze (*c);
        table += std::string (e.name) + "\t" + (name.empty() ? std::string ("(generator)") : name) + "\t"
                 + (freeze ? std::string ("render") : name.empty() ? std::string ("left out") : "FL plugin (" + std::to_string (c->pluginState.size()) + "-byte state)") + "\n";
    }
    std::printf ("  FL natives: %d exported as FL plugins, %d rendered\n", real, rendered);
    if (const char* out = std::getenv ("LYNX_FLPEXPORT_TABLE"))
        std::ofstream (out) << table;
    CHECK (real >= 35);
}

// A generator LYNX made (no FL origin: 3x Osc from LYNX's own default) keeps its automation in the .flp: the clip on its
// parameter 2 (oscillator 1's coarse pitch) goes out on FL's plugin parameter 2 and comes back on the same parameter
// (before 190y5 it was dropped as "no FL parameter number"). A BooBass LYNX made is written as FL's own BooBass (version
// 1 + its three knobs) and comes back with the same knobs.
TEST (flpexport190y5_lynx_made_generator_keeps_its_automation)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.channels.clear();
    s.playlist.clear();
    s.automations.clear();
    ChannelDef osc;
    osc.name = "Lead";
    osc.instrument = InstrumentKind::threeosc;
    s.channels.push_back (osc);
    ChannelDef bass;
    bass.name = "Bass";
    bass.instrument = InstrumentKind::boobass;
    bass.modelParams = { 1000.0f, 30000.0f, 65535.0f };
    s.channels.push_back (bass);
    const AutomationTarget t { AutomationTargetKind::channelParam, 0, 0, 2 };
    const auto a = prefx::appendAutomationClip (s, t, "Osc ride", 0.25f, false, 0);
    s.automations[(std::size_t) a].points[1].value = 0.75f;
    flpexport::Options options;
    flpexport::Report report;
    const auto project = flp::parseProject (flpexport::exportFlp (s, options, report));
    for (const auto& d : report.dropped)
        std::printf ("  dropped: %s\n", d.c_str());
    CHECK (report.dropped.empty());
    CHECK (project.channels.size() >= 2 && project.channels.front().pluginName == "3x Osc");
    const std::vector<std::uint8_t> bassState { 1, 0, 0, 0, 0xe8, 3, 0, 0, 0x30, 0x75, 0, 0, 0xff, 0xff, 0, 0 };
    CHECK (project.channels.size() >= 2 && project.channels[1].pluginName == "BooBass" && project.channels[1].pluginState == bassState);
    FlpImportOptions io; // (no FL here: BooBass plays LYNX's own data, its knobs read all the same)
    const auto back = importFlp (project, io);
    const std::vector<float> bassKnobs { 1000.0f, 30000.0f, 65535.0f };
    CHECK (back.channels.size() >= 2 && back.channels[1].instrument == InstrumentKind::boobass && back.channels[1].modelParams == bassKnobs);
    bool clip = false;
    for (const auto& b : back.automations)
        if (b.target.kind == AutomationTargetKind::channelParam && b.target.index == 0 && b.target.param == 2 && b.points.size() >= 2)
            clip = std::abs (b.points.front().value - 0.25f) < 0.01f && std::abs (b.points.back().value - 0.75f) < 0.01f;
    CHECK (clip);
}

// Round 190y5 evidence (not a check): LYNX_190Y5_WRITE_FLP=<folder> writes the corpus FL 2026 opens and renders
// (FL64.exe /R /Ewav): per FL effect kind LYNX writes as FL's own plugin, a 3x Osc (LYNX-made) holding a chord for 4
// bars into insert 1, the effect there with settings away from its defaults and a clip riding its first automatable
// knob 0.25 -> 0.75; "all_effects.flp" has every kind on inserts 1..n (the GUI check), "generator_ride.flp" the 3x Osc's
// own parameter 2 (oscillator 1's coarse pitch) automated, "boobass.flp" a BooBass LYNX made, "shift_probe.flp" the clips
// of the Shift+Alt+wheel check. Each file's settings go to <name>.txt (LYNX's values, FL's raw state in hex).
TEST (flpexport190y5_write_corpus)
{
    using namespace lynx;
    const auto* dir = std::getenv ("LYNX_190Y5_WRITE_FLP");
    if (dir == nullptr)
        return;
    namespace fs = std::filesystem;
    fs::create_directories (dir);
    std::uint32_t seed = 190;
    auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return (float) ((seed >> 8) & 0xFFFF) / 65535.0f; };
    auto base = [] (int inserts) {
        auto s = Song::makeDefault();
        s.bpm = 120.0;
        s.mode = PlayMode::song; // (FL opens and renders a Pattern-mode file as its pattern alone: no Playlist clips, no ride)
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
        for (const auto key : { 48, 55, 60, 64 })
        {
            Note n;
            n.start = 0;
            n.length = ppq * 16;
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
        CHECK (flp::parseProject (bytes).songMode == 1);
    };
    const auto kinds = flpexport::freshNativeKinds();
    auto all = base ((int) kinds.size());
    std::string allNotes;
    for (int i = 0; i < (int) kinds.size(); ++i)
    {
        auto slot = makeEffectSlot (kinds[(std::size_t) i]);
        for (std::size_t k = 0; k < c190y5::named (slot.kind); ++k)
            slot.params[k] = next();
        if (const auto w = flpexport::freshNativeState (slot))
            if (const auto q = c190y5::readBack (*w))
                for (std::size_t k = 0; k < c190y5::named (slot.kind); ++k)
                    slot.params[k] = q->params[k];
        if (slot.kind == EffectKind::fruitySend)
            slot.params[3] = flbasic::sendTrackValue (2);
        const auto plugin = flPluginsForEffect (slot.kind).front();
        const auto param = c190y5::automatable (plugin);
        std::string notes = plugin + "\n";
        for (std::size_t k = 0; k < c190y5::named (slot.kind); ++k)
            notes += "  " + std::string (effectInfo (slot.kind).params[k].name) + " = " + formatEffectParam (slot.kind, (int) k, slot.params[k], 120.0, slot.params) + "\n";
        if (const auto w = flpexport::freshNativeState (slot))
            notes += "  state " + hex (w->second) + "\n";
        notes += param >= 0 ? "  automation: " + std::string (effectInfo (slot.kind).params[(std::size_t) param].name) + " 0.25 -> 0.75\n" : std::string ("  automation: none\n");
        auto one = base (2);
        one.mixer[1].effects.push_back (slot);
        if (param >= 0)
        {
            const auto a = prefx::appendAutomationClip (one, { AutomationTargetKind::effectParam, 1, 0, param }, plugin + " ride", 0.25f, false, 0);
            one.automations[(std::size_t) a].points[1].value = 0.75f;
        }
        auto name = plugin;
        std::replace (name.begin(), name.end(), ' ', '_');
        write (one, "fx_" + name, notes);
        all.mixer[(std::size_t) i + 1].effects.push_back (slot);
        all.mixer[(std::size_t) i + 1].name = plugin;
        if (param >= 0)
        {
            const auto a = prefx::appendAutomationClip (all, { AutomationTargetKind::effectParam, i + 1, 0, param }, plugin + " ride", 0.25f, false, 0);
            all.automations[(std::size_t) a].points[1].value = 0.75f;
        }
        allNotes += "insert " + std::to_string (i + 1) + ": " + notes;
    }
    write (all, "all_effects", allNotes);
    write (base (2), "dry", "the source alone (no effect)\n");
    // the content-shift probe (FL's Shift+Alt+wheel over a clip): a pattern clip (notes at 1, 1.2, 1.3 and 2 of a
    // 4-beat pattern), an audio clip of FL's own DL Breaker loop, an automation clip with a 0 -> 1 ramp, on tracks 1..3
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
        probe.playlist[0].length = ppq * 4;
        probe.playlist[0].start = ppq * 4;
        ChannelDef loop;
        loop.name = "Loop";
        loop.instrument = InstrumentKind::audioClip;
        loop.samplePath = "C:\\Program Files\\Image-Line\\FL Studio 2026\\Data\\Patches\\Packs\\Loops\\DL Breaker.wav";
        loop.mixerTrack = 2;
        probe.channels.push_back (loop);
        Clip ac;
        ac.kind = ClipKind::audio;
        ac.channel = 1;
        ac.track = 1;
        ac.start = ppq * 4;
        ac.length = ppq * 4;
        probe.playlist.push_back (ac);
        const auto r = prefx::appendAutomationClip (probe, { AutomationTargetKind::mixerVolume, 1, 0, 0 }, "Ramp", 0.0f, false, 0);
        probe.automations[(std::size_t) r].points[1].value = 1.0f;
        for (auto& c : probe.playlist)
            if (c.kind == ClipKind::automation)
            {
                c.track = 2;
                c.start = ppq * 4;
            }
        write (probe, "shift_probe", "content-shift probe: pattern clip track 1, audio clip track 2, automation ramp track 3, all at bar 2\n");
    }
    auto gen = base (1);
    // (3x Osc takes a coarse change at the next note in FL and LYNX alike: the chord is struck on every beat here, a
    // held chord renders the same as dry in both)
    gen.patterns[0].notes.clear();
    for (int beat = 0; beat < 16; ++beat)
        for (const auto key : { 48, 55, 60, 64 })
        {
            Note n;
            n.start = beat * ppq;
            n.length = ppq / 2;
            n.channel = 0;
            n.key = key;
            n.velocity = 0.8f;
            gen.patterns[0].notes.push_back (n);
        }
    gen.patterns[0].sortNotes();
    const auto a = prefx::appendAutomationClip (gen, { AutomationTargetKind::channelParam, 0, 0, 2 }, "3x Osc ride", 0.25f, false, 0);
    gen.automations[(std::size_t) a].points[1].value = 0.75f;
    write (gen, "generator_ride", "3x Osc (LYNX-made), parameter 2 (osc 1 coarse) automated 0.25 -> 0.75 (-12 -> +12 semitones), the chord struck on every beat\n");
    auto bass = base (1);
    bass.channels[0].instrument = InstrumentKind::boobass;
    bass.channels[0].name = "BooBass";
    bass.channels[0].modelParams = { 20000.0f, 50000.0f, 10000.0f };
    write (bass, "boobass", "BooBass (LYNX-made): its three knobs at 20000, 50000, 10000 of 65535\n");
}
