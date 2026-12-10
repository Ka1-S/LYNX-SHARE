// --- Round 190xp (0.1.35, audit batch B11 "formats"): LV2_PATH, sample-file markers of AIFF / FLAC / RF64 and WAVs
// without the .wav name, the WAV export -> import marker round trip.

#include "core/AudioEdit.h"
#include "core/ExportOptions.h"
#include "core/Lv2Path.h"
#include "core/ModuleImport.h"
#include "core/RuntimeLibraryNames.h"

namespace fmt190xp
{
inline void be32 (std::vector<std::uint8_t>& v, std::uint32_t x)
{
    for (int s = 24; s >= 0; s -= 8)
        v.push_back ((std::uint8_t) (x >> s));
}
inline void be16 (std::vector<std::uint8_t>& v, std::uint16_t x)
{
    v.push_back ((std::uint8_t) (x >> 8));
    v.push_back ((std::uint8_t) x);
}
inline void tag (std::vector<std::uint8_t>& v, const char* t) { v.insert (v.end(), t, t + 4); }
inline void le32 (std::vector<std::uint8_t>& v, std::uint32_t x)
{
    for (int s = 0; s < 32; s += 8)
        v.push_back ((std::uint8_t) (x >> s));
}
inline void le16 (std::vector<std::uint8_t>& v, std::uint16_t x)
{
    v.push_back ((std::uint8_t) x);
    v.push_back ((std::uint8_t) (x >> 8));
}

// An AIFF of `frames` mono 16-bit frames of silence with three markers ("Intro" at 100, "Drop" at 400, id 3 unnamed at
// 700, id 4 at 900) and an INST sustain loop from marker 3 to marker 4 when `withLoop`; `form` = "AIFF" or "AIFC"
inline std::vector<std::uint8_t> aiff (std::uint32_t frames, bool withLoop, const char* form = "AIFF")
{
    std::vector<std::uint8_t> comm, mark, inst, ssnd;
    be16 (comm, 1);
    be32 (comm, frames);
    be16 (comm, 16);
    const std::uint8_t rate44100[10] = { 0x40, 0x0E, 0xAC, 0x44, 0, 0, 0, 0, 0, 0 }; // 44100 as an 80-bit float
    comm.insert (comm.end(), rate44100, rate44100 + 10);
    if (std::string (form) == "AIFC")
    {
        tag (comm, "NONE");
        comm.push_back (0); // (empty compression name: a pascal string, padded to even)
        comm.push_back (0);
    }
    be16 (mark, 4);
    auto marker = [&mark] (std::uint16_t id, std::uint32_t at, const std::string& name) {
        be16 (mark, id);
        be32 (mark, at);
        mark.push_back ((std::uint8_t) name.size());
        mark.insert (mark.end(), name.begin(), name.end());
        if ((1 + name.size()) % 2 != 0)
            mark.push_back (0);
    };
    marker (1, 100, "Intro");
    marker (2, 400, "Drop");
    marker (3, 700, "");
    marker (4, 900, "end");
    // INST: base note, detune, low / high note, low / high velocity, gain, then the sustain and release loops
    inst = { 60, 0, 0, 127, 1, 127, 0, 0 };
    be16 (inst, withLoop ? 1 : 0);
    be16 (inst, 3);
    be16 (inst, 4);
    be16 (inst, 0);
    be16 (inst, 0);
    be16 (inst, 0);
    be32 (ssnd, 0);
    be32 (ssnd, 0);
    ssnd.resize (ssnd.size() + frames * 2, 0);
    std::vector<std::uint8_t> body;
    tag (body, form);
    auto chunk = [&body] (const char* id, const std::vector<std::uint8_t>& c) {
        tag (body, id);
        be32 (body, (std::uint32_t) c.size());
        body.insert (body.end(), c.begin(), c.end());
        if (c.size() % 2 != 0)
            body.push_back (0);
    };
    chunk ("COMM", comm);
    chunk ("MARK", mark);
    chunk ("INST", inst);
    chunk ("SSND", ssnd);
    std::vector<std::uint8_t> file;
    tag (file, "FORM");
    be32 (file, (std::uint32_t) body.size());
    file.insert (file.end(), body.begin(), body.end());
    return file;
}

// a FLAC header with STREAMINFO and a CUESHEET of tracks 1 (offset 0, index 01 at 0), 2 (offset 1000, index 00 at 0
// and index 01 at 50) and the lead-out 170 at `frames`
inline std::vector<std::uint8_t> flacCues (std::uint64_t frames)
{
    std::vector<std::uint8_t> v;
    tag (v, "fLaC");
    v.push_back (0); // STREAMINFO, not last
    v.push_back (0);
    v.push_back (0);
    v.push_back (34);
    v.resize (v.size() + 34, 0);
    std::vector<std::uint8_t> cs (128 + 8 + 1 + 258, 0);
    cs.push_back (3); // tracks
    auto track = [&cs] (std::uint64_t offset, int number, std::vector<std::pair<std::uint64_t, int>> indexes) {
        for (int s = 56; s >= 0; s -= 8)
            cs.push_back ((std::uint8_t) (offset >> s));
        cs.push_back ((std::uint8_t) number);
        cs.resize (cs.size() + 12 + 1 + 13, 0); // ISRC, flags, reserved
        cs.push_back ((std::uint8_t) indexes.size());
        for (const auto& [at, n] : indexes)
        {
            for (int s = 56; s >= 0; s -= 8)
                cs.push_back ((std::uint8_t) (at >> s));
            cs.push_back ((std::uint8_t) n);
            cs.resize (cs.size() + 3, 0);
        }
    };
    track (0, 1, { { 0, 1 } });
    track (1000, 2, { { 0, 0 }, { 50, 1 } });
    track (frames, 170, {});
    v.push_back (0x80 | 5); // CUESHEET, last
    v.push_back ((std::uint8_t) (cs.size() >> 16));
    v.push_back ((std::uint8_t) (cs.size() >> 8));
    v.push_back ((std::uint8_t) cs.size());
    v.insert (v.end(), cs.begin(), cs.end());
    return v;
}

// A RIFF/WAVE (or RF64 with ds64) mono 16-bit file of `frames` frames of silence plus `extra` chunks after "data"
inline std::vector<std::uint8_t> wav (std::uint32_t frames, const std::vector<std::uint8_t>& extra, bool rf64 = false)
{
    std::vector<std::uint8_t> body;
    tag (body, "WAVE");
    if (rf64)
    {
        tag (body, "ds64");
        le32 (body, 28);
        for (int i = 0; i < 2; ++i)
            le32 (body, 0); // riff size (not checked)
        le32 (body, frames * 2); // data size, low then high
        le32 (body, 0);
        le32 (body, frames);
        le32 (body, 0);
        le32 (body, 0); // table length
    }
    tag (body, "fmt ");
    le32 (body, 16);
    le16 (body, 1);
    le16 (body, 1);
    le32 (body, 44100);
    le32 (body, 88200);
    le16 (body, 2);
    le16 (body, 16);
    tag (body, "data");
    le32 (body, rf64 ? 0xffffffffu : frames * 2);
    body.resize (body.size() + frames * 2, 0);
    body.insert (body.end(), extra.begin(), extra.end());
    if (rf64) // (ds64's RIFF size)
        for (int k = 0; k < 4; ++k)
            body[12 + (std::size_t) k] = (std::uint8_t) (body.size() >> (8 * k));
    std::vector<std::uint8_t> file;
    tag (file, rf64 ? "RF64" : "RIFF");
    le32 (file, rf64 ? 0xffffffffu : (std::uint32_t) body.size());
    file.insert (file.end(), body.begin(), body.end());
    return file;
}

inline std::vector<std::uint8_t> threeMarkerChunks()
{
    lynx::exportopts::WavExtras x;
    x.markers = { { 441, "Verse" }, { 22050, "" }, { 30000, "Outro" } };
    return lynx::exportopts::wavExtraChunks (x, 44100.0, 44100);
}
} // namespace fmt190xp

TEST (formats190xp_lv2_path_entries)
{
    using lynx::lv2path::entries;
    CHECK (entries (nullptr, "/home/u").empty());
#if ! defined(_WIN32)
    const auto e = entries ("/nix/store/x/lib/lv2:~/.local/lv2::relative/lv2: /opt/lv2/ :/nix/store/x/lib/lv2/", "/home/u");
    CHECK (e.size() == 3);
    CHECK (e.size() == 3 && e[0] == "/nix/store/x/lib/lv2" && e[1] == "/home/u/.local/lv2" && e[2] == "/opt/lv2");
    CHECK (entries ("~", "/home/u") == std::vector<std::string> { "/home/u" });
#endif
}

TEST (formats190xp_aiff_markers_and_sustain_loop)
{
    using namespace fmt190xp;
    for (const auto* form : { "AIFF", "AIFC" })
    {
        const auto f = aiff (1000, true, form);
        const auto x = lynx::audioedit::decodeAiffMarkers (f.data(), f.size(), 1000);
        // Intro 100, Drop 400 as points; markers 3 and 4 make the sustain loop region 700-900
        CHECK (x.cues.size() == 3);
        if (x.cues.size() == 3)
        {
            CHECK (x.cues[0].start == 100 && x.cues[0].end == 100 && x.cues[0].name == "Intro");
            CHECK (x.cues[1].start == 400 && x.cues[1].name == "Drop");
            CHECK (x.cues[2].start == 700 && x.cues[2].end == 900 && x.cues[2].name == "Sustain loop");
        }
        CHECK ((x.markerStarts == std::vector<std::int64_t> { 100, 400, 700 }));
    }
    // no loop: all four markers are points, the unnamed one keeps an empty name
    const auto g = aiff (1000, false);
    const auto y = lynx::audioedit::decodeAiffMarkers (g.data(), g.size(), 1000);
    CHECK (y.cues.size() == 4 && y.cues[2].name.empty() && y.cues[3].start == 900);
    // clamped to the frames; a cut file ends the read without reading past it
    const auto z = lynx::audioedit::decodeAiffMarkers (g.data(), g.size(), 500);
    CHECK (z.cues.size() == 4 && z.cues[3].start == 499);
    for (std::size_t cut = 0; cut < 120; ++cut)
        (void) lynx::audioedit::decodeAiffMarkers (g.data(), cut, 1000);
    CHECK (lynx::audioedit::decodeAiffMarkers (g.data(), g.size(), 0).cues.empty());
}

TEST (formats190xp_flac_cuesheet_tracks)
{
    using namespace fmt190xp;
    const auto f = flacCues (5000);
    const auto x = lynx::audioedit::decodeFlacCues (f.data(), f.size(), 5000);
    CHECK (x.cues.size() == 2);
    if (x.cues.size() == 2)
    {
        CHECK (x.cues[0].start == 0 && x.cues[0].name == "Track 1");
        CHECK (x.cues[1].start == 1050 && x.cues[1].name == "Track 2"); // (offset + its index 01, not index 00)
    }
    for (std::size_t cut = 0; cut < f.size(); cut += 7)
        (void) lynx::audioedit::decodeFlacCues (f.data(), cut, 5000);
}

// G-fileMarkers (audit 0.1.35): Export's cue + labl + tlst chunks read back by the importer at the same frames
TEST (formats190xp_wav_export_marker_round_trip)
{
    using namespace fmt190xp;
    const auto file = wav (44100, threeMarkerChunks());
    const auto x = lynx::audioedit::decodeWavExtras (file.data(), file.size(), 44100);
    CHECK (x.cues.size() == 3);
    if (x.cues.size() == 3)
    {
        CHECK (x.cues[0].start == 441 && x.cues[0].name == "Verse");
        CHECK (x.cues[1].start == 22050);
        CHECK (x.cues[2].start == 30000 && x.cues[2].name == "Outro");
    }
}

// G-alsExport (audit 0.1.35, "clip env 8 %"): a Session clip's envelope on a device parameter (a Utility's Gain) comes in
// as the grid pattern's event lane; the .als export writes it back as the clip's envelope on the written-back device's
// own Gain (not dropped with "Pattern events on a device ..."), the values through the Utility's law; read again, the
// lane is back
TEST (formats190xp_als_session_clip_device_envelope_round_trip)
{
    using namespace als190xe;
    using als175a::mixer;
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
    const auto notes = "<Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" + midiNote (0, 1, 100) + "</Notes>" + v ("MidiKey", "60") + "</KeyTrack></KeyTracks></Notes>";
    const auto riff = "<MidiClip Id=\"0\" Time=\"0\">" + v ("CurrentStart", "0") + v ("CurrentEnd", "4") + v ("Name", "Riff") + loop (0, 4, true) +
                      "<Envelopes><Envelopes>" + clipEnvelope (700, fe (0, 0.5012) + fe (2, 1.0)) + "</Envelopes></Envelopes>" + notes + "</MidiClip>";
    s += "<MidiTrack Id=\"10\">" + name ("Keys") + v ("TrackGroupId", "-1") + "<DeviceChain>" + mixer (100, 1.0, 0.0, true) + "<AudioOutputRouting>" +
         v ("Target", "AudioOut/Main") + "</AudioOutputRouting><MainSequencer><ClipTimeable><ArrangerAutomation><Events /></ArrangerAutomation></ClipTimeable>" +
         "<ClipSlotList><ClipSlot Id=\"0\"><ClipSlot><Value>" + riff + "</Value></ClipSlot>" + v ("HasStop", "true") + "</ClipSlot></ClipSlotList></MainSequencer>" +
         "<DeviceChain><Devices>" + utility (0.5012, 700) + "</Devices></DeviceChain></DeviceChain><AutomationEnvelopes><Envelopes /></AutomationEnvelopes></MidiTrack>";
    s += "</Tracks><MainTrack><DeviceChain>" +
         mixer (900, 1.0, 0.0, true, {}, "<Tempo><Manual Value=\"120\" /></Tempo><TimeSignature><Manual Value=\"201\" /></TimeSignature>") +
         "</DeviceChain></MainTrack><Scenes><Scene Id=\"0\">" + v ("Name", "One") + "</Scene></Scenes></LiveSet>\n</Ableton>\n";
    const auto song = als190ug::load (s);
    CHECK (song.has_value());
    if (! song)
        return;
    const auto hasDeviceLane = [] (const lynx::Song& sg) {
        for (const auto& p : sg.patterns)
            for (const auto& lane : p.events)
                if (lane.target.kind == lynx::AutomationTargetKind::effectParam && ! lane.events.empty())
                    return true;
        return false;
    };
    CHECK (hasDeviceLane (*song));
    const auto out = lynx::exportAls (*song);
    CHECK (std::none_of (out.notes.begin(), out.notes.end(), [] (const std::string& n) { return n.find ("Pattern events on a device") != std::string::npos; }));
    double gain = 0.0;
    std::string pointee;
    CHECK (exportedDevice (out.xml, "StereoGain", "Gain", gain, &pointee) && ! pointee.empty());
    lynx::xml::Document doc;
    CHECK (doc.parse (out.xml));
    bool found = false;
    double first = -1.0, last = -1.0;
    std::vector<lynx::xml::Element> stack { doc.root() };
    while (! stack.empty())
    {
        const auto e = stack.back();
        stack.pop_back();
        if (e.name() == "ClipEnvelope" && e.value ("EnvelopeTarget/PointeeId") == pointee)
        {
            const auto events = e.path ("Automation/Events").children();
            found = events.size() >= 2;
            if (found)
            {
                first = std::stod (events.front().attr ("Value"));
                last = std::stod (events.back().attr ("Value"));
            }
        }
        CHECK (! (e.name() == "PointeeId" && e.attr ("Value").rfind ("@lynx-", 0) == 0)); // (no placeholder left)
        for (const auto& k : e.children())
            stack.push_back (k);
    }
    CHECK (found);
    CHECK (std::abs (first - 0.5012) < 0.01 && std::abs (last - 1.0) < 0.01);
    const auto again = als190ug::load (out.xml);
    CHECK (again.has_value() && hasDeviceLane (*again));
}

// Damaged files (audit 0.1.35 G-band / G-blx / G-modules): refused with what to do next, never opened as an empty song
TEST (formats190xp_damaged_band_blx_module_refused_with_a_next_step)
{
    using namespace lynx;
    // .band: the song cut at 10 ... 95 % and with its middle zeroed: either refused or a song with tracks
    const auto whole = band190ic::song();
    int refused = 0;
    for (const auto keep : { 0.10, 0.25, 0.50, 0.75, 0.90, 0.95, -1.0 })
    {
        auto bytes = whole;
        if (keep > 0.0)
            bytes.resize ((std::size_t) ((double) bytes.size() * keep));
        else
            std::fill (bytes.begin() + (std::ptrdiff_t) (bytes.size() / 4), bytes.end() - (std::ptrdiff_t) (bytes.size() / 4), 0);
        std::map<std::string, band190ic::Bytes> files;
        files["/songs/Jingle.band/Alternatives/000/ProjectData"] = band190ic::keyedArchive (bytes);
        FlpImportReport report;
        std::string error;
        const auto song = importBandPackage (band190ic::options (&report, &files), &error);
        CHECK (song.has_value() ? ! (song->channels.empty() && song->playlist.empty()) : ! error.empty());
        if (! song && error.find ("no track could be read") != std::string::npos)
        {
            ++refused;
            CHECK (error.find ("save it again") != std::string::npos);
        }
    }
    (void) refused;
    // the main song file damaged, a readable root song file beside it: that one opens (it has tracks); the main file
    // there but empty, nothing beside it: refused
    {
        std::map<std::string, band190ic::Bytes> files;
        files["/songs/Jingle.band/Alternatives/000/ProjectData"] = band190ic::Bytes (64, 0x5a);
        files["/songs/Jingle.band/projectData"] = band190ic::keyedArchive (whole);
        std::string error;
        const auto song = importBandPackage (band190ic::options (nullptr, &files), &error);
        CHECK (song.has_value() && ! song->channels.empty());
        files.erase ("/songs/Jingle.band/projectData");
        files["/songs/Jingle.band/Alternatives/000/ProjectData"] = {};
        CHECK (! importBandPackage (band190ic::options (nullptr, &files), &error) && ! error.empty());
    }
    // .blx: garbage and a JSON without tracks name the next step
    std::string error;
    CHECK (! blx::parse (blx190jr::bytesOf ("{ \"tracks\": [ }"), &error) && error.find ("damaged") != std::string::npos && error.find ("Download") != std::string::npos);
    CHECK (! blx::parse (blx190jr::bytesOf ("{ \"name\": 1 }"), &error) && error.find ("Download") != std::string::npos);
    // a module: 200 bytes of garbage
    std::vector<std::uint8_t> garbage (200);
    for (std::size_t i = 0; i < garbage.size(); ++i)
        garbage[i] = (std::uint8_t) (i * 37 + 11);
    error.clear();
    ModuleImportOptions o;
    CHECK (! importModule (garbage, o, &error) && error.find ("OpenMPT") != std::string::npos);
}

// H-2 (Waves StudioRack for OBS): its licence thread faulted inside MSVCP140's codecvt; an app-local runtime copy counts
// as Windows' own module, so the guard blames the plugin that called it
TEST (formats190xp_runtime_library_names)
{
    using lynx::runtimenames::isRuntimeLibrary;
    for (const auto* name : { "MSVCP140.dll", "msvcp140_1.dll", "msvcp140_codecvt_ids.dll", "VCRUNTIME140.dll", "vcruntime140_1.dll", "ucrtbase.dll",
                              "concrt140.dll", "api-ms-win-crt-runtime-l1-1-0.dll", "libstdc++-6.dll", "libgcc_s_seh-1.dll", "libwinpthread-1.dll", "libc++.dll" })
        CHECK (isRuntimeLibrary (name));
    CHECK (isRuntimeLibrary (L"MSVCP140.DLL"));
    for (const auto* name : { "StudioRack.dll", "WaveShell1-VST3 17.1_x64.vst3", "msvcrt-wrapper.dll", "myvcruntime.dll", "", "msvcp" })
        CHECK (! isRuntimeLibrary (name));
    CHECK (! isRuntimeLibrary ((const char*) nullptr));
}
