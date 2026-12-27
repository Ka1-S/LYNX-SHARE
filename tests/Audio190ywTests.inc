// Round 190yw (0.1.35 audit B11, sub-round b): export rates and MP3 VBR (G-audioExport:3.0), the WAV LIST/INFO chunk
// (G-audioExport:6.0), the gapless MP3 names and the 2257-sample law (G-audioDecode:6.0). Pure logic and the MP3 codec.
#include "core/ExportOptions.h"
#include "core/Mp3Decoder.h"
#include "core/Mp3Encoder.h"
#include "core/SampleFiles.h"

TEST (audio190yw_export_rates_and_mp3_vbr_settings)
{
    using namespace lynx::exportopts;
    // the window's rates: 22.05 / 32 / 176.4 kHz added, in order (round 192f: + 352.8 / 384 kHz)
    const std::vector<double> rates { 22050.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0, 352800.0, 384000.0 };
    CHECK (sampleRates() == rates);
    for (const auto r : rates)
        CHECK (fromText ("sampleRate=" + std::to_string ((int) r) + "\n").sampleRate == r);
    CHECK (fromText ("sampleRate=50000\n").sampleRate == 48000.0); // (the nearest, as before)
    // 22.05 kHz MP3 stays on LAME's MPEG-1 rates (44.1 kHz family), 32 kHz is one of them; M4A takes neither
    CHECK (mp3SampleRate (22050.0) == 44100.0 && mp3SampleRate (32000.0) == 32000.0 && mp3SampleRate (176400.0) == 44100.0);
    CHECK (aacDecimation (22050.0) == 0 && aacDecimation (32000.0) == 0 && aacDecimation (176400.0) == 4);

    // VBR: off by default and not written while off, so the settings text of a constant-bitrate export is unchanged
    const Options d;
    CHECK (d.mp3Vbr == -1);
    CHECK (toText (d).find ("mp3Vbr") == std::string::npos);
    Options v;
    v.format = Format::mp3;
    v.mp3Vbr = 2;
    CHECK (toText (v).find ("mp3Vbr=2\n") != std::string::npos);
    CHECK (fromText (toText (v)) == v);
    CHECK (fromText ("format=1\nmp3Kbps=192\n").mp3Vbr == -1 && fromText ("format=1\nmp3Kbps=192\n").mp3Kbps == 192);
    CHECK (fromText ("mp3Vbr=12\n").mp3Vbr == -1 && fromText ("mp3Vbr=0\n").mp3Vbr == 0 && fromText ("mp3Vbr=9\n").mp3Vbr == 9);
    // the size estimate follows LAME's -V table
    CHECK (mp3VbrKbps (0) == 245 && mp3VbrKbps (9) == 65 && mp3VbrKbps (-1) == 0 && mp3VbrKbps (10) == 0);
    CHECK (estimatedBytes (v, 60.0) == (std::int64_t) (60.0 * 190 * 1000.0 / 8.0));
    // presets keep it
    const auto presets = presetsFromText (presetsToText ({ { "MP3 V2", v } }));
    CHECK (presets.size() == 1 && presets[0].options.mp3Vbr == 2);
}

namespace audio190yw
{
std::vector<std::uint8_t> encode (int vbr, int kbps, const std::vector<float>& l, const std::vector<float>& r)
{
    lynx::Mp3Encoder enc;
    std::string error;
    std::vector<std::uint8_t> bytes;
    if (! enc.open (44100, 44100, 2, kbps, error, {}, {}, vbr))
        return bytes;
    for (std::size_t done = 0; done < l.size(); done += 4096)
        enc.encode (l.data() + done, r.data() + done, (int) std::min<std::size_t> (4096, l.size() - done), bytes);
    enc.finish (bytes);
    return bytes;
}
} // namespace audio190yw

TEST (audio190yw_mp3_vbr_encodes_and_the_gapless_lead_is_2257)
{
    using namespace lynx::mp3;
    constexpr int frames = 44100;
    std::vector<float> l (frames), r (frames);
    for (int i = 0; i < frames; ++i)
    {
        // a sweep plus a little noise: the VBR encoder has something to vary its frames on
        l[(std::size_t) i] = 0.4f * (float) std::sin (6.283185307 * (200.0 + 4000.0 * i / frames) * i / 44100.0) + 0.05f * (float) std::sin (i * 12.9898);
        r[(std::size_t) i] = 0.4f * (float) std::sin (6.283185307 * 330.0 * i / 44100.0);
    }
    const auto v0 = audio190yw::encode (0, 320, l, r), v9 = audio190yw::encode (9, 320, l, r), cbr = audio190yw::encode (-1, 320, l, r);
    CHECK (! v0.empty() && ! v9.empty() && ! cbr.empty());
    CHECK (v9.size() < v0.size() && v0.size() <= cbr.size()); // V9 smallest, V0 at most 320 kbps CBR
    for (const auto* bytes : { &v0, &v9, &cbr })
    {
        Decoded fl, gapless;
        CHECK (decode (bytes->data(), bytes->size(), fl, Timing::flStudio));
        CHECK (decode (bytes->data(), bytes->size(), gapless, Timing::gapless));
        // the LAME tag (written by finish over the Xing frame) carries the delay: the gapless decode is the input's length
        CHECK (fl.info.xingHeader && fl.info.lameHeader);
        CHECK ((int) gapless.left.size() == frames);
        // the audit's 2257 samples at 44.1 kHz: the Xing/Info frame (1152) + LAME's delay (576) + the decoder's (529)
        CHECK (gaplessLead (fl.info) == 2257 && fl.info.headerFrameSamples == 1152 && fl.info.encoderDelay == 576 + 529);
        const auto lead = (std::size_t) gaplessLead (fl.info);
        auto same = fl.left.size() >= lead + gapless.left.size();
        for (std::size_t i = 0; same && i < gapless.left.size(); ++i)
            same = fl.left[lead + i] == gapless.left[i];
        CHECK (same);
    }
    // a file without the header frame: both timings decode it the same
    Info none;
    CHECK (gaplessLead (none) == 0);
}

TEST (audio190yw_gapless_mp3_sample_names)
{
    using namespace lynx;
    CHECK (isMp3Path ("C:\\Loops\\beat.MP3") && isMp3Path ("/x/a.mp2") && isMp3Path ("a.mpga"));
    CHECK (! isMp3Path ("/x/a.wav") && ! isMp3Path ("/x.mp3/a") && ! isMp3Path ("mp3") && ! isMp3Path (""));
    // only a flagged MP3 gets the gapless name; every other sample is loaded by its path as before
    CHECK (samplePlayKey ("/x/a.mp3", false) == "/x/a.mp3");
    CHECK (samplePlayKey ("/x/a.wav", true) == "/x/a.wav");
    CHECK (samplePlayKey ("", true).empty());
    const auto key = samplePlayKey ("/x/a.mp3", true);
    CHECK (key == "/x/a.mp3|mp3-gapless" && isGaplessMp3Key (key) && samplePathOfKey (key) == "/x/a.mp3");
    CHECK (! isGaplessMp3Key ("/x/a.mp3") && samplePathOfKey ("/x/a.mp3") == "/x/a.mp3" && ! isGaplessMp3Key ("|mp3-gapless"));
    // the flag is off for every channel until set (projects saved before load with it off)
    CHECK (! ChannelDef {}.mp3Gapless);
}

TEST (audio190yw_wav_list_info_chunk)
{
    using namespace lynx::exportopts;
    // nothing set (the program's name alone never counts): no chunk, so such an export keeps its bytes
    WavExtras::Info info;
    info.software = "LYNX SHARE 0.1.35";
    CHECK (! info.any() && wavInfoChunk (info).empty());
    CHECK (wavExtraChunks ({}, 44100.0, 100).empty());
    WavExtras quiet;
    quiet.info = info;
    CHECK (wavExtraChunks (quiet, 44100.0, 100).empty());

    info.title = "Night Drive"; // 11 bytes + 0 = 12 (even)
    info.artist = "Ab";         // 2 + 0 = 3 (odd: a pad byte)
    const auto c = wavInfoChunk (info);
    auto u32 = [&c] (std::size_t at) { return (std::uint32_t) c[at] | (std::uint32_t) c[at + 1] << 8 | (std::uint32_t) c[at + 2] << 16 | (std::uint32_t) c[at + 3] << 24; };
    auto tag = [&c] (std::size_t at) { return std::string (c.begin() + (std::ptrdiff_t) at, c.begin() + (std::ptrdiff_t) at + 4); };
    // LIST <size> INFO, INAM 12 "Night Drive\0", IART 3 "Ab\0" + pad, ISFT 18 "LYNX SHARE 0.1.35\0"
    CHECK (c.size() == 8 + 4 + (8 + 12) + (8 + 4) + (8 + 18));
    CHECK (tag (0) == "LIST" && u32 (4) == c.size() - 8 && tag (8) == "INFO");
    CHECK (tag (12) == "INAM" && u32 (16) == 12 && std::string ((const char*) c.data() + 20) == "Night Drive");
    CHECK (tag (32) == "IART" && u32 (36) == 3 && c[40] == 'A' && c[42] == 0 && c[43] == 0);
    CHECK (tag (44) == "ISFT" && u32 (48) == 18 && std::string ((const char*) c.data() + 52) == "LYNX SHARE 0.1.35");
    CHECK ((c.size() & 1) == 0);

    // a comment alone is enough; UTF-8 passes as it is; an empty field is left out
    WavExtras::Info comment;
    comment.comment = "Verso\nRefrão";
    const auto cc = wavInfoChunk (comment);
    CHECK (cc.size() == 12 + 8 + 14 + 0 && std::string ((const char*) cc.data() + 12, 4) == "ICMT");

    // after FL's chunks, and appended to a file with the RIFF size fixed
    WavExtras x;
    x.loop = true;
    x.musicFrames = 2;
    x.info = info;
    const auto all = wavExtraChunks (x, 44100.0, 2);
    CHECK (all.size() == 8 + 60 + c.size() && std::string ((const char*) all.data(), 4) == "smpl" && std::equal (c.begin(), c.end(), all.end() - (std::ptrdiff_t) c.size()));
    const auto path = (std::filesystem::temp_directory_path() / ("lynx_audio190yw_info_" + processTempTag() + ".wav")).string();
    {
        std::vector<std::uint8_t> w;
        auto put = [&w] (const char* t) { w.insert (w.end(), t, t + 4); };
        auto p32 = [&w] (std::uint32_t v) { for (int i = 0; i < 4; ++i) w.push_back ((std::uint8_t) (v >> (8 * i))); };
        put ("RIFF"); p32 (4 + 24 + 8 + 8); put ("WAVE");
        put ("fmt "); p32 (16); p32 (0x00020001); p32 (44100); p32 (176400); p32 (0x00100004);
        put ("data"); p32 (8); for (int i = 0; i < 8; ++i) w.push_back (0);
        std::ofstream (path, std::ios::binary).write ((const char*) w.data(), (std::streamsize) w.size());
    }
    WavExtras onlyInfo;
    onlyInfo.info = info;
    CHECK (appendWavExtras (path, onlyInfo, 44100.0));
    std::ifstream in (path, std::ios::binary);
    const std::vector<std::uint8_t> back ((std::istreambuf_iterator<char> (in)), {});
    in.close();
    CHECK (back.size() == 52 + c.size());
    const auto riff = (std::uint32_t) back[4] | (std::uint32_t) back[5] << 8 | (std::uint32_t) back[6] << 16 | (std::uint32_t) back[7] << 24;
    CHECK (riff == back.size() - 8 && std::equal (c.begin(), c.end(), back.begin() + 52));
    std::filesystem::remove (path);
}
