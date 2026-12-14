#include "core/Mp3Encoder.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "lame.h"

namespace lynx
{
namespace
{
bool plainAscii (const std::string& s)
{
    return std::all_of (s.begin(), s.end(), [] (char c) { return (unsigned char) c >= 32 && (unsigned char) c < 127; });
}

// Round 190yh (audit G-audioExport "MP3 ID3 only for plain-ASCII title / artist"): UTF-8 text as LAME's
// id3tag_set_textinfo_utf16 takes it: a byte-order mark, UTF-16 code units (surrogate pairs past U+FFFF), a 0 at the
// end. Control characters and broken UTF-8 sequences are left out. Empty when nothing printable is left.
std::vector<unsigned short> utf16WithBom (const std::string& s)
{
    std::vector<unsigned short> out { 0xFEFF };
    for (std::size_t i = 0; i < s.size();)
    {
        const auto c = (unsigned char) s[i];
        std::uint32_t cp = 0;
        int more = 0;
        if (c < 0x80)
            cp = c;
        else if ((c & 0xE0) == 0xC0)
            cp = c & 0x1F, more = 1;
        else if ((c & 0xF0) == 0xE0)
            cp = c & 0x0F, more = 2;
        else if ((c & 0xF8) == 0xF0)
            cp = c & 0x07, more = 3;
        else
        {
            ++i;
            continue;
        }
        if (more > 0 && i + (std::size_t) more >= s.size())
            break; // (a sequence cut at the end)
        auto ok = true;
        for (int k = 1; k <= more; ++k)
        {
            const auto b = (unsigned char) s[i + (std::size_t) k];
            ok = ok && (b & 0xC0) == 0x80;
            cp = (cp << 6) | (b & 0x3F);
        }
        i += (std::size_t) more + 1;
        if (! ok || cp < 32 || cp == 127 || (cp >= 0xD800 && cp < 0xE000) || cp > 0x10FFFF)
            continue;
        if (cp >= 0x10000)
        {
            cp -= 0x10000;
            out.push_back ((unsigned short) (0xD800 + (cp >> 10)));
            out.push_back ((unsigned short) (0xDC00 + (cp & 0x3FF)));
        }
        else
            out.push_back ((unsigned short) cp);
    }
    if (out.size() == 1)
        return {};
    out.push_back (0);
    return out;
}
} // namespace

Mp3Encoder::~Mp3Encoder()
{
    if (handle != nullptr)
        lame_close ((lame_t) handle);
}

bool Mp3Encoder::open (int inputRate, int outputRate, int numChannels, int kbps, std::string& error,
                       const std::string& title, const std::string& artist, int vbrQuality)
{
    auto* gf = lame_init();
    if (gf == nullptr)
    {
        error = "the MP3 encoder could not start";
        return false;
    }

    channels = numChannels == 1 ? 1 : 2;
    lame_set_in_samplerate (gf, inputRate);
    lame_set_out_samplerate (gf, outputRate);
    lame_set_num_channels (gf, channels);
    lame_set_mode (gf, channels == 1 ? MONO : JOINT_STEREO);
    if (vbrQuality >= 0 && vbrQuality <= 9)
    {
        // round 190yw: LAME's default VBR mode (vbr_default = vbr_mtrh in 3.100) at quality vbrQuality, as "lame -V<q>"
        lame_set_VBR (gf, vbr_default);
        lame_set_VBR_quality (gf, (float) vbrQuality);
    }
    else
        lame_set_brate (gf, kbps);
    lame_set_quality (gf, 2); // near-best psychoacoustics
    // round 190wx (W5 interop): the LAME "Info" tag (the Xing frame of a constant-bitrate file) with the encoder delay and
    // padding, so players and DAWs that read it (foobar2000, iTunes, Reaper, Live) play the export gapless, without the
    // ~50 ms of encoder silence at the start; finish() writes its final values over the placeholder
    lame_set_bWriteVbrTag (gf, 1);

    if (! title.empty() || ! artist.empty())
    {
        // plain ASCII as before (ID3v1 and v2); other text (accents, CJK, emoji) as UTF-16 ID3v2 frames only, since ID3v1
        // holds Latin-1 at most (round 190yh: such a title or artist was left out)
        const auto ascii = (title.empty() || plainAscii (title)) && (artist.empty() || plainAscii (artist));
        id3tag_init (gf);
        id3tag_add_v2 (gf);
        if (! ascii)
            id3tag_v2_only (gf);
        const auto text = [gf] (const std::string& value, const char* frame, int (*setAscii) (lame_t, const char*)) {
            if (value.empty())
                return;
            if (plainAscii (value))
                setAscii (gf, value.c_str());
            else if (const auto wide = utf16WithBom (value); ! wide.empty())
                id3tag_set_textinfo_utf16 (gf, frame, wide.data());
        };
        text (title, "TIT2", [] (lame_t g, const char* v) { id3tag_set_title (g, v); return 0; });
        text (artist, "TPE1", [] (lame_t g, const char* v) { id3tag_set_artist (g, v); return 0; });
    }

    if (lame_init_params (gf) < 0)
    {
        lame_close (gf);
        error = "the MP3 encoder does not accept these settings";
        return false;
    }

    handle = gf;
    return true;
}

bool Mp3Encoder::encode (const float* left, const float* right, int n, std::vector<std::uint8_t>& out)
{
    if (handle == nullptr || n <= 0)
        return handle != nullptr;

    const auto start = out.size();
    const auto room = (std::size_t) (1.25 * n + 7200);
    out.resize (start + room);
    const auto written = lame_encode_buffer_ieee_float ((lame_t) handle, left, channels == 1 ? left : right, n,
                                                        out.data() + start, (int) room);
    out.resize (start + (std::size_t) std::max (0, written));
    return written >= 0;
}

bool Mp3Encoder::finish (std::vector<std::uint8_t>& out)
{
    if (handle == nullptr)
        return false;
    const auto start = out.size();
    out.resize (start + 7200);
    const auto written = lame_encode_flush ((lame_t) handle, out.data() + start, 7200);
    out.resize (start + (std::size_t) std::max (0, written));
    if (written < 0)
        return false;
    // the final LAME tag over its placeholder: the first frame, after the ID3v2 tag (round 190wx)
    std::size_t at = 0;
    if (out.size() >= 10 && out[0] == 'I' && out[1] == 'D' && out[2] == '3')
        at = 10 + (((std::size_t) out[6] & 0x7f) << 21 | ((std::size_t) out[7] & 0x7f) << 14 | ((std::size_t) out[8] & 0x7f) << 7 | ((std::size_t) out[9] & 0x7f))
             + ((out[5] & 0x10) != 0 ? 10 : 0);
    std::uint8_t tag[2880];
    const auto size = lame_get_lametag_frame ((lame_t) handle, tag, sizeof (tag));
    if (size > 0 && size <= sizeof (tag) && at + size <= out.size() && out[at] == 0xff)
        std::copy (tag, tag + size, out.begin() + (std::ptrdiff_t) at);
    return true;
}

Mp3Scan scanMp3 (const std::vector<std::uint8_t>& b)
{
    Mp3Scan scan;
    std::size_t pos = 0;

    if (b.size() >= 10 && b[0] == 'I' && b[1] == 'D' && b[2] == '3') // ID3v2: synch-safe size
        pos = 10 + (((std::size_t) b[6] & 0x7f) << 21 | ((std::size_t) b[7] & 0x7f) << 14 | ((std::size_t) b[8] & 0x7f) << 7 | ((std::size_t) b[9] & 0x7f));

    static const int rates1[] = { 44100, 48000, 32000 };
    static const int kbps1[] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 };
    bool mixed = false;

    while (pos + 4 <= b.size())
    {
        if (b[pos] != 0xff || (b[pos + 1] & 0xe0) != 0xe0)
            break;
        const auto version = (b[pos + 1] >> 3) & 3; // 3 = MPEG-1
        const auto layer = (b[pos + 1] >> 1) & 3;   // 1 = layer III
        const auto bitIndex = b[pos + 2] >> 4, rateIndex = (b[pos + 2] >> 2) & 3, padding = (b[pos + 2] >> 1) & 1;
        if (version != 3 || layer != 1 || bitIndex == 0 || bitIndex == 15 || rateIndex == 3)
            break;
        const auto kbps = kbps1[bitIndex], rate = rates1[rateIndex];
        if (scan.frames == 0)
        {
            scan.kbps = kbps;
            scan.sampleRate = rate;
            scan.channels = (b[pos + 3] >> 6) == 3 ? 1 : 2;
        }
        else if (kbps != scan.kbps)
            mixed = true;
        ++scan.frames;
        pos += (std::size_t) (144000 * kbps / rate + padding);
    }

    if (mixed)
        scan.kbps = 0;
    return scan;
}
} // namespace lynx
