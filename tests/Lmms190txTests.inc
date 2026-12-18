// Round 190tx (issue #362, queue 0.1.34 item 9): the LMMS project import (core/LmmsImport.h). Every project here is
// hand-made XML (LMMS 1.2's and 1.3's element names, as LMMS's own files write them; no LMMS file is in the repo). The
// render comparisons against `lmms render` are in the round's HANDOFF; the app-level check is --round190txtest.

#include "core/Inflate.h"
#include "core/LmmsImport.h"
#include "core/LynxDrums.h"
#include "core/TempoMarkers.h"
#include "core/ThreeOsc.h"

namespace lmms190tx
{
using namespace lynx;

inline std::vector<std::uint8_t> bytes (const std::string& s) { return { s.begin(), s.end() }; }

// a .mmpz: the XML's length (big-endian) and a zlib stream
inline std::vector<std::uint8_t> mmpz (const std::string& xmlText)
{
    std::vector<std::uint8_t> out;
    const auto n = (std::uint32_t) xmlText.size();
    out = { (std::uint8_t) (n >> 24), (std::uint8_t) (n >> 16), (std::uint8_t) (n >> 8), (std::uint8_t) n };
    const auto z = zlibStored (bytes (xmlText));
    out.insert (out.end(), z.begin(), z.end());
    return out;
}

inline const char* envOff()
{
    return R"(<eldata fres="0.5" ftype="0" fcut="14000" fwet="0"><elvol pdel="0" att="0" hold="0.5" dec="0.5" sustain="0.5" rel="0.1" amt="0"/><elcut amt="0"/><elres amt="0"/></eldata>)";
}

inline std::string instrumentTrack (const std::string& name, const std::string& instrument, const std::string& clips, const std::string& attrs = R"(vol="100" pan="0" fxch="0" basenote="57")",
                                    const std::string& extra = {}, const std::string& shaping = envOff())
{
    return R"(<track type="0" name=")" + name + R"(" muted="0" solo="0"><instrumenttrack )" + attrs + R"( pitch="0" usemasterpitch="1">)" + instrument + shaping
           + R"(<fxchain enabled="0" numofeffects="0"/>)" + extra + "</instrumenttrack>" + clips + "</track>";
}

inline std::string project (const std::string& tracks, const std::string& head = R"(bpm="120" mastervol="100" masterpitch="0" timesig_numerator="4" timesig_denominator="4")",
                            const std::string& mixer = {}, const std::string& songExtra = {})
{
    return R"(<?xml version="1.0"?>
<!DOCTYPE lmms-project>
<lmms-project version="1.0" creator="LMMS" creatorversion="1.2.2" type="song"><head )"
           + head + "/><song><trackcontainer type=\"song\">" + tracks + "</trackcontainer>" + songExtra
           + (mixer.empty() ? std::string (R"(<fxmixer><fxchannel num="0" name="Master" volume="1"/></fxmixer>)") : mixer) + "</song></lmms-project>\n";
}

inline std::string tosc (const std::string& extra = {})
{
    return R"(<instrument name="tripleoscillator"><tripleoscillator vol0="50" vol1="25" vol2="25" pan0="0" pan1="0" pan2="-100" coarse0="0" coarse1="-12" coarse2="12" finel0="0" finer0="10" finel1="0" finer1="0" finel2="0" finer2="0" stphdetun0="90" stphdetun1="0" stphdetun2="0" wavetype0="2" wavetype1="3" wavetype2="0" modalgo1="2" modalgo2="2" )"
           + extra + "/></instrument>";
}

struct Imported
{
    std::optional<Song> song;
    std::string error;
    FlpImportReport report;
    LmmsImportSummary summary;
};

inline Imported import (const std::vector<std::uint8_t>& file, std::vector<std::string> present = {}, std::vector<std::string> dataRoots = {})
{
    Imported out;
    LmmsImportOptions o;
    o.common.report = &out.report;
    o.common.projectFolder = "/proj";
    o.dataRoots = std::move (dataRoots);
    o.common.fileExists = [present] (const std::string& p) { return std::find (present.begin(), present.end(), p) != present.end(); };
    o.common.sampleSeconds = [] (const std::string&) { return 0.5; };
    o.common.sampleFrames = [] (const std::string&) { return (std::int64_t) 22050; };
    out.song = importLmms (file, o, &out.error, &out.summary);
    return out;
}

inline bool has (const std::map<std::string, int>& list, const std::string& part)
{
    return std::any_of (list.begin(), list.end(), [&] (const auto& e) { return e.first.find (part) != std::string::npos; });
}
} // namespace lmms190tx

TEST (lmms190tx_container_and_errors)
{
    using namespace lmms190tx;
    const auto text = project (instrumentTrack ("Lead", tosc(), R"(<pattern pos="0" len="192" muted="0"><note pos="0" len="48" key="57" vol="100" pan="0"/></pattern>)"));
    CHECK (isLmmsFileName ("Song.MMPZ") && isLmmsFileName ("a.mmp") && ! isLmmsFileName ("a.mmpx") && ! isLmmsFileName ("a.flp"));
    CHECK (std::string (lmmsExtensions()) == "mmp;mmpz" && std::string (lmmsWildcards()) == "*.mmp;*.mmpz");
    const auto z = mmpz (text);
    const auto plain = lmmsProjectXml (bytes (text).data(), text.size());
    const auto packed = lmmsProjectXml (z.data(), z.size());
    CHECK (plain && packed && *plain == *packed);
    CHECK (lmmsCreatorVersion (z.data(), z.size()) == "1.2.2");
    const auto a = import (bytes (text)), b = import (z);
    CHECK (a.song && b.song && a.song->channels.size() == b.song->channels.size() && a.song->patterns.size() == b.song->patterns.size());
    CHECK (a.summary.creatorVersion == "1.2.2" && a.summary.fileVersion == 0);
    // not a project, damaged, a preset
    auto bad = import (bytes ("hello world, not xml"));
    CHECK (! bad.song && ! bad.error.empty());
    auto broken = z;
    broken.resize (broken.size() / 2);
    broken[6] ^= 0x55;
    CHECK (! import (broken).song);
    auto preset = import (bytes (R"(<?xml version="1.0"?><lmms-project version="1.0" type="instrumenttracksettings"><head/><instrumenttracksettings/></lmms-project>)"));
    CHECK (! preset.song && preset.error.find ("preset") != std::string::npos);
    CHECK (lmmsCreatorVersion (bytes ("not xml").data(), 7).empty());
}

TEST (lmms190tx_head_mixer_and_routing)
{
    using namespace lmms190tx;
    const auto mixer = R"(<fxmixer><fxchannel num="0" name="Master" volume="1"/>
        <fxchannel num="1" name="Lead" volume="0.5" muted="1"><send channel="0" amount="1"/><send channel="2" amount="0.5"/></fxchannel>
        <fxchannel num="2" name="Bus" volume="1"><send channel="0" amount="0.25"/></fxchannel>
        <fxchannel num="3" name="Only to bus" volume="1"><send channel="2" amount="1"/></fxchannel>
        <fxchannel num="40" name="Unused" volume="1"><send channel="0" amount="1"/></fxchannel></fxmixer>)";
    const auto tracks = instrumentTrack ("A", tosc(), "", R"(vol="100" pan="0" fxch="1" basenote="57")") + instrumentTrack ("B", tosc(), "", R"(vol="100" pan="0" fxch="3" basenote="57")");
    const auto r = import (bytes (project (tracks, R"(bpm="98.5" mastervol="50" masterpitch="2" timesig_numerator="6" timesig_denominator="8")", mixer)));
    CHECK (r.song.has_value());
    const auto& s = *r.song;
    CHECK (std::abs (s.bpm - 98.5) < 1.0e-9 && s.beatsPerBar == 6 && s.beatUnit == 8);
    CHECK (std::abs (s.masterPitch - 200.0f) < 1.0e-3f);
    // the unused channel 40 is left out; the master's fader carries the master volume (50 %)
    CHECK (s.mixer.size() == 4);
    CHECK (std::abs (faderGain (s.mixer[0].volume) - 0.5f) < 1.0e-3f);
    CHECK (s.mixer[1].name == "Lead" && s.mixer[1].muted && std::abs (faderGain (s.mixer[1].volume) - 0.5f) < 1.0e-3f);
    CHECK (s.mixer[1].toMaster && s.mixer[1].sends.size() == 1 && s.mixer[1].sends[0].target == 2 && std::abs (s.mixer[1].sends[0].level - 0.5f) < 1.0e-6f);
    CHECK (s.mixer[2].toMaster && std::abs (s.mixer[2].masterLevel - 0.25f) < 1.0e-6f && s.mixer[2].sends.empty());
    CHECK (! s.mixer[3].toMaster && s.mixer[3].sends.size() == 1 && s.mixer[3].sends[0].target == 2);
    CHECK (s.channels.size() == 2 && s.channels[0].mixerTrack == 1 && s.channels[1].mixerTrack == 3);
}

TEST (lmms190tx_tripleoscillator_notes_and_clips)
{
    using namespace lmms190tx;
    const auto clips = R"(<pattern pos="192" len="192" muted="0" name="Riff">
            <note pos="0" len="48" key="57" vol="100" pan="0"/><note pos="48" len="24" key="69" vol="200" pan="-50"/><note pos="96" len="12" key="60" vol="50" pan="100"/></pattern>
        <pattern pos="576" len="192" muted="1" name="Riff">
            <note pos="0" len="48" key="57" vol="100" pan="0"/><note pos="48" len="24" key="69" vol="200" pan="-50"/><note pos="96" len="12" key="60" vol="50" pan="100"/></pattern>
        <pattern pos="768" len="96" muted="0" name="Short"><note pos="0" len="24" key="57" vol="100" pan="0"/><note pos="120" len="24" key="57" vol="100" pan="0"/></pattern>)";
    const auto r = import (bytes (project (instrumentTrack ("Lead", tosc(), clips, R"(vol="200" pan="-50" fxch="0" basenote="57")"))));
    CHECK (r.song.has_value());
    const auto& s = *r.song;
    CHECK (s.channels.size() == 1 && s.playlistTracks.size() == 1);
    const auto& c = s.channels[0];
    CHECK (c.instrument == InstrumentKind::threeosc && c.name == "Lead");
    // the track at 200 %: unity on the knob, ×4 on the Levels adjustment (×1 for the oscillators' 50 + 25 + 25 %, ×2 for
    // 3x Osc's half level)
    CHECK (c.volume == 1.0f && std::abs (levelAdjustGain (c.misc.levels.volume) - 4.0f) < 1.0e-4f && std::abs (c.pan + 0.5f) < 1.0e-6f);
    // 3x Osc: saw / square / sine, coarse, fine left, stereo detune (right − left), stereo phase −90° = −32, osc 3 pan,
    // the mix shares 50 : 25 : 25 (osc 3 = 32 of 128; osc 2 = 25 / 75 of the rest)
    const auto& st = c.pluginState;
    const std::vector<std::uint8_t> state (st.begin(), st.end());
    CHECK (threeOscStateUsable (state));
    CHECK (threeOscParam (state, 1) == 3 && threeOscParam (state, 8) == 2 && threeOscParam (state, 15) == 0);
    CHECK (threeOscParam (state, 9) == -12 && threeOscParam (state, 16) == 12);
    CHECK (threeOscParam (state, 3) == 0 && threeOscParam (state, 5) == 10 && threeOscParam (state, 4) == -32);
    CHECK (threeOscParam (state, 14) == -64);
    CHECK (threeOscParam (state, 13) == 32 && threeOscParam (state, 6) == 43 && threeOscParam (state, 24) == 0);
    CHECK (has (r.report.converted, "TripleOscillator"));
    // the two identical clips share one pattern; the muted one is a muted clip; LMMS ticks × 20
    CHECK (s.patterns.size() == 2 && s.playlist.size() == 3);
    const auto& p = s.patterns[(std::size_t) s.playlist[0].pattern];
    CHECK (s.playlist[0].start == 192 * 20 && s.playlist[0].length == 192 * 20 && ! s.playlist[0].muted);
    CHECK (s.playlist[1].start == 576 * 20 && s.playlist[1].muted && s.playlist[1].pattern == s.playlist[0].pattern);
    CHECK (p.notes.size() == 3 && p.lengthTicks == 192 * 20);
    // keys: LMMS key k on base 57 sounds 440 · 2^((k − 57) / 12): MIDI 69 is A4, and 3x Osc plays MIDI 57 at 440 Hz
    CHECK (p.notes[0].key == 57 && p.notes[1].key == 69 && p.notes[2].key == 60);
    CHECK (p.notes[0].start == 0 && p.notes[0].length == 48 * 20 && p.notes[1].start == 48 * 20 && p.notes[2].length == 12 * 20);
    // velocities under FL's Init.Vol law: 100 % = 100 / 128, 200 % = 2× the gain, 50 % = half; pans
    CHECK (std::abs (p.notes[0].velocity - 0.78125f) < 1.0e-4f);
    CHECK (std::abs ((std::pow (11.0, 1.28 * p.notes[1].velocity) - 1.0) / 10.0 - 2.0) < 1.0e-4);
    CHECK (std::abs ((std::pow (11.0, 1.28 * p.notes[2].velocity) - 1.0) / 10.0 - 0.5) < 1.0e-4);
    CHECK (std::abs (p.notes[1].pan + 0.5f) < 1.0e-6f && std::abs (p.notes[2].pan - 1.0f) < 1.0e-6f);
    // a note past its clip's end never plays in LMMS: left out
    const auto& shortClip = s.patterns[(std::size_t) s.playlist[2].pattern];
    CHECK (shortClip.notes.size() == 1 && s.playlist[2].length == 96 * 20);
    // the helpers
    CHECK (lmms::midiKey (57, 57) == 69 && lmms::midiKey (69, 69) == 69 && lmms::midiKey (60, 57) == 72);
    CHECK (std::abs (lmms::envelopeSeconds (0.5) - 1.25) < 1.0e-12 && lmms::levelMultiplier (1.0) == 1.0f && lmms::levelMultiplier (0.0) == 0.0f);
}

TEST (lmms190tx_tripleoscillator_shaping_and_modulation)
{
    using namespace lmms190tx;
    const auto shaping = R"(<eldata fres="2" ftype="1" fcut="1500" fwet="1"><elvol pdel="0" att="0.2" hold="0.1" dec="0.4" sustain="0.6" rel="0.3" amt="1"/><elcut amt="0"/><elres amt="0"/></eldata>)";
    const auto r = import (bytes (project (instrumentTrack ("Pad", tosc (R"(modalgo3="2")"), "", R"(vol="100" pan="0" fxch="0" basenote="57")", {}, shaping)
                                           + instrumentTrack ("Ring", tosc().replace (tosc().find ("modalgo2=\"2\""), 12, "modalgo2=\"1\""), ""))));
    CHECK (r.song.has_value() && r.song->channels.size() == 2);
    const auto& st = r.song->channels[0].pluginState;
    std::vector<std::uint8_t> state (st.begin(), st.end());
    const auto at = [&state] (std::size_t o) { std::int32_t v; std::memcpy (&v, state.data() + o, 4); return v; };
    // the volume record (0x60 + 0x44): on, attack 5·0.2² = 0.2 s, hold 0.05 s, sustain 0.6 → 0.36 (LMMS squares the level) = 46,
    // release 0.45 s
    CHECK (at (0x60 + 0x44 + 4) == 1 && at (0x60 + 0x44 + 24) == 46);
    CHECK (std::abs (flp::Channel::envelopeTime (at (0x60 + 0x44 + 12)) - 0.2) < 0.002 && std::abs (flp::Channel::envelopeTime (at (0x60 + 0x44 + 16)) - 0.05) < 0.001);
    CHECK (std::abs (flp::Channel::envelopeTime (at (0x60 + 0x44 + 28)) - 0.45) < 0.004);
    // LMMS's HiPass → FL's high-pass biquad (3), the cutoff and Q on Mod X / Mod Y
    CHECK (at (0x60 + 0x168) == 3 && at (0x60 + 0x15c) > 0 && at (0x60 + 0x15c) < 128 && at (0x60 + 0x160) > 0);
    // osc 2 · osc 3 (modalgo2 = AM) → 3x Osc's osc 3 AM, reported as approximated
    const auto& ring = r.song->channels[1].pluginState;
    CHECK (threeOscParam (std::vector<std::uint8_t> (ring.begin(), ring.end()), 24) == 1);
    CHECK (has (r.report.approximated, "amplitude modulation"));
}

TEST (lmms190tx_beat_bassline_editor)
{
    using namespace lmms190tx;
    const auto afp = [] (const std::string& src) { return R"(<instrument name="audiofileprocessor"><audiofileprocessor src=")" + src + R"(" sframe="0" eframe="1" lframe="0" looped="0" amp="100" reversed="0"/></instrument>)"; };
    // two Beat/Basslines: B/B 0 = a 2-bar kick + 1-bar snare, B/B 1 = the kick's second clip only
    const auto inner = instrumentTrack ("Kick", afp ("drums/kick01.ogg"),
                                        R"(<pattern pos="0" len="384" steps="32"><note pos="0" len="-192" key="57" vol="100" pan="0"/><note pos="192" len="-192" key="57" vol="100" pan="0"/></pattern>
                                           <pattern pos="192" len="192" steps="16"><note pos="96" len="-192" key="57" vol="100" pan="0"/></pattern>)")
                       + instrumentTrack ("Snare", afp ("drums/snare01.ogg"), R"(<pattern pos="0" len="192" steps="16"><note pos="48" len="-192" key="57" vol="100" pan="0"/></pattern>)");
    const auto bb0 = R"(<track type="1" name="Drums" muted="0"><bbtrack><trackcontainer type="bbtrackcontainer">)" + inner
                     + R"(</trackcontainer></bbtrack><bbtco pos="0" len="960" muted="0"/><bbtco pos="1536" len="192" muted="1"/></track>)";
    const auto bb1 = std::string (R"(<track type="1" name="Fill" muted="0"><bbtrack/><bbtco pos="960" len="192" muted="0"/></track>)");
    const std::string root = "/opt/lmms-data";
    const auto r = import (bytes (project (bb0 + bb1)), { root + "/samples/drums/kick01.ogg" }, { root });
    CHECK (r.song.has_value());
    const auto& s = *r.song;
    CHECK (s.channels.size() == 2 && s.channels[0].instrument == InstrumentKind::sampler && s.channels[0].samplePath == root + "/samples/drums/kick01.ogg");
    CHECK (s.channels[1].samplePath.empty() && r.report.missingSamples == 1 && r.report.missingFiles.size() == 1 && r.report.missingFiles[0].path == "drums/snare01.ogg");
    CHECK (s.playlistTracks.size() == 2 && s.playlistTracks[0].name == "Drums");
    // B/B 0 lasts 2 bars (its longest clip): its 960-tick clip repeats it 2 ½ times; the muted clip is muted
    std::vector<const Clip*> row0, row1;
    for (const auto& c : s.playlist)
        (c.track == 0 ? row0 : row1).push_back (&c);
    CHECK (row0.size() == 4 && row1.size() == 1);
    CHECK (row0[0]->start == 0 && row0[0]->length == 384 * 20 && row0[1]->start == 384 * 20 && row0[2]->start == 768 * 20 && row0[2]->length == 192 * 20);
    CHECK (row0[3]->start == 1536 * 20 && row0[3]->muted);
    const auto& p0 = s.patterns[(std::size_t) row0[0]->pattern];
    CHECK (p0.name == "Drums" && p0.lengthTicks == 384 * 20 && p0.notes.size() == 3);
    // the second Beat/Bassline: the kick's second clip
    const auto& p1 = s.patterns[(std::size_t) row1[0]->pattern];
    CHECK (p1.name == "Fill" && p1.notes.size() == 1 && p1.notes[0].start == 96 * 20 && p1.lengthTicks == 192 * 20);
    // step notes (no length): the volume envelope's PAHD time in LMMS 1.2 (hold 1.25 s + decay 0.31 s at 120 BPM)
    CHECK (std::abs ((double) p0.notes[0].length - 1.5625 * 2.0 * ppq) < 2.0);
    // the Sampler: FL's velocity law, the sample at its own pitch on the base note (MIDI 69 → 9 below C5), gated
    CHECK (s.channels[0].sampler.flVelocityLaw && s.channels[0].sampler.pitch == -9.0f && s.channels[0].sampler.release > 0.0f);
}

TEST (lmms190tx_audiofileprocessor_kicker_sf2_and_others)
{
    using namespace lmms190tx;
    const auto afp = R"(<instrument name="audiofileprocessor"><audiofileprocessor src="loops/a.wav" sframe="0.25" eframe="0.75" lframe="0.5" looped="1" amp="400" reversed="1" stutter="1"/></instrument>)";
    const auto ds = R"(<instrument name="audiofileprocessor"><audiofileprocessor src="drumsynth/tr909/kick.ds" sframe="0" eframe="1" amp="100"/></instrument>)";
    const auto kick = R"(<instrument name="kicker"><kicker startfreq="200" endfreq="50" decay="300" dist="0.8" distend="0.8" gain="1" env="0.2" noise="0" click="0" slope="0.1" startnote="0" endnote="0"/></instrument>)";
    const auto sf2 = R"(<instrument name="sf2player"><sf2player src="/fonts/gm.sf2" bank="0" patch="33" gain="1" reverbOn="0" chorusOn="0"/></instrument>)";
    const auto zyn = R"(<instrument name="zynaddsubfx"><zynaddsubfx/></instrument>)";
    const auto vst = R"(<instrument name="vestige"><vestige plugin="C:/VST/Dexed.dll"/></instrument>)";
    const auto r = import (bytes (project (instrumentTrack ("Loop", afp, "") + instrumentTrack ("909", ds, "") + instrumentTrack ("Kick", kick, "")
                                           + instrumentTrack ("Bass", sf2, "") + instrumentTrack ("Pad", zyn, "") + instrumentTrack ("Synth", vst, ""))),
                          { "/proj/loops/a.wav", "/fonts/gm.sf2" });
    CHECK (r.song.has_value() && r.song->channels.size() == 6);
    const auto& ch = r.song->channels;
    const auto& a = ch[0].sampler;
    CHECK (ch[0].instrument == InstrumentKind::sampler && ch[0].samplePath == "/proj/loops/a.wav");
    CHECK (a.regionStart == 0.25f && a.regionEnd == 0.75f && a.reverse && std::abs (a.gainDb - 12.0412f) < 1.0e-3f);
    CHECK (a.useLoopPoints && a.loopStart == (std::int64_t) std::llround (0.5 * 22049) && a.loopEnd == (std::int64_t) std::llround (0.75 * 22049));
    CHECK (has (r.report.notReproduced, "stutter") && has (r.report.notReproduced, "DrumSynth"));
    CHECK (ch[1].instrument == InstrumentKind::sampler && ch[1].samplePath.empty() && r.report.missingSamples == 0);
    // (round 191h-B: the sweep and level fitted to Kicker's power laws, lmms::kickerOnKick; before: max 200, min 50 as saved)
    const auto kickFit = lmms::kickerOnKick (200.0, 50.0, 300.0, 0.2, 0.1, false);
    CHECK (ch[2].instrument == InstrumentKind::kick && lynxdrums::value (ch[2], lynxdrums::param::maxFreq) == (float) kickFit.maxHz
           && lynxdrums::value (ch[2], lynxdrums::param::minFreq) == (float) kickFit.minHz && lynxdrums::value (ch[2], lynxdrums::param::ampDecay) == (float) kickFit.ampDecayMs);
    CHECK (ch[3].instrument == InstrumentKind::soundfont && ch[3].samplePath == "/fonts/gm.sf2" && ch[3].name == "Bass");
    CHECK (ch[4].instrument == InstrumentKind::sampler && ch[4].samplePath.empty() && ch[4].name == "Pad (ZynAddSubFX)" && has (r.report.notReproduced, "ZynAddSubFX"));
    CHECK (ch[5].instrument == InstrumentKind::plugin && ch[5].plugin.foreign.format == ForeignPlugin::Format::vst2 && ch[5].plugin.foreign.name == "Dexed");
    const auto uses = lmmsForeignPlugins (bytes (project (instrumentTrack ("Synth", vst, ""))));
    CHECK (uses.size() == 1 && uses[0].instrument && uses[0].plugin.name == "Dexed");
}

TEST (lmms190tx_effects_and_instrument_chains)
{
    using namespace lmms190tx;
    const auto chain = R"(<fxchain enabled="1" numofeffects="3">
        <effect name="amplifier" on="1" wet="1"><AmplifierControls volume="200" pan="-50" left="100" right="100"/></effect>
        <effect name="ladspaeffect" on="1" wet="1"><ladspacontrols ports="2"/><key><attribute name="file" value="caps"/><attribute name="plugin" value="Plate2x2"/></key></effect>
        <effect name="stereomatrix" on="0" wet="0.5"><stereomatrixcontrols l-l="0" l-r="1" r-l="1" r-r="0"/></effect></fxchain>)";
    auto track = instrumentTrack ("Lead", tosc(), "", R"(vol="100" pan="0" fxch="1" basenote="57")");
    track.replace (track.find (R"(<fxchain enabled="0" numofeffects="0"/>)"), std::strlen (R"(<fxchain enabled="0" numofeffects="0"/>)"), chain);
    const auto mixer = R"(<fxmixer><fxchannel num="0" name="Master" volume="1"/><fxchannel num="1" name="FX" volume="1"><send channel="0" amount="1"/></fxchannel></fxmixer>)";
    const auto r = import (bytes (project (track, R"(bpm="120")", mixer)));
    CHECK (r.song.has_value());
    const auto& s = *r.song;
    // the track's own chain: an insert of its own in front of mixer channel 1
    CHECK (s.mixer.size() == 3 && s.channels[0].mixerTrack == 2 && ! s.mixer[2].toMaster && s.mixer[2].sends.size() == 1 && s.mixer[2].sends[0].target == 1);
    // (round 190zz-b: caps Plate2x2 is no longer dropped: LYNX's Reverb, listed as approximated)
    CHECK (s.mixer[2].effects.size() == 3 && s.mixer[2].effects[0].kind == EffectKind::utility && s.mixer[2].effects[1].kind == EffectKind::reverb
           && s.mixer[2].effects[2].kind == EffectKind::utility);
    // Amplifier 200 %, pan −50: left ×2, right ×1 (LMMS's linear balance); the matrix swaps L / R, switched off, wet 50 %
    const auto& amp = s.mixer[2].effects[0].params;
    CHECK (std::abs (amp[2] - 1.0f) < 1.0e-6f && std::abs (amp[5] - 0.75f) < 1.0e-6f && std::abs (amp[3] - 0.5f) < 1.0e-6f);
    const auto& m = s.mixer[2].effects[2];
    CHECK (! m.enabled && std::abs (m.mix - 0.5f) < 1.0e-6f && std::abs (m.params[2] - 0.5f) < 1.0e-6f && std::abs (m.params[3] - 0.75f) < 1.0e-6f);
    CHECK (has (r.report.approximated, "LADSPA Plate2x2 (caps)") && ! has (r.report.droppedEffects, "Plate2x2") && has (r.report.converted, "Amplifier"));
}

TEST (lmms190tx_automation_tempo_and_lmms13_names)
{
    using namespace lmms190tx;
    // an LMMS 1.3 file: midiclip, patterntrack / patternclip, mixer / mixerchannel / mixch, step notes of type 1, base 69,
    // automationclip with outValue, automated models as child elements with ids
    const std::string text = R"(<?xml version='1.0'?>
<!DOCTYPE lmms-project>
<lmms-project type="song" creatorversion="1.3.0-alpha.2" version="31" creator="LMMS">
  <head timesig_numerator="4" timesig_denominator="4" masterpitch="0" mastervol="100"><bpm value="120" id="7001" scale_type="linear"/></head>
  <song><trackcontainer type="song">
    <track type="0" name="Lead" muted="0" solo="0"><instrumenttrack pan="0" mixch="1" basenote="69" pitch="0" usemasterpitch="1"><vol value="100" id="7002"/>
      <instrument name="tripleoscillator"><tripleoscillator vol0="100" vol1="0" vol2="0" wavetype0="0"/></instrument><fxchain enabled="0" numofeffects="0"/></instrumenttrack>
      <midiclip pos="0" len="384" muted="0" type="1" name=""><note pos="0" len="384" key="69" vol="100" pan="0"/><note pos="0" len="12" key="81" vol="100" pan="0" type="1"/></midiclip></track>
    <track type="5" name="Automation" muted="0"><automationtrack/>
      <automationclip pos="0" len="384" name="Vol" prog="1" tens="1" mute="0"><time pos="0" value="100" outValue="100"/><time pos="192" value="50" outValue="25"/><object id="7002"/></automationclip>
      <automationclip pos="0" len="384" name="Pitch of nothing" prog="0" mute="0"><time pos="0" value="1"/><object id="9999"/></automationclip>
      <automationclip pos="0" len="192" name="Mixer" prog="0" mute="0"><time pos="0" value="0.5"/><object id="7003"/></automationclip></track>
    <track type="5" name="Tempo" muted="0"><automationtrack/>
      <automationclip pos="0" len="768" name="Tempo" prog="0" mute="0"><time pos="0" value="120"/><time pos="384" value="90"/><object id="7001"/></automationclip></track>
  </trackcontainer>
  <mixer><mixerchannel num="0" name="Master" volume="1"/><mixerchannel num="1" name="Lead FX"><volume value="1" id="7003"/><send channel="0" amount="1"/></mixerchannel></mixer>
  <timeline lp0pos="0" lp1pos="384" lpstate="1"/><controllers/></song></lmms-project>
)";
    const auto r = import (bytes (text));
    CHECK (r.song.has_value());
    const auto& s = *r.song;
    CHECK (r.summary.fileVersion == 31 && r.summary.creatorVersion == "1.3.0-alpha.2");
    CHECK (s.channels.size() == 1 && s.channels[0].mixerTrack == 1 && s.mixer.size() == 2 && s.mixer[1].name == "Lead FX");
    const auto& p = s.patterns[(std::size_t) s.playlist[0].pattern];
    // base 69 (1.3): key 69 = A4 (3x Osc's 57); the step note (type 1) gets the envelope's PAHD length
    CHECK (p.notes.size() == 2 && p.notes[0].key == 57 && p.notes[1].key == 69 && p.notes[0].length == 384 * 20 && p.notes[1].length > 1000);
    // the track volume clip → the channel's Levels adjustment volume, with 3x Osc's ×2: 100 % = gain 2, 50 % / 25 % at
    // the jump (two points)
    const Automation* vol = nullptr;
    const Automation* fader = nullptr;
    for (const auto& a : s.automations)
    {
        if (a.target.kind == AutomationTargetKind::channelAdjust && a.target.param == leveladjust::volume)
            vol = &a;
        if (a.target.kind == AutomationTargetKind::mixerVolume && a.target.index == 1)
            fader = &a;
    }
    // (LMMS's linear ramp in percent: 63 points in between, every 3 LMMS ticks, so the gain falls in a straight line)
    CHECK (vol != nullptr && vol->points.size() == 66);
    if (vol != nullptr && vol->points.size() == 66)
    {
        const auto& pts = vol->points;
        CHECK (std::abs (levelAdjustGain (2.0f * pts[0].value) - 2.0f) < 1.0e-4f && pts[64].tick == 192 * 20 && pts[65].tick == 192 * 20);
        CHECK (std::abs (levelAdjustGain (2.0f * pts[64].value) - 1.0f) < 1.0e-4f && std::abs (levelAdjustGain (2.0f * pts[65].value) - 0.5f) < 1.0e-4f);
        CHECK (pts[32].tick == 96 * 20 && std::abs (levelAdjustGain (2.0f * pts[32].value) - 1.5f) < 1.0e-4f);
        CHECK (std::abs (levelAdjustGain (r.song->channels[0].misc.levels.volume) - 2.0f) < 1.0e-4f);
    }
    CHECK (fader != nullptr && fader->points.size() == 1 && std::abs (faderGain (fader->points[0].value) - 0.5f) < 1.0e-3f);
    CHECK (has (r.report.notReproduced, "Automation of a control LYNX could not find"));
    // the tempo clip → LYNX's tempo markers: 120 at the start, 90 at beat 8
    const auto marks = tempomarkers::list (s);
    CHECK (marks.size() == 1 && std::abs (tempomarkers::startTempo (s) - 120.0) < 1.0e-6);
    if (marks.size() == 1)
        CHECK (marks[0].tick == 384 * 20 && std::abs (marks[0].bpm - 90.0) < 1.0e-6 && ! marks[0].glide);
    // the automation clips sit on their tracks' rows; the loop points
    for (const auto& c : s.playlist)
        if (c.kind == ClipKind::automation && c.automation >= 0 && &s.automations[(std::size_t) c.automation] == vol)
            CHECK (c.track == 1 && c.start == 0 && c.length == 384 * 20);
    CHECK (s.loopStart == 0 && s.loopEnd == 384 * 20);
}

TEST (lmms190tx_sample_tracks)
{
    using namespace lmms190tx;
    const auto tracks = std::string (R"(<track type="2" name="Vocals" muted="0"><sampletrack vol="200" pan="50"><fxchain enabled="0" numofeffects="0"/></sampletrack>
        <sampletco pos="192" len="384" muted="0" src="vox.wav"/><sampletco pos="768" len="192" muted="1" src="vox.wav"/><sampletco pos="0" len="96" src="" data="AAAA"/></track>
      <track type="2" name="FX" muted="1"><sampletrack vol="100" pan="0" mixch="1"/><sampleclip pos="0" len="192" off="-48" src="hit.wav" reversed="1"/></track>)");
    const auto mixer = R"(<fxmixer><fxchannel num="0" name="Master" volume="1"/><fxchannel num="1" name="FX" volume="1"><send channel="0" amount="1"/></fxchannel></fxmixer>)";
    const auto r = import (bytes (project (tracks, R"(bpm="120")", mixer)), { "/proj/vox.wav", "/proj/hit.wav" });
    CHECK (r.song.has_value());
    const auto& s = *r.song;
    CHECK (s.channels.size() == 2 && s.channels[0].instrument == InstrumentKind::audioClip && s.channels[0].samplePath == "/proj/vox.wav");
    CHECK (std::abs (levelAdjustGain (s.channels[0].misc.levels.volume) - 2.0f) < 1.0e-4f && std::abs (s.channels[0].pan - 0.5f) < 1.0e-6f);
    CHECK (s.channels[1].mixerTrack == 1 && s.playlistTracks[1].muted && s.playlistTracks[0].mode == PlaylistTrackMode::audio);
    std::vector<const Clip*> audio;
    for (const auto& c : s.playlist)
        if (c.kind == ClipKind::audio)
            audio.push_back (&c);
    CHECK (audio.size() == 3);
    if (audio.size() == 3)
    {
        CHECK (audio[0]->start == 0 && audio[0]->offset == 48 * 20 && audio[0]->reversed && audio[0]->channel == 1);
        CHECK (audio[1]->start == 192 * 20 && audio[1]->length == 384 * 20 && ! audio[1]->muted && audio[1]->channel == 0);
        CHECK (audio[2]->start == 768 * 20 && audio[2]->muted);
    }
    CHECK (has (r.report.notReproduced, "stored in the project"));
}

TEST (lmms190tx_chord_stacking_and_arpeggiator)
{
    using namespace lmms190tx;
    // the octave "chord" over 3 octaves: each note plays on 3 octaves; another chord is reported; the arpeggiator maps
    const auto clip = std::string (R"(<pattern pos="0" len="192"><note pos="0" len="48" key="57" vol="100" pan="0"/></pattern>)");
    const auto stack = R"(<chordcreator chord="0" chordrange="3" chord-enabled="1"/><arpeggiator arp-enabled="1" arp="0" arprange="2" arptime="250" arpgate="50" arpdir="1" arpmode="0" syncmode="0"/>)";
    const auto minor = R"(<chordcreator chord="5" chordrange="1" chord-enabled="1"/>)";
    const auto r = import (bytes (project (instrumentTrack ("Stack", tosc(), clip, R"(vol="100" pan="0" fxch="0" basenote="57")", stack)
                                           + instrumentTrack ("Minor", tosc(), clip, R"(vol="100" pan="0" fxch="0" basenote="57")", minor))));
    CHECK (r.song.has_value());
    const auto& s = *r.song;
    std::vector<int> keys;
    for (const auto& n : s.patterns[(std::size_t) s.playlist[0].pattern].notes)
        keys.push_back (n.key);
    std::sort (keys.begin(), keys.end());
    CHECK ((keys == std::vector<int> { 57, 69, 81 }));
    const auto& a = s.channels[0].arp;
    // down, 2 octaves, 250 ms at 120 BPM = half a beat, gate 50 %
    CHECK (a.direction == 2 && a.range == 2 && std::abs (a.stepBeats - 0.5f) < 1.0e-6f && std::abs (a.gate - 0.5f) < 1.0e-6f);
    CHECK (s.channels[1].arp.direction == 0 && has (r.report.notReproduced, "chord stacking with a chord") && has (r.report.converted, "arpeggiator"));
}

TEST (lmms190tx_lookahead_limiter_and_cutoff_envelope)
{
    using namespace lmms190tx;
    // the master's Fast Lookahead Limiter (LMMS's bundled LADSPA 1913): input −12.8 dB → a Utility in front, limit 0 dB
    const auto mixer = R"(<fxmixer><fxchannel num="0" name="Master" volume="1"><fxchain enabled="1" numofeffects="1">
        <effect name="ladspaeffect" on="1" wet="1"><ladspacontrols ports="3"><port00 data="-12.8"/><port01 data="-3"/><port02 data="100"/></ladspacontrols>
        <key><attribute name="file" value="fast_lookahead_limiter_1913"/><attribute name="plugin" value="fastLookaheadLimiter"/></key></effect></fxchain></fxchannel></fxmixer>)";
    // a cutoff envelope of amount 0.5 on a 1 kHz low-pass: its top is 1000 + 0.25 · 6000 = 2500 Hz
    const auto shaping = R"(<eldata fres="0.5" ftype="0" fcut="1000" fwet="1"><elvol amt="0"/><elcut amt="0.5" att="0" hold="0" dec="0.2" sustain="0" rel="0.1"/><elres amt="0"/></eldata>)";
    const auto afp = R"(<instrument name="audiofileprocessor"><audiofileprocessor src="a.wav" sframe="0" eframe="1" amp="100"/></instrument>)";
    const auto r = import (bytes (project (instrumentTrack ("Osc", tosc(), "", R"(vol="100" pan="0" fxch="0" basenote="57")", {}, shaping)
                                           + instrumentTrack ("Smp", afp, "", R"(vol="100" pan="0" fxch="0" basenote="57")", {}, shaping), R"(bpm="120")", mixer)),
                          { "/proj/a.wav" });
    CHECK (r.song.has_value());
    const auto& fx = r.song->mixer[0].effects;
    CHECK (fx.size() == 2 && fx[0].kind == EffectKind::utility && fx[1].kind == EffectKind::limiter);
    if (fx.size() == 2)
    {
        CHECK (std::abs (fx[0].params[0] * 48.0f - 24.0f + 12.8f) < 1.0e-3f);
        CHECK (std::abs (fx[1].params[0] * 12.0f - 12.0f + 3.0f) < 1.0e-4f && fx[1].params[1] == 0.0f && std::abs (fx[1].params[2] - 0.5f) < 1.0e-4f);
    }
    CHECK (has (r.report.converted, "fastLookaheadLimiter"));
    CHECK (std::abs (lmms::cutoffPeakHz (1000.0, 0.5) - 2500.0) < 1.0e-9 && std::abs (lmms::cutoffPeakHz (1000.0, -0.5) - 20.0) < 1.0e-9);
    // the Sampler: octaves from the cutoff to the top
    const auto& smp = r.song->channels[1].sampler;
    CHECK (smp.cutoff == 1000.0f && std::abs (smp.filterEnv.amount - (float) std::log2 (2.5)) < 1.0e-5f);
    // 3x Osc: Mod X's record amount = half the Mod X distance (FL's 128 = the whole range)
    const std::vector<std::uint8_t> st (r.song->channels[0].pluginState.begin(), r.song->channels[0].pluginState.end());
    std::int32_t amount = 0, modX = 0;
    std::memcpy (&amount, st.data() + 0x60 + 2 * 0x44 + 32, 4);
    std::memcpy (&modX, st.data() + 0x60 + 0x15c, 4);
    CHECK (modX > 0 && amount > 0 && amount < 64);
}
