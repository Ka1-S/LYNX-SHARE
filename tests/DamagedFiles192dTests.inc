// Round 192d: one damaged file for each repair of the readers, so that a repair stays without the fuzzer. The inputs in
// tests/fuzz/seeds/*/damaged-* are LYNX's own states, sets and FL Mobile songs with a number a reader can't hold (made by
// fuzz_seeds from this repository's sources, nothing of another program's files); the rest is made here.
//
// What this suite can see: a reader that crashes, hangs or gives a wrong number. Most repairs concern a number outside
// int, which x86 turned into the same lowest int as now; those a removed repair shows only under sanitize.yml, which runs
// this suite with UndefinedBehaviorSanitizer and fails on any report from src/.

#include "core/AlsExport.h"
#include "core/AlsImport.h"
#include "core/DawProject.h"
#include "core/ControlSurface.h"
#include "core/FlSynths.h"
#include "core/FlmDwSampler.h"
#include "core/FlmImport.h"
#include "core/FlmSlicer.h"
#include "core/Harmor.h"
#include "core/Inflate.h"
#include "core/PluginSubstitutes.h"
#include "core/TransistorBass.h"
#include "core/VfxScript.h"
#include "core/ZipLite.h"
#include "fuzz/FuzzState.h"

#include <regex>

namespace damaged192d
{
// `text` with the number after each `before` (the text up to the opening quote) replaced by `value`
inline std::string withNumbers (std::string text, const std::string& before, const std::string& value)
{
    for (auto at = text.find (before); at != std::string::npos; at = text.find (before, at + before.size()))
    {
        const auto from = at + before.size(), to = text.find ('"', from);
        if (to == std::string::npos || to == from || text.find_first_not_of ("0123456789.-", from) != to)
            continue;
        text.replace (from, to - from, value);
    }
    return text;
}

// every piece of `text` between a `first` and `last` that comes right before a number in quotes (`<Name Value="`, ` key="`)
inline std::set<std::string> beforeNumbers (const std::string& text, char first, const std::string& last)
{
    std::set<std::string> out;
    for (auto at = text.find (last); at != std::string::npos; at = text.find (last, at + last.size()))
    {
        const auto end = at + last.size();
        const auto from = text.rfind (first, at);
        if (from != std::string::npos && end < text.size() && (std::isdigit ((unsigned char) text[end]) != 0 || text[end] == '-') && end - from < 64)
            out.insert (text.substr (from, end - from));
    }
    return out;
}

inline std::vector<std::uint8_t> seed (const std::string& reader, const std::string& name)
{
    namespace fs = std::filesystem;
    auto seeds = fs::path ("tests/fuzz/seeds"); // (from the repository root, as scripts/run-tests.sh runs)
    if (! fs::is_directory (seeds))
        seeds = fs::path (__FILE__).parent_path() / "fuzz" / "seeds";
    std::ifstream in (seeds / reader / name, std::ios::binary);
    return { std::istreambuf_iterator<char> (in), std::istreambuf_iterator<char>() };
}

inline std::optional<lynx::Song> liveSet (const std::string& text, bool sessionOnPlaylist)
{
    lynx::xml::Document document;
    if (! document.parse (text))
        return std::nullopt;
    lynx::AlsImportOptions options;
    options.common = lynx::fuzz::samplesExist();
    options.sessionOnPlaylist = sessionOnPlaylist;
    std::string error;
    return lynx::importAlsXml (document, options, &error);
}
} // namespace damaged192d

TEST (damaged192d_files_read_by_their_reader)
{
    using namespace lynx;
    namespace fs = std::filesystem;
    auto seeds = fs::path ("tests/fuzz/seeds"); // (from the repository root, as scripts/run-tests.sh runs)
    if (! fs::is_directory (seeds))
        seeds = fs::path (__FILE__).parent_path() / "fuzz" / "seeds";
    std::map<std::string, int> read;
    for (const std::string reader : { "flpstate", "als", "flm" })
    {
        if (! fs::is_directory (seeds / reader))
            continue;
        for (const auto& entry : fs::directory_iterator (seeds / reader))
        {
            if (entry.path().filename().string().rfind ("damaged-", 0) != 0)
                continue;
            std::ifstream in (entry.path(), std::ios::binary);
            const std::vector<std::uint8_t> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
            CHECK (! bytes.empty());
            if (reader == "flpstate")
                CHECK (fuzz::readState (bytes.data(), bytes.size()) == 0);
            else if (reader == "als")
                for (const bool sessionOnPlaylist : { false, true })
                    CHECK (damaged192d::liveSet (std::string (bytes.begin(), bytes.end()), sessionOnPlaylist).has_value());
            else
                for (const bool samples : { true, false })
                {
                    FlmImportOptions options;
                    options.common = samples ? fuzz::samplesExist() : fuzz::noFiles();
                    std::string error;
                    CHECK (importFlm (bytes, options, &error).has_value());
                }
            ++read[reader];
        }
    }
    CHECK (read["flpstate"] >= 21 && read["als"] >= 50 && read["flm"] >= 6); // (files that are not found must not pass quietly)
}

TEST (damaged192d_live_set_numbers)
{
    using namespace lynx;
    const auto set = exportAls (makeShowcaseSong()).xml;
    CHECK (damaged192d::liveSet (set, false).has_value());
    const auto places = damaged192d::beforeNumbers (set, '<', " Value=\"");
    CHECK (places.size() > 60 && places.count ("<Color Value=\"") == 1 && places.count ("<WarpMode Value=\"") + places.count ("<MidiKey Value=\"") >= 1);
    for (const std::string value : { "1e300", "-1e300" })
    {
        // every number of the song at once, then the ones LYNX's own set doesn't write, in the tracks' and clips' places
        auto all = set;
        for (const auto& place : places)
            all = damaged192d::withNumbers (all, place, value);
        for (const bool sessionOnPlaylist : { false, true })
        {
            (void) damaged192d::liveSet (all, sessionOnPlaylist);
            CHECK (damaged192d::liveSet (damaged192d::withNumbers (set, "<Color Value=\"", value), sessionOnPlaylist).has_value());
            CHECK (damaged192d::liveSet (damaged192d::withNumbers (set, "<MidiKey Value=\"", value), sessionOnPlaylist).has_value());
        }
    }
}

TEST (damaged192d_dawproject_numbers)
{
    using namespace lynx;
    const auto good = exportDawProject (makeShowcaseSong()).bytes;
    zip::Reader archive;
    CHECK (archive.open (good.data(), good.size()));
    const auto project = archive.extract ("project.xml");
    CHECK (project.has_value());
    if (! project)
        return;
    const auto open = [] (const std::string& xml) {
        DawProjectImportOptions options;
        options.common = fuzz::noFiles();
        std::string error;
        return importDawProject (zip::write ({ { "project.xml", { xml.begin(), xml.end() } } }), options, &error);
    };
    const std::string text (project->begin(), project->end());
    CHECK (open (text).has_value());
    const auto places = damaged192d::beforeNumbers (text, ' ', "=\"");
    CHECK (places.count (" key=\"") == 1 && places.count (" channel=\"") == 1 && places.count (" numerator=\"") == 1);
    for (const auto& place : places)
        for (const char* value : { "1e300", "-1e300", "nan" })
            (void) open (damaged192d::withNumbers (text, place, value));

    // a track with an equalizer band's order, a plug-in's parameter number and a time signature that changes
    const auto song = open (R"(<?xml version="1.0"?><Project version="1.0"><Application name="x" version="1"/>
<Transport><Tempo id="t" value="120" unit="bpm"/><TimeSignature id="s" numerator="1e300" denominator="-1e300"/></Transport>
<Structure><Track id="a" contentType="notes" name="A"><Channel id="c" role="regular"><Volume id="v" value="1" unit="linear"/><Devices>
<Equalizer deviceName="EQ" deviceRole="audioFX"><Band type="highPass" order="1e300"><Freq value="100" unit="hertz"/></Band></Equalizer>
<Vst3Plugin deviceID="56535431323334353637383930313233" deviceName="P" deviceRole="audioFX"><Parameters>
<RealParameter id="p" name="Gain" parameterID="1e300" value="0.5"/></Parameters></Vst3Plugin></Devices></Channel></Track></Structure>
<Arrangement id="r"><TimeSignatureAutomation><Target parameter="s"/><TimeSignaturePoint time="4" numerator="1e300" denominator="nan"/></TimeSignatureAutomation>
<Lanes><Lanes track="a"><Points id="q" unit="linear"><Target parameter="v"/><RealPoint time="0" value="0.5" numerator="1e300" denominator="nan"/></Points></Lanes></Lanes></Arrangement></Project>)");
    CHECK (song.has_value() && song->beatsPerBar > 0 && song->beatsPerBar <= 99);
}

TEST (damaged192d_kontakt_numbers)
{
    using namespace lynx;
    for (const bool old : { false, true })
        for (const std::string value : { "1e30", "-1e30" })
        {
            const auto good = old ? formats190sx::k1File() : formats190sx::k2File();
            formats190ii::Disk disk;
            for (const auto* sample : { "/k/Samples/a.wav", "/k/Samples/b.wav", "/k/Samples/rel/r.wav", "/k/Samples/old.wav" })
                disk.files[sample] = formats190ii::tinyWav (1000);
            disk.files["/k/Good.nki"] = good;
            msimport::Report report;
            CHECK (msimport::importFile ("/k/Good.nki", disk.access(), report).has_value());
            // (the file holds its XML stored: the same text with other numbers)
            const std::string all (good.begin(), good.end()), open = old ? "<NiSS_Program" : "<?xml", close = old ? "</NiSS_Program>" : "</K2_Container>";
            const std::size_t header = old ? 36 : 170;
            auto text = all.substr (all.find (open), all.find (close) + close.size() - all.find (open));
            for (const char* name : { "lowKey", "highKey", "lowVelocity", "highVelocity", "rootKey", "sampleStart", "loopStart", "loopLength" })
            {
                const auto before = text;
                text = damaged192d::withNumbers (text, std::string ("name=\"") + name + "\" value=\"", value);
                CHECK (text != before);
            }
            disk.files["/k/Damaged.nki"] = formats190sx::withHeader (header, good.data(), text);
            (void) msimport::importFile ("/k/Damaged.nki", disk.access(), report); // (as good as refused: no key plays it)
        }
}

TEST (damaged192d_plugin_states_of_other_makers)
{
    using namespace lynx;
    int translated = 0;
    // (the states' text is LYNX's own, in the plug-ins' form, as the translators' tests write it)
    const auto eq = parity190ln::load ("Inf EQ", parity190ln::archive ("InfE-state", { { "Band1State", 0.5 }, { "Band1Type", 1e30 }, { "Band2State", 0.5 }, { "Band2Type", -1e30 } }), translated);
    CHECK (eq.kind == EffectKind::facetEq);

    for (const std::string value : { "1e30", "-1e30" })
    {
        const std::string xml = "<VccC-state><package version=\"1.0\"><section id=\"Common\"><entry id=\"Current slot\" value=\"0\"/><entry id=\"Group\" value=\"" + value
                                + "\"/></section><section id=\"Slot0\"><entry id=\"Console\" value=\"" + value + "\"/><entry id=\"Drive\" value=\"0.1\"/></section></package></VccC-state>";
        const auto console = parity190ln::load ("VM VCC Channel", { xml.begin(), xml.end() }, translated);
        CHECK (console.kind == EffectKind::kilnChannel && mixsuite::kiln::consoleStep (console.params[mixsuite::kiln::console]) >= 0 && mixsuite::kiln::consoleStep (console.params[mixsuite::kiln::console]) < 6);
    }

    // a parameter's number that is no whole number (a state LYNX's test writes for Lustrous Plates, its first id as a double)
    auto plates = h190le::lustrousState ({ { 7, 0.5 } });
    const std::string id = "id";
    const auto at = std::search (plates.begin(), plates.end(), id.c_str(), id.c_str() + 3);
    CHECK (at != plates.end());
    if (at == plates.end())
        return;
    std::vector<std::uint8_t> number { 1, 9, 4 }; // (nine bytes: a double)
    const double far = 1e300;
    number.resize (11);
    std::memcpy (number.data() + 3, &far, 8);
    const auto offset = (std::size_t) (at - plates.begin()) + 3;
    plates.erase (plates.begin() + (std::ptrdiff_t) offset, plates.begin() + (std::ptrdiff_t) offset + 2 + plates[offset + 1]);
    plates.insert (plates.begin() + (std::ptrdiff_t) offset, number.begin(), number.end());
    (void) parity190ln::load ("Lustrous Plates", plates, translated);
}

TEST (damaged192d_synths_and_sequences)
{
    using namespace lynx;
    // Transistor Bass: a step's note at int's end, in a program that plays it one key higher (program 61 of the shared sequence)
    constexpr auto high = std::numeric_limits<int>::max();
    std::array<float, 42> patch {};
    patch.fill (0.5f);
    TransistorBassProgram::Step step;
    step.note = high, step.gate = true;
    auto bass = transistorBassWriteState (patch, 1, 0, std::vector<TransistorBassProgram::Step> (16, step));
    const std::uint8_t both[] { 5, 0, 60, 0, 0, 0, 60, 0, 0, 0 }; // (the engine's version, the program played and the one shown)
    const auto at = std::search (bass.begin(), bass.end(), std::begin (both), std::end (both));
    CHECK (at != bass.end());
    if (at == bass.end())
        return;
    at[2] = at[6] = 61;
    const auto program = transistorBassProgram (bass);
    CHECK (program && program->transpose == 1 && program->steps[0].note == high);
    const auto notes = transistorBassSequenceNotes (bass, 120.0);
    CHECK (notes.size() == 16 && notes[0].key == 127);
    ChannelDef channel;
    channel.instrument = InstrumentKind::transistorbass;
    channel.pluginState = bass;
    auto instrument = makeTransistorBassInstrument();
    instrument->prepare (44100.0);
    instrument->configure (channel, 120.0);
    instrument->noteOn (60, 0.8f);
    std::vector<float> l (4096), r (4096);
    for (int block = 0; block < 8; ++block)
        instrument->render (l.data(), r.data(), 4096, 1.0f, 1.0f);
    CHECK (std::isfinite (l.back()) && std::isfinite (r.back()));
}

TEST (damaged192d_patcher_port_numbers)
{
    using namespace lynx;
    constexpr auto low = 0x80000000u, high = 0x7FFFFFFFu;
    using patcher141::FlBlob;
    ForeignPlugin foreign;
    foreign.format = ForeignPlugin::Format::vst2;
    foreign.vst2Id = 0x41424344;
    foreign.name = "Some Effect";
    foreign.state = { 1, 2, 3, 4 };
    const auto wrapped = flpexport::writeWrapper (foreign, false);
    FlBlob blob;
    blob.node (3, 100, "VFX Script", {}, { { 1, 0, 1001, true }, { 1, low, 1002, false } }, {}, 100.0f, 50.0f);
    blob.node (3, 101, "FL Keys", {}, { { 1, 0, 1011, true }, { 0, 0, 1012, false }, { 2, high, 1013, true } }, {}, 200.0f, 50.0f);
    blob.node (2, 102, "Fruity Wrapper", wrapped, { { 0, 0, 1021, true }, { 0, 0, 1022, false }, { 2, high, 1023, true } }, {}, 300.0f, 50.0f);
    blob.pin (2001, 0, true, 1, "Notes");
    blob.pin (2002, 0, false, 0, "Audio output");
    blob.cable (1001, 2001, 1.0f, 1);
    blob.cable (1011, 1002, 1.0f, 1);
    blob.cable (1021, 1012, 1.0f, 0);
    blob.cable (2002, 1022, 1.0f, 0);
    for (int k = 0; k < 2; ++k)
    {
        std::vector<std::uint8_t> exposed;
        FlBlob::put (exposed, (std::uint64_t) (k == 0 ? 1023 : 1013));
        FlBlob::put (exposed, (std::int32_t) k);
        exposed.resize (32, 0);
        FlBlob::chunk (blob.bytes, 1100, exposed);
    }
    const auto state = blob.finish();
    CHECK (parsePatcher (state).has_value());
    for (const std::uint8_t type : { 1, 2 })
    {
        std::vector<std::uint8_t> input { type };
        for (const char c : std::string ("Patcher"))
            input.push_back ((std::uint8_t) c);
        input.push_back (0);
        input.insert (input.end(), state.begin(), state.end());
        CHECK (fuzz::readState (input.data(), input.size()) == 0);
    }
}

TEST (damaged192d_script_numbers)
{
    using namespace lynx;
    vfx::script::Control surface;
    surface.type = vfx::script::Control::Type::surface;
    CHECK (vfx::script::decodeValue (surface, "1e300") == 0.0 && vfx::script::decodeValue (surface, "-1e300") == 0.0);
    CHECK (vfx::script::decodeValue (surface, "1056964608") == 0.5); // (0.5's bits, as before)

    auto settings = vfx::defaultScript();
    settings.setSource ("import flvfx as vfx\n\ndef createDialog():\n    form = vfx.ScriptDialog('T', '')\n    form.addInputKnobInt('Steps', 3, 1, 8)\n"
                        "    c = form._controls[0]\n    form._controls[0] = (1e300, c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8])\n    return form\n");
    const auto info = vfx::script::describe (settings);
    CHECK (info != nullptr && info->compiled);
    if (info != nullptr && ! info->compiled)
        std::printf ("  %s\n", info->error.c_str());

    auto pattern = prscript190::pattern();
    (void) prscript190::runAll ("from flpianoroll import *\nform = ScriptDialog('T', '')\nform.addInputKnob('V', 0.5, 0, 1)\nform._controls[0][0] = 1e300\nform.execute()\n", pattern);
}

TEST (damaged192d_state_numbers_made_here)
{
    using namespace lynx;
    constexpr auto low = std::numeric_limits<std::int32_t>::min(), high = std::numeric_limits<std::int32_t>::max();
    const auto word = [] (std::vector<std::uint8_t>& d, std::size_t at, std::int32_t w) { c192d::putWord (d, at, (std::uint32_t) w); };
    const auto number = [] (std::vector<std::uint8_t>& d, std::size_t at, float v) { std::memcpy (d.data() + at, &v, 4); };

    // Harmor, a state of version 11: its 43 smoothing times are converted (one part, no articulators: refused after that)
    {
        const std::size_t block = 4 * 385 + 0x30 + 0x4b;
        std::vector<std::uint8_t> d (8 + 2 * (4 + block));
        word (d, 0, 11), word (d, 4, 7);
        for (const std::size_t part : { (std::size_t) 8, 12 + block })
        {
            word (d, part, (std::int32_t) block);
            for (std::size_t k = 343; k < 385; ++k)
                word (d, part + 4 + 4 * k, k % 2 == 0 ? high : low);
        }
        CHECK (! harmorStateUsable (d));
    }
    // Harmor with part A alone, its volume past every number and the frequency domain's at 0: infinite x 0 (fuzz_flpstate, run
    // 52032201444). The part that is not there was read then, and LYNX ended while the project opened
    for (const std::int32_t volume : { 1000, 2000, high, low })
        for (const std::int32_t second : { 0, 1000 })
        {
            const std::size_t block = 4 * 385 + 0x30 + 0x4b;
            std::vector<std::uint8_t> d (8 + 4 + block);
            word (d, 0, 11), word (d, 4, 1), word (d, 8, (std::int32_t) block);
            word (d, 12 + 4 * 11, volume), word (d, 12 + 4 * 12, second), word (d, 12 + 4 * 40, 10000), word (d, 12 + 4 * 41, 1);
            SynthSettings synth;
            float gain = 0.0f;
            CHECK (synthFromHarmor (d, synth, gain));
            // (part A alone at the middle of A & B: 1000 x 1000 is a half, 2000 four times that)
            const auto level = second == 0 ? 1.0f : volume == 1000 ? 0.5f : volume == 2000 ? 2.0f : 4.0f;
            CHECK (std::abs (synth.osc[0].level - level) < 1.0e-5f && synth.osc[1].level == 0.0f);
        }
    // Ogun's two seeds at int's ends (the state is a version and a zlib stream: the knobs, then 82 one-point curves)
    for (const auto seed : { low, low + 1, high })
        for (const std::uint8_t perNote : { 0, 1 })
        {
            std::vector<std::uint8_t> body (0x110 + 82 * 56);
            for (std::size_t curve = 0; curve < 82; ++curve)
                word (body, 0x110 + 56 * curve + 4, 3), word (body, 0x110 + 56 * curve + 8, 1);
            word (body, 4 * 10, seed), word (body, 4 * 11, seed);
            body[0xE0] = perNote;
            std::vector<std::uint8_t> d { 18, 0, 0, 0 };
            const auto packed = zlibStored (body);
            d.insert (d.end(), packed.begin(), packed.end());
            SynthSettings synth;
            float gain = 0.0f;
            CHECK (synthFromOgun (d, synth, gain) && std::isfinite (gain));
        }
    // Toxic Biohazard's filter mode, a float outside 0 to 1
    for (const auto mode : { 1.0e30f, -1.0e30f, 2.0f })
    {
        std::vector<std::uint8_t> d (0x204C + 301 * 4);
        std::memcpy (d.data(), "SSLF", 4), std::memcpy (d.data() + 8, "2iBT", 4);
        number (d, 0x204C + 300 * 4, mode);
        SynthSettings synth;
        float gain = 0.0f;
        CHECK (synthFromToxic (d, synth, gain) && std::isfinite (gain));
    }
    // Dashboard: two knobs as far apart as int goes stay on the panel
    {
        const auto file = damaged192d::seed ("flpstate", "damaged-dashboard");
        CHECK (file.size() == 276);
        if (file.size() != 276)
            return;
        std::vector<std::uint8_t> d (file.begin() + 11, file.end()); // (after the type and the name)
        const std::size_t count = 0xE4 - 11, control = count + 4, place = 0xF4 - 11;
        const std::vector<std::uint8_t> knob (d.begin() + (std::ptrdiff_t) control, d.end());
        word (d, count, 2);
        word (d, place, high), word (d, place + 4, high);
        const auto second = d.size() + place - control;
        d.insert (d.end(), knob.begin(), knob.end());
        word (d, second, low), word (d, second + 4, low);
        const auto panel = surface::parseFlDashboard (d);
        CHECK (panel && panel->controls.size() == 2 && panel->controls[0].x > panel->controls[1].x && panel->controls[1].x == 20.0f);
    }
    // FL Studio Mobile's DirectWave and Slicer: a stored whole number as a float past int
    ChannelDef sampler, slicer;
    sampler.instrument = slicer.instrument = InstrumentKind::sampler;
    sampler.modelParams = flmdw::channelParams ({}, 2, false, {});
    slicer.modelParams = flmslicer::channelParams ({}, 0.5f, 60);
    CHECK (flmdw::isChannel (sampler) && flmslicer::isChannel (slicer));
    if (! flmdw::isChannel (sampler) || ! flmslicer::isChannel (slicer))
        return;
    for (const auto far : { 1.0e30f, -1.0e30f })
    {
        sampler.modelParams[1] = far;
        slicer.modelParams[2] = far;
        const auto one = flmdw::makeInstrument ({}), two = flmslicer::makeInstrument (nullptr);
        one->prepare (44100.0), two->prepare (44100.0);
        one->configure (sampler, 120.0), two->configure (slicer, 120.0);
    }
}

// The same repair at 250 places: a number read from a project's text as a double becomes a whole number through wholeOf
// (core/StateWords.h), which has an answer for every double; a direct cast has none for one past int's ends. Many of the
// places need a device's setting around them, so this looks at the sources, as robust190wx_json_from_files_goes_through_safejson.
TEST (damaged192d_numbers_from_text_go_through_whole_of)
{
    namespace fs = std::filesystem;
    auto src = fs::path ("src/core");
    if (! fs::is_directory (src))
        src = fs::path (__FILE__).parent_path().parent_path() / "src" / "core";
    CHECK (fs::is_directory (src));
    if (! fs::is_directory (src))
        return;
    const auto direct = [] (const std::string& line) {
        static const std::regex cast (R"(\((?:int|std::int32_t|std::int64_t|long long)\)\s*(?:std::(?:floor|round|nearbyint)\s*\(\s*)?(?:[A-Za-z_][\w.]*(?:\[\w+\])?\.)?(?:number|numberAttr|manual|num|mv|numOf|numberOf)\s*\()");
        return std::regex_search (line, cast);
    };
    CHECK (direct ("z.lo = (int) range.number (\"Min\", 0);") && direct ("x = (std::int64_t) num (n, \"key\", 60)") && direct ("(int) scenes[s].number (\"Color\", -1)"));
    CHECK (! direct ("z.lo = wholeOf (range.number (\"Min\", 0));") && ! direct ("(int) numbers.size()"));
    std::vector<std::string> offenders;
    int files = 0;
    for (const auto& entry : fs::directory_iterator (src))
    {
        const auto name = entry.path().filename().string();
        if (name.rfind ("Als", 0) != 0 && name != "DawProject.cpp" && name != "KontaktFile.cpp" && name != "Sfz.cpp" && name != "VfxScript.cpp" && name != "ScriptDialog.cpp")
            continue;
        ++files;
        std::ifstream in (entry.path());
        int n = 0;
        for (std::string line; std::getline (in, line);)
            if (++n; direct (line))
                offenders.push_back (name + ":" + std::to_string (n));
    }
    for (const auto& place : offenders)
        std::printf ("  a direct cast, use wholeOf: %s\n", place.c_str());
    CHECK (files >= 14 && offenders.empty());
}
