// --- Live set (.als) interop, round 190ug (the 0.1.34 Ableton Live study): MIDI clips' clip envelopes (Live's Session
// automation) as their patterns' event lanes and back, and Live's Create Follow Action Chain. The sets are written by
// the tests (only the elements the importer reads; the shapes follow Live 12.4.16's own save of the round's probe set
// s1, /mnt/e/lynx-work/ableton034_190ug/live/saved).

#include "core/AlsExport.h"
#include "core/AlsImport.h"
#include "core/ClipLauncher.h"
#include "core/EventEdit.h"

namespace als190ug
{
using als175a::bytesOf;
using als175a::midiNote;
using als175a::name;
using als175a::v;

inline std::string fe (double t, double value)
{
    return "<FloatEvent Id=\"0\" Time=\"" + std::to_string (t) + "\" Value=\"" + std::to_string (value) + "\" />";
}

inline std::string clipEnvelope (int pointee, const std::string& events)
{
    return "<ClipEnvelope Id=\"0\"><EnvelopeTarget>" + v ("PointeeId", std::to_string (pointee)) + "</EnvelopeTarget><Automation><Events>" + events +
           "</Events></Automation><LoopSlot><Value /></LoopSlot></ClipEnvelope>";
}

inline std::string loop (double start, double end, bool on)
{
    return "<Loop>" + v ("LoopStart", std::to_string (start)) + v ("LoopEnd", std::to_string (end)) + v ("StartRelative", "0") +
           v ("LoopOn", on ? "true" : "false") + v ("OutMarker", std::to_string (end)) + "</Loop>";
}

// A MIDI track "Keys" (mixer: Volume 100 (its modulation target 105), Pan 101, the send to return A 110; its MIDI
// controller target 120 = pitch bend) and a return "A". Scene 1: a Session clip "Riff" (loop 0…4) whose envelopes
// move the volume (0 dB → −12 dB at beat 2 → 0 dB at 4), the send (−inf → 0 dB at beat 2), plus a modulation envelope
// on the volume and a pitch-bend envelope (both listed, not kept). The arrangement: a clip "Arr" of 4 beats looping a
// 2-beat loop with a volume envelope (0 dB → −12 dB at beat 1): two passes of it.
inline std::string envelopeSet()
{
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
    const auto notes = "<Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" + midiNote (0, 0.5, 100) + midiNote (1, 0.5, 100) + "</Notes>" + v ("MidiKey", "60") +
                       "</KeyTrack></KeyTracks></Notes>";
    const auto envelopes = "<Envelopes><Envelopes>" + clipEnvelope (100, fe (0, 1.0) + fe (2, 0.251189) + fe (4, 1.0)) +
                           clipEnvelope (110, fe (0, 0.000316) + fe (2, 1.0)) + clipEnvelope (105, fe (0, 1.0) + fe (4, 0.0)) +
                           clipEnvelope (120, fe (0, 0.0) + fe (2, 8191.0)) + "</Envelopes></Envelopes>";
    const auto riff = "<MidiClip Id=\"0\" Time=\"0\">" + v ("CurrentStart", "0") + v ("CurrentEnd", "4") + v ("Name", "Riff") + loop (0, 4, true) + envelopes + notes +
                      "</MidiClip>";
    const auto arr = "<MidiClip Id=\"0\" Time=\"8\">" + v ("CurrentStart", "8") + v ("CurrentEnd", "12") + v ("Name", "Arr") + loop (0, 2, true) +
                     "<Envelopes><Envelopes>" + clipEnvelope (100, fe (0, 1.0) + fe (1, 0.251189)) + "</Envelopes></Envelopes>" + notes + "</MidiClip>";
    const auto mixer = std::string ("<Mixer><Volume><Manual Value=\"1\" /><AutomationTarget Id=\"100\" /><ModulationTarget Id=\"105\" /></Volume>") +
                       "<Pan><Manual Value=\"0\" /><AutomationTarget Id=\"101\" /></Pan><Speaker><Manual Value=\"true\" /></Speaker><Sends>" +
                       "<TrackSendHolder Id=\"0\"><Send><Manual Value=\"0.000316\" /><AutomationTarget Id=\"110\" /></Send>" + v ("EnabledByUser", "true") +
                       "</TrackSendHolder></Sends></Mixer>";
    s += "<MidiTrack Id=\"10\">" + name ("Keys") + v ("TrackGroupId", "-1") + "<DeviceChain>" + mixer + "<AudioOutputRouting>" + v ("Target", "AudioOut/Main") +
         "</AudioOutputRouting><MainSequencer><MidiControllers><ControllerTargets.0 Id=\"120\" /></MidiControllers><ClipTimeable><ArrangerAutomation><Events>" +
         arr + "</Events></ArrangerAutomation></ClipTimeable><ClipSlotList><ClipSlot Id=\"0\"><ClipSlot><Value>" + riff + "</Value></ClipSlot>" +
         v ("HasStop", "true") + "</ClipSlot></ClipSlotList></MainSequencer><DeviceChain><Devices /></DeviceChain></DeviceChain>" +
         "<AutomationEnvelopes><Envelopes /></AutomationEnvelopes></MidiTrack>";
    s += "<ReturnTrack Id=\"30\">" + name ("A") + "<DeviceChain>" + als175a::mixer (300, 1.0, 0.0, true, { 0.000316 }) + "<AudioOutputRouting>" +
         v ("Target", "AudioOut/Main") + "</AudioOutputRouting><DeviceChain><Devices /></DeviceChain></DeviceChain></ReturnTrack>";
    s += "</Tracks><MainTrack><DeviceChain>" +
         als175a::mixer (900, 1.0, 0.0, true, {}, "<Tempo><Manual Value=\"120\" /><AutomationTarget Id=\"950\" /></Tempo><TimeSignature><Manual Value=\"201\" /></TimeSignature>") +
         "</DeviceChain><AutomationEnvelopes><Envelopes /></AutomationEnvelopes></MainTrack>";
    s += "<Scenes><Scene Id=\"0\">" + v ("Name", "One") + "</Scene></Scenes></LiveSet>\n</Ableton>\n";
    return s;
}

inline std::optional<lynx::Song> load (const std::string& text, lynx::FlpImportReport* report = nullptr)
{
    lynx::AlsImportOptions o;
    o.common.projectFolder = "E:/sets";
    o.common.fileExists = [] (const std::string&) { return true; };
    o.common.report = report;
    o.sessionOnPlaylist = false;
    std::string error;
    return lynx::importAls (bytesOf (text), o, &error);
}

inline const lynx::Pattern* patternNamed (const lynx::Song& s, const std::string& n)
{
    for (const auto& p : s.patterns)
        if (p.name == n)
            return &p;
    return nullptr;
}

inline const lynx::PatternEvents* laneOf (const lynx::Pattern& p, lynx::AutomationTargetKind kind)
{
    for (const auto& l : p.events)
        if (l.target.kind == kind)
            return &l;
    return nullptr;
}

inline int reported (const std::map<std::string, int>& list, const std::string& part)
{
    int n = 0;
    for (const auto& [text, count] : list)
        if (text.find (part) != std::string::npos)
            n += count;
    return n;
}

inline double dbOf (float position)
{
    const auto g = lynx::faderGain (position);
    return g > 0.0f ? 20.0 * std::log10 ((double) g) : -200.0;
}
} // namespace als190ug

// A Session MIDI clip's envelopes on its track's volume and send become its pattern's event lanes (Live's Session
// automation = LYNX's pattern events), with Live's values on the fader travel; a modulation envelope and a pitch-bend
// envelope are listed, not kept
TEST (als190ug_session_clip_envelopes_become_pattern_events)
{
    using namespace als190ug;
    lynx::FlpImportReport report;
    const auto s = load (envelopeSet(), &report);
    CHECK (s.has_value());
    if (! s)
        return;
    const auto* riff = patternNamed (*s, "Riff");
    CHECK (riff != nullptr);
    if (riff == nullptr)
        return;
    const auto* vol = laneOf (*riff, lynx::AutomationTargetKind::mixerVolume);
    const auto* send = laneOf (*riff, lynx::AutomationTargetKind::mixerSend);
    CHECK (vol != nullptr && send != nullptr);
    CHECK (laneOf (*riff, lynx::AutomationTargetKind::mixerPan) == nullptr);
    if (vol == nullptr || send == nullptr)
        return;
    CHECK (vol->target.index >= 1 && vol->target.index < (int) s->mixer.size());
    CHECK (send->target.index == vol->target.index && send->target.slot != send->target.index);
    CHECK (std::abs (dbOf (vol->valueAt (0.0)) - 0.0) < 0.2);
    CHECK (std::abs (dbOf (vol->valueAt (2.0 * lynx::ppq)) + 12.0) < 0.3);
    CHECK (std::abs (dbOf (vol->valueAt (3.97 * lynx::ppq)) - 0.0) < 0.3);
    // halfway down: Live's straight line along its fader travel (core/LiveFader.h), not a straight line in LYNX's gain
    CHECK (dbOf (vol->valueAt (1.0 * lynx::ppq)) < -2.0 && dbOf (vol->valueAt (1.0 * lynx::ppq)) > -10.0);
    CHECK (send->valueAt (0.0) == 0.0f);
    CHECK (std::abs (dbOf (send->valueAt (2.0 * lynx::ppq))) < 0.3);
    CHECK (vol->events.size() > 8 && vol->events.size() < 600); // (a 1/32-beat grid where the value moves)
    CHECK (std::is_sorted (vol->events.begin(), vol->events.end(), [] (const lynx::PatternEvent& a, const lynx::PatternEvent& b) { return a.tick < b.tick; }));
    CHECK (reported (report.converted, "Clip envelopes of MIDI clips") == 3); // (Riff's two, Arr's one)
    CHECK (reported (report.notReproduced, "Clip modulation envelopes") == 1);
    CHECK (reported (report.notReproduced, "MIDI controller clip envelopes") == 1);
    // the send at −inf with an envelope got its route (as an arrangement envelope gives one)
    CHECK (s->routes (vol->target.index, send->target.slot));
}

// An arrangement clip looping a 2-beat loop over 4 beats: the pattern holds both passes, and each pass starts the
// envelope again (the envelope loops with the clip)
TEST (als190ug_clip_envelope_loops_with_the_clip)
{
    using namespace als190ug;
    const auto s = load (envelopeSet());
    CHECK (s.has_value());
    if (! s)
        return;
    const auto* arr = patternNamed (*s, "Arr");
    CHECK (arr != nullptr);
    if (arr == nullptr)
        return;
    const auto* vol = laneOf (*arr, lynx::AutomationTargetKind::mixerVolume);
    CHECK (vol != nullptr);
    if (vol == nullptr)
        return;
    CHECK (std::abs (dbOf (vol->valueAt (0.0))) < 0.2);
    CHECK (std::abs (dbOf (vol->valueAt (1.5 * lynx::ppq)) + 12.0) < 0.3); // (held after the last point)
    CHECK (std::abs (dbOf (vol->valueAt (2.0 * lynx::ppq))) < 0.2);         // the second pass starts at 0 dB again
    CHECK (std::abs (dbOf (vol->valueAt (3.5 * lynx::ppq)) + 12.0) < 0.3);
}

// .als export: a grid MIDI clip's events on its own track's volume / send are written as the Session clip's clip
// envelopes (pointing at that track's Mixer targets), and the import brings them back
TEST (als190ug_clip_envelopes_round_trip)
{
    using namespace als190ug;
    const auto s = load (envelopeSet());
    CHECK (s.has_value());
    if (! s)
        return;
    const auto out = lynx::exportAls (*s);
    CHECK (! out.xml.empty());
    CHECK (out.xml.find ("<ClipEnvelope") != std::string::npos);
    CHECK (out.xml.find ("@lynx-") == std::string::npos); // (every placeholder replaced by an id)
    lynx::FlpImportReport report;
    const auto back = load (out.xml, &report);
    CHECK (back.has_value());
    if (! back)
        return;
    const auto* riff = patternNamed (*back, "Riff");
    CHECK (riff != nullptr);
    if (riff == nullptr)
        return;
    const auto* vol = laneOf (*riff, lynx::AutomationTargetKind::mixerVolume);
    const auto* send = laneOf (*riff, lynx::AutomationTargetKind::mixerSend);
    CHECK (vol != nullptr && send != nullptr);
    if (vol == nullptr || send == nullptr)
        return;
    CHECK (std::abs (dbOf (vol->valueAt (0.0))) < 0.2);
    CHECK (std::abs (dbOf (vol->valueAt (2.0 * lynx::ppq)) + 12.0) < 0.4);
    CHECK (std::abs (dbOf (send->valueAt (2.0 * lynx::ppq))) < 0.4);
    CHECK (reported (report.notReproduced, "Clip envelopes of a device parameter") == 0);
}

// Live 12's Create Follow Action Chain [LIVE 12.4.16, round 190ug's s1-chain2 / s1-chain3]: Next 100 % on each clip of a
// track's run, Jump to the run's first clip on the last; a track with one clip in the range is left alone
TEST (als190ug_create_follow_action_chain)
{
    lynx::Song song;
    auto& grid = lynx::launcher::ensureGrid (song);
    grid.scenes.resize (5);
    lynx::Clip c;
    c.kind = lynx::ClipKind::pattern;
    c.length = 4 * lynx::ppq;
    for (int scene = 1; scene <= 3; ++scene)
        CHECK (lynx::launcher::setClip (song, 0, scene, c) >= 0);
    CHECK (lynx::launcher::setClip (song, 1, 2, c) >= 0);
    // a clip's own follow action before the chain: Previous / Any at 60 / 40 after 2 passes, unlinked
    if (auto* slot = lynx::launcher::settingsAt (*song.clipGrid, 0, 2))
    {
        slot->follow = { true, lynx::FollowKind::previous, lynx::FollowKind::any, 60, 40, 0, 3, false, 2, 6 * lynx::ppq };
        slot->mode = lynx::LaunchMode::toggle;
    }
    CHECK (lynx::launcher::createFollowChain (*song.clipGrid, 0, 1, 1, 4) == 3);
    for (int scene = 1; scene <= 3; ++scene)
    {
        const auto* slot = lynx::launcher::settingsAt (*song.clipGrid, 0, scene);
        CHECK (slot != nullptr);
        if (slot == nullptr)
            continue;
        const auto& f = slot->follow;
        CHECK (f.enabled && f.linked && f.iterations == 1 && f.chanceA == 100 && f.b == lynx::FollowKind::none && f.chanceB == 0 && f.jumpB == 0);
        CHECK (f.a == (scene == 3 ? lynx::FollowKind::jump : lynx::FollowKind::next));
        CHECK (f.jumpA == (scene == 3 ? 1 : 0)); // (the run's first clip: scene 1 here, Live's JumpIndexA 2)
    }
    CHECK (lynx::launcher::settingsAt (*song.clipGrid, 0, 2)->mode == lynx::LaunchMode::toggle); // (launch settings stay)
    CHECK (! lynx::launcher::settingsAt (*song.clipGrid, 1, 2)->follow.enabled); // (one clip: no chain)
    CHECK (lynx::launcher::createFollowChain (*song.clipGrid, 1, 0, 1, 4) == 0);
}

namespace als190ug
{
// A MIDI track with one Arrangement clip at beat 8, 4 beats long, showing content 2…6 (Loop off) of notes at 0.5 (hidden
// before), 1.9999997 (Live's hair before the start), 3 (inside) and 6.5 (hidden after)
inline std::string oneShotSet()
{
    std::string notes = "<Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" + midiNote (0.5, 0.5, 90) +
                        "<MidiNoteEvent Time=\"1.99999974\" Duration=\"0.5\" Velocity=\"100\" OffVelocity=\"64\" IsEnabled=\"true\" />" +
                        midiNote (3.0, 0.5, 110) + midiNote (6.5, 0.5, 70) + "</Notes>" + v ("MidiKey", "60") + "</KeyTrack></KeyTracks></Notes>";
    const auto clip = "<MidiClip Id=\"0\" Time=\"8\">" + v ("CurrentStart", "8") + v ("CurrentEnd", "12") + v ("Name", "Cut") + "<Loop>" + v ("LoopStart", "2") +
                      v ("LoopEnd", "6") + v ("StartRelative", "0") + v ("LoopOn", "false") + v ("OutMarker", "6") + "</Loop>" + notes + "</MidiClip>";
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
    s += "<MidiTrack Id=\"10\">" + name ("Keys") + v ("TrackGroupId", "-1") + "<DeviceChain>" + als175a::mixer (100, 1.0, 0.0, true) + "<AudioOutputRouting>" +
         v ("Target", "AudioOut/Main") + "</AudioOutputRouting><MainSequencer><ClipTimeable><ArrangerAutomation><Events>" + clip +
         "</Events></ArrangerAutomation></ClipTimeable><ClipSlotList /></MainSequencer><DeviceChain><Devices /></DeviceChain></DeviceChain>" +
         "<AutomationEnvelopes><Envelopes /></AutomationEnvelopes></MidiTrack>";
    s += "</Tracks><MainTrack><DeviceChain>" +
         als175a::mixer (900, 1.0, 0.0, true, {}, "<Tempo><Manual Value=\"120\" /><AutomationTarget Id=\"950\" /></Tempo><TimeSignature><Manual Value=\"201\" /></TimeSignature>") +
         "</DeviceChain><AutomationEnvelopes><Envelopes /></AutomationEnvelopes></MainTrack></LiveSet>\n</Ableton>\n";
    return s;
}

inline const lynx::Clip* patternClip (const lynx::Song& s)
{
    for (const auto& c : s.playlist)
        if (c.kind == lynx::ClipKind::pattern)
            return &c;
    return nullptr;
}

// the notes a pattern clip plays (pattern ticks inside its window)
inline std::vector<std::int64_t> heard (const lynx::Song& s, const lynx::Clip& c)
{
    std::vector<std::int64_t> out;
    for (const auto& n : s.patterns[(std::size_t) c.pattern].notes)
        if (n.start >= c.offset && n.start < c.offset + c.length)
            out.push_back (n.start - c.offset);
    return out;
}
} // namespace als190ug

// A one-shot Arrangement clip keeps the notes outside its window (Live keeps them; its demo set holds 22,516 such notes):
// the pattern holds them all and the Playlist clip shows the window; a note a hair before the start plays at the start
TEST (als190ug_one_shot_clip_keeps_notes_outside_its_window)
{
    using namespace als190ug;
    const auto s = load (oneShotSet());
    CHECK (s.has_value());
    if (! s)
        return;
    const auto* c = patternClip (*s);
    CHECK (c != nullptr);
    if (c == nullptr)
        return;
    const auto& p = s->patterns[(std::size_t) c->pattern];
    CHECK (p.notes.size() == 4);
    CHECK (c->start == 8 * lynx::ppq && c->length == 4 * lynx::ppq);
    CHECK (c->offset == 4 * lynx::ppq); // (the pattern starts a whole bar before the window: content 2 − 4 = −2)
    CHECK ((heard (*s, *c) == std::vector<std::int64_t> { 0, 1 * lynx::ppq }));
    CHECK (p.effectiveLength (s->meter()) >= c->offset + c->length);
}

// …and the export writes them back hidden (LoopStart = the window's start), so Live → LYNX → Live keeps them
TEST (als190ug_one_shot_clip_hidden_notes_round_trip)
{
    using namespace als190ug;
    const auto s = load (oneShotSet());
    CHECK (s.has_value());
    if (! s)
        return;
    const auto out = lynx::exportAls (*s);
    CHECK (out.xml.find ("<LoopStart Value=\"4\"") != std::string::npos);
    const auto back = load (out.xml);
    CHECK (back.has_value());
    if (! back)
        return;
    const auto* c = patternClip (*back);
    CHECK (c != nullptr);
    if (c == nullptr)
        return;
    CHECK (back->patterns[(std::size_t) c->pattern].notes.size() == 4);
    CHECK ((heard (*back, *c) == std::vector<std::int64_t> { 0, 1 * lynx::ppq }));
    CHECK (c->start == 8 * lynx::ppq && c->length == 4 * lynx::ppq);
}

// --- round 190ug follow-up (owner decision): audio dropped in the Clip-launch layout follows the tempo (Live's Auto-Warp)
#include "core/ClipWarp.h"
#include "core/ExtrasDefaults.h"

namespace als190ug
{
// `seconds` of 1 kHz bursts every half second (a 120 BPM loop's beats), 44.1 kHz stereo
inline lynx::SampleData beatLoop (double seconds)
{
    lynx::SampleData s;
    s.sampleRate = 44100.0;
    s.left.assign ((std::size_t) (seconds * 44100.0), 0.0f);
    for (double t = 0.0; t + 0.03 < seconds; t += 0.5)
        for (long i = 0; i < 882; ++i)
            s.left[(std::size_t) (std::lround (t * 44100.0) + i)] = (float) (0.7 * std::exp (-(double) i / 300.0) * std::sin (2.0 * 3.141592653589793 * 1000.0 * (double) i / 44100.0));
    s.right = s.left;
    return s;
}

inline lynx::Song songWithAudio (double bpm, double seconds)
{
    lynx::Song s;
    s.bpm = bpm;
    lynx::ChannelDef c;
    c.instrument = lynx::InstrumentKind::audioClip;
    c.samplePath = "loop.wav";
    s.channels.push_back (c);
    lynx::Clip clip;
    clip.kind = lynx::ClipKind::audio;
    clip.channel = (int) s.channels.size() - 1;
    clip.length = (std::int64_t) (seconds * bpm / 60.0 * lynx::ppq);
    s.playlist.push_back (clip);
    return s;
}
} // namespace als190ug

TEST (als190ug_dropped_loop_follows_the_tempo)
{
    using namespace als190ug;
    // the switches: on in the Clip-launch layout, off in the Pattern layout (FL), the Simple layout keeps its own handling
    CHECK (lynx::extras::defaultOn ("audio.autoWarpDropClipLaunch") && ! lynx::extras::defaultOn ("audio.autoWarpDrop"));
    CHECK (lynx::clipwarp::dropAutoWarpClipLaunch == lynx::extras::defaultOn ("audio.autoWarpDropClipLaunch"));
    CHECK (lynx::clipwarp::dropAutoWarpPattern == lynx::extras::defaultOn ("audio.autoWarpDrop"));
    CHECK (lynx::clipwarp::dropAutoWarps (lynx::layoutstyle::Style::clipLaunch));
    CHECK (! lynx::clipwarp::dropAutoWarps (lynx::layoutstyle::Style::pattern));
    CHECK (! lynx::clipwarp::dropAutoWarps (lynx::layoutstyle::Style::simple));
    // a 4-second 120 BPM loop dropped in a 100 BPM project: 8 beats, and its clip lasts 8 beats
    const auto loop = beatLoop (4.0);
    auto s = songWithAudio (100.0, 4.0);
    CHECK (lynx::clipwarp::autoWarpDropped (s, 0, loop, "drum loop"));
    CHECK (std::abs (s.channels[0].sampler.stretchBeats - 8.0f) < 0.05f);
    CHECK (s.channels[0].sampler.keepPitch);
    CHECK (std::abs ((double) s.playlist[0].length - 8.0 * lynx::ppq) < 0.05 * lynx::ppq);
    // a tempo in the name wins
    auto named = songWithAudio (100.0, 4.0);
    CHECK (lynx::clipwarp::autoWarpDropped (named, 0, loop, "loop 90 bpm"));
    CHECK (std::abs (named.channels[0].sampler.stretchBeats - 6.0f) < 0.05f);
    // a one-shot (under 2 s, no tempo in its name) keeps its own speed
    auto shot = songWithAudio (100.0, 0.6);
    CHECK (! lynx::clipwarp::autoWarpDropped (shot, 0, beatLoop (0.6), "kick"));
    CHECK (shot.channels[0].sampler.stretchBeats == 0.0f);
}
