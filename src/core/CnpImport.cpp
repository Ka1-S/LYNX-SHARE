#include "core/CnpImport.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

#include "core/BandImport.h"
#include "core/MissingFiles.h"
#include "core/SimpleTracks.h"
#include "core/SynthPresets.h"

namespace lynx
{
namespace
{
std::string joinPath (const std::string& folder, const std::string& rel)
{
    if (folder.empty())
        return rel;
    const auto last = folder.back();
    return last == '/' || last == '\\' ? folder + rel : folder + "/" + rel;
}

std::string stemOf (std::string file)
{
    const auto slash = file.find_last_of ("/\\");
    auto s = file.substr (slash == std::string::npos ? 0 : slash + 1);
    if (const auto dot = s.find_last_of ('.'); dot != std::string::npos && dot > 0)
        s.resize (dot);
    return s;
}

void note (FlpImportReport* report, std::map<std::string, int> FlpImportReport::*list, const std::string& what, int n = 1)
{
    if (report != nullptr && n > 0)
        (report->*list)[what] += n;
}

// (192d's reading) bounds against a damaged or odd file: rounds of one looped clip, and clips of the whole song
constexpr int maxRounds = 4096;
constexpr std::size_t maxClips = 200000;

std::uint32_t opaque (std::uint32_t argb) noexcept
{
    return argb == 0 ? 0u : (argb | 0xff000000u);
}
} // namespace

float cnpFaderGain (double value) noexcept
{
    if (! std::isfinite (value) || value <= 0.0)
        return 0.0f;
    // (fader value, dB): four settings of known level from a Next 1.1 project (issue #545's test project)
    static constexpr std::array<std::pair<double, double>, 4> points { { { 0.24272, -20.0 }, { 0.60387, -6.0 }, { 0.79587, 0.0 }, { 1.0, 6.0 } } };
    double db;
    if (value <= points[0].first)
        db = points[0].second + 40.0 * std::log10 (value / points[0].first); // (towards silence)
    else
    {
        std::size_t i = 1;
        while (i + 1 < points.size() && value > points[i].first)
            ++i;
        const auto& [x0, y0] = points[i - 1];
        const auto& [x1, y1] = points[i];
        db = y0 + (std::min (value, 1.0) - x0) / (x1 - x0) * (y1 - y0);
    }
    return (float) std::pow (10.0, db / 20.0);
}

Song importCnp (const cnp::Project& project, const CnpImportOptions& options)
{
    auto* report = options.common.report;
    Song song;
    song.channels.clear();
    song.patterns.clear();
    song.playlist.clear();
    song.mixer = Song::defaultMixer (0);
    song.mode = PlayMode::song;
    song.info.title = project.name;
    song.bpm = std::clamp (project.bpm > 0.0 ? project.bpm : 120.0, minTempo, maxTempo);
    song.beatsPerBar = std::clamp (project.numerator, 1, 32);
    const auto unit = project.denominator;
    song.beatUnit = unit == 2 || unit == 4 || unit == 8 || unit == 16 ? unit : 4;
    if (! project.tempoRead)
        note (report, &FlpImportReport::notReproduced, "Cakewalk Next: the song's tempo and meter (not found: 120 BPM, 4/4)");
    const auto secondsToTicks = song.bpm / 60.0 * ppq;

    const auto resolve = [&] (const std::string& file) -> std::string {
        for (const auto& candidate : { joinPath (options.projectFolder, "Audio/" + file), joinPath (options.projectFolder, file) })
        {
            if (const auto r = options.common.relocations.find (candidate); r != options.common.relocations.end() && ! r->second.empty())
                return r->second;
            if (options.common.fileExists && options.common.fileExists (candidate))
                return candidate;
        }
        return {};
    };

    // a folder sums its tracks in Next, with its own fader: here its gain joins each of its tracks' (its pan does not)
    struct Folder
    {
        float gain = 1.0f;
        bool muted = false;
    };
    std::map<std::string, Folder> folders;
    const auto setMixer = [&] (auto& m, const cnp::Track& t, float folderGain) {
        if (! t.mixerRead && folderGain == 1.0f)
            return;
        const auto gain = (t.mixerRead ? cnpFaderGain (t.volume) : 1.0f) * folderGain;
        m.volume = faderPosition (std::min (gain, maxFaderGain));
        m.pan = std::clamp ((float) ((t.pan - 0.5) * 2.0), -1.0f, 1.0f);
        if (gain > maxFaderGain * 1.0001f)
            note (report, &FlpImportReport::partialEffects, "Cakewalk Next: track level above +5.6 dB (capped)");
        note (report, &FlpImportReport::approximated, "Cakewalk Next: track faders (Next's fader scale is approximated from four settings of known level)");
    };

    std::map<std::string, int> missingSeen;
    bool masterDone = false;
    for (const auto& track : project.tracks)
    {
        if (track.kind == cnp::TrackKind::bus)
        {
            if (! masterDone)
            {
                masterDone = true;
                if (! song.mixer.empty())
                    setMixer (song.mixer.front(), track, 1.0f);
            }
            else
                note (report, &FlpImportReport::notReproduced, "Cakewalk Next: buses (their tracks play to the Master)");
            continue;
        }
        if (track.kind == cnp::TrackKind::folder)
        {
            Folder f;
            f.gain = track.mixerRead ? cnpFaderGain (track.volume) : 1.0f;
            f.muted = track.muted;
            if (! track.id.empty())
                folders[track.id] = f;
            note (report, &FlpImportReport::approximated, "Cakewalk Next: folders (their tracks are kept with the folder's fader and mute; the folder and its pan are not)");
            continue;
        }
        if (track.plugins > 0)
            note (report, &FlpImportReport::notReproduced, "Cakewalk Next: plug-ins and Next's effects on tracks (not converted)", track.plugins);
        if (track.automations > 0)
            note (report, &FlpImportReport::notReproduced, "Cakewalk Next: automation (not converted)", track.automations);
        if (track.sends > 0)
            note (report, &FlpImportReport::notReproduced, "Cakewalk Next: sends to buses (the tracks play to the Master)", track.sends);
        if (track.clipsUnread > 0)
            note (report, &FlpImportReport::notReproduced, "Cakewalk Next: clips in a layout LYNX cannot read", track.clipsUnread);

        const auto midi = track.kind == cnp::TrackKind::midi;
        simpletracks::Request q;
        q.name = track.name;
        if (midi)
        {
            q.kind = simpletracks::Kind::instrument;
            ChannelDef synth;
            synth.instrument = InstrumentKind::synth;
            const auto preset = bandPresetFor (track.name);
            for (const auto& [n, s] : synthPresets())
                if (n == preset)
                    synth.synth = s;
            q.channel = std::move (synth);
            note (report, &FlpImportReport::approximated, "Cakewalk Next instrument \"" + track.name + "\" (LYNX's built-in synth, " + preset + " preset)");
        }
        else
            q.kind = simpletracks::Kind::audio;
        const auto made = simpletracks::addTrack (song, q);
        if (! made.ok())
        {
            note (report, &FlpImportReport::notReproduced, "Cakewalk Next: tracks past LYNX's track or insert count");
            continue;
        }
        const auto colour = track.colour != 0 ? opaque (track.colour) : simpletracks::defaultColour (q.kind);
        const auto folder = folders.find (track.parent);
        const auto folderGain = folder != folders.end() ? folder->second.gain : 1.0f;
        const auto muted = track.muted || (folder != folders.end() && folder->second.muted);
        if (made.track >= 0 && made.track < (int) song.playlistTracks.size())
        {
            auto& row = song.playlistTracks[(std::size_t) made.track];
            row.muted = muted;
            if (track.colour != 0)
                row.colour = colour;
        }
        if (muted)
            note (report, &FlpImportReport::converted, "Cakewalk Next: track mute");
        if (made.insert > 0 && made.insert < (int) song.mixer.size())
            setMixer (song.mixer[(std::size_t) made.insert], track, folderGain);

        std::map<std::string, int> audioChannels; // file -> channel
        for (const auto& c : track.clips)
        {
            const auto start = std::max<std::int64_t> (0, std::llround (c.start));
            const auto length = std::max<std::int64_t> (1, std::llround (c.end - c.start));
            if (! c.midi)
            {
                if (c.midi != midi)
                    continue;
                const auto path = resolve (c.file);
                if (path.empty())
                {
                    const auto shown = joinPath (options.projectFolder, "Audio/" + c.file);
                    if (report != nullptr)
                    {
                        if (missingSeen[shown]++ == 0)
                            ++report->missingSamples;
                        addMissingFile (report->missingFiles, shown, "Audio clip: " + track.name);
                    }
                    continue;
                }
                auto channel = audioChannels.find (path);
                if (channel == audioChannels.end())
                {
                    ChannelDef ch;
                    ch.name = stemOf (c.file);
                    ch.instrument = InstrumentKind::audioClip;
                    ch.samplePath = path;
                    ch.mixerTrack = made.insert;
                    ch.colour = colour;
                    song.channels.push_back (std::move (ch));
                    channel = audioChannels.emplace (path, (int) song.channels.size() - 1).first;
                }
                // a clip that follows the song's tempo plays its part of the file stretched by its own tempo against the
                // song's (not reproduced: placed at its length, unstretched); otherwise a clip longer on the timeline than
                // its part of the file loops that part (each round a clip of its own here)
                const auto partTicks = c.sourceLength * secondsToTicks;
                const auto stretched = c.followsTempo && c.tempo > 0.0 && std::abs (c.tempo / song.bpm - 1.0) > 0.002;
                auto loops = ! stretched && partTicks >= 1.0 && (double) length > partTicks * 1.002 + 1.0;
                // (a damaged or odd file: a long clip over a tiny part would be millions of rounds; over maxRounds it is
                // placed once, at its length)
                if (loops && (double) length / partTicks > (double) maxRounds)
                {
                    loops = false;
                    note (report, &FlpImportReport::notReproduced, "Cakewalk Next: a looped clip with too many rounds (placed once, at its length)");
                }
                if (stretched)
                    note (report, &FlpImportReport::notReproduced, "Cakewalk Next: clips stretched to the song's tempo (placed at their length, not stretched)");
                if (loops)
                    note (report, &FlpImportReport::converted, "Cakewalk Next: looped clips (one clip for each round)");
                const auto offset = std::max (0.0, c.sourceStart) * secondsToTicks;
                for (double at = 0.0; at < (double) length - 0.5; at += loops ? partTicks : (double) length)
                {
                    if (song.playlist.size() >= maxClips)
                    {
                        note (report, &FlpImportReport::notReproduced, "Cakewalk Next: clips past LYNX's limit for one import (left out)");
                        break;
                    }
                    Clip clip;
                    clip.kind = ClipKind::audio;
                    clip.channel = channel->second;
                    clip.track = made.track;
                    clip.start = start + std::llround (at);
                    clip.offset = (std::int64_t) std::llround (offset);
                    clip.offsetFraction = (float) (offset - (double) clip.offset);
                    const auto end = loops ? std::min ((double) length, at + partTicks) : (double) length;
                    clip.length = std::max<std::int64_t> (1, std::llround ((double) start + end) - clip.start);
                    if (at == 0.0)
                        clip.fadeIn = std::clamp<std::int64_t> (std::llround (c.fadeIn * secondsToTicks), 0, clip.length);
                    if (end >= (double) length - 0.5)
                        clip.fadeOut = std::clamp<std::int64_t> (std::llround (c.fadeOut * secondsToTicks), 0, clip.length);
                    song.playlist.push_back (clip);
                    if (! loops)
                        break;
                }
                note (report, &FlpImportReport::converted, "Cakewalk Next: audio clip");
                continue;
            }
            if (! midi)
                continue;
            // the notes: Next writes a played note on all 16 MIDI channels; one of each is kept. Notes only on channel 16
            // while the others are on all of them are not played notes (left out)
            std::map<std::tuple<long long, int>, std::set<int>> where; // (tick in 1/1000, key) -> channels
            for (const auto& n : c.notes)
                where[{ std::llround (n.tick * 1000.0), n.key }].insert (n.channel);
            const auto all16 = std::count_if (where.begin(), where.end(), [] (const auto& w) { return w.second.size() >= 16; });
            const auto everywhere = all16 * 2 > (long) where.size();
            Pattern p;
            p.name = c.name.empty() ? track.name : c.name;
            p.colour = colour;
            p.lengthTicks = length;
            std::set<std::tuple<long long, int>> kept;
            int channel16 = 0;
            for (const auto& n : c.notes)
            {
                const auto at = std::make_tuple (std::llround (n.tick * 1000.0), n.key);
                const auto& channels = where[at];
                if (everywhere && channels.size() == 1 && *channels.begin() == 15)
                {
                    ++channel16;
                    continue;
                }
                if (! kept.insert (at).second)
                    continue;
                const auto rel = n.tick - c.sourceStart;
                if (rel < 0.0 || rel >= (double) length)
                    continue; // (hidden by the clip's edges)
                Note out;
                out.start = std::llround (rel);
                out.length = std::clamp<std::int64_t> (std::llround (n.length), 1, std::max<std::int64_t> (1, length - out.start));
                out.key = n.key;
                out.velocity = std::clamp ((float) n.velocity / 127.0f, 0.0f, 1.0f);
                out.channel = made.channels.empty() ? 0 : made.channels.front();
                p.notes.push_back (out);
            }
            if (channel16 > 0)
                note (report, &FlpImportReport::notReproduced, "Cakewalk Next: notes only on MIDI channel 16 (left out)", channel16);
            p.sortNotes();
            song.patterns.push_back (std::move (p));
            if (song.playlist.size() >= maxClips)
            {
                note (report, &FlpImportReport::notReproduced, "Cakewalk Next: clips past LYNX's limit for one import (left out)");
                continue;
            }
            Clip clip;
            clip.kind = ClipKind::pattern;
            clip.pattern = (int) song.patterns.size() - 1;
            clip.track = made.track;
            clip.start = start;
            clip.length = length;
            song.playlist.push_back (clip);
            note (report, &FlpImportReport::converted, "Cakewalk Next: MIDI clip");
        }
    }
    std::stable_sort (song.playlist.begin(), song.playlist.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
    if (song.patterns.empty())
        song.patterns.push_back (Pattern {}); // (a song keeps at least one pattern)
    return song;
}

std::optional<Song> importCnpBytes (const std::vector<std::uint8_t>& bytes, const CnpImportOptions& options, std::string* error)
{
    auto project = cnp::read (bytes.data(), bytes.size(), error);
    if (! project)
        return std::nullopt;
    return importCnp (*project, options);
}
} // namespace lynx
