#include "engine/MidiFileIo.h"
#include "engine/SafeText.h"
#include "core/SafeLimits.h"
#include "ui/I18n.h"
#include "engine/SafeWrite.h"

#include "core/NoteChance.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <set>

#include "core/ChannelLoops.h" // round 190y9
#include "core/ExportOptions.h"
#include "core/KeyRegions.h"
#include "core/TempoMap.h"
#include "core/MidiControls.h"
#include "engine/Text.h"

namespace lynx::MidiFileIo
{
namespace
{
struct Controller // round 190wx: a controller (0…127), the pitch bend (−1) or a program change (−2) of a track
{
    std::int64_t tick = 0;
    int midiChannel = 0, number = 0, value = 0;
};

struct Parsed
{
    std::vector<std::vector<Note>> tracks; // notes per track (channel = track index)
    std::vector<std::string> names;
    std::vector<std::vector<int>> midiChannels; // per track, per note: its MIDI channel 0..15
    double bpm = 120.0;
    int numerator = 0, denominator = 4; // the first time signature (0 = none)
    // round 190wx: the later time signatures, and the controllers per track (number 0…127; −1 pitch bend, −2 program)
    struct Signature
    {
        std::int64_t tick = 0;
        int numerator = 4, denominator = 4;
    };
    std::vector<Signature> signatures;
    std::vector<std::vector<Controller>> controllers; // (per entry of `tracks`)
    std::size_t unplacedControllers = 0;              // (in tracks without notes: no channel to put them on)
    std::vector<PatternEvent> tempos; // every Set Tempo (issue #86)
    std::vector<midiimport::ParsedMidi::KeyChange> keys; // round 190nu
};

// Round 190nu (core/KeyRegions.h): the file's key signatures in time order; LYNX's "Key: <name>" marker meta event at the
// same tick gives the exact scale (a signature holds only major / minor and the accidentals)
template <typename Out>
void collectKeys (const juce::MidiFile& midi, Out& out, const std::function<std::int64_t (double)>& toTicks)
{
    std::vector<std::pair<std::int64_t, projectkey::Key>> signatures, texts;
    for (int t = 0; t < midi.getNumTracks(); ++t)
    {
        const auto& track = *midi.getTrack (t);
        for (int i = 0; i < track.getNumEvents(); ++i)
        {
            const auto& m = track.getEventPointer (i)->message;
            if (m.isKeySignatureMetaEvent())
                signatures.emplace_back (toTicks (m.getTimeStamp()),
                                         keyregions::keyFromMidiSignature (m.getKeySignatureNumberOfSharpsOrFlats(), m.isKeySignatureMajorKey() ? 0 : 1));
            else if (m.isMetaEvent() && m.getMetaEventType() == 6)
                if (const auto key = keyregions::keyFromMidiText (m.getTextFromTextMetaEvent().toStdString()))
                    texts.emplace_back (toTicks (m.getTimeStamp()), *key);
        }
    }
    for (const auto& [tick, key] : texts) // (the exact scale wins over the signature at its tick)
    {
        signatures.erase (std::remove_if (signatures.begin(), signatures.end(), [tick] (const auto& s) { return s.first == tick; }), signatures.end());
        signatures.emplace_back (tick, key);
    }
    std::stable_sort (signatures.begin(), signatures.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [tick, key] : signatures)
        out.keys.push_back ({ tick, key.root, key.flScale });
}

// The key signatures (and LYNX's exact-scale markers) of `pattern`'s key regions on the tempo track; `base` = the project
// key (what applies before the first key marker)
void addKeySignatures (juce::MidiMessageSequence& tempo, const Pattern& pattern, std::optional<projectkey::Key> base, std::int64_t end)
{
    for (const auto& [tick, key] : keyregions::keyChanges (pattern, base, end))
    {
        const auto [sharps, minor] = keyregions::midiSignature (key);
        tempo.addEvent (juce::MidiMessage::keySignatureMetaEvent (sharps, minor != 0), (double) tick);
        tempo.addEvent (juce::MidiMessage::textMetaEvent (6, lynx::utf8text::toJuce (keyregions::midiKeyText (key))), (double) tick);
    }
}

// The file's Set Tempo events in time order (FL's whole BPM) and the first one as the song's tempo (issue #86: it was
// the first one found while the tempo was still 120, so a file starting at exactly 120 took its second tempo)
template <typename Out>
void collectTempos (const juce::MidiFile& midi, Out& out, const std::function<std::int64_t (double)>& toTicks)
{
    for (int t = 0; t < midi.getNumTracks(); ++t)
    {
        const auto& track = *midi.getTrack (t);
        for (int i = 0; i < track.getNumEvents(); ++i)
            if (const auto& m = track.getEventPointer (i)->message; m.isTempoMetaEvent() && m.getTempoSecondsPerQuarterNote() > 0.0)
                out.tempos.push_back ({ toTicks (m.getTimeStamp()), valueFromTempo (midiimport::midiTempoBpm (m.getTempoSecondsPerQuarterNote())) });
    }
    std::stable_sort (out.tempos.begin(), out.tempos.end(), [] (const PatternEvent& a, const PatternEvent& b) { return a.tick < b.tick; });
}

// (round 190rm, sweep 190rj BUGS 9) a Standard MIDI File with only its header and track chunks: the SMF spec has readers
// skip chunk types they don't know, but JUCE's reader counts every chunk against the header's track count, so an
// unknown chunk (e.g. an "XFIH" info chunk before the tracks) made it miss the last track or refuse the file. The data
// is returned as it is when it holds no such chunk (or is no SMF: JUCE then says so as before).
juce::MemoryBlock smfTrackChunksOnly (juce::MemoryBlock data)
{
    const auto* d = static_cast<const std::uint8_t*> (data.getData());
    const auto size = data.getSize();
    const auto be32 = [d] (std::size_t at) { return ((std::uint32_t) d[at] << 24) | ((std::uint32_t) d[at + 1] << 16) | ((std::uint32_t) d[at + 2] << 8) | d[at + 3]; };
    const auto is = [d, size] (std::size_t at, const char* tag) { return at + 4 <= size && std::memcmp (d + at, tag, 4) == 0; };
    std::size_t head = 0;
    if (is (0, "RIFF")) // (RMID: JUCE looks for MThd within the first words)
        for (std::size_t at = 4; at + 4 <= size && at <= 36; at += 4)
            if (is (at, "MThd"))
            {
                head = at;
                break;
            }
    if (! is (head, "MThd") || head + 8 > size)
        return data;
    const auto headerEnd = head + 8 + (std::size_t) be32 (head + 4);
    if (headerEnd > size)
        return data;
    juce::MemoryBlock out (d + head, headerEnd - head);
    auto skipped = false;
    for (auto at = headerEnd; at + 8 <= size;)
    {
        const auto end = std::min (size, at + 8 + (std::size_t) be32 (at + 4));
        if (is (at, "MTrk"))
            out.append (d + at, end - at);
        else
            skipped = true;
        at = end;
    }
    return skipped ? out : data;
}

// Round 190wx (G-7): what a MIDI file may ask of the reader. JUCE pairs note-ons with their offs by inserting into an
// array (O(n²) for notes without offs: 2,000,000 note-ons were minutes) and reorders each run of events at one time
// stamp in O(k²); and each event costs JUCE about 100 bytes. LYNX pairs notes itself (O(n), below) and refuses, before
// JUCE reads anything, a file of more than 4,000,000 events or more than 65,536 events at one moment of one track.
// A time-signature meta event's numerator and denominator (0, 0 when its data is short or the denominator's power is
// beyond 2^6). Round 190yb: JUCE's getTimeSignatureInfo shifts 1 by the file's byte (undefined past 31) and reads two
// bytes whatever the event's length.
void timeSignatureOf (const juce::MidiMessage& m, int& num, int& den)
{
    num = den = 0;
    if (! m.isTimeSignatureMetaEvent() || m.getMetaEventLength() < 2)
        return;
    const auto* d = m.getMetaEventData();
    if (d[1] > 6)
        return;
    num = d[0];
    den = 1 << d[1];
}

// The SMF event walk: a variable-length delta, a status (running status allowed), its data (sysex / meta: a length).
juce::String midiTooHeavy (const juce::MemoryBlock& data)
{
    const auto* d = static_cast<const std::uint8_t*> (data.getData());
    const auto size = data.getSize();
    constexpr std::size_t maxEvents = 4000000, maxRun = 65536;
    std::size_t events = 0;
    const auto vlq = [d] (std::size_t& at, std::size_t end) -> std::uint32_t {
        std::uint32_t v = 0;
        for (int k = 0; k < 4 && at < end; ++k)
        {
            const auto b = d[at++];
            v = (v << 7) | (b & 0x7F);
            if ((b & 0x80) == 0)
                break;
        }
        return v;
    };
    std::size_t at = 0;
    while (at + 8 <= size && std::memcmp (d + at, "MTrk", 4) != 0) // (to the first track chunk)
        ++at;
    while (at + 8 <= size)
    {
        const auto length = ((std::size_t) d[at + 4] << 24) | ((std::size_t) d[at + 5] << 16) | ((std::size_t) d[at + 6] << 8) | d[at + 7];
        const auto end = std::min (size, at + 8 + length);
        if (std::memcmp (d + at, "MTrk", 4) == 0)
        {
            std::uint8_t status = 0;
            std::size_t run = 0;
            for (auto p = at + 8; p < end;)
            {
                const auto delta = vlq (p, end);
                run = delta == 0 ? run + 1 : 1;
                if (++events > maxEvents)
                    return "more than 4,000,000 MIDI events";
                if (run > maxRun)
                    return "more than 65,536 MIDI events at one moment";
                if (p >= end)
                    break;
                // (round 190yb: as JUCE reads it, only a channel message's status runs on; a meta or SysEx status kept
                // here made the count drift from JUCE's, and the caps above stopped applying)
                auto now = status;
                if (d[p] >= 0x80)
                {
                    now = d[p++];
                    if (now < 0xF0)
                        status = now;
                }
                if (now == 0xFF)
                {
                    ++p; // (type)
                    const auto n = vlq (p, end);
                    p += n;
                }
                else if (now == 0xF0 || now == 0xF7)
                {
                    const auto n = vlq (p, end);
                    p += n;
                }
                else if (now >= 0x80)
                    p += (now & 0xF0) == 0xC0 || (now & 0xF0) == 0xD0 ? 1 : 2;
                else
                    break; // (no status yet: JUCE refuses the file)
            }
        }
        at = end;
    }
    return {};
}

std::optional<Parsed> parse (const juce::File& file, juce::String& error)
{
    juce::MemoryBlock bytes;
    const auto read = file.getSize() <= (200 << 20) && file.loadFileAsData (bytes);
    auto tracks = smfTrackChunksOnly (std::move (bytes));
    if (const auto heavy = midiTooHeavy (tracks); heavy.isNotEmpty())
    {
        error = juce::String (saferead::damaged (heavy.toStdString()).c_str());
        return std::nullopt;
    }
    juce::MemoryInputStream in (std::move (tracks), true);
    juce::MidiFile midi;

    // (round 190wx: notes are paired below, not by JUCE's O(n²) updateMatchedPairs)
    if (! read || ! midi.readFrom (in, false))
    {
        error = utf8 ("not a valid MIDI file");
        return std::nullopt;
    }

    const auto format = midi.getTimeFormat();
    // round 190wx (W5): a division of 0 ticks (per beat or per SMPTE frame) divided by zero: every note at INT64_MIN
    if (format == 0 || (format < 0 && (format & 0xff) == 0))
    {
        error = utf8 (saferead::damaged ("its header gives no time division").c_str());
        return std::nullopt;
    }

    if (format <= 0)
    {
        // SMPTE: convert to seconds, then to ticks at the default tempo
        midi.convertTimestampTicksToSeconds();
    }

    Parsed out;
    const auto filePpq = format > 0 ? (double) format : 0.0;
    auto toTicks = [&] (double t) {
        // (round 190wx: within ±1e12 ticks, about 30 years at 120 BPM: a long delta on a 1-tick division stays defined)
        const auto ticks = filePpq > 0.0 ? t * ppq / filePpq : t * out.bpm / 60.0 * ppq;
        return (std::int64_t) std::llround (std::clamp (std::isfinite (ticks) ? ticks : 0.0, -1e12, 1e12));
    };

    for (int t = 0; t < midi.getNumTracks(); ++t)
    {
        const auto& track = *midi.getTrack (t);
        std::vector<Note> notes;
        std::vector<int> channels;
        std::string name;
        // round 190wx (G-7): JUCE's pairing in O(n), with its result: a note ends at the next note off or note on of
        // the same key and MIDI channel (JUCE inserted a note off there), else one step after it starts
        std::vector<std::int32_t> open (16 * 128, -1);
        std::vector<Controller> controllers;
        const auto noteSlot = [] (const juce::MidiMessage& m) { return juce::jlimit (0, 15, m.getChannel() - 1) * 128 + (m.getNoteNumber() & 127); };

        for (int i = 0; i < track.getNumEvents(); ++i)
        {
            const auto* e = track.getEventPointer (i);
            const auto& m = e->message;

            if (m.isTempoMetaEvent())
                continue; // (collectTempos)
            if (m.isTimeSignatureMetaEvent() && out.numerator == 0)
            {
                int num = 0, den = 0;
                timeSignatureOf (m, num, den);
                if (num > 0 && den > 0)
                {
                    out.numerator = num;
                    out.denominator = den;
                }
            }
            else if (m.isTrackNameEvent() && name.empty())
                name = m.getTextFromTextMetaEvent().toStdString();
            else if (m.isNoteOn())
            {
                const auto slot = noteSlot (m);
                if (const auto o = open[(std::size_t) slot]; o >= 0)
                    notes[(std::size_t) o].length = std::max<std::int64_t> (1, toTicks (m.getTimeStamp()) - notes[(std::size_t) o].start);
                open[(std::size_t) slot] = (std::int32_t) notes.size();
                Note n;
                n.start = toTicks (m.getTimeStamp());
                n.length = -1; // (until its end is found)
                n.key = m.getNoteNumber();
                n.velocity = m.getFloatVelocity();
                n.colour = juce::jlimit (0, noteColourCount - 1, m.getChannel() - 1); // FL: MIDI channel = note colour
                notes.push_back (n);
                channels.push_back (juce::jlimit (0, 15, m.getChannel() - 1));
            }
            else if (m.isNoteOff())
            {
                const auto slot = noteSlot (m);
                if (const auto o = open[(std::size_t) slot]; o >= 0)
                    notes[(std::size_t) o].length = std::max<std::int64_t> (1, toTicks (m.getTimeStamp()) - notes[(std::size_t) o].start);
                open[(std::size_t) slot] = -1;
            }
            // round 190wx (P1): controllers, the pitch bend and program changes were dropped. FL turns them into
            // automation of the channel; LYNX keeps them as the pattern's event lanes of the channel (see loadSong)
            else if (m.isController() || m.isPitchWheel() || m.isProgramChange())
                controllers.push_back ({ toTicks (m.getTimeStamp()), juce::jlimit (0, 15, m.getChannel() - 1),
                                         m.isController() ? m.getControllerNumber() : m.isPitchWheel() ? -1 : -2,
                                         m.isController() ? m.getControllerValue() : m.isPitchWheel() ? m.getPitchWheelValue() : m.getProgramChangeNumber() });
            else if (m.isTimeSignatureMetaEvent()) // (later signatures: markers, as FL's import makes them)
            {
                int num = 0, den = 0;
                timeSignatureOf (m, num, den);
                if (num > 0 && den > 0 && toTicks (m.getTimeStamp()) > 0)
                    out.signatures.push_back ({ toTicks (m.getTimeStamp()), num, den });
            }
        }
        for (auto& n : notes)
            if (n.length < 0)
                n.length = ticksPerStep;

        if (! notes.empty())
        {
            out.tracks.push_back (std::move (notes));
            out.names.push_back (name);
            out.midiChannels.push_back (std::move (channels));
            out.controllers.push_back (std::move (controllers));
        }
        else
            out.unplacedControllers += controllers.size();
    }

    collectTempos (midi, out, toTicks);
    collectKeys (midi, out, toTicks);
    if (! out.tempos.empty())
        out.bpm = std::nearbyint (tempoFromValue (out.tempos.front().value)); // (FL's whole BPM, exact)

    // round 190wx (P1): a file with only a tempo map (a click / tempo track for another program) opens as an empty
    // project with that tempo map, as in FL; only a file with nothing at all is refused
    if (out.tracks.empty() && out.tempos.empty() && out.numerator == 0)
    {
        error = utf8 ("the file has no notes");
        return std::nullopt;
    }

    return out;
}
} // namespace

std::optional<Song> loadSong (const juce::File& file, juce::String& error)
{
    auto parsed = parse (file, error);

    if (! parsed)
        return std::nullopt;

    Song song;
    song.bpm = parsed->bpm;
    // (round 190rm, sweep 190rj BUGS 9) the file's first time signature, as File › Import › MIDI file's "Import time
    // signatures" (on by default, core/MidiImport.cpp) does for a new project: a 3/4 file opened as 4/4 before
    if (parsed->numerator > 0 && meterUnit (parsed->denominator) == parsed->denominator)
    {
        song.beatsPerBar = std::clamp (parsed->numerator, 1, 16);
        song.beatUnit = parsed->denominator;
    }
    song.mixer = Song::defaultMixer();
    auto& pattern = song.patterns.emplace_back();
    pattern.name = file.getFileNameWithoutExtension().toStdString();

    for (std::size_t t = 0; t < parsed->tracks.size(); ++t)
    {
        ChannelDef c;
        c.name = parsed->names[t].empty() ? "MIDI " + std::to_string (t + 1) : parsed->names[t];
        c.instrument = InstrumentKind::synth;
        c.mixerTrack = song.claimFreeInsert();
        c.volume = 0.6f;
        song.channels.push_back (c);

        for (auto n : parsed->tracks[t])
        {
            n.channel = (int) t;
            pattern.notes.push_back (n);
        }
    }

    // round 190wx (P1): each track's controllers as event lanes of its channel. Volume (CC 7) and pan (CC 10) drive the
    // channel's own knobs with FL's import law (value × 100 of 12800, REA_rodada167i §1.6), the others and the pitch
    // bend reach the channel's instrument as MIDI (core/MidiControls.h: a hosted plugin gets the messages); program
    // changes have no LYNX target and are left out
    for (std::size_t t = 0; t < parsed->controllers.size() && t < parsed->tracks.size(); ++t)
        for (const auto& c : parsed->controllers[t])
        {
            AutomationTarget target;
            float value = 0.0f;
            if (c.number == 7 || c.number == 10)
            {
                target = { c.number == 7 ? AutomationTargetKind::channelVolume : AutomationTargetKind::channelPan, (int) t };
                value = std::clamp (c.value * 100.0f / 12800.0f, 0.0f, 1.0f);
            }
            else if (c.number >= 0)
            {
                target = { AutomationTargetKind::channelParam, (int) t, 0, midictl::ccBase + (c.number & 127) };
                value = (c.value & 127) / 127.0f;
            }
            else if (c.number == -1)
            {
                target = { AutomationTargetKind::channelParam, (int) t, 0, midictl::pitchBendBase + (c.midiChannel & 15) };
                value = (float) (c.value & 16383) / 16383.0f;
            }
            else
                continue;
            auto lane = std::find_if (pattern.events.begin(), pattern.events.end(), [&] (const PatternEvents& l) { return l.target == target; });
            if (lane == pattern.events.end())
            {
                pattern.events.push_back ({ target, {} });
                lane = pattern.events.end() - 1;
            }
            if (! lane->events.empty() && lane->events.back().tick == c.tick)
                lane->events.back().value = value; // (one event per tick)
            else
                lane->events.push_back ({ c.tick, value });
        }
    for (const auto& sig : parsed->signatures) // (the time signatures after the first: FL's signature markers)
    {
        Marker m;
        m.tick = sig.tick;
        m.numerator = std::clamp (sig.numerator, 1, 32);
        m.denominator = meterUnit (sig.denominator);
        m.action = Marker::timeSignature;
        song.addMarker (m);
    }

    midiimport::setTempoEvents (pattern, parsed->tempos, 0); // every Set Tempo as the pattern's Tempo events (issue #86)
    // round 190nu: the key at the start is the project key, the later ones the pattern's key markers
    for (const auto& k : parsed->keys)
        if (projectkey::validFlScale (k.flScale))
        {
            if (k.tick <= 0)
                projectkey::set (song, projectkey::Key { k.root, k.flScale });
            else
                keyregions::addKeyMarker (pattern, k.tick, { keyregions::State::key, { k.root, k.flScale } });
        }
    pattern.sortNotes();
    return song;
}

static std::optional<midiimport::ParsedMidi> parseStream (juce::InputStream& source, bool opened, juce::String& error)
{
    juce::MemoryBlock bytes;
    if (opened)
        source.readIntoMemoryBlock (bytes, 200 * 1024 * 1024);
    auto tracks = smfTrackChunksOnly (std::move (bytes));
    if (const auto heavy = midiTooHeavy (tracks); heavy.isNotEmpty()) // (round 190wx, G-7)
    {
        error = juce::String (saferead::damaged (heavy.toStdString()).c_str());
        return std::nullopt;
    }
    juce::MemoryInputStream in (std::move (tracks), true);
    juce::MidiFile midi;
    // (round 190wx: without JUCE's O(n²) pairing; the note offs it inserted are made below, in O(n))
    if (! opened || ! midi.readFrom (in, false))
    {
        error = utf8 ("not a valid MIDI file");
        return std::nullopt;
    }
    const auto format = midi.getTimeFormat();
    if (format == 0 || (format < 0 && (format & 0xff) == 0)) // (round 190wx: no division)
    {
        error = utf8 (saferead::damaged ("its header gives no time division").c_str());
        return std::nullopt;
    }
    if (format <= 0)
        midi.convertTimestampTicksToSeconds();
    midiimport::ParsedMidi out;
    const auto filePpq = format > 0 ? (double) format : 0.0;
    auto toTicks = [&] (double t) {
        // (round 190wx: within ±1e12 ticks, about 30 years at 120 BPM: a long delta on a 1-tick division stays defined)
        const auto ticks = filePpq > 0.0 ? t * ppq / filePpq : t * out.bpm / 60.0 * ppq;
        return (std::int64_t) std::llround (std::clamp (std::isfinite (ticks) ? ticks : 0.0, -1e12, 1e12));
    };
    for (int t = 0; t < midi.getNumTracks(); ++t)
    {
        const auto& track = *midi.getTrack (t);
        std::string name;
        // round 190wx: JUCE's updateMatchedPairs inserted a note off (status 0x80, velocity 0) of the same key and
        // channel just before a note on that found the key still sounding; the import's pairing counts on those
        std::vector<bool> sounding (16 * 128, false);
        for (int i = 0; i < track.getNumEvents(); ++i)
        {
            const auto& m = track.getEventPointer (i)->message;
            if (m.isTempoMetaEvent())
                continue; // (collectTempos)
            if (m.isTimeSignatureMetaEvent() && out.numerator == 0)
            {
                int num = 0, den = 0;
                timeSignatureOf (m, num, den);
                if (num > 0 && den > 0)
                {
                    out.numerator = num;
                    out.denominator = den;
                }
            }
            else if (m.isTrackNameEvent() && name.empty())
                name = m.getTextFromTextMetaEvent().toStdString();
            else if (m.isNoteOnOrOff() || m.isController() || m.isPitchWheel() || m.isProgramChange()) // (bend / program: MIDI Out import)
            {
                const auto* raw = m.getRawData();
                if (m.isNoteOnOrOff())
                {
                    const auto slot = (std::size_t) (juce::jlimit (0, 15, m.getChannel() - 1) * 128 + (m.getNoteNumber() & 127));
                    if (m.isNoteOn() && sounding[slot])
                        out.events.push_back ({ t, toTicks (m.getTimeStamp()), (std::uint8_t) (0x80 | (raw[0] & 0x0F)), raw[1], (std::uint8_t) 0 });
                    sounding[slot] = m.isNoteOn();
                }
                // a running-status note off may come as a note on with velocity 0: kept as it is (the import decides)
                out.events.push_back ({ t, toTicks (m.getTimeStamp()), raw[0], raw[1], m.getRawDataSize() > 2 ? raw[2] : (std::uint8_t) 0 });
            }
        }
        out.trackNames.push_back (name);
    }
    collectTempos (midi, out, toTicks);
    collectKeys (midi, out, toTicks);
    if (! out.tempos.empty())
        out.bpm = std::nearbyint (tempoFromValue (out.tempos.front().value)); // (FL's whole BPM, exact)
    return out;
}

std::optional<midiimport::ParsedMidi> parseFile (const juce::File& file, juce::String& error)
{
    juce::FileInputStream in (file);
    return parseStream (in, in.openedOk(), error);
}

std::optional<midiimport::ParsedMidi> parseBytes (const void* data, std::size_t size, juce::String& error)
{
    juce::MemoryInputStream in (data, size, false);
    return parseStream (in, size > 0, error);
}

juce::MemoryBlock writeNotes (const Song& song, const std::vector<Note>& notes, const std::string& trackName)
{
    juce::MidiMessageSequence seq;
    // notes with Chance or a Velocity Range: as they play (round 187c, core/NoteChance.h)
    for (const auto& n : chance::realised (notes, song.chanceSeed))
    {
        if (n.muted)
            continue;
        const auto velocity = (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (n.velocity * 127.0f));
        const auto midiChannel = juce::jlimit (1, 16, n.colour + 1); // FL: the note colour is the MIDI channel
        seq.addEvent (juce::MidiMessage::noteOn (midiChannel, n.key, velocity), (double) n.start);
        seq.addEvent (juce::MidiMessage::noteOff (midiChannel, n.key), (double) (n.start + std::max<std::int64_t> (1, n.length)));
    }
    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (ppq);
    juce::MidiMessageSequence tempo;
    tempo.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60'000'000.0 / juce::jmax (1.0, song.bpm))), 0.0);
    tempo.addEvent (juce::MidiMessage::timeSignatureMetaEvent (juce::jmax (1, song.beatsPerBar), meterUnit (song.beatUnit)), 0.0);
    midi.addTrack (tempo);
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, lynx::utf8text::toJuce (trackName)), 0.0);
    seq.sort();
    seq.updateMatchedPairs();
    midi.addTrack (seq);
    juce::MemoryOutputStream out;
    midi.writeTo (out);
    return out.getMemoryBlock();
}

bool importInto (Song& song, const juce::File& file, const ImportOptions& o, juce::String& error)
{
    auto parsed = parseFile (file, error);
    if (! parsed)
        return false;
    std::string err;
    if (! midiimport::importInto (song, *parsed, o, file.getFileNameWithoutExtension().toStdString(), err))
    {
        error = utf8 (err.c_str());
        return false;
    }
    return true;
}

std::optional<std::vector<Note>> loadNotes (const juce::File& file, int channel, juce::String& error)
{
    auto parsed = parse (file, error);

    if (! parsed)
        return std::nullopt;

    std::vector<Note> notes;

    for (const auto& track : parsed->tracks)
        for (auto n : track)
        {
            n.channel = channel;
            notes.push_back (n);
        }
    if (notes.empty()) // (round 190wx: a tempo-only file opens as a project, but gives no notes to a channel)
    {
        error = utf8 ("the file has no notes");
        return std::nullopt;
    }

    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    return notes;
}

namespace
{
// (round 190rm) the song's tempo changes and time signature changes, for FL's File › Export › MIDI file: before, only the
// tempo and signature at the start were written, so a song with a tempo automation (Thief slows to 60 BPM at its end)
// or a signature marker played at one tempo / meter in every other app. Tempo ramps are written as steps every 1/32 note.
struct SongTimeMap
{
    std::vector<std::pair<std::int64_t, double>> tempos;  // tick, BPM (after the start)
    std::vector<std::pair<std::int64_t, std::pair<int, int>>> signatures; // tick, numerator / denominator
};

bool writeMidi (const Song& song, int patternIndex, const juce::File& file, juce::String& error, const SongTimeMap* map,
                const std::map<int, std::vector<exportopts::MidiControllerEvent>>* controllers = nullptr);
} // namespace

bool savePattern (const Song& song, int patternIndex, const juce::File& file, juce::String& error)
{
    // round 190y9: a pattern whose Channel rack rows loop is written as it plays, the repeats as notes (as saveSong)
    if (patternIndex >= 0 && patternIndex < (int) song.patterns.size() && song.patterns[(std::size_t) patternIndex].loopOn)
    {
        auto played = song;
        channelloops::expandSong (played);
        const auto controllers = exportopts::midiExportControllers (played, patternIndex); // (round 190yw)
        return writeMidi (played, patternIndex, file, error, nullptr, &controllers);
    }
    const auto controllers = exportopts::midiExportControllers (song, patternIndex); // (round 190yw)
    return writeMidi (song, patternIndex, file, error, nullptr, &controllers);
}

namespace
{
bool writeMidi (const Song& song, int patternIndex, const juce::File& file, juce::String& error, const SongTimeMap* map,
                const std::map<int, std::vector<exportopts::MidiControllerEvent>>* controllers)
{
    if (patternIndex < 0 || patternIndex >= (int) song.patterns.size())
    {
        error = "pattern does not exist";
        return false;
    }

    const auto& pattern = song.patterns[(std::size_t) patternIndex];
    std::map<int, juce::MidiMessageSequence> byChannel;
    const auto realised = chance::realised (pattern.notes, song.chanceSeed);
    // round 190yw: the MIDI channels each channel's notes use (FL: the note colour), for its controllers
    std::map<int, std::set<int>> noteChannels;
    for (const auto& n : realised)
        noteChannels[n.channel].insert (juce::jlimit (1, 16, n.colour + 1));

    for (const auto& n : realised)
    {
        auto& seq = byChannel[n.channel];
        if (seq.getNumEvents() == 0) // (round 190rm: the track's name first, before its notes at tick 0, as SMF readers expect)
        {
            const auto name = n.channel >= 0 && n.channel < (int) song.channels.size() ? song.channels[(std::size_t) n.channel].name : std::string ("Channel");
            seq.addEvent (juce::MidiMessage::textMetaEvent (3, lynx::utf8text::toJuce (name)), 0.0);
            // round 190yw (audit G-midiExport f96c3d): the channel's volume / pan and their automation as CC 7 / 10, its
            // MIDI controller parameters as their CCs / pitch bend (exportopts::midiExportControllers), before its notes
            // at the same tick (the sort below keeps the order of events at one tick)
            if (controllers != nullptr)
                if (const auto it = controllers->find (n.channel); it != controllers->end())
                    for (const auto& c : it->second)
                    {
                        std::set<int> channels;
                        if (c.midiChannel > 0)
                            channels.insert (c.midiChannel);
                        else
                            channels = noteChannels[n.channel];
                        for (const auto mc : channels)
                            seq.addEvent (c.cc < 0 ? juce::MidiMessage::pitchWheel (mc, juce::jlimit (0, 16383, c.value))
                                                   : juce::MidiMessage::controllerEvent (mc, c.cc, juce::jlimit (0, 127, c.value)),
                                          (double) c.tick);
                    }
        }
        const auto velocity = (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (n.velocity * 127.0f));
        const auto midiChannel = juce::jlimit (1, 16, n.colour + 1); // FL: the note colour is the MIDI channel
        seq.addEvent (juce::MidiMessage::noteOn (midiChannel, n.key, velocity), (double) n.start);
        seq.addEvent (juce::MidiMessage::noteOff (midiChannel, n.key), (double) (n.start + std::max<std::int64_t> (1, n.length)));
    }

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (ppq);

    juce::MidiMessageSequence tempo;
    tempo.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60'000'000.0 / song.bpm)), 0.0);
    tempo.addEvent (juce::MidiMessage::timeSignatureMetaEvent (song.beatsPerBar, meterUnit (song.beatUnit)), 0.0);
    if (map != nullptr)
    {
        for (const auto& [tick, bpm] : map->tempos)
            tempo.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60'000'000.0 / bpm)), (double) tick);
        for (const auto& [tick, sig] : map->signatures)
            tempo.addEvent (juce::MidiMessage::timeSignatureMetaEvent (sig.first, meterUnit (sig.second)), (double) tick);
    }
    addKeySignatures (tempo, pattern, projectkey::get (song), pattern.effectiveLength (song.meter())); // (round 190nu)
    midi.addTrack (tempo);

    for (auto& [channel, seq] : byChannel)
    {
        seq.sort();
        seq.updateMatchedPairs();
        midi.addTrack (seq);
    }

    // (round 190rm: the checked writer; before, the old file was deleted first and a failed write was not seen)
    if (juce::String why; ! safewrite::writeWith (file, [&midi] (juce::OutputStream& out) { return midi.writeTo (out); }, why))
    {
        error = tr ("Not written: {0}. {1} was not changed.", { tr (why), file.getFileName() });
        return false;
    }

    return true;
}
} // namespace

bool saveSong (const Song& song, const juce::File& file, juce::String& error)
{
    // the arrangement flattened into one pattern, written like a pattern (one track per channel)
    Song flat;
    flat.bpm = song.bpm;
    flat.beatsPerBar = song.beatsPerBar;
    flat.beatUnit = song.beatUnit;
    flat.channels = song.channels;
    flat.patterns.resize (1);
    flat.patterns[0].notes = exportopts::midiExportNotes (song);
    flat.scaleHighlight = song.scaleHighlight; // round 190nu: the project key, and the key markers where they play
    flat.patterns[0].markers = keyregions::songKeyMarkers (song);
    SongTimeMap map;
    if (song.mode == PlayMode::song)
    {
        std::int64_t end = 0;
        for (const auto& n : flat.patterns[0].notes)
            end = std::max (end, n.start + n.length);
        for (const auto& c : song.playlist)
            end = std::max (end, c.end());
        if (tempomap::active (song))
        {
            auto last = song.bpm;
            for (std::int64_t t = 0; t <= end; t += ppq / 8)
                if (const auto bpm = tempomap::tempoAt (song, (double) t); std::abs (bpm - last) >= 0.005)
                {
                    if (t == 0)
                        flat.bpm = bpm; // (the start's tempo event)
                    else
                        map.tempos.push_back ({ t, bpm });
                    last = bpm;
                }
        }
        for (const auto& m : song.markers())
            if (m.isSignature() && m.tick > 0 && m.numerator > 0 && m.denominator > 0)
                map.signatures.push_back ({ m.tick, { m.numerator, m.denominator } });
    }
    const auto controllers = exportopts::midiExportControllers (song); // (round 190yw)
    return writeMidi (flat, 0, file, error, &map, &controllers);
}
} // namespace lynx::MidiFileIo
