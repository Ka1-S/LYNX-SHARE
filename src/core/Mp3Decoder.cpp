#include "core/Mp3Decoder.h"
#include "core/SoundStreams.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wpedantic"
 #pragma GCC diagnostic ignored "-Wunused-function"
 #pragma GCC diagnostic ignored "-Wsign-compare"
 #pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
 #pragma GCC diagnostic ignored "-Wunused-parameter"
 #pragma GCC diagnostic ignored "-Wmissing-field-initializers"
 #if ! defined(__clang__)
  #pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
 #endif
#endif
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_FLOAT_OUTPUT
#define MINIMP3_NO_STDIO
#define MINIMP3_NOSKIP_APEV2 // minimp3 removes 32 bytes too many (the size already counts the footer): done below
#include "../../third_party/minimp3/minimp3_ex.h"
#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic pop
#endif

namespace lynx::mp3
{
namespace
{
bool startsWith (const std::uint8_t* p, std::size_t size, const char* magic)
{
    const auto n = std::strlen (magic);
    return size >= n && std::memcmp (p, magic, n) == 0;
}

// Every ID3v2 tag at the start (some taggers write two in a row); returns the offset of what follows.
std::size_t skipId3v2Tags (const std::uint8_t* data, std::size_t size)
{
    std::size_t pos = 0;
    while (pos < size)
    {
        const auto tag = mp3dec_skip_id3v2 (data + pos, size - pos);
        if (tag == 0)
            break;
        pos += std::min (tag, size - pos);
    }
    return pos;
}

// The end of the audio: ID3v1 (and its "TAG+" extension), APEv2 and Lyrics3 v2 tags removed, in any order.
std::size_t audioEnd (const std::uint8_t* data, std::size_t begin, std::size_t size)
{
    auto end = size;
    for (int pass = 0; pass < 3 && end > begin; ++pass)
    {
        const auto before = end;
        auto rest = end - begin;
        mp3dec_skip_id3v1 (data + begin, &rest); // ID3v1 and "TAG+" (minimp3_ex)
        end = begin + rest;
        // APEv2 footer: its size counts the items and the footer, plus a 32-byte header when flag bit 31 says there is one
        if (end - begin > 32 && std::memcmp (data + end - 32, "APETAGEX", 8) == 0)
        {
            const auto* f = data + end - 32;
            const auto le32 = [f] (int at) {
                return (std::size_t) f[at] | ((std::size_t) f[at + 1] << 8) | ((std::size_t) f[at + 2] << 16) | ((std::size_t) f[at + 3] << 24);
            };
            const auto tagBytes = le32 (12) + ((le32 (20) & (1u << 31)) != 0 ? 32u : 0u);
            if (tagBytes >= 32 && tagBytes <= end - begin)
                end -= tagBytes;
        }
        // Lyrics3 v2: "...LYRICS200" with a 6-digit size before it
        if (end - begin > 15 && std::memcmp (data + end - 9, "LYRICS200", 9) == 0)
        {
            std::size_t n = 0;
            bool digits = true;
            for (int i = 0; i < 6; ++i)
            {
                const auto c = data[end - 15 + (std::size_t) i];
                digits = digits && c >= '0' && c <= '9';
                n = n * 10 + (std::size_t) (c - '0');
            }
            if (digits && n + 15 <= end - begin)
                end -= n + 15;
        }
        if (end == before)
            break;
    }
    return end;
}

// A plausible MPEG audio header (sync, layer, bitrate and rate fields not reserved).
bool validHeader (const std::uint8_t* h)
{
    return h[0] == 0xFF && (h[1] & 0xE0) == 0xE0 && (h[1] & 0x18) != 0x08 && (h[1] & 0x06) != 0 && (h[2] & 0xF0) != 0xF0
           && (h[2] & 0x0C) != 0x0C;
}
} // namespace

bool looksLikeMp3 (const std::uint8_t* head, std::size_t size)
{
    if (head == nullptr || size < 4)
        return false;
    for (const auto* magic : { "RIFF", "RIFX", "RF64", "FORM", "fLaC", "OggS", "wvpk", "caff", "MThd" })
        if (startsWith (head, size, magic))
            return false;
    if (mp3dec_skip_id3v2 (head, size) != 0)
        return true;

    // two headers in a row within the first bytes (free-format frames: minimp3's own frame search)
    int freeFormat = 0, frameBytes = 0;
    const auto at = mp3d_find_frame (head, (int) std::min<std::size_t> (size, 1 << 20), &freeFormat, &frameBytes);
    return frameBytes > 0 && (std::size_t) at + 4 <= size && validHeader (head + at);
}

namespace
{
bool decodeImpl (const std::uint8_t* data, std::size_t size, Decoded& out, Timing timing);

// Round 190wx (W6-L-2): the samples per channel the frames from `from` on will decode to, at `hz`, from their headers
// alone (+ a margin); what follows a break in the frame chain counts at 128 kbps.
double estimateSamples (const std::uint8_t* buf, std::size_t from, std::size_t total, int hz)
{
    double samples = 4096.0;
    auto pos = from;
    while (pos + 4 <= total)
    {
        const auto* h = buf + pos;
        if (! validHeader (h) || HDR_IS_FREE_FORMAT (h))
            break;
        const auto bytes = hdr_frame_bytes (h, 0) + hdr_padding (h);
        if (bytes <= 4 || pos + (std::size_t) bytes > total)
            break;
        if ((int) hdr_sample_rate_hz (h) == hz)
            samples += (double) hdr_frame_samples (h);
        pos += (std::size_t) bytes;
    }
    if (pos < total && hz > 0)
        samples += (double) (total - pos) * 8.0 / 128000.0 * hz * 1.05;
    return samples;
}
}

bool decode (const std::uint8_t* data, std::size_t size, Decoded& out, Timing timing)
{
    // round 190wx (W6-L-2): a stream longer than the memory left is refused, not a crash (bad_alloc ended LYNX)
    try
    {
        return decodeImpl (data, size, out, timing);
    }
    catch (const std::bad_alloc&)
    {
        out = {};
        out.outOfMemory = true;
        return false;
    }
}

namespace
{
bool decodeImpl (const std::uint8_t* data, std::size_t size, Decoded& out, Timing timing)
{
    out = {};
    if (data == nullptr || size < 4)
        return false;

    const auto begin = skipId3v2Tags (data, size);
    const auto end = audioEnd (data, begin, size);
    if (end <= begin)
        return false;

    const auto* buf = data + begin;
    const auto total = end - begin;
    std::size_t pos = 0;

    // the first frame: a Xing/Info header is a silent frame that only describes the stream
    std::uint32_t taggedFrames = 0;
    int delay = 0, padding = 0;
    {
        int freeFormat = 0, frameBytes = 0;
        const auto window = (int) std::min<std::size_t> (total, 1 << 24);
        const auto at = mp3d_find_frame (buf, window, &freeFormat, &frameBytes);
        if (frameBytes <= 0)
            return false;
        if (const auto* first = buf + at; HDR_GET_LAYER (first) == 1 /* layer III */)
        {
            const auto tag = mp3dec_check_vbrtag (buf + at, frameBytes, &taggedFrames, &delay, &padding);
            if (tag != 0)
            {
                out.info.xingHeader = true;
                out.info.headerFrameSamples = hdr_frame_samples (first);
                pos = (std::size_t) at + (std::size_t) frameBytes;
            }
            if (tag > 0 && (delay > 0 || padding != 0))
                out.info.lameHeader = true;
            if (tag <= 0)
                taggedFrames = 0, delay = padding = 0;
            if (out.info.lameHeader)
                out.info.encoderDelay = delay, out.info.encoderPadding = padding;
        }
    }

    mp3dec_t dec;
    mp3dec_init (&dec);
    std::vector<float> pcm ((std::size_t) MINIMP3_MAX_SAMPLES_PER_FRAME);
    std::uint32_t audioFrames = 0;
    std::int64_t decoded = 0;

    // reserve from the stream's size and the first frame's bitrate
    bool reserved = false;

    while (pos < total)
    {
        mp3dec_frame_info_t info {};
        const auto chunk = (int) std::min<std::size_t> (total - pos, 1 << 24);
        const auto samples = mp3dec_decode_frame (&dec, buf + pos, chunk, pcm.data(), &info);
        if (info.frame_bytes <= 0)
            break;
        pos += (std::size_t) info.frame_bytes;
        if (samples <= 0)
        {
            // junk skipped (no header: hz 0), or a frame that could not be decoded. Before the first audio this is
            // the bit reservoir filling up; later a damaged frame keeps its place as silence (the rest stays in time)
            if (info.hz <= 0 || decoded == 0 || info.hz != out.info.sampleRate)
                continue;
            const auto silent = info.layer == 1 ? 384 : (info.layer == 3 && info.hz < 32000 ? 576 : 1152);
            out.left.insert (out.left.end(), (std::size_t) silent, 0.0f);
            if (out.info.channels > 1)
                out.right.insert (out.right.end(), (std::size_t) silent, 0.0f);
            decoded += silent;
            ++audioFrames;
            continue;
        }

        if (out.info.sampleRate == 0)
        {
            out.info.sampleRate = info.hz;
            out.info.channels = std::clamp (info.channels, 1, 2);
            out.info.layer = info.layer;
            out.info.firstBitrateKbps = info.bitrate_kbps;
        }
        // a frame at another sample rate (a stream glued to another one) is left out
        if (info.hz != out.info.sampleRate)
            continue;
        ++audioFrames;

        if (! reserved && info.bitrate_kbps > 0)
        {
            // round 190wx (W6-L-2, field crash 6e571509): the first frame's bitrate is no measure of a VBR stream. An
            // encoder writes silence at its lowest rate (32 kbps), so a 40-minute VBR mix that starts quietly reserved
            // 4.25 GB from it and ended LYNX in bad_alloc. The frames are counted instead (a walk over their headers,
            // no decoding: about 1 ms per 10 MB); where the walk stops (free format, damage) the rest of the file counts
            // at no less than 128 kbps. Past the estimate the vectors grow on demand.
            const auto estimate = (std::size_t) std::min (estimateSamples (buf, pos - (std::size_t) info.frame_bytes, total, info.hz), 4.0e8);
            out.left.reserve (estimate);
            if (out.info.channels > 1)
                out.right.reserve (estimate);
            reserved = true;
        }

        const auto stereoFrame = info.channels > 1;
        for (int i = 0; i < samples; ++i)
        {
            const auto l = pcm[(std::size_t) (stereoFrame ? 2 * i : i)];
            const auto r = stereoFrame ? pcm[(std::size_t) (2 * i + 1)] : l;
            if (out.info.channels > 1)
            {
                out.left.push_back (l);
                out.right.push_back (r);
            }
            else
                out.left.push_back (stereoFrame ? 0.5f * (l + r) : l);
        }
        decoded += samples;
    }

    if (decoded <= 0 || out.info.sampleRate <= 0)
    {
        out = {};
        return false;
    }

    if (timing == Timing::flStudio)
    {
        // FL: the header frame plays as a frame of silence, nothing is trimmed
        if (const auto lead = (std::size_t) out.info.headerFrameSamples; lead > 0)
        {
            out.left.insert (out.left.begin(), lead, 0.0f);
            if (! out.right.empty())
                out.right.insert (out.right.begin(), lead, 0.0f);
            out.info.leadingSilence = (int) lead;
        }
    }
    else
    {
        // gapless: the encoder's delay (with the decoder's 529) at the start; its padding at the end only when the
        // stream has the frames the header announced (a cut file keeps everything it has)
        auto first = (std::int64_t) std::max (0, delay);
        auto last = decoded;
        if (out.info.lameHeader && padding > 0 && audioFrames == taggedFrames)
            last = std::max (first, decoded - padding);
        first = std::min (first, last);
        out.info.trimmedStart = (int) first;
        out.info.trimmedEnd = (int) (decoded - last);

        auto trim = [first, last] (std::vector<float>& v) {
            if (v.empty())
                return;
            // (round 190yb: within what this channel holds)
            const auto end = std::min ((std::size_t) std::max<std::int64_t> (0, last), v.size()), start = std::min ((std::size_t) first, end);
            v.erase (v.begin() + (std::ptrdiff_t) end, v.end());
            v.erase (v.begin(), v.begin() + (std::ptrdiff_t) start);
            v.shrink_to_fit();
        };
        trim (out.left);
        trim (out.right);
    }
    out.info.frames = (std::int64_t) out.left.size();
    return out.info.frames > 0;
}
} // namespace

bool decodeReference (const std::uint8_t* data, std::size_t size, Decoded& out)
{
    out = {};
    mp3dec_t dec;
    mp3dec_file_info_t info {};
    if (data == nullptr || mp3dec_load_buf (&dec, data, size, &info, nullptr, nullptr) != 0 || info.buffer == nullptr || info.samples == 0
        || info.channels < 1)
    {
        std::free (info.buffer);
        return false;
    }
    const auto channels = (std::size_t) info.channels;
    const auto frames = info.samples / channels;
    out.info.sampleRate = info.hz;
    out.info.channels = (int) std::min<std::size_t> (channels, 2);
    out.info.layer = info.layer;
    out.left.resize (frames);
    if (channels > 1)
        out.right.resize (frames);
    for (std::size_t i = 0; i < frames; ++i)
    {
        out.left[i] = info.buffer[i * channels];
        if (channels > 1)
            out.right[i] = info.buffer[i * channels + 1];
    }
    std::free (info.buffer);
    out.info.frames = (std::int64_t) frames;
    return frames > 0;
}
} // namespace lynx::mp3

// Round 193c (issue #548): the same decoding a piece at a time (core/SoundStreams.h), for files too long to hold. The loop
// and the gapless trim are decode()'s; the file passes through a window of 256 KB (minimp3 looks ten frames ahead at
// most), and as many frames as the end's trim may take are held back until the stream's end says whether it applies.
namespace lynx::soundstream
{
namespace
{
class Mp3 final : public Stream
{
public:
    explicit Mp3 (Input i) : in (std::move (i)) {}

    bool open()
    {
        std::vector<std::uint8_t> head ((std::size_t) std::min<std::uint64_t> (in.size, 1 << 20));
        head.resize (in.read (0, head.data(), head.size()));
        if (! mp3::looksLikeMp3 (head.data(), head.size()))
            return false;
        // the ID3v2 tags (a cover picture can be larger than any buffer: by their stated sizes)
        for (std::uint64_t p = 0;;)
        {
            std::uint8_t h[10] {};
            if (in.read (p, h, 10) != 10)
                break;
            const auto tag = mp3dec_skip_id3v2 (h, 10);
            if (tag == 0)
                break;
            const auto bytes = (std::uint64_t) 10 + (((std::uint64_t) (h[6] & 0x7f) << 21) | ((h[7] & 0x7f) << 14) | ((h[8] & 0x7f) << 7) | (h[9] & 0x7f))
                               + ((h[5] & 16) != 0 ? 10u : 0u);
            p = std::min (in.size, p + bytes);
            begin = p;
        }
        // the tags at the end
        std::vector<std::uint8_t> tail ((std::size_t) std::min<std::uint64_t> (in.size - begin, 4 << 20));
        const auto tailAt = in.size - tail.size();
        if (in.read (tailAt, tail.data(), tail.size()) != tail.size())
            return false;
        end = tailAt + mp3::audioEnd (tail.data(), 0, tail.size());
        if (end <= begin)
            return false;

        at = begin;
        fill();
        int freeFormat = 0, frameBytes = 0;
        const auto first = mp3d_find_frame (window.data(), (int) window.size(), &freeFormat, &frameBytes);
        if (frameBytes <= 0)
            return false;
        if (const auto* h = window.data() + first; HDR_GET_LAYER (h) == 1 /* layer III */)
        {
            const auto tag = mp3dec_check_vbrtag (h, frameBytes, &taggedFrames, &delay, &padding);
            if (tag != 0)
                drop ((std::size_t) first + (std::size_t) frameBytes);
            lame = tag > 0 && (delay > 0 || padding != 0);
            if (tag <= 0)
                taggedFrames = 0, delay = padding = 0;
        }
        skip = std::max (0, delay);
        holdBack = lame && padding > 0 ? (std::size_t) padding : 0;
        mp3dec_init (&dec);
        pcm.resize ((std::size_t) MINIMP3_MAX_SAMPLES_PER_FRAME);
        // the first frame's sound says the rate and the channels
        while (sampleRate == 0 && step()) {}
        if (sampleRate == 0)
            return false;
        frames = taggedFrames > 0 ? std::max<std::int64_t> (1, (std::int64_t) taggedFrames * frameSamples - delay - std::max (0, padding)) : -1;
        return true;
    }

    bool read (Channels& out) override
    {
        const auto before = out[0].size();
        while (out[0].size() == before && ! over)
        {
            if (! step())
            {
                over = true;
                if (taggedFrames > 0 && audioFrames < taggedFrames)
                    damaged = true;
                // (a cut file keeps everything it has)
                const auto cut = lame && padding > 0 && audioFrames == taggedFrames ? std::min ((std::size_t) padding, held[0].size()) : 0;
                release (out, held[0].size() - cut);
            }
            else if (held[0].size() > holdBack + 4096)
                release (out, held[0].size() - holdBack);
        }
        return out[0].size() > before;
    }

private:
    // the window: at least 64 KB past the reading position while the file has them
    void fill()
    {
        const auto have = window.size();
        if (have >= 65536 || at + have >= end)
            return;
        const auto want = (std::size_t) std::min<std::uint64_t> (262144 - have, end - at - have);
        window.resize (have + want);
        window.resize (have + in.read (at + have, window.data() + have, want));
    }
    void drop (std::size_t n)
    {
        n = std::min (n, window.size() - offset);
        offset += n;
        at += n;
        if (offset >= 131072 || window.size() - offset < 65536)
        {
            window.erase (window.begin(), window.begin() + (std::ptrdiff_t) offset);
            offset = 0;
            fill();
        }
    }
    void hold (int count, const float* left, const float* right, int stride)
    {
        for (int i = 0; i < count; ++i)
        {
            held[0].push_back (left == nullptr ? 0.0f : left[i * stride]);
            if (channels > 1)
                held[1].push_back (right == nullptr ? 0.0f : right[i * stride]);
        }
    }
    // one frame of the stream; false at its end
    bool step()
    {
        const auto left = window.size() - offset;
        if (left == 0)
            return false;
        mp3dec_frame_info_t info {};
        const auto samples = mp3dec_decode_frame (&dec, window.data() + offset, (int) left, pcm.data(), &info);
        if (info.frame_bytes <= 0)
            return false;
        drop ((std::size_t) info.frame_bytes);
        if (samples <= 0)
        {
            if (info.hz <= 0 || ! started || info.hz != sampleRate)
                return true;
            damaged = true;
            hold (info.layer == 1 ? 384 : (info.layer == 3 && info.hz < 32000 ? 576 : 1152), nullptr, nullptr, 1);
            ++audioFrames;
            return true;
        }
        if (sampleRate == 0)
        {
            sampleRate = info.hz;
            channels = std::clamp (info.channels, 1, 2);
            frameSamples = samples;
            held.resize ((std::size_t) channels);
        }
        if (info.hz != sampleRate)
            return true;
        ++audioFrames;
        started = true;
        if (info.channels > 1 && channels == 1)
        {
            for (int i = 0; i < samples; ++i)
                held[0].push_back (0.5f * (pcm[(std::size_t) (2 * i)] + pcm[(std::size_t) (2 * i + 1)]));
        }
        else
            hold (samples, pcm.data(), info.channels > 1 ? pcm.data() + 1 : pcm.data(), info.channels > 1 ? 2 : 1);
        return true;
    }
    void release (Channels& out, std::size_t n)
    {
        const auto leave = (std::size_t) std::min<std::int64_t> (skip, (std::int64_t) n);
        skip -= (std::int64_t) leave;
        for (std::size_t c = 0; c < held.size(); ++c)
        {
            out[c].insert (out[c].end(), held[c].begin() + (std::ptrdiff_t) leave, held[c].begin() + (std::ptrdiff_t) n);
            held[c].erase (held[c].begin(), held[c].begin() + (std::ptrdiff_t) n);
        }
    }

    Input in;
    std::uint64_t begin = 0, end = 0;
    std::vector<std::uint8_t> window;
    std::size_t offset = 0;
    mp3dec_t dec {};
    std::vector<float> pcm;
    Channels held;
    std::uint32_t taggedFrames = 0, audioFrames = 0;
    int delay = 0, padding = 0, frameSamples = 1152;
    std::int64_t skip = 0;
    std::size_t holdBack = 0;
    bool lame = false, started = false, over = false;
};
} // namespace

std::unique_ptr<Stream> openMp3 (Input in)
{
    auto s = std::make_unique<Mp3> (std::move (in));
    if (! s->open())
        return nullptr;
    return s;
}
} // namespace lynx::soundstream
