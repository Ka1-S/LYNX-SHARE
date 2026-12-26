// Seed corpora for the fuzz harnesses (round 190yb; not a fuzzer, scripts/fuzz-readers.sh runs it):
//   fuzz_seeds flpstate <out dir> [.flp / .fst files...]   every plug-in state in the files, as fuzz_flpstate's input, and
//                                                          the state LYNX itself writes for each native effect and instrument
//   fuzz_seeds damaged <out dir>                          those same states of LYNX, each with one word out of every range
//                                                          (or all of them): scripts/state-damage.sh reads them all
//   fuzz_seeds als <out dir> src/core/Als*.cpp              Live sets with each device the readers know; alsdamaged: with values
//                                                          out of every range
//   fuzz_seeds flm <out dir>                                FL Studio Mobile songs, one for each module; flmdamaged: as alsdamaged
//   fuzz_seeds sf2 <out dir>                              small generated SoundFonts (layers, loops, exclusive classes)
#include "FuzzCommon.h"
#include "FuzzState.h"

#include "core/AlsExport.h"
#include "core/AlsImport.h"
#include "core/FlmFormat.h"
#include "core/FlmImport.h"
#include "core/DirectWaveState.h"
#include "core/Effects.h"
#include "core/EquoFx.h"
#include "core/FlEffects.h"
#include "core/FlpExport.h"
#include "core/FlpImport.h"
#include "core/Fpc.h"
#include "core/FruityDance.h"
#include "core/FruityVocoder.h"
#include "core/GrossBeat.h"
#include "core/HardcoreFx.h"
#include "core/Inflate.h"
#include "core/Instruments.h"
#include "core/LovePhilter.h"
#include "core/NativeEngines.h"
#include "core/Slicex.h"
#include "core/ShowcaseSong.h"
#include "core/SoundFont.h"
#include "core/WaveTraveller.h"
#include "core/XmlLite.h"
#include "flp/Flp.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <vector>

namespace
{
std::vector<std::uint8_t> readFile (const char* path)
{
    std::ifstream in (path, std::ios::binary);
    return std::vector<std::uint8_t> ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
}

void writeFile (const std::string& path, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream (path, std::ios::binary).write ((const char*) bytes.data(), (std::streamsize) bytes.size());
}

std::uint64_t hash (const std::vector<std::uint8_t>& b)
{
    std::uint64_t h = 1469598103934665603ull;
    for (auto c : b)
        h = (h ^ c) * 1099511628211ull;
    return h;
}

struct Named
{
    std::uint8_t type;
    std::string name;
    std::vector<std::uint8_t> state;
};
// Little-endian bytes, one after the other.
struct Bytes
{
    std::vector<std::uint8_t> d;
    Bytes& raw (const std::vector<std::uint8_t>& v) { return d.insert (d.end(), v.begin(), v.end()), *this; }
    Bytes& text (const std::string& t) { return d.insert (d.end(), t.begin(), t.end()), *this; }
    Bytes& zeros (std::size_t n) { return d.resize (d.size() + n, 0), *this; }
    Bytes& u8 (int v) { return d.push_back ((std::uint8_t) v), *this; }
    Bytes& i32 (int v) { return bits ((std::uint32_t) v); }
    Bytes& f32 (float v) { return bits (std::bit_cast<std::uint32_t> (v)); }
    Bytes& f64 (double v) { return bits (std::bit_cast<std::uint64_t> (v)); }

private:
    template <typename Word>
    Bytes& bits (Word v)
    {
        for (std::size_t b = 0; b < sizeof (v); ++b)
            d.push_back ((std::uint8_t) (v >> (8 * b)));
        return *this;
    }
};

// What LYNX's own writers make of its own defaults, and the smallest state of the other plug-ins' formats: no FL Studio file is
// read (no path of the access exists)
std::vector<Named> ownStates()
{
    using namespace lynx;
    std::vector<Named> out;
    for (const auto kind : flpexport::freshNativeKinds())
        for (const float at : { -1.0f, 0.0f, 0.37f, 1.0f }) // (-1: the defaults)
        {
            auto slot = makeEffectSlot (kind);
            if (at >= 0.0f)
                for (int i = 0; i < (int) effectInfo (kind).params.size() && i < (int) slot.params.size(); ++i)
                    slot.params[(std::size_t) i] = at;
            if (auto w = flpexport::freshNativeState (slot))
                out.push_back ({ 1, w->first, w->second });
        }
    natives::FlAccess none;
    none.fileExists = [] (const std::string&) { return false; };
    none.readFile = [] (const std::string&) { return std::vector<std::uint8_t> {}; };
    for (const auto& e : natives::instrumentEngines())
        if (const auto c = natives::makeChannel (e.kind, none); c && ! c->pluginState.empty())
            if (const auto name = flpexport::flGeneratorName (*c); ! name.empty())
                out.push_back ({ 2, name, c->pluginState.vec() });
    // Image-Line's "SSLF" records of floats: Pitcher (33 values, the note mask, the port) and Effector (64 reserved, 12 values)
    const auto record = [] (std::size_t size, const char* tag) {
        std::vector<std::uint8_t> d (size, 0);
        std::copy_n ("SSLF", 4, d.begin());
        std::copy_n (tag, 4, d.begin() + 8);
        return d;
    };
    out.push_back ({ 1, "Pitcher", record (12 + 33 * 4 + 12 + 4, "1RTP") });
    out.push_back ({ 1, "Effector", record (12 + 76 * 4, "10XF") });
    // plug-ins whose readers want more than zeros: the smallest state each one's format allows, a few settings in it (no file of
    // FL Studio's is needed; the version words and sizes are the readers' own)
    const auto zeros = [&out] (std::uint8_t type, const char* name, std::uint32_t version, std::size_t size) {
        std::vector<std::uint8_t> d (size, 0);
        for (std::size_t b = 0; b < 4; ++b)
            d[b] = (std::uint8_t) (version >> (8 * b));
        out.push_back ({ type, name, d });
    };
    struct Zeros
    {
        std::uint8_t type;
        const char* name;
        std::uint32_t version;
        std::size_t size;
    };
    constexpr std::size_t equoSize = 4 + (std::size_t) equofx::numBands * equofx::numTargets * 8 + 0xD14 + 0x14 + 0x17;
    for (const auto& z : { Zeros { 1, "Distructor", 5, 800 }, Zeros { 1, "Distructor", 1, 800 }, Zeros { 1, "EQUO", 3, equoSize }, Zeros { 1, "EQUO", 4, equoSize + 8 },
                           Zeros { 1, "Edison", 2, 28 }, Zeros { 1, "Edison", 0, 200 }, Zeros { 1, "Frequency Splitter", 1, 60 }, Zeros { 1, "Fruity Delay Bank", 15, 800 },
                           Zeros { 1, "Fruity Delay Bank", 16, 800 }, Zeros { 1, "Fruity Formula Controller", 1, 200 }, Zeros { 1, "Fruity Mute 2", 1, 12 },
                           Zeros { 1, "Fruity Parametric EQ 2", 1, 148 }, Zeros { 1, "Fruity Parametric EQ 2", 2, 200 }, Zeros { 1, "Fruity Peak Controller", 1, 40 },
                           Zeros { 1, "Fruity Scratcher", 0xF4628, 64 }, Zeros { 1, "Fruity Scratcher", 0xF462A, 80 }, Zeros { 1, "Maximus", 1, 240 },
                           Zeros { 1, "Multiband Delay", 2, 20 }, Zeros { 1, "Multiband Delay", 4, 200 }, Zeros { 1, "Soundgoodizer", 1, 12 },
                           Zeros { 1, "Transmitter", 2, 172 }, Zeros { 1, "Transmitter", 3, 200 }, Zeros { 2, "Fruity Dance", 1, 40 },
                           Zeros { 2, "Fruity DrumSynth Live", 1, 8 + 0x240 + 24 * 38 * 4 }, Zeros { 2, "Fruity Envelope Controller", 1, 1000 },
                           Zeros { 2, "Fruity Envelope Controller", 2, 1000 } })
        zeros (z.type, z.name, z.version, z.size);
    {
        Bytes w; // Hardcore: a tag, then 50 floats
        w.text ("SSLF").i32 (204).text ("1RCH");
        for (int i = 0; i < hardcore::numParams; ++i)
            w.f32 (0.5f);
        out.push_back ({ 1, "Hardcore", w.d });
    }
    {
        Bytes w; // Fruity Vocoder: 4 bands, their levels, 12 controls
        w.i32 (2).i32 (4).i32 (2).i32 (0).u8 (0);
        for (int i = 0; i < 4 + fvocoder::controls; ++i)
            w.i32 (64);
        out.push_back ({ 1, "Fruity Vocoder", w.d });
    }
    {
        // Newtone: records (id, 64-bit size, bytes): the options, the project as XML, the sample's path
        const auto xml = std::string ("<?xml version=\"1.0\"?><project><track><note start=\"0\" end=\"1\" pitch=\"60\"/></track></project>");
        Bytes w;
        w.i32 (0).i32 (1).i32 (12).i32 (0).i32 (800).i32 (600).i32 (1);
        w.i32 (2).i32 ((int) xml.size() + 9).i32 (0).text ("VC2!").i32 ((int) xml.size() + 1).text (xml).u8 (0);
        w.i32 (3).i32 (5).i32 (0).text ("a.wav");
        out.push_back ({ 1, "Newtone", w.d });
    }
    {
        Bytes w; // Control Surface: a panel of a knob and a slider (records: 32-bit id, 64-bit size)
        w.i32 (1);
        for (int k = 0; k < 2; ++k)
            w.i32 (0x834).i32 (4).i32 (0).i32 (k * 2).i32 (0x838).i32 (16).i32 (0).f32 (10.0f + 60.0f * (float) k).f32 (10.0f).f32 (50.0f).f32 (50.0f).i32 (0x836).i32 (12).i32 (0).f32 (0.5f).i32 (0).i32 (k).i32 (0x835).i32 (0).i32 (0);
        out.push_back ({ 1, "Control Surface", w.d });
    }
    {
        Bytes w; // Wave Candy: a title, the font, its height, four bytes, the display's mode
        w.u8 (5).text ("Title").u8 (6).text ("Tahoma").i32 (-11).i32 (0).i32 (2);
        out.push_back ({ 1, "Wave Candy", w.d });
    }
    for (const int version : { 11, 15 })
    {
        // Fruity Convolver: controls, an embedded WAV of 32 samples, the editor's header, five envelopes, flags, knobs
        Bytes wav;
        wav.text ("RIFF").i32 (36 + 64).text ("WAVEfmt ").i32 (16).i32 (0x00010001).i32 (44100).i32 (88200).i32 (0x00100002).text ("data").i32 (64);
        for (int i = 0; i < 16; ++i)
            wav.i32 (i == 0 ? 0x4000 : 0);
        Bytes w;
        w.i32 (version == 15 ? 0xf0003 : version).i32 (128).i32 (128).i32 (0).i32 (0).u8 (0).u8 (0).i32 ((int) wav.d.size()).raw (wav.d).zeros (0x24);
        for (int e = 0; e < 5; ++e)
        {
            w.i32 (3).i32 (2).i32 (2);
            for (int i = 0; i < 2; ++i)
                w.f64 (i).f64 (0.5).f32 (0.0f).i32 (2);
            w.zeros (20);
        }
        w.i32 (0).zeros (version > 14 ? 4 : 0);
        for (int i = 0; i < 5; ++i)
            w.i32 (500);
        out.push_back ({ 1, "Fruity Convolver", w.d });
    }
    {
        grossbeat::State st;
        st.params = { 0, 0, 256, 256, 1765, 5000, 0, 0, 0x10000 };
        for (auto& slot : st.slots)
            slot.points = { grossbeat::Point { 0.0, 1.0f, 0.0f, 2 }, grossbeat::Point { 4.0, 0.5f, 0.0f, 2 } };
        out.push_back ({ 1, "Gross Beat", grossbeat::writeState (st) });
    }
    {
        philter::Doc doc; // Fruity Love Philter: eight filter units with their envelopes
        doc.versionWord = 11;
        doc.version = 11;
        doc.head.assign (24 + 0x21 + 1 + 4 + 1, 0);
        const auto line = [] (philter::DocEnv& e) { e.pts = { philter::DocPoint { 0.0, 0.0, 0.0f, 0, {} }, philter::DocPoint { 1.0, 1.0, 0.0f, 0, {} } }; };
        for (auto& u : doc.u)
        {
            line (u.ws);
            for (auto& a : u.art)
            {
                for (auto& e : a.pat)
                    line (e);
                line (a.lfo);
                a.lfoKnobs.assign (5, 100);
                for (auto& m : a.maps)
                    line (m);
            }
        }
        out.push_back ({ 1, "Fruity Love Philter", philter::writeDoc (doc) });
    }
    out.push_back ({ 2, "Wave Traveller", wavetrav::writeState (wavetrav::defaultState()) });
    out.push_back ({ 2, "Fruity Keyboard Controller", Bytes().i32 (3).i32 (32).i32 (32).zeros (542).d });
    for (const int version : { 13, 15 }) // (15 renumbered the stretching method)
    {
        Bytes w; // Fruity Slicer: length, tempo, pitch, stretching, a path and four slices
        w.i32 (version).f32 (4.0f).f32 (120.0f).i32 (0).i32 (0).i32 (2).i32 (0).i32 (0).u8 (5).text ("a.wav").i32 (4);
        for (int i = 0; i < 4; ++i)
            w.u8 (1).text ("s").i32 (1000 * i).i32 (60 + i).f32 ((float) i).u8 (0);
        w.u8 (0).i32 (60).u8 (0).i32 (44100).u8 (1).u8 (1).u8 (1).zeros (16);
        out.push_back ({ 2, "Fruity Slicer", w.d });
    }
    {
        Bytes w; // Fruity Slicer 2, version 4: one track of a short stored sample with two slices
        w.text ("slc1").i32 (4).i32 (1).i32 (1).i32 (0).i32 (8).f32 (0.5f).u8 (0).f32 (0.0f).i32 (60);
        w.i32 (0).f32 (1.0f).f32 (0.0f).i32 (0).f32 (0.0f).i32 (0).u8 (0).i32 (0).f32 (1.0f).f32 (0.0f).i32 (0).i32 (0).i32 (5).text ("a.wav").i32 (2);
        w.f32 (120.0f).i32 (-1).f32 (0.0f).i32 (1).i32 (32).i32 (1).i32 (44100);
        for (int i = 0; i < 32; ++i)
            w.f32 (0.1f);
        for (int i = 0; i < 2; ++i)
        {
            w.i32 (0).i32 (60 + i).i32 (16 * i).i32 (16 * i + 16).f32 (1.0f).f32 (0.0f).i32 (0).f32 (0.0f).u8 (0).f32 (0.01f).i32 (0);
            for (int k = 0; k < 7; ++k)
                w.f32 (0.5f);
            w.i32 (1).text ("s");
        }
        w.i32 (0);
        out.push_back ({ 2, "Fruity Slicer 2", w.d });
    }
    {
        // Patcher, version 4: one effect node with a parameter port, the input and output pins and the cables between them
        const auto chunk = [] (std::uint32_t id, const Bytes& body) { return Bytes().i32 ((int) id).i32 ((int) body.d.size()).i32 (0).raw (body.d); };
        const auto u16 = [] (const std::string& t) {
            Bytes w;
            for (const auto c : t)
                w.u8 ((std::uint8_t) c).u8 (0);
            return w.zeros (2);
        };
        const auto balance = std::find_if (out.begin(), out.end(), [] (const Named& n) { return n.name == "Fruity Balance"; });
        Bytes node;
        node.raw (chunk (5000, Bytes().i32 (1).i32 (7).i32 (0).i32 (0)).d).raw (chunk (5008, u16 ("Fruity Balance")).d);
        if (balance != out.end())
            node.raw (chunk (5005, Bytes().raw (balance->state)).d);
        node.raw (chunk (5009, Bytes().i32 (0).i32 (0).i32 (11).i32 (0).i32 (0)).d).raw (chunk (5009, Bytes().i32 (0).i32 (0).i32 (12).i32 (0).i32 (1)).d);
        node.raw (chunk (5009, Bytes().i32 (2).i32 (1).i32 (13).i32 (0).i32 (0)).d);
        const auto pin = [] (int id, bool in) { return Bytes().i32 (id).i32 (0).i32 (0).i32 (in ? 1 : 0).u8 (0).i32 (0); };
        const auto cable = [] (int to, int from) { return Bytes().i32 (to).i32 (0).i32 (from).i32 (0).f32 (1.0f).i32 (2).u8 (0); };
        Bytes w;
        w.i32 (4).raw (chunk (0, node).d);
        w.raw (chunk (0, chunk (1400, pin (1, true))).d).raw (chunk (0, chunk (1400, pin (2, false))).d);
        w.raw (chunk (0, chunk (1300, cable (11, 1))).d).raw (chunk (0, chunk (1300, cable (2, 12))).d);
        w.raw (chunk (1600, Bytes().i32 (7).i32 (0).f32 (100.0f).f32 (50.0f)).d).raw (chunk (1100, Bytes().i32 (13).i32 (0).i32 (0)).d);
        out.push_back ({ 1, "Patcher", w.d });
        out.push_back ({ 2, "Patcher", w.d });
    }
    {
        // FPC: FL's empty kit cut to two pads, a sample on each; DirectWave: one program of two zones
        auto kit = fpc::emptyKit();
        kit.pads.resize (2);
        for (auto& pad : kit.pads)
            pad.layers.at (0).path = u"C:\\a.wav";
        out.push_back ({ 2, "FPC", fpc::write (kit) });
        auto doc = dw::freshDoc();
        int programs = 0;
        std::erase_if (doc.top, [&programs] (const dw::Node& n) { return n.id == 1 && programs++ > 0; });
        auto program = dw::program (doc, 0);
        for (int i = 0; i < 2; ++i)
            program.zones.push_back (dw::newZone ("C:\\a.wav", "a", 44100, 1, 44100.0f, 16, 60 + i, 60 + i, 60 + i));
        dw::setProgram (doc, 0, program);
        out.push_back ({ 2, "DirectWave", dw::writeDoc (doc) });
    }
    {
        // Dashboard: two parameters, a record that says where one goes, a panel with a knob on it
        Bytes control, w;
        const auto str = [] (Bytes& b, const std::string& t) -> Bytes& { return b.u8 ((int) t.size()).text (t); };
        str (str (control, "Knob"), "").i32 (10).i32 (10).i32 (40).i32 (40);
        w.i32 (2).zeros (24).i32 (2).i32 (64).i32 (64).i32 (1);
        w.u8 (4).text ("Knob").zeros (0x40 - 5).i32 (0).i32 (0).i32 (0).i32 (127).zeros (81 - 0x50);
        w.i32 (2).i32 (0).u8 (0).u8 (0).u8 (0).u8 (0).i32 (0).i32 (200).i32 (100).i32 (0).zeros (64).i32 (1);
        w.u8 (1).u8 (0).i32 ((int) control.d.size()).raw (control.d).zeros (16);
        out.push_back ({ 2, "Dashboard", w.d });
    }
    // the rest: for each version word the smallest state of zeros the reader takes (three sizes at most)
    std::set<std::string> written;
    for (const auto& s : out)
        written.insert (s.name);
    for (const char* name : { "Fruity X-Y Controller", "Fruity X-Y-Z Controller", "Transporter", "Vocodex" })
    {
        std::set<std::size_t> sizes;
        const auto takes = [&] (const std::vector<std::uint8_t>& d) {
            try
            {
                return effectFromFl (name, d, 120.0).has_value();
            }
            catch (const std::exception&)
            {
                return false;
            }
        };
        for (int version = 0; version <= 12 && sizes.size() < 3 && ! written.count (name); ++version)
            for (std::size_t n = 8; n <= 800; ++n)
            {
                std::vector<std::uint8_t> d (n, 0);
                d[0] = (std::uint8_t) version;
                if (! takes (d))
                    continue;
                if (d.size() % 4 != 0) // (whole words, where the reader takes those too)
                    if (auto whole = d; whole.resize ((n + 3) / 4 * 4), takes (whole))
                        d = whole;
                if (sizes.insert (d.size()).second)
                    out.push_back ({ 1, name, d });
                break;
            }
        if (sizes.empty() && ! written.count (name))
            std::fprintf (stderr, "fuzz_seeds: no state of zeros for %s\n", name);
    }
    // generators with a reader of their own that are no instrument engine: nobody made a state of them, so the fuzzer and not this
    // list found Fruity Dance's overflow (round 192d). States of zeros in three sizes, for two versions
    for (const char* name : { "Fruity Granulizer", "Fruity Soundfont Player", "Fruity Video Player", "Fruity Voltage Controller", "MIDI Out",
                              "SoundFont Player" })
        for (const std::uint8_t version : { 1, 2 })
            for (const std::size_t n : { 40, 200, 800 })
                zeros (2, name, version, n);
    return out;
}
// ---- Ableton Live sets (fuzz_als). The reader wants XML with Live's own element names, which a fuzzer never guesses: without a seed four
// million runs stayed in the XML parser (round 192d). The devices' names come from the readers' source, the names inside them from
// the reader itself (xml::lookedFor: what it looked for and didn't find); nothing of a set of Live's is used.
struct LiveNames
{
    std::map<std::string, LiveNames> kids;
    // (every element as a parameter with a value and as a plain value: the reader takes the one it knows; N = its place in `nodes`)
    std::string xml (const std::string& value, std::vector<LiveNames*>* nodes = nullptr)
    {
        std::string out;
        for (auto& [name, kid] : kids)
        {
            out += "<" + name + " Value=\"" + value + "\"";
            if (nodes != nullptr)
            {
                out += " N=\"" + std::to_string (nodes->size()) + "\"";
                nodes->push_back (&kid);
            }
            out += "><Manual Value=\"" + value + "\" />" + kid.xml (value, nodes) + "</" + name + ">";
        }
        return out;
    }
};

// The devices named in the readers (tag == "Eq8").
std::set<std::string> liveDevices (const std::vector<std::string>& sources)
{
    static const std::regex tag ("tag == \"([A-Za-z0-9]+)\"");
    std::set<std::string> found;
    for (const auto& text : sources)
        for (std::sregex_iterator it (text.begin(), text.end(), tag), end; it != end; ++it)
            if (const auto name = (*it)[1].str(); ! name.ends_with ("Branch") && ! name.starts_with ("MxDevice")) // (a rack's chain, Max: no device LYNX reads)
                found.insert (name);
    return found;
}

// A set of one MIDI and one audio track with the device on both, a clip on the first and an envelope on the second.
std::string liveSet (const std::string& tag, LiveNames& names, const std::string& value, std::vector<LiveNames*>* nodes = nullptr)
{
    const auto v = [] (const std::string& name, const std::string& x) { return "<" + name + " Value=\"" + x + "\" />"; };
    const std::string synth = tag.starts_with ("Midi") ? "<Drift Id=\"2\"><Oscillator1_Type><Manual Value=\"1\" /></Oscillator1_Type><Filter_Frequency><Manual Value=\"500\" /></Filter_Frequency><Envelope1_Attack><Manual "
                                                         "Value=\"0.01\" /></Envelope1_Attack></Drift>" : ""; // (its notes need an instrument)
    if (nodes != nullptr)
        *nodes = { &names };
    const auto device = "<" + tag + " Id=\"1\"" + (nodes != nullptr ? " N=\"0\"" : "") + "><On><Manual Value=\"true\" /></On>" + names.xml (value, nodes) + "</" + tag + ">";
    const std::string mixer = "<Mixer><Volume><Manual Value=\"1\" /><AutomationTarget Id=\"100\" /></Volume><Pan><Manual Value=\"0\" /></Pan></Mixer>";
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12117\" Creator=\"LYNX\"><LiveSet><Tracks><MidiTrack Id=\"10\"><DeviceChain>"
         + mixer + "<MainSequencer><ClipTimeable><ArrangerAutomation><Events><MidiClip Id=\"0\" Time=\"0\">" + v ("CurrentStart", "0") + v ("CurrentEnd", "4") + "<Loop>"
         + v ("LoopStart", "0") + v ("LoopEnd", "4") + v ("LoopOn", "true") + "</Loop><Notes><KeyTracks><KeyTrack Id=\"0\"><Notes><MidiNoteEvent Time=\"0\" Duration=\"1\" Velocity=\"100\" /></Notes>"
         + v ("MidiKey", "60") + "</KeyTrack></KeyTracks></Notes></MidiClip></Events></ArrangerAutomation></ClipTimeable></MainSequencer><DeviceChain><Devices>" + device
         + synth + "</Devices></DeviceChain></DeviceChain></MidiTrack><AudioTrack Id=\"20\"><DeviceChain>" + mixer + "<DeviceChain><Devices>" + device
         + "</Devices></DeviceChain></DeviceChain></AudioTrack></Tracks><MainTrack><DeviceChain><Mixer><Tempo><Manual Value=\"120\" /></Tempo></Mixer></DeviceChain></MainTrack></LiveSet></Ableton>\n";
}

// (LYNX keeps a device's own text to write it back unchanged: it says nothing about what was read)
void forgetOrigin (lynx::EffectSlot& e)
{
    e.liveOrigin = {};
    for (auto& node : e.patcher.nodes)
    {
        node.channel.liveOrigin = {};
        for (auto& inner : node.channel.patcher.nodes)
            forgetOrigin (inner.effect), inner.channel.liveOrigin = {};
        forgetOrigin (node.effect);
    }
}

bool sameSound (const lynx::Song& a, const lynx::Song& b) { return a.channels == b.channels && a.mixer == b.mixer && a.patterns == b.patterns; }

std::optional<lynx::Song> liveSong (const std::string& set)
{
    lynx::xml::Document document;
    lynx::AlsImportOptions options;
    options.common = lynx::fuzz::samplesExist(); // (Simpler and Sampler stop where their sample is missing)
    auto song = document.parse (set) ? lynx::importAlsXml (document, options) : std::nullopt;
    if (! song)
        return song;
    for (std::size_t i = 0; i < song->channels.size(); ++i)
    {
        lynx::EffectSlot rack;
        rack.patcher.nodes = song->channels[i].patcher.nodes;
        forgetOrigin (rack);
        song->channels[i].patcher.nodes = rack.patcher.nodes;
        song->channels[i].liveOrigin = {};
    }
    for (std::size_t i = 0; i < song->mixer.size(); ++i)
        for (std::size_t k = 0; k < song->mixer[i].effects.size(); ++k)
            forgetOrigin (song->mixer[i].effects[k]);
    return song;
}

// Every name a device's reader looks for: a set without any, then with the ones it missed, until it misses none.
std::vector<LiveNames*> liveNodes;
int liveMissed = 0;
LiveNames learned (const std::string& tag)
{
    LiveNames names;
    lynx::xml::lookedFor = [] (const lynx::xml::Element& where, std::string_view name) {
        const auto n = where.attr ("N");
        if (n.empty() || name == "Manual" || name == "On" || name.find_first_not_of ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.") != std::string_view::npos)
            return;
        liveMissed += liveNodes[(std::size_t) std::stoi (n)]->kids.try_emplace (std::string (name)).second;
    };
    for (int round = 0; round < 12; ++round)
    {
        liveMissed = 0;
        for (const char* value : { "1", "0", "0.25", "2", "3", "5", "16" })
            (void) liveSong (liveSet (tag, names, value, &liveNodes));
        if (liveMissed == 0)
            break;
    }
    lynx::xml::lookedFor = nullptr;
    return names;
}

// The names whose values change what is read.
LiveNames trimmed (const std::string& tag, LiveNames names)
{
    const std::vector<std::string> values { "1", "0.25", "3" };
    std::vector<std::optional<lynx::Song>> whole;
    for (const auto& v : values)
        whole.push_back (liveSong (liveSet (tag, names, v)));
    const auto same = [&] {
        for (std::size_t i = 0; i < values.size(); ++i)
            if (const auto song = liveSong (liveSet (tag, names, values[i])); song.has_value() != whole[i].has_value() || (song && ! sameSound (*song, *whole[i])))
                return false;
        return true;
    };
    const std::function<void (LiveNames&)> trim = [&] (LiveNames& node) {
        std::vector<std::string> keys;
        for (const auto& [name, kid] : node.kids)
            keys.push_back (name);
        const std::function<void (std::size_t, std::size_t)> without = [&] (std::size_t from, std::size_t to) {
            if (from >= to)
                return;
            const auto before = node.kids;
            for (auto k = from; k < to; ++k)
                node.kids.erase (keys[k]);
            if (same())
                return;
            node.kids = before;
            if (to - from == 1)
                return;
            without (from, (from + to) / 2);
            without ((from + to) / 2, to);
        };
        without (0, keys.size());
        for (auto& [name, kid] : node.kids)
            trim (kid);
    };
    trim (names);
    return names;
}

// ---- FL Studio Mobile songs (fuzz_flm): one song for each module LYNX knows by name, on a rack with a note lane, a drum lane and automation.
namespace flm = lynx::flm;
flm::Project mobileSong (std::uint32_t type, float value)
{
    const auto module = [&] (std::uint32_t t, std::uint32_t id) {
        flm::Module m;
        m.type = t;
        m.instanceId = id;
        m.params.assign (160, value);
        m.reserved.assign (3, value);
        return m;
    };
    std::uint32_t synth = 0;
    while (synth < 1000 && ! (flm::moduleName (synth) != nullptr && flm::isGenerator (synth)))
        ++synth;
    flm::Project p;
    p.tempo = 120.0;
    flm::Rack rack;
    rack.params.assign (6, 0.5f);
    flm::SampleRef sample; // (the drum lane's kit)
    sample.name = sample.path = "kick.wav";
    sample.root = "@L@";
    sample.params.assign (flm::samplepad::count, 0.5f);
    rack.kit.assign (64, sample);
    const auto category = flm::moduleCategory (type);
    if (category == flm::ModuleCategory::noteEffect)
        rack.modules = { module (type, 1), module (synth, 2) };
    else if (category == flm::ModuleCategory::generator)
        rack.modules = { module (type, 1) };
    else
        rack.modules = { module (synth, 2), module (type, 1) };
    flm::Channel channel;
    channel.name = "Song";
    for (const std::uint32_t kind : { 0u, 3u, 1u })
    {
        flm::Lane lane;
        lane.rawKind = kind;
        lane.swing = 0.5;
        if (kind == 1)
            lane.targetModule = 1, lane.targetParam = 1;
        flm::Clip clip;
        clip.length = clip.loopLength = clip.sourceLength = 4.0;
        for (std::uint32_t k = 0; k < 4; ++k)
        {
            flm::Event e;
            e.tick = 32 * k;
            e.length = 0.5;
            e.key = kind == 1 ? 2 : (int) (60 + k);
            e.repeat = 2;
            clip.events.push_back (e);
        }
        lane.clips.push_back (clip);
        channel.lanes.push_back (lane);
    }
    p.racks.push_back (rack);
    p.channels.push_back (channel);
    return p;
}

std::optional<lynx::Song> mobileRead (const flm::Project& p)
{
    lynx::FlmImportOptions options;
    options.common = lynx::fuzz::samplesExist();
    std::string error;
    return lynx::importFlm (flm::write (p), options, &error);
}

// A state and every copy of it with one word replaced by `word`. Some plug-ins keep theirs packed (a zlib stream behind the version
// word): there the words inside are replaced and packed again, since damage to the stream itself only breaks the stream.
template <typename Fn>
bool replaceWords (const std::vector<std::uint8_t>& state, std::uint32_t word, std::size_t most, Fn&& each)
{
    const auto put = [word] (std::vector<std::uint8_t>& d, std::size_t at) {
        for (std::size_t b = 0; b < 4; ++b)
            d[at + b] = (std::uint8_t) (word >> (8 * b));
    };
    const auto through = [&] (const std::vector<std::uint8_t>& bytes, std::size_t first, const auto& pack) {
        // (a state's settings come first; a big one goes on with samples and tables. Odd-sized states have single bytes between
        // their words, so every place counts there)
        const auto n = std::min (bytes.size(), most);
        for (std::size_t at = 0; at + 4 <= n; at += bytes.size() % 4 == 0 ? 4 : 1)
        {
            auto d = bytes;
            put (d, at);
            if (each (pack (d)))
                return true;
        }
        auto all = bytes; // (the version word stays)
        for (std::size_t at = first; at + 4 <= n; at += 4)
            put (all, at);
        return (bool) each (pack (all));
    };
    if (through (state, 4, [] (const std::vector<std::uint8_t>& d) { return d; }))
        return true;
    for (std::size_t at = 0; at + 8 < std::min<std::size_t> (state.size(), 32); ++at)
        if (state[at] == 0x78)
            if (const auto body = lynx::inflateZlib (state.data() + at, state.size() - at); body && body->size() >= 8)
                return through (*body, 0, [&] (const std::vector<std::uint8_t>& d) {
                    std::vector<std::uint8_t> whole (state.begin(), state.begin() + (std::ptrdiff_t) at);
                    const auto packed = lynx::zlibStored (d);
                    whole.insert (whole.end(), packed.begin(), packed.end());
                    return whole;
                });
    return false;
}

// Does a reader take this state in? Some other word in it has to change what LYNX makes of it: a state that is refused (its version
// word) gives the plug-in's defaults, whatever it holds, and a damaged copy of it tests nothing. (An engine that keeps the
// bytes and reads them when it plays counts by its kind: FL's own instrument, not the synth that stands in for it.)
bool isRead (const Named& s)
{
    using namespace lynx;
    const auto channelOf = [] (const std::string& name, const std::vector<std::uint8_t>& state) -> std::optional<ChannelDef> {
        flp::Project project;
        project.version = "25.2.0.5000";
        project.versionNumber = 25'002'000u;
        flp::Channel c;
        c.type = flp::ChannelType::instrument;
        c.name = c.pluginName = name;
        c.pluginState = state;
        project.channels.push_back (c);
        try
        {
            auto song = importFlp (project, fuzz::isSampler (name) ? fuzz::samplesExist() : fuzz::noFiles());
            if (song.channels.empty())
                return std::nullopt;
            song.channels[0].pluginState = {};
            song.channels[0].flOrigin = {};
            return song.channels[0];
        }
        catch (const std::exception&)
        {
            return std::nullopt;
        }
    };
    const auto slotOf = [] (const std::string& name, const std::vector<std::uint8_t>& state) -> std::optional<EffectSlot> {
        try
        {
            auto slot = effectFromFl (name, state, 120.0, [] (const std::string&) { return std::vector<std::uint8_t> {}; });
            if (slot)
            {
                slot->state = {};
                slot->flOrigin = {};
            }
            return slot;
        }
        catch (const std::exception&)
        {
            return std::nullopt;
        }
    };
    const auto differs = [&s] (const auto& read) {
        const auto base = read (s.name, s.state);
        for (const std::uint32_t word : { 1u, 3u, 100u, 0x3f000000u, 0x42c80000u })
            if (replaceWords (s.state, word, 1600, [&] (const std::vector<std::uint8_t>& d) {
                    const auto other = read (s.name, d);
                    return other.has_value() != base.has_value() || (base && ! (*other == *base));
                }))
                return true;
        return false;
    };
    if (s.type == 1)
        return differs (slotOf);
    // (two whose settings stay in the state, read again by the channel's editor or its engine)
    if (s.name == "Fruity Dance")
        return dance::fromFl (s.state).has_value();
    if (s.name == "Slicex")
        return slicex::parse (s.state).has_value();
    const auto c = channelOf (s.name, s.state);
    return (c && c->instrument != InstrumentKind::synth && c->instrument != InstrumentKind::sampler && c->instrument != InstrumentKind::plugin
            && channelOf (s.name, { 0 })->instrument != c->instrument)
        || differs (channelOf);
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf (stderr, "usage: fuzz_seeds flpstate|damaged|sf2 <out dir> [files...]\n");
        return 2;
    }
    const std::string mode = argv[1], out = argv[2];
    int written = 0;
    if (mode == "flpstate")
    {
        std::set<std::uint64_t> seen;
        const auto emit = [&] (std::uint8_t type, const std::string& name, const std::vector<std::uint8_t>& state) {
            if (name.empty() || name.size() > 60 || state.size() > (1u << 20))
                return;
            std::vector<std::uint8_t> seed { type };
            seed.insert (seed.end(), name.begin(), name.end());
            seed.push_back (0);
            seed.insert (seed.end(), state.begin(), state.end());
            if (seen.insert (hash (seed)).second)
                writeFile (out + "/s" + std::to_string (written++), seed);
        };
        for (const auto& s : ownStates())
            if (s.state.size() <= 4096)
                emit (s.type, s.name, s.state);
        for (int i = 3; i < argc; ++i)
        {
            const auto bytes = readFile (argv[i]);
            for (const bool preset : { false, true })
                try
                {
                    const auto project = flp::parseProject (bytes, preset);
                    for (const auto& c : project.channels)
                        if (! c.pluginState.empty())
                            emit ((std::uint8_t) c.type, c.pluginName, c.pluginState);
                    for (const auto& insert : project.mixer)
                        for (const auto& slot : insert.slots)
                            if (! slot.state.empty())
                                emit (1, slot.plugin, slot.state);
                    break;
                }
                catch (const std::exception&)
                {
                }
        }
    }
    else if (mode == "damaged")
    {
        // the ends of an int, and floats an int can't hold (as an int: huge values too; as a double's upper half: infinite)
        const std::uint32_t words[] { 0x80000000u, 0x7fffffffu, 0xffffffffu, 0x7f800000u, 0x7fc00000u, 0x7149f2cau, 0xf149f2cau, 0x7ff00000u };
        std::set<std::string> names, read;
        for (const auto& s : ownStates())
        {
            names.insert (s.name);
            if (! isRead (s)) // (a refused state is the same one whatever it holds)
                continue;
            read.insert (s.name);
            for (const auto w : words)
                replaceWords (s.state, w, 1600, [&] (const std::vector<std::uint8_t>& d) {
                    std::vector<std::uint8_t> f { s.type };
                    f.insert (f.end(), s.name.begin(), s.name.end());
                    f.push_back (0);
                    f.insert (f.end(), d.begin(), d.end());
                    writeFile (out + "/d" + std::to_string (written++), f);
                    return false;
                });
        }
        for (const auto& name : names)
            std::printf ("  %s%s\n", name.c_str(), read.count (name) ? "" : ": NOT READ (its reader refuses every state made here)");
        std::printf ("%d plug-ins, %d of them read\n", (int) names.size(), (int) read.size());
        if (read.size() != names.size())
        {
            std::fprintf (stderr, "fuzz_seeds: a plug-in without a state its reader takes in, see the list\n");
            return 1;
        }
    }
    else if (mode == "olddamaged")
    {
        // the same for the states of older versions, which some readers rewrite as they load. The version is the first word, or stands
        // behind a header (Kepler Exo): every small number near a state's start is lowered step by step, and each state its reader still
        // takes in is damaged, with its settings as they are and with all of them on (read here, as the Live sets)
        const auto put = [] (std::vector<std::uint8_t>& d, std::size_t at, std::uint32_t word) {
            for (std::size_t b = 0; b < 4; ++b)
                d[at + b] = (std::uint8_t) (word >> (8 * b));
        };
        const auto wordAt = [] (const std::vector<std::uint8_t>& d, std::size_t at) {
            std::uint32_t w = 0;
            for (std::size_t b = 0; b < 4; ++b)
                w |= (std::uint32_t) d[at + b] << (8 * b);
            return w;
        };
        std::set<std::string> plugins;
        std::set<std::uint64_t> seen;
        long versions = 0, damaged = 0;
        const auto damage = [&] (const Named& old, std::size_t from) {
            if (! seen.insert (hash (old.state) ^ std::hash<std::string> {} (old.name)).second || ! isRead (old))
                return;
            ++versions;
            plugins.insert (old.name);
            const auto n = std::min<std::size_t> (old.state.size(), from + 400);
            for (const std::uint32_t word : { 0x7149f2cau, 0xf149f2cau, 0x7fffffffu, 0x80000000u, 0x7fc00000u })
                for (std::size_t at = from; at + 4 <= n; at += old.state.size() % 4 == 0 ? 4 : 1)
                {
                    std::vector<std::uint8_t> f { old.type };
                    f.insert (f.end(), old.name.begin(), old.name.end());
                    f.push_back (0);
                    f.insert (f.end(), old.state.begin(), old.state.end());
                    put (f, old.name.size() + 2 + at, word);
                    (void) lynx::fuzz::readState (f.data(), f.size());
                    ++damaged;
                }
        };
        for (const auto& s : ownStates())
        {
            if (s.state.size() < 8 || ! isRead (s))
                continue;
            for (std::size_t at = 0; at + 8 <= std::min<std::size_t> (s.state.size(), 72); ++at)
                if (const auto stored = wordAt (s.state, at); stored >= 1 && stored <= 32)
                    for (std::uint32_t version = 0; version < stored; ++version)
                    {
                        auto old = s;
                        put (old.state, at, version);
                        damage (old, at + 4);
                        for (std::size_t k = at + 4; k + 4 <= std::min<std::size_t> (old.state.size(), at + 404); k += 4)
                            if (const auto value = std::bit_cast<float> (wordAt (old.state, k)); value == 0.0f || (std::abs (value) > 1.0e-6f && std::abs (value) < 1.0e6f))
                                put (old.state, k, 0x3f800000u);
                        damage (old, at + 4);
                    }
        }
        std::printf ("%d plug-ins with older states, %ld versions, %ld damaged older states\n", (int) plugins.size(), versions, damaged);
        if (plugins.size() < 20)
            return 1;
    }
    else if (mode == "als" || mode == "alsdamaged")
    {
        std::vector<std::string> sources;
        for (int i = 3; i < argc; ++i)
        {
            const auto bytes = readFile (argv[i]);
            sources.emplace_back (bytes.begin(), bytes.end());
        }
        const auto put = [&] (const std::string& set) { writeFile (out + "/a" + std::to_string (written++), std::vector<std::uint8_t> (set.begin(), set.end())); };
        const auto devices = liveDevices (sources);
        int read = 0, damaged = 0;
        for (const auto& tag : devices)
        {
            auto names = trimmed (tag, learned (tag));
            const auto set = liveSet (tag, names, "1");
            const auto one = liveSong (set), other = liveSong (liveSet (tag, names, "0.25"));
            const auto known = one && other && (tag == "SpectrumAnalyzer" || ! sameSound (*one, *other)); // (Spectrum: only a display, no value is read)
            read += known;
            // each value of the device: its element's own and its Manual's, on both tracks
            const auto first = set.find ("<" + tag + " Id"), onAudio = set.find ("<" + tag + " Id", set.find ("<AudioTrack Id")) - first;
            std::vector<std::size_t> places;
            for (auto at = set.find ("<Manual Value=\"1\"", first); at < set.find ("<AudioTrack Id"); at = set.find ("<Manual Value=\"1\"", at + 1))
                if (at < set.find ("</" + tag + "><", first))
                    places.push_back (at);
            std::printf ("  %s: %d values%s\n", tag.c_str(), (int) places.size(), known ? "" : ", NOT READ (they change nothing)");
            std::fflush (stdout);
            if (mode == "als")
            {
                put (set);
                continue;
            }
            // (read here and not written: a sanitizer build of this tool reports what goes wrong. All values at once, then one by one)
            for (const char* value : { "1e300", "-1e300", "2147483647", "-2147483648", "4294967296", "1e-300", "nan", "" })
            {
                (void) liveSong (liveSet (tag, names, value)), ++damaged;
                for (const auto place : places)
                {
                    auto d = set;
                    for (const auto track : { onAudio, (std::size_t) 0 }) // (from the end, so the places stay right)
                    {
                        d.replace (place + track + 15, 1, value);
                        d.replace (place + track - 3, 1, value); // (<Name Value="1"><Manual Value="1" />)
                    }
                    (void) liveSong (d), ++damaged;
                }
            }
        }
        if (mode == "als") // a whole song of LYNX's as a set
        {
            const auto whole = lynx::exportAls (lynx::makeShowcaseSong());
            writeFile (out + "/demo.als", whole.bytes);
            put (whole.xml);
        }
        std::printf ("%d devices, %d of them read, %d damaged sets\n", (int) devices.size(), read, damaged);
        if (devices.size() < 50 || read != (int) devices.size())
            return 1;
    }
    else if (mode == "flm" || mode == "flmdamaged")
    {
        // (as the Live sets: read here, a sanitizer build of this tool reports what goes wrong)
        int modules = 0, read = 0, damaged = 0;
        const float bad[] { 1.0e30f, -1.0e30f, 2147483648.0f, -2147483648.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() };
        for (std::uint32_t type = 0; type < 1000; ++type)
        {
            if (flm::moduleName (type) == nullptr)
                continue;
            ++modules;
            const auto one = mobileRead (mobileSong (type, 0.75f)), other = mobileRead (mobileSong (type, 0.25f));
            const auto known = one && other && ! sameSound (*one, *other);
            read += known;
            std::printf ("  %u %s%s\n", type, flm::moduleName (type), known ? "" : ": no parameter read");
            std::fflush (stdout);
            if (mode == "flm")
            {
                const auto bytes = flm::write (mobileSong (type, 0.75f));
                writeFile (out + "/m" + std::to_string (written++), bytes);
                continue;
            }
            for (const auto value : bad)
            {
                (void) mobileRead (mobileSong (type, value)), ++damaged;
                for (std::size_t k = 0; k < 160; ++k)
                    for (const float rest : { 0.75f, 0.0f })
                    {
                        auto p = mobileSong (type, rest);
                        for (auto& m : p.racks[0].modules)
                            if (m.type == type)
                                (k < 157 ? m.params[k] : m.reserved[k - 157]) = value;
                        (void) mobileRead (p), ++damaged;
                    }
            }
        }
        if (mode == "flmdamaged") // the song's own numbers
            for (const double value : { 1.0e300, -1.0e300, 4.0e9, -4.0e9, 1.0e-300, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity() })
                for (int field = 0; field < 17; ++field)
                {
                    auto p = mobileSong (0, 0.75f);
                    for (std::size_t c = 0; c < p.channels[0].lanes.size(); ++c)
                    {
                        auto& lane = p.channels[0].lanes[c];
                        auto& clip = lane.clips[0];
                        auto& e = clip.events[1];
                        const auto whole = value > 0 ? 0xFFFFFFFFu : 0x80000000u;
                        switch (field)
                        {
                            case 0: p.tempo = value; break;
                            case 1: clip.length = value; break;
                            case 2: clip.loopLength = value; break;
                            case 3: clip.offset = value; break;
                            case 4: clip.sourceLength = value; break;
                            case 5: lane.swing = value; break;
                            case 6: e.length = value; break;
                            case 7: e.tick = whole; break;
                            case 8: clip.startTick = whole; break;
                            case 9: e.key = (int) whole; break;
                            case 10: e.tick = whole, clip.length = clip.loopLength = 1.0e8; break;
                            case 11: p.racks[0].kit[61].stretch = value, p.racks[0].kit[61].stretchMode = 1; break;
                            case 12: p.racks[0].kit[61].pitch = value; break;
                            case 13: p.racks[0].kit[61].timeShift = value; break;
                            case 14: p.racks[0].kit[61].params.assign (flm::samplepad::count, (float) value); break;
                            case 15: p.racks[0].kit[61].cutGroup = p.racks[0].kit[61].outputChannel = (int) whole; break;
                            default: p.racks[0].params.assign (6, (float) value); break;
                        }
                    }
                    (void) mobileRead (p), ++damaged;
                }
        std::printf ("%d modules, %d of them read, %d damaged songs\n", modules, read, damaged);
        if (read < 30)
            return 1;
    }
    else if (mode == "sf2")
    {
        using lynx::sf::TestPreset;
        const std::vector<std::vector<TestPreset>> sets {
            { { "Piano", 0, 0 } },
            { { "Lead", 0, 80, 0, false }, { "Kit", 128, 0, 1, false } },
            { { "A", 0, 1 }, { "B", 0, 2, 3 }, { "C", 8, 1 } },
        };
        int layers = 1;
        for (const auto& s : sets)
            for (const int rate : { 22050, 8000 })
                writeFile (out + "/font" + std::to_string (written++) + ".sf2", lynx::sf::makeTestFont (s, layers++ % 4 + 1, rate));
        // with modulators (SoundFont 2.01 pmod / imod): routings, a replaced default, preset amounts that add
        TestPreset modded { "Mods", 0, 3 };
        modded.instMods = { { 0x00CA, 8, 0, 0, -2000.0f }, { 0x0081, 6, 0, 0, 100.0f }, { 0x0502, 48, 0x0081, 2, 480.0f }, { 0x020E, 52, 0x0010, 0, 0.0f },
                            { 0x0D02, 21, 0, 0, 1200.0f }, { 0x0003, 36, 0, 0, -600.0f } };
        modded.presetMods = { { 0x00CA, 8, 0, 0, -400.0f }, { 0x000D, 17, 0, 0, 300.0f } };
        writeFile (out + "/font" + std::to_string (written++) + ".sf2", lynx::sf::makeTestFont ({ modded, { "Plain", 0, 4 } }, 2, 22050));
    }
    std::printf ("%d seeds\n", written);
    return 0;
}
