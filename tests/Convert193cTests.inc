// Round 193c (issue #548): Tools › Convert audio files..., the parts without JUCE.

#include <set>

#include "core/ConvertNames.h"
#include "core/ConvertPresets.h"
#include "core/SoundStreams.h"
#include "core/StreamResampler.h"

TEST (convert193c_names_from_the_pattern)
{
    using namespace lynx::convert;
    NameOf s;
    s.name = "Kick 01";
    s.folder = "Drums";
    s.number = 7;
    s.count = 250;
    s.format.year = 2026;
    s.format.month = 12;
    s.format.day = 26;
    s.format.format = "FLAC";
    s.format.sampleRate = 48000;
    CHECK (newName ("$name", s) == "Kick 01");
    CHECK (newName ("", s) == "Kick 01");
    CHECK (newName ("  ", s) == "Kick 01");
    CHECK (newName ("$folder - $number $NAME", s) == "Drums - 007 Kick 01");
    CHECK (newName ("$name_$date_$sampleratekhz", s) == "Kick 01_2026-12-26_48");
    CHECK (newName ("$name $format", s) == "Kick 01 FLAC");
    CHECK (newName ("$project $bpm", s) == "$project $bpm"); // (no project here: as typed)
    CHECK (newName ("a/b", s) == "a_b");
    s.name = "Cost $5 $date $name"; // a file's own "$" is no wildcard
    CHECK (newName ("$name", s) == "Cost $5 $date $name");
    CHECK (newName ("$$name", s) == "$name");
    s.name = "aux";
    CHECK (newName ("$name", s) == "_aux"); // (a name Windows can't open)
}

TEST (convert193c_a_taken_name_gets_a_number_and_stays_short_enough)
{
    using namespace lynx::convert;
    std::set<std::string> there { "Kick.wav", "Kick (2).wav" };
    const auto taken = [&there] (const std::string& n) { return there.count (n) != 0; };
    CHECK (freeName ("Kick", ".wav", taken) == "Kick (3).wav");
    CHECK (freeName ("Kick", ".flac", taken) == "Kick.flac");
    CHECK (freeName ("Kick", ".wav", taken, 5) == "Kick (5).wav");
    CHECK (freeName ("Kick", ".wav", [] (const std::string&) { return true; }).empty());

    // 100 three-byte characters: 300 bytes, cut at whole characters; the number and the extension stay
    std::string longName;
    for (int i = 0; i < 100; ++i)
        longName += "\xe3\x82\xab";
    NameOf s;
    s.name = longName;
    const auto name = newName ("$name", s);
    CHECK (name.size() == 249); // (250 bytes at most, 83 whole characters)
    const auto first = fileName (name, ".flac", 1), second = fileName (name, ".flac", 2);
    CHECK (first.size() <= longestName && second.size() <= longestName);
    CHECK (first != second);
    CHECK (second.size() > 9 && second.substr (second.size() - 9) == " (2).flac");
    CHECK ((second.size() - 9) % 3 == 0);
    // a source name as long as a file system allows stays whole
    NameOf ascii;
    ascii.name = std::string (250, 'a');
    CHECK (fileName (newName ("$name", ascii), ".flac", 1) == std::string (250, 'a') + ".flac");
}

namespace convert193c
{
inline std::vector<float> resampled (const std::vector<float>& in, int from, int to, const std::vector<int>& blocks)
{
    lynx::StreamResampler r (from, to, 1);
    std::vector<std::vector<float>> out (1);
    std::size_t at = 0, b = 0;
    while (at < in.size())
    {
        const auto n = std::min<std::size_t> ((std::size_t) blocks[b++ % blocks.size()], in.size() - at);
        const float* p = in.data() + at;
        r.push (&p, (int) n, out);
        at += n;
    }
    r.finish (out);
    return out[0];
}
inline std::vector<float> sine (double hz, int rate, int frames)
{
    std::vector<float> s ((std::size_t) frames);
    for (int i = 0; i < frames; ++i)
        s[(std::size_t) i] = (float) (0.5 * std::sin (2.0 * 3.14159265358979323846 * hz * i / rate));
    return s;
}
// the largest difference to the same sine made at the new rate, in dB of its peak, away from the ends
inline double errorDb (double hz, int from, int to)
{
    const auto out = resampled (sine (hz, from, from), from, to, { 4096 });
    const auto want = sine (hz, to, (int) out.size());
    double worst = 0.0;
    for (auto i = (std::size_t) (to / 10); i + (std::size_t) (to / 10) < out.size(); ++i)
        worst = std::max (worst, std::abs ((double) out[i] - want[i]));
    return 20.0 * std::log10 (std::max (worst, 1.0e-12) / 0.5);
}
} // namespace convert193c

TEST (convert193c_a_rate_change_in_blocks)
{
    using namespace convert193c;
    // the pitch, the level and the place of every sample stay
    for (const auto& [from, to] : { std::pair { 44100, 48000 }, { 48000, 44100 }, { 96000, 44100 }, { 44100, 96000 }, { 22050, 48000 }, { 192000, 48000 }, { 44099, 48000 } })
        for (const auto hz : { 100.0, 1000.0, 9000.0 })
            CHECK (errorDb (hz, from, to) < -95.0);
    CHECK (errorDb (20000.0, 44100, 48000) < -80.0);
    CHECK (errorDb (20000.0, 48000, 44100) < -80.0);
    // what the lower rate can't hold is gone instead of folded back
    for (const auto hz : { 22100.0, 30000.0, 40000.0 })
    {
        const auto out = resampled (sine (hz, 96000, 96000), 96000, 44100, { 4096 });
        float peak = 0.0f;
        for (std::size_t i = 4410; i + 4410 < out.size(); ++i)
            peak = std::max (peak, std::abs (out[i]));
        CHECK (peak < 0.5f * 1.0e-5f); // 100 dB
    }
    // the length, the block sizes and a level that stands still
    std::vector<float> noise (30011);
    std::uint32_t seed = 1;
    for (auto& v : noise)
        v = (float) (std::int32_t) (seed = seed * 1664525u + 1013904223u) / 2147483648.0f;
    const auto whole = resampled (noise, 44100, 48000, { 40000 });
    CHECK (whole.size() == (std::size_t) std::llround (30011.0 * 48000.0 / 44100.0));
    CHECK (resampled (noise, 44100, 48000, { 1, 7, 4096, 333 }) == whole);
    for (const auto v : resampled (std::vector<float> (5000, 0.25f), 48000, 44100, { 512 }))
        CHECK (std::abs (v - 0.25f) < 1.0e-6f);
    CHECK (resampled ({ 0.5f }, 44100, 48000, { 1 }).size() == 1);
    CHECK (resampled ({}, 44100, 48000, { 1 }).empty());
}

#include "core/AudioTags.h"

namespace convert193c
{
inline lynx::soundstream::Input bytesIn (const std::vector<std::uint8_t>& b)
{
    return { b.size(), [&b] (std::uint64_t at, void* into, std::size_t n) -> std::size_t {
                if (at >= b.size())
                    return 0;
                n = std::min<std::size_t> (n, b.size() - (std::size_t) at);
                std::copy_n (b.begin() + (std::ptrdiff_t) at, n, (std::uint8_t*) into);
                return n;
            } };
}
inline std::vector<std::uint8_t> joined (std::initializer_list<std::vector<std::uint8_t>> parts)
{
    std::vector<std::uint8_t> out;
    for (const auto& p : parts)
        out.insert (out.end(), p.begin(), p.end());
    return out;
}
inline std::vector<std::uint8_t> chars (const std::string& s) { return { s.begin(), s.end() }; }
inline bool sameText (const lynx::audiotags::Tags& a, const lynx::audiotags::Tags& b)
{
    return a.title == b.title && a.artist == b.artist && a.album == b.album && a.comment == b.comment && a.genre == b.genre && a.date == b.date && a.track == b.track;
}
inline lynx::audiotags::Tags sampleTags()
{
    lynx::audiotags::Tags t;
    t.title = "\xe3\x82\xb7\xe3\x83\xb3\xe3\x83\x90\xe3\x83\xab \xf0\x9f\xa5\x81"; // (Japanese, and a character past 16 bits)
    t.artist = "J\xc3\xb6rg";
    t.album = "Room";
    t.comment = "second take";
    t.genre = "Rock";
    t.date = "2026";
    t.track = "7";
    t.marks = { { 100, 100, "Hit" }, { 2000, 3000, "Verse" }, { 4000, 4000, "" } };
    t.loopStart = 500;
    t.loopEnd = 4500;
    t.rootKey = 57;
    return t;
}
} // namespace convert193c

TEST (convert193c_tags_markers_and_loops_go_along)
{
    using namespace lynx::audiotags;
    using namespace convert193c;
    const auto t = sampleTags();
    // WAV
    const auto wav = read (bytesIn (joined ({ chars ("RIFF....WAVE"), chars ("data"), { 4, 0, 0, 0, 1, 2, 3, 4 }, wavChunks (t, 44100) })));
    CHECK (sameText (wav, t) && wav.marks == t.marks);
    CHECK (wav.loopStart == 500 && wav.loopEnd == 4500 && wav.rootKey == 57);
    // AIFF: a region's end is a marker of its own
    const auto aiff = read (bytesIn (joined ({ chars ("FORM....AIFF"), aiffChunks (t) })));
    CHECK (sameText (aiff, t));
    CHECK (aiff.marks.size() == 4 && aiff.marks[0] == t.marks[0] && aiff.marks[1].start == 2000 && aiff.marks[2].start == 3000 && aiff.marks[3].start == 4000);
    CHECK (aiff.loopStart == 500 && aiff.loopEnd == 4500 && aiff.rootKey == 57);
    // MP3, FLAC (also behind an ID3 tag, as some programs write it)
    CHECK (sameText (read (bytesIn (joined ({ id3 (t), std::vector<std::uint8_t> (200, 0) }))), t));
    const auto block = vorbisComment (t, "LYNX SHARE");
    const auto flac = joined ({ chars ("fLaC"), { 0x84, (std::uint8_t) (block.size() >> 16), (std::uint8_t) (block.size() >> 8), (std::uint8_t) block.size() }, block });
    CHECK (sameText (read (bytesIn (flac)), t));
    CHECK (read (bytesIn (joined ({ id3 (t), flac }))).title == t.title);
    // nothing in, nothing out
    CHECK (wavChunks ({}, 44100).empty() && aiffChunks ({}).empty() && id3 ({}).empty());
    CHECK (! read (bytesIn (std::vector<std::uint8_t> (300, 0))).any());
}

TEST (convert193c_markers_move_with_the_sound)
{
    using namespace lynx::audiotags;
    auto t = convert193c::sampleTags();
    moveTo (t, 0, 44100, 88200, 10000);
    CHECK (t.marks.size() == 3 && t.marks[0].start == 200 && t.marks[1].start == 4000 && t.marks[1].end == 6000 && t.loopStart == 1000 && t.loopEnd == 9000);
    // 1000 frames cut from the start, the end at 2500: the first marker, the last one and the loop are gone, the region is cut
    t = convert193c::sampleTags();
    moveTo (t, 1000, 44100, 44100, 1500);
    CHECK (t.marks.size() == 1 && t.marks[0].start == 1000 && t.marks[0].end == 1500 && ! t.loops());
}

TEST (convert193c_damaged_tags_are_no_trouble)
{
    using namespace lynx::audiotags;
    using namespace convert193c;
    const auto t = sampleTags();
    const auto block = vorbisComment (t, "x");
    const std::vector<std::vector<std::uint8_t>> files {
        joined ({ chars ("RIFF....WAVE"), wavChunks (t, 44100) }), joined ({ chars ("FORM....AIFF"), aiffChunks (t) }), joined ({ id3 (t), std::vector<std::uint8_t> (200, 0) }),
        joined ({ chars ("fLaC"), { 0x84, 0, (std::uint8_t) (block.size() >> 8), (std::uint8_t) block.size() }, block })
    };
    std::uint32_t seed = 7;
    const auto next = [&seed] { return (seed = seed * 1664525u + 1013904223u) >> 8; };
    std::size_t seen = 0;
    for (const auto& file : files)
    {
        for (std::size_t n = 0; n < file.size(); n += 3) // cut anywhere
            seen += read (bytesIn (std::vector<std::uint8_t> (file.begin(), file.begin() + (std::ptrdiff_t) n))).marks.size();
        for (int i = 0; i < 3000; ++i) // bytes changed anywhere
        {
            auto b = file;
            for (int k = 0; k < 3; ++k)
                b[12 + next() % (b.size() - 12)] = (std::uint8_t) (next() % 4 == 0 ? 255 : next());
            auto r = read (bytesIn (b));
            moveTo (r, 10, 44100, 48000, 5000);
            for (const auto& m : r.marks)
                CHECK (m.start >= 0 && m.end >= m.start && m.end <= 5000);
        }
    }
    CHECK (seen > 0);
}

TEST (convert193c_choices_and_presets_as_text)
{
    using namespace lynx::convert;
    Settings s;
    CHECK (settingsFromText (toText (s)) == s);
    CHECK (settingsFromText ("") == s);
    s.out.format = lynx::exportopts::Format::mp3;
    s.out.mp3Kbps = 192;
    s.out.mp3Vbr = 2;
    s.out.dither = lynx::exportopts::DitherMode::none;
    s.rate = 48000;
    s.channels = 1;
    s.besideSource = false;
    s.folder = "/music/\xe3\x82\xab = 1/lunx "; // (a space at the end is part of the name)
    s.keepFolders = s.subfolders = s.details = false;
    s.name = "$folder - $name";
    s.taken = Taken::skip;
    s.level = Level::loudness;
    s.levelDb = -16.5;
    s.trimDb = -60.0;
    s.fadeMs = 20.0;
    CHECK (settingsFromText (toText (s)) == s);
    // nonsense becomes the defaults, and a bit depth the format can't hold the next one it can
    const auto odd = settingsFromText ("format=99\nbits=17\nrate=12345\nchannels=9\nlevel=7\ntrimDb=50\nfadeMs=-3\nname=\ntaken=8\n");
    CHECK (odd.bits == 0 && odd.rate == 0 && odd.channels == 2 && odd.level == Level::off && odd.trimDb == 0.0 && odd.fadeMs == 0.0 && odd.name == "$name" && odd.taken == Taken::number);
    CHECK (settingsFromText ("format=3\nbits=32\n").bits == 24);

    auto list = withPreset (withPreset (withPreset ({}, { "mp3 for the phone", s }), { "Archive", Settings {} }), { "[MP3 for the Phone]", Settings {} });
    CHECK (list.size() == 2 && list[0].name == "Archive" && list[1].name == "MP3 for the Phone" && list[1].settings == Settings {});
    list = withPreset (std::move (list), { "Phone 2", s });
    CHECK (presetsFromText (presetsToText (list)) == list);
    CHECK (withoutPreset (list, "ARCHIVE").size() == 2);
    CHECK (withPreset ({}, { "  ", s }).empty());
}

TEST (convert193c_ogg_channel_order_goes_there_and_back)
{
    for (int channels = 1; channels <= 10; ++channels)
    {
        std::set<int> seen;
        for (int c = 0; c < channels; ++c)
            seen.insert (lynx::soundstream::oggChannel (c, channels));
        CHECK ((int) seen.size() == channels && *seen.begin() == 0 && *seen.rbegin() == channels - 1);
    }
    CHECK (lynx::soundstream::oggChannel (2, 6) == 1 && lynx::soundstream::oggChannel (3, 6) == 5); // (centre second, LFE last)
}
