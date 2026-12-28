// Round 192f (issue #545): the Cakewalk Next project import (core/CnpFormat.h, core/CnpImport.h). Every project here is
// written by the small writer below, in the block layout of the Next 1.1 projects the format was worked out from (no
// Next file is in the repo: the testers' projects are private). The app-level check is tests/round/cnpopen192f.sh.

#include "core/CnpFormat.h"
#include "core/CnpImport.h"

namespace cnp192f
{
using namespace lynx;
using Bytes = std::vector<std::uint8_t>;

inline void put (Bytes& b, std::uint64_t v, int n)
{
    for (int i = 0; i < n; ++i)
        b.push_back ((std::uint8_t) (v >> (8 * i)));
}
inline void putF64 (Bytes& b, double v)
{
    std::uint64_t bits;
    std::memcpy (&bits, &v, sizeof bits);
    put (b, bits, 8);
}
inline void putText (Bytes& b, const std::string& s)
{
    if (s.empty())
    {
        put (b, 0, 4);
        return;
    }
    put (b, s.size() + 1, 4);
    b.insert (b.end(), s.begin(), s.end());
    b.push_back (0);
}
inline void append (Bytes& b, const Bytes& more) { b.insert (b.end(), more.begin(), more.end()); }
// a block: u64 length (counting itself), the four letters backwards, u16 version, the content
inline Bytes block (const char* tag, int version, const Bytes& content)
{
    Bytes b;
    put (b, 14 + content.size(), 8);
    for (int i = 3; i >= 0; --i)
        b.push_back ((std::uint8_t) tag[i]);
    put (b, (std::uint64_t) version, 2);
    append (b, content);
    return b;
}
inline Bytes ticks (double t)
{
    Bytes c { 3 };
    put (c, (std::uint64_t) (std::int64_t) std::llround (t * 1.0e6), 8);
    return block ("time", 0, c);
}
inline Bytes seconds (double s)
{
    Bytes c { 2 };
    putF64 (c, s);
    return block ("time", 0, c);
}
inline std::string id (int n)
{
    char text[40];
    std::snprintf (text, sizeof text, "%032x", n);
    return text;
}
inline const std::string zeros (32, '0');

inline Bytes trck (const std::string& trackId, const std::string& parent, const std::string& colour, const std::string& name)
{
    Bytes own;
    putText (own, trackId);
    putText (own, parent);
    putText (own, colour);
    putText (own, name);
    put (own, 0, 12);
    Bytes height;
    putF64 (height, 1.0);
    Bytes c = block ("trck", 0, own);
    append (c, block ("trck", 1, height));
    return block ("trck", 1, c);
}

// the output strip: fader, pan, mute (and three more parameters), routed to `target`; `bus`: a second route (a send)
inline Bytes strip (double volume, double pan, bool mute, const std::string& bus = {})
{
    Bytes pin;
    put (pin, 3, 4);
    {
        Bytes routes;
        Bytes first;
        put (first, 0, 4);
        putText (first, id (9000));
        append (routes, block ("rout", 0, first));
        if (! bus.empty())
        {
            Bytes second;
            put (second, 0, 4);
            putText (second, bus);
            append (routes, block ("rout", 0, second));
        }
        Bytes none;
        putText (none, zeros);
        append (routes, block ("rout", 1, none));
        append (pin, block ("rout", 1, routes));
    }
    for (const double v : { volume, pan, mute ? 1.0 : 0.0, 1.0, 0.0, 0.0 })
    {
        Bytes p;
        putF64 (p, v);
        put (p, 1, 4);
        append (pin, block ("prmb", 0, p));
    }
    Bytes proc;
    putText (proc, id (7000));
    putText (proc, "Track: strip");
    append (proc, block ("opin", 0, block ("ppin", 0, pin)));
    return block ("atrs", 0, block ("mixs", 0, block ("proc", 0, proc)));
}

inline Bytes regn (const Bytes& src, const Bytes& len, double start, double end, const Bytes& fadeIn, const Bytes& fadeOut)
{
    Bytes g;
    append (g, src);
    append (g, len);
    append (g, ticks (start));
    append (g, ticks (end));
    g.push_back (0);
    append (g, fadeIn);
    g.push_back (0);
    append (g, fadeOut);
    append (g, ticks (start));
    return block ("regn", 0, g);
}

inline Bytes clipBase (const std::string& clipId, const std::string& file, const std::string& name, const Bytes& region, bool followsTempo)
{
    Bytes own;
    putText (own, clipId);
    put (own, 0, 4);
    putText (own, file);
    putText (own, name);
    append (own, ticks (15.0));
    append (own, ticks (15.0));
    put (own, 0, 6);
    append (own, region);
    Bytes c = block ("clip", 0, own);
    append (c, block ("clip", 1, Bytes { (std::uint8_t) (followsTempo ? 1 : 0) }));
    return block ("clip", 1, c);
}

// an audio clip: seconds [src, src + len) of `file` at ticks [start, end)
inline Bytes audioClip (const std::string& file, double src, double len, double start, double end, double fadeIn = 0.0, double fadeOut = 0.0,
                        double tempo = 120.0, bool followsTempo = false)
{
    Bytes c = clipBase (id (5000 + (int) start), file, file, regn (seconds (src), seconds (len), start, end, seconds (fadeIn), seconds (fadeOut)), followsTempo);
    putF64 (c, tempo);
    return block ("aclp", 0, c);
}

struct Ev
{
    double tick;
    int status, key, velocity;
};

// a MIDI clip: its notes (on / off pairs) in its own ticks, ticks [src, src + len) of them shown at [start, end)
inline Bytes midiClip (const std::vector<std::pair<Ev, Ev>>& notes, double src, double len, double start, double end)
{
    Bytes c = clipBase (id (6000 + (int) start), "", "Keys clip", regn (ticks (src), ticks (len), start, end, seconds (0.0), seconds (0.0)), false);
    Bytes events;
    put (events, notes.size(), 4);
    for (const auto& [on, off] : notes)
    {
        put (events, 2, 4);
        for (const auto& e : { on, off })
        {
            put (events, 3, 4);
            putF64 (events, e.tick * 1.0e6);
            events.push_back ((std::uint8_t) e.status);
            events.push_back ((std::uint8_t) e.key);
            events.push_back ((std::uint8_t) e.velocity);
        }
    }
    append (c, block ("mdcl", 0, events));
    return block ("mclp", 0, c);
}

inline Bytes clips (const std::vector<Bytes>& list)
{
    Bytes v;
    put (v, list.size(), 4);
    for (const auto& c : list)
        append (v, c);
    return block ("vclp", 0, v);
}

inline Bytes audioTrack (int n, const std::string& name, const std::string& colour, const std::vector<Bytes>& list, double volume = 0.79587,
                         double pan = 0.5, bool mute = false, const std::string& parent = zeros, const std::string& bus = {})
{
    Bytes t = trck (id (n), parent, colour, name);
    append (t, clips (list));
    append (t, strip (volume, pan, mute, bus));
    return block ("autk", 0, t);
}

inline Bytes busTrack (int n, const std::string& name, double volume = 0.79587, double pan = 0.5)
{
    Bytes t = trck (id (n), zeros, "ffc8c8c8", name);
    append (t, strip (volume, pan, false));
    return block ("tkbs", 0, t);
}

inline Bytes folderTrack (int n, const std::string& name, double volume = 0.79587)
{
    Bytes t = trck (id (n), zeros, "ff00c6d1", name);
    append (t, strip (volume, 0.5, false));
    return block ("tkgp", 0, t);
}

inline Bytes midiTrack (int n, const std::string& name, const std::vector<Bytes>& list)
{
    Bytes t = trck (id (n), zeros, "ffc98b40", name);
    append (t, clips (list));
    append (t, strip (0.79587, 0.5, false));
    Bytes outer = block ("mdtk", 0, t);
    Bytes tail;
    put (tail, 0xffffffffu, 4);
    append (outer, block ("mdtk", 1, tail));
    return block ("mdtk", 1, outer);
}

// the project: song name, tempo, meter, rate, tracks
inline Bytes project (const std::string& name, double bpm, int num, int den, int rate, const std::vector<Bytes>& tracks)
{
    Bytes own;
    for (int i = 0; i < 5; ++i)
        putText (own, i == 4 ? zeros : id (100 + i));
    put (own, 1, 4);
    put (own, 1, 4);
    put (own, 0, 4);
    putText (own, name);
    putText (own, "C:\\Projects\\" + name + "\\" + name + ".cnp");
    put (own, 0, 4);
    putText (own, "");
    put (own, 0, 12);
    putText (own, "Artist");
    putText (own, "Genre");
    put (own, 0, 24);
    putText (own, "Bus 1 (Bus 1)");
    putText (own, "Speakers (Audio)");
    put (own, 0, 4 + 16 + 8);
    putF64 (own, 106.7);
    putF64 (own, bpm);
    put (own, (std::uint64_t) num, 4);
    put (own, (std::uint64_t) den, 4);
    put (own, 0, 17);
    append (own, block ("past", 0, Bytes (4, 0)));
    Bytes pratContent = block ("prat", 0, own);
    Bytes r;
    put (r, (std::uint64_t) rate, 4);
    append (pratContent, block ("prat", 1, r));
    Bytes base = block ("prat", 1, pratContent);
    for (const auto& t : tracks)
        append (base, t);
    Bytes proj = block ("proj", 0, base);
    append (proj, block ("proj", 1, Bytes { 0 }));
    append (proj, block ("proj", 2, Bytes {}));
    Bytes doccInner;
    put (doccInner, 0, 4);
    putText (doccInner, "Next");
    putText (doccInner, "1.1.0.235");
    Bytes doc = block ("docc", 1, block ("docc", 0, doccInner));
    append (doc, block ("proj", 2, proj));
    return block ("docu", 1, doc);
}

// the song of these tests: 90 BPM in 3/4 at 44.1 kHz
inline Bytes song()
{
    // a note played on all 16 MIDI channels at 9.32 beats (as Next writes them), one on channel 16 only
    std::vector<std::pair<Ev, Ev>> notes;
    for (int ch = 0; ch < 16; ++ch)
        notes.push_back ({ { 8947.2, 0x90 | ch, 60, 45 }, { 11980.8, 0x80 | ch, 60, 45 } });
    notes.push_back ({ { 9000.0, 0x9f, 8, 44 }, { 9500.0, 0x8f, 8, 0 } });
    for (int ch = 0; ch < 16; ++ch)
        notes.push_back ({ { 13000.0, 0x90 | ch, 64, 100 }, { 14000.0, 0x80 | ch, 64, 0 } });
    return project ("Ballad", 90.0, 3, 4, 44100,
                    { busTrack (1, "Master"),
                      audioTrack (2, "Beat", "ff6bb569", { audioClip ("beat.wav", 21.0, 30.42, 0.0, 43811.0, 0.004, 3.295, 90.0) }),
                      audioTrack (3, "Vocals (+6db)", "ff806fe2", { audioClip ("vox.wav", 0.0, 2.0, 1920.0, 1920.0 + 2880.0) }, 1.0, 0.0),
                      // (and a clip stretched to the song's tempo: its own tempo 180, the song's 90)
                      audioTrack (4, "Muted", "ff787878", { audioClip ("vox.wav", 2.0, 1.0, 5760.0, 5760.0 + 1440.0),
                                                            audioClip ("vox.wav", 0.0, 1.0, 7200.0, 7920.0, 0.0, 0.0, 180.0, true) }, 0.60387, 1.0, true),
                      audioTrack (5, "Missing", "ff68b9de", { audioClip ("gone.wav", 0.0, 1.0, 0.0, 1440.0) }, 0.24272),
                      busTrack (6, "Bus"),
                      folderTrack (7, "Adlibs", 0.60387),
                      // a clip twice as long as its part of the file (0.5 s = 720 ticks): it loops it, with a fade-in and a fade-out
                      audioTrack (8, "Adlib", "ffc5c349", { audioClip ("vox.wav", 0.0, 0.5, 960.0, 2400.0, 0.1, 0.2, 90.0) }, 0.79587, 0.5, false,
                                  id (7), id (6)),
                      midiTrack (9, "Airy Keys", { midiClip (notes, 5778.68, 33331.72, 120361.47, 153693.19) }) });
}

inline CnpImportOptions options (FlpImportReport* report)
{
    CnpImportOptions o;
    o.projectFolder = "/songs/Ballad";
    o.common.report = report;
    o.common.fileExists = [] (const std::string& p) { return p == "/songs/Ballad/Audio/beat.wav" || p == "/songs/Ballad/Audio/vox.wav"; };
    return o;
}
} // namespace cnp192f

TEST (cnp192f_reads_a_next_project)
{
    using namespace cnp192f;
    const auto bytes = song();
    CHECK (cnp::looksLikeCnp (bytes.data(), bytes.size()));
    std::string error;
    const auto p = cnp::read (bytes.data(), bytes.size(), &error);
    CHECK (p.has_value());
    if (! p)
    {
        std::printf ("  not read: %s\n", error.c_str());
        return;
    }
    CHECK (p->program == "Next" && p->version == "1.1.0.235");
    CHECK (p->name == "Ballad");
    CHECK (p->tempoRead && p->bpm == 90.0 && p->numerator == 3 && p->denominator == 4);
    CHECK (p->sampleRate == 44100.0);
    CHECK (p->tracks.size() == 9);
    if (p->tracks.size() != 9)
        return;
    CHECK (p->tracks[0].kind == cnp::TrackKind::bus && p->tracks[0].name == "Master");
    CHECK (p->tracks[1].kind == cnp::TrackKind::audio && p->tracks[1].name == "Beat" && p->tracks[1].colour == 0xff6bb569u);
    CHECK (p->tracks[6].kind == cnp::TrackKind::folder);
    CHECK (p->tracks[7].parent == id (7) && p->tracks[7].sends == 1);
    CHECK (p->tracks[8].kind == cnp::TrackKind::midi);
    const auto& beat = p->tracks[1];
    CHECK (beat.mixerRead && std::abs (beat.volume - 0.79587) < 1e-9 && beat.pan == 0.5 && ! beat.muted);
    CHECK (beat.clips.size() == 1);
    if (beat.clips.size() == 1)
    {
        const auto& c = beat.clips[0];
        CHECK (c.file == "beat.wav" && ! c.midi && ! c.followsTempo && c.tempo == 90.0);
        CHECK (std::abs (c.sourceStart - 21.0) < 1e-9 && std::abs (c.sourceLength - 30.42) < 1e-9);
        CHECK (c.start == 0.0 && std::abs (c.end - 43811.0) < 1e-6);
        CHECK (std::abs (c.fadeIn - 0.004) < 1e-12 && std::abs (c.fadeOut - 3.295) < 1e-12);
    }
    CHECK (p->tracks[3].muted && p->tracks[3].pan == 1.0);
    CHECK (p->tracks[7].clips.size() == 1 && ! p->tracks[7].clips[0].followsTempo);
    CHECK (p->tracks[3].clips.size() == 2 && p->tracks[3].clips[1].followsTempo && p->tracks[3].clips[1].tempo == 180.0);
    const auto& keys = p->tracks[8];
    CHECK (keys.clips.size() == 1 && keys.clips[0].midi && keys.clips[0].notes.size() == 33);
    if (! keys.clips.empty() && ! keys.clips[0].notes.empty())
    {
        const auto& n = keys.clips[0].notes[0];
        CHECK (std::abs (n.tick - 8947.2) < 1e-6 && std::abs (n.length - 3033.6) < 1e-6 && n.key == 60 && n.velocity == 45);
        CHECK (std::abs (keys.clips[0].sourceStart - 5778.68) < 1e-6 && std::abs (keys.clips[0].start - 120361.47) < 1e-6);
    }
}

TEST (cnp192f_imports_tracks_clips_and_mixer)
{
    using namespace cnp192f;
    FlpImportReport report;
    std::string error;
    const auto song = importCnpBytes (cnp192f::song(), options (&report), &error);
    CHECK (song.has_value());
    if (! song)
    {
        std::printf ("  not imported: %s\n", error.c_str());
        return;
    }
    CHECK (song->bpm == 90.0 && song->beatsPerBar == 3 && song->beatUnit == 4 && song->info.title == "Ballad");
    CHECK (song->mode == PlayMode::song);
    // tracks: Beat, Vocals, Muted, Missing, Adlib (audio) and Airy Keys (instrument); the buses and the folder are not tracks
    int named = 0;
    for (const auto& t : song->playlistTracks)
        named += t.name == "Beat" || t.name == "Vocals (+6db)" || t.name == "Muted" || t.name == "Missing" || t.name == "Adlib" || t.name == "Airy Keys";
    CHECK (named == 6);
    const auto trackOf = [&] (const std::string& name) {
        for (int i = 0; i < (int) song->playlistTracks.size(); ++i)
            if (song->playlistTracks[(std::size_t) i].name == name)
                return i;
        return -1;
    };
    const auto clipOn = [&] (int track) -> const Clip* {
        for (const auto& c : song->playlist)
            if (c.track == track)
                return &c;
        return nullptr;
    };
    // the beat: 21 s into beat.wav at 90 BPM = 30240 ticks in, 43811 ticks long, its fades in ticks
    if (const auto* c = clipOn (trackOf ("Beat")); c != nullptr)
    {
        CHECK (c->kind == ClipKind::audio && c->start == 0 && c->length == 43811);
        CHECK (c->offset == 30240 && std::abs (c->offsetFraction) < 1e-3f);
        CHECK (c->fadeIn == 6 && c->fadeOut == 4745);
        CHECK (c->channel >= 0 && c->channel < (int) song->channels.size()
               && song->channels[(std::size_t) c->channel].samplePath == "/songs/Ballad/Audio/beat.wav"
               && song->channels[(std::size_t) c->channel].instrument == InstrumentKind::audioClip);
    }
    else
        CHECK (false);
    // the two clips of vox.wav share one channel
    const auto* vocals = clipOn (trackOf ("Vocals (+6db)"));
    const auto* muted = clipOn (trackOf ("Muted"));
    CHECK (vocals != nullptr && muted != nullptr && vocals->start == 1920 && vocals->length == 2880 && muted->offset == 2880);
    // the missing file: in the report, no clip
    CHECK (clipOn (trackOf ("Missing")) == nullptr && report.missingSamples == 1 && report.missingFiles.size() == 1);
    // the mute, pan and faders: 0 dB, +6 dB capped at LYNX's +5.6 dB, -6 dB
    CHECK (song->playlistTracks[(std::size_t) trackOf ("Muted")].muted && ! song->playlistTracks[(std::size_t) trackOf ("Beat")].muted);
    const auto insertOf = [&] (const std::string& name) {
        const auto* c = clipOn (trackOf (name));
        return c != nullptr && c->kind == ClipKind::audio ? song->channels[(std::size_t) c->channel].mixerTrack : -1;
    };
    const auto mixer = [&] (const std::string& name) -> const auto& { return song->mixer[(std::size_t) std::max (0, insertOf (name))]; };
    CHECK (insertOf ("Beat") > 0 && std::abs (mixer ("Beat").volume - faderPosition (1.0f)) < 1e-4f && mixer ("Beat").pan == 0.0f);
    CHECK (std::abs (mixer ("Vocals (+6db)").volume - faderPosition (maxFaderGain)) < 1e-4f && mixer ("Vocals (+6db)").pan == -1.0f);
    CHECK (std::abs (mixer ("Muted").volume - faderPosition (0.5012f)) < 1e-3f && mixer ("Muted").pan == 1.0f);
    CHECK (report.partialEffects.count ("Cakewalk Next: track level above +5.6 dB (capped)") == 1);
    // the MIDI clip: one note of the 16 copies, the channel-16-only note left out, at the clip's place
    const auto keys = trackOf ("Airy Keys");
    const auto* keyClip = clipOn (keys);
    CHECK (keyClip != nullptr && keyClip->kind == ClipKind::pattern && keyClip->start == 120361 && keyClip->length == 33332);
    if (keyClip != nullptr && keyClip->pattern >= 0 && keyClip->pattern < (int) song->patterns.size())
    {
        const auto& p = song->patterns[(std::size_t) keyClip->pattern];
        CHECK (p.notes.size() == 2);
        if (p.notes.size() == 2)
        {
            CHECK (p.notes[0].start == std::llround (8947.2 - 5778.68) && p.notes[0].length == std::llround (3033.6) && p.notes[0].key == 60);
            CHECK (std::abs (p.notes[0].velocity - 45.0f / 127.0f) < 1e-6f && p.notes[1].key == 64);
        }
    }
    CHECK (report.notReproduced.count ("Cakewalk Next: notes only on MIDI channel 16 (left out)") == 1);
    // the looped clip: two rounds of 720 ticks, each from the file's start, the fade-in on the first, the fade-out on the last
    std::vector<const Clip*> adlib;
    for (const auto& c : song->playlist)
        if (c.track == trackOf ("Adlib"))
            adlib.push_back (&c);
    CHECK (adlib.size() == 2);
    if (adlib.size() == 2)
    {
        CHECK (adlib[0]->start == 960 && adlib[0]->length == 720 && adlib[1]->start == 1680 && adlib[1]->length == 720);
        CHECK (adlib[0]->offset == 0 && adlib[1]->offset == 0 && adlib[0]->fadeIn == 144 && adlib[0]->fadeOut == 0 && adlib[1]->fadeIn == 0
               && adlib[1]->fadeOut == 288);
    }
    // the folder's -6 dB joins its track's 0 dB
    CHECK (std::abs (mixer ("Adlib").volume - faderPosition (0.5012f)) < 1e-3f);
    // the stretched clip: placed at its length
    int mutedClips = 0;
    for (const auto& c : song->playlist)
        if (c.track == trackOf ("Muted"))
            mutedClips += c.start == 7200 && c.length == 720 ? 10 : 1;
    CHECK (mutedClips == 11);
    // the report: buses, folder, send, looped and stretched clips
    CHECK (report.approximated.count ("Cakewalk Next: folders (their tracks are kept with the folder's fader and mute; the folder and its pan are not)") == 1);
    CHECK (report.converted.count ("Cakewalk Next: looped clips (one clip for each round)") == 1);
    for (const auto* line : { "Cakewalk Next: buses (their tracks play to the Master)", "Cakewalk Next: sends to buses (the tracks play to the Master)",
                              "Cakewalk Next: clips stretched to the song's tempo (placed at their length, not stretched)" })
    {
        CHECK (report.notReproduced.count (line) == 1);
        if (report.notReproduced.count (line) == 0)
            std::printf ("  report lacks \"%s\"\n", line);
    }
}

TEST (cnp192f_fader_scale_meets_its_four_points)
{
    using lynx::cnpFaderGain;
    const auto db = [] (double v) { return 20.0 * std::log10 ((double) cnpFaderGain (v)); };
    CHECK (std::abs (db (0.79587)) < 1e-4 && std::abs (db (1.0) - 6.0) < 1e-4 && std::abs (db (0.60387) + 6.0) < 1e-4 && std::abs (db (0.24272) + 20.0) < 1e-4);
    CHECK (cnpFaderGain (0.0) == 0.0f && cnpFaderGain (-1.0) == 0.0f);
    float last = 0.0f;
    bool rising = true;
    for (int i = 1; i <= 1000; ++i)
    {
        const auto g = cnpFaderGain (i / 1000.0);
        rising = rising && g > last;
        last = g;
    }
    CHECK (rising);
}

TEST (cnp192f_damaged_files_stop_cleanly)
{
    using namespace cnp192f;
    const auto good = song();
    CHECK (! cnp::read (good.data(), 13).has_value());
    const cnp192f::Bytes other { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 0, 0, 0, 0 };
    std::string error;
    CHECK (! cnp::read (other.data(), other.size(), &error).has_value() && error == "not a Cakewalk Next project");
    // every length cut short, and random bytes: read or refused, never outside the file (the sanitizer runs see that)
    int read = 0, refused = 0;
    for (std::size_t n = 0; n < good.size(); n += 7)
    {
        const cnp192f::Bytes cut (good.begin(), good.begin() + (std::ptrdiff_t) n);
        (cnp::read (cut.data(), cut.size()) ? read : refused)++;
    }
    std::uint32_t seed = 545;
    for (int k = 0; k < 300; ++k)
    {
        auto bad = good;
        for (int j = 0; j < 8; ++j)
        {
            seed = seed * 1664525u + 1013904223u;
            bad[16 + seed % (bad.size() - 16)] = (std::uint8_t) (seed >> 24);
        }
        if (auto p = cnp::read (bad.data(), bad.size()))
        {
            FlpImportReport report;
            importCnp (*p, options (&report));
            ++read;
        }
        else
            ++refused;
    }
    CHECK (read + refused == (int) ((good.size() + 6) / 7) + 300);
    std::printf ("  cnp192f damaged: %d read, %d refused\n", read, refused);
}

// (192d's reading) a damaged or odd file: a clip 1e9 ticks long over a part of the file a tick long would be a billion loop
// rounds; it is placed once, at its length, with a report line, and the import ends at once
TEST (cnp192f_a_looped_clip_with_too_many_rounds_is_placed_once)
{
    using namespace cnp192f;
    const auto bytes = project ("Odd", 90.0, 4, 4, 44100, { busTrack (1, "Master"),
                                audioTrack (2, "Long", "ff6bb569", { audioClip ("beat.wav", 0.0, 0.0007, 0.0, 1.0e9) }) });
    FlpImportReport report;
    const auto began = std::chrono::steady_clock::now();
    const auto song = importCnpBytes (bytes, options (&report));
    const auto ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - began).count();
    CHECK (song.has_value());
    if (! song)
        return;
    std::printf ("  cnp192f long loop: %zu clips in %.1f ms\n", song->playlist.size(), ms);
    CHECK (song->playlist.size() == 1 && ms < 2000.0);
    CHECK (report.notReproduced.count ("Cakewalk Next: a looped clip with too many rounds (placed once, at its length)") == 1);
}
