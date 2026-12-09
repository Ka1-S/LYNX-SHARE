#include "core/OpusDecode.h"

// Round 190xc: see core/OpusDecode.h.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

#include <ogg/ogg.h>
#include <opus_multistream.h>
#include <vorbis/codec.h>

namespace lynx::opusdecode
{
namespace
{
bool fail (std::string* why, const char* text)
{
    if (why != nullptr && why->empty())
        *why = text;
    return false;
}

std::uint16_t le16 (const std::uint8_t* p) { return (std::uint16_t) (p[0] | (p[1] << 8)); }

// --- the output ----------------------------------------------------------------------------------------------------------
// Collects decoded audio: the first `skip` frames are dropped (pre-skip / codec delay), the total is capped.
struct Sink
{
    Decoded& out;
    std::size_t maxSamples;
    std::uint64_t skip = 0;
    std::uint64_t produced = 0; // frames the decoder gave, skipped ones included
    bool overflow = false;

    Sink (Decoded& o, std::size_t m) : out (o), maxSamples (m) {}

    // interleaved `frames` x out.channels; `trimEnd` frames at the end are dropped (discard padding)
    void add (const float* pcm, std::size_t frames, std::size_t trimEnd = 0)
    {
        if (overflow || frames == 0)
            return;
        produced += frames;
        frames -= std::min (frames, trimEnd);
        std::size_t from = 0;
        if (skip > 0)
        {
            from = (std::size_t) std::min<std::uint64_t> (skip, frames);
            skip -= from;
        }
        if (from >= frames)
            return;
        const auto channels = (std::size_t) out.channels;
        const auto have = out.data.empty() ? 0 : out.data[0].size();
        if ((have + (frames - from)) * channels > maxSamples)
        {
            overflow = true;
            return;
        }
        for (std::size_t c = 0; c < channels; ++c)
        {
            auto& d = out.data[c];
            for (auto i = from; i < frames; ++i)
                d.push_back (pcm[i * channels + c]);
        }
    }
    // planar input (libvorbis)
    void addPlanar (float** pcm, std::size_t frames)
    {
        if (overflow || frames == 0)
            return;
        produced += frames;
        std::size_t from = 0;
        if (skip > 0)
        {
            from = (std::size_t) std::min<std::uint64_t> (skip, frames);
            skip -= from;
        }
        const auto channels = (std::size_t) out.channels;
        const auto have = out.data.empty() ? 0 : out.data[0].size();
        if ((have + (frames - from)) * channels > maxSamples)
        {
            overflow = true;
            return;
        }
        for (std::size_t c = 0; c < channels; ++c)
            out.data[c].insert (out.data[c].end(), pcm[c] + from, pcm[c] + frames);
    }
    std::size_t frames() const { return out.data.empty() ? 0 : out.data[0].size(); }
    void trimTo (std::size_t frames)
    {
        for (auto& d : out.data)
            if (d.size() > frames)
                d.resize (frames);
    }
};

// --- Opus ----------------------------------------------------------------------------------------------------------------
struct OpusHead
{
    int channels = 0, preSkip = 0, gain = 0, streams = 0, coupled = 0;
    unsigned char mapping[256] {};
};

// RFC 7845 §5.1; at most maxChannels channels
bool parseOpusHead (const std::uint8_t* p, std::size_t n, OpusHead& h, std::string* why)
{
    if (n < 19 || std::memcmp (p, "OpusHead", 8) != 0)
        return fail (why, "no Opus header");
    if ((p[8] & 0xF0) != 0)
        return fail (why, "an Opus header of an unknown version");
    h.channels = p[9];
    h.preSkip = le16 (p + 10);
    h.gain = (std::int16_t) le16 (p + 16);
    const auto family = p[18];
    if (h.channels < 1)
        return fail (why, "an Opus stream without channels");
    if (h.channels > maxChannels)
        return fail (why, "an Opus stream with more than 8 channels");
    if (family == 0)
    {
        if (h.channels > 2)
            return fail (why, "a damaged Opus header");
        h.streams = 1;
        h.coupled = h.channels - 1;
        h.mapping[0] = 0;
        h.mapping[1] = 1;
        return true;
    }
    if (n < 21 + (std::size_t) h.channels)
        return fail (why, "a damaged Opus header");
    h.streams = p[19];
    h.coupled = p[20];
    if (h.streams < 1 || h.coupled > h.streams || h.streams + h.coupled > 255)
        return fail (why, "a damaged Opus header");
    for (int c = 0; c < h.channels; ++c)
    {
        h.mapping[c] = p[21 + c];
        if (h.mapping[c] != 255 && h.mapping[c] >= h.streams + h.coupled)
            return fail (why, "a damaged Opus header");
    }
    return true;
}

struct OpusDec
{
    OpusMSDecoder* dec = nullptr;
    std::vector<float> pcm;
    int channels = 0;

    bool open (const OpusHead& h, std::string* why)
    {
        int error = 0;
        dec = opus_multistream_decoder_create (48000, h.channels, h.streams, h.coupled, h.mapping, &error);
        if (dec == nullptr || error != OPUS_OK)
            return fail (why, "the Opus decoder refused the stream's header");
        if (h.gain != 0)
            opus_multistream_decoder_ctl (dec, OPUS_SET_GAIN (h.gain));
        channels = h.channels;
        pcm.assign ((std::size_t) 5760 * (std::size_t) channels, 0.0f); // 120 ms at 48 kHz, the longest packet
        return true;
    }
    ~OpusDec()
    {
        if (dec != nullptr)
            opus_multistream_decoder_destroy (dec);
    }
    // frames decoded, 0 for a packet that does not decode (skipped)
    std::size_t decode (const std::uint8_t* p, std::size_t n)
    {
        if (n == 0 || n > 1275 * 48 * 255) // (an empty packet would ask for concealment: nothing was lost in a file)
            return 0;
        const auto got = opus_multistream_decode_float (dec, p, (opus_int32) n, pcm.data(), 5760, 0);
        return got > 0 ? (std::size_t) got : 0;
    }
};

// --- Vorbis (Matroska) -----------------------------------------------------------------------------------------------------
struct VorbisDec
{
    vorbis_info info {};
    vorbis_comment comment {};
    vorbis_dsp_state dsp {};
    vorbis_block block {};
    bool synthesis = false;
    long packetNo = 0;

    VorbisDec()
    {
        vorbis_info_init (&info);
        vorbis_comment_init (&comment);
    }
    ~VorbisDec()
    {
        if (synthesis)
        {
            vorbis_block_clear (&block);
            vorbis_dsp_clear (&dsp);
        }
        vorbis_comment_clear (&comment);
        vorbis_info_clear (&info);
    }
    VorbisDec (const VorbisDec&) = delete;
    VorbisDec& operator= (const VorbisDec&) = delete;

    ogg_packet packet (const std::uint8_t* p, std::size_t n)
    {
        ogg_packet op {};
        op.packet = const_cast<unsigned char*> (p);
        op.bytes = (long) n;
        op.b_o_s = packetNo == 0 ? 1 : 0;
        op.granulepos = -1;
        op.packetno = packetNo++;
        return op;
    }

    // CodecPrivate: the three headers, Xiph-laced (a count byte, then the first two sizes)
    bool open (const std::uint8_t* p, std::size_t n, std::string* why)
    {
        if (n < 3 || p[0] != 2)
            return fail (why, "damaged Vorbis headers");
        std::size_t pos = 1, sizes[3] {};
        for (int i = 0; i < 2; ++i)
        {
            std::size_t s = 0;
            for (;;)
            {
                if (pos >= n)
                    return fail (why, "damaged Vorbis headers");
                const auto v = p[pos++];
                s += v;
                if (v != 255)
                    break;
            }
            sizes[i] = s;
        }
        if (sizes[0] + sizes[1] > n - pos)
            return fail (why, "damaged Vorbis headers");
        sizes[2] = n - pos - sizes[0] - sizes[1];
        for (int i = 0; i < 3; ++i)
        {
            auto op = packet (p + pos, sizes[i]);
            if (vorbis_synthesis_headerin (&info, &comment, &op) != 0)
                return fail (why, "damaged Vorbis headers");
            pos += sizes[i];
        }
        if (info.channels < 1 || info.channels > maxChannels || info.rate <= 0)
            return fail (why, "a Vorbis stream with more than 8 channels");
        if (vorbis_synthesis_init (&dsp, &info) != 0)
            return fail (why, "damaged Vorbis headers");
        vorbis_block_init (&dsp, &block);
        synthesis = true;
        return true;
    }

    void decode (const std::uint8_t* p, std::size_t n, Sink& sink)
    {
        auto op = packet (p, n);
        if (vorbis_synthesis (&block, &op) == 0)
            vorbis_synthesis_blockin (&dsp, &block);
        float** pcm = nullptr;
        for (int got; (got = vorbis_synthesis_pcmout (&dsp, &pcm)) > 0;)
        {
            sink.addPlanar (pcm, (std::size_t) got);
            vorbis_synthesis_read (&dsp, got);
        }
    }
};

// --- Ogg Opus ------------------------------------------------------------------------------------------------------------
bool decodeOggOpus (const std::uint8_t* bytes, std::size_t size, Decoded& out, std::string* why, std::size_t maxSamples)
{
    ogg_sync_state sync {};
    ogg_sync_init (&sync);
    struct SyncClear
    {
        ogg_sync_state& s;
        ~SyncClear() { ogg_sync_clear (&s); }
    } syncClear { sync };
    std::size_t fed = 0;
    const auto nextPage = [&] (ogg_page& page) {
        for (;;)
        {
            const auto r = ogg_sync_pageout (&sync, &page);
            if (r > 0)
                return true;
            if (r < 0)
                continue; // (bytes that are not a page: skipped)
            if (fed >= size)
                return false;
            const auto n = std::min<std::size_t> (65536, size - fed);
            auto* buffer = ogg_sync_buffer (&sync, (long) n);
            if (buffer == nullptr)
                return false;
            std::memcpy (buffer, bytes + fed, n);
            fed += n;
            ogg_sync_wrote (&sync, (long) n);
        }
    };

    // the first beginning-of-stream page whose packet is an Opus header (other streams before it are skipped)
    ogg_page page {};
    int serial = -1;
    for (int pages = 0; pages < 64 && nextPage (page); ++pages)
        if (ogg_page_bos (&page) && page.body_len >= 8 && std::memcmp (page.body, "OpusHead", 8) == 0)
        {
            serial = ogg_page_serialno (&page);
            break;
        }
    if (serial == -1)
        return fail (why, "no Opus stream");

    ogg_stream_state stream {};
    ogg_stream_init (&stream, serial);
    struct StreamClear
    {
        ogg_stream_state& s;
        ~StreamClear() { ogg_stream_clear (&s); }
    } streamClear { stream };
    ogg_stream_pagein (&stream, &page);
    ogg_packet packet {};
    if (ogg_stream_packetout (&stream, &packet) != 1)
        return fail (why, "no Opus header");
    OpusHead head;
    if (! parseOpusHead (packet.packet, (std::size_t) packet.bytes, head, why))
        return false;
    OpusDec dec;
    if (! dec.open (head, why))
        return false;
    out.channels = head.channels;
    out.sampleRate = 48000;
    out.codec = "opus";
    out.container = "ogg";
    out.data.assign ((std::size_t) head.channels, {});
    Sink sink (out, maxSamples);
    sink.skip = (std::uint64_t) head.preSkip;

    // packets: the comment header first (skipped), then audio; the end-of-stream packet's granule position is the
    // stream's length (pre-skip included)
    bool tagsSeen = false, ended = false;
    std::int64_t endGranule = -1;
    while (! ended && ! sink.overflow)
    {
        const auto r = ogg_stream_packetout (&stream, &packet);
        if (r == 0)
        {
            if (! nextPage (page))
                break;
            ogg_stream_pagein (&stream, &page); // (refused for another stream's page)
            continue;
        }
        if (r < 0)
            continue; // (a hole: lost pages)
        if (! tagsSeen)
        {
            tagsSeen = true;
            if (packet.bytes >= 8 && std::memcmp (packet.packet, "OpusTags", 8) == 0)
                continue;
        }
        if (packet.bytes >= 8 && std::memcmp (packet.packet, "OpusHead", 8) == 0)
            break; // (a chained stream: only the first one)
        const auto frames = dec.decode (packet.packet, (std::size_t) packet.bytes);
        sink.add (dec.pcm.data(), frames);
        if (packet.e_o_s)
        {
            ended = true;
            endGranule = packet.granulepos;
        }
    }
    if (sink.overflow)
        return fail (why, "longer than LYNX reads in one sample (about 90 minutes of stereo)");
    if (endGranule >= 0 && (std::uint64_t) endGranule >= (std::uint64_t) head.preSkip && (std::uint64_t) endGranule < sink.produced)
        sink.trimTo ((std::size_t) ((std::uint64_t) endGranule - (std::uint64_t) head.preSkip));
    if (sink.frames() == 0)
        return fail (why, "no Opus audio");
    return true;
}

// --- EBML / Matroska ---------------------------------------------------------------------------------------------------------
namespace ids
{
constexpr std::uint32_t ebml = 0x1A45DFA3, docType = 0x4282, segment = 0x18538067, seekHead = 0x114D9B74, info = 0x1549A966,
                        tracks = 0x1654AE6B, trackEntry = 0xAE, trackNumber = 0xD7, trackType = 0x83, codecId = 0x86,
                        codecPrivate = 0x63A2, codecDelay = 0x56AA, audio = 0xE1, samplingFrequency = 0xB5, channels = 0x9F,
                        contentEncodings = 0x6D80, cluster = 0x1F43B675, simpleBlock = 0xA3, blockGroup = 0xA0, block = 0xA1,
                        discardPadding = 0x75A2, cues = 0x1C53BB6B, tags = 0x1254C367, chapters = 0x1043A770,
                        attachments = 0x1941A469;
}

struct Element
{
    std::uint32_t id = 0;
    std::size_t start = 0, end = 0; // the data
    bool unknownSize = false;
    bool cut = false; // the size says more than the bytes there are
};

// One element header at `pos` (inside `limit`); its data's end is cut to `limit` (a cut file). False when no element
// header fits there.
bool readElement (const std::uint8_t* b, std::size_t limit, std::size_t& pos, Element& e)
{
    if (pos >= limit)
        return false;
    const auto first = b[pos];
    const int idLength = (first & 0x80) ? 1 : (first & 0x40) ? 2 : (first & 0x20) ? 3 : (first & 0x10) ? 4 : 0;
    if (idLength == 0 || pos + (std::size_t) idLength >= limit)
        return false;
    std::uint32_t id = 0;
    for (int i = 0; i < idLength; ++i)
        id = (id << 8) | b[pos + (std::size_t) i];
    auto p = pos + (std::size_t) idLength;
    const auto s = b[p];
    if (s == 0)
        return false;
    int sizeLength = 1;
    while (! (s & (0x80 >> (sizeLength - 1))))
        ++sizeLength;
    if (p + (std::size_t) sizeLength > limit)
        return false;
    std::uint64_t size = s & (0xFF >> sizeLength);
    bool allOnes = size == (std::uint64_t) (0xFF >> sizeLength);
    for (int i = 1; i < sizeLength; ++i)
    {
        size = (size << 8) | b[p + (std::size_t) i];
        allOnes = allOnes && b[p + (std::size_t) i] == 0xFF;
    }
    p += (std::size_t) sizeLength;
    e.id = id;
    e.start = p;
    e.unknownSize = allOnes;
    e.cut = ! allOnes && size > (std::uint64_t) (limit - p);
    e.end = allOnes || e.cut ? limit : p + (std::size_t) size;
    pos = e.end;
    return true;
}

std::uint64_t readUnsigned (const std::uint8_t* b, const Element& e)
{
    std::uint64_t v = 0;
    for (auto i = e.start; i < e.end && i < e.start + 8; ++i)
        v = (v << 8) | b[i];
    return v;
}

std::int64_t readSigned (const std::uint8_t* b, const Element& e)
{
    const auto n = std::min<std::size_t> (8, e.end - e.start);
    if (n == 0)
        return 0;
    auto v = (std::uint64_t) readUnsigned (b, e);
    if (n < 8 && (b[e.start] & 0x80))
        v |= ~std::uint64_t { 0 } << (8 * n);
    return (std::int64_t) v;
}

double readFloat (const std::uint8_t* b, const Element& e)
{
    const auto n = e.end - e.start;
    const auto bits = readUnsigned (b, e);
    if (n == 4)
    {
        const auto u = (std::uint32_t) bits;
        float f;
        std::memcpy (&f, &u, 4);
        return f;
    }
    if (n == 8)
    {
        double d;
        std::memcpy (&d, &bits, 8);
        return d;
    }
    return 0.0;
}

struct Track
{
    std::uint64_t number = 0;
    int type = 0;
    std::string codecId;
    std::size_t privateStart = 0, privateEnd = 0;
    std::uint64_t codecDelayNs = 0;
    int channels = 1;
    double rate = 8000.0;
    bool encoded = false;
};

Track readTrack (const std::uint8_t* b, const Element& entry)
{
    Track t;
    Element e;
    for (auto pos = entry.start; readElement (b, entry.end, pos, e);)
    {
        switch (e.id)
        {
            case ids::trackNumber: t.number = readUnsigned (b, e); break;
            case ids::trackType: t.type = (int) readUnsigned (b, e); break;
            case ids::codecId: t.codecId.assign ((const char*) b + e.start, e.end - e.start); break;
            case ids::codecPrivate: t.privateStart = e.start; t.privateEnd = e.end; break;
            case ids::codecDelay: t.codecDelayNs = readUnsigned (b, e); break;
            case ids::contentEncodings: t.encoded = true; break;
            case ids::audio:
            {
                Element a;
                for (auto p = e.start; readElement (b, e.end, p, a);)
                    if (a.id == ids::samplingFrequency)
                        t.rate = readFloat (b, a);
                    else if (a.id == ids::channels)
                        t.channels = (int) std::min<std::uint64_t> (readUnsigned (b, a), 255);
                break;
            }
            default: break;
        }
        if (e.unknownSize)
            break;
    }
    while (! t.codecId.empty() && t.codecId.back() == '\0')
        t.codecId.pop_back();
    return t;
}

const char* codecOf (const Track& t)
{
    if (t.type != 2 || t.encoded)
        return nullptr;
    if (t.codecId == "A_OPUS")
        return "opus";
    if (t.codecId == "A_VORBIS")
        return "vorbis";
    return nullptr;
}

bool isLevelOne (std::uint32_t id)
{
    return id == ids::cluster || id == ids::cues || id == ids::tags || id == ids::chapters || id == ids::attachments || id == ids::seekHead
           || id == ids::info || id == ids::tracks;
}

// The EBML header and the segment's data range; false when the bytes are not WebM / Matroska
bool openSegment (const std::uint8_t* b, std::size_t size, Element& segment)
{
    std::size_t pos = 0;
    Element e;
    if (! readElement (b, size, pos, e) || e.id != ids::ebml || e.unknownSize)
        return false;
    Element d;
    for (auto p = e.start; readElement (b, e.end, p, d);)
        if (d.id == ids::docType)
        {
            const std::string type ((const char*) b + d.start, d.end - d.start);
            if (type.rfind ("webm", 0) != 0 && type.rfind ("matroska", 0) != 0)
                return false;
        }
    // (Void or other top-level elements may come before the segment)
    for (int i = 0; i < 16 && readElement (b, size, pos, e); ++i)
        if (e.id == ids::segment)
        {
            segment = e;
            return true;
        }
    return false;
}

struct MatroskaDecoder
{
    const std::uint8_t* b;
    std::size_t size;
    Decoded& out;
    std::string* why;
    Track track;
    const char* codec = nullptr;
    std::unique_ptr<OpusDec> opus;
    std::unique_ptr<VorbisDec> vorbis;
    std::unique_ptr<Sink> sink;
    std::size_t maxSamples;

    bool start()
    {
        const auto* priv = b + track.privateStart;
        const auto privSize = track.privateEnd - track.privateStart;
        if (std::strcmp (codec, "opus") == 0)
        {
            OpusHead head;
            if (! parseOpusHead (priv, privSize, head, why))
                return false;
            opus = std::make_unique<OpusDec>();
            if (! opus->open (head, why))
                return false;
            out.channels = head.channels;
            out.sampleRate = 48000;
            sink = std::make_unique<Sink> (out, maxSamples);
            out.data.assign ((std::size_t) out.channels, {});
            // the codec delay (ns) is the pre-skip; without it, the header's
            sink->skip = track.codecDelayNs > 0 ? (std::uint64_t) std::llround ((double) track.codecDelayNs * 48000.0 / 1.0e9) : (std::uint64_t) head.preSkip;
        }
        else
        {
            vorbis = std::make_unique<VorbisDec>();
            if (! vorbis->open (priv, privSize, why))
                return false;
            out.channels = vorbis->info.channels;
            out.sampleRate = (int) vorbis->info.rate;
            sink = std::make_unique<Sink> (out, maxSamples);
            out.data.assign ((std::size_t) out.channels, {});
        }
        out.codec = codec;
        out.container = "matroska";
        return true;
    }

    void frame (const std::uint8_t* p, std::size_t n, std::int64_t discardNs)
    {
        if (opus != nullptr)
        {
            const auto frames = opus->decode (p, n);
            const auto trim = discardNs > 0 ? (std::size_t) std::min<double> (std::llround ((double) discardNs * 48000.0 / 1.0e9), 5760.0) : 0;
            sink->add (opus->pcm.data(), frames, trim);
        }
        else if (vorbis != nullptr && n > 0)
            vorbis->decode (p, n, *sink);
    }

    // A Block / SimpleBlock: the track number, the timecode, the flags, then one frame or a laced group
    void block (std::size_t start, std::size_t end, std::int64_t discardNs)
    {
        auto pos = start;
        if (pos >= end)
            return;
        const auto first = b[pos];
        if (first == 0)
            return;
        int length = 1;
        while (! (first & (0x80 >> (length - 1))))
            ++length;
        if (pos + (std::size_t) length + 3 > end)
            return;
        std::uint64_t number = first & (0xFF >> length);
        for (int i = 1; i < length; ++i)
            number = (number << 8) | b[pos + (std::size_t) i];
        pos += (std::size_t) length;
        if (number != track.number)
            return;
        pos += 2; // (timecode)
        const auto lacing = (b[pos++] >> 1) & 3;
        if (lacing == 0)
        {
            frame (b + pos, end - pos, discardNs);
            return;
        }
        if (pos >= end)
            return;
        const auto count = (std::size_t) b[pos++] + 1;
        std::vector<std::size_t> sizes;
        sizes.reserve (count);
        std::size_t total = 0;
        if (lacing == 1) // Xiph
        {
            for (std::size_t i = 0; i + 1 < count; ++i)
            {
                std::size_t s = 0;
                for (;;)
                {
                    if (pos >= end)
                        return;
                    const auto v = b[pos++];
                    s += v;
                    if (v != 255)
                        break;
                }
                sizes.push_back (s);
                total += s;
            }
        }
        else if (lacing == 3) // EBML: the first size, then signed differences
        {
            std::int64_t previous = 0;
            for (std::size_t i = 0; i + 1 < count; ++i)
            {
                if (pos >= end || b[pos] == 0)
                    return;
                const auto f = b[pos];
                int len = 1;
                while (! (f & (0x80 >> (len - 1))))
                    ++len;
                if (pos + (std::size_t) len > end)
                    return;
                std::uint64_t v = f & (0xFF >> len);
                for (int k = 1; k < len; ++k)
                    v = (v << 8) | b[pos + (std::size_t) k];
                pos += (std::size_t) len;
                std::int64_t s = (std::int64_t) v;
                if (i > 0)
                    s = previous + ((std::int64_t) v - (((std::int64_t) 1 << (7 * len - 1)) - 1));
                if (s < 0 || (std::uint64_t) s > end - start)
                    return;
                previous = s;
                sizes.push_back ((std::size_t) s);
                total += (std::size_t) s;
            }
        }
        else // fixed
        {
            const auto rest = end - pos;
            if (rest % count != 0)
                return;
            sizes.assign (count - 1, rest / count);
            total = (count - 1) * (rest / count);
        }
        if (total > end - pos)
            return;
        sizes.push_back (end - pos - total);
        for (std::size_t i = 0; i < sizes.size(); ++i)
        {
            frame (b + pos, sizes[i], i + 1 == sizes.size() ? discardNs : 0);
            pos += sizes[i];
        }
    }

    // A cluster's blocks; for a cluster of unknown size, `pos` comes back at the next level-1 element
    void cluster (const Element& c, std::size_t& next)
    {
        Element e;
        auto pos = c.start;
        while (pos < c.end && ! sink->overflow)
        {
            const auto at = pos;
            if (! readElement (b, c.end, pos, e))
            {
                pos = c.end;
                break;
            }
            if (c.unknownSize && isLevelOne (e.id))
            {
                pos = at;
                break;
            }
            if (e.id == ids::simpleBlock)
                block (e.start, e.end, 0);
            else if (e.id == ids::blockGroup)
            {
                Element g;
                std::size_t blockStart = 0, blockEnd = 0;
                std::int64_t discard = 0;
                for (auto p = e.start; readElement (b, e.end, p, g);)
                    if (g.id == ids::block)
                    {
                        blockStart = g.start;
                        blockEnd = g.end;
                    }
                    else if (g.id == ids::discardPadding)
                        discard = readSigned (b, g);
                if (blockEnd > blockStart)
                    block (blockStart, blockEnd, discard);
            }
            else if (e.unknownSize)
            {
                pos = c.end; // (nothing else of unknown size can be skipped)
                break;
            }
        }
        next = c.unknownSize ? pos : c.end;
    }

    bool run()
    {
        Element segment;
        if (! openSegment (b, size, segment))
            return fail (why, "not a WebM / Matroska file");
        Element e;
        auto pos = segment.start;
        bool tracksRead = false, started = false;
        while (pos < segment.end)
        {
            if (sink != nullptr && sink->overflow)
                break;
            if (! readElement (b, segment.end, pos, e))
                break;
            if (e.id == ids::tracks && ! tracksRead)
            {
                tracksRead = true;
                Element t;
                for (auto p = e.start; readElement (b, e.end, p, t);)
                    if (t.id == ids::trackEntry && codec == nullptr)
                    {
                        const auto candidate = readTrack (b, t);
                        if (const auto* c = codecOf (candidate))
                        {
                            track = candidate;
                            codec = c;
                        }
                    }
                if (codec == nullptr)
                    return fail (why, "no Opus or Vorbis audio track");
                if (! start())
                    return false;
                started = true;
            }
            else if (e.id == ids::cluster)
            {
                if (! started)
                    return fail (why, "audio before the track list");
                std::size_t next = e.end;
                cluster (e, next);
                pos = std::max (next, e.start); // (always forward)
            }
            else if (e.unknownSize)
                break;
        }
        if (! started)
            return fail (why, "no track list");
        if (sink->overflow)
            return fail (why, "longer than LYNX reads in one sample (about 90 minutes of stereo)");
        if (sink->frames() == 0)
            return fail (why, "no audio in the file");
        return true;
    }
};
} // namespace

Container sniff (const std::uint8_t* b, std::size_t n)
{
    if (b == nullptr)
        return Container::none;
    if (n >= 4 && b[0] == 0x1A && b[1] == 0x45 && b[2] == 0xDF && b[3] == 0xA3)
        return Container::matroska;
    if (n >= 28 && std::memcmp (b, "OggS", 4) == 0)
    {
        // an Opus header in one of the first beginning-of-stream pages
        for (std::size_t at = 0; at + 27 < n;)
        {
            if (std::memcmp (b + at, "OggS", 4) != 0 || (b[at + 5] & 0x02) == 0)
                break;
            const auto segments = (std::size_t) b[at + 26];
            if (at + 27 + segments > n)
                break;
            std::size_t body = 0;
            for (std::size_t i = 0; i < segments; ++i)
                body += b[at + 27 + i];
            const auto bodyAt = at + 27 + segments;
            if (bodyAt + 8 <= n && std::memcmp (b + bodyAt, "OpusHead", 8) == 0)
                return Container::oggOpus;
            at = bodyAt + body;
        }
    }
    return Container::none;
}

Probe probeMatroska (const std::uint8_t* b, std::size_t size)
{
    Probe p;
    Element segment;
    if (b == nullptr || ! openSegment (b, size, segment))
        return p;
    p.matroska = true;
    Element e;
    for (auto pos = segment.start; pos < segment.end && readElement (b, segment.end, pos, e);)
    {
        if (e.id == ids::cluster || e.unknownSize)
            break;
        if (e.id != ids::tracks)
            continue;
        Element t;
        for (auto q = e.start; readElement (b, e.end, q, t);)
            if (t.id == ids::trackEntry)
            {
                const auto track = readTrack (b, t);
                if (track.type == 1)
                    ++p.videoTracks;
                else if (track.type == 2)
                {
                    ++p.audioTracks;
                    if (p.codec.empty())
                        if (const auto* c = codecOf (track))
                        {
                            p.codec = c;
                            p.channels = track.channels;
                            p.sampleRate = track.rate;
                        }
                }
            }
        // (a track list cut by the end of the bytes read is not trusted)
        p.tracksRead = ! e.cut;
        break;
    }
    return p;
}

bool decode (const std::uint8_t* bytes, std::size_t size, Decoded& out, std::string* why, std::size_t maxSamples)
{
    out = {};
    if (bytes == nullptr || size == 0)
        return fail (why, "an empty file");
    bool ok = false;
    switch (sniff (bytes, std::min<std::size_t> (size, 65536)))
    {
        case Container::oggOpus: ok = decodeOggOpus (bytes, size, out, why, maxSamples); break;
        case Container::matroska:
        {
            MatroskaDecoder m { bytes, size, out, why, {}, nullptr, nullptr, nullptr, nullptr, maxSamples };
            ok = m.run();
            break;
        }
        case Container::none: ok = fail (why, "not an Opus or WebM file"); break;
    }
    if (! ok)
    {
        out = {};
        return false;
    }
    for (auto& d : out.data)
        if (d.capacity() - d.size() > 16384)
            d.shrink_to_fit();
    return true;
}

// --- test files --------------------------------------------------------------------------------------------------------------
namespace testfiles
{
namespace
{
using Bytes = std::vector<std::uint8_t>;

void putLe (Bytes& b, std::uint64_t v, int n)
{
    for (int i = 0; i < n; ++i)
        b.push_back ((std::uint8_t) (v >> (8 * i)));
}

void putId (Bytes& b, std::uint32_t id)
{
    int n = id > 0xFFFFFF ? 4 : id > 0xFFFF ? 3 : id > 0xFF ? 2 : 1;
    for (int i = n - 1; i >= 0; --i)
        b.push_back ((std::uint8_t) (id >> (8 * i)));
}

void putSize (Bytes& b, std::uint64_t size)
{
    int n = 1;
    while (n < 8 && size >= ((std::uint64_t) 1 << (7 * n)) - 1)
        ++n;
    const auto marked = size | ((std::uint64_t) 1 << (7 * n));
    for (int i = n - 1; i >= 0; --i)
        b.push_back ((std::uint8_t) (marked >> (8 * i)));
}

void element (Bytes& b, std::uint32_t id, const Bytes& data)
{
    putId (b, id);
    putSize (b, data.size());
    b.insert (b.end(), data.begin(), data.end());
}

void unknownElement (Bytes& b, std::uint32_t id, const Bytes& data)
{
    putId (b, id);
    for (auto v : { 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF })
        b.push_back ((std::uint8_t) v);
    b.insert (b.end(), data.begin(), data.end());
}

Bytes uintData (std::uint64_t v)
{
    Bytes d;
    int n = 1;
    while (n < 8 && (v >> (8 * n)) != 0)
        ++n;
    for (int i = n - 1; i >= 0; --i)
        d.push_back ((std::uint8_t) (v >> (8 * i)));
    return d;
}

Bytes intData (std::int64_t v)
{
    Bytes d;
    for (int i = 7; i >= 0; --i)
        d.push_back ((std::uint8_t) ((std::uint64_t) v >> (8 * i)));
    return d;
}

Bytes floatData (double v)
{
    std::uint64_t bits;
    std::memcpy (&bits, &v, 8);
    Bytes d;
    for (int i = 7; i >= 0; --i)
        d.push_back ((std::uint8_t) (bits >> (8 * i)));
    return d;
}

Bytes text (const std::string& s) { return Bytes (s.begin(), s.end()); }
} // namespace

std::vector<std::uint8_t> opusHead (int channels, int preSkip, int inputRate, int gainQ8)
{
    Bytes b = text ("OpusHead");
    b.push_back (1);
    b.push_back ((std::uint8_t) channels);
    putLe (b, (std::uint64_t) preSkip, 2);
    putLe (b, (std::uint64_t) inputRate, 4);
    putLe (b, (std::uint64_t) (std::uint16_t) (std::int16_t) gainQ8, 2);
    b.push_back (0);
    return b;
}

std::vector<std::uint8_t> xiphLaced (const std::vector<std::vector<std::uint8_t>>& headers)
{
    Bytes b;
    b.push_back ((std::uint8_t) (headers.size() - 1));
    for (std::size_t i = 0; i + 1 < headers.size(); ++i)
    {
        auto s = headers[i].size();
        for (; s >= 255; s -= 255)
            b.push_back (255);
        b.push_back ((std::uint8_t) s);
    }
    for (const auto& h : headers)
        b.insert (b.end(), h.begin(), h.end());
    return b;
}

std::vector<std::uint8_t> oggOpus (const std::vector<std::vector<std::uint8_t>>& packets, const std::vector<int>& frames, int channels,
                                   int preSkip, std::uint64_t validFrames, int gainQ8, int packetsPerPage)
{
    Bytes out;
    ogg_stream_state os {};
    ogg_stream_init (&os, 0x190C);
    const auto drain = [&] (bool flush) {
        ogg_page page {};
        while (flush ? ogg_stream_flush (&os, &page) : ogg_stream_pageout (&os, &page))
        {
            out.insert (out.end(), page.header, page.header + page.header_len);
            out.insert (out.end(), page.body, page.body + page.body_len);
        }
    };
    auto head = opusHead (channels, preSkip, 48000, gainQ8);
    ogg_packet op {};
    op.packet = head.data();
    op.bytes = (long) head.size();
    op.b_o_s = 1;
    op.granulepos = 0;
    op.packetno = 0;
    ogg_stream_packetin (&os, &op);
    drain (true);
    auto tags = text ("OpusTags");
    putLe (tags, 4, 4);
    for (auto c : text ("LYNX"))
        tags.push_back (c);
    putLe (tags, 0, 4);
    op = {};
    op.packet = tags.data();
    op.bytes = (long) tags.size();
    op.granulepos = 0;
    op.packetno = 1;
    ogg_stream_packetin (&os, &op);
    drain (true);
    std::uint64_t granule = (std::uint64_t) preSkip;
    for (std::size_t i = 0; i < packets.size(); ++i)
    {
        granule += (std::uint64_t) frames[i];
        const auto last = i + 1 == packets.size();
        op = {};
        op.packet = const_cast<unsigned char*> (packets[i].data());
        op.bytes = (long) packets[i].size();
        op.e_o_s = last ? 1 : 0;
        op.granulepos = (ogg_int64_t) (last ? std::min<std::uint64_t> (granule, (std::uint64_t) preSkip + validFrames) : granule);
        op.packetno = (ogg_int64_t) i + 2;
        ogg_stream_packetin (&os, &op);
        drain (last || (i + 1) % (std::size_t) std::max (1, packetsPerPage) == 0);
    }
    drain (true);
    ogg_stream_clear (&os);
    return out;
}

std::vector<std::uint8_t> matroska (const Track& track, const Layout& layout)
{
    Bytes out;
    {
        Bytes header;
        element (header, 0x4286, uintData (1));
        element (header, 0x42F7, uintData (1));
        element (header, 0x42F2, uintData (4));
        element (header, 0x42F3, uintData (8));
        element (header, ids::docType, text (layout.docType));
        element (header, 0x4287, uintData (4));
        element (header, 0x4285, uintData (2));
        element (out, ids::ebml, header);
    }
    Bytes segment;
    {
        Bytes info;
        element (info, 0x2AD7B1, uintData (1000000)); // TimecodeScale: 1 ms
        element (info, 0x4D80, text ("LYNX test"));
        element (segment, ids::info, info);
    }
    const std::uint64_t audioNumber = layout.videoTrackFirst ? 2 : 1;
    {
        Bytes tracks;
        if (layout.videoTrackFirst)
        {
            Bytes v;
            element (v, ids::trackNumber, uintData (1));
            element (v, 0x73C5, uintData (1));
            element (v, ids::trackType, uintData (1));
            element (v, ids::codecId, text ("V_VP9"));
            Bytes video;
            element (video, 0xB0, uintData (64));
            element (video, 0xBA, uintData (64));
            element (v, 0xE0, video);
            element (tracks, ids::trackEntry, v);
        }
        Bytes a;
        element (a, ids::trackNumber, uintData (audioNumber));
        element (a, 0x73C5, uintData (audioNumber));
        element (a, ids::trackType, uintData (2));
        element (a, ids::codecId, text (track.codecId));
        if (! track.codecPrivate.empty())
            element (a, ids::codecPrivate, track.codecPrivate);
        if (track.codecDelayNs > 0)
            element (a, ids::codecDelay, uintData (track.codecDelayNs));
        element (a, 0x56BB, uintData (80000000)); // SeekPreRoll
        Bytes audio;
        element (audio, ids::samplingFrequency, floatData (track.sampleRate));
        element (audio, ids::channels, uintData ((std::uint64_t) track.channels));
        element (a, ids::audio, audio);
        element (tracks, ids::trackEntry, a);
        element (segment, ids::tracks, tracks);
    }
    const auto blockHead = [&] (Bytes& b, std::uint8_t flags) {
        putSize (b, audioNumber); // (a track number is written like a size)
        b.push_back (0);
        b.push_back (0);
        b.push_back (flags);
    };
    const auto per = (std::size_t) std::max (1, layout.packetsPerCluster);
    for (std::size_t first = 0; first < track.packets.size(); first += per)
    {
        Bytes cluster;
        element (cluster, 0xE7, uintData (first * 20));
        const auto end = std::min (track.packets.size(), first + per);
        for (std::size_t i = first; i < end;)
        {
            const auto last = i + 1 == track.packets.size();
            if (last && track.lastDiscardPaddingNs != 0)
            {
                Bytes block;
                blockHead (block, 0);
                block.insert (block.end(), track.packets[i].begin(), track.packets[i].end());
                Bytes group;
                element (group, ids::block, block);
                element (group, ids::discardPadding, intData (track.lastDiscardPaddingNs));
                element (cluster, ids::blockGroup, group);
                ++i;
                continue;
            }
            // a laced block: up to 4 packets (not the one with discard padding; fixed lacing only for equal sizes)
            std::size_t count = 1;
            if (layout.lacing != 0)
                while (count < 4 && i + count < end && ! (i + count + 1 == track.packets.size() && track.lastDiscardPaddingNs != 0)
                       && (layout.lacing != 2 || track.packets[i + count].size() == track.packets[i].size()))
                    ++count;
            Bytes block;
            if (count == 1)
                blockHead (block, 0x80);
            else
            {
                blockHead (block, (std::uint8_t) (0x80 | (layout.lacing << 1)));
                block.push_back ((std::uint8_t) (count - 1));
                if (layout.lacing == 1)
                    for (std::size_t k = 0; k + 1 < count; ++k)
                    {
                        auto s = track.packets[i + k].size();
                        for (; s >= 255; s -= 255)
                            block.push_back (255);
                        block.push_back ((std::uint8_t) s);
                    }
                else if (layout.lacing == 3)
                    for (std::size_t k = 0; k + 1 < count; ++k)
                    {
                        if (k == 0)
                            putSize (block, track.packets[i].size());
                        else
                        {
                            // a signed difference in two bytes: value + (2^13 - 1)
                            const auto diff = (std::int64_t) track.packets[i + k].size() - (std::int64_t) track.packets[i + k - 1].size();
                            const auto v = (std::uint64_t) (diff + ((1 << 13) - 1)) | 0x4000;
                            block.push_back ((std::uint8_t) (v >> 8));
                            block.push_back ((std::uint8_t) v);
                        }
                    }
            }
            for (std::size_t k = 0; k < count; ++k)
                block.insert (block.end(), track.packets[i + k].begin(), track.packets[i + k].end());
            element (cluster, ids::simpleBlock, block);
            i += count;
        }
        if (layout.unknownSizeClusters)
            unknownElement (segment, ids::cluster, cluster);
        else
            element (segment, ids::cluster, cluster);
    }
    if (layout.unknownSizeSegment)
        unknownElement (out, ids::segment, segment);
    else
        element (out, ids::segment, segment);
    return out;
}
std::vector<std::vector<std::uint8_t>> oggPackets (const std::uint8_t* bytes, std::size_t size)
{
    std::vector<std::vector<std::uint8_t>> out;
    ogg_sync_state sync {};
    ogg_sync_init (&sync);
    if (auto* buffer = ogg_sync_buffer (&sync, (long) size); buffer != nullptr && size > 0)
    {
        std::memcpy (buffer, bytes, size);
        ogg_sync_wrote (&sync, (long) size);
    }
    ogg_stream_state stream {};
    bool open = false;
    ogg_page page {};
    ogg_packet packet {};
    while (ogg_sync_pageout (&sync, &page) == 1)
    {
        if (! open)
        {
            ogg_stream_init (&stream, ogg_page_serialno (&page));
            open = true;
        }
        if (ogg_stream_pagein (&stream, &page) != 0)
            continue;
        while (ogg_stream_packetout (&stream, &packet) == 1)
            out.emplace_back (packet.packet, packet.packet + packet.bytes);
    }
    if (open)
        ogg_stream_clear (&stream);
    ogg_sync_clear (&sync);
    return out;
}
} // namespace testfiles
} // namespace lynx::opusdecode
