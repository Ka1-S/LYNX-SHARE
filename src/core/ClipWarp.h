#pragma once

// Warp from the Playlist (round 190gi, slice B6 of /mnt/e/lynx-work/pain190gc/REPORT.md; complaint #7: "no audio warping
// in the Playlist"). LYNX's own: FL 2026 warps in Newtime / its audio editor only. The audio clip menu's LYNX extras
// "Auto-warp" and "Quantize audio" run the audio editor's own commands (ui/AudioEditor: autoWarp, quantizeWarp) on the
// clicked clip; on a clip that has warp markers a double-click on its flag strip adds one, and Alt + drag near a marker's
// line anywhere on the clip moves it (ui/PlaylistComponent; Alt + double-click stays the clip's Properties, round 153).
// Each is one undoable edit; a clip whose channel other clips also play gets its own channel first (warpedit).

#include "core/AutoWarp.h"
#include "core/ClipSample.h"
#include "core/LayoutStyle.h"
#include "core/Instruments.h"
#include "core/TimeStretch.h"
#include "core/WarpEdit.h"
#include "core/WarpTools.h"

#include <string>
#include <vector>

namespace lynx::clipwarp
{
inline double fileSeconds (const SampleData& sample) noexcept { return sample.sampleRate > 0.0 ? (double) sample.frames() / sample.sampleRate : 0.0; }

// Auto-warp (the audio editor's: markers from the tempo — the file name's, else its length — and, in a long recording,
// on every bar). Returns the markers placed (0: nothing to lock to, the song unchanged).
// Round 190wr (audit W2 X3): the analysis (any thread) and its result applied (in editSong) apart, as a job runs them.
inline autowarp::Result autoWarpAnalysis (const SampleData& sample, double songBpm, int beatsPerBar, const std::string& fileName)
{
    autowarp::Options o;
    o.songBpm = songBpm;
    o.beatsPerBar = std::max (1, beatsPerBar);
    o.knownBpm = autowarp::bpmInName (fileName);
    return autowarp::analyse (sample, o);
}
inline int applyAutoWarp (Song& song, int clip, const SampleData& sample, const autowarp::Result& result);
inline int autoWarp (Song& song, int clip, const SampleData& sample, const std::string& fileName)
{
    if (! (fileSeconds (sample) > 0.0))
        return 0;
    return applyAutoWarp (song, clip, sample, autoWarpAnalysis (sample, song.bpm, song.beatsPerBar, fileName));
}
inline int applyAutoWarp (Song& song, int clip, const SampleData& sample, const autowarp::Result& result)
{
    const auto seconds = fileSeconds (sample);
    if (! (seconds > 0.0))
        return 0;
    if (result.markers.size() < 2)
        return 0;
    const auto channel = warpedit::channelForClipEdit (song, clip);
    if (channel < 0 || channel >= (int) song.channels.size())
        return 0;
    auto& sampler = song.channels[(std::size_t) channel].sampler;
    warpedit::ensureMarkers (sampler, seconds, song.bpm);
    sampler.warp = result.markers;
    sampler.keepPitch = true;
    warpedit::syncLength (sampler, seconds);
    return (int) result.markers.size();
}

// The attacks of the file (seconds), as the audio editor finds them for Quantize audio
inline std::vector<double> attacks (const SampleData& sample)
{
    std::vector<double> out;
    // (round 190kc: a long file is memory-mapped, its samples behind leftData() / rightData(), not in left / right)
    const auto frames = sample.frames();
    if (frames == 0 || ! (sample.sampleRate > 0.0))
        return out;
    const auto* l = sample.leftData();
    const auto* r = sample.rightData();
    std::vector<float> mono (l, l + frames);
    if (sample.isStereo())
        for (std::size_t i = 0; i < frames; ++i)
            mono[i] = 0.5f * (mono[i] + r[i]);
    for (const auto a : stretchdetail::detectAttacks (mono.data(), (long) mono.size(), sample.sampleRate, 6.0))
        out.push_back ((double) a / sample.sampleRate);
    return out;
}

// Quantize audio over the part of the file the clip plays, to the audio editor's default grid (1/16, 100 %). Returns the
// markers placed.
inline int quantize (Song& song, int clip, const SampleData& sample, double gridBeats = 0.25, double amount = 1.0)
{
    const auto seconds = fileSeconds (sample);
    if (! (seconds > 0.0))
        return 0;
    const auto points = attacks (sample);
    const auto channel = warpedit::channelForClipEdit (song, clip);
    if (channel < 0 || channel >= (int) song.channels.size())
        return 0;
    auto& sampler = song.channels[(std::size_t) channel].sampler;
    warpedit::ensureMarkers (sampler, seconds, song.bpm);
    const auto placed = warptools::quantize (sampler, points, 0.0, seconds, gridBeats, amount);
    warpedit::syncLength (sampler, seconds);
    return placed;
}

// A double-click on the warp flag strip of a Playlist clip: a warp marker where the clip plays file second `seconds` (on the beat it plays
// now: nothing moves until the marker is dragged). Returns its index, −1 when none could be added.
inline int addMarker (Song& song, int clip, double seconds, double fileSeconds)
{
    if (! (fileSeconds > 0.0) || seconds <= 0.0 || seconds >= fileSeconds)
        return -1;
    const auto channel = warpedit::channelForClipEdit (song, clip);
    if (channel < 0 || channel >= (int) song.channels.size())
        return -1;
    auto& sampler = song.channels[(std::size_t) channel].sampler;
    // (the markers as the clip plays them, as the flag drag edits them)
    if (auto played = warpedit::editableMarkers (sampler, fileSeconds); played.size() >= 2)
        sampler.warp = std::move (played);
    warpedit::ensureMarkers (sampler, fileSeconds, song.bpm);
    const auto added = warpedit::addMarker (sampler, seconds);
    warpedit::syncLength (sampler, fileSeconds);
    return added;
}
// ---- issue #314 (round 190st): the Playlist's "Stretch markers" (Clip-launch layout: "Warp markers"; the same data) ----

// LYNX extra "playlist.stretchSpeeds" (on, visual only): while a marker is hovered or dragged, each stretch of the
// clip's strip shows its speed and a tint (faster warm, slower cool; REAPER's rate)
inline bool showSpeeds = true;

// "Edit stretch markers": the clip's channel gets its start and end markers at its current timing (warpedit::ensureMarkers:
// the file fills the beats it plays now, so nothing moves and the stretcher returns the file itself), its strip of flags
// shows. True when the clip can carry markers (an audio clip playing forward with a file).
inline bool beginEdit (Song& song, int clip, double fileSeconds)
{
    if (! (fileSeconds > 0.0))
        return false;
    const auto channel = warpedit::channelForClipEdit (song, clip);
    if (channel < 0 || channel >= (int) song.channels.size())
        return false;
    auto& sampler = song.channels[(std::size_t) channel].sampler;
    if (auto played = warpedit::editableMarkers (sampler, fileSeconds); played.size() >= 2)
        sampler.warp = std::move (played);
    return warpedit::ensureMarkers (sampler, fileSeconds, song.bpm);
}

// "Add markers at transients": a marker on every attack of the file, on the beat it plays now (nothing moves; the
// audio editor's Insert warp markers). Returns the markers added.
inline int addAtTransients (Song& song, int clip, const SampleData& sample)
{
    const auto seconds = fileSeconds (sample);
    if (! beginEdit (song, clip, seconds))
        return 0;
    auto& sampler = song.channels[(std::size_t) song.playlist[(std::size_t) clip].channel].sampler;
    const auto added = warptools::insertMarkers (sampler, attacks (sample));
    warpedit::syncLength (sampler, seconds);
    return added;
}

// "Remove all stretch markers": the channel plays at one speed again over the beats it lasts now (its stretch stays)
inline bool removeAll (Song& song, int clip)
{
    const auto channel = warpedit::channelForClipEdit (song, clip);
    if (channel < 0 || channel >= (int) song.channels.size() || song.channels[(std::size_t) channel].sampler.warp.empty())
        return false;
    song.channels[(std::size_t) channel].sampler.warp.clear();
    return true;
}

// A flag's own menu: marker `index` (as editableMarkers lists them) removed / moved onto the beat `beats`, as the clip
// plays them. False when nothing changed.
inline bool removeMarker (Song& song, int clip, int index, double fileSeconds)
{
    const auto channel = warpedit::channelForClipEdit (song, clip);
    if (channel < 0 || channel >= (int) song.channels.size())
        return false;
    auto& sampler = song.channels[(std::size_t) channel].sampler;
    sampler.warp = warpedit::editableMarkers (sampler, fileSeconds);
    const auto removed = warpedit::removeMarker (sampler, index);
    warpedit::syncLength (sampler, fileSeconds);
    return removed;
}
inline bool moveMarker (Song& song, int clip, int index, double beats, double fileSeconds)
{
    const auto channel = warpedit::channelForClipEdit (song, clip);
    if (channel < 0 || channel >= (int) song.channels.size())
        return false;
    auto& sampler = song.channels[(std::size_t) channel].sampler;
    sampler.warp = warpedit::editableMarkers (sampler, fileSeconds);
    if (index <= 0 || index >= (int) sampler.warp.size())
        return false;
    warpedit::moveMarker (sampler, index, beats, fileSeconds);
    return true;
}
// Shift + drag on a flag (the audio editor's and Live's): the marker stays on its beat, the audio under it slides to
// file second `seconds`
inline bool slideMarker (Song& song, int clip, int index, double seconds, double fileSeconds)
{
    const auto channel = warpedit::channelForClipEdit (song, clip);
    if (channel < 0 || channel >= (int) song.channels.size())
        return false;
    auto& sampler = song.channels[(std::size_t) channel].sampler;
    sampler.warp = warpedit::editableMarkers (sampler, fileSeconds);
    const auto slid = warptools::slideMarker (sampler, index, seconds);
    warpedit::syncLength (sampler, fileSeconds);
    return slid;
}

// The playback speed of each stretch between two markers (the file's seconds over the seconds it plays at `bpm`, the
// clip's own stretch included): > 1 faster than the file, < 1 slower (REAPER's rate, the strip's speed readout)
inline std::vector<double> speeds (const std::vector<WarpPoint>& markers, double bpm, double clipStretch)
{
    std::vector<double> out;
    for (std::size_t k = 0; k + 1 < markers.size(); ++k)
    {
        const auto played = (markers[k + 1].beats - markers[k].beats) * 60.0 / std::max (1.0, bpm) * std::clamp (clipStretch, 0.01, 100.0);
        out.push_back (played > 0.0 ? (markers[k + 1].seconds - markers[k].seconds) / played : 1.0);
    }
    return out;
}

// Round 190ug (owner decision, PLAN-0.1.34-LIVE "best way?" row 1; Live's Preferences › Record, Warp & Launch "Auto-Warp
// Long Samples" and "Loop/Warp Short Samples"): audio dropped on the Playlist or the clip grid is warped on the spot, so it
// follows the project's tempo from then on. LYNX extras: "audio.autoWarpDrop" (the Pattern layout: off, FL places audio
// at its own speed) and "audio.autoWarpDropClipLaunch" (the Clip-launch layout: on, as Live); the Simple layout keeps its
// own loop handling (core/SimpleTracks.h).
inline bool dropAutoWarpPattern = false;
inline bool dropAutoWarpClipLaunch = true;
inline bool dropAutoWarps (layoutstyle::Style style) noexcept
{
    return style == layoutstyle::Style::clipLaunch ? dropAutoWarpClipLaunch : style == layoutstyle::Style::pattern && dropAutoWarpPattern;
}
// Which dropped samples are warped [INFERRED from Live's two preferences; LYNX's thresholds]: one with a tempo in its name,
// else one of 2 seconds or more whose analysis gives a tempo of 60…200 BPM over at least one bar. A shorter sample (a one-
// shot) plays at its own speed, as Live leaves short samples unwarped.
inline bool dropWarps (const autowarp::Result& r, double seconds, bool tempoInName, double beatsPerBar) noexcept
{
    if (r.markers.size() < 2)
        return false;
    if (tempoInName)
        return true;
    const auto beats = r.markers.back().beats - r.markers.front().beats;
    return seconds >= 2.0 && r.bpm >= 60.0 && r.bpm <= 200.0 && beats >= beatsPerBar - 1.0e-6;
}
// The analysis of a dropped sample (any thread: round 190wr runs it on a worker, audit W2 X3).
inline autowarp::Result dropAnalysis (const SampleData& sample, double songBpm, int beatsPerBar, const std::string& fileName)
{
    autowarp::Options o;
    o.songBpm = songBpm;
    o.beatsPerBar = std::max (1, beatsPerBar);
    o.knownBpm = autowarp::bpmInName (fileName);
    return autowarp::analyse (sample, o);
}
// Channel `channel` (an audio clip channel just made for a dropped file) takes `result` (dropAnalysis of its sample):
// its markers, then Warp on, which scales the channel's clips to the warped length (clipsample::setWarp). False when it
// stays at its own speed.
inline bool applyDropWarp (Song& song, int channel, const SampleData& sample, const std::string& fileName, const autowarp::Result& result)
{
    if (channel < 0 || channel >= (int) song.channels.size() || song.channels[(std::size_t) channel].instrument != InstrumentKind::audioClip)
        return false;
    const auto seconds = fileSeconds (sample);
    if (! (seconds > 0.0) || clipsample::isWarped (song.channels[(std::size_t) channel].sampler))
        return false;
    if (! dropWarps (result, seconds, autowarp::bpmInName (fileName) > 0.0, std::max (1, song.beatsPerBar)))
        return false;
    auto& sampler = song.channels[(std::size_t) channel].sampler;
    sampler.warp = result.markers;
    sampler.keepPitch = true;
    return clipsample::setWarp (song, channel, true, seconds);
}
// Both at once (the analysis where it is called).
inline bool autoWarpDropped (Song& song, int channel, const SampleData& sample, const std::string& fileName)
{
    if (channel < 0 || channel >= (int) song.channels.size() || song.channels[(std::size_t) channel].instrument != InstrumentKind::audioClip)
        return false;
    if (! (fileSeconds (sample) > 0.0) || clipsample::isWarped (song.channels[(std::size_t) channel].sampler))
        return false;
    return applyDropWarp (song, channel, sample, fileName, dropAnalysis (sample, song.bpm, song.beatsPerBar, fileName));
}
} // namespace lynx::clipwarp
