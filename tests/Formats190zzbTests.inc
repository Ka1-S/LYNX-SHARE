// --- round 190zz-b (0.1.35 B11 formats) ---

// G-audioExport e3c13c: FL 2026's MID box in the render form (LastExportedFormats bit 7): MID alone, or a .mid beside audio
TEST (formats190zzb_export_mid_box_like_fl)
{
    using namespace lynx::exportopts;
    Options o;
    CHECK (o.midiFile == 0 && flMidiBit == 0x80u);
    // FL's mask: MIDI alone = the notes only (the audio format stays WAV for next time); MIDI + WAV = a .mid beside the WAV
    auto alone = withFlLastExported (o, 0x80);
    CHECK (alone.midiFile == 1 && alone.format == Format::wav && flLastExportedMask (alone) == 0x80u);
    auto both = withFlLastExported (o, 0x80 | 0x8);
    CHECK (both.midiFile == 2 && both.format == Format::wav && flLastExportedMask (both) == 0x88u);
    CHECK (std::string (fileExtension (alone)) == ".mid" && std::string (fileExtension (both)) == ".wav");
    // FL's File › Export › "MIDI file..." = MID alone; a "<format> file..." entry = that format alone, no MIDI
    CHECK (withMidiOnly (both).midiFile == 1 && withMidiOnly (both).moreFormats == 0);
    CHECK (withSingleFormat (alone, Format::mp3).midiFile == 0);
    // FL's form says "Disk space: 0 B" for MID alone
    CHECK (estimatedBytes (alone, 120.0) == 0 && estimatedBytes (both, 120.0) > 0);
    // remembered, and settings that never had it write the same text as before
    CHECK (fromText (toText (alone)).midiFile == 1 && fromText (toText (both)).midiFile == 2);
    CHECK (toText (o).find ("midiFile") == std::string::npos);
    auto bad = o;
    bad.midiFile = 7;
    CHECK (clamped (bad).midiFile == 0);
    // "Same as last time" writes a .mid again
    LastExport last { alone, "/music/exports/Old.mid" };
    CHECK (sameAsLastFile (last, "Song") == "/music/exports/Song.mid");
}

// G-modules 903e64: an IT whose patterns end with SB1 (loop the pattern once more, no SB0): OpenMPT, which saved alonely.it
// (Cwt/v 0x5119), loops every such pattern; Impulse Tracker 2.10+'s rule (libxmp's) leaves the loop target past the
// pattern after the first loop, so later patterns play once. Two 8-row patterns: 32 rows played for an OpenMPT file, 24 for
// an Impulse Tracker 2.14 one.
namespace formats190zzb
{
inline std::vector<std::uint8_t> itLoopFile (int cwt)
{
    using namespace tracker190nw;
    std::vector<std::uint8_t> b;
    putText (b, "IMPM", 4);
    putText (b, "loops", 26);
    put16le (b, 0x0410);
    put16le (b, 3); // orders
    put16le (b, 0); // instruments
    put16le (b, 1); // samples
    put16le (b, 2); // patterns
    put16le (b, cwt);
    put16le (b, 0x0214);
    put16le (b, 1 | 8);
    put16le (b, 0);
    b.push_back (128), b.push_back (48), b.push_back (6), b.push_back (125), b.push_back (128), b.push_back (0);
    put16le (b, 0);
    put32le (b, 0);
    put32le (b, 0);
    for (int c = 0; c < 64; ++c)
        b.push_back (c < 2 ? 32 : 128 + 32);
    for (int c = 0; c < 64; ++c)
        b.push_back (64);
    b.push_back (0), b.push_back (1), b.push_back (255); // orders
    const auto sampleAt = 0xC0 + 3 + 4 + 8;
    const auto pattern0At = sampleAt + 0x50;
    std::vector<std::uint8_t> p;
    p.push_back (0x81), p.push_back (1 | 2), p.push_back (60), p.push_back (1); // row 0: C-5
    p.push_back (0);
    for (int r = 1; r < 7; ++r)
        p.push_back (0);
    p.push_back (0x82), p.push_back (8), p.push_back (19), p.push_back (0xB1); // row 7, channel 2: SB1
    p.push_back (0);
    const auto pattern1At = pattern0At + 8 + (int) p.size();
    const auto dataAt = pattern1At + 8 + (int) p.size();
    put32le (b, (std::uint32_t) sampleAt);
    put32le (b, (std::uint32_t) pattern0At);
    put32le (b, (std::uint32_t) pattern1At);
    putText (b, "IMPS", 4);
    putText (b, "sine.raw", 12);
    b.push_back (0), b.push_back (64), b.push_back (1 | 16), b.push_back (64); // (looped)
    putText (b, "sine", 26);
    b.push_back (1), b.push_back (0);
    put32le (b, 64);
    put32le (b, 0);
    put32le (b, 64);
    put32le (b, 8363);
    put32le (b, 0);
    put32le (b, 0);
    put32le (b, (std::uint32_t) dataAt);
    b.push_back (0), b.push_back (0), b.push_back (0), b.push_back (0);
    for (int k = 0; k < 2; ++k)
    {
        put16le (b, (int) p.size());
        put16le (b, 8);
        put32le (b, 0);
        b.insert (b.end(), p.begin(), p.end());
    }
    for (auto v : tracker190nw::wave (64))
        b.push_back ((std::uint8_t) v);
    return b;
}
} // namespace formats190zzb

TEST (formats190zzb_openmpt_it_pattern_loops_every_pattern)
{
    using namespace lynx;
    const auto openmpt = tracker190nw::importOf (formats190zzb::itLoopFile (0x5119));
    const auto impulse = tracker190nw::importOf (formats190zzb::itLoopFile (0x0214));
    CHECK (openmpt.song.has_value() && impulse.song.has_value());
    CHECK (openmpt.summary.playedRows == 32);
    CHECK (impulse.summary.playedRows == 24);
    CHECK (openmpt.summary.seconds > impulse.summary.seconds * 1.3);
}

// G-lmms b3400d: the LADSPA effects LMMS's demo songs use most land on LYNX natives (the rest stay dropped, named)
TEST (formats190zzb_lmms_ladspa_on_natives)
{
    using namespace lmms190tx;
    using namespace lynx;
    const auto mixer = R"(<fxmixer><fxchannel num="0" name="Master" volume="1"><fxchain enabled="1" numofeffects="4">
        <effect name="ladspaeffect" on="1" wet="1"><ladspacontrols ports="6"><port04 data="0"/><port05 data="0.59"/><port06><data value="0.21"/></port06>
        <port07><data value="0.6"/></port07><port08><data value="1"/></port08><port09 data="0.5"/></ladspacontrols>
        <key><attribute name="file" value="cmt"/><attribute name="plugin" value="freeverb3"/></key></effect>
        <effect name="ladspaeffect" on="1" wet="1"><ladspacontrols ports="2" link="1"><port00 link="1"><data value="0.5"/></port00><port10><data value="0.25"/></port10></ladspacontrols>
        <key><attribute name="file" value="cmt"/><attribute name="plugin" value="amp_mono"/></key></effect>
        <effect name="ladspaeffect" on="1" wet="1"><ladspacontrols ports="9"><port07><data value="2.0"/></port07><port08><data value="6345"/></port08>
        <port011 data="0.7"/><port012 data="1"/><port013 data="20"/></ladspacontrols>
        <key><attribute name="file" value="calf"/><attribute name="plugin" value="Reverb"/></key></effect>
        <effect name="ladspaeffect" on="1" wet="1"><ladspacontrols ports="1"/><key><attribute name="file" value="tap_reverb"/><attribute name="plugin" value="tap_reverb"/></key></effect>
        </fxchain></fxchannel></fxmixer>)";
    const auto r = import (bytes (project (instrumentTrack ("Osc", tosc(), ""), R"(bpm="120")", mixer)));
    CHECK (r.song.has_value());
    if (! r.song)
        return;
    const auto& fx = r.song->mixer[0].effects;
    // freeverb3: Freeverb's wet 0.6 × 3 = 1.8, dry 1 × 2 = 2 → +6.02 dB in front, Mix 0.9, Dry 1; room / damping / width as saved
    CHECK (fx.size() == 4);
    if (fx.size() != 4)
        return;
    CHECK (fx[0].kind == EffectKind::utility && std::abs (fx[0].params[0] * 48.0f - 24.0f - 6.0206f) < 1.0e-3f);
    CHECK (fx[1].kind == EffectKind::reverb && std::abs (fx[1].params[0] - 0.59f) < 1.0e-6f && std::abs (fx[1].params[1] - 0.21f) < 1.0e-6f
           && std::abs (fx[1].params[2] - 0.5f) < 1.0e-6f && std::abs (fx[1].params[3] - 0.9f) < 1.0e-6f && std::abs (fx[1].params[4] - 1.0f) < 1.0e-6f);
    // amp_mono twice (0.5 left, 0.25 right): −6.02 dB with the right side at half
    CHECK (fx[2].kind == EffectKind::utility && std::abs (fx[2].params[0] * 48.0f - 24.0f + 6.0206f) < 1.0e-3f
           && std::abs (fx[2].params[2] - 0.75f) < 1.0e-6f && std::abs (fx[2].params[5] - 0.625f) < 1.0e-6f);
    // calf Reverb: 2 s → Freeverb's room for that time, 20 ms pre-delay, wet 0.7
    const auto g = std::pow (10.0, -3.0 * 0.0312 / 2.0);
    CHECK (fx[3].kind == EffectKind::reverb && std::abs (fx[3].params[0] - (float) ((g - 0.7) / 0.28)) < 1.0e-5f && std::abs (fx[3].params[3] - 0.7f) < 1.0e-6f
           && std::abs (fx[3].params[7] - 0.02f) < 1.0e-6f);
    // the TAP reverb stays dropped, by name (round 191h-B: the TAP echo it named before lands on LYNX's Delay now)
    CHECK (has (r.report.converted, "freeverb3") && has (r.report.converted, "LADSPA amp (cmt)") && has (r.report.approximated, "LADSPA Reverb (calf)")
           && has (r.report.droppedEffects, "tap_reverb"));
}
