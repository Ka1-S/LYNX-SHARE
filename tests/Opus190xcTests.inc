// Round 190xc (0.1.35 "Get from a link", follow-up of 190xa): LYNX's own Opus / WebM audio reader (core/OpusDecode.h) and
// the downloader's JavaScript runtime and format order (core/Downloader.h). The files are made here: libopus' encoder
// (linked from third_party/opus) gives the packets, core/OpusDecode's test writers put them in Ogg or WebM / Matroska.
// Damaged files (cut, bytes changed, sizes that lie, memory bombs) must decode to something or nothing, never crash,
// never take long, never take more memory than the cap (CI runs the suite under ulimit -v 4 GB with a timeout).
// WebM with Vorbis (JUCE's encoder gives its packets) is --selftest "round190xc" (src/Round190xcCheck.inc).

#include <opus.h>

#include "core/Downloader.h"
#include "core/OpusDecode.h"

namespace opus190xc
{
using Bytes = std::vector<std::uint8_t>;

// Two tones (440 Hz left, 660 Hz right) with a slow swell, `seconds` at 48 kHz, interleaved
std::vector<float> tone (int channels, double seconds)
{
    const auto frames = (std::size_t) std::llround (seconds * 48000.0);
    std::vector<float> pcm (frames * (std::size_t) channels);
    for (std::size_t i = 0; i < frames; ++i)
        for (int c = 0; c < channels; ++c)
        {
            const auto t = (double) i / 48000.0;
            const auto f = c == 0 ? 440.0 : 660.0;
            pcm[i * (std::size_t) channels + (std::size_t) c] = (float) (0.4 * (0.6 + 0.4 * std::sin (2.0 * 3.14159265358979 * 0.5 * t)) * std::sin (2.0 * 3.14159265358979 * f * t));
        }
    return pcm;
}

struct Encoded
{
    std::vector<Bytes> packets;
    std::vector<int> frames;
    int preSkip = 0;
    std::size_t sourceFrames = 0;
    std::size_t paddedFrames = 0; // all packets' frames
};

// 20 ms packets; enough of them to cover the encoder's look-ahead (the decoder drops it as pre-skip)
Encoded encode (const std::vector<float>& pcm, int channels, int bitrate, bool cbr = false)
{
    Encoded e;
    int error = 0;
    auto* enc = opus_encoder_create (48000, channels, OPUS_APPLICATION_AUDIO, &error);
    if (enc == nullptr)
        return e;
    opus_encoder_ctl (enc, OPUS_SET_BITRATE (bitrate));
    if (cbr)
        opus_encoder_ctl (enc, OPUS_SET_VBR (0));
    opus_int32 lookahead = 0;
    opus_encoder_ctl (enc, OPUS_GET_LOOKAHEAD (&lookahead));
    e.preSkip = (int) lookahead;
    e.sourceFrames = pcm.size() / (std::size_t) channels;
    const auto needed = e.sourceFrames + (std::size_t) lookahead;
    std::vector<float> frame (960 * (std::size_t) channels);
    unsigned char out[4000];
    for (std::size_t at = 0; at < needed; at += 960)
    {
        for (std::size_t i = 0; i < frame.size(); ++i)
        {
            const auto src = at * (std::size_t) channels + i;
            frame[i] = src < pcm.size() ? pcm[src] : 0.0f;
        }
        const auto n = opus_encode_float (enc, frame.data(), 960, out, (opus_int32) sizeof (out));
        if (n <= 0)
            break;
        e.packets.emplace_back (out, out + n);
        e.frames.push_back (960);
        e.paddedFrames += 960;
    }
    opus_encoder_destroy (enc);
    return e;
}

// The signal-to-noise ratio of `got` (planar) against `want` (interleaved), in dB, over the frames both have
double snr (const lynx::opusdecode::Decoded& got, const std::vector<float>& want, int channels)
{
    double signal = 0.0, noise = 0.0;
    const auto frames = std::min (got.data.empty() ? 0 : got.data[0].size(), want.size() / (std::size_t) channels);
    for (std::size_t i = 2000; i < frames; ++i) // (past the codec's start-up)
        for (int c = 0; c < channels; ++c)
        {
            const double w = want[i * (std::size_t) channels + (std::size_t) c], g = got.data[(std::size_t) c][i];
            signal += w * w;
            noise += (w - g) * (w - g);
        }
    return noise > 0.0 ? 10.0 * std::log10 (signal / noise) : 200.0;
}

lynx::opusdecode::testfiles::Track webmTrack (const Encoded& e, int channels)
{
    lynx::opusdecode::testfiles::Track t;
    t.codecId = "A_OPUS";
    t.channels = channels;
    t.codecPrivate = lynx::opusdecode::testfiles::opusHead (channels, e.preSkip);
    t.codecDelayNs = (std::uint64_t) std::llround (e.preSkip * 1.0e9 / 48000.0);
    t.packets = e.packets;
    const auto extra = (std::int64_t) e.paddedFrames - e.preSkip - (std::int64_t) e.sourceFrames;
    t.lastDiscardPaddingNs = extra > 0 ? (std::int64_t) std::llround ((double) extra * 1.0e9 / 48000.0) : 0;
    return t;
}

bool decodes (const Bytes& b, lynx::opusdecode::Decoded& d, std::size_t cap = lynx::opusdecode::maxDecodedSamples)
{
    return lynx::opusdecode::decode (b.data(), b.size(), d, nullptr, cap);
}
} // namespace opus190xc

TEST (opus190xc_ogg_opus_stereo_round_trip)
{
    using namespace opus190xc;
    namespace od = lynx::opusdecode;
    const auto pcm = tone (2, 2.0);
    const auto e = encode (pcm, 2, 128000);
    CHECK (! e.packets.empty() && e.preSkip > 0);
    const auto file = od::testfiles::oggOpus (e.packets, e.frames, 2, e.preSkip, e.sourceFrames);
    CHECK (od::sniff (file.data(), file.size()) == od::Container::oggOpus);
    od::Decoded d;
    std::string why;
    CHECK (od::decode (file.data(), file.size(), d, &why));
    CHECK (d.channels == 2 && d.sampleRate == 48000 && d.codec == "opus" && d.container == "ogg");
    // the pre-skip is gone and the end trimmed to the granule: exactly the source's length, in time with it
    CHECK (d.data.size() == 2 && d.data[0].size() == e.sourceFrames && d.data[1].size() == e.sourceFrames);
    const auto quality = snr (d, pcm, 2);
    if (quality < 20.0)
        std::printf ("  Ogg Opus SNR %.1f dB\n", quality);
    CHECK (quality >= 20.0);
}

TEST (opus190xc_ogg_opus_mono_gain_and_pages)
{
    using namespace opus190xc;
    namespace od = lynx::opusdecode;
    const auto pcm = tone (1, 1.0);
    const auto e = encode (pcm, 1, 64000);
    od::Decoded plain, louder;
    CHECK (decodes (od::testfiles::oggOpus (e.packets, e.frames, 1, e.preSkip, e.sourceFrames, 0, 1), plain)); // (one packet per page)
    CHECK (plain.channels == 1 && plain.data[0].size() == e.sourceFrames);
    // the header's output gain (+6.02 dB in Q7.8) is applied
    CHECK (decodes (od::testfiles::oggOpus (e.packets, e.frames, 1, e.preSkip, e.sourceFrames, 1541), louder));
    double a = 0.0, b = 0.0;
    for (std::size_t i = 0; i < plain.data[0].size() && i < louder.data[0].size(); ++i)
    {
        a += std::abs (plain.data[0][i]);
        b += std::abs (louder.data[0][i]);
    }
    CHECK (a > 0.0 && std::abs (b / a - 2.0) < 0.05);
    // an Ogg Vorbis file is not this reader's (the "OpusHead" isn't there)
    opus190xc::Bytes vorbisLike { 'O', 'g', 'g', 'S', 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 30, 1, 'v', 'o', 'r', 'b', 'i', 's' };
    vorbisLike.resize (64, 0);
    CHECK (od::sniff (vorbisLike.data(), vorbisLike.size()) == od::Container::none);
}

TEST (opus190xc_webm_opus_layouts)
{
    using namespace opus190xc;
    namespace od = lynx::opusdecode;
    const auto pcm = tone (2, 1.5);
    const auto vbr = encode (pcm, 2, 96000), cbr = encode (pcm, 2, 96000, true);
    struct Case
    {
        const char* name;
        int lacing;
        bool unknownClusters, unknownSegment, cbr;
        const char* docType;
    };
    for (const auto& c : { Case { "plain", 0, false, false, false, "webm" }, Case { "Xiph lacing", 1, false, false, false, "webm" },
                           Case { "fixed lacing", 2, false, false, true, "webm" }, Case { "EBML lacing", 3, false, false, false, "webm" },
                           Case { "unknown-size clusters", 0, true, false, false, "webm" },
                           Case { "unknown-size segment and clusters", 3, true, true, false, "matroska" } })
    {
        const auto& e = c.cbr ? cbr : vbr;
        od::testfiles::Layout layout;
        layout.lacing = c.lacing;
        layout.unknownSizeClusters = c.unknownClusters;
        layout.unknownSizeSegment = c.unknownSegment;
        layout.docType = c.docType;
        layout.packetsPerCluster = 13;
        const auto file = od::testfiles::matroska (webmTrack (e, 2), layout);
        CHECK (od::sniff (file.data(), file.size()) == od::Container::matroska);
        const auto probe = od::probeMatroska (file.data(), file.size());
        CHECK (od::audioOnly (probe) && probe.codec == "opus" && probe.channels == 2 && probe.audioTracks == 1);
        od::Decoded d;
        std::string why;
        const auto ok = od::decode (file.data(), file.size(), d, &why);
        // codec delay off the start, discard padding off the end: the source's length exactly
        const auto exact = ok && d.channels == 2 && d.container == "matroska" && d.data[0].size() == e.sourceFrames;
        const auto quality = ok ? snr (d, pcm, 2) : 0.0;
        if (! exact || quality < 18.0)
            std::printf ("  WebM %s: ok %d (%s), %zu of %zu frames, SNR %.1f dB\n", c.name, (int) ok, why.c_str(), ok ? d.data[0].size() : (std::size_t) 0,
                         e.sourceFrames, quality);
        CHECK (exact);
        CHECK (quality >= 18.0);
    }
}

TEST (opus190xc_webm_with_video_is_not_audio_only)
{
    using namespace opus190xc;
    namespace od = lynx::opusdecode;
    const auto pcm = tone (2, 0.5);
    const auto e = encode (pcm, 2, 96000);
    od::testfiles::Layout layout;
    layout.videoTrackFirst = true;
    const auto file = od::testfiles::matroska (webmTrack (e, 2), layout);
    const auto probe = od::probeMatroska (file.data(), file.size());
    CHECK (probe.matroska && probe.tracksRead && probe.videoTracks == 1 && probe.audioTracks == 1 && probe.codec == "opus");
    CHECK (! od::audioOnly (probe)); // (LYNX reads a video's sound through its video path)
    od::Decoded d;
    CHECK (decodes (file, d) && d.data[0].size() == e.sourceFrames); // (the decoder itself takes the audio track)
    // a track list cut off by the bytes read is not trusted; another codec is no audio LYNX reads
    CHECK (! od::probeMatroska (file.data(), 120).tracksRead);
    auto aac = webmTrack (e, 2);
    aac.codecId = "A_AAC";
    const auto other = od::testfiles::matroska (aac);
    CHECK (! od::audioOnly (od::probeMatroska (other.data(), other.size())));
    CHECK (! decodes (other, d));
    // not WebM at all
    const opus190xc::Bytes wav { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E' };
    CHECK (od::sniff (wav.data(), wav.size()) == od::Container::none && ! od::probeMatroska (wav.data(), wav.size()).matroska);
    CHECK (! decodes (wav, d) && d.channels == 0 && d.data.empty());
}

TEST (opus190xc_damaged_files_never_crash_hang_or_balloon)
{
    using namespace opus190xc;
    namespace od = lynx::opusdecode;
    const auto start = std::chrono::steady_clock::now();
    const auto pcm = tone (2, 0.6);
    const auto e = encode (pcm, 2, 64000);
    od::testfiles::Layout laced;
    laced.lacing = 3;
    laced.packetsPerCluster = 7;
    od::testfiles::Layout unknown;
    unknown.unknownSizeClusters = unknown.unknownSizeSegment = true;
    const std::vector<opus190xc::Bytes> sources { od::testfiles::oggOpus (e.packets, e.frames, 2, e.preSkip, e.sourceFrames), od::testfiles::matroska (webmTrack (e, 2)),
                                       od::testfiles::matroska (webmTrack (e, 2), laced), od::testfiles::matroska (webmTrack (e, 2), unknown) };
    constexpr std::size_t cap = (std::size_t) 1 << 22; // (16 MB of floats: a small file may not ask for more here)
    std::mt19937 random (190);
    int runs = 0, decoded = 0;
    bool bounded = true, sane = true;
    const auto run = [&] (const opus190xc::Bytes& b) {
        od::Decoded d;
        const auto ok = od::decode (b.data(), b.size(), d, nullptr, cap);
        ++runs;
        if (! ok)
        {
            sane = sane && d.data.empty() && d.channels == 0;
            return;
        }
        ++decoded;
        std::size_t total = 0;
        for (const auto& ch : d.data)
        {
            total += ch.size();
            sane = sane && ch.size() == d.data[0].size();
        }
        sane = sane && d.channels >= 1 && d.channels <= od::maxChannels && (int) d.data.size() == d.channels && d.sampleRate > 0;
        bounded = bounded && total <= cap;
    };
    for (const auto& src : sources)
    {
        // cut anywhere (a download that stopped)
        for (std::size_t cut = 0; cut < src.size(); cut += std::max<std::size_t> (1, src.size() / 150))
            run (opus190xc::Bytes (src.begin(), src.begin() + (std::ptrdiff_t) cut));
        // bytes changed: one to sixteen, anywhere, and in the first 200 (headers, sizes)
        for (int k = 0; k < 400; ++k)
        {
            auto b = src;
            const int flips = 1 + (int) (random() % 16);
            for (int f = 0; f < flips; ++f)
            {
                const auto at = k % 2 == 0 ? random() % b.size() : random() % std::min<std::size_t> (200, b.size());
                b[at] = (std::uint8_t) random();
            }
            run (b);
        }
        // a run of bytes removed or repeated
        for (int k = 0; k < 60; ++k)
        {
            auto b = src;
            const std::size_t at = random() % b.size(), len = 1 + random() % 64; // (one type: macOS's mt19937 result is unsigned int)
            if (k % 2 == 0)
                b.erase (b.begin() + (std::ptrdiff_t) at, b.begin() + (std::ptrdiff_t) std::min<std::size_t> (b.size(), at + len));
            else
                b.insert (b.begin() + (std::ptrdiff_t) at, b.begin() + (std::ptrdiff_t) at, b.begin() + (std::ptrdiff_t) std::min<std::size_t> (b.size(), at + len));
            run (b);
        }
    }
    // noise with the right first bytes
    for (int k = 0; k < 200; ++k)
    {
        opus190xc::Bytes b (64 + random() % 4000);
        for (auto& v : b)
            v = (std::uint8_t) random();
        if (k % 2 == 0)
        {
            b[0] = 0x1A, b[1] = 0x45, b[2] = 0xDF, b[3] = 0xA3;
        }
        else
            std::memcpy (b.data(), "OggS", 4);
        run (b);
    }
    CHECK (sane);
    CHECK (bounded);
    CHECK (runs > 2000 && decoded > 100);
    const auto seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    if (seconds > 60.0)
        std::printf ("  damaged files took %.1f s\n", seconds);
    CHECK (seconds < 60.0);
}

TEST (opus190xc_hostile_headers_and_memory_bombs)
{
    using namespace opus190xc;
    namespace od = lynx::opusdecode;
    od::Decoded d;
    std::string why;
    // 2-byte packets of 120 ms each (two empty 60 ms frames: concealment): 200 000 of them would be 1.15 billion frames
    // of stereo; the cap stops it
    {
        od::testfiles::Track t;
        t.channels = 2;
        t.codecPrivate = od::testfiles::opusHead (2, 312);
        t.packets.assign (200000, opus190xc::Bytes { (std::uint8_t) ((3 << 3) | 0x04 | 3), 2 });
        od::testfiles::Layout layout;
        layout.lacing = 1;
        layout.packetsPerCluster = 5000;
        const auto file = od::testfiles::matroska (t, layout);
        CHECK (file.size() < 2000000);
        constexpr std::size_t cap = (std::size_t) 1 << 24;
        const auto t0 = std::chrono::steady_clock::now();
        CHECK (! od::decode (file.data(), file.size(), d, &why, cap) && d.data.empty());
        CHECK (why.find ("longer") != std::string::npos);
        CHECK (std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() < 20.0);
        // the same as Ogg
        std::vector<int> frames (t.packets.size(), 5760);
        const auto ogg = od::testfiles::oggOpus (t.packets, frames, 2, 312, (std::uint64_t) 5760 * t.packets.size());
        why.clear();
        CHECK (! od::decode (ogg.data(), ogg.size(), d, &why, cap) && why.find ("longer") != std::string::npos);
    }
    // more than 8 channels, mapping family 1 out of range, an unknown header version: refused
    {
        auto head = od::testfiles::opusHead (2, 312);
        auto many = head;
        many[9] = 200;
        many[18] = 255;
        many.push_back (200);
        many.push_back (0);
        many.resize (many.size() + 200, 0);
        auto bad = head;
        bad[9] = 3;
        bad[18] = 1;
        bad.push_back (1);
        bad.push_back (1);
        for (auto v : { 0, 1, 7 })
            bad.push_back ((std::uint8_t) v); // (7: no such stream)
        auto version = head;
        version[8] = 0x10;
        for (const auto& h : { many, bad, version })
        {
            od::testfiles::Track t;
            t.codecPrivate = h;
            t.packets.assign (10, opus190xc::Bytes { 0xFC, 0xFF, 0xFE });
            const auto file = od::testfiles::matroska (t);
            CHECK (! od::decode (file.data(), file.size(), d) && d.data.empty());
        }
    }
    // sizes that lie: a cluster and a block claiming far more than the file holds, and a lacing count of 256 tiny frames
    {
        const auto pcm = tone (1, 0.3);
        const auto e = encode (pcm, 1, 48000);
        auto file = od::testfiles::matroska (webmTrack (e, 1));
        // (the first cluster's size: after its ID, an 8-byte size of 2^56 - 2)
        for (std::size_t i = 0; i + 4 < file.size(); ++i)
            if (file[i] == 0x1F && file[i + 1] == 0x43 && file[i + 2] == 0xB6 && file[i + 3] == 0x75)
            {
                opus190xc::Bytes lie { 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFE };
                file.insert (file.begin() + (std::ptrdiff_t) i + 4, lie.begin(), lie.end());
                file.erase (file.begin() + (std::ptrdiff_t) i + 12); // (the old one-byte size... whatever it was, the rest shifts)
                break;
            }
        CHECK (od::decode (file.data(), file.size(), d) || d.data.empty());
        od::testfiles::Track t;
        t.channels = 1;
        t.codecPrivate = od::testfiles::opusHead (1, 312);
        opus190xc::Bytes laced { 0x81, 0, 0, 0x06, 255 }; // (track 1, fixed lacing, 256 frames of what is left)
        laced.resize (laced.size() + 256, 0xF8);
        t.packets = { laced };
        const auto lacedFile = od::testfiles::matroska (t);
        CHECK (od::decode (lacedFile.data(), lacedFile.size(), d) || d.data.empty());
    }
}

TEST (downloader190xc_format_order_and_javascript_runtime)
{
    namespace dl = lynx::downloader;
    // Opus and Vorbis (WebM / Ogg) right after lossless, on every OS; never Opus or Vorbis in MPEG-4
    for (const auto m4a : { false, true })
    {
        const auto f = dl::formatSelector (m4a);
        CHECK (f.find ("flac") < f.find ("acodec=opus"));
        CHECK (f.find ("acodec=opus") < f.find ("acodec=vorbis"));
        CHECK (f.find ("acodec=vorbis") < f.find ("ext=mp3"));
        CHECK (f.find ("acodec=vorbis") < f.find ("ext=m4a"));
        CHECK (f.find ("[acodec=opus][ext!=mp4][ext!=m4a]") != std::string::npos);
        CHECK (f.size() > 15 && f.compare (f.size() - 15, 15, "/bestaudio/best") == 0);
    }
    CHECK (dl::formatSelector (false).find ("ext=mp3") < dl::formatSelector (false).find ("ext=m4a"));
    CHECK (dl::formatSelector (true).find ("ext=m4a") < dl::formatSelector (true).find ("ext=mp3"));
    // (round 191d, B46) a WebM with an unnamed codec (Commons "unknown") right after Opus / Vorbis, before any transcode
    for (const auto m4a : { false, true })
    {
        const auto f = dl::formatSelector (m4a);
        CHECK (f.find ("bestaudio[ext=webm]") != std::string::npos);
        CHECK (f.find ("acodec=vorbis") < f.find ("[ext=webm]"));
        CHECK (f.find ("[ext=webm]") < f.find ("ext=mp3"));
        CHECK (f.find ("[ext=webm]") < f.find ("ext=m4a"));
    }
    // the runtime handed over by path, before "--"; the link still last
    const std::string link = "https://example.org/a";
    const auto args = dl::downloadArguments (link, "/tmp/w", false, dl::maxFileBytes, "/home/u/.local/share/LYNX/tools/deno");
    const auto at = std::find (args.begin(), args.end(), "--js-runtimes");
    CHECK (at != args.end() && at + 1 != args.end() && *(at + 1) == "deno:/home/u/.local/share/LYNX/tools/deno");
    CHECK (args.back() == link && args[args.size() - 2] == "--" && at < args.end() - 2);
    const auto none = dl::downloadArguments (link, "/tmp/w", false, dl::maxFileBytes);
    CHECK (std::find (none.begin(), none.end(), "--js-runtimes") == none.end());
    // its release files
    CHECK (dl::jsRuntimeAssetFor ("windows", "x86_64") == "deno-x86_64-pc-windows-msvc.zip");
    CHECK (dl::jsRuntimeAssetFor ("windows", "arm64") == "deno-aarch64-pc-windows-msvc.zip");
    CHECK (dl::jsRuntimeAssetFor ("macos", "arm64") == "deno-aarch64-apple-darwin.zip");
    CHECK (dl::jsRuntimeAssetFor ("macos", "x86_64") == "deno-x86_64-apple-darwin.zip");
    CHECK (dl::jsRuntimeAssetFor ("linux", "x86_64") == "deno-x86_64-unknown-linux-gnu.zip");
    CHECK (dl::jsRuntimeAssetFor ("linux", "aarch64") == "deno-aarch64-unknown-linux-gnu.zip");
    CHECK (dl::jsRuntimeAssetFor ("linux", "riscv64").empty() && dl::jsRuntimeAssetFor ("freebsd", "x86_64").empty());
    CHECK (dl::jsRuntimeSumsAsset ("deno-x86_64-unknown-linux-gnu.zip") == "deno-x86_64-unknown-linux-gnu.zip.sha256sum");
    CHECK (dl::jsRuntimeFileName ("windows") == "deno.exe" && dl::jsRuntimeFileName ("linux") == "deno");
    // its checksum files: sha256sum's form (Linux, macOS) and PowerShell's (Windows), as in Deno's release
    const std::string hex = "e890975bc2549807bbcc0b584ffafda72cc7c93349dd99c80483dd784f6c4609";
    CHECK (dl::checksumInText (hex + "  deno-x86_64-unknown-linux-gnu.zip\n") == hex);
    CHECK (dl::checksumInText ("\r\nAlgorithm : SHA256\r\nHash      : CBA84B26E0DF5AE7F74FC66B86A95B866872A86292EBD84FA1E959927EDD93BF\r\nPath      : C:\\a\\deno\\deno.zip\r\n")
           == "cba84b26e0df5ae7f74fc66b86a95b866872a86292ebd84fa1e959927edd93bf");
    CHECK (dl::checksumInText ("no hash here").empty());
    CHECK (dl::checksumInText (hex + "0  x").empty()); // (65 digits is no SHA-256)
    CHECK (dl::sha256FromDigest ("sha256:" + hex) == hex);
    CHECK (dl::sha256FromDigest ("SHA256:" + std::string (64, 'A')) == std::string (64, 'a'));
    CHECK (dl::sha256FromDigest ("sha1:" + hex).empty() && dl::sha256FromDigest ("").empty() && dl::sha256FromDigest ("sha256:xyz").empty());
    CHECK (dl::jsRuntimeVersionFromOutput ("deno 2.9.8 (stable, release, x86_64-unknown-linux-gnu)\nv8 14.0\n") == "2.9.8");
    CHECK (dl::jsRuntimeVersionFromOutput ("node v22\n").empty() && dl::jsRuntimeVersionFromOutput ("").empty());
    // what the downloader says
    CHECK (dl::needsJsRuntime ("[site] x: Downloading webpage\nWARNING: [site] No supported JavaScript runtime could be found. Only deno is enabled by default\n"));
    CHECK (dl::needsJsRuntime ("WARNING: [site] x: Signature solving failed: Some formats may be missing. Ensure you have a supported JavaScript runtime and challenge solver"));
    CHECK (! dl::needsJsRuntime ("[info] A title about a JavaScript runtime\nERROR: something else\n"));
    CHECK (dl::refusedJsRuntimeOption ("Usage: yt-dlp [OPTIONS] URL\n\nyt-dlp: error: no such option: --js-runtimes\n"));
    CHECK (! dl::refusedJsRuntimeOption ("ERROR: no such file"));
    CHECK (dl::classifyError ("ERROR: x") != dl::ErrorKind::jsRuntime); // (the app decides that one: it knows whether it has a runtime)
    // its settings and the daily rule (the same switch as the downloader's)
    dl::Settings s;
    s.jsInstalledTag = "v2.9.8";
    s.jsLastCheckMs = 1000;
    const auto back = dl::parseSettings (dl::formatSettings (s));
    CHECK (back.jsInstalledTag == "v2.9.8" && back.jsLastCheckMs == 1000);
    CHECK (dl::parseSettings ("consent=1\n").jsInstalledTag.empty()); // (a 190xa file)
    const auto day = dl::checkIntervalMs;
    CHECK (dl::jsRuntimeUpdateDue (s, true, 1000 + day));
    CHECK (! dl::jsRuntimeUpdateDue (s, true, 1000 + day - 1));
    CHECK (! dl::jsRuntimeUpdateDue (s, false, 1000 + day));
    s.autoUpdate = false;
    CHECK (! dl::jsRuntimeUpdateDue (s, true, 1000 + day));
    CHECK (dl::isNewer ("v2.9.9", "v2.9.8") && ! dl::isNewer ("v2.9.8", "v2.9.8") && dl::isNewer ("v2.10.0", "v2.9.8"));
}
