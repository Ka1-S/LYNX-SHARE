// Round 190tg (0.1.33, QUEUE item 85): the disk caches' integrity check (core/CacheCheck.h). Every single flipped byte of a
// stretched copy, a decoded sample's file and a sealed text cache is found; a file cut short, an older file without the
// hash and a header of another shape are refused; the SoundFont index drops a damaged file and logs it. The end-to-end
// checks with the real SampleLibrary files are in the app (--selftest "cachecheck190tg", src/CacheCheck190tgCheck.inc).

#include <filesystem>
#include <fstream>

#include "core/CacheCheck.h"
#include "core/SoundFontIndex.h"

namespace cc190tg
{
inline std::vector<float> wave (std::size_t n, float f)
{
    std::vector<float> v (n);
    for (std::size_t i = 0; i < n; ++i)
        v[i] = 0.5f * std::sin (f * (float) i);
    return v;
}

// a whole .str file (version 2) for these channels
inline std::string strFile (const std::vector<float>& left, const std::vector<float>* right, std::int32_t channels)
{
    lynx::cachecheck::str::Info info;
    info.sampleRate = 44100.0;
    info.frames = (std::int64_t) left.size();
    info.channels = channels;
    std::string file (lynx::cachecheck::str::headerBytes, '\0');
    lynx::cachecheck::str::makeHeader (file.data(), info, left.data(), right != nullptr ? right->data() : nullptr);
    file.append (reinterpret_cast<const char*> (left.data()), left.size() * sizeof (float));
    if (channels == 2)
        file.append (reinterpret_cast<const char*> (right->data()), right->size() * sizeof (float));
    return file;
}

inline std::string pcmFile (const std::vector<float>& samples, double rate)
{
    char header[lynx::cachecheck::pcm::headerBytes];
    lynx::cachecheck::pcm::makeHeaderStart (header, rate, (std::int64_t) samples.size());
    lynx::cachecheck::Hasher h;
    h.add (header, lynx::cachecheck::pcm::hashOffset);
    h.add (samples.data(), samples.size() * sizeof (float));
    const auto value = h.value();
    std::memcpy (header + lynx::cachecheck::pcm::hashOffset, &value, 8);
    std::string file (header, sizeof (header));
    file.append (reinterpret_cast<const char*> (samples.data()), samples.size() * sizeof (float));
    return file;
}
} // namespace cc190tg

TEST (cachecheck190tg_xxh3_is_the_reference_hash_and_the_streaming_one_matches)
{
    using namespace lynx::cachecheck;
    CHECK (hash ("", 0) == 0x2D06800538D394C2ULL); // (XXH3_64bits of nothing, xxHash's own test vector)
    const auto data = cc190tg::wave (5000, 0.01f);
    const auto whole = hash (data.data(), data.size() * sizeof (float));
    for (const std::size_t cut : { (std::size_t) 0, (std::size_t) 1, (std::size_t) 63, (std::size_t) 240, (std::size_t) 4097, data.size() * 4 })
    {
        Hasher h;
        h.add (data.data(), cut);
        h.add (reinterpret_cast<const char*> (data.data()) + cut, data.size() * sizeof (float) - cut);
        CHECK (h.value() == whole);
    }
}

TEST (cachecheck190tg_a_stretched_copy_finds_every_flipped_byte_a_cut_and_the_old_format)
{
    using namespace lynx::cachecheck;
    const auto left = cc190tg::wave (300, 0.02f), right = cc190tg::wave (300, 0.037f);
    for (const std::int32_t channels : { 1, 2, str::stereoSame })
    {
        const auto file = cc190tg::strFile (left, &right, channels);
        str::Info info;
        CHECK (str::verify (file.data(), file.size(), info) == Verdict::ok);
        CHECK (info.frames == 300 && info.channels == channels && info.sampleRate == 44100.0);
        CHECK (file.size() == str::headerBytes + info.payloadBytes());
        // every byte, flipped one at a time (bit 6, as round 190sm's; and bit 0)
        int found = 0, tried = 0;
        for (std::size_t i = 0; i < file.size(); ++i)
            for (const unsigned char mask : { (unsigned char) 0x40, (unsigned char) 0x01 })
            {
                auto damaged = file;
                damaged[i] = (char) (damaged[i] ^ mask);
                ++tried;
                found += str::verify (damaged.data(), damaged.size(), info) != Verdict::ok ? 1 : 0;
            }
        CHECK (found == tried);
        // cut short, one byte longer, nothing
        CHECK (str::verify (file.data(), file.size() - 1, info) == Verdict::truncated);
        CHECK (str::verify (file.data(), file.size() - 4 * 37, info) == Verdict::truncated);
        auto longer = file + std::string (1, '\0');
        CHECK (str::verify (longer.data(), longer.size(), info) == Verdict::truncated);
        CHECK (str::verify (file.data(), 40, info) == Verdict::truncated);
        CHECK (str::verify (file.data(), 0, info) == Verdict::truncated);
        // the header read alone (the reader's first step): the size it promises against the file's
        CHECK (str::readHeader (file.data(), str::headerBytes, file.size(), info) == Verdict::ok);
        CHECK (str::readHeader (file.data(), str::headerBytes, file.size() - 4, info) == Verdict::truncated);
    }
    // version 1 (rounds 165i..190tf): 32 bytes, "LYNXSTR1", no hash
    std::string v1 (str::magicV1, 8);
    const double rate = 44100.0;
    const std::int64_t frames = (std::int64_t) left.size();
    const std::int32_t mono = 1, zero = 0;
    v1.append (reinterpret_cast<const char*> (&rate), 8);
    v1.append (reinterpret_cast<const char*> (&frames), 8);
    v1.append (reinterpret_cast<const char*> (&mono), 4);
    v1.append (reinterpret_cast<const char*> (&zero), 4);
    v1.append (reinterpret_cast<const char*> (left.data()), left.size() * sizeof (float));
    str::Info info;
    CHECK (str::verify (v1.data(), v1.size(), info) == Verdict::oldFormat);
    CHECK (str::readHeader (v1.data(), 32, v1.size(), info) == Verdict::oldFormat);
    std::string junk (200, 'x');
    CHECK (str::verify (junk.data(), junk.size(), info) == Verdict::unreadable);
}

TEST (cachecheck190tg_a_decoded_sample_file_finds_every_flipped_byte_a_cut_and_the_old_format)
{
    using namespace lynx::cachecheck;
    const auto samples = cc190tg::wave (400, 0.013f);
    const auto file = cc190tg::pcmFile (samples, 48000.0);
    CHECK (file.size() == pcm::headerBytes + samples.size() * sizeof (float));
    CHECK (pcm::verify (file.data(), file.size(), 48000.0, 400) == Verdict::ok);
    int found = 0;
    for (std::size_t i = 0; i < file.size(); ++i)
    {
        auto damaged = file;
        damaged[i] = (char) (damaged[i] ^ 0x40);
        found += pcm::verify (damaged.data(), damaged.size(), 48000.0, 400) != Verdict::ok ? 1 : 0;
    }
    CHECK (found == (int) file.size());
    // the source's rate or length changed: not this sample's file
    CHECK (pcm::verify (file.data(), file.size(), 44100.0, 400) == Verdict::mismatch);
    CHECK (pcm::verify (file.data(), file.size(), 48000.0, 399) == Verdict::mismatch);
    CHECK (pcm::verify (file.data(), file.size() - 4, 48000.0, 400) == Verdict::truncated);
    CHECK (pcm::verify (file.data(), 3, 48000.0, 400) == Verdict::truncated);
    auto v1 = file;
    std::memcpy (v1.data(), pcm::magicV1, 8);
    std::memset (v1.data() + 24, 0, 8);
    CHECK (pcm::verify (v1.data(), v1.size(), 48000.0, 400) == Verdict::oldFormat);
}

TEST (cachecheck190tg_sealed_text_finds_every_flipped_byte_and_a_cut)
{
    using namespace lynx::cachecheck;
    const std::string body = "LYNX FL plugin database cache 1\nF\tC:\\path\\Alpha.nfo\t120\t99\t1\nE\tAlpha\tVendor\nend\n";
    const auto sealed = sealText (body);
    std::string_view back;
    CHECK (unsealText (sealed, back) == Verdict::ok && back == body);
    CHECK (sealed.size() == body.size() + 39); // ("lynx-cache-check xxh3 " + 16 hex digits + "\n")
    int found = 0;
    for (std::size_t i = 0; i < sealed.size(); ++i)
    {
        auto damaged = sealed;
        damaged[i] = (char) (damaged[i] ^ 0x40);
        found += unsealText (damaged, back) != Verdict::ok ? 1 : 0;
    }
    CHECK (found == (int) sealed.size());
    // cut short (the last line gone or broken), the old format (no line), nothing
    CHECK (unsealText (std::string_view (sealed).substr (0, sealed.size() - 1), back) == Verdict::oldFormat);
    CHECK (unsealText (std::string_view (sealed).substr (0, sealed.size() - 20), back) == Verdict::oldFormat);
    CHECK (unsealText (body, back) == Verdict::oldFormat);
    CHECK (unsealText ("", back) == Verdict::oldFormat);
    // an empty body and a body without its last newline
    CHECK (unsealText (sealText (""), back) == Verdict::ok && back.empty());
    CHECK (unsealText (sealText ("a\nb"), back) == Verdict::ok && back == "a\nb\n");
}

TEST (cachecheck190tg_a_sidecar_finds_a_changed_byte_and_a_changed_size)
{
    using namespace lynx::cachecheck;
    const auto data = cc190tg::wave (1000, 0.05f);
    const auto side = sidecarText (data.data(), data.size() * sizeof (float));
    CHECK (sidecarMatches (side, data.data(), data.size() * sizeof (float)) == Verdict::ok);
    auto changed = data;
    changed[500] = std::nextafter (changed[500], 1.0f);
    CHECK (sidecarMatches (side, changed.data(), changed.size() * sizeof (float)) == Verdict::mismatch);
    CHECK (sidecarMatches (side, data.data(), (data.size() - 1) * sizeof (float)) == Verdict::truncated);
    CHECK (sidecarMatches ("", data.data(), data.size() * sizeof (float)) == Verdict::oldFormat);
}

TEST (cachecheck190tg_the_soundfont_index_drops_a_damaged_or_old_file_and_logs_it)
{
    namespace fs = std::filesystem;
    using namespace lynx;
    const auto folder = fs::temp_directory_path() / ("lynx-cc190tg-" + processTempTag());
    fs::create_directories (folder);
    const auto indexPath = (folder / "soundfont-index.txt").string();
    const auto logPath = (folder / "cache-check.log").string();
    cachecheck::setLogFile (logPath);
    std::vector<sf::IndexedFont> fonts (1);
    fonts[0].path = "/fonts/Piano.sf2";
    fonts[0].name = "Piano";
    fonts[0].size = 1234;
    fonts[0].time = 5678;
    fonts[0].presets.push_back ({ "Grand", 0, 1 });
    const auto text = sf::PresetIndex::toText (fonts);
    const auto write = [&] (const std::string& s) { std::ofstream (indexPath, std::ios::binary) << s; };

    // a sealed file is read
    write (cachecheck::sealText (text));
    {
        sf::PresetIndex index;
        const auto before = cachecheck::rebuiltCount();
        index.setCacheFile (indexPath);
        CHECK (index.fonts().size() == 1 && index.fonts()[0].presets.size() == 1 && cachecheck::rebuiltCount() == before);
    }
    // a flipped bit in a preset's program ("1" -> "q"): dropped (not read, the file gone), logged
    auto damaged = cachecheck::sealText (text);
    damaged[damaged.find ("\t0\t1\t") + 3] ^= 0x40;
    write (damaged);
    {
        sf::PresetIndex index;
        const auto before = cachecheck::rebuiltCount();
        index.setCacheFile (indexPath);
        CHECK (index.fonts().empty() && cachecheck::rebuiltCount() == before + 1 && ! fs::exists (indexPath));
        CHECK (cachecheck::lastReport().find ("soundfont-index.txt failed its check (its content hash does not match") != std::string::npos);
    }
    // an older file (before 190tg, no hash line): made again once
    write (text);
    {
        sf::PresetIndex index;
        const auto before = cachecheck::rebuiltCount();
        index.setCacheFile (indexPath);
        CHECK (index.fonts().empty() && cachecheck::rebuiltCount() == before + 1 && ! fs::exists (indexPath));
    }
    // the log file has one line per file
    std::string log;
    {
        std::ifstream in (logPath, std::ios::binary);
        log.assign (std::istreambuf_iterator<char> (in), {});
    }
    CHECK (std::count (log.begin(), log.end(), '\n') == 2 && log.find ("and was rebuilt") != std::string::npos);
    cachecheck::setLogFile ({});
    std::error_code ec;
    fs::remove_all (folder, ec);
}
