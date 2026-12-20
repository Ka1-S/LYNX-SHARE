// Round 190zb (0.1.35 formats part 3, sub-round c): Edison undo modes, plugin fast scan, export options, gapless MP3
// extra, Decent Sampler / EXS24 readers, binary .agr, missing-file candidates. The pure parts.
#include "core/AudioEdit.h"
#include "core/AudioEditTools.h"
#include "core/UndoKeys.h"

TEST (formats190zbc_edison_large_sample_undo_threshold)
{
    using namespace lynx::audioedit;
    // FL Edison 0x87b640: over 16 MiB of sample data the undo copy is skipped when the option is off
    Document small, big;
    small.audio = silence (2, 44100.0, 1000);
    CHECK (! tooLargeForUndo (small));
    big.audio = silence (2, 44100.0, (std::int64_t) (largeUndoBytes / 8) + 1); // stereo float: 8 bytes a frame
    CHECK (tooLargeForUndo (big));
    Document edge;
    edge.audio = silence (2, 44100.0, (std::int64_t) (largeUndoBytes / 8));
    CHECK (! tooLargeForUndo (edge)); // (exactly 16 MiB: not over)
    CHECK (! tooLargeForUndo (Document {}));
}

TEST (formats190zbc_edison_undo_mix_envelope_mixes_a_history_state)
{
    using namespace lynx::audioedit;
    History h;
    Document d;
    d.audio = silence (1, 100.0, 4);
    h.reset (d, "Open");
    for (auto& v : d.audio.channels[0])
        v = 1.0f;
    h.commit (d, "Amp");
    CHECK (h.size() == 2);
    CHECK (h.state (0).audio.channels[0][0] == 0.0f);
    CHECK (h.state (1).audio.channels[0][0] == 1.0f);
    CHECK (h.state (99).audio.channels[0][0] == 1.0f); // (clamped)
    // Undo mix (envelope) with a flat 0.25 envelope: 0.25 * the old state (0) + 0.75 * now (1)
    const auto old = h.state (0).audio;
    pasteMixEnvelope (d, 0, old, Envelope::flat (0.25));
    CHECK (d.audio.frames() == 4);
    for (auto v : d.audio.channels[0])
        CHECK (std::abs (v - 0.75f) < 1.0e-6f);
    // a longer state lengthens the audio (FL: the target grows to the source's length)
    Document shorter;
    shorter.audio = silence (1, 100.0, 2);
    Audio longer = silence (1, 100.0, 6);
    pasteMixEnvelope (shorter, 0, longer, Envelope::flat (1.0));
    CHECK (shorter.audio.frames() == 6);
}

TEST (formats190zbc_edison_undo_keys_follow_the_app_mode)
{
    using namespace lynx::undokeys;
    // FL Edison's own model (alternate mode off): Undo toggles, Undo backwards steps back
    CHECK (undoKey (false, true, false) == Step::undo);
    CHECK (undoKey (false, true, true) == Step::redo);
    CHECK (backwardsKey (false, true, true) == Step::undo);
    // LYNX's default (FL 2026's alternate mode): Ctrl+Z steps back
    CHECK (undoKey (true, true, true) == Step::undo);
    CHECK (sessionAlternateMode() == alternateModeDefault);
}

#include "core/ExtrasDefaults.h"

TEST (edisonfl190zg_fl_exact_gives_edison_its_toggle_and_no_large_undo)
{
    // round 190zg (owner decision D6 of round 190zb, option a): LYNX's two choices are extras, on by default; "FL-exact"
    // turns both off, which gives FL Edison's Ctrl+Z toggle and its unticked "Enable undo for large samples"
    using namespace lynx;
    for (const auto* id : { "audioEditor.alternateUndo", "audioEditor.largeUndo" })
    {
        CHECK (extras::defaultOn (id));
        CHECK (! extras::flExactOn (id));
        CHECK (! extras::defaultOnBefore0132 (id));
    }
    CHECK (extras::gestureDefault ("audioEditor.alternateUndo")); // (the page says it changes a key)
    auto& follows = undokeys::audioEditorFollowsAlternate();
    auto& session = undokeys::sessionAlternateMode();
    const auto keepFollows = follows, keepSession = session;
    CHECK (follows); // LYNX's default
    session = true;
    CHECK (undokeys::audioEditorAlternateMode());
    CHECK (undokeys::undoKey (undokeys::audioEditorAlternateMode(), true, true) == undokeys::Step::undo);
    follows = false; // FL-exact: Edison's own Ctrl+Z toggles whatever the app's mode is
    CHECK (! undokeys::audioEditorAlternateMode());
    CHECK (undokeys::undoKey (undokeys::audioEditorAlternateMode(), true, true) == undokeys::Step::redo);
    session = false;
    follows = true;
    CHECK (! undokeys::audioEditorAlternateMode()); // (the app's mode off: the toggle in both cases)
    follows = keepFollows;
    session = keepSession;
}

#include "core/PluginScanPolicy.h"

TEST (formats190zbc_fast_scan_runs_no_plugin_code)
{
    using namespace lynx::scanpolicy;
    // described from data only: a VST3 bundle with its moduleinfo.json, JSFX scripts
    CHECK (fastScanKind ("VST3", true) == FastScanKind::describe);
    CHECK (fastScanKind ("JSFX", false) == FastScanKind::describe);
    // everything else would have to run: listed as not verified
    CHECK (fastScanKind ("VST3", false) == FastScanKind::unverified);
    CHECK (fastScanKind ("VST", true) == FastScanKind::unverified);
    CHECK (fastScanKind ("CLAP", false) == FastScanKind::describe); // (round 191k-B: FL reads a CLAP's descriptors in its fast scan)
    CHECK (fastScanKind ("LV2", false) == FastScanKind::unverified);
    CHECK (fastScanKind ("AudioUnit", false) == FastScanKind::unverified);
}

TEST (formats190zbc_unverified_list_round_trips_sorted_and_deduplicated)
{
    using namespace lynx::scanpolicy;
    const auto files = parseUnverified ("C:\\b.dll\r\n\nC:\\a.clap\nC:\\b.dll\n  \n");
    CHECK (files.size() == 2);
    CHECK (files[0] == "C:\\a.clap");
    CHECK (files[1] == "C:\\b.dll");
    CHECK (unverifiedText (files) == "C:\\a.clap\nC:\\b.dll\n");
    CHECK (parseUnverified (unverifiedText (files)) == files);
    CHECK (unverifiedText ({}).empty());
    std::string many;
    for (std::size_t i = 0; i < maxUnverified + 50; ++i)
        many += "/p/" + std::to_string (i) + ".so\n";
    CHECK (parseUnverified (many).size() == maxUnverified);
}

#include "core/ExportOptions.h"
#include "core/FlResampler.h"

TEST (formats190zbc_export_dither_off_by_default_as_fl)
{
    using namespace lynx::exportopts;
    Options o;
    CHECK (o.dither == DitherMode::none);
    o.wavBits = 16;
    CHECK (! usesDither (o));
    o.wavBits = 24;
    CHECK (! usesDither (o));
    // settings saved before (no ditherV) with the old default read as off; TPDF alone was chosen and stays
    CHECK (fromText ("format=0\nwavBits=24\ndither=2\n").dither == DitherMode::none);
    CHECK (fromText ("format=0\nwavBits=16\ndither=1\n").dither == DitherMode::tpdf);
    // a shaped dither chosen after this version is kept
    Options chosen;
    chosen.dither = DitherMode::shaped;
    CHECK (fromText (toText (chosen)).dither == DitherMode::shaped);
    CHECK (toText (Options {}).find ("ditherV=2\n") != std::string::npos);
}

TEST (formats190zbc_export_resampling_quality_round_trips)
{
    using namespace lynx::exportopts;
    Options o;
    CHECK (o.resampling == lynx::flrs::renderQuality);
    CHECK (toText (o).find ("resampling=") == std::string::npos); // (written only when changed)
    o.resampling = 9;
    CHECK (fromText (toText (o)).resampling == 9);
    CHECK (fromText ("resampling=0\n").resampling == 5);
    CHECK (fromText ("resampling=12\n").resampling == 5);
    CHECK (lynx::flrs::renderQualityNow().load() >= 1);
}

#include "core/GaplessMp3.h"

TEST (formats190zbc_gapless_mp3_extra_flags_only_new_mp3_samples)
{
    using namespace lynx;
    Song song;
    song.channels.resize (2);
    song.channels[0].samplePath = "C:\\old\\loop.mp3"; // (an FL project's MP3: FL timing)
    song.channels[1].samplePath = "C:\\old\\kick.wav";
    // off (the default): nothing is compared or changed
    CHECK (gaplessmp3::snapshot (song, false).empty());
    auto copy = song;
    copy.channels.push_back ({});
    copy.channels.back().samplePath = "C:\\new\\vox.mp3";
    CHECK (gaplessmp3::follow (copy, {}, false) == 0 && ! copy.channels.back().mp3Gapless);
    // on: the MP3 added by the edit plays gapless; the existing one keeps FL's timing, a WAV is never flagged
    const auto before = gaplessmp3::snapshot (song, true);
    CHECK (before.size() == 1);
    auto edited = song;
    edited.channels.insert (edited.channels.begin(), ChannelDef {}); // (indices shift: still only the new path counts)
    edited.channels[0].samplePath = "C:\\new\\vox.MP3";
    edited.channels.push_back ({});
    edited.channels.back().samplePath = "C:\\new\\snare.wav";
    CHECK (gaplessmp3::follow (edited, before, true) == 1);
    CHECK (edited.channels[0].mp3Gapless);
    CHECK (! edited.channels[1].mp3Gapless); // loop.mp3
    CHECK (! edited.channels.back().mp3Gapless);
    // a clone of an existing MP3 channel adds no new path
    auto cloned = song;
    cloned.channels.push_back (song.channels[0]);
    CHECK (gaplessmp3::follow (cloned, before, true) == 0);
}

#include "core/SamplerFormats.h"

namespace formats190zbc
{
inline std::vector<std::uint8_t> shortWav()
{
    const std::int16_t frames[64] {};
    return lynx::msimport::wavFile ((const std::uint8_t*) frames, sizeof (frames), 1, 16, 44100.0);
}

// A synthetic EXS instrument (little- or big-endian): one header, `zones` zones on one sample named "Kick.wav"
inline std::vector<std::uint8_t> exsFile (bool bigEndian, bool loop)
{
    std::vector<std::uint8_t> f;
    auto u32 = [&] (std::size_t at, std::uint32_t v) {
        for (int i = 0; i < 4; ++i)
            f[at + (std::size_t) i] = (std::uint8_t) (bigEndian ? v >> (24 - 8 * i) : v >> (8 * i));
    };
    auto chunk = [&] (std::uint32_t signature, std::size_t size, const char* name) {
        const auto at = f.size();
        f.resize (at + 84 + size);
        u32 (at, signature);
        u32 (at + 4, (std::uint32_t) size);
        std::memcpy (f.data() + at + 16, bigEndian ? "SOBT" : "TBOS", 4);
        std::memcpy (f.data() + at + 20, name, std::strlen (name));
        return at + 84;
    };
    chunk (0x00000101, 40, "Drums");
    const auto z = chunk (0x01000101, 104, "Kick zone");
    f[z] = 0x08;      // velocity range on
    f[z + 1] = 36;    // root
    f[z + 2] = (std::uint8_t) (std::int8_t) -10; // fine
    f[z + 4] = (std::uint8_t) (std::int8_t) -6;  // volume dB
    f[z + 6] = 30;
    f[z + 7] = 40;
    f[z + 9] = 64;
    f[z + 10] = 127;
    u32 (z + 12, 8);  // start
    if (loop)
    {
        u32 (z + 20, 10);
        u32 (z + 24, 50);
        f[z + 33] = 1;
    }
    f[z + 80] = 2;    // coarse
    u32 (z + 88, 0);  // group
    u32 (z + 92, 0);  // sample
    const auto s = chunk (0x03000101, 600, "Kick");
    u32 (s + 4, 64);
    u32 (s + 8, 44100);
    f[s + 12] = 16;
    std::memcpy (f.data() + s + 80, "/Users/someone/Music/Samples", 28);
    std::memcpy (f.data() + s + 336, "Kick.wav", 8);
    return f;
}
} // namespace formats190zbc

TEST (formats190zbc_decent_sampler_preset_maps_zones)
{
    using namespace lynx::msimport;
    formats190ii::Disk disk;
    disk.files["/lib/Samples/C4.wav"] = formats190zbc::shortWav();
    disk.files["/lib/Samples/C4rr2.wav"] = formats190zbc::shortWav();
    disk.files["/lib/Samples/Rel.wav"] = formats190zbc::shortWav();
    const std::string preset = R"(<?xml version="1.0"?>
<DecentSampler minVersion="1.0.0">
  <ui><tab><labeled-knob label="Tone"/></tab></ui>
  <groups attack="0.01" release="0.5" volume="-3dB">
    <group volume="0.5" seqMode="round_robin" tuning="0.5">
      <sample path="Samples/C4.wav" rootNote="60" loNote="58" hiNote="62" loVel="1" hiVel="100" pan="-50" seqPosition="1"
              loopStart="4" loopEnd="40" loopEnabled="true"/>
      <sample path="Samples/C4rr2.wav" rootNote="60" loNote="58" hiNote="62" seqPosition="2" start="16"/>
      <sample path="Samples/Missing.wav" rootNote="64"/>
    </group>
    <group trigger="release" enabled="true">
      <sample path="Samples/Rel.wav" rootNote="60" loNote="0" hiNote="127"/>
    </group>
    <group enabled="false"><sample path="Samples/C4.wav"/></group>
  </groups>
  <effects><effect type="reverb"/></effects>
</DecentSampler>)";
    disk.files["/lib/Piano.dspreset"] = std::vector<std::uint8_t> (preset.begin(), preset.end());
    CHECK (handles ("dspreset") && handles ("exs"));
    Report report;
    auto program = readProgram ("/lib/Piano.dspreset", disk.access(), report);
    CHECK (program.has_value());
    if (! program)
        return;
    CHECK (report.format == "Decent Sampler" && program->name == "Piano");
    CHECK (program->zones.size() == 3 && report.missingSamples == 1);
    const auto& a = program->zones[0];
    CHECK (a.path == "/lib/Samples/C4.wav" && a.root == 60 && a.lowKey == 58 && a.highKey == 62 && a.lowVel == 1 && a.highVel == 100);
    CHECK (std::abs (a.gainDb - (-3.0 + 20.0 * std::log10 (0.5))) < 0.01);
    CHECK (std::abs (a.pan + 0.5) < 1e-9 && a.coarse == 0 && a.fine == 50);
    CHECK (a.loopMode == 2 && a.loopStart == 4 && a.loopEnd == 41);
    CHECK (std::abs (a.attack - 0.01) < 1e-9 && std::abs (a.release - 0.5) < 1e-9);
    CHECK (a.altGroup > 0 && program->zones[1].altGroup == a.altGroup && program->zones[1].offset == 16);
    CHECK (program->groups.size() == 1 && program->groups[0].mode == 1);
    CHECK (program->zones[2].trigger == 1 && program->zones[2].altGroup == 0);
    CHECK (! report.skipped.empty());
    // damaged / foreign text: refused, never a crash
    for (const char* bad : { "", "<DecentSampler", "<other/>", "<DecentSampler><groups><group><sample/></group></groups></DecentSampler>" })
    {
        Report r;
        CHECK (! decent::parse (bad, "/lib/x.dspreset", disk.access(), r) && ! r.error.empty());
    }
    CHECK (std::abs (decent::volumeDb ("-6dB") + 6.0) < 1e-9 && decent::volumeDb ("0") <= -150.0 && decent::volumeDb ("junk") == 0.0);
}

TEST (formats190zbc_exs_instrument_maps_zones_both_byte_orders)
{
    using namespace lynx::msimport;
    for (const bool big : { false, true })
    {
        formats190ii::Disk disk;
        disk.files["/lib/Drums/Samples/Kick.wav"] = formats190zbc::shortWav(); // (the author's Mac folder is elsewhere)
        disk.files["/lib/Drums/Drums.exs"] = formats190zbc::exsFile (big, true);
        CHECK (exs::isExs (disk.files["/lib/Drums/Drums.exs"].data(), disk.files["/lib/Drums/Drums.exs"].size()));
        Report report;
        auto program = readProgram ("/lib/Drums/Drums.exs", disk.access(), report);
        CHECK (program.has_value());
        if (! program)
            continue;
        CHECK (report.format == "EXS24" && program->name == "Drums" && program->zones.size() == 1);
        const auto& z = program->zones[0];
        CHECK (z.path == "/lib/Drums/Samples/Kick.wav" && z.root == 36 && z.lowKey == 30 && z.highKey == 40);
        CHECK (z.lowVel == 64 && z.highVel == 127 && z.coarse == 1 && z.fine == 90 && z.gainDb == -6.0);
        CHECK (z.offset == 8 && z.loopMode == 2 && z.loopStart == 10 && z.loopEnd == 50 && z.frames == 64);
    }
    // every truncation and a few flipped bytes: refused or read, never a crash
    const auto good = formats190zbc::exsFile (false, false);
    formats190ii::Disk disk;
    for (std::size_t cut = 0; cut < good.size(); cut += 7)
    {
        Report r;
        exs::parse (std::vector<std::uint8_t> (good.begin(), good.begin() + (std::ptrdiff_t) cut), "/x.exs", disk.access(), r);
    }
    auto flipped = good;
    for (std::size_t i = 0; i < flipped.size(); i += 13)
    {
        flipped[i] ^= 0xFF;
        Report r;
        exs::parse (flipped, "/x.exs", disk.access(), r);
    }
    Report r;
    CHECK (! exs::parse ({ 1, 2, 3 }, "/x.exs", disk.access(), r) && ! r.error.empty());
}

#include "core/Groove.h"

namespace formats190zbc
{
// A synthetic binary groove file in the layout of the old Live groove files (core/Groove.cpp), written here
struct BinaryGroove
{
    std::vector<std::uint8_t> b;
    void u8 (int v) { b.push_back ((std::uint8_t) v); }
    void i32 (std::int32_t v) { for (int i = 0; i < 4; ++i) u8 ((int) ((std::uint32_t) v >> (8 * i) & 0xFF)); }
    void f32 (float v) { std::uint32_t u; std::memcpy (&u, &v, 4); i32 ((std::int32_t) u); }
    void f64 (double v) { std::uint64_t u; std::memcpy (&u, &v, 8); for (int i = 0; i < 8; ++i) u8 ((int) (u >> (8 * i) & 0xFF)); }
    void tag (const std::string& name, int flags = 0) { u8 (0); u8 (flags); u8 ((int) name.size()); b.insert (b.end(), name.begin(), name.end()); }
    void wide (const std::string& s) { i32 ((std::int32_t) s.size()); for (const auto c : s) { u8 (c); u8 (0); } }
    void field (const std::string& name, int kind, const std::string& type = {}) { wide (name); u8 (kind); if (kind == 0) { u8 (0); u8 ((int) type.size()); b.insert (b.end(), type.begin(), type.end()); } }
};

inline std::vector<std::uint8_t> binaryGroove (bool truncatedTail)
{
    BinaryGroove g;
    for (const int c : { 0xAB, 0x1E, 0x56, 0x78, 3, 0x99, 0, 0, 0 })
        g.u8 (c);
    g.tag ("Groove");
    g.i32 (14);
    g.tag ("Groove"); g.i32 (6);
    g.field ("Name", 0, "RemoteableString"); g.field ("Clip", 0, "RemoteableSlot"); g.field ("Grid", 0, "RemoteableEnum");
    g.field ("TimingAmount", 0, "UserFloat"); g.field ("VelocityAmount", 0, "UserFloat"); g.field ("Blob", 0x31);
    g.tag ("RemoteableString"); g.i32 (1); g.field ("Value", 0x14);
    g.tag ("RemoteableSlot"); g.i32 (1); g.field ("Value", 0, "Slot<Compound>");
    g.tag ("Slot<Compound>"); g.i32 (-1);
    g.tag ("MidiClip", 9); g.i32 (2); g.field ("Loop", 0, "Loop"); g.field ("Notes", 0, "MidiNotes");
    g.tag ("Loop", 1); g.i32 (2); g.field ("LoopStart", 0, "RemoteableDouble"); g.field ("LoopEnd", 0, "RemoteableDouble");
    g.tag ("RemoteableDouble"); g.i32 (1); g.field ("Value", 0x17);
    g.tag ("MidiNotes"); g.i32 (1); g.field ("KeyTracks", 0, "RemoteableList");
    g.tag ("RemoteableList"); g.i32 (-1);
    g.tag ("KeyTrack"); g.i32 (2); g.field ("Notes", 0, "RemoteableArray"); g.field ("MidiKey", 0x11);
    g.tag ("RemoteableArray"); g.i32 (-3);
    g.tag ("MidiNoteEvent", 1); g.i32 (4); g.field ("Time", 0x17); g.field ("Duration", 0x17); g.field ("Velocity", 0x12); g.field ("IsEnabled", 0x10);
    g.tag ("RemoteableEnum"); g.i32 (1); g.field ("Value", 0x11);
    g.tag ("UserFloat"); g.i32 (1); g.field ("Value", 0x12);
    // the data: the root Groove
    g.wide ("Swing <8>");
    g.i32 (1); g.tag ("MidiClip", 9); g.i32 (0);               // the slot: one MidiClip, id 0
    g.f64 (0.0); g.f64 (2.0);                                 // Loop
    g.i32 (2); g.tag ("KeyTrack"); g.i32 (1);                  // KeyTracks: one KeyTrack, id 1
    g.i32 (4); g.tag ("MidiNoteEvent", 1);                     // its notes
    const double times[] = { 0.0, 0.6, 1.0, 1.6 };
    for (int i = 0; i < 4; ++i) { g.f64 (times[i]); g.f64 (0.0625); g.f32 (i % 2 == 0 ? 127.0f : 63.5f); g.u8 (1); }
    g.i32 (36);                                                // MidiKey
    g.tag ("");                                                // end of KeyTracks
    g.tag ("");                                                // end of the slot
    g.i32 (1);                                                 // Grid: 1/8
    g.f32 (75.0f);                                             // TimingAmount
    g.f32 (20.0f);                                             // VelocityAmount
    if (truncatedTail)
        g.i32 (1000);                                          // a blob that runs past the end
    else
    {
        g.i32 (3); g.u8 (1); g.u8 (2); g.u8 (3);
    }
    return g.b;
}
} // namespace formats190zbc

TEST (formats190zbc_binary_agr_reads_template_and_amounts)
{
    using namespace lynx;
    for (const bool truncated : { false, true })
    {
        const auto bytes = formats190zbc::binaryGroove (truncated);
        CHECK (groove::isBinaryAgr (bytes.data(), bytes.size()));
        Groove g;
        std::string error;
        CHECK (groove::parseAgr (std::string (bytes.begin(), bytes.end()), g, &error));
        CHECK (g.name == "Swing <8>");
        CHECK (g.base == GrooveBase::eighth && std::abs (g.timing - 0.75f) < 1e-6f && std::abs (g.velocity - 0.2f) < 1e-6f);
        CHECK (g.length == 2 * ppq && g.points.size() == 4);
        if (g.points.size() == 4)
            CHECK (g.points[1].tick == (std::int64_t) std::llround (0.6 * ppq) && std::abs (g.points[1].velocity - 0.5f) < 1e-3f);
    }
    // every truncation and flipped bytes of the description: refused or read, never a crash
    const auto good = formats190zbc::binaryGroove (false);
    for (std::size_t cut = 0; cut < good.size(); cut += 5)
    {
        Groove g;
        groove::parseAgr (std::string (good.begin(), good.begin() + (std::ptrdiff_t) cut), g);
    }
    for (std::size_t i = 4; i < good.size(); i += 3)
    {
        auto bad = good;
        bad[i] ^= 0x5A;
        Groove g;
        groove::parseAgr (std::string (bad.begin(), bad.end()), g);
    }
}

TEST (formats190zbc_agr_export_round_trips)
{
    using namespace lynx;
    Groove g;
    g.name = "Mine & yours";
    g.base = GrooveBase::sixteenthTriplet;
    g.quantize = 0.25f;
    g.timing = 0.9f;
    g.random = 0.05f;
    g.velocity = -0.4f;
    g.length = 4 * ppq;
    g.points = { { 0, 1.0f }, { ppq / 6 + 7, 0.5f }, { 2 * ppq, 0.75f } };
    Groove back;
    CHECK (groove::parseAgr (groove::toAgrText (g), back));
    CHECK (back.name == g.name && back.base == g.base && back.length == g.length);
    CHECK (std::abs (back.quantize - 0.25f) < 1e-4f && std::abs (back.timing - 0.9f) < 1e-4f && std::abs (back.random - 0.05f) < 1e-4f
           && std::abs (back.velocity + 0.4f) < 1e-4f);
    CHECK (back.points.size() == 3);
    if (back.points.size() == 3)
        CHECK (back.points[1].tick == ppq / 6 + 7 && std::abs (back.points[1].velocity - 0.5f) < 0.01f);
}

#include "core/MissingFiles.h"

TEST (formats190zbc_missing_file_candidates_best_first)
{
    using namespace lynx;
    MissingFile m;
    m.path = "C:\\Samples\\Drums\\Kicks\\kick.wav";
    const std::vector<std::string> found { "/x/other/kick.wav", "/x/Drums/Kicks/kick.wav", "/x/snare.wav", "/y/Kicks/KICK.WAV", "/x/Drums/Kicks/kick.wav" };
    // nothing known of the lost file: the folder names decide, duplicates and other names left out
    auto ranked = rankCandidates (m, found);
    CHECK (ranked.size() == 3);
    if (ranked.size() == 3)
        CHECK (ranked[0] == "/x/Drums/Kicks/kick.wav" && ranked[1] == "/y/Kicks/KICK.WAV" && ranked[2] == "/x/other/kick.wav");
    // a known size: the copy with that size first, one with another size last
    std::map<std::string, FileFacts> disk;
    disk["/x/other/kick.wav"].size = 1000;
    disk["/x/Drums/Kicks/kick.wav"].size = 999;
    disk["/y/Kicks/KICK.WAV"].size = -1; // (unreadable: neither agrees nor disagrees)
    const FactsReader facts = [&disk] (const std::string& p, bool) { return disk[p]; };
    m.expected.size = 1000;
    ranked = rankCandidates (m, found, facts);
    CHECK (ranked.size() == 3);
    if (ranked.size() == 3)
        CHECK (ranked[0] == "/x/other/kick.wav" && ranked[1] == "/y/Kicks/KICK.WAV" && ranked[2] == "/x/Drums/Kicks/kick.wav");
    // a known hash outweighs the size; the hash is only asked for when it is known
    const std::string bytes = "RIFF....WAVE";
    m.expected = {};
    m.expected.hash = contentHash (bytes.data(), bytes.size());
    CHECK (m.expected.hash.size() == 16 && contentHash ("", 0) == "cbf29ce484222325");
    bool asked = false;
    disk["/y/Kicks/KICK.WAV"].hash = m.expected.hash;
    ranked = rankCandidates (m, found, [&] (const std::string& p, bool wantHash) { asked = asked || wantHash; return disk[p]; });
    CHECK (asked && ! ranked.empty() && ranked[0] == "/y/Kicks/KICK.WAV");
    // collectCandidates: lists per file, places the best when asked, skips skipped files
    std::vector<MissingFile> list (2);
    list[0].path = m.path;
    list[1].path = "D:\\loops\\gone.wav";
    list[1].skipped = true;
    CHECK (collectCandidates (list, found, {}, true) == 1);
    CHECK (list[0].candidates.size() == 3 && list[0].found == "/x/Drums/Kicks/kick.wav" && list[1].candidates.empty());
    list[0].found = "/x/other/kick.wav"; // (the user's pick stays)
    collectCandidates (list, found, {}, true);
    CHECK (list[0].found == "/x/other/kick.wav");
}
