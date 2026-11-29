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
