// Round 190yh (0.1.35 audit batches B11 formats leftovers + B9 release process): the core parts.
#include "core/ExportOptions.h"
#include "core/MidiControls.h"
#include "core/FlmExport.h"
#include "core/FlmFormat.h"
#include "core/DawProject.h"
#include "core/Mp3Encoder.h"

TEST (formatsci190yh_midi_export_lists_what_it_leaves_out)
{
    using namespace lynx;
    auto song = Song::makeDefault();
    song.mode = PlayMode::pattern;
    song.patterns.resize (1);
    song.currentPattern = 0;
    song.patterns[0].notes.clear();
    song.channels[0].volume = ChannelDef {}.volume; // (the demo's Kick is at 90 %: back to the channel default)
    song.channels[0].pan = 0.0f;
    Note plain;
    plain.channel = 0;
    song.patterns[0].notes.push_back (plain);
    // a plain pattern of notes at the channel's defaults: nothing is left out
    CHECK (exportopts::midiExportLosses (song).empty());
    auto slide = plain, panned = plain, fine = plain;
    slide.slide = true;
    slide.start = 96;
    panned.pan = -0.5f;
    panned.start = 192;
    fine.finePitch = 20.0f;
    fine.start = 288;
    song.patterns[0].notes.push_back (slide);
    song.patterns[0].notes.push_back (panned);
    song.patterns[0].notes.push_back (fine);
    song.channels[0].volume = 0.5f;
    const auto losses = exportopts::midiExportLosses (song);
    const auto count = [&losses] (const std::string& start) {
        for (const auto& l : losses)
            if (l.text.rfind (start, 0) == 0)
                return l.count;
        return -1;
    };
    CHECK (count ("Note slides") == 1);
    CHECK (count ("Per-note pan") == 1);
    CHECK (count ("Per-note fine pitch") == 1);
    CHECK (count ("Channel volume and pan") == -1); // (round 190yw: written as CC 7 / 10, midiExportControllers)
    CHECK (count ("Automation clips") == -1); // (pattern mode: the Playlist does not play)
    for (const auto& l : losses)
        CHECK (l.text.find ("{0}") != std::string::npos);
}

TEST (formatsci190yh_dawproject_keeps_the_level_of_an_insert_routed_off_the_master)
{
    using namespace lynx;
    Song s;
    s.channels.clear();
    s.patterns.clear();
    s.playlist.clear();
    s.playlistTracks.clear();
    s.mixer = Song::defaultMixer (0);
    s.mode = PlayMode::song;
    const auto insert = [&s] (const char* name) {
        MixerTrack m;
        m.name = name;
        s.mixer.push_back (m);
        return (int) s.mixer.size() - 1;
    };
    const auto src = insert ("Source"), half = insert ("Half"), full = insert ("Full");
    // FL: an insert off the Master, into one bus at 50 % and another at 100 %
    s.mixer[(std::size_t) src].toMaster = false;
    s.mixer[(std::size_t) src].sends = { MixerSend { half, 0.5f }, MixerSend { full, 1.0f } };
    // a channel that plays into it (DAWproject writes the inserts something plays into)
    ChannelDef lead;
    lead.name = "Lead";
    lead.instrument = InstrumentKind::synth;
    lead.mixerTrack = src;
    s.channels.push_back (lead);
    Pattern p;
    p.name = "Pattern 1";
    Note n;
    n.channel = 0;
    n.length = 96;
    p.notes.push_back (n);
    s.patterns.push_back (p);
    Clip c;
    c.kind = ClipKind::pattern;
    c.track = 0;
    c.start = 0;
    c.length = 3840;
    c.pattern = 0;
    c.channel = -1;
    s.playlist.push_back (c);
    const auto out = exportDawProject (s);
    CHECK (! out.bytes.empty());
    std::string err;
    const auto back = importDawProject (out.bytes, {}, &err);
    CHECK (back.has_value());
    if (! back)
        return;
    const auto named = [&back] (const char* name) {
        for (std::size_t i = 0; i < back->mixer.size(); ++i)
            if (back->mixer[i].name == name)
                return (int) i;
        return -1;
    };
    // (the insert one channel plays into is written as that channel's track: it comes back under the track's name)
    auto a = -1;
    for (std::size_t i = 1; i < back->mixer.size() && a < 0; ++i)
        if (! back->mixer[i].toMaster && back->mixer[i].sends.size() == 2)
            a = (int) i;
    const auto h = named ("Half"), f = named ("Full");
    CHECK (a > 0 && h > 0 && f > 0);
    if (a <= 0 || h <= 0 || f <= 0)
        return;
    const auto& m = back->mixer[(std::size_t) a];
    CHECK (! m.toMaster && m.sends.size() == 2);
    float toHalf = -1.0f, toFull = -1.0f;
    for (const auto& send : m.sends)
        (send.target == h ? toHalf : send.target == f ? toFull : toHalf) = send.level;
    // before: the first send became the Channel's destination and came back at 100 %
    CHECK (std::abs (toHalf - 0.5f) < 1.0e-4f);
    CHECK (std::abs (toFull - 1.0f) < 1.0e-4f);
    // a route level the format cannot hold is listed, not dropped silently
    s.mixer[(std::size_t) src].sends[1].level = 0.8f;
    auto listed = false;
    for (const auto& n : exportDawProject (s).notes)
        listed = listed || n.find ("Insert output route levels") != std::string::npos;
    CHECK (listed);
}

TEST (formatsci190yh_flm_pitch_bend_automation_goes_back_to_the_rack_lane)
{
    using namespace lynx;
    auto song = flm190og::lynxSong();
    int saw = -1;
    for (int i = 0; i < (int) song.channels.size(); ++i)
        if (song.channels[(std::size_t) i].name == "Saw")
            saw = i;
    CHECK (saw >= 0);
    if (saw < 0)
        return;
    // FLM's rack Pitch Bend lane comes in as the channel's pitch-bend automation (FlmImport addBendLane); it went out
    // as "a target FL Studio Mobile can't automate" (Elvira: 114 of 123 lost clips)
    Automation bend;
    bend.target = { AutomationTargetKind::channelParam, saw, 0, midictl::pitchBendBase };
    bend.points = { { 0, 0.5f }, { 2 * ppq, 0.75f } };
    song.automations.push_back (bend);
    Clip c;
    c.kind = ClipKind::automation;
    c.automation = (int) song.automations.size() - 1;
    c.track = 3;
    c.start = 6 * ppq;
    c.length = 2 * ppq;
    song.playlist.push_back (c);
    FlmExportOptions o;
    o.sampleSeconds = [] (const std::string&) { return 4.0; };
    const auto out = exportFlm (song, o);
    CHECK (out.ok);
    for (const auto& l : out.lost)
        CHECK (l.text.find ("can't automate") == std::string::npos);
    const auto p = flm::parse (out.bytes);
    CHECK (p.has_value());
    if (! p)
        return;
    int lanes = 0;
    for (const auto& ch : p->channels)
        for (const auto& lane : ch.lanes)
            if (lane.targetModule == 0 && lane.targetParam == flm::rackparam::pitchBend)
            {
                ++lanes;
                CHECK (lane.clips.size() == 1);
                if (lane.clips.size() == 1 && ! lane.clips[0].events.empty())
                {
                    CHECK (std::abs (lane.clips[0].events.front().value / 65535.0f - 0.5f) < 1.0e-3f);
                    CHECK (std::abs (lane.clips[0].events.back().value / 65535.0f - 0.75f) < 1.0e-3f);
                }
            }
    CHECK (lanes == 1);
}

TEST (formatsci190yh_mp3_id3_keeps_a_title_and_artist_that_are_not_plain_ascii)
{
    // before: a title or artist with an accent (or CJK, an emoji) was left out of the tag; now UTF-16 TIT2 / TPE1 frames
    lynx::Mp3Encoder enc;
    std::string error;
    const std::string title = "Canção do Mar 海", artist = "Zoë \xF0\x9F\x8E\xB5"; // (an emoji: a surrogate pair)
    CHECK (enc.open (44100, 44100, 2, 192, error, title, artist));
    std::vector<float> l (44100, 0.1f), r (44100, -0.1f);
    std::vector<std::uint8_t> bytes;
    for (std::size_t done = 0; done < l.size(); done += 4096)
        CHECK (enc.encode (l.data() + done, r.data() + done, (int) std::min<std::size_t> (4096, l.size() - done), bytes));
    CHECK (enc.finish (bytes));
    CHECK (bytes.size() > 10 && bytes[0] == 'I' && bytes[1] == 'D' && bytes[2] == '3');
    const std::string all (bytes.begin(), bytes.begin() + (std::ptrdiff_t) std::min<std::size_t> (bytes.size(), 600));
    const auto frame = [&all] (const char* id) { return all.find (id) != std::string::npos; };
    CHECK (frame ("TIT2") && frame ("TPE1"));
    // "ç" (U+00E7) and "海" (U+6D77) as UTF-16 code units in either byte order after a BOM
    const auto unit = [&all] (unsigned v) {
        const char le[2] = { (char) (v & 0xff), (char) (v >> 8) }, be[2] = { (char) (v >> 8), (char) (v & 0xff) };
        return all.find (std::string (le, 2)) != std::string::npos || all.find (std::string (be, 2)) != std::string::npos;
    };
    CHECK (unit (0x00E7) && unit (0x6D77) && unit (0xD83C) && unit (0xDFB5));
    // a plain ASCII title is written as before
    lynx::Mp3Encoder plain;
    CHECK (plain.open (44100, 44100, 2, 192, error, "Night Drive", "LYNX"));
    std::vector<std::uint8_t> b2;
    CHECK (plain.encode (l.data(), r.data(), 4096, b2) && plain.finish (b2));
    CHECK (std::string (b2.begin(), b2.begin() + (std::ptrdiff_t) std::min<std::size_t> (b2.size(), 400)).find ("Night Drive") != std::string::npos);
}
