#include "core/SoundStreams.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include <opus_multistream.h>
#include <vorbis/codec.h>

extern "C"
{
#include <wavpack.h>
}

#include "core/OggVorbis.h"

namespace lynx::soundstream
{
namespace
{
// --- Ogg pages -------------------------------------------------------------------------------------------------------
struct Pages
{
    Input in;
    std::uint64_t pos = 0;
    ogg_sync_state sync {};

    explicit Pages (Input i) : in (std::move (i)) { ogg_sync_init (&sync); }
    ~Pages() { ogg_sync_clear (&sync); }
    Pages (const Pages&) = delete;
    Pages& operator= (const Pages&) = delete;

    bool next (ogg_page& page)
    {
        for (;;)
        {
            const auto r = ogg_sync_pageout (&sync, &page);
            if (r > 0)
                return true;
            if (r < 0)
                continue; // (bytes that are not a page: skipped)
            auto* buffer = ogg_sync_buffer (&sync, 4096);
            if (buffer == nullptr)
                return false;
            const auto got = in.read (pos, buffer, 4096);
            if (got == 0)
                return false;
            pos += got;
            ogg_sync_wrote (&sync, (long) got);
        }
    }
};

std::uint64_t le64 (const std::uint8_t* p)
{
    std::uint64_t v = 0;
    for (int k = 7; k >= 0; --k)
        v = (v << 8) | p[k];
    return v;
}

// The granule position of the file's last page (0: none to trust): the length, for the progress only
std::int64_t lastGranule (const Input& in)
{
    std::vector<std::uint8_t> tail ((std::size_t) std::min<std::uint64_t> (in.size, 128 * 1024));
    tail.resize (in.read (in.size - tail.size(), tail.data(), tail.size()));
    for (std::size_t at = tail.size() >= 27 ? tail.size() - 26 : 0; at-- > 0;)
        if (std::memcmp (tail.data() + at, "OggS", 4) == 0 && tail[at + 4] == 0)
        {
            const auto g = le64 (tail.data() + at + 6);
            return g > 384000ull * 86400ull * 4 ? 0 : (std::int64_t) g;
        }
    return 0;
}

// --- Ogg Vorbis: the packet loop of core/OggVorbis.cpp, one page at a time ------------------------------------------------
class Vorbis final : public Stream
{
public:
    explicit Vorbis (Input i) : pages (std::move (i))
    {
        char riff[4] {};
        oggInWav = pages.in.read (0, riff, 4) == 4 && std::memcmp (riff, "RIFF", 4) == 0;
    }
    ~Vorbis() override { close(); }

    bool open()
    {
        if (! nextLink())
            return false;
        frames = lastGranule (pages.in);
        if (frames <= 0)
            frames = -1;
        return true;
    }

    bool read (Channels& out) override
    {
        const auto before = out[0].size();
        while (linkOpen && out[0].size() == before)
        {
            ogg_page page {};
            if (! pages.next (page))
            {
                damaged = damaged || ! ended;
                close();
                break;
            }
            at = pages.pos;
            ogg_stream_pagein (&stream, &page); // (refused for another serial)
            ogg_packet packet {};
            for (int r; (r = ogg_stream_packetout (&stream, &packet)) != 0;)
            {
                if (r < 0)
                {
                    damaged = damaged || ! oggInWav; // (a hole; FL's own files have them by the way they are made)
                    continue;
                }
                if (vorbis_synthesis (&block, &packet) == 0)
                    vorbis_synthesis_blockin (&dsp, &block);
                float** pcm = nullptr;
                for (int n; (n = vorbis_synthesis_pcmout (&dsp, &pcm)) > 0;)
                {
                    for (int c = 0; c < channels; ++c)
                        out[(std::size_t) c].insert (out[(std::size_t) c].end(), pcm[c], pcm[c] + n);
                    vorbis_synthesis_read (&dsp, n);
                }
            }
            if (ogg_page_eos (&page))
            {
                ended = true;
                nextLink(); // (a chained stream goes on; anything else ends the sound)
            }
        }
        return out[0].size() > before;
    }

private:
    bool nextLink()
    {
        close();
        ogg_page page {};
        if (! pages.next (page))
            return false;
        ogg_stream_init (&stream, ogg_page_serialno (&page));
        vorbis_info_init (&info);
        vorbis_comment_init (&comment);
        linkOpen = true;
        ogg_stream_pagein (&stream, &page);
        ogg_packet packet {};
        for (int headers = 0; headers < 3;)
        {
            const auto r = ogg_stream_packetout (&stream, &packet);
            if (r == 0)
            {
                if (headers == 0 || ! pages.next (page))
                    return close(), false;
                ogg_stream_pagein (&stream, &page);
                continue;
            }
            if (r < 0 || vorbis_synthesis_headerin (&info, &comment, &packet) < 0)
                return close(), false;
            ++headers;
        }
        if (info.channels < 1 || info.channels > 2 || (channels != 0 && info.channels != channels) || vorbis_synthesis_init (&dsp, &info) != 0)
            return close(), false;
        vorbis_block_init (&dsp, &block);
        synthesis = true;
        ended = false;
        if (channels == 0)
        {
            channels = info.channels;
            sampleRate = (int) info.rate;
        }
        return true;
    }
    void close()
    {
        if (synthesis)
        {
            vorbis_block_clear (&block);
            vorbis_dsp_clear (&dsp);
            synthesis = false;
        }
        if (linkOpen)
        {
            ogg_stream_clear (&stream);
            vorbis_comment_clear (&comment);
            vorbis_info_clear (&info);
            linkOpen = false;
        }
    }

    Pages pages;
    ogg_stream_state stream {};
    vorbis_info info {};
    vorbis_comment comment {};
    vorbis_dsp_state dsp {};
    vorbis_block block {};
    bool linkOpen = false, synthesis = false, ended = false, oggInWav = false;
};

// --- Ogg Opus (RFC 7845), as core/OpusDecode.cpp reads it ----------------------------------------------------------------
class Opus final : public Stream
{
public:
    explicit Opus (Input i) : pages (std::move (i)) {}
    ~Opus() override
    {
        if (decoder != nullptr)
            opus_multistream_decoder_destroy (decoder);
        if (streamOpen)
            ogg_stream_clear (&stream);
    }

    bool open()
    {
        ogg_page page {};
        bool found = false;
        for (int n = 0; n < 64 && ! found && pages.next (page); ++n)
            found = ogg_page_bos (&page) && page.body_len >= 8 && std::memcmp (page.body, "OpusHead", 8) == 0;
        if (! found)
            return false;
        ogg_stream_init (&stream, ogg_page_serialno (&page));
        streamOpen = true;
        ogg_stream_pagein (&stream, &page);
        ogg_packet packet {};
        if (ogg_stream_packetout (&stream, &packet) != 1 || packet.bytes < 19)
            return false;
        const auto* p = packet.packet;
        const auto n = (std::size_t) packet.bytes;
        const auto le16 = [p] (int at_) { return p[at_] | (p[at_ + 1] << 8); };
        if ((p[8] & 0xF0) != 0 || p[9] < 1 || p[9] > 8)
            return false;
        channels = p[9];
        preSkip = le16 (10);
        int streams = 1, coupled = channels - 1;
        unsigned char mapping[256] { 0, 1 };
        if (p[18] == 0)
        {
            if (channels > 2)
                return false;
        }
        else
        {
            if (n < 21 + (std::size_t) channels)
                return false;
            streams = p[19];
            coupled = p[20];
            if (streams < 1 || coupled > streams || streams + coupled > 255)
                return false;
            for (int c = 0; c < channels; ++c)
                if (mapping[c] = p[21 + c]; mapping[c] != 255 && mapping[c] >= streams + coupled)
                    return false;
        }
        int error = 0;
        decoder = opus_multistream_decoder_create (48000, channels, streams, coupled, mapping, &error);
        if (decoder == nullptr || error != OPUS_OK)
            return false;
        if (const auto gain = (int) (std::int16_t) le16 (16); gain != 0)
            opus_multistream_decoder_ctl (decoder, OPUS_SET_GAIN (gain));
        pcm.resize ((std::size_t) 5760 * (std::size_t) channels);
        held.resize ((std::size_t) channels);
        sampleRate = 48000;
        frames = std::max<std::int64_t> (0, lastGranule (pages.in) - preSkip);
        if (frames == 0)
            frames = -1;
        return true;
    }

    bool read (Channels& out) override
    {
        const auto before = out[0].size();
        while (! over && out[0].size() == before)
        {
            ogg_packet packet {};
            const auto r = ogg_stream_packetout (&stream, &packet);
            if (r == 0)
            {
                ogg_page page {};
                if (pages.next (page))
                {
                    at = pages.pos;
                    ogg_stream_pagein (&stream, &page);
                    continue;
                }
                damaged = true; // (no end-of-stream page: cut short)
                release (out, held[0].size());
                over = true;
                break;
            }
            if (r < 0)
            {
                damaged = true;
                continue;
            }
            if (! tagsSeen)
            {
                tagsSeen = true;
                if (packet.bytes >= 8 && std::memcmp (packet.packet, "OpusTags", 8) == 0)
                    continue;
            }
            if (packet.bytes >= 8 && std::memcmp (packet.packet, "OpusHead", 8) == 0)
            {
                release (out, held[0].size());
                over = true; // (a chained stream: only the first one)
                break;
            }
            const auto got = packet.bytes <= 0 ? 0 : opus_multistream_decode_float (decoder, packet.packet, (opus_int32) packet.bytes, pcm.data(), 5760, 0);
            if (got <= 0)
                damaged = true;
            for (int c = 0; c < channels && got > 0; ++c)
                for (int i = 0; i < got; ++i)
                    held[(std::size_t) c].push_back (pcm[(std::size_t) (i * channels + c)]);
            produced += std::max (0, got);
            if (packet.e_o_s)
            {
                // the last page says how long the sound is: what is past it is the encoder's filling
                auto keep = (std::int64_t) held[0].size();
                if (packet.granulepos >= preSkip && packet.granulepos < produced)
                    keep = std::max<std::int64_t> (0, keep - (produced - packet.granulepos));
                release (out, (std::size_t) keep);
                over = true;
            }
            else if (held[0].size() > holdBack)
                release (out, held[0].size() - holdBack);
        }
        return out[0].size() > before;
    }

private:
    // the first `n` held frames go out, the pre-skip left away
    void release (Channels& out, std::size_t n)
    {
        const auto skip = (std::size_t) std::clamp<std::int64_t> (preSkip - gone, 0, (std::int64_t) n);
        for (std::size_t c = 0; c < held.size(); ++c)
        {
            auto& from = held[(std::size_t) oggChannel ((int) c, channels)];
            out[c].insert (out[c].end(), from.begin() + (std::ptrdiff_t) skip, from.begin() + (std::ptrdiff_t) n);
        }
        for (auto& h : held)
            h.erase (h.begin(), h.begin() + (std::ptrdiff_t) n);
        gone += (std::int64_t) n;
    }

    static constexpr std::size_t holdBack = 48000; // 1 s: more than the last page's filling can be

    Pages pages;
    ogg_stream_state stream {};
    OpusMSDecoder* decoder = nullptr;
    std::vector<float> pcm;
    Channels held;
    std::int64_t preSkip = 0, produced = 0, gone = 0;
    bool streamOpen = false, tagsSeen = false, over = false;
};

// --- WavPack -----------------------------------------------------------------------------------------------------------
class WavPack final : public Stream
{
public:
    explicit WavPack (Input i) : in (std::move (i)) {}
    ~WavPack() override
    {
        if (context != nullptr)
            WavpackCloseFile (context);
    }

    bool open()
    {
        char magic[4] {};
        if (in.size < 32 || in.read (0, magic, 4) != 4 || std::memcmp (magic, "wvpk", 4) != 0)
            return false;
        reader.read_bytes = [] (void* id, void* into, std::int32_t n) -> std::int32_t {
            auto& s = *static_cast<WavPack*> (id);
            if (n <= 0)
                return 0;
            const auto got = s.in.read (s.position, into, (std::size_t) n);
            s.position += got;
            return (std::int32_t) got;
        };
        reader.get_pos = [] (void* id) { return (std::int64_t) static_cast<WavPack*> (id)->position; };
        reader.set_pos_abs = [] (void* id, std::int64_t p) {
            auto& s = *static_cast<WavPack*> (id);
            s.position = (std::uint64_t) std::clamp<std::int64_t> (p, 0, (std::int64_t) s.in.size);
            return 0;
        };
        reader.set_pos_rel = [] (void* id, std::int64_t delta, int mode) {
            auto& s = *static_cast<WavPack*> (id);
            const auto base = mode == SEEK_SET ? 0 : mode == SEEK_END ? (std::int64_t) s.in.size : (std::int64_t) s.position;
            s.position = (std::uint64_t) std::clamp<std::int64_t> (base + delta, 0, (std::int64_t) s.in.size);
            return 0;
        };
        reader.push_back_byte = [] (void* id, int c) {
            auto& s = *static_cast<WavPack*> (id);
            if (s.position == 0)
                return EOF;
            --s.position; // (the byte pushed back is the one just read)
            return c;
        };
        reader.get_length = [] (void* id) { return (std::int64_t) static_cast<WavPack*> (id)->in.size; };
        reader.can_seek = [] (void*) { return 1; };
        char error[80] {};
        context = WavpackOpenFileInputEx64 (&reader, this, nullptr, error, OPEN_NORMALIZE, 0);
        if (context == nullptr)
            return false;
        channels = WavpackGetNumChannels (context);
        sampleRate = (int) WavpackGetSampleRate (context);
        frames = WavpackGetNumSamples64 (context);
        floating = (WavpackGetMode (context) & MODE_FLOAT) != 0;
        const auto b = WavpackGetBitsPerSample (context);
        if (channels < 1 || channels > 64 || sampleRate < 1000 || b < 1 || b > 32)
            return false;
        bits = floating ? 0 : b;
        scale = floating ? 1.0f : 1.0f / (float) (1u << (b - 1)); // (right-aligned whole numbers)
        // (a jump in the blocks' numbering is filled with silence: a few bytes must not turn into days of it. 64 frames a
        // byte is far above what even silence takes)
        most = (std::int64_t) std::min<std::uint64_t> ((std::uint64_t) std::max<std::int64_t> (0, frames), in.size * 64 + 65536);
        if (frames < 0)
            most = (std::int64_t) (in.size * 64 + 65536);
        buffer.resize ((std::size_t) 4096 * (std::size_t) channels);
        return true;
    }

    bool read (Channels& out) override
    {
        const auto want = (std::uint32_t) std::min<std::int64_t> (4096, most - done);
        const auto got = want == 0 ? 0 : WavpackUnpackSamples (context, buffer.data(), want);
        at = position;
        if (got == 0)
        {
            damaged = damaged || (frames >= 0 && done < frames) || WavpackGetNumErrors (context) > 0;
            return false;
        }
        for (int c = 0; c < channels; ++c)
        {
            auto& to = out[(std::size_t) c];
            for (std::uint32_t i = 0; i < got; ++i)
            {
                const auto raw = buffer[(std::size_t) i * (std::size_t) channels + (std::size_t) c];
                float v = 0.0f;
                if (floating)
                    std::memcpy (&v, &raw, 4);
                else
                    v = (float) raw * scale;
                to.push_back (std::isfinite (v) ? v : 0.0f);
            }
        }
        done += got;
        return true;
    }

private:
    Input in;
    std::uint64_t position = 0;
    WavpackStreamReader64 reader {};
    WavpackContext* context = nullptr;
    std::vector<std::int32_t> buffer;
    std::int64_t most = 0, done = 0;
    float scale = 1.0f;
};

template <typename S>
std::unique_ptr<Stream> opened (Input in)
{
    auto s = std::make_unique<S> (std::move (in));
    if (! s->open())
        return nullptr;
    return s;
}
} // namespace

std::unique_ptr<Stream> openVorbis (Input in)
{
    std::vector<std::uint8_t> head (65536);
    head.resize (in.read (0, head.data(), head.size()));
    if (! oggvorbis::isOggStream (head.data(), head.size()) && ! oggvorbis::isOggWav (head.data(), head.size()))
        return nullptr;
    return opened<Vorbis> (std::move (in));
}
std::unique_ptr<Stream> openOpus (Input in) { return opened<Opus> (std::move (in)); }
std::unique_ptr<Stream> openWavPack (Input in) { return opened<WavPack> (std::move (in)); }
} // namespace lynx::soundstream
