// Round 190st (0.1.33 block B): issue #316 (a WAV's cue points with their labels and region ends), #339 / #340 (the
// Slice tool's extras).

#include "core/AudioEdit.h"
#include "core/SliceExtras.h"
#include "core/ExtrasDefaults.h"

namespace audioedit190st
{
void put32 (std::vector<std::uint8_t>& v, std::uint32_t x)
{
    for (int i = 0; i < 4; ++i)
        v.push_back ((std::uint8_t) (x >> (8 * i)));
}
void chunk (std::vector<std::uint8_t>& v, const char* tag, const std::vector<std::uint8_t>& body)
{
    v.insert (v.end(), tag, tag + 4);
    put32 (v, (std::uint32_t) body.size());
    v.insert (v.end(), body.begin(), body.end());
    if (body.size() & 1)
        v.push_back (0);
}
// The non-audio chunks of the test file of DESIGN.md (wavmk/markers.wav, 44.1 kHz): "test1" at 1 s, "test2" at 3 s, the
// region "verse" 4..6 s; the labels come before the cue chunk (both orders occur), "test2" has no label
std::vector<std::uint8_t> markersRiff (bool labelTest2)
{
    std::vector<std::uint8_t> adtl { 'a', 'd', 't', 'l' };
    auto label = [&adtl] (std::uint32_t id, const std::string& text) {
        std::vector<std::uint8_t> b;
        put32 (b, id);
        b.insert (b.end(), text.begin(), text.end());
        b.push_back (0);
        chunk (adtl, "labl", b);
    };
    label (1, "test1");
    if (labelTest2)
        label (2, "test2");
    label (3, "verse");
    {
        std::vector<std::uint8_t> b;
        put32 (b, 3);
        put32 (b, 2 * 44100);
        b.insert (b.end(), { 'r', 'g', 'n', ' ' });
        for (int i = 0; i < 8; ++i)
            b.push_back (0);
        chunk (adtl, "ltxt", b);
    }
    std::vector<std::uint8_t> cue;
    put32 (cue, 3);
    for (std::uint32_t id = 1; id <= 3; ++id)
    {
        const std::uint32_t at = id == 1 ? 44100 : id == 2 ? 3 * 44100 : 4 * 44100;
        put32 (cue, id);
        put32 (cue, at);
        cue.insert (cue.end(), { 'd', 'a', 't', 'a' });
        put32 (cue, 0);
        put32 (cue, 0);
        put32 (cue, at);
    }
    std::vector<std::uint8_t> body { 'W', 'A', 'V', 'E' };
    chunk (body, "LIST", adtl);
    chunk (body, "cue ", cue);
    std::vector<std::uint8_t> riff { 'R', 'I', 'F', 'F' };
    put32 (riff, (std::uint32_t) body.size());
    riff.insert (riff.end(), body.begin(), body.end());
    return riff;
}
} // namespace audioedit190st

TEST (audioedit190st_wav_cues_keep_labels_and_region_ends)
{
    using namespace lynx;
    const auto riff = audioedit190st::markersRiff (true);
    const auto x = audioedit::decodeWavExtras (riff.data(), riff.size(), 8 * 44100);
    CHECK (x.markerStarts == (std::vector<std::int64_t> { 44100, 3 * 44100, 4 * 44100 })); // (unchanged: the slicers read these)
    CHECK (x.cues.size() == 3);
    if (x.cues.size() == 3)
    {
        CHECK (x.cues[0].name == "test1" && x.cues[0].start == 44100 && x.cues[0].end == 44100);
        CHECK (x.cues[1].name == "test2" && x.cues[1].end == x.cues[1].start);
        CHECK (x.cues[2].name == "verse" && x.cues[2].start == 4 * 44100 && x.cues[2].end == 6 * 44100);
    }
    // a cue without a label keeps an empty name (FL's menu then says "Region N"); a region past the end is clamped
    const auto unnamed = audioedit::decodeWavExtras (riff.data(), riff.size(), 5 * 44100);
    CHECK (unnamed.cues.size() == 3 && unnamed.cues[2].end == 5 * 44100);
    const auto noLabel = audioedit190st::markersRiff (false);
    const auto y = audioedit::decodeWavExtras (noLabel.data(), noLabel.size(), 8 * 44100);
    CHECK (y.cues.size() == 3 && y.cues[1].name.empty() && y.cues[0].name == "test1");
}

TEST (audioedit190st_slice_extras_listed_and_on)
{
    using namespace lynx;
    for (const auto* id : { "playlist.sliceEscape", "playlist.sliceHoverLine" })
    {
        CHECK (std::any_of (std::begin (extras::items), std::end (extras::items), [id] (const extras::Item& i) { return i.id == id; }));
        CHECK (extras::defaultOn (id) && ! extras::flExactOn (id));
    }
    CHECK (sliceextras::escapeCancels == extras::defaultOn ("playlist.sliceEscape"));
    CHECK (sliceextras::hoverLine == extras::defaultOn ("playlist.sliceHoverLine"));
    CHECK (extras::isVisual ("playlist.sliceHoverLine") && ! extras::isVisual ("playlist.sliceEscape"));
}

// ---- #316: the file's cue points as FL shows and names them (core/FileMarkers.h) -------------------------------------
#include "core/FileMarkers.h"
#include "core/StretchGrip.h"
#include "core/ClipWarp.h"

TEST (audioedit190st_file_regions_named_and_spanned)
{
    using namespace lynx;
    const std::vector<SampleData::FileMarker> cues { { 4 * 44100, 6 * 44100, "verse" }, { 44100, 44100, "test1" }, { 3 * 44100, 3 * 44100, "" } };
    const auto r = filemarkers::regions (cues, 8 * 44100);
    CHECK (r.size() == 3);
    if (r.size() == 3)
    {
        CHECK (r[0].name == "test1" && r[0].first == 44100 && r[0].end == 3 * 44100);         // a marker: to the next cue point
        CHECK (r[1].name.empty() && r[1].first == 3 * 44100 && r[1].end == 4 * 44100);
        CHECK (r[2].name == "verse" && r[2].first == 4 * 44100 && r[2].end == 6 * 44100);     // a region: to its own end
    }
    // the flags where the clip plays them: a clip from tick 960 at 441 frames a tick (both regions' ends inside)
    const auto flags = filemarkers::flags (cues, [] (double frame) { const auto t = 960.0 + frame / 441.0; return t <= 960.0 + 600.0 ? t : std::nan (""); });
    CHECK (flags.size() == 3);
    if (flags.size() == 3)
    {
        CHECK (flags[0].marker.name == "verse" && std::abs (flags[0].tick - 1360.0) < 1e-9 && std::abs (flags[0].endTick - 1560.0) < 1e-9);
        CHECK (flags[1].endTick < 0.0 && std::abs (flags[1].tick - 1060.0) < 1e-9);
    }
    CHECK (filemarkers::timeText (1.0) == "0:01.000" && filemarkers::timeText (65.4321) == "1:05.432");
    // "Copy file markers to the Playlist": one Playlist marker each, named, sorted, not twice
    std::vector<Marker> song;
    CHECK (filemarkers::copyToSong (song, flags, "Marker") == 3);
    CHECK (song.size() == 3 && song[0].tick == 1060 && song[0].name == "test1" && song[1].name == "Marker 3" && song[2].name == "verse");
    CHECK (filemarkers::copyToSong (song, flags, "Marker") == 0 && song.size() == 3);
}

// ---- #291: the stretch grip's arithmetic (core/StretchGrip.h) ---------------------------------------------------------
TEST (audioedit190st_stretch_grip_lengths)
{
    using namespace lynx;
    // a 16-beat clip; its beat 4 (3840 ticks) dropped on beat 3.875: the clip shortens by the same ratio
    CHECK (stretchgrip::lengthFor (16 * ppq, 4.0 * ppq, 3.875 * ppq) == 15 * ppq + 480);
    CHECK (stretchgrip::lengthFor (16 * ppq, 4.0 * ppq, 0.0) == 0 && stretchgrip::lengthFor (0, 1.0, 1.0) == 0);
    // within the clip stretch's range (0.01..100 overall, the clip's stretch already counted)
    CHECK (stretchgrip::lengthFor (1000, 10.0, 1.0e9, 50.0) == 2000);
    // Shift: a tenth of the mouse move
    CHECK (std::abs (stretchgrip::dragTarget (3840.0, 3840.0, 3840.0 + 960.0, true) - (3840.0 + 96.0)) < 1e-9);
    // the wheel: one grid step (240) at beat 4 of 16 -> the point moves 240 ticks, the length by 16/4 of it
    CHECK (stretchgrip::lengthForSteps (16 * ppq, 4.0 * ppq, 240.0, 1.0) == 16 * ppq + 960);
    // the keys: one step at the end
    CHECK (stretchgrip::lengthForSteps (16 * ppq, 16.0 * ppq, 240.0, -1.0) == 16 * ppq - 240);
    CHECK (! stretchgrip::patternOn && stretchgrip::otherOn && ! stretchgrip::enabled (true) && stretchgrip::enabled (false));
}

// ---- #314: stretch markers on a Playlist clip (core/ClipWarp.h) -------------------------------------------------------
TEST (audioedit190st_stretch_marker_clip_edits)
{
    using namespace lynx;
    Song song;
    song.bpm = 128.0;
    ChannelDef ch;
    ch.instrument = InstrumentKind::audioClip;
    ch.samplePath = "loop.wav";
    song.channels.push_back (ch);
    Clip c;
    c.kind = ClipKind::audio;
    c.channel = 0;
    c.length = 8 * ppq;
    song.playlist.push_back (c);
    const double seconds = 4.0;
    // Edit stretch markers: start and end at its timing (4 s = 8.533 beats at 128 BPM), nothing moves: the stretcher's
    // ratio stays within its bypass (core/TimeStretch: |ratio - 1| < 1e-9 copies the file; a float stretchBeats is within
    // 6e-8, and a whole number of frames for a file under about 3 min)
    CHECK (clipwarp::beginEdit (song, 0, seconds));
    const auto& s = song.channels[0].sampler;
    CHECK (s.keepPitch && s.warp.size() == 2 && std::abs ((double) s.stretchBeats - seconds * 128.0 / 60.0) < 1e-5);
    CHECK (std::llround (seconds * 44100.0 * ((double) s.stretchBeats * 60.0 / 128.0 / seconds)) == (long long) (seconds * 44100.0));
    CHECK (warpedit::editableMarkers (s, seconds).size() == 2);
    // a marker at 1 s on the beat it plays (2.1333), then moved to beat 2: both sides change speed
    CHECK (clipwarp::addMarker (song, 0, 1.0, seconds) == 1);
    CHECK (clipwarp::moveMarker (song, 0, 1, 2.0, seconds));
    auto m = warpedit::editableMarkers (song.channels[0].sampler, seconds);
    CHECK (m.size() == 3 && std::abs (m[1].beats - 2.0) < 1e-6);
    const auto sp = clipwarp::speeds (m, 128.0, 1.0);
    CHECK (sp.size() == 2 && sp[0] > 1.0 && sp[1] < 1.0); // (1 s of audio in 2 beats = 0.9375 s: faster; then slower)
    // Shift + drag: the audio under the marker slides to 1.25 s, the marker stays on beat 2
    CHECK (clipwarp::slideMarker (song, 0, 1, 1.25, seconds));
    m = warpedit::editableMarkers (song.channels[0].sampler, seconds);
    CHECK (m.size() == 3 && std::abs (m[1].seconds - 1.25) < 1e-9 && std::abs (m[1].beats - 2.0) < 1e-6);
    // a flag's menu: remove it; the end marker can't be removed; Remove all: one speed again, no markers
    CHECK (clipwarp::removeMarker (song, 0, 1, seconds) && warpedit::editableMarkers (song.channels[0].sampler, seconds).size() == 2);
    CHECK (! clipwarp::removeMarker (song, 0, 1, seconds));
    CHECK (clipwarp::removeAll (song, 0) && song.channels[0].sampler.warp.empty() && song.channels[0].sampler.keepPitch);
    CHECK (! clipwarp::removeAll (song, 0));
    // a shared channel: the edited clip gets its own (the other clip keeps its timing)
    song.playlist.push_back (c);
    CHECK (clipwarp::beginEdit (song, 1, seconds) && song.playlist[1].channel != song.playlist[0].channel);
}
