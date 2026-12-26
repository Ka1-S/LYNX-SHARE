// Round 193c (issue #548): Tools › Convert audio files..., the parts without JUCE.

#include <set>

#include "core/ConvertNames.h"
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
